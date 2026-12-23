#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// Onto a trap door only while it is shut: when it is open what is on it falls, and so does who steps off the floor
// beside it (down a well if there is one).
void NavGraph::FallThroughATrapDoor(Making& making, s32 from, const NavNode& over, s32 trap, bool left)
{
// Onto a trap door only while it is shut. Open, what is on it falls, and so does who steps off the floor
// beside it.
// (and with a well under it he falls into that: the Mudomo vault's path 12, where the lock that opens the trap
// door at 687,660 also turns the well under it to the door's ledge)
    std::vector<NavEdge>& edges = making.mEdges;

    s32 fy = 0;
    const s32 below = FloorBelow(over.mX, over.mY + 20, over.mHalf, &fy);
    const s32 well = WellInFall(over.mX, over.mY - 20, below >= 0 ? fy : over.mY + 2000, over.mHalf);
    if (well >= 0)
    {
        const NavFeature& w = mInput.mFeatures[well];
        if (w.mSwitch > 1 && w.mSwitch == mInput.mFeatures[trap].mSwitch)
        {
            const s32 to = WellOut(well, 1);
            if (to >= 0 && to != from)
            {
                AddEdge(edges, from, to, EdgeKind::eFall, kWalkCost + kWellCost, trap, left);
                edges.back().mWell = well;
            }
        }
        else
        {
            AddWellEdges(edges, from, well, EdgeKind::eFall, kWalkCost + kWellCost, trap, left);
        }
    }
    else if (below >= 0)
    {
        // (not into a death drop. How far down it is is no matter: Rupture Farms' path 16 is left through one,
        // a screen and more down)
        const s32 step = GridStep(over.mHalf);
        bool deadly = false;
        for (const NavFeature& f : mInput.mFeatures)
        {
            deadly = deadly || (f.mKind == FeatureKind::eDeathDrop && over.mX >= f.mX1 - step && over.mX <= f.mX2 + step && f.mY1 <= fy && f.mY2 >= over.mY);
        }
        // (AO: nor down further than the game forgives, its 240 and 180 more, onto no soft landing: he lands dead.
        // Measured: Rupture Farms' path 20, through the doors of switch 15 at 712 to the floor at 1274, and path 15
        // through the door at 8646,316 to 794, both dead; its path 16 from 313 to 673 on a soft landing lived)
        const auto tooFar = [&](s32 x, s32 y)
        {
            return !mInput.mIsAe && mInput.mFallForgive > 0 && !over.mHalf && y - over.mY - mInput.mFallForgive >= kDeadlyFall && !FeatureAt(FeatureKind::eSoftLanding, x, y, over.mHalf);
        };
        deadly = deadly || tooFar(over.mX, fy);
        // AE: walked on into it open he drifts on as he falls, some 22 across for each 100 down, and comes down
        // on the first floor under him then. Measured in Zulag 12: onto the trap door at 575..600,480 from the
        // left, at 617 by 750 and down on the ledge at 662,880 ("drop through the gap with the down arrow. When
        // you land, sneak right"), not on the floor at 980 by the Slogs.
        s32 to = NodeOnLine(below, over.mX);
        if (mInput.mIsAe && from >= 0 && mNodes[from].mX != over.mX && (fy - over.mY) * (over.mHalf ? 2 : 1) >= 300)
        {
            const s32 dir = over.mX > mNodes[from].mX ? 1 : -1;
            for (s32 dx = step / 2; dx <= (fy - over.mY) * 22 / 100 + step; dx += 5)
            {
                s32 ly = 0;
                const s32 xs = over.mX + dir * dx;
                const s32 line = FloorBelow(xs, over.mY + 20, over.mHalf, &ly);
                if (line < 0 || line == below || ly >= fy)
                {
                    continue;
                }
                if (std::abs((ly - over.mY) * 22 / 100 - dx) <= step / 2 && !WallBetween(over.mX, xs, ly, over.mHalf, over.mHalf ? 10 : 20))
                {
                    const s32 on = NodeOnLine(line, xs);
                    if (on >= 0)
                    {
                        to = on;
                    }
                    break;
                }
            }
        }
        if (!deadly)
        {
            AddEdge(edges, from, to, EdgeKind::eFall, kWalkCost + (fy - over.mY) / 6, trap, left);
        }
        // AO, saving them: run at, he comes down further on (RunIntoTrap). From the cell beside it and from up to four
        // back along that floor, as a run under way (the run is begun from a stand at any of them).
        if (!mInput.mIsAe && mInput.mSaves && from >= 0 && mNodes[from].mX != over.mX && mNodes[from].mTrapDoor < 0)
        {
            const s32 dir = over.mX > mNodes[from].mX ? 1 : -1;
            const s32 ranTo = RunIntoTrap(over, trap, dir);
            const s32 runTo = ranTo >= 0 && tooFar(mNodes[ranTo].mX, mNodes[ranTo].mY) ? -1 : ranTo;
            s32 at = from;
            for (s32 back = 0; runTo >= 0 && runTo != to && at >= 0 && back <= 4; back++)
            {
                const NavNode& start = mNodes[at];
                if (start.mHazard || start.mLow || start.mTrapDoor >= 0 || start.mLiftStop >= 0 || start.mHalf != over.mHalf)
                {
                    break;
                }
                AddEdge(edges, at, runTo, EdgeKind::eFall, kWalkCost + (fy - over.mY) / 6 + 20 + 2 * back, trap, left);
                edges.back().mRunIn = true;
                const s32 px = StepX(start.mX, -dir, start.mHalf);
                const s32 behind = NodeOnLine(start.mLine, px);
                at = behind >= 0 && behind != at && std::abs(mNodes[behind].mX - px) <= step / 2 && !WallBetween(start.mX, px, start.mY, start.mHalf) ? behind : -1;
            }
        }
    }
}

} // namespace BotAe
