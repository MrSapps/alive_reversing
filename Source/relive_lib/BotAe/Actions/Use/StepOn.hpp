#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Onto a foot switch's cell so that its switch turns over: off it first if he stands on it.
class StepOnTask final : public Task
{
public:
    // want: the switch as the plan has it after (-1: turned over from what it is when this starts). Done as soon
    // as it is: a run that ends on the plate has stepped on it already.
    StepOnTask(u32 plate, s32 on, s32 want = -1)
        : mPlate(plate)
        , mOn(on)
        , mWant(want)
    {
    }
    ~StepOnTask() override;
    std::string Name() const override
    {
        return "Step on foot switch #" + std::to_string(mPlate);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mPlate;
    s32 mOn;
    s32 mWant;
    s32 mPhase = 0;
    s32 mWas = -1;
    s32 mWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
