#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// AE, a run that saves Mudokons: the running jumps over the lever's mines that the generic ones miss.
void NavGraph::AddRunningJumpsOverTheMinesOfTheSecondZulag(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& dir = making.mDir;

    // (AE, saving them, Zulag 2: the run left from the lever over the mines of 2100..2149 and 1975..2024 at a run, no
    // stand on that row: a running jump off at 2162, the cell past the mine of 2125, down at 2062 between the two rows,
    // and from the run he lands in the next off at 2037 and down at 1937 (a running jump is begun at the cell he is on
    // when the run takes the hop, and is in the air four cells, NavGraph::AddRunJumps). The only way over was the hop
    // from a stand at 2162, and the flying Sligs' grenades set the mine of 2125 off by him every time.)
    if (mInput.mIsAe && mInput.mSaves && mInput.mZulag2 && dir < 0 && !n.mHalf && std::abs(n.mY - 1240) <= 5)
    {
        for (const auto& j : kZulag2Jumps)
        {
            const s32 to = NodeOnLine(n.mLine, j[2]);
            if (std::abs(n.mX - j[0]) <= 2 && to >= 0 && std::abs(mNodes[to].mX - j[2]) <= 2 && !mNodes[to].mHazard && !n.mHazard)
            {
                AddEdge(edges, from, to, EdgeKind::eRunJump, kRunJumpCost, -1, true);
                edges.back().mX = j[1];
            }
        }
    }
}

// AE, a run that saves Mudokons: the same running jumps from a cell on into the run-up, where that cell is a cover
// from the Sligs.
void NavGraph::AddRunningJumpsFromACoverBackIntoTheRunUp(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& dir = making.mDir;
    std::size_t& runJumpsFrom = making.mRunJumpsFrom;

    // (AE, in a run that saves Mudokons: the same running jumps from a cell on into the run-up, where that cell is in
    // a cover from the Sligs in the background: he waits there, hidden, and runs from there. Measured in Necrum's path
    // 2, Secret 11, "run one step and jump across the gap": from a stand at 1262,1780 in the tall pipe's cover, run
    // held four frames then hop, he is off at 1312 and down at 1412, as from 1237, which is in the open.)
    if (mInput.mIsAe && mInput.mSaves && !n.mHalf)
    {
        const s32 nearX = n.mX + dir * GridStep(n.mHalf);
        const s32 near = NodeOnLine(n.mLine, nearX);
        const std::size_t added = edges.size();
        for (std::size_t k = runJumpsFrom; near >= 0 && std::abs(mNodes[near].mX - nearX) <= GridStep(n.mHalf) / 2 && mNodes[near].mZCover && !mNodes[near].mHazard && k < added; k++)
        {
            const NavEdge e = edges[k];
            if (e.mKind == EdgeKind::eRunJump && e.mFrom == from && e.mFeature < 0 && e.mWell < 0 && e.mCost < 400 && e.mTo != near && (e.mX - nearX) * dir >= GridStep(n.mHalf))
            {
                edges.push_back(e);
                edges.back().mFrom = near;
                edges.back().mCost = e.mCost + 1;
            }
        }
    }
}

} // namespace BotAe
