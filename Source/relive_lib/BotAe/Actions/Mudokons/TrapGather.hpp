#pragma once
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them, the Brewery's path 5 (Zulag 6): the Mudokons told to follow ("all o' ya"), led up the lift to the cell mStage
// on the trap doors of switch mSwitch, and told to wait there for the lever under them (Domain's TrapGathers)
class TrapGatherTask final : public Task
{
public:
    TrapGatherTask(std::vector<u32> muds, s32 stage, s32 sw)
        : mMuds(std::move(muds))
        , mStage(stage)
        , mSwitch(sw)
    {
    }
    ~TrapGatherTask() override;
    std::string Name() const override
    {
        return "Lead " + std::to_string(mMuds.size()) + " Mudokons onto the trap doors of switch " + std::to_string(mSwitch);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::vector<u32> mMuds;
    s32 mStage;
    s32 mSwitch;
    // 0 tell them to follow, 1 lead them there, 2 wait said
    s32 mPhase = 0;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<GoToTask> mGo;
    std::map<u32, s32> mAsked;
    s32 mTries = 0;
    s32 mTalk = 0;
    s32 mTalkAt = 0;
    s32 mSettle = 0;
};

} // namespace BotAe
