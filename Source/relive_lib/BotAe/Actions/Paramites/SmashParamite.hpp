#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO: from the cell at by a lever, meat thrown under the thing it drops, and the lever pulled as a Paramite eats there
// (Domain: eSmashParamite)
class SmashParamiteTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    SmashParamiteTask(u32 lever, u32 paramite, s32 at, u32 throwKind)
        : mLever(lever)
        , mParamite(paramite)
        , mAt(at)
        , mThrow(throwKind)
    {
    }
    ~SmashParamiteTask() override;
    std::string Name() const override
    {
        return "Flatten Paramite#" + std::to_string(mParamite) + " with Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    u32 mParamite;
    s32 mAt;
    u32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    // 0 getting there, 1 the meat in hand, 2 thrown, 3 until it eats under the dropper, 4 the lever
    s32 mPhase = 0;
    s32 mWaits = 0;
};

} // namespace BotAe
