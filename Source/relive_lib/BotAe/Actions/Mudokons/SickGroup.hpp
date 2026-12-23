#pragma once
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"

namespace BotAe {

// AE, saving them, the Brewery's path 9 (Zulag 11): the Mudokons gathered at the bottom of the lift each told to follow (the
// sick ones cured first), then Mudokon mLead rescued with them all following (Domain's SickGathers)
class SickGroupTask final : public Task
{
public:
    SickGroupTask(std::vector<u32> muds, u32 lead, u32 portal)
        : mMuds(std::move(muds))
        , mLead(lead)
        , mPortal(portal)
    {
    }
    ~SickGroupTask() override;
    std::string Name() const override
    {
        return "Lead " + std::to_string(mMuds.size()) + " Mudokons with Mudokon#" + std::to_string(mLead) + " to BirdPortal#" + std::to_string(mPortal);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::vector<u32> mMuds;
    u32 mLead;
    u32 mPortal;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<RescueTask> mRescue;
    std::map<u32, s32> mAsked;
    // (on the way, before the floor of the Sligs in the background: the ones that stopped following told again, so many times)
    s32 mRetold = 0;
};

} // namespace BotAe
