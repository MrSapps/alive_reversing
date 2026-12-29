#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"
#include <set>

namespace Bot {

// AO: the first cell past the gap between two screens is come into at a walk and not stopped in, so only the walk on
// starts from it.
void NavGraph::DropTheWaysIntoTheCellPastAGapBetweenScreens(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // AO: the first cell past the gap between two cameras is come into at a walk and not stopped in (a step back
    // to it is a step back over the gap: he comes out of the gap half a cell off the cells), so nothing but the
    // walk on starts from it. Rupture Farms' path 16: the running jump up from 2288,315 was never got to; the one
    // from 2313 is.
    // (but a running jump on the way he came in is gone on into at the run: the Scrabanian Temple's path 4, back from
    // 2288 to 1639 and over the gap to 1464, where only the hop from a stand at 1564 was left, and he hung from its
    // far side with the Scrab after him)
    {
        std::map<s32, std::set<bool>> entered;
        for (const NavEdge& e : edges)
        {
            if (e.mKind == EdgeKind::eWalk && std::abs(mNodes[e.mTo].mX - mNodes[e.mFrom].mX) > 3 * GridStep(mNodes[e.mFrom].mHalf))
            {
                entered[e.mTo].insert(mNodes[e.mTo].mX < mNodes[e.mFrom].mX);
            }
        }
        edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const NavEdge& e)
                                   {
                                       const auto it = entered.find(e.mFrom);
                                       if (it == entered.end() || e.mKind == EdgeKind::eWalk)
                                       {
                                           return false;
                                       }
                                       return !(e.mKind == EdgeKind::eRunJump && e.mFeature < 0 && it->second.count(e.mLeft) != 0);
                                   }),
                    edges.end());
    }
}

// Running jumps along one floor where the first comes down in the run-up of the next: he does not stop between them,
// so two or three become one way.
void NavGraph::JoinRunningJumpsAlongOneFloorIntoOne(Making& making)
{
    // (where the game made the jumps he stops where each comes down, and no line takes two for one: WorldView::LineCost. A long floor full of them had a hundred thousand pairs)
    if (mInput.mMeasured && !mInput.mRide)
    {
        return;
    }
    std::vector<NavEdge>& edges = making.mEdges;

    // Running jumps along one floor where the first comes down in the run-up of the next: taken together he
    // never stops between them (he lands running if the way and the run button stay held). Two, and three.
    {
        const std::size_t plain = edges.size();
        for (s32 pass = 0; pass < 2; pass++)
        {
            const std::size_t have = edges.size();
            for (std::size_t i = pass == 0 ? 0 : plain; i < have; i++)
            {
                const NavEdge a = edges[i];
                if (a.mKind != EdgeKind::eRunJump || a.mFeature >= 0 || a.mShaft >= 0 || mNodes[a.mFrom].mY != mNodes[a.mTo].mY || a.mX3 != 0)
                {
                    continue;
                }
                const s32 dir = a.mLeft ? -1 : 1;
                const s32 land = mNodes[a.mTo].mX;
                for (std::size_t k = 0; k < plain; k++)
                {
                    const NavEdge b = edges[k];
                    if (b.mKind != EdgeKind::eRunJump || b.mFeature >= 0 || b.mShaft >= 0 || b.mLeft != a.mLeft || mNodes[b.mFrom].mLine != mNodes[a.mTo].mLine || mNodes[b.mFrom].mY != mNodes[b.mTo].mY)
                    {
                        continue;
                    }
                    // (floor to run on from where he lands to where the next one's run-up begins)
                    bool floor = (b.mX - land) * dir >= GridStep(mNodes[a.mTo].mHalf);
                    for (s32 x = land; floor && (mNodes[b.mFrom].mX - x) * dir > 0; x += dir * GridStep(mNodes[a.mTo].mHalf))
                    {
                        const s32 on = NodeOnLine(mNodes[a.mTo].mLine, x);
                        floor = on >= 0 && std::abs(mNodes[on].mX - x) <= 2 && !mNodes[on].mHazard && !mNodes[on].mLow;
                    }
                    if (floor)
                    {
                        NavEdge both = a;
                        both.mTo = b.mTo;
                        both.mCost = a.mCost + b.mCost - 20;
                        (a.mX2 == 0 ? both.mX2 : both.mX3) = b.mX;
                        edges.push_back(both);
                    }
                }
            }
        }
    }
}

// AO: a walk onto a trap door that starts shut, from a cell in the zone that opens it, is no way: it is open by the
// time he is there.
void NavGraph::DropWalksOntoATrapDoorThatItsZoneOpens(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // (AO: onto a trap door that starts shut, from a cell in the zone that opens it: it is open by the time he is at it,
    // whatever its switch was when the way was planned. The Paramonian Temple's nest, camera 3: the invisible switch of
    // 3375..3526 opens the trap door of 3476 under the way; run on over it, he went down it to the Paramites under it.)
    edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const NavEdge& e)
                                   {
                                       if ((e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll) || mNodes[e.mTo].mTrapDoor < 0)
                                       {
                                           return false;
                                       }
                                       const NavFeature& door = mInput.mFeatures[mNodes[e.mTo].mTrapDoor];
                                       const NavNode& from = mNodes[e.mFrom];
                                       if (!door.mStartClosed || door.mSwitch <= 1 || door.mB > 0)
                                       {
                                           return false;
                                       }
                                       for (const NavFeature& z : mInput.mFeatures)
                                       {
                                           if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == door.mSwitch && z.mA == 0 && (z.mAnyScale || z.mHalf == from.mHalf) &&
                                               from.mX >= z.mX1 && from.mX <= z.mX2 && from.mY - 10 >= z.mY1 && from.mY - 10 <= z.mY2)
                                           {
                                               return true;
                                           }
                                       }
                                       return false;
                                   }),
                    edges.end());
}

// Thrown out of a well to a cell at a ledge's edge that can be caught (its TLV says so, at his scale), he ends with his hands on it: the game looks for an
// edge as he comes down and asks no key (the rule of the game's side, NavInput::mThrownAtALedgeHeHangs)
void NavGraph::MakeWaysThrownAtALedgeHang(Making& making)
{
    static const s32 kAtItsTop = 12; // search: the floor of a ledge is at the top of its edge's box
    for (NavEdge& e : making.mEdges)
    {
        if (!mInput.mThrownAtALedgeHeHangs || e.mWell < 0 || e.mHung || e.mMeasured)
        {
            continue;
        }
        const NavNode& to = mNodes[static_cast<std::size_t>(e.mTo)];
        e.mHung = std::any_of(mInput.mFeatures.begin(), mInput.mFeatures.end(), [&to](const NavFeature& f) {
            return f.mKind == FeatureKind::eEdge && f.mA == 1 && f.mHalf == to.mHalf && to.mX >= f.mX1 && to.mX <= f.mX2 && std::abs(to.mY - f.mY1) <= kAtItsTop;
        });
    }
}

// A fall that ends hung from a ledge does so however he went off: the other falls between the same two cells too.
void NavGraph::MakeEveryFallBetweenTwoCellsHangIfOneDoes(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // A fall that ends hung from a ledge does so however he went off: the other falls between the same two cells
    for (NavEdge& e : edges)
    {
        for (std::size_t i = 0; e.mKind == EdgeKind::eFall && !e.mHung && i < edges.size(); i++)
        {
            e.mHung = edges[i].mHung && edges[i].mFrom == e.mFrom && edges[i].mTo == e.mTo;
        }
    }
}

// Pulled up onto a ledge he reaches into the cell ahead: with an electric wall there, only while it is off.
void NavGraph::MakePullUpsWaitForAnElectricWallToBeOff(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // Pulled up onto a ledge (a hoist, a hop or a running jump that catches one) he reaches into the cell ahead:
    // with an electric wall there, only while that is off
    for (NavEdge& e : edges)
    {
        const NavNode& a = mNodes[e.mFrom];
        const NavNode& b = mNodes[e.mTo];
        s32 dir = 0;
        if (e.mKind == EdgeKind::eHoistUp && e.mFeature >= 0 && mInput.mFeatures[e.mFeature].mDir != 2)
        {
            dir = mInput.mFeatures[e.mFeature].mDir == 0 ? -1 : 1;
        }
        else if ((e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && b.mY < a.mY - 20)
        {
            dir = e.mLeft ? -1 : 1;
        }
        if (dir != 0)
        {
            const s32 fence = BarrierBetween(b.mX, b.mX + dir * GridStep(b.mHalf), b.mY, b.mHalf);
            if (fence >= 0 && !mInput.mFeatures[fence].mSolid)
            {
                e.mFence = fence;
            }
        }
        // A slam door under the flight, on the floor he leaves: he runs into it while it is shut (Hops gives its own as the edge's feature)
        const bool flies = e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump;
        const bool toldOf = e.mFeature >= 0 && mInput.mFeatures[e.mFeature].mKind == FeatureKind::eBarrier;
        const s32 door = flies && !toldOf && e.mFence < 0 ? BarrierBetween(a.mX, b.mX, a.mY, a.mHalf) : -1;
        if (door >= 0 && mInput.mFeatures[door].mSolid)
        {
            e.mFence = door;
        }
    }
}

// An electric wall kills what its beam touches: into a cell it reaches only while the wall is off.
void NavGraph::MakeWaysPastAnElectricWallWaitForItToBeOff(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // An electric wall kills what its beam touches: four pixels to each side of where the map puts it, which is
    // its left edge, up from the floor it stands on. Put on the line between two cells it gets him in either,
    // his box being 13 to each side (the Slig Barracks' path 1: the walls at 2000 and 2075 on the floor at 380,
    // their boxes read from the game). Into such a cell only while the wall is off.
    for (NavEdge& e : edges)
    {
        const NavNode& b = mNodes[e.mTo];
        for (std::size_t i = 0; e.mFence < 0 && i < mInput.mFeatures.size(); i++)
        {
            const NavFeature& f = mInput.mFeatures[i];
            if (f.mKind == FeatureKind::eBarrier && f.mBeam && (f.mAnyScale || f.mHalf == b.mHalf) && std::abs(b.mX - f.mX1) <= kBeamReach && b.mY >= f.mY1 && b.mY <= f.mY2 + kBeamUnder)
            {
                e.mFence = static_cast<s32>(i);
            }
        }
    }
}

// A step into a passage to another screen of this path ends on that screen.
void NavGraph::EndAStepIntoAPassageOnTheScreenItNames(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // A transition to another screen of this same path (a passage that is not shown: he goes in at one end and is
    // put on the screen it names, as far into it as he was into the one he left): a step into its box ends on
    // that screen. And it is no way out of the path. (Bonewerkz' Executive Office: the crawl from the drills to
    // the Slogs' lever, 1887 to 2262. Measured: rolled into at 1862, he was at 2262 the frame after.)
    const auto within = [&](const NavNode& n) -> const NavFeature*
    {
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mKind == FeatureKind::ePathExit && f.mDestPath < 0 && f.mDestLevel < 0 && f.mDestCamera >= 0 && n.mX >= f.mX1 && n.mX <= f.mX2 && n.mY >= f.mY1 - 4 && n.mY <= f.mY2 + 4)
            {
                return &f;
            }
        }
        return nullptr;
    };
    for (NavEdge& e : edges)
    {
        const NavNode& b = mNodes[e.mTo];
        const NavFeature* box = within(b);
        if (!box || within(mNodes[e.mFrom]) == box || (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll))
        {
            continue;
        }
        s32 cell = -1;
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mCamera == box->mDestCamera && f.mCell >= 0 && &f != box)
            {
                cell = f.mCell;
                break;
            }
        }
        if (cell < 0)
        {
            continue;
        }
        const s32 x = (cell % 256) * mInput.mCamW + b.mX % mInput.mCamW;
        const s32 y = (cell / 256) * mInput.mCamH + b.mY % mInput.mCamH;
        const s32 to = NodeAt(x, y, b.mHalf, 12);
        if (to >= 0 && std::abs(mNodes[to].mX - x) <= GridStep(b.mHalf) / 2)
        {
            e.mTo = to;
        }
    }
}

} // namespace Bot
