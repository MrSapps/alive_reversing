#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class ScrabPenTask final : public Task
{
public:
    ScrabPenTask(u32 lever, s32 feature, bool left)
        : mLever(lever)
        , mFeature(feature)
        , mLeft(left)
    {
    }
    ~ScrabPenTask() override;
    std::string Name() const override
    {
        return std::string("Shut the Scrabs in ") + (mLeft ? "left" : "right") + " of the gate";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    s32 mFeature;
    // The side the Scrabs are to be on
    bool mLeft;
    s32 mFrames = 0;
    s32 mHold = 0;
    bool mSaid = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<Task> mUse;
    // AE, saving them: the Scrab taken over and walked to its side of the gate (Park). 0 not looked at, 1 to where the
    // way to the lever goes onto its floor, 2 chant, 3 walk it, 4 let it go, 5 on to the lever at a run, 6 pull at
    // once, 7 on the way, 8 done with
    bool Park(Bot& bot, const std::string& lastFailed, const NavFeature& gate, s32 at, s32 shutValue, TaskStep& out);
    bool ClimbFoot(Bot& bot, s32 at);
    static const ScrabAt* FloorScrab(Bot& bot);
    s32 mPark = 0;
    s32 mParks = 0;
    s32 mParkFrames = 0;
    s32 mParkStill = 0;
    s32 mParkLastX = 0;
    s32 mParkFrom = -1;
    s32 mParkJump = -1;
    bool mParkJumped = false;
    // (AE, saving them: mParkJump is a hop from where he stands, not a run jump)
    bool mParkHop = false;
    // (and the howl it is off at seen: waiting for him to stand, the chant over, to hop)
    bool mParkHopWait = false;
    // (AE, saving them, by the hop: the Scrab walked to the lever's end of its floor and let go there, and the hop
    // made as it walks back away from where he comes down, mParkLandX; mParkAwayFrames counts the wait for that)
    bool mParkFar = false;
    s32 mParkLandX = 0;
    s32 mParkAwayFrames = 0;
    s32 mParkTakeoff = 0;
    bool mParkLeft = false;
    bool mPullAtOnce = false;
    std::unique_ptr<GoToTask> mParkGo;
    // After the run jump, down on the Scrab's floor: 9 chant until it howls, 10 to the foot of the hoist up to the
    // lever's ledge, 11 chant there until it howls afresh, 12 up (Park). The hoist's foot and the way it is faced.
    s32 mClimbFoot = -1;
    bool mClimbLeft = false;
    s32 mFreezeFrames = 0;
    s32 mFreezePrev = -1;
    // Then, with the drills over the gate's Mudokons close to them: away from the screen by a lift and back, which puts
    // them back up (Drill::VScreenChanged). 0 not looked at, 1 down, 2 back, 3 done with.
    bool ResetDrills(Bot& bot, const NavFeature& gate, TaskStep& out);
    s32 mReset = 0;
    s32 mResetFrom = -1;
    s32 mResetTo = -1;
    std::unique_ptr<GoToTask> mResetGo;
};

} // namespace BotAe
