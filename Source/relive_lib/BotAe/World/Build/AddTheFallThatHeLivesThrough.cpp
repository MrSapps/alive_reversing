#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// Where the fall lands him (further out when rolled off, or walked off in AO), and the way there.
void NavGraph::AddTheFallThatHeLivesThrough(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    s32& fy = making.mFy;
    bool& crouched = making.mCrouched;
    s32& height = making.mHeight;
    s32& belowLine = making.mBelowLine;
    bool& deadly = making.mDeadly;

    if (!deadly)
    {
        s32 to = NodeOnLine(belowLine, nx);
        // (rolled off he keeps the roll's speed and comes down further out: measured in the
        // Mudanchee trial, off 862,360 to the right and 100 down, landing at 937 and not 887)
        if ((n.mLow || crouched) && height * (n.mHalf ? 2 : 1) >= 80 && height * (n.mHalf ? 2 : 1) < 200)
        {
            const s32 out = NodeOnLine(belowLine, nx + dir * 2 * step);
            if (out >= 0 && std::abs(mNodes[out].mX - (nx + dir * 2 * step)) <= step / 2 && !WallBetween(nx, nx + dir * 2 * step, fy, n.mHalf, n.mHalf ? 10 : 20))
            {
                to = out;
            }
        }
        // AO: walked off he keeps the walk's 2.77 a frame all the way down, so a long fall lands
        // him well out: 20 down a frame after the first five's 45, and some five frames more for
        // each screen change. Measured
        // in Rupture Farms' path 20: off 340,314 to the right he was at 409 by the floor at 715,
        // which ends at 379, and went on down the lift's shaft. No floor there, no way down.
        // (and any that goes down a screen, short as its height is with the skip left out: Scrabania's
        // path 1, off 3487,317 to the right past the end of the floor at 697 that ends at 3525, and
        // on down onto the mine at 3551,796)
        // (and short ones too: he drifts on as he falls whatever the height. Scrabania's path 1, off the end of
        // the floor at 697 at 3525, 99 down onto the mine at 3551,796.)
        const s32 rows = FloorDiv(fy, kAoCamH) - FloorDiv(n.mY, kAoCamH);
        if (!mInput.mIsAe)
        {
            // (the height is what he falls: what is skipped between screens is not in it)
            const s32 frames = 5 + std::max(0, height - 45) / 20 + 5 * rows;
            const s32 outX = nx + dir * (frames * 277 / 100);
            // (on whatever floor is there at that height, and none past its end: Scrabania's path 2, off
            // 2388,700 to the right, 98 down to the lift at 798 whose platform ends at 2425, he came down
            // at 2430 and on down the shaft)
            s32 landY = 0;
            const s32 landLine = FloorNear(outX, fy, n.mHalf, 4, &landY);
            to = landLine >= 0 ? NodeOnLine(landLine, outX) : -1;
            if (to >= 0 && std::abs(mNodes[to].mX - outX) > step)
            {
                to = -1;
            }
            // (and a floor that starts just past the end of his, at about his height, he comes down on
            // as he drifts out over it, before he is down to the floor under: Scrabania's path 9, off
            // the end of the floor at 2445 to the right onto the ledge from 2457 at the same 257, and
            // not the floor at 305 under it. The first five frames take him 45 down.)
            for (s32 t = 1; t <= 5; t++)
            {
                const s32 tx = nx + dir * (t * 277 / 100);
                s32 ty = 0;
                const s32 line = FloorBelow(tx, n.mY - 2, n.mHalf, &ty);
                if (line >= 0 && line != belowLine && ty < fy && ty <= n.mY + 45 * t * t / 25 / (n.mHalf ? 2 : 1))
                {
                    to = NodeOnLine(line, tx);
                    if (to >= 0 && std::abs(mNodes[to].mX - tx) > step)
                    {
                        to = -1;
                    }
                    break;
                }
            }
        }
        if (to >= 0 && (!mNodes[to].mHazard || mNodes[to].mClear >= 0))
        {
            AddEdge(edges, from, to, EdgeKind::eFall, 20 + height / 4 + (crouched ? 10 : 0), -1, left);
            edges.back().mCrouched = crouched;
        }
    }
}

} // namespace BotAe
