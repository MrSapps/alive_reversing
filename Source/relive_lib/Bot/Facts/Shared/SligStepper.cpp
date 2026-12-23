#include "SligStepper.hpp"
#include "../../../SligWalk.hpp"
#include <algorithm>

namespace Bot {

SligStepper SligStepperFrom(const SligNow& now, const SligBeatPlace& place)
{
    SligStepper s;
    s.mX = now.mX;
    s.mLeft = now.mFacingLeft;
    s.mStage = now.mStage;
    s.mFrame = now.mFrame;
    s.mIntent = now.mIntent;
    const FP step = SligWalk::StepPerFrame(place.mGridCell);
    const bool moving = now.mStage == SligStage::StartingToWalk || now.mStage == SligStage::Walking || now.mStage == SligStage::StoppingToStand;
    s.mVel = moving ? (now.mFacingLeft ? -step : step) : FP_FromInteger(0);
    s.mToldToStop = now.mIntent == SligIntent::Pause && now.mStage != SligStage::Standing && now.mStage != SligStage::TurningAround;
    s.mToldToWalk = now.mIntent == SligIntent::WalkOn && now.mStage == SligStage::Standing;
    s.mToldToTurn = now.mIntent == SligIntent::TurnAround && now.mStage == SligStage::Standing;
    s.mPauseOut = now.mPauseLeft;
    return s;
}

static s32 FramesOf(const SligStepper& s, const SligBeatPlace& place)
{
    switch (s.mStage)
    {
        case SligStage::StartingToWalk:
            return place.mStartFrames;
        case SligStage::Walking:
            return place.mWalkFrames;
        case SligStage::StoppingToStand:
            return place.mStopFrames;
        case SligStage::TurningAround:
            return place.mTurnFrames;
        case SligStage::Standing:
            break;
    }
    return 1;
}

// PauseALittle: it will stand and pause, told to stop at its next stop frame
static void Pause(SligStepper& s)
{
    s.mNeedsPause = true;
    s.mPauseSideLeft = s.mLeft;
    s.mToldToWalk = false;
    s.mToldToStop = true;
    s.mIntent = SligIntent::Pause;
}

// The brain
static void BrainStep(SligStepper& s, const SligBeatPlace& place, s32 row)
{
    switch (s.mIntent)
    {
        case SligIntent::Pause:
            if (s.mStage == SligStage::Standing && s.mPauseOut <= row)
            {
                s.mIntent = SligIntent::TurnAround;
                s.mToldToTurn = true;
            }
            break;
        case SligIntent::WalkOn:
        {
            const FP zero = FP_FromInteger(0);
            if (s.mVel > zero && SligWalk::IsAtTheEndOfItsBeat(s.mX, place.mGridCell, false, place.mZoneLeft, place.mZoneRight))
            {
                Pause(s);
            }
            else if (s.mVel < zero && SligWalk::IsAtTheEndOfItsBeat(s.mX, place.mGridCell, true, place.mZoneLeft, place.mZoneRight))
            {
                Pause(s);
            }
            else if (s.mVel == zero && s.mStage == SligStage::Standing && !s.mToldToWalk)
            {
                Pause(s);
            }
            break;
        }
        case SligIntent::TurnAround:
            if (s.mStage == SligStage::TurningAround && s.mFrame == place.mTurnFrames - 1)
            {
                // WaitOrWalk: by now the sprite is turned the other way, as far as the end of the beat is looked at
                s.mToldToWalk = true;
                s.mIntent = SligIntent::WalkOn;
                const bool nowLeft = !s.mLeft;
                if (SligWalk::IsAtTheEndOfItsBeat(s.mX, place.mGridCell, nowLeft, place.mZoneLeft, place.mZoneRight))
                {
                    Pause(s);
                }
            }
            break;
    }
}

// Its motion
static void MotionStep(SligStepper& s, const SligBeatPlace& place)
{
    switch (s.mStage)
    {
        case SligStage::Standing:
            if (s.mToldToTurn)
            {
                // (it takes up what it was told: the game's next motion is none again)
                s.mToldToTurn = false;
                s.mToldToStop = false;
                s.mStage = SligStage::TurningAround;
            }
            else if (s.mToldToWalk)
            {
                const FP step = SligWalk::StepPerFrame(place.mGridCell);
                s.mVel = s.mLeft ? -step : step;
                s.mToldToWalk = false;
                s.mToldToStop = false;
                s.mStage = SligStage::StartingToWalk;
            }
            break;
        case SligStage::StartingToWalk:
            if (s.mFrame == place.mStartFrames - 1)
            {
                s.mStage = SligStage::Walking;
            }
            s.mX += s.mVel;
            break;
        case SligStage::Walking:
            s.mX += s.mVel;
            if (s.mFrame == SligWalk::kWalkFrameItMayStopAt && s.mToldToStop)
            {
                s.mStage = SligStage::StoppingToStand;
            }
            break;
        case SligStage::StoppingToStand:
            s.mX += s.mVel;
            if (s.mFrame == place.mStopFrames - 1)
            {
                s.mVel = FP_FromInteger(0);
                s.mStage = SligStage::Standing;
            }
            break;
        case SligStage::TurningAround:
            if (s.mFrame == place.mTurnFrames - 1)
            {
                s.mVel = FP_FromInteger(0);
                s.mLeft = !s.mLeft;
                s.mStage = SligStage::Standing;
            }
            break;
    }
}

void SligStepperStep(SligStepper& s, const SligBeatPlace& place, s32 row)
{
    BrainStep(s, place, row);
    const SligStage before = s.mStage;
    MotionStep(s, place);
    // Its animation
    s.mFrame = s.mStage != before ? 0 : (s.mFrame + 1) % FramesOf(s, place);
}

// What the pause can be, at the end it has reached: each value its draw can give, once
std::vector<s32> SligStepperPausesFor(const SligBeatPlace& place, bool facingLeft)
{
    const s32 least = facingLeft ? place.mPauseLeftLeast : place.mPauseRightLeast;
    const s32 most = facingLeft ? place.mPauseLeftMost : place.mPauseRightMost;
    std::vector<s32> pauses;
    if (!SligWalk::PauseHasARange(least, most))
    {
        pauses.push_back(least);
        return pauses;
    }
    // The game draws a byte
    for (s32 draw = 0; draw < 256; draw++)
    {
        const s32 pause = SligWalk::FramesOfPause(least, most, draw);
        if (std::find(pauses.begin(), pauses.end(), pause) == pauses.end())
        {
            pauses.push_back(pause);
        }
    }
    return pauses;
}

} // namespace Bot
