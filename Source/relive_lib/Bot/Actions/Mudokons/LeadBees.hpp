#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// AO: with bees after him, to the cell `at` past the beast eating honey `honey`, at a run: they set upon it, and it gives
// the honey up (Domain: eLeadBees)
class LeadBeesTask final : public Task
{
public:
    LeadBeesTask(u32 honey, s32 at)
        : mHoney(honey)
        , mAt(at)
    {
    }
    ~LeadBeesTask() override;
    std::string Name() const override
    {
        return "Lead the bees past the beast at Honey#" + std::to_string(mHoney);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mHoney;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
};

} // namespace Bot
