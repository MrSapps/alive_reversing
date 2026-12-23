#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace Bot {

// Into a cell with a mine, or out of one, or into the stretch of a danger (a Slig, Slog or Paramite that can be got rid of) from outside it: the way waits until the
// mine or the Slig is gone.
void NavGraph::MakeWaysWaitForMinesAndDangers(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // Into a cell with a mine, or out of one: not until the mine is gone
    for (NavEdge& e : edges)
    {
        e.mClear = mNodes[e.mTo].mClear >= 0 ? mNodes[e.mTo].mClear : mNodes[e.mFrom].mClear >= 0 ? mNodes[e.mFrom].mClear : e.mRunUpClear;
        // Into a flying Slig's stretch from outside it: not until the Slig is gone
        s32 danger = -1;
        s32 rid = -1;
        for (std::size_t fi = 0; e.mClear < 0 && fi < mInput.mFeatures.size(); fi++)
        {
            const NavFeature& f = mInput.mFeatures[fi];
            const auto in = [&f](const NavNode& n)
            {
                return n.mHalf == f.mHalf && n.mX >= f.mX1 && n.mX <= f.mX2 && n.mY >= f.mY1 && n.mY <= f.mY2;
            };
            // (mA 2: along the floor only; 3: down onto it from another floor only; 4: along the floor from one side only, mDir 0
            // from the left, 1 from the right: GameView::MarkChaseSpawnEntries)
            const bool level = std::abs(mNodes[e.mFrom].mY - mNodes[e.mTo].mY) <= 10;
            const bool side = f.mA != 4 || (f.mDir == 0 ? mNodes[e.mFrom].mX < f.mX1 : mNodes[e.mFrom].mX > f.mX2);
            // (mA 5: out of it, not into it: the one that walks a beat the grenade is got in is dead before he leaves it)
            if (f.mKind == FeatureKind::eDanger && f.mA == 5)
            {
                if (in(mNodes[e.mFrom]) && !in(mNodes[e.mTo]) && rid < 0)
                {
                    rid = static_cast<s32>(fi);
                }
                continue;
            }
            if (f.mKind == FeatureKind::eDanger && in(mNodes[e.mTo]) && !in(mNodes[e.mFrom]) && ((f.mA != 2 && f.mA != 4) || level) && (f.mA != 3 || !level) && side)
            {
                // (one that is got by as it is, mA 0: its switch is on all along, and the way in is a dear one.
                // Where the way goes into both kinds at once it is the one to get rid of that the edge waits for.)
                // (of several the node is in, the one it is nearest the middle of: a locker's reaches along its
                // floor into the next one's)
                if (f.mA)
                {
                    const NavNode& at = mNodes[e.mTo];
                    const s32 off = std::abs(at.mX - (f.mX1 + f.mX2) / 2);
                    bool others = false;
                    // (only those that hold for this way in: one for down onto the floor is no matter to a way along it. The
                    // Paramonian Temple's path 6, the corner of 528..665: its drop-in stretch left the roll in at 615 with none)
                    for (const NavFeature& g : mInput.mFeatures)
                    {
                        // (AO only: AE's runs were planned with all of them)
                        if (((g.mA == 2 || g.mA == 4) && !level) || (g.mA == 3 && level))
                        {
                            continue;
                        }
                        others = others || (g.mKind == FeatureKind::eDanger && g.mA && &g != &f && at.mHalf == g.mHalf && at.mX >= g.mX1 && at.mX <= g.mX2 && at.mY >= g.mY1 && at.mY <= g.mY2 &&
                                            std::abs(at.mX - (g.mX1 + g.mX2) / 2) < off);
                    }
                    if (!others && rid < 0)
                    {
                        rid = static_cast<s32>(fi);
                    }
                    continue;
                }
                if (danger < 0)
                {
                    danger = static_cast<s32>(fi);
                    e.mCost += kDangerCost;
                }
            }
        }
        if (rid >= 0)
        {
            e.mClear = rid;
        }
        if (e.mClear < 0)
        {
            e.mClear = danger;
        }
        // (and a hop or a jump over a gap through a hazard that hangs in it, with no floor under it to stand by it on:
        // not until it is gone. Scrabania's path 7, the mine of 52 in the gap at 5607,1740, which its lever sends off.
        // Not one on a floor, hopped over as ever.)
        if (e.mClear < 0 && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump))
        {
            const NavNode& a = mNodes[e.mFrom];
            const NavNode& b = mNodes[e.mTo];
            const s32 x1 = std::min(a.mX, b.mX);
            const s32 x2 = std::max(a.mX, b.mX);
            const s32 y1 = std::min(a.mY, b.mY) - 60;
            const s32 y2 = std::max(a.mY, b.mY);
            for (std::size_t fi = 0; e.mClear < 0 && fi < mInput.mFeatures.size(); fi++)
            {
                const NavFeature& f = mInput.mFeatures[fi];
                if (f.mKind != FeatureKind::eHazard || f.mB != 1 || f.mSwitch <= 0 || f.mHalf != a.mHalf || f.mX2 < x1 || f.mX1 > x2 || f.mY2 < y1 || f.mY1 > y2)
                {
                    continue;
                }
                s32 fy = 0;
                if (FloorNear((f.mX1 + f.mX2) / 2, a.mY, a.mHalf, 20, &fy) < 0)
                {
                    e.mClear = static_cast<s32>(fi);
                }
            }
        }
    }
}

} // namespace Bot
