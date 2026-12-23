#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// AE, a run that saves Mudokons: from under a low ceiling, a roll out that comes up into a run and a running jump at
// once, caught by a ledge.
void NavGraph::AddARollOutFromUnderALowCeilingIntoARunningJump(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;

    // (AE, in a run that saves Mudokons: from under a low ceiling, a roll out from under it that comes up into a run
    // and a running jump at once, caught by the ledge of a floor 60 over him a cell on: "Roll while holding run and
    // jump and pull up to the next ledge at the right side", Necrum's path 2, Secret 11. Measured: crouched at
    // 1687,1780, the roll right with run held is up running at 1774, off at 1793 and on the ledge of 1800..1824,
    // stood at 1812,1720 some 35 frames on. GoToTask begins it as a roll, Prim::mRunUp.)
    if (mInput.mIsAe && mInput.mSaves && !n.mHalf && n.mLow && !n.mHazard)
    {
        s32 out = -1;
        s32 at = from;
        for (s32 k = 0; k < 4; k++)
        {
            const s32 next = NodeAt(mNodes[at].mX + dir * step, n.mY, false, 4);
            if (next < 0 || next == at || mNodes[next].mLine != n.mLine || mNodes[next].mHazard || WallBetween(mNodes[at].mX, mNodes[next].mX, n.mY, false, 20))
            {
                break;
            }
            at = next;
            if (!mNodes[next].mLow)
            {
                out = next;
                break;
            }
        }
        for (const NavFeature& f : out >= 0 ? mInput.mFeatures : std::vector<NavFeature>())
        {
            const s32 ledgeX = (f.mX1 + f.mX2) / 2;
            const s32 off = (ledgeX - mNodes[out].mX) * dir;
            if (f.mKind != FeatureKind::eHoist || f.mHalf || f.mDir != (left ? 0 : 1) || off < step / 2 || off > 2 * step || std::abs(f.mY2 - n.mY) > 10 || n.mY - f.mY1 < 50 || n.mY - f.mY1 > 70)
            {
                continue;
            }
            const s32 land = NodeAt(ledgeX, f.mY1, false, 6);
            if (land >= 0 && !mNodes[land].mHazard && !mNodes[land].mLow && !WallBetween(mNodes[out].mX, ledgeX, n.mY, false, 20))
            {
                AddEdge(edges, from, land, EdgeKind::eRunJump, kRunJumpCost + 10, -1, left);
                edges.back().mX = mNodes[out].mX;
            }
        }
    }
}

} // namespace BotAe
