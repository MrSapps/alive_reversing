#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// AO: a rock thrown from a cell at a honey sack hung over honey the beast eats, and off that screen at a run from the bees
// that come out of it: they set upon the beast on their way, and it gives the honey up (Domain: eKnockSack). Paramonia's
// path 2: "Toss a rock into the bee hive then run to the right".
class KnockSackTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    KnockSackTask(u32 sack, s32 at, s32 throwKind)
        : mSack(sack)
        , mAt(at)
        , mThrow(throwKind)
    {
    }
    ~KnockSackTask() override;
    std::string Name() const override
    {
        return "Knock down HoneySack#" + std::to_string(mSack);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSack;
    s32 mAt;
    s32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 getting there, 1 the rock in hand, 2 thrown, 3 off at a run, 4 waiting the bees out
    s32 mPhase = 0;
    s32 mWaits = 0;
};

} // namespace Bot
