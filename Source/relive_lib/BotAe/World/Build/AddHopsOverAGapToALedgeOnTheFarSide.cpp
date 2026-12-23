#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// A hop over a gap, two to four cells, to a ledge on its far side: he catches it as he passes or drops.
void NavGraph::AddHopsOverAGapToALedgeOnTheFarSide(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;

    // A hop over a gap to a ledge on its far side, two to four cells off: he catches it as he passes or
    // drops. The game looks for a ledge from his feet to 75 over them, so one that much higher is caught
    // too (Necrum's path 2, from 487,960 up to 437,880).
    making.mCaught = false;
    bool& caught = making.mCaught;
    {
        s32 x = n.mX;
        // (from a lift's platform too: he is only ever on it where the lift is. The Barracks' path 5, off the
        // lift at 1362,960 to the ledge at 1437,900: the walkthrough's "hop right and hoist up".)
        bool gap = true;
        // (a lift's shaft is one while the lift is away)
        s32 shaft = -1;
        // (no floor under him so far. A ledge well over his own floor is caught with floor under him
        // too, two or three cells off: Feeco's path 3, from 787,1500 by the wall up to 837,1420, where
        // from the end of the floor, one cell off, he goes by under it.)
        bool bare = true;
        // (AE, saving them, the Barracks: a ledge a step up, 30..60 over his floor, just past its end, two cells off:
        // caught. The Barracks' path 5, the guide's "hop from the middle inactive UXB to get to the top": from
        // 3512,1420 to the ledge of 3550..3574,1380, 40 up where his floor ends at 3550, he hangs from it (tried
        // in the game; from 3537, one cell off, he goes by under it). Without it the top was only the running jump
        // from 3362, which fell short onto the middle floor, and #8000 was not saved.)
        const bool lowStep = mInput.mIsAe && mInput.mSaves && FloorNear(n.mX + dir * 2 * step, n.mY, n.mHalf, 12, nullptr) < 0 &&
                             FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, nullptr) >= 0;
        for (s32 k = 1; k <= 4 && gap && !caught; k++)
        {
            gap = !WallBetween(x, x + dir * step, n.mY, n.mHalf);
            x = StepX(x, dir, n.mHalf);
            for (std::size_t i = 0; gap && k >= 2 && !caught && i < mInput.mFeatures.size(); i++)
            {
                const NavFeature& f = mInput.mFeatures[i];
                const s32 rise = (n.mY - f.mY1) * (n.mHalf ? 2 : 1);
                if (f.mKind == FeatureKind::eEdge && f.mA && (f.mAnyScale || f.mHalf == n.mHalf) && (f.mDir == 2 || (f.mDir == 0) == left) && x >= f.mX1 - 2 && x <= f.mX2 + 2 && rise <= 85 && rise >= -40 && (bare || (rise >= kHighLedge && k <= 3) || (lowStep && k == 2 && rise >= 30)))
                {
                    // (by where he has begun to drop, the ledge is out of reach by as much as he has
                    // dropped: three cells out he is still level, by 88 he is 51 down. The Barracks'
                    // path 5: from 3637,1500 at the ledge that ends at 3549, 80 up, he fell past it.)
                    const s32 out = (dir > 0 ? f.mX1 - n.mX : n.mX - f.mX2) * (n.mHalf ? 2 : 1);
                    const s32 dropped = out <= 76 ? 0 : (out <= 80 ? 6 : (out <= 82 ? 17 : (out <= 83 ? 33 : (out <= 88 ? 51 : 70))));
                    if (rise + dropped > 85)
                    {
                        continue;
                    }
                    // (nor is one caught that he has dropped below by the time he is at it, where its
                    // floor has a wall for a face: he comes up against the wall under it and goes on down.
                    // Bonewerkz' path 3, from 1972,379 at the ledge of the floor at 380 that ends at 1927,
                    // across the left lift's shaft: 16 down by 1931, and down the shaft.)
                    const s32 feet = n.mY + dropped / (n.mHalf ? 2 : 1);
                    const s32 face = dir > 0 ? f.mX1 : f.mX2;
                    if (dropped > 0 && feet > f.mY1 + 4 && WallBetween(face - dir * step / 2, face + dir * step / 2, feet, n.mHalf, 1))
                    {
                        continue;
                    }
                    const s32 to = NodeAt(x, f.mY1, n.mHalf, 12);
                    if (to >= 0)
                    {
                        AddEdge(edges, from, to, EdgeKind::eHop, kHopCost + 40, static_cast<s32>(i), left);
                        edges.back().mShaft = shaft;
                    }
                    caught = true;
                }
            }
            s32 gy = 0;
            const s32 under = FloorNear(x, n.mY, n.mHalf, 12, &gy);
            const s32 at = under >= 0 ? NodeOnLine(under, x) : -1;
            if (k < 4 && at >= 0 && mNodes[at].mLiftStop >= 0)
            {
                shaft = mNodes[at].mLiftStop;
            }
            else
            {
                bare = bare && under < 0;
            }
        }
    }
}

} // namespace BotAe
