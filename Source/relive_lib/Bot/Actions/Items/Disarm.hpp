#pragma once
#include "../TaskBase.hpp"

namespace Bot {

class GoToTask;

// Turn a UXB off: crouch a cell from it, facing it, and slap it as its light turns green
class DisarmTask final : public Task
{
public:
    // stand: the cell to do it from (-1: either side of it)
    DisarmTask(s32 x, s32 y, bool half, s32 stand = -1)
        : mX(x)
        , mY(y)
        , mHalf(half)
        , mStand(stand)
    {
    }
    ~DisarmTask() override;
    std::string Name() const override
    {
        return std::string(mArm ? "Arm" : "Disarm") + " the UXB at " + std::to_string(mX);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mX;
    s32 mY;
    bool mHalf;
    s32 mStand;
    bool mArm = false;
    bool mArmStay = false;
    s32 mArmWaits = 0;
    s32 mRollOffs = 0;
    std::unique_ptr<GoToTask> mGo;
    bool mWasGreen = true;
    // AO: the frame its light was last seen to go green (0: not seen), looked at on every turn
    u32 mGreenAt = 0;
    s32 mFrames = 0;
    s32 mSlaps = 0;
    s32 mBeamWaits = 0;
    // 1: guarded, 0: not (or given up), -1: not looked at yet
    s32 mGuard = -1;
    // The shadow cell he waits in, and whether he is out of it for the job
    s32 mWait = -1;
    bool mOut = false;
    s32 mGuardWaits = 0;
    s32 mWayTries = 0;
    s32 mBackFrames = 0;
    s32 mAborts = 0;
    std::unique_ptr<Task> mWay;
    // (the frame its light was last seen to go green, AE, for the door's window; the frame the roll onto it began; the
    // windows waited out)
    u32 mDoorGreenAt = 0;
    bool mDoorWasGreen = false;
    u32 mDoorRollAt = 0;
    s32 mDoorWaits = 0;
    bool mDoorOn = false;
    bool mDoorBack = false;
};

} // namespace Bot
