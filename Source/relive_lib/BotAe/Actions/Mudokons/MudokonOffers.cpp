#include "../../Domain.hpp"
#include "../TaskBase.hpp"
#include "Recruit.hpp"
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
#include "../../Planner/DomainHelpers.hpp"

namespace BotAe {

// AE, saving them, the Brewery: the cells any edge at all, whatever shuts it, takes him to from where he is
static std::vector<char> Reached(const NavGraph& nav, s32 abeNode)
{
    std::vector<char> seen(nav.Nodes().size(), 0);
    if (abeNode < 0)
    {
        return seen;
    }
    std::vector<s32> todo{abeNode};
    seen[static_cast<std::size_t>(abeNode)] = 1;
    while (!todo.empty())
    {
        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(todo.back())];
        todo.pop_back();
        for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount; i++)
        {
            const s32 to = nav.Edges()[static_cast<std::size_t>(i)].mTo;
            if (!seen[static_cast<std::size_t>(to)])
            {
                seen[static_cast<std::size_t>(to)] = 1;
                todo.push_back(to);
            }
        }
    }
    return seen;
}

// Whether none of those is that cell
static bool OutOfReach(const NavGraph& nav, s32 abeNode, s32 node)
{
    return abeNode >= 0 && node >= 0 && !Reached(nav, abeNode)[static_cast<std::size_t>(node)];
}

// A fall that waits on a trap door's switch: through it once it is open
static bool TrapDrop(const NavGraph& nav, const NavEdge& e)
{
    s32 sw = 0;
    s32 value = 0;
    if (e.mKind != EdgeKind::eFall || !nav.Condition(e, &sw, &value) || sw <= 1)
    {
        return false;
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eTrapDoor && f.mSwitch == sw && value == (f.mStartClosed ? 1 : 0))
        {
            return true;
        }
    }
    return false;
}

void Domain::Builder::MudokonThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    bool& kills = mKills;
    Domain& d = mD;
    if (entity.mGone)
    {
        d.mStart.Set(Key::Mud(entity.mId), 1);
        return;
    }
    // (where it is now, once it has been led off from where the map put it)
    const s32 home = UseNode(nav, entity, nullptr);
    s32 led = entity.mLive && (std::abs(entity.mLiveX - entity.CentreX()) > 40 || std::abs(entity.mLiveY - entity.mY2) > 20) ? nav.NodeAt(entity.mLiveX, entity.mLiveY, entity.mHalf, 20) : -1;
    // (AO, saving them: one in the air, falling, as where it lands: the floor under it. The Rupture Farms return's path 12,
    // #1003 dropped through the trap door of 123 had no rescue as the plan was made again, and he left the path)
    if (led < 0 && mSaves && !nav.Input().mIsAe && entity.mLive && std::abs(entity.mLiveY - entity.mY2) > 20)
    {
        s32 floorY = 0;
        s32 fall = 0;
        if (nav.FloorBelow(entity.mLiveX, entity.mLiveY, entity.mHalf, &floorY, &fall) >= 0 && AoMudLivesDrop(std::max(floorY - entity.mLiveY, fall), entity.mHalf))
        {
            led = nav.NodeAt(entity.mLiveX, floorY, entity.mHalf, 20);
        }
    }
    const s32 node = led >= 0 ? led : home;
    if (node < 0)
    {
        return;
    }
    // (AE save_all: a sick one, with no power yet to cure it: it hears nothing, works no wheel and can't be led. It waits
    // for the way back through after both trials. Necrum's path 3, the first time through: "the Mudokon stayed sick"
    // over and over, 60,000 frames.)
    if (SickForNow(nav, world, entity))
    {
        return;
    }
    // One that works a lever in anger: sorry stops it (and what its lever runs: see Work together)
    if (AngryWorker(entity))
    {
        DomainStep sorry;
        sorry.mKind = StepKind::eSorry;
        sorry.mEntity = entity.mId;
        add("Say sorry to " + name, {regionFact(node), {Key::Calm(entity.mId), 0}}, {{Key::Calm(entity.mId), 1}}, 300, sorry);
    }
    else if (entity.mInputs[3] == 1)
    {
        d.mStart.Set(Key::Calm(entity.mId), 1);
    }
    if (kills && entity.mMood != MudMood::eSick)
    {
        // Slaps do it, wherever Abe can stand next to it (a sick one doesn't feel them)
        DomainStep kill;
        kill.mKind = StepKind::eKill;
        kill.mEntity = entity.mId;
        add("Kill " + name, {regionFact(node), {Key::Mud(entity.mId), 0}}, {{Key::Mud(entity.mId), 2}}, 500, kill);
    }
    // The nearest portal it can walk to with Abe: it walks, drops off ends and rides lifts, and climbs nothing
    std::vector<bool> walks(nav.Nodes().size(), false);
    walks[node] = true;
    const bool aoSaves = mSaves && !nav.Input().mIsAe;
    // (a hoist down onto another screen: the rescue calls it off from his screen first, RescueTask and AoScreenDropEdge)
    const auto screenStepOff = [&nav, aoSaves](const NavEdge& e)
    {
        const NavNode& a = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
        const NavNode& b = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
        return aoSaves && e.mKind == EdgeKind::eHoistDown && AoFollowerStepsOff(nav, e) && nav.CameraOf(a.mX, a.mY - 5) != nav.CameraOf(b.mX, b.mY - 5);
    };
    for (bool more = true; more;)
    {
        more = false;
        for (const NavEdge& edge : nav.Edges())
        {
            // (a hop along one floor is over something lying on it, which can be dealt with: not a gap)
            const bool sameFloor = nav.Nodes()[edge.mFrom].mLine == nav.Nodes()[edge.mTo].mLine;
            // (AO, saving them: and down off the end of its floor where he hoists down, called off it ("Follow me" at the end, AO
            // Mudokon's Brain_10): AoFollowerStepsOff. RuptureFarms' path 15, Secret Area A: no rescue for #15005/#15016.)
            const bool stepsOff = screenStepOff(edge);
            const bool can = edge.mKind == EdgeKind::eWalk || edge.mKind == EdgeKind::eFall || edge.mKind == EdgeKind::eLift || edge.mKind == EdgeKind::eRoll || ((edge.mKind == EdgeKind::eHop || edge.mKind == EdgeKind::eRunJump) && sameFloor) || stepsOff;
            if (can && walks[edge.mFrom] && !walks[edge.mTo])
            {
                walks[edge.mTo] = true;
                more = true;
            }
        }
    }
    const Entity* best = nullptr;
    s32 bestDist = 0;
    std::vector<s32> bestAcross;
    std::vector<s32> blindWay;
    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind != EntityKind::eBirdPortal || !portal.mRescuePortal || portal.mHalf != entity.mHalf)
        {
            continue;
        }
        if (entity.mBlind)
        {
            // It is walked there a stretch at a time, see RescueTask::LeadBlind
            std::vector<s32> way;
            if (!(portal.mInputs[1] > 1 && world.Switch(portal.mInputs[1])) && BlindWay(nav, world, node, portal, false, way, mSaves && nav.Input().mIsAe) && (!best || way.size() < blindWay.size()))
            {
                best = &portal;
                blindWay = way;
            }
            continue;
        }
        // Gone for good (the switch that does it is often the rescue it was put there for)
        if (portal.mInputs[1] > 1 && world.Switch(portal.mInputs[1]))
        {
            continue;
        }
        const s32 pnode = UseNode(nav, portal, nullptr);
        if (pnode < 0 || !walks[pnode])
        {
            continue;
        }
        // (in another region: by a way it walks, with what shuts that way open. Bonewerkz' first annex:
        // the trap door the levers shut is its bridge to the portal.)
        std::vector<s32> across;
        // (AO, saving them: in one region too: the region is his, joined by ways it has not (a hoist up and along a ledge
        // over what shuts its floor), and its own way's switches were wanted only while something else split the region.
        // RuptureFarms' path 16, #7006 of 6685 to the portal of 5400 past the electric wall of 26 and UXB#6001: wanted with
        // the Slig of its floor alive, not once it was burst, and "the Mudokon keeps wandering off", aosa/s2. The way open
        // as things are before one that wants something changed.)
        const bool ownWay = mSaves && !nav.Input().mIsAe && d.mRegions[pnode] == d.mRegions[node];
        if (d.mRegions[pnode] != d.mRegions[node] || ownWay)
        {
            // (the Brewery: a way that goes as the switches are now before one that wants them changed. Zulag 9's shaft,
            // trap door 194 left open after #2011 was led down through it: #1005's way was still the one over it shut, and
            // nothing at hand shuts it, "can't be had from here" with the way down through it open, s22/brew/z9h86)
            const bool asNow = (mSaves && nav.Input().mIsAe && world.mBrewery) || ownWay;
            const NavGraph::EdgeCost mudCost = [&nav, &world, asNow, aoSaves, &screenStepOff](const NavEdge& e)
            {
                if (!(e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift || screenStepOff(e)))
                {
                    return -1;
                }
                s32 sw = 0;
                s32 value = 0;
                return e.mCost + (asNow && nav.Condition(e, &sw, &value) && sw > 1 && (world.Switch(sw) ? 1 : 0) != value ? 1000 : 0) + (aoSaves && AoTimedTrapFall(nav, e) ? 5000 : 0) +
                       (aoSaves && AoFollowerLandsOnBomb(nav, world, e) ? kLandOnBombCost : 0);
            };
            if (!nav.FindPath(node, pnode, mudCost, across))
            {
                // (ownWay: no way of walks, falls and lifts alone (a hop over something on its floor): as before)
                if (!ownWay)
                {
                    continue;
                }
                across.clear();
            }
        }
        s32 dist = std::abs(portal.CentreX() - entity.CentreX()) + std::abs(portal.mY2 - entity.mY2) * 4 + (across.empty() || ownWay ? 0 : 2000);
        // (AO, saving them: its way there goes well out of the straight line, off the far end of its floor and back: that way's
        // length, AoWayDetour. The Stock Yards' path 2: #10007, 225 from portal 8015, is led off the west end of its ledge past
        // #9006 (a mine under the east end) and was taken first for its 225; #9006 was then left for a second trip past a Slig
        // woken on the first.)
        if (aoSaves)
        {
            dist += AoWayDetour(nav, across, entity.CentreX(), portal.CentreX());
        }
        if (!best || dist < bestDist)
        {
            best = &portal;
            bestDist = dist;
            bestAcross = across;
        }
    }
    if (!best)
    {
        return;
    }
    step.mKind = StepKind::eRescue;
    step.mOther = best->mId;
    // (AE, killing them: led as for a rescue, it is killed where it is had (RescueTask hands it to a KillTask once it follows):
    // dead, not saved. Not one whose rescue sets a switch: that one is saved, the way on can need it.)
    const bool killedLed = mKills && mSaves && nav.Input().mIsAe && entity.mSwitch <= 1;
    std::vector<Goap::Fact> effects{{Key::Mud(entity.mId), killedLed ? 2 : 1}};
    if (entity.mSwitch > 1)
    {
        effects.push_back({Key::Switch(entity.mSwitch), 1});
    }
    // (AE, saving them, the Barracks: on a ledge he has no way up onto, told from under it, where a fall off it lands on its
    // screen, and it comes down to him as it follows (RescueTask, RecruitTask::SetRemote). Block 1's lone #4018 on the
    // ledge of 1237..1262,340: "go back one screen to the right, and from safety tell the lone Mudokon there to Follow me".)
    // (and the Brewery: Zulag 9's second executive office, #10008 and #10014 on the ledge of 1549..1699,1400 over the floor
    // of 1500, its way down the trap door of 191 that one of them opens with Lever#10012: "Have Abe go right, get the
    // Mudokons down to the floor, then lead them left and chant them free")
    s32 askFrom = node;
    if (mSaves && nav.Input().mIsAe && (world.mBarracks || world.mBrewery) && !entity.mBlind)
    {
        const s32 region = d.mRegions[node];
        bool wayIn = false;
        for (const NavEdge& e : nav.Edges())
        {
            wayIn = wayIn || (d.mRegions[e.mTo] == region && d.mRegions[e.mFrom] != region);
        }
        wayIn = wayIn && !(world.mBrewery && NoWayOnto(nav, node));
        // (the Brewery: nor where the ways in are all from cells he can't get to himself whatever is shut, and a trap door
        // drops it to him: asked from under it, on any screen, once the trap door is open (a flying Slig pulls its lever).
        // Zulag 2's pair over the trap door of 7 at 1812,980, Zulag 8's four over theirs at 620, "can't be had from here".)
        const bool trapOnly = wayIn && world.mBrewery && nav.Input().mZulag2 && OutOfReach(nav, mAbeNode, node);
        wayIn = wayIn && !trapOnly;
        if (!wayIn)
        {
            const s32 cam = nav.CameraOf(nav.Nodes()[node].mX, nav.Nodes()[node].mY - 5);
            const s32 scale = nav.Nodes()[node].mHalf ? 2 : 1;
            s32 bestFall = -1;
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& to = nav.Nodes()[e.mTo];
                const s32 drop = (to.mY - nav.Nodes()[e.mFrom].mY) * scale;
                if (e.mKind == EdgeKind::eFall && d.mRegions[e.mFrom] == region && d.mRegions[e.mTo] != region && drop > 0 && drop <= 200 && !to.mHazard &&
                    (trapOnly ? TrapDrop(nav, e) : nav.CameraOf(to.mX, to.mY - 5) == cam) && (bestFall < 0 || std::abs(to.mX - best->CentreX()) < std::abs(nav.Nodes()[bestFall].mX - best->CentreX())))
                {
                    bestFall = e.mTo;
                }
            }
            if (bestFall >= 0)
            {
                askFrom = bestFall;
            }
        }
    }
    // (AO, saving them: on a floor he can never get onto, its portal along that floor on another screen: told from a cell of
    // its own screen he can get to (it hears him anywhere on its screen), and brought along its floor by his x onto the
    // portal's screen, where it runs to the portal alone at his chant (RescueTask's lead by x, AoLeadByX). The Paramonian
    // Temple's path 2, Secret A: "Get one of the Mudokons ready to follow you then ... do a running roll into the tube
    // returning to the left side where you can stand and chant to open two portals".)
    // (with Paramites that team up on the level he chants from (PackLevel): only with a piece of meat for them, spent by the
    // rescue: put down on the screen he tells it from, which draws them all off after it (AO Paramite::FindMeat looks for meat
    // on the screen shown, wherever the Paramite is), as he goes the other way. "Jump to knock some meat to the floor and
    // immediately jump down and do a running roll into the tube".)
    bool feedPack = false;
    bool needArrival = false;
    // (and on a floor he has only a far way onto, from a cell of its screen: the same, as Domain::AoFarOnto has it. The Stock Yards'
    // path 2: #9006 sent off the ledge of 315 ahead of #10007 stands at 4636,675; the way onto that floor from the 796 floor under it
    // goes back over the Slig's floor of 800 and through the portal of 3537, where he died at d251.)
    const bool reachesMud = AbeReaches(node);
    if (s32 tell = -1; mSaves && !nav.Input().mIsAe && !entity.mBlind && mAbeNode >= 0)
    {
        const s32 pnode = UseNode(nav, *best, nullptr);
        const s32 mudCam = nav.CameraOf(nav.Nodes()[node].mX, nav.Nodes()[node].mY - 5);
        // (not where a Scrab gets at him as he chants or tells it: only on cells it can't get at, and reached over its floor, if need be,
        // as one timed stint, ScrabStint. The Scrabanian Temple's path 8, Secret C, the Scrab's floor under the ledge.)
        const auto scrab = [&nav, &world](s32 c)
        {
            const NavNode& n = nav.Nodes()[static_cast<std::size_t>(c)];
            return ScrabReaches(nav, world, n.mX, n.mY, n.mHalf);
        };

        const s32 by = pnode >= 0 && d.mRegions[pnode] == d.mRegions[node] && nav.CameraOf(best->CentreX(), best->mY2 - 5) != mudCam
                           ? AoLeadByX(nav, node, best->mX1, best->CentreX(), best->mY2, best->mHalf, [this, &nav, &world, &scrab](s32 c)
                                       { return AbeReaches(c) || (!scrab(c) && Walks(nav, world, mAbeNode, c, false)); })
                           : -1;
        const bool pack = by >= 0 && PackLevel(nav, world, by);
        // (AO, saving them: with no meat in hand, a meat sack over the pack's floor is knocked down for them instead, from the ledge it hangs over, and
        // he tells it from there: KnockSack. The Paramonian Temple's path 2, the second and third trips: "jump to the ledge ... jump to knock some meat".)
        s32 knockAt = -1;
        // (the meat in hand is spent as he comes in through a bird portal onto the floor of a pack that is up, so the rescue inside is not
        // counted as having it: the third trip, with the meat from the sack of the way there)
        bool arrivalSpends = false;
        for (const NavEdge& pe : nav.Edges())
        {
            arrivalSpends = arrivalSpends || (pe.mKind == EdgeKind::ePortal && PackAwakeNear(nav, world, pe.mTo));
        }
        const bool knock = pack && (world.mRocks <= 0 || arrivalSpends) && KnockSack(nav, world, &knockAt, mAbeNode, nullptr, true) != nullptr && knockAt >= 0 && AbeReaches(knockAt);
        // (the far case wants no lead by x: it comes down off its floor's end to him by itself as it follows, its way to the portal
        // being its own, RescueTask's call down)
        const std::vector<bool> mudReach = reachesMud ? AoMudReach(nav, node) : std::vector<bool>();
        if ((by >= 0 && (!pack || world.ThrowablesAreMeat() || knock) && !scrab(by)) || (by < 0 && reachesMud))
        {
            for (std::size_t i = 0; i < nav.Nodes().size(); i++)
            {
                const NavNode& n = nav.Nodes()[i];
                if (AbeReaches(static_cast<s32>(i)) && (!knock || static_cast<s32>(i) == knockAt) && n.mHalf == entity.mHalf && !n.mHazard && !n.mRide && !n.mLow && nav.CameraOf(n.mX, n.mY - 5) == mudCam && !scrab(static_cast<s32>(i)) &&
                    !(reachesMud && (n.mLine == nav.Nodes()[node].mLine || !mudReach[i])) &&
                    (tell < 0 || std::abs(n.mX - nav.Nodes()[node].mX) < std::abs(nav.Nodes()[tell].mX - nav.Nodes()[node].mX)))
                {
                    tell = static_cast<s32>(i);
                }
            }
        }
        // (and only the nearest Mudokon to the cell answers his hello (RecruitTask::AoHelloBlocker): with another of its screen as
        // near, it is not told from there. The Scrabanian Temple's path 8: #8000 and #8010 on their ledge told from 1564,693, #8009
        // nearer, its hello cell of 1264 out of his reach, and the way back out over the Scrab's floor under them: died there 40 times.)
        if (tell >= 0)
        {
            const NavNode& tn = nav.Nodes()[static_cast<std::size_t>(tell)];
            const auto at = [](const Entity& e, bool wantX)
            {
                return e.mLive ? (wantX ? e.mLiveX : e.mLiveY) : (wantX ? e.CentreX() : e.mY2);
            };
            const s32 own = RecruitTask::AoDistance(tn.mX, tn.mY, at(entity, true), at(entity, false));
            for (const Entity& e : world.mEntities)
            {
                // (any other, as AoHelloBlocker counts them, of its screen or not: the Stock Yards' path 6, #7002 told from 1314,1177
                // with #7005 of the next screen nearer)
                if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mId != entity.mId && RecruitTask::AoDistance(tn.mX, tn.mY, at(e, true), at(e, false)) <= own)
                {
                    tell = -1;
                    break;
                }
            }
            for (const World::ListenerAt& l : world.mListeners)
            {
                if (RecruitTask::AoDistance(tn.mX, tn.mY, l.mX, l.mY) <= own)
                {
                    tell = -1;
                }
            }
        }
        // (and he goes on from there to the cell he leads it by without a Scrab's floor on the way, which nothing here times. The
        // Scrabanian Temple's path 8: #8009 told from 1614,693 and followed, its lead cell of 490,694 past the Scrab's floor of 795:
        // no route, and the Scrab had him on the way back out.)
        // (or over it as a timed stint from one ledge to the next, ScrabStint: the Scrabanian Temple's path 8, Secret C, "wait for the
        // Scrab to be facing right at the right edge of the screen then drop down and jump the gap running left")
        if (tell >= 0 && by >= 0 && !ClearOfScrabs(nav, world, tell, by) && !ScrabStint(nav, world, tell, by))
        {
            tell = -1;
        }
        if (tell >= 0 && reachesMud && !AoFarOnto(nav, tell, node))
        {
            tell = -1;
        }
        if (tell >= 0)
        {
            askFrom = tell;
            // (told from the knock cell with no meat in hand: the sack is what feeds them, nothing spent)
            feedPack = pack && !(knock && tell == knockAt);
            needArrival = mAbeNode >= 0 && NeedsLanding(pack, knock, tell == knockAt, PackAwakeNear(nav, world, mAbeNode));
        }
    }
    std::vector<Goap::Fact> pre{regionFact(askFrom), {Key::Mud(entity.mId), 0}};
    if (needArrival)
    {
        // (a feed that is only just done leaves it not so: until it is over, 400 frames, the rescue by the sack is not begun from the pack's floor, but
        // from a landing on it, out and in again; Bot::mPackFedFrame)
        d.mStart.Set(Key::kPackArrival, PackArrivalStart(world.mPackBusy));
        pre.push_back({Key::kPackArrival, 1});
    }
    if (entity.mBlind && !blindWay.empty())
    {
        // From where it ends up, with its way open and the drills on it stopped
        pre[0] = regionFact(nav.Edges()[blindWay.back()].mTo);
        // (AE, saving them: one taken down on a lift that he works goes with him from where it gets on, so that is where
        // he starts from. FeeCo's path 4: #13000 led onto the lift of 182 at 720, down to 920, over to that of 176 and down
        // to the portal at 1140: planned from the portal's floor, he went down there over the Slogs' floor first, and
        // back up over it to lead it, and the Slogs had him.)
        for (std::size_t k = 0; mSaves && nav.Input().mIsAe && k < blindWay.size(); k++)
        {
            if (nav.Edges()[blindWay[k]].mKind == EdgeKind::eLift)
            {
                pre[0] = regionFact(nav.Edges()[blindWay[k]].mFrom);
                break;
            }
        }
        const auto need = [&pre](const Goap::Fact& fact)
        {
            bool have = false;
            for (const Goap::Fact& p : pre)
            {
                have = have || p == fact;
            }
            if (!have)
            {
                pre.push_back(fact);
            }
        };
        for (s32 idx : blindWay)
        {
            const NavEdge& e = nav.Edges()[idx];
            s32 condSwitch = 0;
            s32 condValue = 0;
            const bool drop = e.mKind == EdgeKind::eFall && nav.Nodes()[e.mFrom].mTrapDoor >= 0 && e.mFeature == nav.Nodes()[e.mFrom].mTrapDoor;
            if (!drop && nav.Condition(e, &condSwitch, &condValue))
            {
                need({Key::Switch(condSwitch), condValue});
            }
            // (AE, saving them: the middle stop a mover takes its lift to, anywhere on its way, with the mover's switch off:
            // that switch. FeeCo's path 4: #13000 and #13006 led over from the lift of 182 at 920 onto that of 176, which the
            // lever of 175 brings down there from 680; planned without it, the rescues failed on "no route" at 537,920.)
            const NavNode& onto = nav.Nodes()[e.mTo];
            for (const std::array<s32, 2>& m : mSaves && nav.Input().mIsAe && onto.mLiftStop >= 0 ? nav.Input().mMoverStops : std::vector<std::array<s32, 2>>{})
            {
                const NavFeature& stop = nav.Input().mFeatures[static_cast<std::size_t>(m[1])];
                if (m[1] == onto.mLiftStop && stop.mSwitch > 1 && !world.Switch(stop.mSwitch) && !world.LiftAtStop(stop.mX1, stop.mX2, onto.mY, stop.mA != 0))
                {
                    need({Key::Switch(stop.mSwitch), 1});
                }
            }
            // (a lift that isn't at the stop it is walked onto: the switch that brings it)
            if (onto.mLiftStop >= 0 && nav.Nodes()[e.mFrom].mLiftStop < 0)
            {
                const NavFeature& stop = nav.Input().mFeatures[onto.mLiftStop];
                if (!world.LiftAtStop(stop.mX1, stop.mX2, onto.mY, stop.mA != 0) && stop.mSwitch > 1)
                {
                    need({Key::Switch(stop.mSwitch), 1});
                }
                // (AE, saving them: one Abe brings by riding it there, from where its mover brings it, with that mover on: he
                // gets onto it there only then. The Mines' path 4, the lift of 412..462 brought down to 2020 for the blind
                // Mudokon of 562: got onto at 462,1500, which the lever of 637 (sw160) shuts once it is pulled back off.
                // The rescue failed on "no route" three times and was given up.)
                else if (!world.LiftAtStop(stop.mX1, stop.mX2, onto.mY, stop.mA != 0) && mSaves && nav.Input().mIsAe)
                {
                    s32 mover = 0;
                    for (const NavFeature& other : nav.Input().mFeatures)
                    {
                        mover = other.mKind == FeatureKind::eLiftStop && other.mB == stop.mB && other.mSwitch > 1 ? other.mSwitch : mover;
                    }
                    if (mover > 1)
                    {
                        need({Key::Switch(mover), 1});
                    }
                }
            }
            for (s32 high = 0; high < 2; high++)
            {
                // (the Brewery: one no switch stops is walked under as it rises, RescueTask::LeadBlind: nothing to want of
                // the plan. Zulag 7's top drills, no switch: "switch 0 on" wanted, #1000 "can't be had from here", s22/brew/z7b1)
                const Entity* drill = DrillAt(nav, world, e.mTo, high != 0);
                if (drill && !(mSaves && nav.Input().mIsAe && world.mBrewery && drill->mSwitch <= 1))
                {
                    need({Key::Switch(drill->mSwitch), drill->mInputs[1] ? 1 : 0});
                }
            }
        }
    }
    // (AE, saving them: a switch its way wants both ways, two trap doors of one switch that are open by turns: it is
    // flipped between the stretches it is led, RescueTask::LeadBlind, so neither is wanted of the plan, nor anything else
    // the lever that flips it sets. The Mines' path 4, secret 6: Lever#17002 opens trap door 17000 and shuts 17001 and
    // 17007 through a timer: "Wait before he falls in the next gap. Pull the lever to switch the trapdoors".)
    if (entity.mBlind && mSaves && nav.Input().mIsAe)
    {
        std::set<s32> flipped;
        for (const Goap::Fact& a : pre)
        {
            for (const Goap::Fact& b : pre)
            {
                s32 leverSwitch = 0;
                if (a.mKey == b.mKey && a.mValue != b.mValue && a.mKey >= Key::Switch(0) && a.mKey < Key::Switch(256) && SwitchLever(world, static_cast<s32>(a.mKey - Key::Switch(0)), entity.mHalf, &leverSwitch))
                {
                    flipped.insert(leverSwitch);
                }
            }
        }
        for (std::size_t i = pre.size(); !flipped.empty() && i-- > 1;)
        {
            s32 leverSwitch = 0;
            const bool isSwitch = pre[i].mKey >= Key::Switch(0) && pre[i].mKey < Key::Switch(256);
            if (isSwitch && SwitchLever(world, static_cast<s32>(pre[i].mKey - Key::Switch(0)), entity.mHalf, &leverSwitch) && flipped.count(leverSwitch))
            {
                pre.erase(pre.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
    }
    // (AE, saving them: and the drills at work on the portal's floor between where its way ends and the portal, which
    // it walks on into once the portal is open. The Mines' path 4: the blind Mudokon of 1612,1500 among the drills at
    // 1587, 1662 and 1737, its portal at 1812, their levers on the ledge over them: "pull all three levers to deactivate
    // the drills ... then chant". With none of those in the plan, the rescue failed on them and was given up for good.)
    if (entity.mBlind && mSaves && nav.Input().mIsAe)
    {
        const s32 end = blindWay.empty() ? node : nav.Edges()[blindWay.back()].mTo;
        const s32 ex = nav.Nodes()[end].mX;
        const s32 px = best->CentreX();
        for (const Entity& drill : world.mEntities)
        {
            if (drill.mKind != EntityKind::eDrill || drill.mHalf != entity.mHalf || !world.SweepRuns(drill) || drill.mX2 < std::min(ex, px) || drill.mX1 > std::max(ex, px) ||
                drill.mY2 < best->mY2 - (entity.mHalf ? 30 : 60) || drill.mY1 > best->mY2)
            {
                continue;
            }
            // (one no switch stops is left to RescueTask, as before)
            if (drill.mInputs[0] != 1 || drill.mInputs[2] != 0 || drill.mSwitch <= 1)
            {
                continue;
            }
            const Goap::Fact stopped{Key::Switch(drill.mSwitch), drill.mInputs[1] ? 1 : 0};
            if (std::find(pre.begin(), pre.end(), stopped) == pre.end())
            {
                pre.push_back(stopped);
            }
        }
    }
    // (AE, saving them: a Greeter on the portal's floor zaps any Mudokon that moves in its beam: dead first. Necrum's path
    // 5, secret 12: "prompting the Greeter to chase you and blow himself up. Go say Hello and Sorry to the Mudokons")
    for (const Entity& greeter : mSaves && nav.Input().mIsAe ? world.mEntities : NoneOf<Entity>())
    {
        if (greeter.mKind == EntityKind::eGreeter && !greeter.mGone && greeter.mHalf == best->mHalf && std::abs(greeter.mY2 - best->mY2) <= 30 && std::abs(greeter.CentreX() - best->CentreX()) <= 300)
        {
            // (the Brewery's Zulag 4 (path 18): not one on another screen that isn't between him and the portal. Greeter#1008
            // at 662, kept on its screen by its bounds, is 300 from portal #3004 at 962, and with it the rescues of #4005 and
            // #4010 waited for a second Slig to be called, which shot one of them, wired, as it came down: lost every run.)
            if (mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mPath == 18 &&
                GreeterOffTheWay(greeter.CentreX(), nav.Nodes()[node].mX, best->CentreX(), nav.CameraOf(greeter.CentreX(), greeter.mY2 - 5) == nav.CameraOf(best->CentreX(), best->mY2 - 5)))
            {
                continue;
            }
            pre.push_back({Key::Mud(greeter.mId), 2});
        }
    }
    // (AE, saving them: drills at work on the portal's floor between the Mudokon and the portal that an angry worker's
    // wheel keeps going: "sorry" to that one first, and his wheel stops them. The Mudomo vault's path 15: the drills of
    // sw23 over the floor of 719 run while Mudokon#6002 turns wheel #6017, which goes off when it is let go.)
    if (!entity.mBlind && mSaves && nav.Input().mIsAe)
    {
        const s32 ex = nav.Nodes()[node].mX;
        const s32 px = best->CentreX();
        for (const Entity& drill : world.mEntities)
        {
            if (drill.mKind != EntityKind::eDrill || drill.mHalf != entity.mHalf || !world.SweepRuns(drill) || drill.mSwitch <= 1 || drill.mX2 < std::min(ex, px) || drill.mX1 > std::max(ex, px) ||
                drill.mY2 < best->mY2 - (entity.mHalf ? 30 : 60) || drill.mY1 > best->mY2)
            {
                continue;
            }
            for (const Entity& wheel : world.mEntities)
            {
                for (const Entity& angry : wheel.mKind == EntityKind::eWorkWheel && wheel.mSwitch == drill.mSwitch ? world.mEntities : NoneOf<Entity>())
                {
                    const Goap::Fact calm{Key::Calm(angry.mId), 1};
                    if (angry.mKind == EntityKind::eMudokon && !angry.mGone && AngryWorker(angry) && std::abs((angry.mLive ? angry.mLiveX : angry.CentreX()) - wheel.CentreX()) < 60 &&
                        std::abs((angry.mLive ? angry.mLiveY : angry.mY2) - wheel.mY2) < 40 && std::find(pre.begin(), pre.end(), calm) == pre.end())
                    {
                        pre.push_back(calm);
                    }
                }
            }
        }
    }
    // (AE, saving them: one that is led, the same for the drills at work on the way it walks to the portal, where
    // a switch stops them. The Mudanchee hub's Secret 13: the four drills of 875..975,1240 that Lever#9018 starts
    // (with the slam door the Mudokons come through) and Lever#9005 stops: "stand to pull the lever ... chant to save
    // your friends". Led through them while they ran, the Mudokon kept wandering off and the rescue was given up.)
    // (AO too, its automatic meat saws that a switch stops: the Rupture Farms' path 18, #1007 of 1590 led left to the portal
    // of 1315 under saw 1001 of sw37: "flip lever 1003, and lead both to the portal". Without it the walk there waited by the
    // saw at 1464 for 2000 frames and the rescue was given up.)
    if (!entity.mBlind && mSaves)
    {
        const s32 pnode = UseNode(nav, *best, nullptr);
        const NavGraph::EdgeCost mudWalk = [](const NavEdge& e)
        {
            return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
        };
        std::vector<s32> way;
        if (pnode >= 0 && nav.FindPath(node, pnode, mudWalk, way))
        {
            for (const s32 idx : way)
            {
                for (s32 high = 0; high < 2; high++)
                {
                    const Entity* drill = DrillAt(nav, world, nav.Edges()[idx].mTo, high != 0);
                    if (!drill || drill->mHalf != entity.mHalf || !world.SweepRuns(*drill) || drill->mInputs[0] != 1 || drill->mInputs[2] != 0 || drill->mSwitch <= 1)
                    {
                        continue;
                    }
                    const Goap::Fact stopped{Key::Switch(drill->mSwitch), drill->mInputs[1] ? 1 : 0};
                    // (AO: only where a lever or pull ring here sets its switch: else it is timed, as Abe is)
                    if (!nav.Input().mIsAe)
                    {
                        bool settable = false;
                        for (const Entity& by : world.mEntities)
                        {
                            settable = settable || (by.mSwitch == drill->mSwitch && !by.mGone && (by.mKind == EntityKind::eLever || by.mKind == EntityKind::ePullRing));
                        }
                        if (!settable)
                        {
                            continue;
                        }
                    }
                    // (unless nothing sets its switch back: a lever that only sets it on started it for good, and
                    // the lead is under it as it runs (GoToTask's drills). FeeCo's lobby, Secret 26: Lever#22014 of
                    // 81 opens the slam doors to the three and starts the drill of 1762; "carefully roll past the new
                    // fast-moving drill ... lead them RUNNING past the drill". The rescue needed 81 off: none planned.)
                    bool setBack = false;
                    bool setOn = false;
                    for (const Entity& by : world.mEntities)
                    {
                        if (by.mSwitch != drill->mSwitch || by.mGone || by.mKind == EntityKind::eDrill || by.mKind == EntityKind::eMudokon || by.mKind == EntityKind::eSlig)
                        {
                            continue;
                        }
                        const bool plain = by.mKind == EntityKind::eLever || by.mKind == EntityKind::ePullRing || by.mKind == EntityKind::eFootSwitch;
                        setOn = setOn || (plain && by.mOp == 0);
                        setBack = setBack || !plain || by.mOp != 0;
                    }
                    if (world.mFeeco && stopped.mValue == 0 && setOn && !setBack && world.Switch(drill->mSwitch) != 0)
                    {
                        continue;
                    }
                    // (AE, saving them, the Brewery: nor one whose every lever stands under a drill of that same switch at
                    // work: there is no getting to it, and the lead is under the drills as they run (GoToTask's drills).
                    // Zulag 10, #11000: Lever#4000 of 62 under its own drill ("the drill leaves no time to get through");
                    // "you have to run with him under the drill to the right". The rescue needed 62 off: given up.)
                    if (world.mBrewery && stopped.mValue == 0 && world.Switch(drill->mSwitch) != 0)
                    {
                        bool any = false;
                        bool open = false;
                        for (const Entity& by : world.mEntities)
                        {
                            if (by.mSwitch != drill->mSwitch || by.mGone || by.mKind == EntityKind::eDrill || by.mKind == EntityKind::eMudokon || by.mKind == EntityKind::eSlig)
                            {
                                continue;
                            }
                            any = true;
                            const s32 at = by.mKind == EntityKind::eLever ? UseNode(nav, by, nullptr) : -1;
                            const Entity* over = at >= 0 ? world.SweepOver(nav.Nodes()[at].mX, nav.Nodes()[at].mY, nav.Nodes()[at].mHalf) : nullptr;
                            open = open || !over || over->mSwitch != drill->mSwitch;
                        }
                        if (any && !open)
                        {
                            continue;
                        }
                    }
                    // (AE, saving them, the Brewery: nor one that a timer of a wheel logic has set going, on now with the timer's
                    // input: nothing sets that back, and the lead is ahead of the drill. The final Zulag's drill of 91 over
                    // 1125..1493,1240, started 50 frames after the three wheels of 21..23 set 24 (MultiSwitchController
                    // set_true): "Quickly have All o' ya Follow me to the lift on the right and ride it up before the drill
                    // arrives". The rescue needed 91 off: no plan after the wheels, #3006 died under it, STUCK, nec/smg31.)
                    if (world.mBrewery && stopped.mValue == 0 && world.Switch(drill->mSwitch) != 0)
                    {
                        bool timed = false;
                        bool other = false;
                        for (const Entity& by : world.mEntities)
                        {
                            if (by.mSwitch != drill->mSwitch || by.mGone || by.mKind == EntityKind::eDrill || by.mKind == EntityKind::eMudokon || by.mKind == EntityKind::eSlig)
                            {
                                continue;
                            }
                            const bool on = by.mKind == EntityKind::eSwitchLogic && by.mHoldOnly && by.mInputs[0] > 1 && world.Switch(by.mInputs[0]) != 0;
                            timed = timed || on;
                            other = other || !on;
                        }
                        if (timed && !other)
                        {
                            continue;
                        }
                    }
                    if (std::find(pre.begin(), pre.end(), stopped) == pre.end())
                    {
                        pre.push_back(stopped);
                    }
                }
            }
        }
    }
    // (AE, saving them: an upset one on a floor Sligs walk that electric walls can get: with them got first. It stands and
    // sighs every so often of itself (Mudokon::Brain_2_CrouchScrub, sad), and a Slig of its floor facing it shoots it while
    // it is on Abe's screen (Slig::Brain_Walking, "Is a mud being noisy"). The Barracks' Trophy Room: the sad ones the ghost
    // lock of 551,460 drops to the floor of 460; the Slig walking it shot #2009 at 549 as Abe waited on the ledge of 412,360,
    // 41 killed in all. "Chant to become invisible ... pull the lever to fry the Sligs ... Now go back, say Sorry".)
    if (mSaves && nav.Input().mIsAe && world.mBarracks && entity.mLive && entity.mMood == MudMood::eUpset)
    {
        const auto zap = mZapLines.find(nav.Nodes()[node].mLine);
        for (const u32 id : zap != mZapLines.end() ? zap->second : std::vector<u32>{})
        {
            const Goap::Fact got{Key::Mud(id), 2};
            if (std::find(pre.begin(), pre.end(), got) == pre.end())
            {
                pre.push_back(got);
            }
        }
    }
    // (AE, saving them: the chant is on the portal's screen, and a security orb there zaps him for it (SecurityOrb, kEventAbeOhm):
    // with each such orb blown up first. The Barracks' Bombing Range, path 14: chanted for #6002/#6003 at portal #5002 of
    // 1212,1500 under orb #5001 at 1275, knocked back each time, "chanting didn't send the Mudokon through" for good.)
    // (AO, saving them: the same by AO's claw (SecurityClaw::VUpdate: 20 frames after kEventAbeOhm he is knocked out of the
    // chant and drops what he carries; the worker portal, not chanted at when it gets to ActivePortal_6, is dead).
    // RuptureFarms' path 15: chanted for the two of 6473 and 6573,1280 under the claw of 6448,1125, eight times, and
    // then the grenades were gone for and the chant for ever, a4.)
    if (mSaves && ((nav.Input().mIsAe && world.mBarracks) || !nav.Input().mIsAe))
    {
        const s32 portalCam = nav.CameraOf(best->CentreX(), best->mY2 - 5);
        for (const Entity& orb : world.mEntities)
        {
            const Goap::Fact blown{Key::Switch(World::HazardSwitch(orb.mId)), 1};
            if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone && nav.CameraOf(orb.mX1, orb.mY1) == portalCam && std::find(pre.begin(), pre.end(), blown) == pre.end())
            {
                pre.push_back(blown);
            }
        }
    }
    // (AE, saving them: every Mudokon on the portal's screen runs for it at the chant, through what is in the way: an electric
    // wall on between another one and the portal is off first. The Barracks' Suite B, path 15: chanted for #2018 at 587,200,
    // #2005 between the walls of switch 221 at 475 and 550 ran into the one at 550, 15 times. "Possess the Slig, then have
    // him open the Slig Voice Lock ... chant to save the pair".)
    if (mSaves && nav.Input().mIsAe && world.mBarracks)
    {
        const s32 portalCam = nav.CameraOf(best->CentreX(), best->mY2 - 5);
        const s32 px = best->CentreX();
        for (const Entity& other : world.mEntities)
        {
            if (other.mKind != EntityKind::eMudokon || other.mGone || other.mId == entity.mId || other.mHalf != best->mHalf)
            {
                continue;
            }
            const s32 ox = other.mLive ? other.mLiveX : other.CentreX();
            const s32 oy = other.mLive ? other.mLiveY : other.mY2;
            if (nav.CameraOf(ox, oy - 5) != portalCam || std::abs(oy - best->mY2) > 30)
            {
                continue;
            }
            for (const NavFeature& wall : nav.Input().mFeatures)
            {
                const s32 wx = (wall.mX1 + wall.mX2) / 2;
                if (wall.mKind != FeatureKind::eBarrier || !wall.mBeam || wall.mSwitch <= 1 || wall.mHalf != best->mHalf || wx <= std::min(ox, px) || wx >= std::max(ox, px) ||
                    oy < wall.mY1 - 10 || oy - 30 > wall.mY2)
                {
                    continue;
                }
                const Goap::Fact off{Key::Switch(wall.mSwitch), wall.mStartClosed ? 1 : 0};
                if (std::find(pre.begin(), pre.end(), off) == pre.end())
                {
                    pre.push_back(off);
                }
            }
        }
    }
    if (best->mInputs[0] > 1)
    {
        // The portal isn't there until its switch is on
        pre.push_back({Key::Switch(best->mInputs[0]), 1});
    }
    for (std::size_t at = 0; at < bestAcross.size(); at++)
    {
        const s32 idx = bestAcross[at];
        s32 condSwitch = 0;
        s32 condValue = 0;
        // (AE, saving them, the Brewery: a switch its way wants one way and then the other, two slam doors of one lever
        // that open by turns, with that lever on its way between them: the first is what the plan wants, and it is flipped
        // on the way, RescueTask. Zulag 5: the Slog pen's gates of switch 140, at 1062 and 762, lever #4002 at 912 between;
        // led from the wheels to the portal at 412, "the goal can't be reached from here with the actions known".)
        if (mSaves && nav.Input().mIsAe && world.mBrewery && entity.mLive && nav.Condition(nav.Edges()[idx], &condSwitch, &condValue) && condSwitch > 1 &&
            std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(condSwitch), condValue ? 0 : 1}) != pre.end())
        {
            s32 leverSwitch = 0;
            const Entity* lever = SwitchLever(world, condSwitch, entity.mHalf, &leverSwitch);
            const s32 leverNode = lever && leverSwitch == condSwitch ? UseNode(nav, *lever, nullptr) : -1;
            bool past = false;
            bool between = false;
            for (std::size_t k = 0; leverNode >= 0 && k < at; k++)
            {
                s32 sw = 0;
                s32 value = 0;
                const NavEdge& e = nav.Edges()[bestAcross[k]];
                past = past || (nav.Condition(e, &sw, &value) && sw == condSwitch);
                between = between || (past && (e.mTo == leverNode || e.mFrom == leverNode));
            }
            if (between)
            {
                continue;
            }
        }
        // (AE, saving them: not trap doors a zone over the screen opens by turns while he is on it: they drop it when they
        // open. Necrum's path 5, secret 12: "get them to Follow me onto the trapdoor".)
        const NavEdge& acrossEdge = nav.Edges()[idx];
        if (nav.Condition(acrossEdge, &condSwitch, &condValue) && mSaves && Domain::ZoneCycled(nav, condSwitch, nav.Nodes()[acrossEdge.mFrom].mX, nav.Nodes()[acrossEdge.mFrom].mY))
        {
            continue;
        }
        // (AO, saving them, where a lift stays where it is ridden to: onto a lift's stop from off it, with the lift there then
        // (Key::LiftAt), whether it is there now or not; the switch of a mover that brings it there only while that is still to
        // be set. The Rupture Farms return's path 7: #5005 and #5006 led to the bottom stop of 1274 with the lift ridden up to
        // the top, "the Mudokon keeps wandering off", every try; the switch of its mover (74) was on long since.)
        const NavNode& ontoStop = nav.Nodes()[acrossEdge.mTo];
        if (mSaves && nav.Input().mLiftsStay && acrossEdge.mKind != EdgeKind::eLift && ontoStop.mLiftStop >= 0 && nav.Nodes()[acrossEdge.mFrom].mLiftStop < 0)
        {
            const bool mover = nav.Condition(acrossEdge, &condSwitch, &condValue) && condSwitch > 1 && condSwitch == nav.Input().mFeatures[static_cast<std::size_t>(ontoStop.mLiftStop)].mSwitch;
            if (!mover || (world.Switch(condSwitch) ? 1 : 0) == condValue)
            {
                const Goap::Fact there{Key::LiftAt(ontoStop.mLiftStop), 1};
                if (std::find(pre.begin(), pre.end(), there) == pre.end())
                {
                    pre.push_back(there);
                }
                continue;
            }
        }
        // (AO, saving them: a switch the way wants that a saw nearer the Mudokon never rests at, and rests the other way, with a lever
        // of it between the two: wanted the other way, for the saw; it is turned on the way, RescueTask::PocketStep. RuptureFarms'
        // path 15, Secret A: #15005's way through the electric wall of sw14 at 1437 behind saw 15012 of 1537, which has no rest with
        // sw14 on; Lever#15009 of 1489 between them turns sw14 through its timer.)
        if (mSaves && !nav.Input().mIsAe && nav.Condition(acrossEdge, &condSwitch, &condValue) && condSwitch > 1 &&
            TurnedOnTheWay(nav, world, nav.Nodes()[node].mX, nav.Nodes()[node].mY, entity.mHalf, nav.Nodes()[acrossEdge.mFrom].mX, condSwitch, condValue))
        {
            const Goap::Fact other{Key::Switch(condSwitch), condValue ? 0 : 1};
            if (std::find(pre.begin(), pre.end(), other) == pre.end())
            {
                pre.push_back(other);
            }
            continue;
        }
        if (nav.Condition(nav.Edges()[idx], &condSwitch, &condValue) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(condSwitch), condValue}) == pre.end())
        {
            pre.push_back({Key::Switch(condSwitch), condValue});
        }
        // (AE, saving them, the Brewery: an electric wall on the way that another angry Mudokon's lever turns on and off:
        // that one saved first, so that the wall stays as it is left. Zulag 6: #3014 and #3013 led left through the wall
        // of switch 33 at 1300,980 while #3003 still worked lever #3002: Abe went through as it went off, and it came on
        // again on the one behind him, "a Mudokon given up on died (killed 1)".)
        if (mSaves && nav.Input().mIsAe && world.mBrewery && condSwitch > 1 && nav.BeamOf(acrossEdge) >= 0)
        {
            const auto worker = mCycledBy.find(condSwitch);
            const Goap::Fact saved{Key::Mud(worker != mCycledBy.end() ? worker->second : 0), 1};
            if (worker != mCycledBy.end() && worker->second != entity.mId && std::find(pre.begin(), pre.end(), saved) == pre.end())
            {
                pre.push_back(saved);
            }
        }
    }
    // (AO, saving them: the Sligs level with its way on a screen the way crosses, asleep or not: a word to it wakes one
    // asleep (AO Slig::Brain_Sleeping), one awake shoots along its floor. RuptureFarms' path 15: #4002 led by the Slig
    // asleep at 9781,316 to the lift, "hello" at 9606, awake 7 frames on, a5. Path 18: the six led to the portal of 8782
    // by the Slig of 8582, #7018 shot four times. "With the Sligs out of the way, Mudokons 6 & 7 are easy.")
    if (mSaves && !nav.Input().mIsAe && !entity.mBlind)
    {
        std::vector<s32> on{node};
        for (s32 idx : bestAcross)
        {
            on.push_back(nav.Edges()[idx].mTo);
        }
        if (const s32 pnode = UseNode(nav, *best, nullptr); pnode >= 0)
        {
            on.push_back(pnode);
        }
        std::vector<u32>& met = mWaySligs[entity.mId];
        for (std::size_t i = 0; i < world.mEntities.size(); i++)
        {
            const Entity& slig = world.mEntities[i];
            // (and one a spawner lets out after him on a screen of the way: ArmedChaser; or one out already, made again as he
            // comes onto its screen, on the floor it drops onto: SpawnerOut)
            const bool out = SpawnerOut(nav.Input(), world, i);
            // (and a chaser out already and alive, its switch gone off again: it is after him all the same)
            const bool chasing = slig.mSwitch > 1 && slig.mLive && slig.mInputs[0] == 1;
            if (slig.mKind != EntityKind::eSlig || slig.mGone || (slig.mSwitch > 1 && !ArmedChaser(nav, world, i, -1) && !out && !chasing) || slig.mHalf != entity.mHalf || d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            const s32 dropY = out && !slig.mLive ? SpawnerFloorY(nav.Input(), slig) : -1;
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : dropY >= 0 ? dropY : slig.mY2;
            bool level = false;
            for (s32 n : on)
            {
                const NavNode& c = nav.Nodes()[n];
                level = level || (std::abs(c.mY - sy) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == nav.CameraOf(sx, sy - 5) && !WallBetween(nav, c.mX, sx, c.mY, c.mHalf));
            }
            // (AO, saving them: nor a chaser a spawner lets out (it walks to him wherever he is, ArmedChaser) that drops from its own floor
            // onto the one the way is on, ChaserDropsOnto. The Stock Yards' path 3: the chasers of the zone of the landing come along
            // the top floor of 213 and fall onto the floor of 314 at 365, "a Slig that can't be taken over watches" 55 frames on.)
            if (!level && slig.mSwitch > 1 && slig.mInputs[0] == 1 && slig.mLive)
            {
                level = ChaserDropsOnto(nav, sx, sy, slig.mHalf, on);
                if (level)
                {
                    mDropChasers[entity.mId].push_back(slig.mId);
                }
            }
            if (level)
            {
                met.push_back(slig.mId);
            }
        }
    }
    // (AE, saving them, the Brewery: a trap door its way lands on shut and then drops through open wants it open only:
    // open, the drop onto it goes on through, where the way goes next anyway. Zulag 9's shaft: #1005 and #2011 led down
    // "through the series of gaps in the floors", off the ledge of 612,880 onto trap door 194 and down through it to
    // 1140, planned as 194=0 and 194=1 at once, "can't be had from here" for good, s22/brew/z9h70.)
    if (mSaves && nav.Input().mIsAe && world.mBrewery)
    {
        for (const NavFeature& trap : nav.Input().mFeatures)
        {
            if (trap.mKind != FeatureKind::eTrapDoor || trap.mSwitch <= 1)
            {
                continue;
            }
            const Goap::Fact open{Key::Switch(trap.mSwitch), trap.mStartClosed ? 1 : 0};
            const Goap::Fact shut{Key::Switch(trap.mSwitch), trap.mStartClosed ? 0 : 1};
            if (std::find(pre.begin(), pre.end(), open) != pre.end())
            {
                pre.erase(std::remove(pre.begin(), pre.end(), shut), pre.end());
            }
        }
    }
    // (AE, saving them: one penned in with a Slog by gates its own steps flip, FeeCo's Secret 21: worked from the floor
    // above by SlogPenTask, from the cell he calls it from. Led along its floor as above, it walked into the Slog.)
    Domain::SlogPen pen;
    if (entity.mBlind && mSaves && nav.Input().mIsAe && FindSlogPen(nav, world, entity, *best, pen))
    {
        DomainStep penStep = step;
        penStep.mKind = StepKind::eSlogPen;
        penStep.mEntity = entity.mId;
        penStep.mOther = best->mId;
        penStep.mEdge = pen.mCallCell;
        std::vector<Goap::Fact> penPre{regionFact(pen.mCallCell), {Key::Mud(entity.mId), 0}};
        if (best->mInputs[0] > 1)
        {
            penPre.push_back({Key::Switch(best->mInputs[0]), 1});
        }
        add("Lead " + name + " past the Slog of its pen to BirdPortal#" + std::to_string(best->mId), penPre, effects, 600, penStep);
        d.mRescuable.push_back(entity.mId);
        return;
    }
    // (AE, saving them: a sad one kept for good by a Slig under an orb: that Slig shot by a raid first, SligBursts)
    if (const Entity* keeper = SadKeeper(nav, world, entity))
    {
        if (!d.mStart.Has({Key::Mud(keeper->mId), 2}) && RaidCell(nav, world, d.mRegions, *keeper) >= 0)
        {
            pre.push_back({Key::Mud(keeper->mId), 2});
        }
    }
    // (AE, saving them, in FeeCo: a Slig on its floor and screen, with an orb there so that it can't be taken over, and its
    // beat all on that screen, is rid of first (lured off it, SligBursts): RescueTask's ClearSlig gives up on it. The lobby's
    // Secret 26, Slig#23005 of 1962..2162,460 under the orb of 2166,300: planned without the lure, every rescue failed with
    // "a Slig that can't be taken over watches ... and never leaves its screen".)
    if (mSaves && nav.Input().mIsAe && world.mFeeco)
    {
        const s32 mudCam = nav.CameraOf(entity.mLive ? entity.mLiveX : entity.CentreX(), (entity.mLive ? entity.mLiveY : entity.mY2) - 5);
        for (const Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != entity.mHalf || slig.mBeatMax <= slig.mBeatMin ||
                std::abs(slig.mY2 - (entity.mLive ? entity.mLiveY : entity.mY2)) > 30 || nav.CameraOf(slig.mBeatMin, slig.mY2 - 5) != mudCam || nav.CameraOf(slig.mBeatMax, slig.mY2 - 5) != mudCam ||
                d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            bool orb = false;
            for (const Entity& e : world.mEntities)
            {
                orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == mudCam);
            }
            if (orb)
            {
                pre.push_back({Key::Mud(slig.mId), 2});
            }
        }
    }
    // (AE, saving them, the Brewery's Zulag 10: with a Slig on its floor whose beat goes over more than one screen, the
    // rescue with that Slig dead first, by the Slig taken over that goes after it (the lever pulled with Slig#4003, then
    // kill ...): "use the teleporter to reach the top level, kill the Slig up there". Without, RescueTask's chant from the
    // floor under it gets it on some of its passes only, and #7001 and #8001 of the top floor were saved in some full runs
    // and not in others (c48, c51). That way stays, dearer, for when the other can't be had.)
    s32 dearer = 0;
    if (mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mPath == 10 && !entity.mBlind)
    {
        const s32 mudNode = nav.NodeAt(entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, 30);
        std::vector<Goap::Fact> deadFirst = pre;
        for (u32 id : mudNode >= 0 ? SligsByMudokons(nav, world, entity.mHalf, nav.Nodes()[mudNode].mLine) : std::vector<u32>{})
        {
            if (!d.mStart.Has({Key::Mud(id), 2}))
            {
                deadFirst.push_back({Key::Mud(id), 2});
            }
        }
        if (deadFirst.size() > pre.size())
        {
            add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId) + ", the Slig of its floor dead first", deadFirst, effects, 400 + bestDist / 4, step);
            dearer = 5000;
        }
    }
    // (AO, saving them: a way to its portal through the zone of a Slog kennel, which is shut to him until the kennel has let out all
    // its Slogs, wants that done first. The Rupture Farms return's path 10: planned as it was, Slig#5004 was grenaded for the
    // rescue and the kennel's floor stayed shut for good, "no route ... shut by 800000".)
    if (mSaves && !nav.Input().mIsAe && !world.mSlogSpawners.empty())
    {
        for (const Goap::Fact& need : LeadWayKennels(nav, world, entity, *best))
        {
            if (!d.mStart.Has(need) && std::find(pre.begin(), pre.end(), need) == pre.end())
            {
                pre.push_back(need);
            }
        }
    }
    // (AO, saving them: one on a ledge with a Slog asleep on the floor under it: that Slog dead first. Talked to, the Slog wakes
    // and leaps up at the ledge, he leaves it and the Mudokon goes back to its work. The Rupture Farms return's path 8, #2006 on
    // the ledge of 1314..1389,215 over the Slog asleep at 1405,315: "a Slog awake under this ledge: leaving as it leaps up" twelve
    // times, "the Mudokon keeps wandering off", and the grenade rolled at that Slog only after, a24s2.)
    // (and one with a Slog asleep on its screen within 640, up on a ledge or level: any word to it wakes the Slog, which comes for him on its
    // floor. Chanted for from a refuge instead, below. The Stock Yards' path 4, Secret E: #12001 at 3512,1276 and Slog#12002 asleep on the
    // ledge of 3651,1173: the hello woke it, 7 deaths of the first 8.)
    std::vector<Goap::Fact> sleepersDead;
    if (mSaves && !nav.Input().mIsAe)
    {
        for (const u32 slog : AoSleepersUnder(world, entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, nav.Input().mCamW))
        {
            const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog)), 1};
            if (!d.mStart.Has(dead) && std::find(pre.begin(), pre.end(), dead) == pre.end())
            {
                pre.push_back(dead);
            }
        }
        for (const u32 slog : AoSleepersNear(world, entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, nav.Input().mCamW))
        {
            const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog)), 1};
            if (!d.mStart.Has(dead) && std::find(pre.begin(), pre.end(), dead) == pre.end())
            {
                pre.push_back(dead);
                sleepersDead.push_back(dead);
            }
        }
    }
    // (AO, saving them: a lead through the sight of a Slig of the background that shoots into the foreground, with no state of it that lets the open
    // stretch pass unseen, wants it gone first: any bullet of a burst at Abe kills the Mudokon beside him, and the whole pair's time in the open is more
    // than any window. The Rupture Farms return's path 18, #10022 at 440: led from 390 under the Slig#10005 of 354..503, shot at 465 on every try;
    // the guide: "chant and explode that tiny Slig in the background" first.)
    if (mSaves && !nav.Input().mIsAe)
    {
        for (const Goap::Fact& need : LeadWayShooters(nav, world, entity, *best))
        {
            if (!d.mStart.Has(need) && std::find(pre.begin(), pre.end(), need) == pre.end())
            {
                pre.push_back(need);
            }
        }
    }
    // (AO, saving them: with the ring's power the chant that opens its portal blows up the bombs of the screen, and the ones by
    // where he chants take him and the Mudokon with them: the rescue is without the ring, used up on those bombs from a place clear
    // of them first, or run out. The Rupture Farms return's path 18, #1005 of 1443 and the portal of 1303..1327, the mines right of
    // it: sent for the ring for another's rescue, he came back to this one with it, and 24 frames after "follow me" both were
    // dead, 14 times on two seeds, a32. From a fresh start of the path, with no ring, the same rescue works.)
    if (mSaves && !nav.Input().mIsAe && BombsByTheChant(world, entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, best->CentreX()))
    {
        pre.push_back({Key::kRing, 0});
    }
    // (AO, saving them: no portal is opened, by a chant or a lead to it, with a live mine or bomb on its floor on the way of the Mudokons that run to it when
    // it opens: gone first. The Rupture Farms return's path 16, the room under the trap door: #10000, #10005 and #10006 all run for the portal of 3636
    // past Mine#10011 of 3513, and "Rescue #10000 by a chant from 3637,1174" with it live had two of them dead, five to seven deaths a case.)
    if (mSaves && !nav.Input().mIsAe)
    {
        for (const u32 mine : MinesOnPortalsWay(nav, world, *best))
        {
            const Entity* m = world.Find(mine);
            if (m && !d.mStart.Has({Key::Switch(m->mSwitch), 1}) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(m->mSwitch), 1}) == pre.end())
            {
                pre.push_back({Key::Switch(m->mSwitch), 1});
            }
        }
    }
    add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId), pre, effects, 400 + bestDist / 4 + dearer, step);
    if (feedPack && d.mActions.back().mSpend.mKey == 0)
    {
        d.mActions.back().mSpend = {Key::kMeat, 1};
    }
    d.mRescuable.push_back(entity.mId);
    // AE, with Mudokons to save: one on a floor he can never get to, on its portal's screen: chanted for from a cell of
    // that screen he can get to, and it goes by its own way (the chant opens the portal, and those on its screen that
    // can make for it do: Brain_1_Chisle, Brain_3_TurnWheel). The Mines' path 7: "Make them Work all three wheels ...
    // then chant to free them. Go left and chant 2 screens later to save a whack of Mudokons", the nine of camera 15
    // on the trap doors behind the walls at 401 and 651, and the three at the wheels over him.
    // AO, with Mudokons to save: the same, by the game's own rule (Mudokon::FindBirdPortal: a Mudokon at its work runs to an
    // open portal by itself). Stock Yards' path 6: "As soon as you enter the next screen begin to chant to rescue Mudokon 29
    // who is working below in the shadows. Hesitate and he is Scrab-bait."
    const s32 bestNode = UseNode(nav, *best, nullptr);
    s32 amx = 0;
    s32 amy = 0;
    MudAt(entity, amx, amy);
    const bool aoAlone = !nav.Input().mIsAe && bestNode >= 0 && AoRunsToPortalAlone(amx, amy, best->CentreX(), nav.Nodes()[bestNode].mY);
    // (AO: or one on the floor of a Slog that a zone wakes, which is loose once he is up on its ledge: chanted for from another floor of
    // its screen, any scale. The Stock Yards' path 4, Secret F: #10002 chanted for from the background floor of 1542,1175, over the door.)
    const s32 slogFloorSwitch = AoZoneSlogFloor(nav, world, node);
    const bool onSlogFloor = slogFloorSwitch > 1;
    // (the plain rescue, on that floor, only before its zone is walked into: after it the Slog is loose on it)
    if (onSlogFloor && !d.mActions.empty())
    {
        d.mActions.back().mPre.push_back({Key::Switch(slogFloorSwitch), 0});
    }
    if (mSaves && !nav.Input().mIsAe && !aoAlone && !entity.mBlind)
    {
        mLedRescues.push_back({entity.mId, best->mId});
    }
    // (AO: on its portal's floor within reach of it, a Mudokon is rescued by a chant alone from a cell of the screen too, whether or not he can get
    // onto its floor: the cheaper way where he can, as it needs no hello, no lead and no word near its doves. The Scrabanian Temple's path 1, #8003
    // and #8007 on the ledge of portal 8000: the hello from the ledge was inside the doves' reach and scared them off, every time.)
    // (only where the hello can't be said from out of the doves' reach: a Mudokon that can be led from a free cell is led, as it was, Rupture Farms' path 15's
    // #16002 chanted for alone first took the order of the saves from #15016)
    const bool helloScares = aoAlone && node >= 0 && !AoHelloFree(nav, world, entity.mId, node, entity.mHalf, best->mX1, best->mY2);
    if (mSaves && (nav.Input().mIsAe || aoAlone) && !entity.mBlind && (!AbeReaches(node) || helloScares || onSlogFloor || !sleepersDead.empty()) && mAbeNode >= 0)
    {
        const bool alone = !nav.Input().mIsAe && AbeReaches(node);
        s32 mx = 0;
        s32 my = 0;
        MudAt(entity, mx, my);
        const s32 px = best->CentreX();
        const s32 py = best->mY2;
        const s32 cam = nav.CameraOf(px, py - 5);
        std::map<s32, s32> spots;
        // (AO: the cell out of every flying mine's reach over its whole lap, if the screen has one: the chant is long, and a
        // mine on the screen would come by him in it. Else the nearest, as before.)
        std::map<s32, s32> safeSpots;
        const std::vector<BombCycle::Track> chantMines = nav.Input().mIsAe ? std::vector<BombCycle::Track>{} : BombCycle::Tracks(nav.Input());
        for (std::size_t i = 0; nav.CameraOf(mx, my - 5) == cam && i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            const s32 at = static_cast<s32>(i);
            // (not so near that its birds fly off: RescueTask)
            if (!AbeReaches(at) || n.mRide || n.mHazard || n.mLow || n.mTrapDoor >= 0 || (n.mHalf != best->mHalf && !onSlogFloor) || nav.CameraOf(n.mX, n.mY - 5) != cam ||
                (std::abs(n.mX - px) <= 110 && std::abs(n.mY - py) <= 40) || (onSlogFloor && AoZoneSlogFloor(nav, world, at) > 1))
            {
                continue;
            }
            // (with a Slog asleep about: from a refuge, 90 or more over the Mudokon's floor and not on it, and in the region the one farthest
            // from the Mudokon, which is where the Slog parks under him and so the farthest from the drop that follows)
            if (!sleepersDead.empty() && ((py - n.mY) * (n.mHalf ? 2 : 1) < 90 || n.mLine == nav.Nodes()[node].mLine || nav.AtScreenEdge(at)))
            {
                continue;
            }
            // (AO, saving them: nor level with a Slig a spawner made that is about on that screen, awake (its entity the spawner's,
            // GameView: field_174_tlv), which the rescue's preconditions have nothing of, and it shoots him as he chants. The Rupture Farms return's path 15, the four the zone
            // of 60 drops onto the floor of 1175: the one left of them after Slig#17008 was shot shot him at 5571..5717 twenty times
            // over, chanting for #18022 from 5610..5685,1175. "Throw grenades down the hole until the remaining Sligs are dead".)
            bool spawnedThere = false;
            for (const SligAt& s : !nav.Input().mIsAe && mSaves ? world.mSligs : NoneOf<SligAt>())
            {
                const Entity* of = s.mId != 0 ? world.Find(s.mId) : nullptr;
                // (but one that walks no chase, known for which spawner's it is, is in the rescue's preconditions: SpawnedSligsLevel below)
                const std::vector<u32> named = s.mId != 0 ? SpawnedSligsLevel(nav, world, n, true) : std::vector<u32>{};
                const bool inPre = std::find(named.begin(), named.end(), s.mId) != named.end();
                spawnedThere = spawnedThere || ((s.mId == 0 || (of && of->mKind == EntityKind::eSlig && of->mSwitch > 1 && !inPre)) && !s.mAsleep && !s.mPossessed && s.mHalf == n.mHalf && std::abs(s.mY - n.mY) <= 40 &&
                                                nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(n.mX, n.mY - 5));
            }
            if (spawnedThere)
            {
                continue;
            }
            // (AO: no doves to scare, and the chant has to come at once: in Abe's own region the cell nearest to him)
            const bool mine = !nav.Input().mIsAe && d.mRegions[at] == d.mRegions[mAbeNode];
            const s32 ox = mine ? nav.Nodes()[mAbeNode].mX : px;
            const s32 oy = mine ? nav.Nodes()[mAbeNode].mY : py;
            auto it = spots.find(d.mRegions[at]);
            if (!sleepersDead.empty())
            {
                if (it == spots.end() || std::abs(n.mX - px) > std::abs(nav.Nodes()[it->second].mX - px))
                {
                    spots[d.mRegions[at]] = at;
                }
                continue;
            }
            if (it == spots.end() || std::abs(n.mX - ox) + std::abs(n.mY - oy) < std::abs(nav.Nodes()[it->second].mX - ox) + std::abs(nav.Nodes()[it->second].mY - oy))
            {
                spots[d.mRegions[at]] = at;
            }
            auto safe = safeSpots.find(d.mRegions[at]);
            if (!chantMines.empty() && !BombCycle::TrackReaches(chantMines, n.mHalf, n.mX, n.mY, 14) &&
                (safe == safeSpots.end() || std::abs(n.mX - ox) + std::abs(n.mY - oy) < std::abs(nav.Nodes()[safe->second].mX - ox) + std::abs(nav.Nodes()[safe->second].mY - oy)))
            {
                safeSpots[d.mRegions[at]] = at;
            }
        }
        for (const auto& safe : safeSpots)
        {
            spots[safe.first] = safe.second;
        }
        // One at a wheel on its floor leaves it, and what the wheels turned together held goes back (Brain_3_TurnWheel
        // goes to the portal too): so the Mines' path 7's slam door of 33, that the nine of camera 15 are chanted for
        // from behind, shuts again once the three at the wheels have gone
        std::vector<Goap::Fact> leaves = effects;
        // (and he is to be under the wheels for it, on the side of what it held that he goes out by: chanted for from
        // the other side of the slam door, he is shut in there once it has gone. The Mines' path 7: from 1287,980, not
        // 1137,980)
        std::set<s32> underWheels;
        for (const Entity& wheel : spots.empty() ? NoneOf<Entity>() : world.mEntities)
        {
            const s32 at = wheel.mKind == EntityKind::eWorkWheel && wheel.mSwitch > 1 ? UseNode(nav, wheel, nullptr) : -1;
            if (at < 0 || nav.Nodes()[at].mLine != nav.Nodes()[nav.NodeAt(mx, my, entity.mHalf, 30) >= 0 ? nav.NodeAt(mx, my, entity.mHalf, 30) : node].mLine)
            {
                continue;
            }
            for (std::size_t i = 0; i < nav.Nodes().size(); i++)
            {
                const NavNode& n = nav.Nodes()[i];
                if (AbeReaches(static_cast<s32>(i)) && std::abs(n.mX - nav.Nodes()[at].mX) <= 30 && n.mY > nav.Nodes()[at].mY && n.mY - nav.Nodes()[at].mY <= 150)
                {
                    underWheels.insert(d.mRegions[i]);
                }
            }
            for (const Entity& logic : world.mEntities)
            {
                if (logic.mKind == EntityKind::eSwitchLogic && logic.mSwitch > 1 && std::find(std::begin(logic.mInputs), std::end(logic.mInputs), wheel.mSwitch) != std::end(logic.mInputs))
                {
                    leaves.push_back({Key::Switch(logic.mSwitch), logic.mOp == 1 ? 1 : 0});
                }
            }
        }
        for (const auto& spot : spots)
        {
            if (leaves.size() > effects.size() && !underWheels.empty() && underWheels.count(spot.first) == 0)
            {
                continue;
            }
            DomainStep chant = step;
            chant.mEdge = spot.second;
            std::vector<Goap::Fact> from = pre;
            from.erase(std::remove_if(from.begin(), from.end(), [&sleepersDead](const Goap::Fact& f) { return std::find(sleepersDead.begin(), sleepersDead.end(), f) != sleepersDead.end(); }), from.end());
            from[0] = regionFact(spot.second);
            // (and not from a floor a Slog that is after him is loose on: it is got rid of first. Bonewerkz' first annex,
            // Secret 23: chanted for from 2712,1240 with the Slog of 1562 after him, dead 8 times; the bone under the crates
            // of 2525 was thrown only on the way out, and crushed it at once. The walkthrough: "throw it so that the Slog
            // gets crushed by the falling boxes. Now go down and roll off-screen to the right ... for another secret area".)
            if (mLooseLines.count(nav.Nodes()[spot.second].mLine) != 0)
            {
                from.push_back({Key::kSlogLoose, 0});
            }
            // (AO, saving them: and not level with a spawner's Slig that is out (SpawnerOut) and not seen, as from the screen over
            // it, until it is dead: it is made as he comes down onto its screen. The Rupture Farms return's path 15: the one left
            // of the four of 60 shot him at 5621,1174 each time he dropped in to chant for #18022 from 5635,1175.)
            for (const u32 id : mSaves ? SpawnedSligsLevel(nav, world, nav.Nodes()[spot.second], true) : std::vector<u32>{})
            {
                from.push_back({Key::Mud(id), 2});
            }
            add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId) + " by a chant from " + std::to_string(nav.Nodes()[spot.second].mX) + "," + std::to_string(nav.Nodes()[spot.second].mY), from, leaves, (alone ? 300 : 500) + bestDist / 4, chant);
            if (alone)
            {
                mAloneChants.push_back({d.mActions.size() - 1, best->mId});
            }
        }
    }
}

} // namespace BotAe
