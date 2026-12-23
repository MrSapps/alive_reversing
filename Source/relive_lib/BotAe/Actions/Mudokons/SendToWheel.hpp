#pragma once
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class SendToWheelTask final : public Task
{
public:
    SendToWheelTask(u32 mudId, u32 wheelId)
        : mMud(mudId)
        , mWheel(wheelId)
    {
    }
    std::string Name() const override
    {
        return "Send Mudokon#" + std::to_string(mMud) + " to wheel #" + std::to_string(mWheel);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    u32 mWheel;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<RecruitTask> mRecruit;
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mLastX = 0;
    s32 mStill = 0;
    s32 mSaid = 0;
};

} // namespace BotAe
