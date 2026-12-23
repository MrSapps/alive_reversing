#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// The walks, rolls, falls, running jumps and hops from the cell, to the left and to the right.
void NavGraph::MakeTheWaysFromACellInBothDirections(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;

    for (s32 dir = -1; dir <= 1; dir += 2)
    {
        making.mDir = dir;
        making.mLeft = dir < 0;
        making.mNx = StepX(n.mX, dir, n.mHalf);
        s32& nx = making.mNx;
        AddARollOutFromUnderALowCeilingIntoARunningJump(making);
        // A wall that stops short of the floor lets a roll through
        if (WallBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf, n.mHalf ? 10 : 20))
        {
            continue;
        }
        making.mStandingWall = WallBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf, n.mHalf ? 25 : 50);
        bool& standingWall = making.mStandingWall;

        making.mFy = 0;
        s32& fy = making.mFy;
        making.mNearLine = FloorNear(nx, n.mY, n.mHalf, step / 2 + 2, &fy);
        s32& nearLine = making.mNearLine;
        LookForTheFloorFurtherOffWhereTheScreenEnds(making);
        if (nearLine >= 0)
        {
            AddAWalkOrARollToTheNextCell(making);
        }
        else if (!(standingWall && !n.mLow && HoistTopAt(n)))
        {
            AddWaysOffTheEndOfTheFloor(making);
        }

        if (n.mLow)
        {
            continue;
        }
        making.mRunJumpsFrom = edges.size();
        AddRunJumps(edges, from, dir);
        AddRunJumps(edges, from, dir, true);
        AddRunningJumpsOverTheMinesOfTheSecondZulag(making);
        AddRunningJumpsFromACoverBackIntoTheRunUp(making);
        AddWellRunJump(edges, from, dir);
        AddLedgeCatches(edges, from, dir);

        AddHopsOverAGapToALedgeOnTheFarSide(making);
        AddHopsOffTheEndOfTheFloorDown(making);
        AddHopsOverAGapOrAHazard(making);
    }
}

// From every cell: the walks, rolls, falls, jumps and hops to other cells, and the hoists, lifts, doors, wells,
// portals and exits there.
void NavGraph::MakeTheWaysFromEveryCell(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    for (std::size_t i = 0; i < mNodes.size(); i++)
    {
        const NavNode& n = mNodes[i];
        const s32 from = static_cast<s32>(i);
        const s32 step = GridStep(n.mHalf);
        // (a cell with a mine in it is floor like any other once the mine is blown up: its edges are made, and
        // marked below as waiting for that)
        if (n.mHazard && n.mClear < 0)
        {
            continue;
        }

        making.mCell = &n;
        making.mFrom = from;
        making.mStep = step;
        MakeTheWaysFromACellInBothDirections(making);
        // (low only for a drill that goes by over his head, with no ceiling there: he can stand while it is away,
        // and a hoist up from there is taken then, GoToTask. Bonewerkz' path 4, the boilers' shaft: "cross over
        // at the bottom ... climbing up the right side of the drills", the hoist at 662,1239 by the drill of
        // 500..651.)
        const bool sweptLow = n.mLow && n.mSweepHigh >= 0 && !CeilingOver(n.mX, n.mY, n.mHalf);
        if (n.mLow && !sweptLow)
        {
            // (the way out of a path can be a crawl: Mines path 6)
            s32 exitIdx = -1;
            if (FeatureAt(FeatureKind::ePathExit, n.mX, n.mY, n.mHalf, &exitIdx) || FeatureAt(FeatureKind::ePathExit, n.mX, n.mY - 20, n.mHalf, &exitIdx))
            {
                mExits.push_back({from, exitIdx});
            }
            continue;
        }

        making.mFeatureIdx = -1;
        AddAHoistUp(making);
        if (sweptLow)
        {
            // (a teleporter there all the same: a drill that goes by over it is waited for as for a walk. Zulag
            // 10's at 2787,720, the way down for the Slig that turns off the last electric wall.)
            AddTeleportEdges(edges, from);
            continue;
        }
        AddAHoistDown(making);
        AddTheRidesOfALift(making);
        AddADoor(making);
        AddTheWaysThroughAWell(making);
        AddTeleportEdges(edges, from);

        AddHopsIntoABirdPortal(making);
        AddAPathExitHere(making);
    }
}

// Every level loader is a way out of the path, from no cell.
void NavGraph::MakeTheLevelLoadersWaysOut(Making& making)
{
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        if (mInput.mFeatures[i].mKind == FeatureKind::eLevelLoader)
        {
            mExits.push_back({-1, static_cast<s32>(i)});
        }
    }
}

} // namespace BotAe
