#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// The Slogs of a stretch of floor got to come after him (Domain, StepKind::eDrawSlogs): to a cell over their
// screen that they can't get at him in, and there until they are all on their way
class DrawSlogsTask final : public Task
{
public:
    DrawSlogsTask(u32 slog, s32 stand)
        : mSlog(slog)
        , mStand(stand)
    {
    }
    ~DrawSlogsTask() override;
    std::string Name() const override
    {
        return "Draw out Slog#" + std::to_string(mSlog);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlog;
    s32 mStand;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
};

} // namespace Bot
