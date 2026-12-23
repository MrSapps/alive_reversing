#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// Whether a wall, or a floor in the way, stops the hop before it drops; a ledge at his own height four cells off is
// hopped onto.
void NavGraph::CheckTheWayOverTheGapIsClear(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;

    // (the last two rows: further down, and only into a well. Measured in the Barracks' war room, off the
    // tunnel's end at 1937,840 into the well at 2037,981: 99 out at 110 down, 101 out at 130.)
    // (and a last row for a fall the game lets him live through however long, mFallForgive: the drift has
    // stopped by then)
    const auto& kDrop = kHopDrop;
    static const std::size_t kDropFloor = 9;
    const std::size_t rows = sizeof(kDrop) / sizeof(kDrop[0]) - (mInput.mFallForgive > 0 ? 0 : 1);
    const s32 scale = n.mHalf ? 2 : 1;
    making.mClear = !WallBetween(n.mX, n.mX + dir * step * 4, n.mY, n.mHalf, mInput.mHopHighWallRay ? 50 / scale : 0);
    bool& clear = making.mClear;
    // (AE, saving them: over a scrap of floor at his own height across the gap, that ends before he starts to drop:
    // he goes over it level and on down. Measured in the Barracks' path 5, the guide's Secret 19 ("jump into the
    // well"): off 3137,2180 over the floor of 3175..3200 down at 3237,2300, by the well at 3312. Without it the
    // Mudokons' floor was "a floor he can't get to", and the way back was the hops by the flying mines, 15 deaths.)
    const bool overScrap = mInput.mIsAe && mInput.mSaves && FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, nullptr) < 0;
    making.mFlewOver = false;
    bool& flewOver = making.mFlewOver;
    for (s32 k = 1; k <= 3 && clear; k++)
    {
        s32 gy = 0;
        const s32 line = FloorNear(n.mX + dir * k * step, n.mY, n.mHalf, 12, &gy);
        const NavLine* scrap = line >= 0 ? &mInput.mLines[line] : nullptr;
        clear = line < 0 || (overScrap && k >= 2 && (dir > 0 ? std::max(scrap->mX1, scrap->mX2) < n.mX + kDrop[0][0] / scale : std::min(scrap->mX1, scrap->mX2) > n.mX - kDrop[0][0] / scale));
        flewOver = flewOver || line >= 0;
    }
    // A ledge at his own height four cells off is what he comes down on instead (Necrum's path 6, from
    // ledge to ledge at 1187 and 1287: there is a hoist at its end, no edge marker)
    if (clear)
    {
        s32 gy = 0;
        const s32 level = FloorNear(n.mX + dir * 4 * step, n.mY, n.mHalf, 12, &gy);
        const s32 to = level >= 0 ? NodeOnLine(level, n.mX + dir * 4 * step) : -1;
        if (to >= 0 && std::abs(mNodes[to].mX - (n.mX + dir * 4 * step)) <= step / 2)
        {
            // (he falls short of it and catches that hoist as he drops. Without one he goes on down:
            // the Mines' path 4, from 2062,1400 at 2162,1400, was a death)
            s32 hoistIdx = -1;
            const NavFeature* hoist = FeatureAt(FeatureKind::eHoist, mNodes[to].mX, mNodes[to].mY + 16, n.mHalf, &hoistIdx);
            if (!mNodes[to].mHazard && !mNodes[to].mLow && hoist && (hoist->mDir == 2 || (hoist->mDir == 0) == left))
            {
                AddEdge(edges, from, to, EdgeKind::eHop, kHopCost + 10, -1, left);
            }
            clear = false;
        }
    }
}

// AE, a run that saves Mudokons: no floor met on the way, he drifts on to the drop's last reach and into a well
// there.
void NavGraph::AddAeHopsThatDriftIntoAWell(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    bool& clear = making.mClear;
    bool& met = making.mMet;
    const auto& kDrop = kHopDrop;
    const std::size_t rows = sizeof(kDrop) / sizeof(kDrop[0]) - (mInput.mFallForgive > 0 ? 0 : 1);
    const s32 scale = n.mHalf ? 2 : 1;

    // (AE, in a run that saves Mudokons: no floor met on the way, he drifts on to the drop's last reach and
    // straight down, and a well there takes him. Necrum's path 2, Secret 11, "hop to a well hidden on the
    // screen below": off 562,960 to the right, measured, past the end of the floor at 980 (650) at 1030 and
    // into the express well of 650..674 at 1240, out at 1162,1660.)
    if (clear && !met && mInput.mIsAe && mInput.mSaves)
    {
        const s32 x = n.mX + dir * kDrop[rows - 1][0] / scale;
        s32 gy = 0;
        const s32 line = FloorBelow(x, n.mY + kDrop[rows - 1][1] / scale + 1, n.mHalf, &gy);
        const s32 well = WellInFall(x, n.mY, line >= 0 ? gy + 30 / scale : n.mY + 2000, n.mHalf);
        if (well >= 0 && !WallBetween(n.mX, x, n.mY + kDrop[rows - 1][1] / scale, n.mHalf))
        {
            AddWellEdges(edges, from, well, EdgeKind::eHop, kHopCost + 10, -1, left);
        }
    }
}

// AE, a run that saves Mudokons: a running jump off the end with a run-up, down past a well the hop off the end comes
// down in.
void NavGraph::AddAeRunningJumpsPastAWellTheHopFallsIn(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    bool& clear = making.mClear;

    // (AE, in a run that saves Mudokons: a running jump off the end with a run-up of a cell or two, down onto a
    // floor 60 to 110 under it, 125 out, past a well the hop off the end comes down in. Necrum's path 2, Secret
    // 11, "hop across to the center raised platform, then jump to the right past the well": measured, from a
    // stand at 2037,1640 run held a frame then hop, or from 2012 four frames, he is down at 2187,1700 past the well
    // of 2150..2174, where the hop off 2062 goes into it.)
    if (clear && mInput.mIsAe && mInput.mSaves && !n.mHalf)
    {
        const s32 x = n.mX + dir * 125;
        s32 gy = 0;
        const s32 line = FloorBelow(x, n.mY + 1, n.mHalf, &gy);
        const s32 land = line >= 0 && gy - n.mY >= 60 && gy - n.mY <= 110 ? NodeAt(x, gy, n.mHalf, 12) : -1;
        bool inWell = false;
        bool hopWell = false;
        for (const NavFeature& w : mInput.mFeatures)
        {
            if ((w.mKind == FeatureKind::eWellLocal || w.mKind == FeatureKind::eWellExpress) && w.mHalf == n.mHalf && std::abs(w.mY1 - gy) <= 40)
            {
                inWell = inWell || (land >= 0 && mNodes[land].mX >= w.mX1 - step / 2 && mNodes[land].mX <= w.mX2 + step / 2);
                // (one the hop off the end comes down in: between the end and where he lands. Any well on
                // the way at all, the Mudomo vault's path 11 had running jumps off 1762 and 1787,420 for the
                // local well at 562,480 a screen away.)
                hopWell = hopWell || (land >= 0 && (dir > 0 ? w.mX1 > n.mX && w.mX2 < mNodes[land].mX : w.mX2 < n.mX && w.mX1 > mNodes[land].mX));
            }
        }
        if (land >= 0 && hopWell && !inWell && !mNodes[land].mHazard && !mNodes[land].mLow && !WallBetween(n.mX, x, n.mY, n.mHalf) && !WallBetween(mNodes[land].mX - dir * step, mNodes[land].mX, gy, n.mHalf))
        {
            for (s32 k = 1; k <= 2; k++)
            {
                const s32 bx = n.mX - dir * k * step;
                const s32 b = NodeAt(bx, n.mY, n.mHalf, 4);
                if (b < 0 || mNodes[b].mLine != n.mLine || std::abs(mNodes[b].mX - bx) > step / 2 || mNodes[b].mHazard || mNodes[b].mLow)
                {
                    break;
                }
                AddEdge(edges, b, land, EdgeKind::eRunJump, kRunJumpCost + 20, -1, left);
                edges.back().mX = n.mX;
            }
        }
    }
}

// A hop off the end of the floor down to a floor that is lower: three cells out level, then down, drifting on.
void NavGraph::AddHopsOffTheEndOfTheFloorDown(Making& making)
{
    const NavNode& n = *making.mCell;
    bool& caught = making.mCaught;

    // A hop off the end of the floor, down to a floor that is lower: he goes three cells out level, then
    // drops, drifting on about a cell. Measured in Necrum's path 2 (from 662,880 to 562,960, from 312,880
    // to 212,980 and from 212,340 to 312,460): where he is each frame from when he starts to drop.
    // (off a lift's platform only onto a soft landing, below: the game lets him live through any fall onto one
    // (AO Abe::Motion_3_Fall, a SoftLanding TLV where he lands). Rupture Farms' path 20, Secret Area F: "do a
    // standing jump off the right edge of the elevator. You should land where the Slig used to be", off the lift's
    // top at 515,212 onto the floor of 553..746 at 715, 500 down.)
    making.mOffLift = n.mLiftStop >= 0;
    if (!caught)
    {
        CheckTheWayOverTheGapIsClear(making);
        making.mMet = false;
        AddHopsThatMeetAFloorOnTheWayDown(making);
        AddAeHopsThatDriftIntoAWell(making);
        AddAeRunningJumpsPastAWellTheHopFallsIn(making);
    }
}

// A hop where walking can't do it: over a hazard or a gap, onto the floor on its far side.
void NavGraph::AddAHopOverAHazardOrAGap(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    s32& hx = making.mHx;
    s32& hopLine = making.mHopLine;
    bool& offTrigger = making.mOffTrigger;

    if (offTrigger && hopLine >= 0 && !mNodes[std::max(0, NodeOnLine(hopLine, hx))].mLow && !WallBetween(n.mX, n.mX + dir * step * 3, n.mY, n.mHalf))
    {
        bool needed = false;
        s32 overTrap = -1;
        bool overPlate = false;
        for (s32 k = 1; k <= 2; k++)
        {
            const s32 mx = k == 1 ? nx : StepX(nx, dir, n.mHalf);
            s32 my = 0;
            const s32 midLine = FloorNear(mx, n.mY, n.mHalf, 12, &my);
            const s32 mid = midLine >= 0 ? NodeOnLine(midLine, mx) : -1;
            if (mid < 0 || std::abs(mNodes[mid].mX - mx) > step / 2 || mNodes[mid].mHazard)
            {
                needed = true;
            }
            else if (mNodes[mid].mTrapDoor >= 0)
            {
                overTrap = mNodes[mid].mTrapDoor;
            }
            // (or a plate there, hopped over not to be stepped on: Zulag 13's at 1175..1199,1140 turns on the
            // electric wall at 1250 that is off)
            else if (mInput.mIsAe && FeatureAt(FeatureKind::ePlate, mx, my - 5, n.mHalf))
            {
                overPlate = true;
            }
        }
        const s32 to = NodeOnLine(hopLine, hx);
        // (a trap door is a gap while it is open, and only then: shut it is floor, and walked over. Hopped
        // from floor to floor.)
        const bool trapOnly = !needed && overTrap >= 0 && to >= 0 && n.mTrapDoor < 0 && mNodes[to].mTrapDoor < 0;
        if ((needed || trapOnly || overPlate) && to >= 0 && std::abs(mNodes[to].mX - hx) <= step / 2 && !mNodes[to].mHazard)
        {
            const s32 barrier = BarrierBetween(n.mX, n.mX + dir * step * 3, n.mY, n.mHalf);
            AddEdge(edges, from, to, EdgeKind::eHop, kHopCost, trapOnly && barrier < 0 ? overTrap : barrier, left);
        }
    }
}

// A hop that comes down short of a ledge across a gap, hung from its edge and let go of, down onto the floor under
// it.
void NavGraph::AddHopsThatHangFromAnEdgeAndLetGo(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;

    // AO: a hop that comes down short of a ledge across a gap, hung from its edge and let go of, down onto a floor
    // under it (as a hoist down: less some 40 he hangs below the ledge). The Paramonian Temple's path 6: "Jump to
    // the ledge in front of the Paramite then turn and jump back and hang. Drop down to flip the lever": off
    // 440,2618 to hang from the ledge at 540 (measured: hung at 540,2617 20 frames on) and down onto 540,2726.
    // (whatever is in the gap: there a lift's shaft, its platform up at another stop)
    // (AE too, from as far up as 180, measured: the Mines' path 4, the way into the guide's Secret 6, off 1612,460
    // to hang from the ledge at 1712 and down onto 1712,640 on his feet. Only for a run that saves Mudokons, NavInput::mSaves.)
    for (std::size_t fi = 0; (!mInput.mIsAe || mInput.mSaves) && fi < mInput.mFeatures.size(); fi++)
    {
        const NavFeature& f = mInput.mFeatures[fi];
        // (AE, saving them: the top of a hoist too, from a shadow. FeeCo's lobby, Secret 26: "from the edge of the
        // shadows ... hop to hang from the far ledge. Drop down when he isn't looking": off 1837,360 he hangs at
        // 1737,359 from the hoist of 1725..1749 every time, measured, and the Slig of the floor at 360 doesn't see him there)
        const bool hoistTop = mInput.mIsAe && mInput.mFeeco && n.mHidden && f.mKind == FeatureKind::eHoist;
        if ((f.mKind != FeatureKind::eEdge && !hoistTop) || f.mHalf != n.mHalf || !(f.mDir == 2 || (f.mDir == 0) == (dir < 0)) || std::abs(f.mY1 - n.mY) > 12)
        {
            continue;
        }
        const s32 off = ((dir > 0 ? f.mX1 : f.mX2) - n.mX) * dir;
        if (off <= 3 * step - step / 2 || off > 4 * step || WallBetween(n.mX, n.mX + dir * off, n.mY, n.mHalf))
        {
            continue;
        }
        const s32 hx = dir > 0 ? f.mX1 + step / 2 : f.mX2 - step / 2;
        s32 by = 0;
        const s32 belowLine = FloorBelow(hx, f.mY1 + 20, n.mHalf, &by);
        const s32 below = belowLine >= 0 ? NodeOnLine(belowLine, hx) : -1;
        // (a drop no deeper than a hoist's: the drop from hanging there is 108. Not the falls of 380 and more past
        // ledges under the edges of the Rupture Farms return's path 7, into a lever's pocket with no way out.)
        // (AE: the drop at his scale. Half scale, 140 down from the ledge is 280 of his: off the ledge at 292,320 of
        // the Mudanchee vault's path 2 he hung, let go and died on 460.)
        const s32 drop = (by - f.mY1) * (mInput.mIsAe && n.mHalf ? 2 : 1);
        if (below >= 0 && std::abs(mNodes[below].mX - hx) <= step && !mNodes[below].mHazard && by - f.mY1 >= 50 && drop <= (mInput.mIsAe ? 180 : 130))
        {
            // (from the shadow, before the way that is seen: off the end of the floor out of it, onto the ledge and
            // down its hoist. Costed as that one, he took it and was shot on the ledge, 11 times.)
            AddEdge(edges, from, below, EdgeKind::eHop, hoistTop ? kHopCost / 2 : kHopCost + 80, -1, left);
            edges.back().mHung = true;
        }
    }
}

// A hop that comes down short of the far floor over a gap and catches its ledge: he hangs from it and pulls up.
void NavGraph::AddHopsThatCatchTheLedgeAcrossAGap(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    s32& hopLine = making.mHopLine;

    // A hop that comes down short of the far floor, over a gap, and catches its ledge: he hangs from it, and
    // pulls up (Zulag 1, by the mine at 1302 on the last cell before the gap at 1325..1375: "stand in front of
    // the mine and hop over it. Pull up")
    s32 ly0 = 0;
    if ((hopLine < 0 || FloorNear(nx, n.mY, n.mHalf, 12, &ly0) < 0) && !WallBetween(n.mX, n.mX + dir * step * 3, n.mY, n.mHalf))
    {
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mKind != FeatureKind::eEdge || f.mHalf != n.mHalf || !(f.mDir == 2 || (f.mDir == 0) == (dir < 0)) || std::abs(f.mY1 - n.mY) > 12)
            {
                continue;
            }
            const s32 nearX = dir > 0 ? f.mX1 : f.mX2;
            const s32 off = (nearX - n.mX) * dir;
            // (a cell or so off: no hop, rolled off the end it catches him all the same. Zulag 1's second trap
            // door, off its end at 977 to the ledge at 1000: "roll over it to end up hanging from the far
            // ledge. Wait for the Slig to come and go again and climb up.")
            // (only off a trap door: elsewhere such a roll-off took ways the runs had no need of, and the run
            // from the Mines stuck in Bonewerkz)
            // (or out of a low place, where a roll is all there is: Zulag 1's tunnel at 1900..1975, off the end at 1950
            // to the ledge at 2000, "roll and hang from the lower ledges to avoid the patrolling Slig")
            const bool rollOff = off >= step / 2 && off <= 2 * step && FloorNear(nx, n.mY, n.mHalf, 12, &ly0) < 0 && (n.mTrapDoor >= 0 || n.mLow);
            // (and the hop only over a hazard on the last cell before the gap: the mine at 1302)
            const s32 overLine = FloorNear(nx, n.mY, n.mHalf, 12, &ly0);
            const s32 over = overLine >= 0 ? NodeOnLine(overLine, nx) : -1;
            const bool overHazard = over >= 0 && mNodes[over].mHazard;
            if (((off < 2 * step || off > 4 * step) || !overHazard) && !rollOff)
            {
                continue;
            }
            s32 ly = 0;
            const s32 lx = (f.mX1 + f.mX2) / 2 + dir * step / 2;
            const s32 ledgeLine = FloorNear(lx, f.mY1, n.mHalf, 12, &ly);
            const s32 ledge = ledgeLine >= 0 ? NodeOnLine(ledgeLine, lx) : -1;
            if (ledge >= 0 && std::abs(mNodes[ledge].mX - lx) <= step && !mNodes[ledge].mHazard)
            {
                AddEdge(edges, from, ledge, rollOff ? EdgeKind::eFall : EdgeKind::eHop, kHopCost + 60, -1, left);
                edges.back().mHung = true;
                edges.back().mCrouched = rollOff;
            }
        }
    }
}

// Hops over a gap or a hazard onto the floor beyond, and hops that come down short of a ledge across a gap and hang
// from it.
void NavGraph::AddHopsOverAGapOrAHazard(Making& making)
{
    const NavNode& n = *making.mCell;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    s32& nx = making.mNx;
    s32& fy = making.mFy;

    // A hop, where walking can't do it: over a hazard or a gap
    making.mHx = StepX(StepX(nx, dir, n.mHalf), dir, n.mHalf);
    s32& hx = making.mHx;
    making.mHopLine = FloorNear(hx, n.mY, n.mHalf, 12, &fy);
    // (AO: not from by a rolling ball's switch: he goes slowly the first some 31 of a hop, low, and is in it then.
    // GameView's MarkBallTriggers.)
    making.mOffTrigger = true;
    bool& offTrigger = making.mOffTrigger;
    for (const NavFeature& f : mInput.mFeatures)
    {
        const s32 lo = std::min(n.mX, n.mX + dir * (step + 6));
        const s32 hi = std::max(n.mX, n.mX + dir * (step + 6));
        offTrigger = offTrigger && !(f.mKind == FeatureKind::eHazard && f.mB == 3 && f.mHalf == n.mHalf && std::abs(f.mY2 - n.mY) <= 30 && f.mX2 >= lo && f.mX1 <= hi);
    }
    AddAHopOverAHazardOrAGap(making);
    AddHopsThatHangFromAnEdgeAndLetGo(making);
    AddHopsThatCatchTheLedgeAcrossAGap(making);
}

} // namespace BotAe
