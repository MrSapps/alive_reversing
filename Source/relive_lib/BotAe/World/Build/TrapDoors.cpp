#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"
#include <set>

namespace BotAe {

// Each walk or roll onto a trap door gets the fall through it as a way of its own.
void NavGraph::MakeTheFallThroughATrapDoorAWayOfItsOwn(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    making.mMade = edges.size();
    std::size_t& made = making.mMade;
    for (std::size_t i = 0; i < made; i++)
    {
        const s32 trap = mNodes[edges[i].mTo].mTrapDoor;
        if (trap < 0 || mNodes[edges[i].mFrom].mTrapDoor == trap || edges[i].mFeature >= 0 || (edges[i].mKind != EdgeKind::eWalk && edges[i].mKind != EdgeKind::eRoll))
        {
            continue;
        }
        edges[i].mFeature = trap;
        const NavNode over = mNodes[edges[i].mTo];
        FallThroughATrapDoor(making, edges[i].mFrom, over, trap, edges[i].mLeft);
    }
}

// A fall or a hoist down onto a trap door that would kill him through it waits until the door is shut.
void NavGraph::MakeWaysOntoATrapDoorWaitForItToBeShut(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    std::size_t& made = making.mMade;

    // (only onto a door whose way down through it would kill: through one that is safe to fall through, landing on
    // it open is the way down. And only a fall or a hoist down onto it: a hop or a jump onto one is how the way
    // down through it is taken, the Mudomo vault's path 12 hop onto the door at 687,660.)
    std::set<s32> safeThrough;
    for (const NavEdge& e : edges)
    {
        if (e.mKind == EdgeKind::eFall && mNodes[e.mFrom].mTrapDoor >= 0 && e.mFeature == mNodes[e.mFrom].mTrapDoor)
        {
            safeThrough.insert(e.mFrom);
        }
    }
    for (std::size_t i = 0; i < made; i++)
    {
        NavEdge& e = edges[i];
        const s32 trap = mNodes[e.mTo].mTrapDoor;
        if (trap >= 0 && mNodes[e.mFrom].mTrapDoor != trap && e.mFeature < 0 && mInput.mFeatures[trap].mSwitch > 1 && safeThrough.count(e.mTo) == 0 &&
            (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown))
        {
            e.mOnTrap = trap;
        }
    }
}

// Standing on a trap door: the fall through it, from each cell on one.
void NavGraph::MakeTheFallThroughEachTrapDoorFromItself(Making& making)
{
    for (std::size_t i = 0; i < mNodes.size(); i++)
    {
        const NavNode& n = mNodes[i];
        if (n.mTrapDoor >= 0)
        {
            FallThroughATrapDoor(making, static_cast<s32>(i), n, n.mTrapDoor, false);
        }
    }
}

} // namespace BotAe
