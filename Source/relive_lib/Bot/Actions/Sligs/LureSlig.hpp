#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/RunJumpUpAndRunOff.hpp"

namespace Bot {

// AO: a Slig drawn off a screen it can't be taken over on (a claw there): at a cell over its floor, a word to wake it if it
// sleeps, then with its back to him off the end of his floor at a run, and on onto the next screen: it comes after him
// there. Zulag 2's path 10: "Wait for the Slig to turn his back (facing right) then run off the ledge and back into the
// other room".
class LureSligTask final : public Task
{
public:
    // hide >= 0: seen on its own floor, and waited for in the cell hide (Domain's lure from its own floor)
    LureSligTask(u32 slig, bool left, s32 hide = -1)
        : mSlig(slig)
        , mLeft(left)
        , mHide(hide)
    {
    }
    std::string Name() const override
    {
        return "lure Slig#" + std::to_string(mSlig) + " off its screen";
    }
    // Whether the Slig is far enough along its beat, with its back to the way he runs, to run off now
    // (seenMin..seenMax: where it has been seen to walk; stood: the frames it has stood so far with its back to the way he runs)
    static bool ClearToRunOff(bool saves, bool left, s32 sligX, s32 beatMin, s32 beatMax, s32 seenMin = 0, s32 seenMax = 0, s32 stood = 0);
    // Whether a Slig seen on the screen sligCam has come off the screen fromCam after him, on his floor, behind him as he runs
    static bool BackTurnedToHim(s32 sligX, bool sligFacesLeft, s32 sligMotion, s32 abeX);
    static bool HailedOrToHail(s32 hailedFor, bool backTurned);
    static bool BesideAJoinsEnd(s32 atX, s32 atY, s32 joinFromX, s32 x, s32 y);
    static bool CameAfter(bool left, s32 fromCam, s32 sligCam, s32 sligX, s32 sligY, s32 abeX, s32 abeY);
    // AO: where a Slig sliding to a stand at x, dx a frame, comes to rest (Slig::Motion_9_SlidingToStand slows it 2.125 a frame)
    static s32 SlideStopX(s32 x, s32 dxPerFrame);
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // (AO, saving them: the lever of what drops on the Slig as it comes after him, pulled from the cell he waits in)
    void SetSmashLever(u32 lever)
    {
        mSmashLever = lever;
    }

private:
    u32 mSlig;
    bool mLeft;
    u32 mSmashLever = 0;
    s32 mSmashPhase = 0;
    s32 mSmashWaits = 0;
    // (where the Slig was seen the time before, two frames back: how fast it slides)
    s32 mSmashLastX = -1;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mFromCam = -1;
    s32 mAwake = 0;
    s32 mEnterX = -1;
    s32 mFollowed = 0;
    std::unique_ptr<RunOffTask> mRun;
    s32 mHide = -1;
    s32 mWaited = 0;
    // (AO, saving them: where the Slig has been seen to walk, and how long it has stood with its back to the way he runs)
    s32 mSeenMin = 0;
    s32 mSeenMax = 0;
    s32 mStood = 0;
    // (AE: where the run off ends, at the foot of the hoist up to the cell to wait in; -1 not worked out, 0 none)
    s32 mRunTo = -1;
    std::unique_ptr<Task> mGo;
    TaskStep Seen(Bot& bot, const std::string& lastFailed);
};

} // namespace Bot
