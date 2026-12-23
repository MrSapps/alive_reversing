#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// AO: from the cell at, meat thrown over the screen's edge onto the floor of the Paramites by the hoist up of edge up, and
// at a run past them as they eat to that hoist, and up it (Domain: eMeatDash)
class MeatDashTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    MeatDashTask(s32 at, s32 up, u32 throwKind)
        : mAt(at)
        , mUp(up)
        , mThrow(throwKind)
    {
    }
    ~MeatDashTask() override;
    std::string Name() const override
    {
        return "Meat over to the Paramites and up the hoist";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mAt;
    s32 mUp;
    u32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell, 1 the throw, 2 till it is gone, 3 the run and up
    s32 mPhase = 0;
    s32 mWaits = 0;
};

} // namespace Bot
