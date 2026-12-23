#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// AO: meat thrown from the cell at to draw a Paramite off the corner of its floor, and until it is after it
// (Domain: eMeatCorner, World::ParamiteCornerSwitch)
class MeatCornerTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left; from bit 8 up the side of the corner
    MeatCornerTask(u32 paramite, s32 at, u32 throwKind)
        : mParamite(paramite)
        , mAt(at)
        , mThrow(throwKind)
    {
    }
    ~MeatCornerTask() override;
    std::string Name() const override
    {
        return "Meat to draw Paramite#" + std::to_string(mParamite) + " off its corner";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mParamite;
    s32 mAt;
    u32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 getting there, 1 the meat in hand, 2 thrown, 3 until it is after it
    s32 mPhase = 0;
    s32 mWaits = 0;
};

} // namespace Bot
