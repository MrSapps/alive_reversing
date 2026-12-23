#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A floor of Scrabs cleared with one of them: taken over from a ledge, it kills the other Scrabs (a howl gives it
// the power to spin, and what its box is on while it spins dies), stamps on the Fleeches, and is walked over the
// foot switch that shuts a gate behind it before it is let go
class ScrabRampageTask final : public Task
{
public:
    ScrabRampageTask(u32 scrab, s32 spot)
        : mScrab(scrab)
        , mSpot(spot)
    {
    }
    std::string Name() const override
    {
        return "Clear the floor with Scrab #" + std::to_string(mScrab);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mScrab;
    s32 mSpot;
    // 0 to the ledge, 1 chant, 2 hunt, 3 to the trap, 4 let go
    s32 mPhase = 0;
    s32 mFrames = 0;
    // The entity of the Scrab he is in
    u32 mSelf = 0;
    bool mCharged = false;
    s32 mAttacks = 0;
    // Fleeches that got away up a ledge, and runs made at one
    std::vector<u32> mLeft;
    s32 mFleechRuns = 0;
    // 0 not asked for, 1 asked, 2 howling
    s32 mHowl = 0;
    s32 mHowlWait = 0;
    s32 mStamps = 0;
    s32 mTrapX = 0;
    s32 mTrapSwitch = 0;
    // (save_all) It got shut in the trap with the floor not clear: let go, then failed
    bool mShutIn = false;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
