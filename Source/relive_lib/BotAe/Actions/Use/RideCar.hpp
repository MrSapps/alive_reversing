#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Get into a mine car, drive it to a cell and get out. A direction held carries the car on round corners, up
// walls and along ceilings, so it is driven by holding the way that moves it nearer and, where that does
// nothing, trying the others in turn.
class RideCarTask final : public Task
{
public:
    RideCarTask(u32 car, s32 dest)
        : mCar(car)
        , mDest(dest)
    {
    }
    ~RideCarTask() override;
    std::string Name() const override
    {
        return "Ride mine car #" + std::to_string(mCar);
    }
    // Walking out to get a Slig to come after him, or back to the car from it: it is meant to see him
    bool Luring() const
    {
        return mLurePhase == 1 || mLurePhase == 2 || mLurePhase >= 4;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mCar;
    s32 mDest;
    std::unique_ptr<GoToTask> mGo;
    s32 mSteps = 0;
    s32 mEnters = 0;
    // The key held, and how many steps it has moved nothing
    u32 mKey = 0;
    s32 mStill = 0;
    s32 mLastX = 0;
    s32 mLastY = 0;
    // The keys that did nothing where the car now stands
    std::vector<u32> mDud;
    // The way the car last went: not straight back that way while anything else moves it
    u32 mWent = 0;
    s32 mExits = 0;
    // With Mudokons to save, one on the car's floor ahead is not run over: stopped short of it (and of a UXB by it),
    // out, the UXB turned off, the Mudokon led back behind the car, and in again
    u32 mAhead = 0;
    std::vector<u32> mAheadGroup;
    u32 mAheadUxb = 0;
    s32 mAheadDir = 0;
    s32 mAsideExits = 0;
    s32 mUxbHeld = 0;
    // With Mudokons to save, a Slig that never leaves their screen is got to come after him and run over (the
    // walkthrough: "get the Slig's attention and run back out ... jump into the mine car and crush him when he
    // appears"): 1 out to where it sees him, 2 back into the car, 3 waiting in it and running it over
    s32 mLurePhase = 0;
    s32 mLureDir = 0;
    s32 mLureY = 0;
    s32 mLureFrames = 0;
    s32 mLureTries = 0;
    s32 mLureCam = -1;
    std::unique_ptr<Task> mLureDisarm;
    std::unique_ptr<Task> mAside;
    std::vector<u32> mLed;
    // AE, saving them: the floor it is to get to is under the ceiling it hangs from: dropped onto it, onto the Slig there
    bool DropStep(Bot& bot, const Entity& car, s32 x, s32 y, bool moved, s32 goingX, TaskStep& step);
    std::vector<s32> mDropCells;
    bool mDropped = false;
    s32 mDropWaits = 0;
    // The frames waited in it for an alarm to stop before getting out by a Mudokon ahead
    s32 mAlarmHeld = 0;
    s32 mDropSligX = 1 << 30;
    // ... stuck on a wall over it, dropped from there and ridden on; done with
    bool mDropFixed = false;
    bool mDropDone = false;
    s32 mDropPush = 0;
    // The frames waited in it, stopped short of a Mudokon, for a Slig between them to come near enough to run over
    s32 mSquishWaits = 0;
    // AE, saving them: a ride that begins with Sligs of its track alive is not ended till they are seen gone (research/ae_mines5_plan.md
    // 15.1): one pass over their beat to the last safe cell short of what lies behind it, first onto the first screen, in it, out of
    // the alarm. Phases: 0 none, 1 stopped on the first screen, the alarm waited out, 2 the pass (key held), 3 rolling to a stop at the end of
    // it, 4 back over the beat to where it began
public:
    enum class PassPhase
    {
        eNone,
        eAlarm,
        ePass,
        eRoll,
        eBack,
    };
    PassPhase PassPhaseNow() const
    {
        return mPass;
    }
    s32 PassHoldTo() const
    {
        return mPassHoldTo;
    }

private:
    // Whether a Slig of the track [lo, hi] along the car's floor lives
    static bool SligOfTrack(const Bot& bot, const Entity& car, s32 y, s32 lo, s32 hi);
    // The place to let go of the key to stop on the last safe cell short of what lies behind the Sligs ahead (a Mudokon, a UXB, a beam),
    // given the car at x going dir; false when no Slig of the track lives or the cell is not on
    bool PassBegin(const Bot& bot, const Entity& car, s32 x, s32 y, s32 dir);
    // The key to hold along the pass, the step of it, or none
    TaskStep PassStep(Bot& bot, s32 x, s32 y, bool moved);
    PassPhase mPass = PassPhase::eNone;
    bool mPassSpent = false;
    s32 mPassDir = 0;
    s32 mPassFrom = 0;
    s32 mPassHoldTo = 0;
    s32 mPassTries = 0;
    s32 mPassAlarmHeld = 0;
    s32 mPassStill = 0;
};

} // namespace BotAe
