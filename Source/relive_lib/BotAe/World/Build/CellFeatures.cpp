#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// Up: a hoist a little above the floor, pulled up onto the floor over it.
void NavGraph::AddAHoistUp(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& featureIdx = making.mFeatureIdx;

    // Up: the hoist is looked for a little above the floor
    // (AE, a run that saves Mudokons: or one that ends just over his head, which he jumps up into: rising, he catches
    // one he is in, Abe's Motion_14_HoistIdle, 8 a frame up from his feet. The Mines' path 5, the way back up out of Secret 10:
    // the hoist of 2700..2724,100..182 over the ledge at 2712,200, "Go back through the door, climb up and roll back
    // to the right".)
    // (at full scale only: at half he rises half as far. FeeCo's executive offices, path 11: the hoist of 879..892,328..374
    // over the floor at 886,389 was jumped at in place under a flying Slig, never caught, until the hoist was banned
    // and the jump the guide has, "jump up to the top level across the middle", was taken)
    if (FeatureAt(FeatureKind::eHoist, n.mX, n.mY - 10, n.mHalf, &featureIdx) ||
        (mInput.mIsAe && mInput.mSaves && !n.mHalf && FeatureAt(FeatureKind::eHoist, n.mX, n.mY - 20, n.mHalf, &featureIdx)))
    {
        s32 fy = 0;
        const s32 above = FloorAbove(n.mX, n.mY, n.mHalf, 20, &fy);
        if (above >= 0)
        {
            AddEdge(edges, from, NodeOnLine(above, n.mX), EdgeKind::eHoistUp, kHoistCost, featureIdx, mInput.mFeatures[featureIdx].mDir == 0);
        }
    }
}

// Down: a hoist a little under the floor, let go of onto the floor under it (or into a well).
void NavGraph::AddAHoistDown(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& featureIdx = making.mFeatureIdx;

    // Down: looked for a little under it
    if (FeatureAt(FeatureKind::eHoist, n.mX, n.mY + 16, n.mHalf, &featureIdx))
    {
        s32 fy = 0;
        const s32 below = FloorBelow(n.mX, n.mY + 20, n.mHalf, &fy);
        // (let go over a well he falls into it: Necrum's path 2, down the shaft at 62,620)
        s32 airWell = WellInFall(n.mX, n.mY, below >= 0 ? fy : n.mY + 2000, n.mHalf);
        // (and straight down into one that stands on the floor under him, its box reaching well up from that
        // floor: the Mudomo vault's path 12, down the shaft at 437,460 into the well at 437,1500)
        for (std::size_t i = 0; airWell < 0 && below >= 0 && i < mInput.mFeatures.size(); i++)
        {
            const NavFeature& w = mInput.mFeatures[i];
            if ((w.mKind == FeatureKind::eWellLocal || w.mKind == FeatureKind::eWellExpress) && w.mHalf == n.mHalf && n.mX >= w.mX1 && n.mX <= w.mX2 && w.mY1 > n.mY + 30 && w.mY1 <= fy - 15 && w.mY2 >= fy - 5)
            {
                airWell = static_cast<s32>(i);
            }
        }
        if (airWell >= 0)
        {
            AddWellEdges(edges, from, airWell, EdgeKind::eHoistDown, kHoistCost + 60 + kWellCost, featureIdx, mInput.mFeatures[featureIdx].mDir == 0);
        }
        // (AO: let go from the hang he falls from 83 under the ledge, with the game's 240 forgiven: AoHangDropDeadly.
        // The Scrabanian Temple's path 7, down from 4536,216 to the floor at 795 a screen down, dead. Its path 3, down
        // from 1589,747 to 1176, he lives through. Rupture Farms' path 15, Secret Area B: from the ledge of 5598..5872,694
        // down past the gap in the floor of 794 to 5610,1172, lived through (measured), the only way into the room of
        // its two Mudokons; the 40 this had him hang at had him dead there.)
        // (unless he comes down on a soft landing, which he lives through however far: Rupture Farms' path 20, the way back from
        // Secret Area F, "Drop down to the ledge where that Slig used to be ... Drop down and go left", let go from 565,715
        // to the floor at 1272 a screen down, onto the soft landing of 554..579)
        else if (below >= 0 && !(!mInput.mIsAe && !n.mHalf && AoHangDropDeadly(fy - n.mY, mInput.mFallForgive) && !FeatureAt(FeatureKind::eSoftLanding, n.mX, fy, n.mHalf)) && !DeepByLift(n, fy))
        {
            AddEdge(edges, from, NodeOnLine(below, n.mX), EdgeKind::eHoistDown, kHoistCost + (fy - n.mY) / 6, featureIdx, mInput.mFeatures[featureIdx].mDir == 0);
        }
    }
}

// A lift is worked from the middle of its platform: a ride to each other stop of its shaft.
void NavGraph::AddTheRidesOfALift(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;

    // A lift is worked from the middle of its platform
    // (its stops are one over the other, give or take a pixel: Rupture Farms' path 20 has them at 454 and 455)
    if (n.mLiftStop >= 0)
    {
        const NavFeature& stop = mInput.mFeatures[n.mLiftStop];
        if (std::abs(n.mX - (stop.mX1 + stop.mX2) / 2) <= step / 2)
        {
            for (std::size_t k = 0; k < mNodes.size(); k++)
            {
                const NavNode& other = mNodes[k];
                if (other.mLiftStop >= 0 && other.mLiftStop != n.mLiftStop && other.mX == n.mX && other.mHalf == n.mHalf && SameShaft(mInput.mFeatures[other.mLiftStop], stop))
                {
                    // Not on past a stop that is the end of the ride that way (the Barracks' path 5: the
                    // lift a lever brings up from 1500 to 980 is ridden down no further than 1158)
                    const bool down = other.mY > n.mY;
                    bool ends = stop.mC == (down ? 2 : 1);
                    for (const NavNode& mid : mNodes)
                    {
                        ends = ends || (mid.mLiftStop >= 0 && mid.mX == n.mX && mid.mHalf == n.mHalf && mid.mY > std::min(n.mY, other.mY) && mid.mY < std::max(n.mY, other.mY) &&
                                        SameShaft(mInput.mFeatures[mid.mLiftStop], stop) && mInput.mFeatures[mid.mLiftStop].mC == (down ? 2 : 1));
                    }
                    if (ends)
                    {
                        continue;
                    }
                    AddEdge(edges, from, static_cast<s32>(k), EdgeKind::eLift, 40 + std::abs(other.mY - n.mY) / 3, n.mLiftStop, other.mY < n.mY);
                }
            }
        }
    }
}

// A door: where it comes out in this path, or a way out of the path.
void NavGraph::AddADoor(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& featureIdx = making.mFeatureIdx;

    if (const NavFeature* door = FeatureAt(FeatureKind::eDoor, n.mX, n.mY, n.mHalf, &featureIdx))
    {
        bool inPath = false;
        // (one that names this very path of another level is one of this path's too, where it has the door it
        // names: a level that ends in another's paths. Bonewerkz' Executive Office, the door Abe comes out of:
        // gone into as a way out, it led back to the hand panel, 135 frames of the gas's 1000.)
        if (door->mDestPath < 0 || door->mDestPath == mInput.mPath)
        {
            for (const NavFeature& other : mInput.mFeatures)
            {
                if (other.mKind == FeatureKind::eDoor && &other != door && other.mA == door->mB && other.mCamera == door->mDestCamera)
                {
                    const s32 to = NodeAt((other.mX1 + other.mX2) / 2, other.mY2, other.mHalf, 30);
                    AddEdge(edges, from, to, EdgeKind::eDoor, kDoorCost, featureIdx, false);
                    inPath = to >= 0;
                    break;
                }
            }
        }
        // (one that leads into this path but to no door of it is where another comes out, not a way)
        if (!inPath && door->mDestPath >= 0)
        {
            mExits.push_back({from, featureIdx});
        }
    }
}

// A well: where it lets him out with its switch off and with it on, and whether that is out of the path.
void NavGraph::AddTheWaysThroughAWell(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& featureIdx = making.mFeatureIdx;

    // A well: where it lets him out with its switch off and with it on (one edge if that is the same place,
    // or if it has no switch of its own)
    for (s32 kind = 0; kind < 2; kind++)
    {
        const NavFeature* well = FeatureAt(kind == 0 ? FeatureKind::eWellLocal : FeatureKind::eWellExpress, n.mX, n.mY, n.mHalf, &featureIdx);
        if (!well)
        {
            continue;
        }
        AddWellEdges(edges, from, featureIdx, EdgeKind::eWell, kWellCost, featureIdx, false);
        const bool offOut = kind == 1 && WellLeadsOut(*well, false);
        // Out of the path (as it goes with its switch off: which is how the level's paths are counted)
        // (or only with its switch on: Necrum's last well, which the five wheels turn to Feeco)
        const bool onOut = kind == 1 && well->mSwitch > 1 && well->mDestPath < 0 && well->mOnDestPath >= 0;
        // (or one whose switch is the one that is always on: where it leads with it on is where it leads.
        // Bonewerkz' Executive Office, the well out of it.)
        const bool alwaysOut = kind == 1 && well->mSwitch == 1 && well->mOnDestPath >= 0;
        if (offOut || onOut || alwaysOut)
        {
            mExits.push_back({from, featureIdx});
        }
    }
}

// The way out of the path at this cell, or one he drops or walks into off the end of the floor.
void NavGraph::AddAPathExitHere(Making& making)
{
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& featureIdx = making.mFeatureIdx;

    if (FeatureAt(FeatureKind::ePathExit, n.mX, n.mY, n.mHalf, &featureIdx) || FeatureAt(FeatureKind::ePathExit, n.mX, n.mY - 20, n.mHalf, &featureIdx))
    {
        mExits.push_back({from, featureIdx});
    }
    else
    {
        // Or one he drops into off the end of a floor (the Mudanchee trial: "drop off the edge")
        const s32 step = GridStep(n.mHalf);
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const s32 next = NodeOnLine(n.mLine, n.mX + dir * step);
            s32 fy = 0;
            // (with no floor under it, or one only below where the exit begins: AO's Stock Yards' path 4, down off
            // the left end of the floor at 490,315 into the way out to Monsaic Lines, 360..492, over a floor further
            // down)
            if ((next < 0 || std::abs(mNodes[next].mX - (n.mX + dir * step)) > step / 2) && !WallBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf) &&
                (FeatureAt(FeatureKind::ePathExit, n.mX + dir * step, n.mY + 80, n.mHalf, &featureIdx) || FeatureAt(FeatureKind::ePathExit, n.mX + dir * step, n.mY + 140, n.mHalf, &featureIdx)) &&
                (FloorBelow(n.mX + dir * step, n.mY + 20, n.mHalf, &fy) < 0 || fy > mInput.mFeatures[featureIdx].mY1))
            {
                mExits.push_back({from, featureIdx});
                break;
            }
            // (or one that begins a cell or two past the last cell of his floor, at his height: walked on
            // into. AO's Rupture Farms, path 16: the floor at 214 goes on past the screen's last cell at 6759
            // into the box at 6768 that leads to path 18.)
            if ((next < 0 || std::abs(mNodes[next].mX - (n.mX + dir * step)) > step / 2) && !WallBetween(n.mX, n.mX + dir * 2 * step, n.mY, n.mHalf) &&
                (FeatureAt(FeatureKind::ePathExit, n.mX + dir * step, n.mY - 20, n.mHalf, &featureIdx) || FeatureAt(FeatureKind::ePathExit, n.mX + dir * 2 * step, n.mY - 20, n.mHalf, &featureIdx)))
            {
                mExits.push_back({from, featureIdx});
                break;
            }
        }
    }
}

} // namespace BotAe
