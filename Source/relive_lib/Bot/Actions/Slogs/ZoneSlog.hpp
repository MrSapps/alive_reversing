#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// AO: from the cell mFrom, crouched facing the Slog asleep mSlog (World::mAoSlogsAsleep), a grenade held mCook frames and rolled
// at it, then a roll away the other way, and until it is dead (Domain's ZoneSlogs)
class ZoneSlogTask final : public Task
{
public:
    ZoneSlogTask(u32 slog, s32 from, s32 cook)
        : mSlog(slog)
        , mFrom(from)
        , mCook(cook)
    {
    }
    ~ZoneSlogTask() override;
    std::string Name() const override
    {
        return "Roll a grenade at Slog#" + std::to_string(mSlog);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlog;
    s32 mFrom;
    s32 mCook;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell and down, 1 held, 2 thrown, 3 rolled away
    s32 mPhase = 0;
    s32 mWait = 0;
};

} // namespace Bot
