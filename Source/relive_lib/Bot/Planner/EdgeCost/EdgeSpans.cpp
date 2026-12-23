#include "EdgeSpans.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../World.hpp"
#include <algorithm>

namespace Bot {

const EdgeSpans& EdgeSpans::Of(const PathKnowledge& know)
{
    if (know.mEdgeSpans)
    {
        return *know.mEdgeSpans;
    }
    const NavGraph& nav = know.mNav;
    const std::vector<NavEdge>& edges = nav.Edges();
    std::shared_ptr<EdgeSpans> spans = std::make_shared<EdgeSpans>();
    spans->mHopFirst.reserve(edges.size() + 1);
    spans->mRunFirst.reserve(edges.size() + 1);
    for (const NavEdge& e : edges)
    {
        spans->mHopFirst.push_back(static_cast<u32>(spans->mHopCells.size()));
        spans->mRunFirst.push_back(static_cast<u32>(spans->mRunCells.size()));
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        // The cells a hop or running jump passes over that are floor (as RefuseAHopOverCellsADrillIsOver looked for them)
        if ((e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && from.mHalf == to.mHalf && !GoToTask::AoHopOverSweep(nav, e))
        {
            const s32 cell = NavGraph::GridStep(from.mHalf);
            for (s32 x = std::min(from.mX, to.mX) + cell; x < std::max(from.mX, to.mX); x += cell)
            {
                if (nav.NodeAt(x, from.mY, from.mHalf, 10) >= 0)
                {
                    spans->mHopCells.push_back(x);
                }
            }
        }
        // The cells of the run-up of a running jump up to a ledge (as Bot::OpenRunUnderSligs looked for them)
        if (e.mKind == EdgeKind::eRunJump && to.mY < from.mY - 20)
        {
            const s32 takeoff = e.mX != 0 ? e.mX : from.mX;
            const s32 lo = std::min(from.mX, takeoff);
            const s32 hi = std::max(from.mX, takeoff);
            for (const NavNode& n : nav.Nodes())
            {
                if (n.mLine != from.mLine || n.mX < lo || n.mX > hi || n.mHidden || n.mHiddenStill)
                {
                    continue;
                }
                RunCell cellAt;
                cellAt.mHalf = n.mHalf;
                cellAt.mY = n.mY;
                cellAt.mCamera = nav.CameraOf(n.mX, n.mY - 5);
                spans->mRunCells.push_back(cellAt);
            }
        }
    }
    spans->mHopFirst.push_back(static_cast<u32>(spans->mHopCells.size()));
    spans->mRunFirst.push_back(static_cast<u32>(spans->mRunCells.size()));
    know.mEdgeSpans = spans;
    return *spans;
}

const s32* EdgeSpans::HopCellsBegin(s32 edge) const
{
    return mHopCells.data() + mHopFirst[edge];
}

const s32* EdgeSpans::HopCellsEnd(s32 edge) const
{
    return mHopCells.data() + mHopFirst[edge + 1];
}

const EdgeSpans::RunCell* EdgeSpans::RunCellsBegin(s32 edge) const
{
    return mRunCells.data() + mRunFirst[edge];
}

const EdgeSpans::RunCell* EdgeSpans::RunCellsEnd(s32 edge) const
{
    return mRunCells.data() + mRunFirst[edge + 1];
}

s32 EdgeSpans::OpenRun(s32 edge, const std::vector<AwakeSlig>& sligs) const
{
    s32 open = 0;
    for (const RunCell* cell = RunCellsBegin(edge); cell != RunCellsEnd(edge); cell++)
    {
        for (const AwakeSlig& slig : sligs)
        {
            if (slig.mHalf == cell->mHalf && std::abs(slig.mY - cell->mY) <= 30 && slig.mCamera == cell->mCamera)
            {
                open++;
                break;
            }
        }
    }
    return open;
}

bool EdgeSpans::DrillOver(const std::vector<const Entity*>& drills, const World& world, s32 x, s32 y, bool half)
{
    const s32 tall = half ? 30 : 60;
    for (const Entity* drill : drills)
    {
        const Entity& e = *drill;
        const s32 reach = e.mX2 - e.mX1 > e.mY2 - e.mY1 ? 20 : 11;
        if (e.mHalf != half || x < e.mX1 - reach || x > e.mX2 + reach || y - tall > e.mY2 || y < e.mY1)
        {
            continue;
        }
        const SweepAt* live = world.SweepOf(e.mId);
        if (world.SweepRuns(e) || (live && live->mPhase != 0))
        {
            return true;
        }
    }
    return false;
}

} // namespace Bot
