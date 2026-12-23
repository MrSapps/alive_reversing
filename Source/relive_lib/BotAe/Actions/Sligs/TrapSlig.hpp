#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A Slig walks a floor under a drill that comes down once when its ring is pulled: the ring is pulled as the Slig
// walks in under it
class TrapSligTask final : public Task
{
public:
    TrapSligTask(u32 ringId, u32 drillId)
        : mRing(ringId)
        , mDrill(drillId)
    {
    }
    std::string Name() const override
    {
        return "Drop Drill#" + std::to_string(mDrill) + " on the Slig";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The ring and the drill to do it with for a Slig, where the ring is pulled from a floor the Slig isn't on
    static bool Find(const NavGraph& nav, const World& world, const SligAt& slig, u32& ring, u32& drill);

private:
    // With Mudokons to save, a blind one under the drill is called out from under it first: from the ring, while
    // the Slig is off past the drills, and told to wait once it is clear. True while that is going on.
    bool CallMudOff(Bot& bot, s32 x1, s32 x2, const SligAt* slig, TaskStep& step);

    u32 mRing;
    u32 mDrill;
    std::unique_ptr<GoToTask> mGo;
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mPulls = 0;
    s32 mLastX = 0;
    s32 mCallWaits = 0;
    s32 mSinceLine = 1000;
    bool mSaidHello = false;
    // The one called, until it has been told to wait
    u32 mCalled = 0;
};

} // namespace BotAe
