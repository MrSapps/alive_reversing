#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../DomainHelpers.hpp"

#include "Ways.hpp"

namespace BotAe {

// One way for each pair of regions and each thing that shuts it: the cheapest, by what tells them apart (mCheapest).
void Domain::Builder::FindTheCheapestWayOfEachKindBetweenTwoRegions(Ways& ways)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::function<bool(s32 edge)>& edgeUsable = mEdgeUsable;
    const std::vector<NavEdge>& edges = mEdges;
    Domain& d = mD;
    std::map<std::tuple<s32, s32, s32>, std::pair<s32, std::size_t>>& cheapest = mCheapest;

    for (std::size_t i = 0; i < edges.size(); i++)
    {
        const NavEdge& e = edges[i];
        const s32 rf = d.mRegions[e.mFrom];
        const s32 rt = d.mRegions[e.mTo];
        if (rf == rt || (edgeUsable && !edgeUsable(static_cast<s32>(i))))
        {
            continue;
        }
        const bool barrier = nav.Condition(e, nullptr, nullptr);
        const s32 beatTo = SligBeat(nav, world, e.mTo);
        // (only that counts: among ways that are alike in it the first stays the one, as it always was. With
        // the cheapest by frames the Mudanchee trial went from no deaths to twenty-two.)
        // (nor one that starts from where a Slig that is awake stands on his level: the other way to the same
        // place is the one, where there is one. Bonewerkz' path 1: onto the lift by the hop from the platform, not
        // along the floor past the Slig.)
        bool beside = false;
        for (const SligAt& slig : world.mSligs)
        {
            const NavNode& at = nav.Nodes()[e.mFrom];
            beside = beside || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == at.mHalf && std::abs(slig.mY - at.mY) <= 10 && std::abs(slig.mX - at.mX) <= 200);
        }
        // (and of two that are alike the one that ends on a lift's platform where it is worked from)
        // (what was told apart before stays first: the rest only decides between ways that were alike)
        const s32 cost = (beatTo >= 0 && beatTo != SligBeat(nav, world, e.mFrom) ? 100 : 0) + (beside ? 4 : 0) + (e.mKind == EdgeKind::eHop && nav.Nodes()[e.mTo].mLiftStop < 0 ? 1 : 0) + (e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kStandJumpCost ? 50 : 0) +
                         // (nor one that things that fall too often bar, FallersBar, where another way gets to the same place)
                         (nav.Input().mIsAe && FallersBar(nav, world, e) ? 200 : 0) +
                         // (nor the running jump off a floor's end down to one under it, which is for a run from
                         // Slogs: the drop off that end, or the hop, stays the one a plan is made with)
                         (e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kRunDownCost ? 50 : 0) +
                         // (nor one that comes down more than a cell from the lever of an open gate it is to shut on
                         // Sligs, where another comes down by it)
                         (GateLeverFar(nav, world, e) ? 3 : 0) +
                         // (and onto a Slig's floor, the one that comes down in a shadow: Zulag 9's first level, "hop off
                         // the edge of your platform to land in the shadows while the Slig's back is turned", the hop from
                         // 587,340 to 487 against the drop to 562 by the Slig of 500..576)
                         (beatTo >= 0 && !nav.Nodes()[e.mTo].mHidden && !nav.Nodes()[e.mTo].mHiddenStill ? 2 : 0) +
                         // (nor one whose landing wakes a Slig asleep there, SleeperWokenLanding, which then needs it dead,
                         // where a quiet one goes the same way: Paramonia's path 1, onto the ledge of 2413..2463,705 by the
                         // Slig asleep at 2513, the running jump from 2313 was the one and the hoists up beside it, which it
                         // sleeps through (measured), were never looked at, so the Slig was to be dead first and nothing could
                         // get at it)
                         (SleeperWokenLanding(nav, world, e) != 0 ? 8 : 0) +
                         // (AO: nor a getting off the beast on the screen of a Slig in the background that shoots into the
                         // foreground, where another gets off onto the same floor: Paramonia's path 2, off at 4586,317 under
                         // the Slig of 4532 (patrolling, so no ZSight) was the one kept, and he was shot each time)
                         (e.mKind == EdgeKind::eDismount && ZShotScreen(nav, world, e.mTo) ? 16 : 0) +
                         // (AE, a run that saves Mudokons: nor one that comes down where a drill at work goes by, where another
                         // gets to the same place clear of it. The Mines' path 4, back from the ring of 10001: the fall from
                         // 2162,1400 to 2137,1500 was the one, into the pocket between the drill of 2088 that comes down to 1505
                         // and the one along the floor of 1900..2126, and they had him on the way out of it four times; "Jump back
                         // over the drill to the left ledge, and roll to the left" is the hop to 2062,1400.)
                         (mSaves && nav.Input().mIsAe && world.SweepOver(nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY, nav.Nodes()[e.mTo].mHalf) ? 20 : 0) +
                         // (AE, a run that saves Mudokons: nor one out of a cover from the Sligs in the background into the
                         // open, where another goes from it into a cover. Necrum's path 2, Secret 11, "jump down to the tall
                         // pipe": the drop from 1162,1660 to 1187,1780 left him three cells in the open and was never timed
                         // (GoToTask::ZLeap), the hop to 1262,1780 comes down in the pipe's cover.)
                         (mSaves && nav.Input().mIsAe && nav.Nodes()[e.mFrom].mZCover && !nav.Nodes()[e.mTo].mZCover && BackgroundShooters(nav, world, e.mTo) ? 2 : 0);
        // (and one onto the stop of a lift away, which waits for the lift brought there, apart from one that doesn't: Scrabania's
        // path 6, the beast's fall into the shaft of 4576 onto the lift at 1281 was kept, and its hop over the lift at the top
        // dropped, so the lift was brought down, and ridden back up, again and again)
        const auto key = std::make_tuple(rf, rt, CheapestApart(e, barrier));
        const auto found = cheapest.find(key);
        if (found == cheapest.end() || cost < found->second.first)
        {
            cheapest[key] = {cost, i};
        }
    }
}

} // namespace BotAe
