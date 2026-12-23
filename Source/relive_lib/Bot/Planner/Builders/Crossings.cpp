#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../DomainHelpers.hpp"

namespace Bot {

// An edge that comes down from over a floor onto the side of an open gate across it that the gate's lever is on,
// anywhere but where that lever is pulled from
static bool GateLeverFar(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (from.mY >= to.mY - 30)
    {
        return false;
    }
    for (const NavFeature& gate : nav.Input().mFeatures)
    {
        if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mA != 0 || gate.mHalf != to.mHalf || std::abs(gate.mY1 - to.mY) > 10 || world.Switch(gate.mSwitch) != 0)
        {
            continue;
        }
        const s32 gateX = (gate.mX1 + gate.mX2) / 2;
        for (const Entity& en : world.mEntities)
        {
            if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - to.mY) <= 30 && (en.CentreX() - gateX) * (to.mX - gateX) > 0 && std::abs(to.mX - gateX) <= 150 &&
                Domain::UseNode(nav, en, nullptr) != e.mTo)
            {
                return true;
            }
        }
    }
    return false;
}

static bool SmashableSlig(const NavGraph& nav, const World& world, const Entity& slig);

void Domain::Builder::Crossings()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<std::pair<const Entity*, const BeamArea*>> alarms = AlarmSpawners(nav, world);
    const std::vector<AoScrabLift> scrabLifts = AoScrabLifts(nav, world);
    const std::function<bool(s32 edge)>& edgeUsable = mEdgeUsable;
    const std::vector<NavEdge>& edges = mEdges;
    Domain& d = mD;
    std::map<std::tuple<s32, s32, s32>, std::pair<s32, std::size_t>>& cheapest = mCheapest;
    std::set<s32>& looseLines = mLooseLines;
    std::map<s32, std::vector<u32>>& zapLines = mZapLines;
    // From region to region
    // (one way for each pair of regions and each thing that shuts it: the first there is, but one that does not
    // come onto a floor a Slig walks before one that does. The Barracks' path 7: of the ways up from 862,200 the
    // first in the list was a running jump onto the ledge the Slig walks, and the hoist beside it onto the
    // other ledge was never looked at.)
    // Electric walls that are off, across a floor a Slig of the map walks: on, they get it as it walks its beat
    // (ElectricWall.cpp: what is within four pixels of the beam). Nothing is crossed onto that floor until they
    // have: the path has put the way to be rid of those Sligs there. (Bonewerkz' first annex: "say Work and pull
    // your own lever at the same time. When both Sligs are vaporized ...".)
    // The floors (their lines) a Slog that is after him is on with no bone to keep it there: not come down onto.
    // And where a thing falls over and over on to such a floor, a bone thrown under it puts the Slog there for
    // as long as it eats. (Bonewerkz' first annex: "Hit the bone sack, pick up the bone and throw it so that the
    // Slog gets crushed by the falling boxes".)
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1)
        {
            continue;
        }
        for (const Entity& mud : world.mEntities)
        {
            if (AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                mCycledBy[lever.mSwitch] = mud.mId;
            }
        }
    }
    for (const SlogAt& slog : world.mSlogs)
    {
        // (in AO one awake that isn't after him yet is as good as: it is angered by him coming within 100 of it, and then
        // it is (AO Slog::Brain_1_Idle). Not on a floor with a way out between it and where he comes onto it, which he
        // takes before he is by it: Scrabania's path 9, the bird portal at 4561 with the Slog at 4650. On the floor of
        // the two at 2438 and 2544 there is none: "head right and jump in the well before the Slogs can react".)
        const bool idleAo = !nav.Input().mIsAe && !slog.mChasing && !slog.mAsleep;
        const s32 at = (slog.mChasing || idleAo) && !slog.mAsleep && !world.SlogFed(slog) ? nav.NodeAt(slog.mX, slog.mY, false, 30) : -1;
        // (not on a floor with a stretch of Slogs' own: that is shut and opened by its bones. FeeCo's path 9, where
        // the last bone is thrown down and run from.)
        bool penned = false;
        for (const Entity& pen : world.mEntities)
        {
            penned = penned || (pen.mKind == EntityKind::eSlog && !pen.mGone && pen.mInputs[3] > pen.mInputs[2] && std::abs(pen.mInputs[4] - slog.mY) <= 30);
        }
        if (at >= 0 && !penned)
        {
            looseLines.insert(nav.Nodes()[at].mLine);
            mLooseAt.insert({nav.Nodes()[at].mLine, {slog.mX, nav.Nodes()[at].mHalf}});
            if (idleAo)
            {
                mIdleAoSlogs.insert({slog.mX, slog.mY});
            }
        }
    }
    // (and in AO one awake by the map whose screen isn't loaded yet: it is there when he comes onto it, and he is near it
    // by then. Scrabania's path 9: the two at 2438 and 2544, seen only as he came onto their screen at 2313.)
    for (const Entity& en : world.mEntities)
    {
        if (nav.Input().mIsAe || en.mKind != EntityKind::eSlog || en.mGone || en.mLive)
        {
            continue;
        }
        const s32 at = nav.NodeAt(en.CentreX(), en.mY2, en.mHalf, 30);
        if (at >= 0)
        {
            looseLines.insert(nav.Nodes()[at].mLine);
            mLooseAt.insert({nav.Nodes()[at].mLine, {en.CentreX(), nav.Nodes()[at].mHalf}});
            mIdleAoSlogs.insert({en.CentreX(), en.mY2});
        }
    }
    d.mStart.Set(Key::kSlogLoose, looseLines.empty() ? 0 : 1);
    for (const RockAt& faller : world.mFallers)
    {
        if (faller.mFallIn < 0 || looseLines.empty())
        {
            continue;
        }
        for (const s32 line : looseLines)
        {
            s32 under = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mLine == line && node.mHalf == faller.mHalf && std::abs(node.mX - faller.mX) <= 25 && node.mY > faller.mY && (under < 0 || std::abs(node.mX - faller.mX) < std::abs(nav.Nodes()[under].mX - faller.mX)))
                {
                    under = static_cast<s32>(n);
                }
            }
            if (under < 0)
            {
                continue;
            }
            const s32 floorY = nav.Nodes()[under].mY;
            s32 standAt = -1;
            s32 off = 0;
            u32 standAim = 0;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mLine == line || node.mHalf != faller.mHalf || node.mHazard || node.mLow || node.mY > floorY - 50 || node.mY < floorY - 200 || std::abs(node.mX - faller.mX) > 200 || std::abs(node.mX - faller.mX) < kFallerClear)
                {
                    continue;
                }
                u32 aim = 0;
                s32 frames = 0;
                s32 downX = 0;
                const s32 fx = faller.mX;
                const auto near = [fx](s32 x)
                {
                    return std::abs(x - fx) <= 45;
                };
                if (BoneThrow(nav, static_cast<s32>(n), fx - 80, fx + 80, floorY, aim, frames, &downX, near) && (standAt < 0 || std::abs(downX - fx) < off))
                {
                    standAt = static_cast<s32>(n);
                    off = std::abs(downX - fx);
                    standAim = aim;
                }
            }
            if (standAt < 0)
            {
                continue;
            }
            DomainStep bait;
            bait.mKind = StepKind::eBaitSlog;
            bait.mEdge = standAt;
            bait.mOther = standAim | (static_cast<u32>(faller.mX) << 8);
            add("Throw a bone under the falling thing at " + std::to_string(faller.mX) + " for the Slog from " + std::to_string(nav.Nodes()[standAt].mX) + "," + std::to_string(nav.Nodes()[standAt].mY), {{Key::kRegion, d.mRegions[standAt] + 1}, {Key::kSlogLoose, 1}}, {{Key::kSlogLoose, 0}}, 300, bait);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
    {
        std::set<std::pair<u32, s32>> done;
        for (const NavFeature& wall : nav.Input().mFeatures)
        {
            if (wall.mKind != FeatureKind::eBarrier || !wall.mBeam || wall.mSwitch <= 1)
            {
                continue;
            }
            // (on already, and the Slig not got yet: the wait for it is what there is to do)
            const s32 shut = wall.mStartClosed ? 0 : 1;
            const s32 at = nav.NodeAt((wall.mX1 + wall.mX2) / 2, wall.mY2, wall.mHalf, 30);
            if (at < 0)
            {
                continue;
            }
            for (const Entity& slig : world.mEntities)
            {
                // (one the map puts there awake, and not a spawner's)
                const s32 home = slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 ? nav.NodeAt(slig.CentreX(), slig.mY2, slig.mHalf, 30) : -1;
                if (home < 0 || nav.Nodes()[home].mLine != nav.Nodes()[at].mLine)
                {
                    continue;
                }
                // (with the wall on already: only a Slig whose beat has been seen to go through where it stands.
                // One that stops short of it is not waited for. FeeCo's path 9, the wall of switch 50: twelve
                // waits of two thousand frames.)
                if (world.Switch(wall.mSwitch) == shut)
                {
                    bool through = false;
                    const s32 wx = (wall.mX1 + wall.mX2) / 2;
                    for (const SligAt& live : world.mSligs)
                    {
                        through = through || (slig.mLive && std::abs(live.mX - slig.mLiveX) <= 8 && std::abs(live.mY - slig.mLiveY) <= 8 && live.mBeatMax > live.mBeatMin && wx >= live.mBeatMin - 12 && wx <= live.mBeatMax + 12);
                    }
                    if (!through)
                    {
                        continue;
                    }
                }
                if (!done.insert({slig.mId, wall.mSwitch}).second)
                {
                    continue;
                }
                // (AE, saving them, the Brewery's path 5 (Zulag 6): only a wall that flashes on by a lever pulled from a zone that
                // puts it off again, and that pulled over and over, timed to the Slig (ZapPulseTask): "Pull the lever repeatedly
                // until you hear the Slig above get zapped". Lever sw37 at 1225,600 and its wall at 1350,460, under the zone of
                // 1125..1503,600: planned as on for good, the wait never ended. And not the wall of 1050 (switch 36): the Slig
                // of 1100..1375 never walks into it.)
                if (mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mPath == 5)
                {
                    const Entity* lever = world.mZapFailed.count(slig.mId) != 0 ? nullptr : world.Find(Domain::FlashLever(nav, world, wall.mSwitch));
                    const s32 use = lever ? UseNode(nav, *lever, nullptr) : -1;
                    if (use < 0 || d.mRegions[use] < 0)
                    {
                        continue;
                    }
                    std::vector<u32>& line = zapLines[nav.Nodes()[at].mLine];
                    if (std::find(line.begin(), line.end(), slig.mId) == line.end())
                    {
                        line.push_back(slig.mId);
                    }
                    DomainStep pulse;
                    pulse.mKind = StepKind::eZapPulse;
                    pulse.mEntity = lever->mId;
                    pulse.mOther = slig.mId;
                    pulse.mEdge = wall.mX1;
                    add("Pulse Lever#" + std::to_string(lever->mId) + " sw" + std::to_string(wall.mSwitch) + " to zap Slig#" + std::to_string(slig.mId), {regionFact(use), {Key::Mud(slig.mId), 0}}, {{Key::Mud(slig.mId), 2}}, 400, pulse);
                    continue;
                }
                std::vector<u32>& line = zapLines[nav.Nodes()[at].mLine];
                if (std::find(line.begin(), line.end(), slig.mId) == line.end())
                {
                    line.push_back(slig.mId);
                }
                DomainStep wait;
                wait.mKind = StepKind::eZapWait;
                wait.mEntity = slig.mId;
                add("ElectricWall sw" + std::to_string(wall.mSwitch) + " gets Slig#" + std::to_string(slig.mId), {{Key::Switch(wall.mSwitch), shut}, {Key::Mud(slig.mId), 0}}, {{Key::Mud(slig.mId), 2}}, 50, wait);
            }
        }
    }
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
    const std::size_t crossFrom = d.mActions.size();
    for (std::size_t i = 0; i < edges.size(); i++)
    {
        const NavEdge& e = edges[i];
        const s32 rf = d.mRegions[e.mFrom];
        const s32 rt = d.mRegions[e.mTo];
        if (rf == rt || (edgeUsable && !edgeUsable(static_cast<s32>(i))))
        {
            continue;
        }
        s32 condSwitch = 0;
        s32 condValue = 0;
        const bool barrier = nav.Condition(e, &condSwitch, &condValue);
        if (cheapest[std::make_tuple(rf, rt, CheapestApart(e, barrier))].second != i)
        {
            continue;
        }
        // (AO: nor down a lift's shaft with the lift standing at that stop now: it stays where it was last ridden to, and
        // the way down is onto it, not past it. The Rupture Farms return's path 4: "fall 1389,675 -> 1414,774" with the lift
        // at 675, planned on, and the walk to it went round by the far screen into the Slig there.)
        if (nav.Input().mLiftsStay && e.mShaft >= 0)
        {
            const NavFeature& stop = nav.Input().mFeatures[static_cast<std::size_t>(e.mShaft)];
            if (world.LiftAtStop(stop.mX1, stop.mX2, stop.mY1, stop.mA != 0))
            {
                continue;
            }
            // (nor where the way to it is that lift, ridden down to that stop: it is there then. Planned from its top stop
            // with the lift up there, the same fall.)
            std::vector<s32> way;
            if (mAbeNode >= 0 && mAbeNode != e.mFrom &&
                !nav.FindPath(mAbeNode, e.mFrom, [&nav, &stop](const NavEdge& w) -> s32
                              {
                                  const s32 a = nav.Nodes()[w.mFrom].mLiftStop;
                                  const s32 b = nav.Nodes()[w.mTo].mLiftStop;
                                  const bool same = w.mKind == EdgeKind::eLift && ((a >= 0 && nav.Input().mFeatures[static_cast<std::size_t>(a)].mB == stop.mB) ||
                                                                                   (b >= 0 && nav.Input().mFeatures[static_cast<std::size_t>(b)].mB == stop.mB));
                                  return same ? -1 : w.mCost;
                              },
                              way))
            {
                continue;
            }
        }
        std::vector<Goap::Fact> pre{regionFact(e.mFrom)};
        // (AE, saving them: a hop over a scrap of floor, NavEdge::mOverScrap, once the Mudokons of the floor it lands on are
        // saved, as Bot's costs have it: till then they are chanted for from above. The Barracks' path 5, Secret 19's pair
        // at 3237,2300 under 3137,2180: planned as a way to them, the rescue found it refused and was given up, bk_v118.)
        for (const u32 id : nav.Input().mIsAe && mSaves ? OverScrapMudokons(nav, world, e) : std::vector<u32>{})
        {
            pre.push_back({Key::Mud(id), 1});
        }
        // (AO: on from the floor of a Slig that a timed mine by it can get, off the far side of it from that mine: with it
        // dead first. Walked by under its nose it wakes and shoots: the Rupture Farms return's path 4, the Slig of 3612 by
        // the mine of 3587, on the way to path 8 at 3687.)
        for (const Entity& slig : nav.Input().mIsAe ? NoneOf<Entity>() : world.mEntities)
        {
            s32 arm = -1;
            const Entity* mine = slig.mKind == EntityKind::eSlig && !d.mStart.Has({Key::Mud(slig.mId), 2}) ? TimedMineFor(nav, world, slig, &arm, nullptr) : nullptr;
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            if (mine && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[arm].mLine && nav.Nodes()[e.mTo].mLine != nav.Nodes()[arm].mLine &&
                (nav.Nodes()[e.mFrom].mX - sx) * (sx - mine->CentreX()) > 0)
            {
                pre.push_back({Key::Mud(slig.mId), 2});
            }
        }
        // (onto the stop of a lift away: once it is brought there)
        if (OntoLiftAway(nav, world, e))
        {
            pre.push_back({Key::LiftAt(nav.Nodes()[e.mTo].mLiftStop), 1});
        }
        // (AO, saving them: and onto the stop of one there now, while it still is: a way off another of its stops takes it away
        // (Key::LiftAt in the start, and given by the ways off its stops))
        else if (mSaves && nav.Input().mLiftsStay && e.mKind != EdgeKind::eLift && nav.Nodes()[e.mTo].mLiftStop >= 0 && nav.Nodes()[e.mFrom].mLiftStop < 0 &&
                 d.mStart.Get(Key::LiftAt(nav.Nodes()[e.mTo].mLiftStop)) == 1)
        {
            pre.push_back({Key::LiftAt(nav.Nodes()[e.mTo].mLiftStop), 1});
        }
        // (onto the beast he rides where it comes once its bell is rung)
        // (AO: a lift ridden past a floor a Slig is awake on: with those Sligs dead)
        {
            std::vector<u32> past;
            LiftPastSligs(nav, world, e, &past);
            for (const u32 slig : past)
            {
                pre.push_back({Key::Mud(slig), 2});
            }
        }
        const s32 mountSwitch = e.mKind == EdgeKind::eMount ? MountFrom(nav, world, e.mFrom) : 0;
        if (mountSwitch > 0)
        {
            pre.push_back({Key::Switch(mountSwitch), 1});
        }
        // (ridden onto a Slig's floor: with it dead. Scrabania's path 1, the Slig of 1501..2599 the guide smashes with
        // the rock of the lever at 2577 before he rides by.)
        if (const u32 guard = RideOntoSlig(nav, world, e))
        {
            pre.push_back({Key::Mud(guard), 2});
        }
        // (AE, saving them: trap doors that a zone over their screen opens and shuts by turns while he is on it: no
        // condition, the GoToTask crosses them as they shut and goes down with them as they open. Necrum's path 5.)
        const bool zoneTimed = barrier && mSaves && Domain::ZoneCycled(nav, condSwitch, nav.Nodes()[e.mFrom].mX, nav.Nodes()[e.mFrom].mY) &&
                               Domain::ZoneCycled(nav, condSwitch, nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY);
        if (barrier && !zoneTimed)
        {
            // (an electric wall whose lever an angry Mudokon keeps pulling is off by turns: crossed while he is at
            // it, when it is off (the GoToTask times it). Zulag 6: "Walk through the electric fences when turned
            // off. At least the pattern is predictable", two walls on floor 880 of switch 33, one on when the other
            // is off, and the angry worker at lever 33.)
            // (and so is a trap door of such a lever: open by turns, gone through when it is. Zulag 6's top floor:
            // "stand over the right edge of the trapdoors, so you'll drop down")
            const bool trapDoor = e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eTrapDoor && nav.Input().mFeatures[e.mFeature].mSwitch == condSwitch;
            const auto worker = nav.BeamOf(e) >= 0 || trapDoor ? mCycledBy.find(condSwitch) : mCycledBy.end();
            if (worker != mCycledBy.end())
            {
                pre.push_back({Key::Calm(worker->second), 0});
            }
            else
            {
                // (onto a lift stop its mover brings it to with that switch on, which it is, the lift having been
                // ridden off since: with it brought back. Zulag 14: the Slig took it down to 880, 40 still on.)
                const s32 stop = nav.Nodes()[e.mTo].mLiftStop;
                const bool moverStop = stop >= 0 && nav.Nodes()[e.mFrom].mLiftStop < 0 && nav.Input().mFeatures[stop].mSwitch == condSwitch;
                const bool liftHere = moverStop && world.LiftAtStop(nav.Input().mFeatures[stop].mX1, nav.Input().mFeatures[stop].mX2, nav.Nodes()[e.mTo].mY, nav.Input().mFeatures[stop].mA != 0);
                // (AE, with lifts called back with their levers (World::mCallLifts, LiftCalls): the lift there or brought there, whichever
                // way the switch of its mover is)
                if (moverStop && nav.Input().mIsAe && world.mCallLifts)
                {
                    if (!liftHere)
                    {
                        pre.push_back({Key::LiftAt(stop), 1});
                    }
                }
                else if (moverStop && world.Switch(condSwitch) == condValue && !liftHere)
                {
                    pre.push_back({Key::LiftAt(stop), 1});
                }
                else
                {
                    pre.push_back({Key::Switch(condSwitch), condValue});
                }
            }
        }
        s32 throughGate = 0;
        // On along a floor that Sligs walk under a security orb (they are not to be taken over), from the side of
        // an open gate that its lever is on: with the gate shut on them first. (FeeCo's Executive Offices: "hop
        // right to land beside the lever and pull it, all while the Sligs are at the left side, raising a
        // slamdoor to prevent them from shooting you".)
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            for (const NavFeature& gate : nav.Input().mFeatures)
            {
                // (down onto that floor on the lever's side from over it: the dearer the further from the lever it comes
                // down, there is no time for a walk. Of the drop to 2012 and the hop to 2087 there, by the lever at
                // 2087, the hop: dropped, he was shot 65 frames on with the lever a cell away.)
                if (gate.mKind == FeatureKind::eBarrier && gate.mSolid && !gate.mBeam && !gate.mStartClosed && gate.mSwitch > 1 && gate.mA == 0 && gate.mHalf == to.mHalf && std::abs(gate.mY1 - to.mY) <= 10 && from.mY < to.mY - 30 &&
                    world.Switch(gate.mSwitch) == 0)
                {
                    const s32 gateX = (gate.mX1 + gate.mX2) / 2;
                    for (const Entity& en : world.mEntities)
                    {
                        if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - to.mY) <= 30 && (en.CentreX() - gateX) * (to.mX - gateX) > 0 && std::abs(to.mX - gateX) <= 150)
                        {
                            throughGate = std::max(throughGate, std::abs(en.CentreX() - to.mX) * 4);
                        }
                    }
                }
                if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mA != 0 || gate.mHalf != from.mHalf || std::abs(gate.mY1 - from.mY) > 10 ||
                    std::abs(to.mY - from.mY) > 10)
                {
                    continue;
                }
                const s32 gx = (gate.mX1 + gate.mX2) / 2;
                const s32 cam = nav.CameraOf(gx, from.mY - 5);
                bool orb = false;
                bool sligs = false;
                s32 leverX = 0;
                bool lever = false;
                for (const Entity& en : world.mEntities)
                {
                    orb = orb || (en.mKind == EntityKind::eSecurityOrb && !en.mGone && nav.CameraOf(en.mX1, en.mY1) == cam);
                    sligs = sligs || (en.mKind == EntityKind::eSlig && !en.mGone && en.mHalf == from.mHalf && std::abs(en.mY2 - from.mY) <= 30 && nav.CameraOf(en.CentreX(), en.mY2 - 5) == cam);
                    if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - from.mY) <= 30)
                    {
                        lever = true;
                        leverX = en.CentreX();
                    }
                }
                // (on away from the gate: back towards it is no going on)
                if (orb && sligs && lever && (from.mX - gx) * (leverX - gx) > 0 && (to.mX - gx) * (leverX - gx) > 0 && std::abs(to.mX - gx) > std::abs(from.mX - gx))
                {
                    pre.push_back({Key::Switch(gate.mSwitch), 1});
                }
                // (and through that gate on foot from their side to the lever's: dear, the way to the lever is one
                // that comes down beside it)
                if (orb && sligs && lever && (from.mX - gx) * (leverX - gx) <= 0 && (to.mX - gx) * (leverX - gx) > 0)
                {
                    throughGate = 3000;
                }
            }
        }
        // (an edge carries one condition: a fall through a trap door into a Slog pen or a flier's stretch has
        // that one's too, and it is the pen's that was lost)
        if (e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eDanger && nav.Input().mFeatures[e.mClear].mSwitch != condSwitch)
        {
            pre.push_back({Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1});
        }
        // (AO: a running jump over several mines of different switches needs each of them gone: NavEdge::mMoreClear)
        for (const s32 more : e.mMoreClear)
        {
            const Goap::Fact gone{Key::Switch(nav.Input().mFeatures[static_cast<std::size_t>(more)].mSwitch), 1};
            if (gone.mKey != Key::Switch(condSwitch) && std::find(pre.begin(), pre.end(), gone) == pre.end())
            {
                pre.push_back(gone);
            }
        }
        // (AO: and so does a step into a mine that an electric wall's beam reaches too: the wall's is the one it carries,
        // and the mine's was lost. The Boardroom's camera 4: the wall of 61 at 1552 and the mine of 1527..1551 in the cell
        // beside it; with the wall off, the walk from 1564 onto the mine was planned, six times, six deaths.)
        if (!nav.Input().mIsAe && e.mFence >= 0 && e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eHazard && nav.Input().mFeatures[e.mClear].mSwitch != condSwitch)
        {
            pre.push_back({Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1});
        }
        // (AO: and onto the floor of a Slog kennel's trigger zone from outside it, with that kennel let out first, whatever the one
        // condition the edge carries: the Rupture Farms return's path 11, the hop 3412->3487 off the cell of a mine the ring had
        // blown up, into the zone of kennel 119 (3429..3704): its condition was the mine's, and the kennel's Slog and Slig had
        // him a dozen times)
        if (!nav.Input().mIsAe)
        {
            const NavNode& to = nav.Nodes()[e.mTo];
            const NavNode& from = nav.Nodes()[e.mFrom];
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const auto in = [&f](const NavNode& n)
                { return (f.mAnyScale || n.mHalf == f.mHalf) && n.mX >= f.mX1 && n.mX <= f.mX2 && n.mY >= f.mY1 && n.mY <= f.mY2; };
                const Goap::Fact kennel{Key::Switch(f.mSwitch), 1};
                // (a kennel's zone only, GameView's MarkAoKennels, or the zone that wakes a Slog asleep, MarkZoneSlogs: not every
                // danger. Zulag 3's Door #2, path 5: the walk 590->615 past the moving bomb by the screen's edge then also wanted
                // the other bomb's hazard, so the plan burst #1006 first and the second bomb killed him, 254 deaths.)
                bool zoneOf = f.mSwitch >= World::KennelSwitch(0) && f.mSwitch < World::KennelSwitch(world.mSlogSpawners.size());
                for (const Entity& slog : world.mAoSlogsAsleep)
                {
                    zoneOf = zoneOf || World::HazardSwitch(slog.mId) == f.mSwitch;
                }
                if (zoneOf && f.mKind == FeatureKind::eDanger && f.mA == 1 && f.mSwitch > 1 && f.mSwitch != condSwitch && in(to) && !in(from) && std::find(pre.begin(), pre.end(), kennel) == pre.end())
                {
                    pre.push_back(kennel);
                }
            }
        }
        // A teleporter whose switch is made of others (the Mudanchee trial's last: on when three locks are slapped
        // and its plate is stood on): those that nothing in it sets have to be on first
        if (e.mKind == EdgeKind::eTeleport && e.mFeature >= 0)
        {
            const NavFeature& tele = nav.Input().mFeatures[e.mFeature];
            for (const Entity& logic : world.mEntities)
            {
                if (logic.mKind != EntityKind::eSwitchLogic || logic.mSwitch != tele.mSwitch || tele.mSwitch <= 1)
                {
                    continue;
                }
                for (s32 in : logic.mInputs)
                {
                    bool own = in <= 1;
                    for (const Entity& plate : world.mEntities)
                    {
                        own = own || (plate.mKind == EntityKind::eFootSwitch && plate.mSwitch == in && plate.CentreX() >= tele.mX1 && plate.CentreX() <= tele.mX2 && plate.mY2 >= tele.mY1 && plate.mY2 <= tele.mY2 + 12);
                    }
                    if (!own && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(in), 1}) == pre.end())
                    {
                        pre.push_back({Key::Switch(in), 1});
                    }
                }
            }
        }
        // Onto a floor a loose Scrab can get at him on (off one is fine): only unseen, or with a gate shut
        // between them. And onto one that only a shut gate keeps a Scrab from: with that gate still shut, or unseen.
        std::vector<Goap::Fact> other;
        bool both = false;
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            std::vector<Goap::Fact> keep;
            std::vector<Goap::Fact> shut;
            bool canShut = false;
            const bool toNow = ScrabReaches(nav, world, to.mX, to.mY, to.mHalf, false, &keep, &shut, &canShut);
            const bool fromNow = ScrabReaches(nav, world, from.mX, from.mY, from.mHalf, false);
            const auto fits = [&](const std::vector<Goap::Fact>& facts)
            {
                bool ok = !facts.empty();
                for (const Goap::Fact& f : facts)
                {
                    ok = ok && !(barrier && f.mKey == Key::Switch(condSwitch) && f.mValue != condValue);
                }
                return ok;
            };
            // (AO: or with the Scrab sent away on the lift it stands on, AoScrabLifts: door 8's alcove at 4636, out of it
            // onto the lift's top with the Scrab on it)
            s32 liftZone = -1;
            for (const AoScrabLift& l : toNow && !fromNow ? scrabLifts : NoneOf<AoScrabLift>())
            {
                liftZone = l.mZone == ScrabZone(nav, e.mTo) ? l.mZone : liftZone;
            }
            // (AO has no going unseen: there the plain way stays, timed by ScrabWaryTask or run without a stop, the Scrabs'
            // nest's fall at 6559,698)
            const bool unseen = nav.Input().mIsAe;
            if (toNow && !fromNow && liftZone >= 0)
            {
                other = pre;
                if (unseen)
                {
                    pre.push_back({Key::kInvisNow, 1});
                }
                other.push_back({Key::ScrabClear(liftZone), 1});
                both = true;
            }
            else if (toNow && !fromNow)
            {
                other = pre;
                if (unseen)
                {
                    pre.push_back({Key::kInvisNow, 1});
                }
                keep.insert(keep.end(), shut.begin(), shut.end());
                both = canShut && fits(keep);
                // (AE, saving them: or with the Scrabs shut in behind a gate on that floor, PenZone)
                const s32 pen = both ? -1 : PenZone(e.mTo);
                if (pen >= 0)
                {
                    keep = {{Key::ScrabClear(pen), 1}};
                    both = true;
                }
                other.insert(other.end(), keep.begin(), keep.end());
            }
            else if (!toNow && !fromNow && !keep.empty())
            {
                other = pre;
                other.push_back({Key::kInvisNow, 1});
                if (fits(keep))
                {
                    both = true;
                    pre.insert(pre.end(), keep.begin(), keep.end());
                }
                else
                {
                    pre = other;
                }
            }
        }
        // (down onto a floor a Slog that is after him is loose on: not while it is)
        // (a Slog shut away from where he comes down, by a gate that is shut now, is not loose there: Zulag 8, whose
        // one long floor is cut into pens by slam doors that only the Mudokons' levers open)
        bool looseThere = false;
        if (nav.Nodes()[e.mFrom].mLine != nav.Nodes()[e.mTo].mLine)
        {
            const NavNode& to = nav.Nodes()[e.mTo];
            const auto range = mLooseAt.equal_range(to.mLine);
            for (auto it = range.first; it != range.second; ++it)
            {
                // (an idle one in AO: as OntoIdleAoSlogFloor has it, a way out between it and him is taken first)
                bool idle = false;
                for (const auto& sl : mIdleAoSlogs)
                {
                    idle = idle || (sl.first == it->second.first && std::abs(sl.second - to.mY) <= 30);
                }
                const bool exitFirst = idle && !OntoIdleAoSlogFloor(nav, world, e);
                if (exitFirst || !FloorOpen(nav.Input(), world, it->second.first, to.mX, to.mY, it->second.second))
                {
                    continue;
                }
                // (AO: one that is lured onto a mine (SlogMineLures): onto its floor where it is called from, for that,
                // and anywhere else on it once it is dead, not "while no Slog is loose" at all. The Stock Yards' path 4:
                // the Slog at 4389,216 and the mine left of it, and another Slog loose on the floor below, so that
                // nothing was ever crossed onto its floor. "When you anger him enough that he is chasing you...")
                bool lured = false;
                if (!nav.Input().mIsAe)
                {
                    for (const SlogMine& lure : SlogMines(world, nav.Input().mIsAe))
                    {
                        const Entity* slog = LureSlog(world, lure.mSlog);
                        const s32 bait = slog ? SlogMineBait(nav, world, lure) : -1;
                        if (bait < 0 || std::abs((slog->mLive ? slog->mLiveX : slog->CentreX()) - it->second.first) > 30)
                        {
                            continue;
                        }
                        lured = true;
                        // (anywhere on the floor it is called from: past it to there, and over the mine, is the lure too.
                        // Path 4's Slog at 2428 with the mine at 2376 on the far side of it from where he comes on.)
                        if (d.mRegions[e.mTo] != d.mRegions[bait] && nav.Nodes()[e.mTo].mLine != nav.Nodes()[bait].mLine)
                        {
                            pre.push_back({Key::Switch(World::HazardSwitch(lure.mSlog)), 1});
                        }
                        break;
                    }
                }
                looseThere = looseThere || !lured;
            }
        }
        // (AO, saving them: the drop onto the floor of a Slog that is after him is not shut by it but priced (kChasedSlogDropCost): the way is dear,
        // not none. The Stock Yards' path 4 (Secret F) has its dash past the Slog, cheaper; the return's path 3 and 4 have no other way out and
        // took the drop, 1 to 2 deaths with the leave-as-it-leaps, as c121 did.)
        const bool chasedDrop = mSaves && !nav.Input().mIsAe && looseThere && OntoChasingAoSlogFloor(nav, world, e);
        if (looseThere && !chasedDrop)
        {
            pre.push_back({Key::kSlogLoose, 0});
        }
        // (AO: onto the floor of a motion detector whose alarm makes a Slig, with that Slig gone first: AlarmSligs)
        for (const auto& alarm : alarms)
        {
            if (InBeamArea(nav.Nodes()[e.mTo], *alarm.second) && !InBeamArea(nav.Nodes()[e.mFrom], *alarm.second))
            {
                pre.push_back({Key::Switch(World::HazardSwitch(alarm.first->mId)), 1});
            }
        }
        // (AO: a way the flying mines leave no time for, with the moving bombs of its screen gone: World::mMineBlocked,
        // FlyingMineRocks)
        const auto mined = world.mMineBlocked.find(static_cast<s32>(i));
        for (const u32 id : mined != world.mMineBlocked.end() ? mined->second : std::vector<u32>{})
        {
            const Entity* bomb = world.Find(id);
            if (bomb)
            {
                pre.push_back({Key::Switch(bomb->mSwitch), 1});
            }
        }
        // (onto a floor whose Sligs electric walls are there to get: with those Sligs gone, or dearly. Dearly and
        // not never: the walls may be ones he has no way to turn on, as in the Barracks' trophy room.)
        std::vector<Goap::Fact> zapped;
        {
            const auto zap = zapLines.find(nav.Nodes()[e.mTo].mLine);
            if (zap != zapLines.end())
            {
                for (const u32 id : zap->second)
                {
                    zapped.push_back({Key::Mud(id), 2});
                }
            }
        }
        // (AO, saving them: through a bird portal of his own whose doves an awake Slig of its screen walks into the reach of: with that
        // Slig dead, PortalScarers. RuptureFarms' return path 16: the portal of 3365,795, the only way out from under the floors of
        // 795, by the beat of Slig#9010 there; gone into for #10000, 15 to 23 deaths a seed on the way out and then stuck, back to the
        // path's first save with the rescues lost.)
        if (!nav.Input().mIsAe && mSaves && e.mKind == EdgeKind::ePortal)
        {
            for (const u32 id : PortalScarers(nav, world, e))
            {
                if (std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(id), 2}) == pre.end())
                {
                    pre.push_back({Key::Mud(id), 2});
                }
            }
        }
        // (AO, saving them: a bird portal gone into from cells before it, over a mine on the way to it: with that mine blown first,
        // PortalRunUpMines. The Stock Yards' path 3, "Cross portal 4511,795->290,314" over Mine#2008 at 4587: 12 deaths at 4561
        // every case before both portal edges were banned, and then the mine was blown and the portal gone into from 4561.)
        if (!nav.Input().mIsAe && mSaves && e.mKind == EdgeKind::ePortal)
        {
            for (const s32 sw : PortalRunUpMines(nav, world, e))
            {
                if (std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(sw), 1}) == pre.end())
                {
                    pre.push_back({Key::Switch(sw), 1});
                }
            }
        }
        // (AO, saving them: a running jump whose run-up or flight goes over the beat of a Slig awake on its floor and screen, out of the
        // shadows: with that Slig dead, as the way onto that floor from the other side has it. RuptureFarms' return path 7: "Cross runjump
        // 3312,1275->4336,1274" over the mines, run along the beat of Slig#6008 with nothing in its needs, shot at 3575 three times on
        // every seed and given up; the grenade at it from the screen before was in the domain all along.)
        if (!nav.Input().mIsAe && mSaves && e.mKind == EdgeKind::eRunJump)
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            const s32 lo = std::min({from.mX, e.mX, to.mX});
            const s32 hi = std::max({from.mX, e.mX, to.mX});
            for (const u32 id : BeatSligsOver(nav, world, d, from.mLine, from.mHalf, lo, hi, e.mFrom))
            {
                for (std::vector<Goap::Fact>* facts : {&pre, &other})
                {
                    if ((facts == &pre || both) && std::find(facts->begin(), facts->end(), Goap::Fact{Key::kInvisNow, 1}) == facts->end() && std::find(facts->begin(), facts->end(), Goap::Fact{Key::Mud(id), 2}) == facts->end())
                    {
                        facts->push_back({Key::Mud(id), 2});
                    }
                }
            }
        }
        DomainStep step;
        step.mKind = StepKind::eCross;
        step.mEdge = static_cast<s32>(i);
        // (unseen is the dearer of the two: the power is not spent where a gate does as well)
        const auto unseen = [](const std::vector<Goap::Fact>& facts)
        {
            return std::find(facts.begin(), facts.end(), Goap::Fact{Key::kInvisNow, 1}) != facts.end() ? 300 : 0;
        };
        // (the one that does without the power first: of two ways as good the planner takes the first it finds)
        if (both && unseen(other) != 0)
        {
            std::swap(pre, other);
        }
        // Down onto a floor right by a Slig awake on it, out of the shadows, where there are Brews to fart it with:
        // with it dead. It turns to the landing and shoots. (Zulag 9: "fly your farts up the shaft to destroy all of
        // the Sligs"; let down at 487,1239 by the one of level 4 at 512, he was shot.)
        // (or unseen: it doesn't see him land. The Mudanchee trial: down at 1787,460 into the short beat of the Slig
        // at 1762, the way to the teleporter the ghost locks turn on, "turn invisible ... go down and use the
        // teleporter"; wanted dead as well as unseen, there was no way out.)
        std::vector<Goap::Fact> landGuards;
        std::vector<Goap::Fact> spawnGuards;
        // (AO: onto the floor of a Slig he has run from this visit, near it: with it dead. The way past it that the plan had
        // was run from each time, and taken again, with no end: paramonia_temple path 7, the runjump at 2638 past the Sligs
        // of 2427 and 2503 woke them at each go, and the take-over from the ledge of 3487 was never planned as the way along
        // costs less. With it, that take-over is the way, as the walkthrough has it: "Possess the Slig and have him kill his
        // partner before exploding." From the first run: from the second, the Slig chasing him had turned back for home by
        // the time he chanted, and walked off the screen before it was had.)
        // (AO, saving them: from a floor a spawner's Slig that is out after him is seen awake on, or one level with it on its
        // screen with nothing between, and he not on its floor: with it dead. There is no getting by it on its own floor, and
        // it shoots across. The Rupture Farms return's path 15, the walk west from 4336,213 across the platform of Slig#3009:
        // planned as it stood there, he came up beside it three times and was shot; and back from the east along 4749..4661,213
        // across the gaps from it, shot eleven times. It was only ever passed with it drawn down off the platform by chance.)
        for (const SligAt& at : mSaves && !nav.Input().mIsAe ? world.mSligs : NoneOf<SligAt>())
        {
            const Entity* slig = at.mId != 0 ? world.Find(at.mId) : nullptr;
            const s32 on = nav.NodeAt(at.mX, at.mY, at.mHalf, 30);
            const Goap::Fact dead{Key::Mud(at.mId), 2};
            const NavNode& off = nav.Nodes()[e.mFrom];
            const bool inSight = on >= 0 && off.mHalf == at.mHalf && std::abs(off.mY - at.mY) <= 30 && nav.CameraOf(off.mX, off.mY - 5) == nav.CameraOf(at.mX, at.mY - 5) &&
                                 !WallBetween(nav, off.mX, at.mX, off.mY, off.mHalf);
            if (slig && slig->mKind == EntityKind::eSlig && slig->mSwitch > 1 && slig->mInputs[0] == 1 && !at.mAsleep && !at.mPossessed && on >= 0 && (nav.Nodes()[on].mLine == off.mLine || inSight) &&
                (mAbeNode < 0 || nav.Nodes()[mAbeNode].mLine != nav.Nodes()[on].mLine) && !d.mStart.Has(dead) && std::find(landGuards.begin(), landGuards.end(), dead) == landGuards.end())
            {
                landGuards.push_back(dead);
            }
        }
        for (const std::pair<const u32, s32>& fled : world.mSligsFled)
        {
            const Entity* slig = world.Find(fled.first);
            const NavNode& onto = nav.Nodes()[e.mTo];
            if (nav.Input().mIsAe || fled.second < 1 || !slig || slig->mKind != EntityKind::eSlig || slig->mGone || slig->mHalf != onto.mHalf || d.mStart.Has({Key::Mud(slig->mId), 2}))
            {
                continue;
            }
            const s32 sx = slig->mLive ? slig->mLiveX : slig->CentreX();
            const s32 sy = slig->mLive ? slig->mLiveY : slig->mY2;
            // (nor where the path's exit is a few cells on from the landing, away from it (ExitAway): run from there, it
            // was the way on that the run broke off. Rupture Farms' path 20, down at 340,715 by the Slig of 590.)
            if (std::abs(onto.mY - sy) <= 45 && std::abs(onto.mX - sx) <= 450 && ExitAway(nav, e.mTo, sx) < 0)
            {
                landGuards.push_back({Key::Mud(slig->mId), 2});
            }
        }
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            bool brews = false;
            for (const Entity& b : world.mEntities)
            {
                brews = brews || (b.mKind == EntityKind::eBrew && !b.mGone);
            }
            // (not beside a shadow: let down as it turns away, he steps into that, GoToTask::HoistDownStep. Zulag 9's
            // second level: "Lower yourself over the edge when the Slig is facing right, drop and immediately sneak
            // one step forward to the shadow.")
            bool beside = false;
            for (const NavNode& h : nav.Nodes())
            {
                beside = beside || ((h.mHidden || h.mHiddenStill) && h.mLine == to.mLine && std::abs(h.mX - to.mX) <= 2 * NavGraph::GridStep(to.mHalf));
            }
            for (const Entity& slig : to.mY > from.mY + 30 || e.mKind == EdgeKind::eWell ? world.mEntities : NoneOf<Entity>())
            {
                if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != to.mHalf)
                {
                    continue;
                }
                // (with no Brews, where its beat is so short that he lands in it wherever it is: NarrowBeatLanding)
                // (or a bomb in its beat to be armed for it: Scrabania's path 1, down from the bell onto the floor of
                // the Slig at 3387 that turns to the landing, "arm the bomb ... The Slig will eventually trip the bomb")
                // (or, in AO, one that a thing dropped from the ceiling smashes (SligSmashes), down into its beat: the
                // Scrabanian Temple's path 3, down at 1464,1295 into the beat 1280..1553 of the Slig that shoots on
                // sight, under the orb, shot 240 times. "Sneak to the left and pull the lever to crush the foreground
                // Slig when he approaches the X-crack.")
                const bool smash = !nav.Input().mIsAe && SmashableSlig(nav, world, slig) && std::abs(slig.mY2 - to.mY) <= 30 && to.mX >= slig.mBeatMin && to.mX <= slig.mBeatMax;
                if (!brews && NarrowBeatLanding(nav, world, e) != slig.mId && !ArmableFor(nav, world, slig) && !smash)
                {
                    continue;
                }
                const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
                const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
                const s32 at = nav.NodeAt(sx, sy, slig.mHalf, 30);
                // (or a fall from just over its floor down past it close by, there being no stop on that floor at the
                // fall's column: the tunnel down the shaft's left side from 462,1140, past level 4's Slig at 512. Not
                // one from far up: the first fall down the whole shaft is the guide's way past it.)
                const bool past = e.mKind == EdgeKind::eFall && sy > from.mY + 30 && sy - from.mY <= 150 && sy < to.mY - 30 && std::abs(sx - from.mX) <= 60;
                const bool by = !beside && !to.mHidden && !to.mHiddenStill && at >= 0 && nav.Nodes()[at].mLine == to.mLine && std::abs(sx - to.mX) <= 75;
                if ((by || past || smash) && std::find(landGuards.begin(), landGuards.end(), Goap::Fact{Key::Mud(slig.mId), 2}) == landGuards.end())
                {
                    landGuards.push_back({Key::Mud(slig.mId), 2});
                }
            }
        }
        // Down in front of a Slig awake that faces where he lands (LandsBySlig, which GoToTask keeps off): with it dead,
        // or unseen. (AO's Monsaic Lines' path 1: the way down at 8432,1278 in front of the Slig at 8658, which is
        // taken over and burst from the ledge, "possess the Slig, go left and kill the other Slig".)
        // (a way of its own with it dead, and dearer as it is: GoToTask waits for the Slig to face away, which may never
        // come right where its beat is short, and it is a way all the same where it does)
        std::vector<Goap::Fact> facingGuards;
        std::vector<u32> facing;
        {
            if (LandsBySlig(nav, world, e, &facing, true))
            {
                for (u32 id : facing)
                {
                    if (id != 0 && std::find(facingGuards.begin(), facingGuards.end(), Goap::Fact{Key::Mud(id), 2}) == facingGuards.end())
                    {
                        facingGuards.push_back({Key::Mud(id), 2});
                    }
                }
            }
        }
        // (AO: up a hoist from another screen in front of one the map has face it, HoistsUpBySlig: with it dead, as it faces him
        // every time he comes in)
        {
            std::vector<u32> upFacing;
            if (!nav.Input().mIsAe && HoistsUpBySlig(nav, world, e, &upFacing))
            {
                for (u32 id : upFacing)
                {
                    if (!d.mStart.Has({Key::Mud(id), 2}) && std::find(landGuards.begin(), landGuards.end(), Goap::Fact{Key::Mud(id), 2}) == landGuards.end())
                    {
                        landGuards.push_back({Key::Mud(id), 2});
                    }
                }
            }
        }
        // (AO, saving them: down into the zone that lets out spawners' Sligs which walk no chase, or onto their floor once they are out
        // (SpawnedSligsLevel): with them dead, as they drop by him and shoot at once. The Rupture Farms return's path 15, the fall from
        // 5610,792 to 5685,1175 in the zone of switch 60: "Four other Sligs fall from the sky and kill you".)
        // (or along their floor into the zone, or in onto their screen: those of where he comes to that are not yet those of where he is)
        for (const u32 id : SpawnGuards(nav, world, e))
        {
            if (!d.mStart.Has({Key::Mud(id), 2}) && std::find(landGuards.begin(), landGuards.end(), Goap::Fact{Key::Mud(id), 2}) == landGuards.end())
            {
                landGuards.push_back({Key::Mud(id), 2});
                spawnGuards.push_back({Key::Mud(id), 2});
            }
        }
        // From or onto a floor Sligs watch with no shadow to go by (SligWatched): unseen, or with those Sligs dead
        bool sligFloor = false;
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            std::vector<u32> watchers;
            bool anon = false;
            const bool wf = SligWatched(nav, world, from.mX, from.mY, from.mHalf, &watchers, &anon);
            const bool wt = SligWatched(nav, world, to.mX, to.mY, to.mHalf, &watchers, &anon);
            if ((wf || wt) && unseen(pre) == 0 && !both)
            {
                sligFloor = true;
                if (!anon && !watchers.empty())
                {
                    std::vector<Goap::Fact> dead = pre;
                    for (const Goap::Fact& f : landGuards)
                    {
                        dead.push_back(f);
                    }
                    for (u32 id : watchers)
                    {
                        if (std::find(dead.begin(), dead.end(), Goap::Fact{Key::Mud(id), 2}) == dead.end())
                        {
                            dead.push_back({Key::Mud(id), 2});
                        }
                    }
                    add("Cross " + nav.EdgeName(e) + " " + std::to_string(from.mX) + "," + std::to_string(from.mY) + "->" + std::to_string(to.mX) + "," + std::to_string(to.mY), dead, {regionFact(e.mTo)}, 100 + e.mCost, step);
                }
                pre.push_back({Key::kInvisNow, 1});
            }
        }
        // (seen there, with the Sligs it lands by dead; or unseen, past them)
        if (!facingGuards.empty() && !sligFloor)
        {
            std::vector<Goap::Fact> dead = pre;
            dead.insert(dead.end(), facingGuards.begin(), facingGuards.end());
            // (and with the spawners' Sligs of where it lands dead, as the way with no one facing has it)
            for (const Goap::Fact& f : spawnGuards)
            {
                if (std::find(dead.begin(), dead.end(), f) == dead.end())
                {
                    dead.push_back(f);
                }
            }
            // (AO, saving them: under a name of its own, so that the plain way given up, Bot's mFailedActions, does not take
            // this one along. The Rupture Farms return's path 15: "Cross fall 4536,795->4611,1172" refused where it was
            // planned, twice, and the way with Slig#12004 dead was gone with it.)
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) +
                    (mSaves && !nav.Input().mIsAe ? ", the Slig it lands by dead first" : ""),
                dead, {regionFact(e.mTo)}, 100 + e.mCost, step);
        }
        // (AO: in over a screen's edge in front of one, twice that: it has him in its sight as soon as he has it in his, and
        // a way down off its floor elsewhere is the better. The Rupture Farms return's path 4: in at 2313,675 in front of the
        // Slig of 2651 across the claw's gap, shot over and over, with the floor of 774 under it the guide's way on.)
        const bool overEdge = !facingGuards.empty() && !nav.Input().mIsAe && !LandsBySlig(nav, world, e);
        const s32 facingCost = facingGuards.empty() || sligFloor ? 0 : overEdge ? 2 * kFacingLandCost : kFacingLandCost;
        if (!landGuards.empty() && !sligFloor)
        {
            std::vector<Goap::Fact> unseenPre = pre;
            unseenPre.push_back({Key::kInvisNow, 1});
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY),
                unseenPre, {regionFact(e.mTo)}, 100 + e.mCost + unseen(unseenPre), step);
            pre.insert(pre.end(), landGuards.begin(), landGuards.end());
            if (both)
            {
                other.insert(other.end(), landGuards.begin(), landGuards.end());
            }
        }
        if (both)
        {
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY),
                other, {regionFact(e.mTo)}, 100 + e.mCost + unseen(other), step);
        }
        // (onto the floor a Slig walks, from off it: dearer, so that a way round it is taken where there is one)
        const s32 beatTo = sligFloor ? -1 : SligBeat(nav, world, e.mTo);
        // (and onto a floor with Slogs up on it: dear, so that a way over it is taken where there is one. The
        // brewery's fourth Zulag: back from the far side of the pit at 1599..1701,720 the plan went by the pit's
        // floor, with five Slogs awake on it, and not by the jump over it.)
        s32 slogFloor = 0;
        if (nav.Input().mIsAe)
        {
            const NavNode& onto = nav.Nodes()[e.mTo];
            for (const SlogAt& slog : world.mSlogs)
            {
                if (!slog.mAsleep && slog.mChasing && !world.SlogFed(slog) && std::abs(slog.mY - onto.mY) <= 30 && std::abs(slog.mX - onto.mX) < 700 && !WallBetween(nav, slog.mX, onto.mX, onto.mY, onto.mHalf) && !GateBetween(nav, world, slog.mX, onto.mX, onto.mY, onto.mHalf))
                {
                    slogFloor = 3000;
                }
            }
        }
        // (riding into the waking reach of a Slig asleep at his level on its screen: with it dead. The beast's steps are a
        // noise that wakes it, Slig::Brain_Sleeping, and it shoots. Scrabania's path 8, the one at 1528,301 the beast
        // can't get past, taken over from the background by the well and burst first: "Possess the Slig and have him head
        // to the right ... Explode your host then return through the well and reunite with your Elum.")
        s32 wokenBy = 0;
        {
            const s32 sleeper = SleeperWoken(nav, world, e.mTo);
            if (sleeper != 0 && !d.mStart.Has({Key::Mud(static_cast<u32>(sleeper)), 2}) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(static_cast<u32>(sleeper)), 2}) == pre.end())
            {
                pre.push_back({Key::Mud(static_cast<u32>(sleeper)), 2});
            }
            // (AO, on foot: and coming down in its waking reach, the same: with it dead first, a grenade from above as it
            // sleeps. Zulag 3's Door #2, path 5: "Throw a grenade at Slig#2006 from 1312,694", then down.)
            // (or, dearly, woken: there may be no getting at it, and the way on is to wake it and keep out of its sight. The
            // Stock Yards' path 1, the running jump from 4711 over the bomb by the Slig asleep at 4461: "Jump the bomb and fall
            // into the pit ... Wait for the Slig (who woke up when you jumped) to leave the screen". With it dead the only
            // way, there was no plan from the path's start at all.)
            // (but not where the Slig woken can walk down to where he lands: it chases him there and shoots. Rupture Farms'
            // path 15, Secret Area A: down to 1464,1278 by the Slig asleep at 1589,1173, it woke, walked off its ledge after
            // him and shot him on the way to his chant. "stand on the left of the platform you land on and jump left. Drop
            // down and sneak 1 step to the right, crouch, arm the grenade, and throw it to the right".)
            const s32 landsBy = SleeperWokenLanding(nav, world, e);
            if (landsBy != 0 && !d.mStart.Has({Key::Mud(static_cast<u32>(landsBy)), 2}) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(static_cast<u32>(landsBy)), 2}) == pre.end())
            {
                if (WokenSligComesTo(nav, world, static_cast<u32>(landsBy), e.mTo))
                {
                    pre.push_back({Key::Mud(static_cast<u32>(landsBy)), 2});
                }
                else
                {
                    wokenBy = landsBy;
                }
            }
        }
        const s32 beat = (beatTo >= 0 && beatTo != SligBeat(nav, world, e.mFrom) ? kSligBeatCost : 0) + slogFloor + (chasedDrop ? kChasedSlogDropCost : 0);
        if (!zapped.empty())
        {
            std::vector<Goap::Fact> gone = pre;
            gone.insert(gone.end(), zapped.begin(), zapped.end());
            if (wokenBy != 0)
            {
                gone.push_back({Key::Mud(static_cast<u32>(wokenBy)), 2});
            }
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY),
                gone, {regionFact(e.mTo)}, 100 + e.mCost + (both ? unseen(pre) : 0) + beat, step);
        }
        // (got off the beast he rides: it is left standing there, and got on again there, by the way back onto it. Without that,
        // a way that is got off for and back on after has no plan: Scrabania's path 8, off for the Slig taken over from the
        // background and back on to ride by where it slept.)
        std::vector<Goap::Fact> gives{regionFact(e.mTo)};
        // (AO, saving them: into a zone that shuts a way, its switch set, ShuttingZones)
        if (const s32 zoneSwitch = IntoShuttingZone(nav, mShutZones, e))
        {
            gives.push_back({Key::Switch(zoneSwitch), 1});
        }
        // (AE, a run that saves Mudokons: off a lift at a stop its mover brings it to, the lift is there, for the walk back
        // onto it (Key::LiftAt). The Mines' path 4: up the lift of 161 from 1920 and off at 462,1500 for the portal at
        // 1812,1500; the way out after is back onto that stop, and as the lift was planned it stayed at 1920: "the way out
        // needs it as it is" for every Mudokon there.)
        if (mSaves && nav.Input().mIsAe && e.mKind != EdgeKind::eLift && nav.Nodes()[e.mFrom].mLiftStop >= 0 && nav.Nodes()[e.mTo].mLiftStop < 0 &&
            nav.Input().mFeatures[nav.Nodes()[e.mFrom].mLiftStop].mSwitch > 1)
        {
            gives.push_back({Key::LiftAt(nav.Nodes()[e.mFrom].mLiftStop), 1});
        }
        // (AO, where a lift stays where it is ridden to (NavInput::mLiftsStay): off it at a stop, it is there and at none of its
        // shaft's other stops. The lift's stops are one region, so a way that rides it is no step of the plan: the Rupture Farms
        // return's path 7, the rescue of #5005 by the lift's bottom stop at 1274 was planned as "Bring the lift from 415,314 to
        // 415,1274", then off it at the top, 390,314->365,314, and round to it from above: the lift was at the top again, and
        // the Mudokon led to the bottom stop had no way on, "the Mudokon keeps wandering off", every try.)
        if (mSaves && nav.Input().mLiftsStay && e.mKind != EdgeKind::eLift && nav.Nodes()[e.mFrom].mLiftStop >= 0 && nav.Nodes()[e.mTo].mLiftStop < 0)
        {
            const s32 at = nav.Nodes()[e.mFrom].mLiftStop;
            gives.push_back({Key::LiftAt(at), 1});
            for (s32 f = 0; f < static_cast<s32>(nav.Input().mFeatures.size()); f++)
            {
                const NavFeature& other = nav.Input().mFeatures[static_cast<std::size_t>(f)];
                if (f != at && other.mKind == FeatureKind::eLiftStop && NavGraph::SameShaft(other, nav.Input().mFeatures[static_cast<std::size_t>(at)]))
                {
                    gives.push_back({Key::LiftAt(f), 0});
                }
            }
        }
        if (e.mKind == EdgeKind::eDismount && world.mMount.mRidden)
        {
            gives.push_back({Key::BeastLeft(e.mTo), 1});
            for (std::size_t k = 0; k < edges.size(); k++)
            {
                if (edges[k].mKind == EdgeKind::eMount && edges[k].mFrom == e.mTo && edges[k].mTo == e.mFrom)
                {
                    DomainStep back;
                    back.mKind = StepKind::eCross;
                    back.mEdge = static_cast<s32>(k);
                    add("Cross " + nav.EdgeName(edges[k]) + " " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + "->" + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY),
                        {regionFact(e.mTo), {Key::BeastLeft(e.mTo), 1}}, {regionFact(e.mFrom)}, 100 + edges[k].mCost, back);
                }
            }
        }
        // AE, saving them all: onto another floor where a Paramite has too little of it behind it to back off from him
        // (ParamiteCornered): unseen, or dearly as he is. The Mudomo vault's path 12 on the way back from path 11: up the
        // hoist to 687,960 and the hop onto the narrow ledge of 612,940 with the Paramite of 612 on it, the power from
        // the lock of 1380 spent on the Fleeches of 1500 and run out by then: dead 17 times. The walkthrough: "slap the
        // Ghost Lock to get the invisibility ring. Chant, then climb past the Paramite, and hop across the three narrow
        // ledges". (As the way out's rule, Exits.)
        std::vector<Goap::Fact> seenPre;
        const bool paraCornered = mSaves && unseen(pre) == 0 && OntoCorneredParamite(nav, world, e);
        if (paraCornered)
        {
            seenPre = pre;
            pre.push_back({Key::kInvisNow, 1});
        }
        // (AO, saving them: not a bird portal out onto the floor of a pack that is up, which carries a piece of meat to spend: its arrival
        // throw takes the Paramite of the corner with the rest, so the corner's own condition is not asked of it, PackCornerOf)
        if (mSaves && !nav.Input().mIsAe && e.mKind == EdgeKind::ePortal && e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eDanger &&
            PackCornerOf(nav, world, e.mTo, nav.Input().mFeatures[e.mClear].mSwitch))
        {
            const Goap::Fact corner{Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1};
            pre.erase(std::remove(pre.begin(), pre.end(), corner), pre.end());
        }
        const s32 crossCost = 100 + e.mCost + (both ? unseen(pre) : 0) + beat + (zapped.empty() ? 0 : kZapFloorCost) + throughGate + facingCost + (IntoZSight(nav, mZSights, e) ? 3000 : 0) + DismountBySleeper(nav, world, e) +
                              // (AO: and off the beast where a Slig in the background sees him: getting off is some 75 frames stood still.
                              // Paramonia's path 2, off at 4586,317 under the Slig of 4532 he was shot each time; ridden on without a stop
                              // to the next screen he was not (measured): "Don't stop or even pause or you will be dead")
                              (e.mKind == EdgeKind::eDismount && (InZSight(nav, mZSights, e.mTo) || ZShotScreen(nav, world, e.mTo)) ? 3000 : 0);
        const std::string crossName = "Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY);
        // (AO, saving them: not down in front of a Slig that faced where he lands and never turned: with it dead, above)
        // (nor in over a screen's edge in front of one the map puts there facing that edge, FacesEdgeAsPlaced: it faces him each
        // time he comes in, and shoots before any wait for it to turn is over. The Rupture Farms return's path 15: in at 5735,214
        // by the walk from 6384 in front of Slig#4008 at 5485 facing right, shot some 80 frames later, 121 times in a run. The
        // guide goes by the floor under it.)
        bool neverTurns = false;
        for (const u32 id : mSaves && !nav.Input().mIsAe && !sligFloor ? facing : std::vector<u32>())
        {
            neverTurns = neverTurns || world.mSligNeverTurns.count(id) != 0 || (overEdge && FacesEdgeAsPlaced(nav, world, e, id));
            // (nor down onto another screen in front of one the map has face the landing: its screen is not loaded while he
            // stands at the take-off, so the map's facing is all there is to see from there, and GoToTask's wait for it to
            // turn never ends. The Rupture Farms return's path 15: the fall 4536,795->4611,1172 in front of Slig#12004.)
            neverTurns = neverTurns || (!overEdge && FacesLandingBelowAsPlaced(nav, world, e, id));
        }
        if (!neverTurns)
        {
            add(crossName, pre, gives, crossCost + (wokenBy != 0 ? kSleeperWokenCost : 0), step);
            // (AO, saving them: a bird portal out onto the floor of Paramites that team up, up and about (a pack a rescue fed and left: not one still to be woken
            // on the first trip) is come out of with a piece of meat in hand,
            // thrown at once to the right as he lands, GoToTask::ArrivalFeedStep, and he rolls past them as they go for it. The
            // Paramonian Temple's path 2, Secret A: "This time when you enter immediately throw the meat to your right and drop and
            // roll, passing the Paramites as they charge towards the meat", each of the three trips in. Without, they have him at once.)
            if (mSaves && !nav.Input().mIsAe && e.mKind == EdgeKind::ePortal && PackAwakeNear(nav, world, e.mTo) && d.mActions.back().mSpend.mKey == 0)
            {
                d.mActions.back().mSpend = {Key::kMeat, 1};
                d.mActions.back().mEffects.push_back({Key::kPackArrival, 1});
            }
        }
        if (paraCornered)
        {
            add(crossName, seenPre, gives, crossCost + 3000, step);
        }
        if (wokenBy != 0)
        {
            std::vector<Goap::Fact> dead = pre;
            dead.push_back({Key::Mud(static_cast<u32>(wokenBy)), 2});
            add(crossName, dead, gives, crossCost, step);
        }
        // (AO: and onto the stretch of a pair of Sligs awake on one floor of one screen (GameView's MarkAoSligPairs), dearly, with
        // them alive: their take-overs may be from past that stretch only. The Stock Yards' path 1: the pair of 1289..1639,796,
        // taken over from 1389,698 past it, on the only way to the exit; with them dead first there was no plan, and walked
        // through, as in the runs before the pairs, he went on.)
        if (!nav.Input().mIsAe && barrier && condValue == 1 && condSwitch > 1)
        {
            const Entity* first = nullptr;
            for (const Entity& s : world.mEntities)
            {
                first = s.mKind == EntityKind::eSlig && !s.mGone && World::HazardSwitch(s.mId) == condSwitch ? &s : first;
            }
            bool pair = false;
            for (const Entity& s : first ? world.mEntities : NoneOf<Entity>())
            {
                pair = pair || (&s != first && s.mKind == EntityKind::eSlig && !s.mGone && s.mSwitch <= 1 && s.mHalf == first->mHalf && std::abs(s.mY2 - first->mY2) <= 10 &&
                                s.CentreX() / nav.Input().mCamW == first->CentreX() / nav.Input().mCamW && s.mY2 / nav.Input().mCamH == first->mY2 / nav.Input().mCamH);
            }
            if (pair)
            {
                std::vector<Goap::Fact> alive;
                for (const Goap::Fact& f : pre)
                {
                    if (!(f == Goap::Fact{Key::Switch(condSwitch), 1}))
                    {
                        alive.push_back(f);
                    }
                }
                add(crossName, alive, gives, crossCost + kSligPairWalkCost, step);
            }
        }
        // Or past a moving bomb that waits where it is put, once its switch has set it going round its track: timed
        // against it as it goes (GoToTask's flying mines). Scrabania's path 7: "flip the lever. Climb up to avoid the mine
        // you just activated and get back on your Elum. Wait until the mine is on the right then jump the gap".
        if (barrier && world.GoingFrom(condSwitch) > 1 && condValue == 1)
        {
            std::vector<Goap::Fact> going;
            for (const Goap::Fact& f : pre)
            {
                going.push_back(f == Goap::Fact{Key::Switch(condSwitch), 1} ? Goap::Fact{Key::Switch(world.GoingFrom(condSwitch)), 1} : f);
            }
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " past the moving bomb",
                going, {regionFact(e.mTo)}, 400 + e.mCost, step);
        }
        // (AO: and where that bomb's place is the edge's second condition, an electric wall's beam its first: the wall's
        // kept, the bomb's swapped the same way. Zulag 3's Door #2, path 5: the lever of 329 turns off the wall at 580 and
        // sets #1006 going off the far ledge for good, round the gap under it; "Wait for the mine on the right to go down
        // then jump the gap". With only the grenade for it, he came in with one, needed two more, and had no plan.)
        else if (!nav.Input().mIsAe && e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mSwitch != condSwitch && world.GoingFrom(nav.Input().mFeatures[e.mClear].mSwitch) > 1 &&
                 std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1}) != pre.end())
        {
            const s32 hazard = nav.Input().mFeatures[e.mClear].mSwitch;
            const Goap::Fact started{Key::Switch(world.GoingFrom(hazard)), 1};
            std::vector<Goap::Fact> going;
            for (const Goap::Fact& f : pre)
            {
                const Goap::Fact g = f == Goap::Fact{Key::Switch(hazard), 1} ? started : f;
                if (std::find(going.begin(), going.end(), g) == going.end())
                {
                    going.push_back(g);
                }
            }
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " past the moving bomb",
                going, {regionFact(e.mTo)}, 400 + e.mCost, step);
        }
        // Or seen, onto the Scrab's floor and straight off it: to a cell of that floor a few along which the
        // Scrab can't get to (behind a wall, or under a block too low for it), timed against the Scrab
        // (`ScrabWaryTask`). The Mudanchee trial: "once you land, run and roll to the left".
        // (AE, saving them all: not where it is only a cornered Paramite that wants him unseen: there is no Scrab to dash
        // past, and the dash stops him by the Paramite. The Mudomo vault's path 7 from path 10: the drop of 1212,1400 onto
        // the Paramites' floor, "and on to 1212 past the Scrab", 17 deaths; run off the edge as before, it went on.)
        if (unseen(pre) != 0 && !both && !sligFloor && !paraCornered)
        {
            const NavNode& landing = nav.Nodes()[e.mTo];
            const s32 cell = NavGraph::GridStep(landing.mHalf);
            s32 through = -1;
            const auto safe = [&](s32 n)
            {
                return !nav.Nodes()[n].mHazard && !ScrabReaches(nav, world, nav.Nodes()[n].mX, nav.Nodes()[n].mY, nav.Nodes()[n].mHalf, false);
            };
            // (along its floor, by a teleporter of that floor too, and through a gate a plate before it opens)
            {
                std::vector<s32> steps(nav.Nodes().size(), -1);
                std::vector<s32> queue{e.mTo};
                steps[e.mTo] = 0;
                for (std::size_t q = 0; q < queue.size() && through < 0; q++)
                {
                    const s32 n = queue[q];
                    const NavNode& at = nav.Nodes()[n];
                    if (n != e.mTo && steps[n] <= 30 && safe(n))
                    {
                        through = n;
                        // (past the plate that shuts the gate behind him, if there is one just beyond it)
                        for (const NavFeature& plate : nav.Input().mFeatures)
                        {
                            const s32 px = (plate.mX1 + plate.mX2) / 2;
                            // (one that works a gate he has come through)
                            bool gateBefore = false;
                            for (const NavFeature& gate : nav.Input().mFeatures)
                            {
                                const s32 gx = (gate.mX1 + gate.mX2) / 2;
                                gateBefore = gateBefore || (gate.mKind == FeatureKind::eBarrier && gate.mSwitch == plate.mSwitch && gx > std::min(landing.mX, px) && gx < std::max(landing.mX, px));
                            }
                            const s32 past = gateBefore && plate.mKind == FeatureKind::ePlate && plate.mHalf == at.mHalf && std::abs(plate.mY2 - at.mY) <= 30 && std::abs(px - at.mX) <= 5 * cell ?
                                                 nav.NodeAt(px + (px >= at.mX ? cell : -cell), at.mY, at.mHalf, 5) :
                                                 -1;
                            if (past >= 0 && nav.Nodes()[past].mLine == at.mLine && safe(past))
                            {
                                through = past;
                            }
                        }
                        break;
                    }
                    if (steps[n] >= 30)
                    {
                        continue;
                    }
                    for (s32 j = at.mFirstEdge; j < at.mFirstEdge + at.mEdgeCount && through < 0; j++)
                    {
                        const NavEdge& on = edges[j];
                        if (nav.Condition(on, nullptr, nullptr))
                        {
                            continue;
                        }
                        // (off it there by a well or up a ledge)
                        if ((on.mKind == EdgeKind::eWell || on.mKind == EdgeKind::eHoistUp) && nav.Nodes()[on.mTo].mLine != landing.mLine && steps[n] <= 12 && safe(on.mTo))
                        {
                            through = on.mTo;
                        }
                        else if ((on.mKind == EdgeKind::eWalk || on.mKind == EdgeKind::eRoll || on.mKind == EdgeKind::eTeleport) && nav.Nodes()[on.mTo].mLine == landing.mLine && steps[on.mTo] < 0)
                        {
                            steps[on.mTo] = steps[n] + 1;
                            queue.push_back(on.mTo);
                        }
                    }
                }
            }
            if (through >= 0)
            {
                std::vector<Goap::Fact> seenPre;
                for (const Goap::Fact& f : pre)
                {
                    if (!(f == Goap::Fact{Key::kInvisNow, 1}))
                    {
                        seenPre.push_back(f);
                    }
                }
                DomainStep timed = step;
                timed.mOther = static_cast<u32>(through) + 1;
                add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(landing.mX) + "," + std::to_string(landing.mY) + " and on to " + std::to_string(nav.Nodes()[through].mX) + " past the Scrab",
                    seenPre, {regionFact(through)}, 700 + e.mCost, timed);
            }
        }
    }
    // (AO, saving them: a crossing that lands him by the doves of a Mudokons' bird portal from out of their reach, dear:
    // LandsByDoves)
    for (std::size_t k = crossFrom; mSaves && !nav.Input().mIsAe && k < d.mActions.size(); k++)
    {
        const s32 tag = d.mActions[k].mTag;
        if (tag >= 0 && tag < static_cast<s32>(d.mSteps.size()) && d.mSteps[static_cast<std::size_t>(tag)].mKind == StepKind::eCross)
        {
            const s32 edge = d.mSteps[static_cast<std::size_t>(tag)].mEdge;
            if (edge >= 0 && edge < static_cast<s32>(edges.size()) && LandsByDoves(nav, world, edges[static_cast<std::size_t>(edge)]))
            {
                d.mActions[k].mCost += kLandsByDovesCost;
            }
        }
    }
}

// Whether a thing a lever drops from the ceiling lands on the beat of this Slig, awake, the lever off its floor
// (Builder::SligSmashes)
static bool SmashableSlig(const NavGraph& nav, const World& world, const Entity& slig)
{
    const s32 at = slig.mKind == EntityKind::eSlig ? Domain::SligNode(nav, slig) : -1;
    if (at < 0 || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mBeatMax <= slig.mBeatMin)
    {
        return false;
    }
    for (const Entity& drop : world.mEntities)
    {
        if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch <= 1 || world.Switch(drop.mSwitch) != 0 || drop.mHalf != slig.mHalf || drop.CentreX() < slig.mBeatMin ||
            drop.CentreX() > slig.mBeatMax || drop.mY1 > nav.Nodes()[at].mY)
        {
            continue;
        }
        for (const Entity& lever : world.mEntities)
        {
            const s32 use = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == drop.mSwitch ? Domain::UseNode(nav, lever, nullptr) : -1;
            if (use >= 0 && nav.Nodes()[use].mLine != nav.Nodes()[at].mLine)
            {
                return true;
            }
        }
    }
    return false;
}

} // namespace Bot
