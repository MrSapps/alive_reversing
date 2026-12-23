#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A lever, and at once through what the trap door it opens lets through before that shuts by itself
// (StepKind::eTimedDoor): the lever, then the way to the far end of that edge at a run, with what is quick taken
// for cheap (Bot::TimedRun)
class TimedDoorTask final : public Task
{
public:
    TimedDoorTask(u32 lever, s32 want, s32 edge)
        : mLever(lever)
        , mWant(want)
        , mEdge(edge)
    {
    }
    ~TimedDoorTask() override;
    std::string Name() const override
    {
        return "Use #" + std::to_string(mLever) + " and through at once";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AO: the way (-1 left, 1 right) a ring pulled from useNode is to be faced and run as he lands, for edge, the crossing
    // of the trap door it opens: where that starts along the same floor a cell or more off; 0 otherwise. The door is open
    // some 38 frames from the grab (TrapDoor: opening, 20 open, closing), and the fall, landing and a turn eat 30 of them.
    static s32 LandRunWay(const NavGraph& nav, s32 useNode, s32 edge);
    // AO: node is through the trap door that edge crosses: under that door's floor, no lower than the crossing lands, and
    // not far off along. Run through it, he comes down further out than the walk off the edge is drawn to, maybe on a ledge.
    static bool ThroughDoor(const NavGraph& nav, s32 edge, s32 node);

private:
    u32 mLever;
    s32 mWant;
    s32 mEdge;
    std::unique_ptr<Task> mUse;
    std::unique_ptr<GoToTask> mGo;
    bool mPulled = false;
    // Frames waited for a drill to be clear of where he lands
    s32 mDrillWaits = 0;
    // AE save_all: where his way off a drill's floor he is dropped onto ends (-1: none): gone on to with no stop
    s32 mOut = -1;
    // The frames from the press under a ring to his feet on the floor its trap door drops him to (measured, 100 down)
    static const s32 kRingDropFrames = 30;
    // And from his feet there to rolling on (turned and crouched), about
    static const s32 kRingTurnFrames = 35;
};

} // namespace BotAe
