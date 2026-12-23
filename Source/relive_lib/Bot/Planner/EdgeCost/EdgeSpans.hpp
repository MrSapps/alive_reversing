#pragma once

#include "../../Bot.hpp"
#include <vector>

namespace Bot {

// An awake Slig that has a sight of what runs in the open (SligAt::mSightDelay under World::kOutrunDelay): where it stands, and its screen
struct AwakeSlig final
{
    bool mHalf = false;
    s32 mY = 0;
    s32 mCamera = 0;
};

// What each way of a nav graph passes over, which depends on the graph only: worked out once, when the graph is first asked about, not
// again for every way the planner asks the cost of (what the rules look at in the world of the moment is asked as it was)
struct EdgeSpans final
{
    // A cell of the floor a running jump with a run-up goes up from: where it stands and its screen
    struct RunCell final
    {
        bool mHalf = false;
        s32 mY = 0;
        s32 mCamera = 0;
    };

    // The graph's (made at the first ask)
    static const EdgeSpans& Of(const PathKnowledge& know);

    // The x of each cell of floor a hop or running jump passes over (not over a meat saw's floor in AO: that is timed as a whole)
    const s32* HopCellsBegin(s32 edge) const;
    const s32* HopCellsEnd(s32 edge) const;
    // The cells of the run-up of a running jump up to a ledge: those in the open, as Bot::OpenRunUnderSligs counts them
    const RunCell* RunCellsBegin(s32 edge) const;
    const RunCell* RunCellsEnd(s32 edge) const;

    // Bot::OpenRunUnderSligs for this way, with the awake Sligs taken once
    s32 OpenRun(s32 edge, const std::vector<AwakeSlig>& sligs) const;
    // World::SweepOver among the drills of the world
    static bool DrillOver(const std::vector<const Entity*>& drills, const World& world, s32 x, s32 y, bool half);

    std::vector<u32> mHopFirst;
    std::vector<s32> mHopCells;
    std::vector<u32> mRunFirst;
    std::vector<RunCell> mRunCells;
};

} // namespace Bot
