#pragma once
#include "../TaskBase.hpp"
#include "../Scrabs/ScrabHunt.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class FleechLeadTask final : public Task
{
public:
    explicit FleechLeadTask(u32 lever)
        : mLever(lever)
    {
    }
    ~FleechLeadTask() override;
    std::string Name() const override
    {
        return "Fleeches let out with #" + std::to_string(mLever) + " and led to a Scrab";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    void Keep(Bot& bot, const std::set<s32>& edges);

    u32 mLever;
    // 0 the lever, 1 to the top of the next hoist on their way, 2 there until they come up it, 3 on ahead of them
    // to where they drop, 4 over, 5 to where he chants from, 6 there until they are down, 7 the Scrab
    s32 mPhase = 0;
    Domain::FleechLead mLead;
    // How many of the way's edges are behind him
    std::size_t mAt = 0;
    s32 mWaits = 0;
    s32 mClear = 0;
    Bot* mKept = nullptr;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<ScrabHuntTask> mHunt;
    s32 mReleads = 0;

public:
    static bool LeadsAgain(bool huntFailed, bool fled, s32 releads)
    {
        return huntFailed && fled && releads < 2;
    }
};

} // namespace BotAe
