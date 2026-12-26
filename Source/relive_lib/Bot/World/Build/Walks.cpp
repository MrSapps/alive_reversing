#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace Bot {

// Over a screen's edge, where the floor goes on far off: the floor the game puts him on.
void NavGraph::LookForTheFloorFurtherOffWhereTheScreenEnds(Making& making)
{
    const NavNode& n = *making.mCell;
    s32& step = making.mStep;
    s32& nx = making.mNx;
    s32& fy = making.mFy;
    s32& nearLine = making.mNearLine;

    // (over a screen's edge where the floor goes on far off, as AO's cameras have: the game puts him on the first
    // floor down from 40 over him to 40 under, MapFollowMeAO's VCheckCollisionLineStillValid(40). Monsaic Lines'
    // path 1: off 5735,678 onto 6384,657, where the floor below at 757 was taken for where he would come down.)
    if (std::abs(nx - n.mX) > 3 * step)
    {
        nearLine = FloorBelow(nx, n.mY - 40, n.mHalf, &fy);
        if (nearLine >= 0 && fy > n.mY + 40)
        {
            nearLine = -1;
        }
        // (AO: none there, the first floor in the height of the start controller of the camera he comes into,
        // VSetXSpawn's fallback. The Rupture Farms return's path 4: off 3687,774 he comes out on the floor of
        // 4336,733, 41 over him, on the way to path 8.)
        if (nearLine < 0)
        {
            const s32 camLeft = FloorDiv(nx, mInput.mGrid.mW) * mInput.mGrid.mW;
            const s32 camTop = FloorDiv(n.mY, mInput.mGrid.mH) * mInput.mGrid.mH;
            for (const NavFeature& f : mInput.mFeatures)
            {
                if (f.mKind == FeatureKind::eStartController && f.mX1 >= camLeft && f.mX1 < camLeft + mInput.mGrid.mW && f.mY1 >= camTop && f.mY1 < camTop + mInput.mGrid.mH)
                {
                    nearLine = FloorBelow(nx, f.mY1, n.mHalf, &fy);
                    if (nearLine >= 0 && fy > f.mY2)
                    {
                        nearLine = -1;
                    }
                    break;
                }
            }
        }
    }
}

// The next cell on the floor: a walk, or a roll where a wall stops short of the floor or the ceiling is low; and off
// a lift's platform down its shaft.
void NavGraph::AddAWalkOrARollToTheNextCell(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    bool& standingWall = making.mStandingWall;
    s32& nearLine = making.mNearLine;

    const s32 to = NodeOnLine(nearLine, nx);
    if (to >= 0 && std::abs(mNodes[to].mX - nx) <= step / 2 && (!mNodes[to].mHazard || mNodes[to].mClear >= 0))
    {
        const bool roll = standingWall || n.mLow || mNodes[to].mLow;
        const std::vector<s32> barriers = BarriersBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf);
        const std::size_t before = edges.size();
        AddEdge(edges, from, to, roll ? EdgeKind::eRoll : EdgeKind::eWalk, roll ? kRollCost : kWalkCost, barriers.empty() ? -1 : barriers.front(), left);
        if (edges.size() > before && barriers.size() > 1)
        {
            edges.back().mMoreBarriers.assign(barriers.begin() + 1, barriers.end());
        }
        // Onto a lift's stop with the lift away at a stop below: walked off into the shaft he comes down
        // on its platform, where that is no fall to die of. (Terminal 5: the lift at 1975..2051 waits
        // at 720, and its top stop at 619 is how the walkthrough gets to "the lower pair of blind
        // Mudokons": off the floor at 620.)
        // (or off another lift's platform: the final Zulag's lift of 2075..2151, from which the walkthrough
        // goes on down "the last lift on the right", waiting at 1240 under its stop at 1120)
        if (mNodes[to].mLiftStop >= 0 && n.mLiftStop != mNodes[to].mLiftStop && (n.mLiftStop < 0 || std::abs(mInput.mFeatures[n.mLiftStop].mX1 - mInput.mFeatures[mNodes[to].mLiftStop].mX1) > 2) && !roll)
        {
            s32 under = -1;
            for (std::size_t k = 0; k < mNodes.size(); k++)
            {
                const NavNode& other = mNodes[k];
                if (other.mLiftStop >= 0 && other.mLiftStop != mNodes[to].mLiftStop && other.mX == mNodes[to].mX && other.mHalf == n.mHalf && other.mY > mNodes[to].mY &&
                    SameShaft(mInput.mFeatures[other.mLiftStop], mInput.mFeatures[mNodes[to].mLiftStop]) && (under < 0 || other.mY < mNodes[under].mY))
                {
                    under = static_cast<s32>(k);
                }
            }
            // (less what the game forgives of a long fall, as off the end of a floor: the Rupture Farms return's path 4, off 1389,317 with the lift at 675 he
            // came down on it at 1439 and walked on)
            const s32 fall = under < 0 ? 0 : mNodes[under].mY - n.mY;
            if (under >= 0 && (fall - (fall > mInput.mFallForgive ? mInput.mFallForgive : 0)) * (n.mHalf ? 2 : 1) < kDeadlyFall)
            {
                AddEdge(edges, from, under, EdgeKind::eFall, 20 + (mNodes[under].mY - n.mY) / 4, -1, left);
                edges.back().mShaft = mNodes[to].mLiftStop;
            }
            // (or it is the lift's lowest stop, with a floor under the shaft: down to that, the lift
            // away up. Terminal 5: "pull the lever twice to make the lift go back up", then "fall to
            // the bottom level", the floor at 1240 under the lift that waits at 1160.)
            s32 by = 0;
            s32 drop = 0;
            const s32 belowLine = under < 0 ? FloorBelow(nx, mNodes[to].mY + 13, n.mHalf, &by, &drop) : -1;
            const s32 down = belowLine >= 0 ? NodeOnLine(belowLine, nx) : -1;
            if (down >= 0 && std::abs(mNodes[down].mX - nx) <= step / 2 && (by - n.mY) * (n.mHalf ? 2 : 1) < kDeadlyFall && !mNodes[down].mHazard)
            {
                AddEdge(edges, from, down, EdgeKind::eFall, 20 + (by - n.mY) / 4, -1, left);
                edges.back().mShaft = mNodes[to].mLiftStop;
            }
        }
    }
}

} // namespace Bot
