#pragma once
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them, the Brewery's path 9 (Zulag 11): a sick pair on a floor beside the lift, cured and told to follow, ridden
// down the lift with him to the cell mStage, told to wait there, and he rides back up to the lift's top cell mTop for the
// next ring (Domain's SickGathers)
class SickGatherTask final : public Task
{
public:
    SickGatherTask(std::vector<u32> muds, s32 stage, s32 top)
        : mMuds(std::move(muds))
        , mStage(stage)
        , mTop(top)
    {
    }
    ~SickGatherTask() override;
    std::string Name() const override
    {
        std::string names;
        for (const u32 id : mMuds)
        {
            names += " #" + std::to_string(id);
        }
        return "Bring the sick Mudokons" + names + " down the lift";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::vector<u32> mMuds;
    s32 mStage;
    s32 mTop;
    // 0 cure them and tell them to follow, 1 lead them down, 2 wait said, 3 back up alone
    s32 mPhase = 0;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<GoToTask> mGo;
    s32 mTries = 0;
    s32 mTalk = 0;
    s32 mTalkAt = 0;
};

} // namespace BotAe
