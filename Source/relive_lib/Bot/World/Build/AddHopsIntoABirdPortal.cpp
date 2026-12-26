#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace Bot {

static const s32 kHopOut = 61; // (how far his hop takes him: from 1278 to 1339 out of the portal exit of Stock Yards' path 6 at 1303)
static const s32 kHopOutEnds = 71; // (where the last turn of that flight ends: Abe::Motion_29_HopBegin and Motion_30_HopMid, 17 and four times 13.57)

// A bird portal of Abe's own: hopped into from a few cells before it, out at its exit; or a way out of the path.
void NavGraph::AddHopsIntoABirdPortal(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;

    // A bird portal of Abe's own: hopped into from two cells before it on the side it is entered from (the
    // game takes a hop within two cells of it, facing it, on its floor), out at its exit
    for (std::size_t k = 0; k < mInput.mFeatures.size(); k++)
    {
        const NavFeature& portal = mInput.mFeatures[k];
        if (portal.mKind != FeatureKind::ePortal || portal.mHalf != n.mHalf || std::abs(portal.mY2 - n.mY) > 30)
        {
            continue;
        }
        const s32 px = (portal.mX1 + portal.mX2) / 2;
        const s32 before = portal.mDir == 0 ? px - n.mX : n.mX - px;
        // (one that leads out of the path is a way out of it, from the cell it is hopped into from: ExitTask. So
        // is one into a screen of the path with nowhere there to come out: the game's end, its movie plays. The
        // final Zulag's at 687,1160, to camera 15: "chant and jump through the bird portal ... the bad ending")
        // (AE, a run that saves Mudokons: an exit of the other scale too. The Mudanchee vault's path 2, Secret 15: the
        // half scale portal of 52,708 lets him out at full scale on the ledge of 262..362,900 of camera 6, and was taken
        // for a way out of the path.)
        const bool anyScale = mInput.mSaves;
        const auto exitOf = [&](const NavFeature& out)
        {
            return out.mKind == FeatureKind::ePortalExit && out.mCamera == portal.mDestCamera && (out.mHalf == portal.mHalf || anyScale);
        };
        bool comesOut = false;
        for (const NavFeature& out : mInput.mFeatures)
        {
            comesOut = comesOut || exitOf(out);
        }
        if (portal.mDestPath >= 0 || !comesOut)
        {
            if (before >= 0 && (before + step / 2) / step == 2)
            {
                mExits.push_back({from, static_cast<s32>(k)});
            }
            // (AO: and at a running jump from a cell further off: the game takes a running jump within three cells of it
            // (Abe::CheckForPortalAndRunJump), and the cell it is hopped into from may be one he can't stand in. The Stock
            // Yards' way back, path 3: the bird portal of 4660 with mines on the cells before it, "throw a rock to take out
            // ... the bombs by the portal. Drop down and jump the remaining bombs and enter the portal". ExitTask.)
            // (not with a mine on the next cell on: from a stand the run takes off 18 on and is on that cell as the jump
            // begins (AO Abe::Motion_35_RunLoop looks for the jump on its frames 0 and 8 only). The Stock Yards' way back,
            // path 3: from 4586 onto Mine#2004 at 4612 every time. The way in is then the hop from that cell, once the
            // mine is gone, and the planner sees the rock it takes.)
            else if (before >= 0 && (before + step / 2) / step == 3)
            {
                const s32 dir = portal.mDir == 0 ? 1 : -1;
                const s32 next = NodeAt(n.mX + dir * step, n.mY, n.mHalf, 12);
                if (next < 0 || mNodes[next].mLine != n.mLine || !mNodes[next].mHazard)
                {
                    mExits.push_back({from, static_cast<s32>(k)});
                }
            }
            continue;
        }
        // (from up to five cells before it: until it is open nobody may come within three cells of it, or its
        // doves fly off and it is gone, so it is chanted open from back there and then walked up to)
        // (in cells: a portal's middle is not always a cell's)
        const s32 cellsBefore = before >= 0 ? (before + step / 2) / step : -1;
        // (AO: and from the cells nearer it, where the floor has no cell two off (a hole): he hops over the hole from three
        // off onto them, and from there into it once it is open. The Rupture Farms return's path 15, the portal of 7471 at the
        // end of the floor of 7408..7508, the hole of 7533: the hop over it was taken for the hop into the portal that went
        // wrong, and he hopped back over it, to and fro for good.)
        const s32 twoOff = NodeAt(portal.mDir == 0 ? px - 2 * step : px + 2 * step, n.mY, n.mHalf, 12);
        const bool holeTwoOff = cellsBefore >= 0 && cellsBefore < 2 && (twoOff < 0 || mNodes[twoOff].mLine != n.mLine);
        if ((cellsBefore < 2 && !holeTwoOff) || cellsBefore > 5)
        {
            continue;
        }
        // (one of its own scale first)
        const NavFeature* exit = nullptr;
        for (const NavFeature& out : mInput.mFeatures)
        {
            exit = exitOf(out) && (!exit || (out.mHalf == portal.mHalf && exit->mHalf != portal.mHalf)) ? &out : exit;
        }
        for (const NavFeature& out : mInput.mFeatures)
        {
            if (&out == exit)
            {
                s32 fy = 0;
                // (the game puts him a cell to the other side of its left edge (Abe's eSetNewAbePosition_4, BirdPortal::VExitPortal) and he hops out from there: past the
                // end of a short floor, on to the one below)
                const s32 past = (out.mHalf ? kHopOut / 2 : kHopOut) - GridStep(out.mHalf);
                const s32 lastTurn = (kHopOutEnds - kHopOut) / (out.mHalf ? 2 : 1);
                const s32 end = out.mX1 + (out.mDir == 0 ? -past - lastTurn : past + lastTurn);
                const s32 under = FloorBelow(end, out.mY1 - 20, out.mHalf, &fy);
                // (a floor that ends before that turn does he goes past, down to the one under it: Stock Yards' path 4, out at 5499 over the floor that ends at 5537)
                const s32 near = out.mX1 + (out.mDir == 0 ? -past : past);
                const s32 first = FloorBelow(near, out.mY1 - 20, out.mHalf, &fy);
                const s32 cx = under >= 0 && under != first ? end : near;
                const s32 line = cx == end ? under : first;
                if (line >= 0)
                {
                    AddEdge(edges, from, NodeOnLine(line, cx), EdgeKind::ePortal, 3 * kWellCost, static_cast<s32>(k), portal.mDir != 0);
                }
                break;
            }
        }
    }
}

} // namespace Bot
