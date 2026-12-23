#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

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
    // The UXB (still on) that a hop from fromX to toX goes over, or null
    static const UxbAt* Under(const World& world, s32 fromX, s32 toX, s32 y, bool half);
    // The first UXB (still on) that a hop or running jump among the first 40 edges of a way goes over, or null
    static const UxbAt* OnWay(const World& world, const NavGraph& nav, const std::vector<s32>& path);
    // Turn on one that is off instead (a trap for a Slig that walks over it)
    void Arm()
    {
        mArm = true;
    }
    // (armed for a Greeter: stayed by, not rolled off the floor as for a Slig)
    void ArmStay()
    {
        mArm = true;
        mArmStay = true;
    }
    bool Arming() const
    {
        return mArm;
    }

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
    // AE, saving them: done from a trap door beside it that a zone opens by turns (Domain::ZoneCycled): rolled onto it from
    // the cell before it as it shuts, slapped, and rolled on over the UXB before it opens again. DoorNext: its step, or
    // none (mKind eFailed with no text) when this isn't such a door.
    bool DoorNext(Bot& bot, const UxbAt& uxb, TaskStep& out);
    // AO: a UXB in sight of an awake Slig's beat (BeatWayTask::Guarded): done from the shadow nearest it, out of it only in the
    // frames the Slig's back is turned for the whole job there and back (BeatWayTask::SlapPoses, Unshot), and back in it after.
    // True when it gave the step. The Scrabanian Temple's path 1, UXB#7005 on Slig#7000's beat: "Wait for the Slig to go to the
    // left then lower down into the shadows ... disarm it and quickly roll right".
    bool GuardNext(Bot& bot, const UxbAt& uxb, TaskStep& out);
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

} // namespace BotAe
