#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Lure a Slog onto a mine (Domain::SlogMines): from the cell mBait on its screen a word that sets it after him, then a
// running jump over the mine and away (Domain::MineJump), and wait for the blast
class SlogMineTask final : public Task
{
public:
    SlogMineTask(u32 slog, u32 mine, s32 bait)
        : mSlog(slog)
        , mMine(mine)
        , mBait(bait)
    {
    }
    ~SlogMineTask() override;
    std::string Name() const override
    {
        return "Lure Slog #" + std::to_string(mSlog) + " onto Mine #" + std::to_string(mMine);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The mine it is lured onto: a Slog after him with that mine between it and him is the lure working
    u32 Mine() const
    {
        return mMine;
    }

private:
    u32 mSlog;
    u32 mMine;
    s32 mBait;
    std::unique_ptr<GoToTask> mGo;
    // 0 on the way to the cell, 1 the word said, 2 the jump made; AO, called from a floor over its own: 3 the chant made,
    // on the way down past the mine to the cell out of its blast
    s32 mPhase = 0;
    s32 mWaits = 0;
    // AO: frames stayed crouched since the mine went up (phase 3)
    s32 mAfterBlast = 0;
    // AO, run past by a ledge (Domain::SlogMineLedge), phases 10 on: the Slog's motion the step before, to see a leap of
    // its begin
    s32 mSlogMotion = -1;
    Domain::SlogLedge mLedge;
    s32 mLedgeDir = 0;
    TaskStep NextLedge(Bot& bot, const Domain::SlogLedge& ledge, const Entity& mine, s32 dir, const std::string& lastFailed);
};

} // namespace BotAe
