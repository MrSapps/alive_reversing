#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// The hop's flight frame by frame: where it meets a floor, whether he lives, and the ways it makes (and the running
// jump off the same end).
void NavGraph::AddHopsThatMeetAFloorOnTheWayDown(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    bool& offLift = making.mOffLift;
    bool& clear = making.mClear;
    bool& flewOver = making.mFlewOver;
    bool& met = making.mMet;
    const auto& kDrop = kHopDrop;
    static const std::size_t kDropFloor = 9;
    const std::size_t rows = sizeof(kDrop) / sizeof(kDrop[0]) - (mInput.mFallForgive > 0 ? 0 : 1);
    const s32 scale = n.mHalf ? 2 : 1;

    for (std::size_t k = 1; clear && k < rows; k++)
    {
        s32 x = n.mX + dir * kDrop[k][0] / scale;
        s32 gy = 0;
        const s32 line = FloorBelow(x, n.mY + kDrop[k - 1][1] / scale + 1, n.mHalf, &gy);
        if (line >= 0 && gy <= n.mY + kDrop[k][1] / scale)
        {
            met = true;
            // (how far out he is when he gets to that floor: between the two frames it is met in. The
            // Barracks' rifle range, from 1437,380 down to the floor that ends at 1362,420: he came
            // down in its last cell, 1350 and not the 1349 of the frame after)
            const s32 fell = (gy - n.mY) * scale - kDrop[k - 1][1];
            x = n.mX + dir * (kDrop[k - 1][0] + (kDrop[k][0] - kDrop[k - 1][0]) * fell / (kDrop[k][1] - kDrop[k - 1][1])) / scale;
            // (he ends in the middle of the cell he comes down in; or in the well that is there, which
            // takes him: the Mudanchee vault's path 5, off the platform at 312,620 into the well at 212)
            s32 to = NodeAt(x, gy, n.mHalf, 4);
            const s32 well = WellInFall(x, n.mY, gy + 30 / scale, n.mHalf);
            // (onto a floor that far down too, on the background in AE: a fall kills from 180 at
            // full size, 90 on the background (Abe.cpp, Motion_3_Fall). The brewery's fourth Zulag,
            // "hop over to their area": off 2102,309 to the floor at 380, the only way on.)
            // (or one that long that the game lets him live through: Monsaic Lines' path 5, "jump off the
            // ledge to the right", 417 down from 440,299 to the floor at 716)
            const s32 down = gy - n.mY;
            const bool lived = mInput.mFallForgive > 0 && down > mInput.mFallForgive && (down - mInput.mFallForgive) * scale < kDeadlyFall;
            // (AO: nor where the drop is short of the fall that kills, 180 (Abe.cpp, the land after Motion_3_Fall):
            // Paramonia's path 5, the hop off the top of the tower at 8757,671 left over the lift's shaft, measured:
            // down at 8657,815 on the floor of the Slig of 816, 145 down, and on his feet. The only way down from
            // there with the lift away, as the walkthrough's "make your way back down the tower".)
            const bool shortAo = !mInput.mIsAe && down * scale < kDeadlyFall - 20;
            const bool soft = FeatureAt(FeatureKind::eSoftLanding, x, gy, n.mHalf) != nullptr;
            if ((k >= kDropFloor && well < 0 && !lived && !shortAo && !soft && !(mInput.mIsAe && n.mHalf && (gy - n.mY) * scale < 170)) || (offLift && !soft))
            {
                break;
            }
            // (one that a switch turns: where it leads either way. The Mudomo trial's last, hopped
            // into off the lock's ledge once the lock has turned it to throw him back over the gate.)
            if (well >= 0 && mInput.mFeatures[well].mSwitch > 1 && gy - n.mY >= 20 / scale)
            {
                AddWellEdges(edges, from, well, EdgeKind::eHop, kHopCost + 10, -1, left);
                break;
            }
            if (well >= 0)
            {
                to = WellOut(well, mInput.mFeatures[well].mSwitch == 1 ? 1 : 0, 1);
            }
            // (nor onto the last pixels of a floor that ends there: he is a pixel or two further out
            // than this and goes down past it. Bonewerkz' path 3, off 2503,61 at the floor at 99 that
            // ends at 2549: at 2548 as he came to it, past its end, and 99 down to his death.)
            s32 past = 0;
            if (well < 0 && FloorNear(x + dir * 8 / scale, gy, n.mHalf, 4, &past) < 0)
            {
                break;
            }
            // (not through where a drill goes: the Mines' path 4, off 2537,1400, was two deaths)
            bool drill = false;
            for (const NavFeature& f : mInput.mFeatures)
            {
                // (one that goes along over the floor he hops off, and no lower, is that floor's: its
                // cells are the drill's and are timed as such, and off its end he is clear of it. The
                // Executive Office of Bonewerkz: off the platform at 1762,100 over the Slig under it,
                // "jump over him and keep going", with the drill of 1549..1825 at 57..81.)
                const bool overFloor = f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mY2 < n.mY && f.mX2 <= std::max(n.mX, x) - step;
                // (AO: nor one whose top is under his feet all the way over it: a meat saw comes down from its motor,
                // never up past where it rests. Rupture Farms' path 15, Secret A: "stand on the left of the platform you
                // land on and jump left", off 1489,693 over the saw of 1453..1477 that rests at 734 under it, down at 1389,798,
                // measured.)
                // (and AO, not one off his way, he half a cell wide: the saw of 1353..1377 by where he comes down at 1389)
                const bool overIt = !mInput.mIsAe && HopClearsSweep(n.mX, n.mY, dir, f, scale);
                const bool offWay = !mInput.mIsAe && (f.mX2 <= std::min(n.mX, x) - 13 / scale || f.mX1 >= std::max(n.mX, x) + 13 / scale);
                drill = drill || (!overFloor && !overIt && !offWay && f.mKind == FeatureKind::eSweep && f.mX2 >= std::min(n.mX, x) - step && f.mX1 <= std::max(n.mX, x) + step && f.mY2 >= n.mY - 70 / scale && f.mY1 <= gy);
            }
            // (onto where a mine is only once it is gone: the edge is given that below. Only where
            // a Brew is to be had, and mines go a cluster at a time: with rocks, one mine each, such a
            // hop sent the plan in the Mines' path 4 after mines in an order that left it stuck.)
            if (to >= 0 && to != from && gy - n.mY >= 20 / scale && (!mNodes[to].mHazard || (mInput.mBrew && mNodes[to].mClear >= 0)) && !mNodes[to].mLow && !drill)
            {
                // (the far ones onto a floor are dear, kFarHop: a way taken where there is no other, and
                // never down onto a floor a Slig walks, Bot::EdgeCostFn. They were new ways down to the
                // Sligs in the background of FeeCo's Executive Offices, and the run from Bonewerkz got
                // stuck there.)
                AddEdge(edges, from, to, EdgeKind::eHop, kHopCost + 10 + (k >= kDropFloor && well < 0 ? kFarHop : 0), -1, left);
                // (the well he falls into, if it is one)
                edges.back().mWell = well;
                edges.back().mOverScrap = flewOver;
                // (and a running jump off the same end, where the floor behind is a run-up: further
                // out, and down at a run's pace with no crouch first. Measured in Bonewerkz' Executive
                // Office, `rd.txt`, off 1762,100 to the floor at 200: level for 102, down at 1887, 125
                // out, 20 frames from where he left the floor; 10 more on his feet. "Jump over him
                // and keep going": the Slig that stands at 1787. Dear, kRunDownCost: it is the way only
                // at a run from Slogs, Bot::EdgeCostFn. At a jump's own cost it was taken wherever it
                // was the shorter, and the Mudomo trial died of it fifteen times.)
                if (well < 0 && mInput.mIsAe && !n.mHalf && gy - n.mY >= 60 && gy - n.mY <= 110)
                {
                    const s32 out = gy - n.mY <= 80 ? 120 : 125;
                    const s32 land = NodeAt(n.mX + dir * out, gy, n.mHalf, 12);
                    s32 back = from;
                    bool room = true;
                    for (s32 k = 1; k <= kRunUpCells && room; k++)
                    {
                        const s32 bx = n.mX - dir * k * step;
                        const s32 b = NodeOnLine(n.mLine, bx);
                        room = b >= 0 && std::abs(mNodes[b].mX - bx) <= step / 2 && !mNodes[b].mHazard && !mNodes[b].mLow && mNodes[b].mLiftStop < 0;
                        back = b;
                    }
                    // (not onto a mine, nor into a wall on the way)
                    if (room && land >= 0 && land != to && !mNodes[land].mHazard && !mNodes[land].mLow && !WallBetween(n.mX, n.mX + dir * out, n.mY, n.mHalf) &&
                        !WallBetween(mNodes[land].mX - dir * step, mNodes[land].mX, gy, n.mHalf))
                    {
                        AddEdge(edges, back, land, EdgeKind::eRunJump, kRunDownCost, -1, left);
                        edges.back().mX = n.mX;
                    }
                }
                // (and from a cell back, to come down a cell nearer: the hop is over the end of his own
                // floor before it drops. Bonewerkz' path 1: "hop from directly over the lever to the
                // middle of the lift".)
                // (or beside an open gate across the floor it comes down on, that a switch shuts: where its
                // lever is. FeeCo's Executive Offices: "From the left edge, hop right to land beside the
                // lever", 1962,1420 to 2062,1500, a cell from the gate's lever at 2087.)
                const auto byOpenGate = [&](const NavNode& at)
                {
                    for (const NavFeature& f : mInput.mFeatures)
                    {
                        if (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && !f.mStartClosed && f.mSwitch > 1 && f.mHalf == at.mHalf && std::abs(f.mY1 - at.mY) <= 10 && std::abs((f.mX1 + f.mX2) / 2 - at.mX) <= 150)
                        {
                            return true;
                        }
                    }
                    return false;
                };
                const s32 back = NodeOnLine(n.mLine, n.mX - dir * step);
                const s32 nearer = NodeOnLine(mNodes[to].mLine, mNodes[to].mX - dir * step);
                if (well < 0 && back >= 0 && nearer >= 0 && std::abs(mNodes[back].mX - (n.mX - dir * step)) <= step / 2 && std::abs(mNodes[nearer].mX - (mNodes[to].mX - dir * step)) <= step / 2 && !mNodes[back].mHazard && !mNodes[back].mLow && !mNodes[nearer].mHazard && !mNodes[nearer].mLow && (mNodes[nearer].mLiftStop >= 0 || byOpenGate(mNodes[nearer])))
                {
                    AddEdge(edges, back, nearer, EdgeKind::eHop, kHopCost + 10, -1, left);
                }
            }
            break;
        }
    }
}

} // namespace BotAe
