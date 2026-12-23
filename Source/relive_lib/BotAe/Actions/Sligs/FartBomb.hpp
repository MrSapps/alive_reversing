#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A Brew drunk at the machine, the fart it gives taken over and flown to a mine or a Slig (FartFlight), and set
// off there
class FartBombTask final : public Task
{
public:
    // The second failed walk to the perch ends the task
    static bool FailedWalkEnds(s32 fails)
    {
        return fails >= 2;
    }
    // brew 0: with the Brew he has in him, from the cell "from"
    // brew kFlyFrom: flown from the cell from with the Brew he has (Domain's fart from anywhere at a Slig)
    static constexpr u32 kFlyFrom = 0xFFFFFFFFu;
    FartBombTask(u32 target, u32 brew, s32 from = -1)
        : mTarget(target)
        , mBrew(brew)
        , mFrom(from)
    {
    }
    ~FartBombTask() override;
    std::string Name() const override
    {
        return "Fly a fart to #" + std::to_string(mTarget);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mBeamWaits = 0;
    u32 mTarget;
    u32 mBrew;
    s32 mFrom;
    // Where the fart waits for a flying Slig: the end of its track nearest to where it was made
    s32 mParkX = 0;
    s32 mParkY = 0;
    bool mParked = false;
    // (the ride off the screen and back is the one before a call)
    bool mCallNext = false;
    // (where they are left; 11 telling them to follow first)
    s32 mRidePark = -1;
    // Parked between two flying Sligs' tracks, to get both
    bool mBoth = false;
    s32 mSinceBlast = 0;
    // 0 to the machine and drink, 1 fart, 2 chant, 3 fly, 4 chant it off, 5 wait for Abe
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mFarts = 0;
    s32 mDrinks = 0;
    s32 mAfter = 0;
    std::vector<std::pair<s32, s32>> mWay;
    std::size_t mCorner = 0;
    s32 mFlownLog = 0;
    s32 mCornerBest = 100000;
    s32 mCornerStall = 0;
    // (frames until the way to what it is for may be found again from where the fart is)
    s32 mRerouted = 0;
    s32 mLift = 0;
    s32 mSligWaits = 0;
    bool mPerched = false;
    // (the walks to the perch that failed)
    s32 mPerchFails = 0;
    bool mClimbed = false;
    std::unique_ptr<GoToTask> mUp;
    bool mShort = false;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
