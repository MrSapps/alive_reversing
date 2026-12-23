#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A lever that wakes Fleeches pulled, and they shut in behind a gate two foot switches work (Domain::FleechPen):
// to the switch beyond the gate that opens it, by the way over the top with them after him, a cell off it toward
// the gate until all of them have come down on that side, and back through the gate over the switch that shuts it.
class FleechPenTask final : public Task
{
public:
    explicit FleechPenTask(u32 lever)
        : mLever(lever)
    {
    }
    ~FleechPenTask() override;
    std::string Name() const override
    {
        return "Lever #" + std::to_string(mLever) + ", and its Fleeches shut in";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    // 0 the lever, 1 to the switch that opens the gate, 2 until they are all on his side of it, 3 back through it
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mGate = -1;
    s32 mOpen = -1;
    s32 mShut = -1;
    std::vector<u32> mGroup;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

} // namespace BotAe
