#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Leave the path by one of the nav graph's exits
class ExitTask final : public Task
{
public:
    explicit ExitTask(s32 exitIdx)
        : mExit(exitIdx)
    {
    }
    std::string Name() const override
    {
        return "Exit " + std::to_string(mExit);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    s32 ExitIndex() const
    {
        return mExit;
    }

private:
    s32 mExit;
    std::unique_ptr<GoToTask> mGo;
    bool mArrived = false;
    s32 mTries = 0;
    s32 mGhostWaits = 0;
    // A bird portal: the way to where it is chanted open from, and the chants made
    std::unique_ptr<GoToTask> mPortalGo;
    bool mAtChant = false;
    s32 mPortalChants = 0;
    // (AO: a bird portal gone into at a running jump from three cells off: stepped back a cell for its run up)
    bool mPortalRunUp = false;
    s32 mStartPath = -1;
    s32 mStartLevel = -1;
};

} // namespace BotAe
