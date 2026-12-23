#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them (Domain's eHangDrillSlig): from the foot of a ledge up the hoist mHoist to hang from it; up as Slig
// mSlig is about to turn its back, turned, and the hop mHop over to hang from the end of its floor; hung there until it
// is about to turn its back again, up, and lever mLever pulled: the drill it drops comes down on the Slig before it has
// turned round. Measured (Bonewerkz' path 3, Secret 24): it stands 55 frames facing him, turns in 9, stands 30 with its
// back to him; up from hanging takes 23 frames, the pull 15 more and the drill 5: up 2 frames before it turns, it died
// as it turned back. Up from the first ledge 10 frames before it turns, he hung from its floor's end as it turned back.
class HangDrillSligTask final : public Task
{
public:
    HangDrillSligTask(u32 lever, u32 slig, s32 hop, s32 hoist)
        : mLever(lever)
        , mSlig(slig)
        , mHop(hop)
        , mHoist(hoist)
    {
    }
    ~HangDrillSligTask() override;
    std::string Name() const override
    {
        return "Drop the drill of Lever#" + std::to_string(mLever) + " on Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Up on the Slig's floor or about to be (the flee from a Slig next to him is not for then)
    bool Exposed() const
    {
        return mPhase >= 3;
    }

private:
    u32 mLever;
    u32 mSlig;
    s32 mHop;
    s32 mHoist;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the foot of the ledge, 1 up to hang, 2 hung there, 3 up and turned, 4 the hop, 5 hung from its floor, 6 up,
    // 7 the lever pulled
    s32 mPhase = 0;
    s32 mWaits = 0;
};

} // namespace BotAe
