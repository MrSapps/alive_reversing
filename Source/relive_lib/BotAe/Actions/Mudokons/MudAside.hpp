#pragma once
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO, saving them: Mudokon mMud told to follow, led to the cell mStage out of the reach of a blast planned by it, and told
// to wait (Domain's BlastAsides, Key::Aside)
class MudAsideTask final : public Task
{
public:
    MudAsideTask(u32 mud, s32 stage)
        : mMud(mud)
        , mStage(stage)
    {
    }
    ~MudAsideTask() override;
    std::string Name() const override
    {
        return "Lead Mudokon#" + std::to_string(mMud) + " out of a blast";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    s32 mStage;
    // 0 tell it to follow, 1 lead it there, 2 wait said
    s32 mPhase = 0;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<GoToTask> mGo;
    s32 mAsked = 0;
    s32 mTalked = 0;
    s32 mTalkAt = 0;
    s32 mSettle = 0;
};

} // namespace BotAe
