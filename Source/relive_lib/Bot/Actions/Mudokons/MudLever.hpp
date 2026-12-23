#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// A Mudokon that stands a cell from a lever: hello and work, said from within two cells of it, and it pulls it
// (Mudokon.cpp, Brain_4_ListeningToAbe: on work it pulls a lever a grid to either side of it)
class MudLeverTask final : public Task
{
public:
    // (caged, mode 1: one in a cage with its lever, told to follow him up to the bars first; mode 2: told from the
    // floor under its ledge, Domain::MudLevers)
    MudLeverTask(u32 mudId, u32 leverId, s32 mode = 0)
        : mMud(mudId)
        , mLever(leverId)
        , mCaged(mode == 1)
        , mUnder(mode == 2)
    {
    }
    std::string Name() const override
    {
        return "Have Mudokon#" + std::to_string(mMud) + " work Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    u32 mLever;
    bool mCaged = false;
    bool mUnder = false;
    std::unique_ptr<GoToTask> mGo;
    s32 mStart = -1;
    s32 mFrames = 0;
    s32 mWorkSaid = 0;
    s32 mHelloAt = -1000;
    s32 mFollowAt = -1000;
};

} // namespace Bot
