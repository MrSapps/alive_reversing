#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class SligDropTask final : public Task
{
public:
    SligDropTask(u32 lever, u32 slig, s32 door)
        : mLever(lever)
        , mSlig(slig)
        , mDoor(door)
    {
    }
    ~SligDropTask() override;
    std::string Name() const override
    {
        return "Drop Slig #" + std::to_string(mSlig) + " through the trap door";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // (AO, saving them) the lever is timed by the task's own Slig: another one of the door's floor is not it (0: one the
    // map does not know, as before)
    static bool Tracks(u32 seenId, u32 own, bool aoSaves)
    {
        return !aoSaves || seenId == 0 || seenId == own;
    }

private:
    u32 mLever;
    u32 mSlig;
    s32 mDoor;
    // (AO, saving them) the times its Slig turned at the door's end of its beat without having been on it, its facing, and
    // whether it was on it
    s32 mShortTurns = 0;
    s32 mFacing = -1;
    bool mBeenOn = false;
    s32 mFrames = 0;
    s32 mPulls = 0;
    s32 mAfter = 0;
    // Where the Slig was a frame ago, the frames a pull takes to open the door (measured on the first, 16 until
    // then), and the frame and the switch's value as the pull under way was begun
    s32 mLastX = 0;
    s32 mLastFrame = 0;
    s32 mDelay = 16;
    s32 mPulledAt = 0;
    s32 mWas = 0;
    // (AO, saving them) words said to wake the Slig asleep, and the frames to the next
    s32 mWakeWords = 0;
    s32 mWakeWait = 0;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

} // namespace BotAe
