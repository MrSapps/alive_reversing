#pragma once

#include "Types.hpp"

// The motion of AE's drill (AliveLibAE/Drill.cpp): where it is along its stroke, its pause between strokes and when a stroke starts, turns and ends, as a function of the TLV's fields and the switch only
// (no Abe, no other object, no camera, no sound). The game's Drill owns one and does everything that touches the world around it (damage, sounds, sparks, the switch it writes); the editor steps the
// same one to preview the drill. Qt-free, no globals; numbers are the game's 16.16 fixed point as raw s32 so a step is the same arithmetic.
//
// The one thing that is not decided here is the length of a pause: the game rolls it at random between the TLV's minimum and maximum, after the sound of the stroke ending (the order the random
// numbers are used in). Step() says a pause starts (Events::mParked, with the minimum and maximum) and the owner calls SetOffTimer() with the frame the pause ends on.
class DrillMotion final
{
public:
    // relive::Path_Drill::DrillDirection
    enum class Direction : s32
    {
        eDown = 0,
        eRight = 1,
        eLeft = 2,
    };

    // AliveLibAE DrillStates
    enum class State : s32
    {
        eRestartCycle = 0, // parked: waiting out the pause, or for the switch
        eGoingDown = 1,    // the stroke out: the offset shrinks to 0
        eGoingUp = 2,      // and back: it grows to the distance, then it parks
    };

    struct Params final
    {
        Direction mDirection = Direction::eRight;
        // The TLV's rectangle: where the drill is drawn from (see PosX/PosY) and how far it travels
        s32 mLeft = 0;
        s32 mRight = 0;
        s32 mBottom = 0;
        s32 mDistance = 0;
        bool mStartPositionBottom = false;
        // The TLV's speeds in units a frame; 250 means 0.2 (the original's hack)
        s32 mOnSpeed = 0;
        s32 mOffSpeed = 0;
        s32 mOnMinPause = 0;
        s32 mOnMaxPause = 0;
        s32 mOffMinPause = 0;
        s32 mOffMaxPause = 0;
        // DrillBehavior: not interactable (never reads the switch), toggle (reads it) or use (starts again at once and writes the switch)
        bool mUseSwitch = false;
        bool mToggle = false;
        // Path_Drill::mStartStateOn is false
        bool mStartOff = false;
    };

    struct Events final
    {
        // A stroke started this step (it is now going out); mOnOffSpeed is true when it was by the off speed
        bool mStartedStroke = false;
        bool mStartedOnOffSpeed = false;
        // The stroke out ended and it turned back
        bool mTurned = false;
        // The stroke back ended: it is parked. The owner rolls a pause in [mPauseMin, mPauseMax] and calls SetOffTimer
        bool mParked = false;
        s32 mPauseMin = 0;
        s32 mPauseMax = 0;
        // A drill that toggles its own switch sets it to mSwitchValue
        bool mSetSwitch = false;
        bool mSwitchValue = false;
    };

    // switchOnAtStart: the switch's state when the drill was made (a drill that starts off with its switch on starts moving)
    DrillMotion(const Params& params, bool switchOnAtStart);

    // One game frame. frame: the game's frame number (sGnFrame); switchOn: the TLV's switch now (ignored by a drill that does not use it)
    Events Step(s32 frame, bool switchOn);

    // The frame a pause ends after (the pause is over when the frame is later than this): the owner's roll, plus the frame it was rolled on
    void SetOffTimer(s32 frame)
    {
        mOffTimer = frame;
    }

    State GetState() const
    {
        return mState;
    }
    // The stroke it is in: its speed, and whether it is one at the off speed (the pause after it is the off one then)
    s32 CurrentSpeedRaw() const
    {
        return mCurrentSpeedRaw;
    }
    bool OnOffSpeed() const
    {
        return mSpeedChange;
    }
    void RestoreStroke(s32 speedRaw, bool onOffSpeed)
    {
        mCurrentSpeedRaw = speedRaw;
        mSpeedChange = onOffSpeed;
    }
    // Restoring a save (RestoreStroke: the rest of it, where the save has that)
    void Restore(State state, s32 offTimer, s32 offsetRaw)
    {
        mState = state;
        mOffTimer = offTimer;
        mOffsetRaw = offsetRaw;
    }
    // The distance still to go out: 16.16, from the distance (just started out) to 0 (at the wall)
    s32 OffsetRaw() const
    {
        return mOffsetRaw;
    }
    // A screen change leaves a moving drill at its start end
    void ResetOffsetIfMoving();
    s32 OffTimer() const
    {
        return mOffTimer;
    }
    s32 Distance() const
    {
        return mParams.mDistance;
    }
    Direction GetDirection() const
    {
        return mParams.mDirection;
    }
    bool ToggleStartOn() const
    {
        return mToggleStartOn;
    }
    void SetToggleStartOn(bool on)
    {
        mToggleStartOn = on;
    }
    bool UsesSwitch() const
    {
        return mParams.mUseSwitch;
    }
    bool StartsOff() const
    {
        return mParams.mStartOff;
    }
    // The drill's x and y as 16.16 (what its mXPos and mYPos are), from the offset
    s32 PosXRaw() const;
    s32 PosYRaw() const;
    // The same for any offset (the editor draws the whole stroke)
    s32 PosXRawAt(s32 offsetRaw) const;
    s32 PosYRawAt(s32 offsetRaw) const;
    // The speed of the stroke it is in (raw), or of the next one when parked, given the switch
    s32 StrokeSpeedRaw(bool switchOn) const;
    // Whether it starts another stroke once its pause is over, given the switch
    bool WillStart(bool switchOn) const;
    // Frames until a parked one may start (0 when it may), given the frame now
    s32 PauseLeft(s32 frame) const;
    // The frames it stays parked at least after each stroke from now on, given the switch (the bot's model of it)
    s32 RestAfter(bool switchOn) const
    {
        if (mParams.mToggle)
        {
            return 0;
        }
        return StartsOnSwitch(switchOn) ? mParams.mOnMinPause : mParams.mOffMinPause;
    }
    // The drill is drawn as moving (its "on" animation) while a stroke is on
    bool Moving() const
    {
        return mState != State::eRestartCycle;
    }
    // Whether the switch makes it start now (a drill that does not use its switch always does)
    bool StartsOnSwitch(bool switchOn) const
    {
        return !mParams.mUseSwitch || switchOn == mParams.mStartOff;
    }

    static s32 SpeedRaw(s32 tlvSpeed);

private:
    Params mParams;
    State mState = State::eRestartCycle;
    s32 mOffsetRaw = 0;
    s32 mOffTimer = 0;
    s32 mInitialSpeedRaw = 0;
    s32 mOffSpeedRaw = 0;
    s32 mCurrentSpeedRaw = 0;
    bool mSpeedChange = false;
    bool mToggleStartOn = false;
    s32 mAdjustedX = 0;
    s32 mAdjustedY = 0;
};
