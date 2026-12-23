#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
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
#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include <array>
#include <cctype>
#include "../../../BaseMap.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Planner/DomainHelpers.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

bool Domain::SligWatched(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, std::vector<u32>* watchers, bool* anon)
{
    bool power = world.mInvisCharge || world.mInvisible || world.mInvisComing;
    for (const Entity& e : world.mEntities)
    {
        power = power || (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0);
    }
    const s32 node = power ? nav.NodeAt(x, y, half, 12) : -1;
    if (node < 0 || nav.Nodes()[node].mHidden)
    {
        return false;
    }
    const std::vector<NavNode>& nodes = nav.Nodes();
    const s32 cam = nav.CameraOf(x, y - 5);
    const s32 line = nodes[node].mLine;
    for (const NavNode& n : nodes)
    {
        if (n.mHidden && n.mLine == line && n.mHalf == half && nav.CameraOf(n.mX, n.mY - 5) == cam)
        {
            return false;
        }
    }
    bool any = false;
    bool named = false;
    for (const Entity& e : world.mEntities)
    {
        // (one that starts asleep is another matter. One a spawner makes counts when it is seen there, below:
        // its switch says little, the Mudanchee trial's last room has one on with no Slig on the floor)
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mHalf != half || e.mState == 1 || e.mSwitch > 0 || world.mFleechKilled.count(e.mId) != 0)
        {
            continue;
        }
        const s32 at = SligNode(nav, e);
        if (at >= 0 && nodes[at].mLine == line && nav.CameraOf(nodes[at].mX, nodes[at].mY - 5) == cam)
        {
            any = true;
            if (watchers && std::find(watchers->begin(), watchers->end(), e.mId) == watchers->end())
            {
                watchers->push_back(e.mId);
            }
        }
    }
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed || s.mAsleep || s.mHalf != half || nav.CameraOf(s.mX, s.mY - 5) != cam)
        {
            continue;
        }
        const s32 at = nav.NodeAt(s.mX, s.mY, half, 12);
        // (AO, saving them: a spawner's own, known for which it is (SligAt::mId, its spawner's TLV): a watcher by name, to be
        // killed first, not one to get by unseen only. The Rupture Farms return's path 15: the two left of the four of switch 60
        // on the floor of 1175, with the ring's power in the path: no way down to that floor was left but unseen.)
        const Entity* own = !nav.Input().mIsAe && nav.Input().mSaves && s.mId != 0 ? world.Find(s.mId) : nullptr;
        if (at >= 0 && nodes[at].mLine == line && own && own->mKind == EntityKind::eSlig && own->mSwitch > 1 && !own->mGone)
        {
            named = true;
            if (watchers && std::find(watchers->begin(), watchers->end(), own->mId) == watchers->end())
            {
                watchers->push_back(own->mId);
            }
            continue;
        }
        if (at >= 0 && nodes[at].mLine == line && !any)
        {
            // (one that has walked here from another screen, or one a spawner made)
            any = true;
            if (anon)
            {
                *anon = true;
            }
        }
    }
    return any || named;
}

s32 Domain::SligBeat(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mHalf != n.mHalf || e.mState == 1 || e.mSwitch > 0 || world.mFleechKilled.count(e.mId) != 0)
        {
            continue;
        }
        const s32 at = SligNode(nav, e);
        if (at >= 0 && nav.Nodes()[at].mLine == n.mLine)
        {
            return n.mLine;
        }
    }
    return -1;
}

std::vector<s32> Domain::SligWay(const NavGraph& nav, s32 from, const std::function<bool(s32)>& goal, std::vector<Goap::Fact>* gates, const World* world)
{
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    if (from < 0 || from >= static_cast<s32>(nodes.size()) || goal(from))
    {
        return {};
    }
    static const s32 kShut = 100000;
    const auto stillDrill = [&](s32 n)
    {
        const NavNode& nd = nodes[n];
        if (!nd.mLow || nd.mSweepHigh < 0)
        {
            return false;
        }
        const s32 sw = nav.Input().mFeatures[nd.mSweepHigh].mSwitch;
        return sw > 1 && (!world || gates || world->Switch(sw) == 0);
    };
    std::vector<s32> cost(nodes.size(), -1);
    std::vector<s32> via(nodes.size(), -1);
    std::set<std::pair<s32, s32>> open;
    cost[from] = 0;
    open.insert({0, from});
    s32 found = -1;
    while (!open.empty())
    {
        const s32 at = open.begin()->second;
        const s32 c = open.begin()->first;
        open.erase(open.begin());
        if (goal(at))
        {
            found = at;
            break;
        }
        for (s32 k = 0; k < nodes[at].mEdgeCount; k++)
        {
            const s32 idx = nodes[at].mFirstEdge + k;
            const NavEdge& e = edges[idx];
            // (under a drill that is still till its switch is on, as it is: walked, where Abe rolls. Zulag 10, where
            // every drill is still till the lever the Slig is sent to is pulled.)
            const bool under = stillDrill(e.mTo);
            const bool takes = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift || e.mKind == EdgeKind::eTeleport || (e.mKind == EdgeKind::eRoll && (under || stillDrill(e.mFrom)));
            if (!takes || (nodes[e.mTo].mLow && !under) || nodes[e.mTo].mHazard || e.mCrouched)
            {
                continue;
            }
            // Where the lifts are now: a lift's stop is floor only with the lift at it, and with the lift there a
            // walk off the floor's end beside it is a step onto the lift, not a fall past it (Feeco's path 3: the
            // Slig went back and forth between the floor's end and the lift at 2087 for good)
            if (world && !gates)
            {
                const auto liftAt = [&](s32 n)
                {
                    const NavFeature& stop = nav.Input().mFeatures[nodes[n].mLiftStop];
                    return world->LiftAtStop(stop.mX1, stop.mX2, nodes[n].mY, stop.mA != 0);
                };
                if (e.mKind == EdgeKind::eWalk && nodes[e.mTo].mLiftStop >= 0 && nodes[e.mTo].mLiftStop != nodes[at].mLiftStop && !liftAt(e.mTo))
                {
                    continue;
                }
                bool ontoLift = false;
                for (s32 j = 0; e.mKind == EdgeKind::eFall && j < nodes[at].mEdgeCount; j++)
                {
                    const NavEdge& walk = edges[nodes[at].mFirstEdge + j];
                    ontoLift = ontoLift || (walk.mKind == EdgeKind::eWalk && walk.mLeft == e.mLeft && nodes[walk.mTo].mLiftStop >= 0 && nodes[walk.mTo].mLiftStop != nodes[at].mLiftStop && liftAt(walk.mTo));
                }
                if (ontoLift)
                {
                    continue;
                }
            }
            s32 extra = 0;
            s32 switchId = 0;
            s32 openValue = 0;
            // (a teleporter goes when its lever is pulled: no gate)
            // (nor is a floor Abe is kept off for what is on it shut to a Slig: it shoots what it meets there)
            const bool danger = e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eDanger;
            if (e.mKind != EdgeKind::eTeleport && !danger && nav.Condition(e, &switchId, &openValue))
            {
                if (world && !gates)
                {
                    if (world->Switch(switchId) != openValue)
                    {
                        continue;
                    }
                }
                else
                {
                    extra = kShut;
                }
            }
            const s32 next = c + std::max(1, e.mCost) + extra;
            if (cost[e.mTo] < 0 || next < cost[e.mTo])
            {
                if (cost[e.mTo] >= 0)
                {
                    open.erase({cost[e.mTo], e.mTo});
                }
                cost[e.mTo] = next;
                via[e.mTo] = idx;
                open.insert({next, e.mTo});
            }
        }
    }
    std::vector<s32> way;
    for (s32 at = found; at >= 0 && via[at] >= 0; at = edges[via[at]].mFrom)
    {
        way.push_back(via[at]);
    }
    std::reverse(way.begin(), way.end());
    for (s32 idx : way)
    {
        s32 switchId = 0;
        s32 openValue = 0;
        if (gates && stillDrill(edges[idx].mTo))
        {
            const Goap::Fact still{Key::Switch(nav.Input().mFeatures[nodes[edges[idx].mTo].mSweepHigh].mSwitch), 0};
            if (std::find(gates->begin(), gates->end(), still) == gates->end())
            {
                gates->push_back(still);
            }
        }
        if (gates && edges[idx].mKind != EdgeKind::eTeleport && nav.Condition(edges[idx], &switchId, &openValue))
        {
            const Goap::Fact need{Key::Switch(switchId), openValue};
            if (std::find(gates->begin(), gates->end(), need) == gates->end())
            {
                gates->push_back(need);
            }
        }
    }
    return way;
}

bool Domain::GreeterInGas(s32 x, s32 y, s32 gasX1, s32 gasX2, s32 gasY1, s32 gasY2)
{
    return x >= gasX1 && x <= gasX2 && y >= gasY1 && y <= gasY2 + 10;
}

bool Domain::GreeterOffTheWay(s32 greeterX, s32 mudX, s32 portalX, bool portalScreen)
{
    return !portalScreen && (greeterX < std::min(mudX, portalX) || greeterX > std::max(mudX, portalX));
}

s32 Domain::SligCallLedge(const NavGraph& nav, const World& world, const Entity& lever, u32* slig)
{
    if (!nav.Input().mIsAe || lever.mKind != EntityKind::eLever || lever.mSwitch <= 1)
    {
        return -1;
    }
    const s32 node = UseNode(nav, lever, nullptr);
    if (node < 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[node];
    for (const Entity& made : world.mEntities)
    {
        if (made.mKind != EntityKind::eSlig || made.mGone || made.mSwitch != lever.mSwitch || made.mHalf != lever.mHalf)
        {
            continue;
        }
        const s32 lands = SligNode(nav, made);
        if (lands < 0)
        {
            continue;
        }
        const NavNode& there = nav.Nodes()[lands];
        // (it comes down level with him and on his screen: it sees him as it lands)
        if (std::abs(there.mY - at.mY) > 30 || nav.CameraOf(there.mX, there.mY - 5) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        // The ledge to hang from: of the floor it comes down on, where that is not the lever's; where it is
        // (the brewery's fourth Zulag, the platform between the Greeters: "pull the lever and run left. Hang
        // from the left ledge, and hoist up as the Slig jumps down"), of another floor at that height on its
        // screen.
        const bool own = there.mLine == at.mLine;
        s32 best = -1;
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& up = nav.Nodes()[e.mTo];
            const bool fits = own ? up.mLine != there.mLine && up.mHalf == there.mHalf && std::abs(up.mY - there.mY) <= 30 && nav.CameraOf(up.mX, up.mY - 5) == nav.CameraOf(there.mX, there.mY - 5) : up.mLine == there.mLine;
            if (e.mKind == EdgeKind::eHoistUp && fits && (best < 0 || std::abs(nav.Nodes()[e.mFrom].mX - at.mX) < std::abs(nav.Nodes()[best].mX - at.mX)))
            {
                best = e.mFrom;
            }
        }
        if (best >= 0)
        {
            if (slig)
            {
                *slig = made.mId;
            }
            return best;
        }
    }
    return -1;
}

std::vector<u32> Domain::SligsByMudokons(const NavGraph& nav, const World& world, bool half, s32 onLine)
{
    std::set<s32> lines;
    for (const Entity& m : world.mEntities)
    {
        const s32 n = m.mKind == EntityKind::eMudokon && !m.mGone && m.mHalf == half ? nav.NodeAt(m.CentreX(), m.mY2, m.mHalf, 30) : -1;
        if (n >= 0)
        {
            lines.insert(nav.Nodes()[n].mLine);
        }
    }
    std::vector<u32> sligs;
    for (const Entity& slig : world.mEntities)
    {
        const bool roams = slig.mBeatMax > slig.mBeatMin && nav.CameraOf(slig.mBeatMin, slig.mY2 - 5) != nav.CameraOf(slig.mBeatMax, slig.mY2 - 5);
        const s32 n = slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && slig.mHalf == half && roams ? SligNode(nav, slig) : -1;
        if (n >= 0 && lines.count(nav.Nodes()[n].mLine) != 0 && (onLine < 0 || nav.Nodes()[n].mLine == onLine))
        {
            sligs.push_back(slig.mId);
        }
    }
    return sligs;
}

s32 Domain::SligNode(const NavGraph& nav, const Entity& slig)
{
    s32 best = -1;
    const std::vector<NavNode>& nodes = nav.Nodes();
    const s32 scale = slig.mHalf ? 2 : 1;
    for (std::size_t n = 0; n < nodes.size(); n++)
    {
        const NavNode& at = nodes[n];
        // (one a spawner makes comes down from where the spawner is to the floor under it; one the map puts
        // somewhere stands there, and with no floor there it is on none: the Slig in the box over the Mudanchee
        // trial's last room is not on the floor 60 under it)
        // (it is put at the top of its box and stands on the floor first under that, Slig's constructor: a box that reaches
        // down past its floor has it on that floor, not the one below. Scrabania's path 8, the guard at 4661 whose box
        // goes 17 under the floor it stands on.)
        const s32 drop = slig.mSwitch > 0 ? 180 : 20;
        if (at.mHalf != slig.mHalf || std::abs(at.mX - slig.CentreX()) > NavGraph::GridStep(slig.mHalf) / 2 || at.mY < std::min(slig.mY2 - 8, slig.mY1) || (at.mY - slig.mY2) * scale > drop)
        {
            continue;
        }
        if (best < 0 || at.mY < nodes[best].mY)
        {
            best = static_cast<s32>(n);
        }
    }
    return best;
}

s32 Domain::SligLockPerch(const NavGraph& nav, const World& world, const Entity& lock, const Entity& slig)
{
    const s32 start = SligNode(nav, slig);
    if (!nav.Input().mIsAe || start < 0)
    {
        return -1;
    }
    const auto orbOn = [&](s32 cam)
    {
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        return orb;
    };
    const s32 cam = nav.CameraOf(lock.CentreX(), lock.mY2 - 5);
    const NavNode& floor = nav.Nodes()[start];
    if (orbOn(cam))
    {
        // With one on the lock's screen too: from a ledge over the Slig's floor where it goes on to another screen
        // with none, off that floor (the Slig comes after him that far and can't get up). Zulag 14: "Jump over him,
        // running right, and jump over the long gap again. Hoist up, run and jump to the upper right platform, and
        // possess the Slig from there", the one at 2150..2250,360 over the floor at 1600..2000,460.
        s32 ledge = -1;
        s32 ledgeOff = 0;
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& at = nav.Nodes()[n];
            const s32 there = nav.CameraOf(at.mX, at.mY - 5);
            if (at.mHalf != floor.mHalf || at.mHazard || at.mLine == floor.mLine || there == cam || orbOn(there) || at.mY > floor.mY - 45 || floor.mY - at.mY > 150)
            {
                continue;
            }
            // (the Slig's floor goes on to that screen)
            s32 near = -1;
            for (s32 m = 0; m < static_cast<s32>(nav.Nodes().size()); m++)
            {
                const NavNode& on = nav.Nodes()[m];
                if (on.mLine == floor.mLine && on.mHalf == floor.mHalf && nav.CameraOf(on.mX, on.mY - 5) == there && (near < 0 || std::abs(on.mX - at.mX) < std::abs(nav.Nodes()[near].mX - at.mX)))
                {
                    near = m;
                }
            }
            if (near < 0)
            {
                continue;
            }
            // (the one nearest the end of it)
            const s32 off = std::abs(at.mX - nav.Nodes()[near].mX);
            if (ledge < 0 || off < ledgeOff)
            {
                ledge = n;
                ledgeOff = off;
            }
        }
        return ledge;
    }
    s32 best = -1;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& in = nav.Nodes()[e.mFrom];
        const NavNode& out = nav.Nodes()[e.mTo];
        if (e.mKind != EdgeKind::eWell || in.mLine != floor.mLine || nav.CameraOf(in.mX, in.mY - 5) != cam || nav.CameraOf(out.mX, out.mY - 5) != cam || (out.mHalf == floor.mHalf && std::abs(out.mY - floor.mY) <= 45))
        {
            continue;
        }
        if (best < 0 || std::abs(in.mX - floor.mX) < std::abs(nav.Nodes()[nav.Edges()[best].mFrom].mX - floor.mX))
        {
            best = static_cast<s32>(&e - nav.Edges().data());
        }
    }
    return best >= 0 ? nav.Edges()[best].mTo : -1;
}

bool Domain::AtSligLock(const NavGraph& nav, const Entity& lock, s32 node)
{
    // (SecurityDoor::IsPlayerNear: whoever is controlled, inside its box)
    const NavNode& at = nav.Nodes()[node];
    if (at.mHalf != lock.mHalf || at.mX < lock.mX1 + 4 || at.mX > lock.mX2 - 4 || at.mY < lock.mY1 || at.mY > lock.mY2)
    {
        return false;
    }
    // (not by an electric wall: the Slig's speaking stance reaches 39 ahead of it, and a wall's beam takes whatever
    // touches the 4 either side of it, ElectricWall::VUpdate. Zulag 3's path 9: the lock of 2375..2476 shuts the wall of
    // 2478 itself; the Slig said Hi at 2438, facing it, and was fried.)
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == at.mHalf && std::abs(at.mX - f.mX1) <= 45 && at.mY >= f.mY1 && at.mY <= f.mY2 + 5)
        {
            return false;
        }
    }
    return true;
}

std::vector<u32> Domain::SligsMet(const NavGraph& nav, const World& world, s32 from, const std::vector<s32>& way, u32 self)
{
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    std::vector<char> on(nodes.size(), 0);
    std::vector<s32> todo;
    const auto take = [&](s32 n)
    {
        if (!on[n])
        {
            on[n] = 1;
            todo.push_back(n);
        }
    };
    take(from);
    for (s32 idx : way)
    {
        take(edges[idx].mTo);
    }
    while (!todo.empty())
    {
        const s32 at = todo.back();
        todo.pop_back();
        for (s32 k = 0; k < nodes[at].mEdgeCount; k++)
        {
            const NavEdge& e = edges[nodes[at].mFirstEdge + k];
            if (e.mKind == EdgeKind::eWalk && !nav.Condition(e, nullptr, nullptr))
            {
                take(e.mTo);
            }
        }
    }
    std::vector<u32> met;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mId == self || e.mSwitch > 0)
        {
            continue;
        }
        const s32 node = SligNode(nav, e);
        if (node >= 0 && on[node] && !WalkedPast(nav, world, e, e.CentreX(), e.mY2))
        {
            met.push_back(e.mId);
        }
    }
    return met;
}

const Entity* Domain::ArmableFor(const NavGraph& nav, const World& world, const Entity& slig)
{
    const s32 sligAt = slig.mKind == EntityKind::eSlig ? SligNode(nav, slig) : -1;
    if (sligAt < 0 || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mBeatMax <= slig.mBeatMin)
    {
        return nullptr;
    }
    for (const Entity& uxb : world.mEntities)
    {
        if (uxb.mKind != EntityKind::eUxb || !uxb.mGone || uxb.mHalf != slig.mHalf || uxb.CentreX() < slig.mBeatMin || uxb.CentreX() > slig.mBeatMax)
        {
            continue;
        }
        const s32 at = nav.NodeAt(uxb.CentreX(), uxb.mY2, uxb.mHalf, 12);
        if (at >= 0 && nav.Nodes()[at].mLine == nav.Nodes()[sligAt].mLine)
        {
            return &uxb;
        }
    }
    return nullptr;
}

s32 Domain::FramesUntilSees(const NavGraph& nav, const SligAt& slig, s32 x, s32 camX1, s32 camX2)
{
    SligAt along = slig;
    along.mX = nav.AlongX(slig.mX, slig.mHalf);
    if (slig.mBeatMax > slig.mBeatMin)
    {
        along.mBeatMin = nav.AlongX(slig.mBeatMin, slig.mHalf);
        along.mBeatMax = nav.AlongX(slig.mBeatMax, slig.mHalf);
    }
    return along.FramesUntilSees(nav.AlongX(x, slig.mHalf), nav.AlongX(camX1, slig.mHalf), nav.AlongX(camX2, slig.mHalf));
}

bool Domain::ChaserDropsOnto(const NavGraph& nav, s32 x, s32 y, bool half, const std::vector<s32>& on)
{
    const s32 cam = nav.CameraOf(x, y - 5);
    const s32 scale = half ? 2 : 1;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eWalk)
        {
            continue;
        }
        const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
        const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
        if (from.mHalf != half || std::abs(from.mY - y) * scale > 30 || nav.CameraOf(from.mX, from.mY - 5) != cam || std::abs(to.mY - from.mY) * scale <= 30)
        {
            continue;
        }
        for (const s32 n : on)
        {
            const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
            if (std::abs(c.mY - to.mY) * scale <= 30 && nav.CameraOf(c.mX, c.mY - 5) == nav.CameraOf(to.mX, to.mY - 5))
            {
                return true;
            }
        }
    }
    return false;
}

std::vector<u32> Domain::ChantLevelSligs(const NavGraph& nav, const World& world, const Domain& d, s32 node, u32 target, u32 pair)
{
    std::vector<u32> out;
    if (nav.Input().mIsAe || node < 0 || node >= static_cast<s32>(nav.Nodes().size()))
    {
        return out;
    }
    const NavNode& at = nav.Nodes()[static_cast<std::size_t>(node)];
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    for (const Entity& other : world.mEntities)
    {
        // (one a spawner has yet to make is not there; one it has made, live, is)
        if (other.mKind != EntityKind::eSlig || other.mId == target || other.mId == pair || other.mGone || other.mHalf != at.mHalf || (other.mSwitch > 1 && !other.mLive) ||
            d.mStart.Has({Key::Mud(other.mId), 2}))
        {
            continue;
        }
        // (awake: as last seen, else as the map starts it; one asleep wakes at the chant (Brain_Sleeping, kEventSpeaking) and is
        // left to the timing, as before)
        bool asleep = other.mState == 1;
        bool possessed = false;
        for (const SligAt& s : world.mSligs)
        {
            if (s.mId == other.mId && s.mSeen)
            {
                asleep = s.mAsleep;
                possessed = s.mPossessed;
            }
        }
        if (asleep || possessed)
        {
            continue;
        }
        const s32 my = other.mLive ? other.mLiveY : other.mY2;
        const s32 mx = other.mLive ? other.mLiveX : other.CentreX();
        // (the nearest it comes on its beat)
        const s32 nearX = other.mBeatMax > other.mBeatMin ? std::clamp(at.mX, other.mBeatMin, other.mBeatMax) : mx;
        if (std::abs(my - at.mY) > 40 || nav.CameraOf(nearX, my - 5) != cam || WallBetween(nav, nearX, at.mX, at.mY, at.mHalf))
        {
            continue;
        }
        out.push_back(other.mId);
    }
    return out;
}

bool Domain::HangRimWindow(const NavGraph& nav, const World& world, u32 target, s32 node, const std::vector<u32>& sligs, s32* hopFrom)
{
    if (nav.Input().mIsAe || node < 0 || node >= static_cast<s32>(nav.Nodes().size()) || sligs.empty())
    {
        return false;
    }
    // (the far rim of a hop that catches it: hung from there he is out of the line of the Sligs of that floor)
    bool rim = false;
    for (const NavNode& from : nav.Nodes())
    {
        for (s32 k = from.mFirstEdge; k < from.mFirstEdge + from.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(k)];
            if (!rim && e.mTo == node && e.mKind == EdgeKind::eHop && GoToTask::CatchesLedge(nav, e))
            {
                rim = true;
                if (hopFrom)
                {
                    *hopFrom = e.mFrom;
                }
            }
        }
    }
    if (!rim)
    {
        return false;
    }
    for (const u32 id : sligs)
    {
        const Entity* e = world.Find(id);
        if (!e || e->mBeatMax <= e->mBeatMin)
        {
            return false;
        }
        // (and only where the two beats promise the overlap the take-over needs, whatever their phases: the Stock Yards' path 1's
        // do not, 75..140 frames in 2 of 5 cycles against 150)
        const SligAt* low = nullptr;
        const SligAt* top = nullptr;
        for (const SligAt& at : world.mSligs)
        {
            low = at.mId == id ? &at : low;
            top = at.mId == target ? &at : top;
        }
        if (!low || !top || BeatWayTask::GuaranteedOverlap(nav, *top, *low, nav.CameraOf(nav.Nodes()[static_cast<std::size_t>(node)].mX, nav.Nodes()[static_cast<std::size_t>(node)].mY - 5)) < BeatWayTask::kWindowFrames)
        {
            return false;
        }
        const s32 y = (e->mLive ? e->mLiveY : e->mY2) - 5;
        if (nav.CameraOf(e->mBeatMin, y) == nav.CameraOf(e->mBeatMax, y))
        {
            return false;
        }
    }
    return true;
}

// AO: a Slig spawner that lets its Slig out after him (start state Chase: it shoots as it comes, seen or not) once he comes
// onto its screen with its switch on (SligSpawner.cpp: once, and its TLV is gone after), with that switch on now, or set by a
// zone: anywhere (at -1), or the one the cell `at` is in. The Rupture Farms return's path 18: the spawner of 3749 that the
// zone of 49 at 2303..2375,210 sets, where he takes over Slig#11006: let out as he came onto the screen of 3312 for #3006.
bool ArmedChaser(const NavGraph& nav, const World& world, std::size_t i, s32 at)
{
    const Entity& s = world.mEntities[i];
    const relive::Path_TLV* pTlv = i < world.mTlvs.size() ? static_cast<const relive::Path_TLV*>(world.mTlvs[i]) : nullptr;
    if (nav.Input().mIsAe || s.mKind != EntityKind::eSlig || s.mGone || s.mSwitch <= 1 || s.mInputs[0] != 1 || !pTlv || pTlv->mTlvType != ReliveTypes::eSligSpawner)
    {
        return false;
    }
    if (world.Switch(s.mSwitch) != 0)
    {
        return true;
    }
    for (const NavFeature& z : nav.Input().mFeatures)
    {
        if (z.mKind != FeatureKind::eSwitchZone || z.mSwitch != s.mSwitch || z.mA != 0)
        {
            continue;
        }
        if (at < 0)
        {
            return true;
        }
        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(at)];
        if ((z.mAnyScale || z.mHalf == n.mHalf) && n.mX >= z.mX1 && n.mX <= z.mX2 && n.mY - 5 >= z.mY1 && n.mY - 5 <= z.mY2)
        {
            return true;
        }
    }
    return false;
}

// (Domain.hpp)
std::vector<u32> Domain::SpawnGuards(const NavGraph& nav, const World& world, const NavEdge& e)
{
    std::vector<u32> out;
    if (nav.Input().mIsAe || !nav.Input().mSaves || !(e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWalk))
    {
        return out;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    const bool walk = e.mKind == EdgeKind::eWalk;
    if ((!walk && to.mY <= from.mY + 30) || to.mHidden || to.mHiddenStill)
    {
        return out;
    }
    const std::vector<u32> there = SpawnedSligsLevel(nav, world, to, true);
    if (there.empty())
    {
        return out;
    }
    const std::vector<u32> here = walk ? SpawnedSligsLevel(nav, world, from, true) : std::vector<u32>{};
    for (const u32 id : there)
    {
        const Entity* spawner = world.Find(id);
        if (spawner && spawner->mInputs[0] != 1 && std::find(here.begin(), here.end(), id) == here.end())
        {
            out.push_back(id);
        }
    }
    return out;
}

// A Slig taken over and burst: from a cell of its screen off its floor (it neither sees nor shoots him there, and
// the chant gives away one hidden on its own floor), with every orb of that screen gone, and no other Slig of its
// size there for the chant to take instead. (Zulag 9's sixth level: "Possess the Slig and explode him", once the
// Chant Protector is gone.)
std::vector<Domain::ZSight> Domain::ZSights(const NavGraph& nav, const World& world)
{
    std::vector<ZSight> out;
    // (those of the map, as they are where they are about: the way to them is made before they are)
    struct Shooter final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mFacingLeft = false;
        s32 mDelay = 0;
    };
    std::vector<Shooter> shooters;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mState == 1 || e.mSwitch > 1 || e.mInputs[5] <= 0 || world.mInvisible)
        {
            continue;
        }
        // (as it is, where it is about)
        const SligAt* live = nullptr;
        for (const SligAt& slig : world.mSligs)
        {
            live = std::abs(slig.mX - e.CentreX()) <= 40 && std::abs(slig.mY - e.mY2) <= 40 ? &slig : live;
        }
        if (live && (live->mPossessed || live->mAsleep || !live->mZShoot))
        {
            continue;
        }
        shooters.push_back({live ? live->mX : e.CentreX(), live ? live->mY : e.mY2, live ? live->mFacingLeft : e.mOp == 1, e.mInputs[5] - 1});
    }
    for (const Shooter& slig : shooters)
    {
        const s32 cam = nav.CameraOf(slig.mX, slig.mY - 5);
        const auto ahead = [&](s32 x)
        {
            return slig.mFacingLeft ? x < slig.mX : x > slig.mX;
        };
        // (to the last floor of its screen that way, or the first cover)
        s32 end = slig.mX;
        for (const NavNode& n : nav.Nodes())
        {
            if (!n.mHalf && !n.mRide && nav.CameraOf(n.mX, n.mY - 5) == cam && ahead(n.mX))
            {
                end = slig.mFacingLeft ? std::min(end, n.mX) : std::max(end, n.mX);
            }
        }
        for (const NavNode& n : nav.Nodes())
        {
            if (!n.mHalf && (n.mZCover || n.mZLow) && nav.CameraOf(n.mX, n.mY - 5) == cam && ahead(n.mX) && (slig.mFacingLeft ? n.mX > end : n.mX < end))
            {
                end = n.mX;
            }
        }
        // (5 a frame, from a standing start behind it: off 3487 there he was shot at 3699, 30 frames on)
        if (std::abs(end - slig.mX) > 5 * (slig.mDelay + 10))
        {
            out.push_back({cam, std::min(end, slig.mX), std::max(end, slig.mX)});
        }
    }
    return out;
}

bool Domain::InZSight(const NavGraph& nav, const std::vector<ZSight>& sights, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    for (const ZSight& s : sights)
    {
        if (!n.mRide && !n.mHalf && !n.mZCover && !n.mZLow && nav.CameraOf(n.mX, n.mY - 5) == s.mCam && n.mX >= s.mX1 && n.mX <= s.mX2)
        {
            return true;
        }
    }
    return false;
}

bool Domain::ZShotScreen(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& at = nav.Nodes()[node];
    if (nav.Input().mIsAe || at.mHalf || world.mInvisible)
    {
        return false;
    }
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mSwitch > 1 || slig.mInputs[7] != 1 ||
            nav.CameraOf(slig.mLive ? slig.mLiveX : slig.CentreX(), (slig.mLive ? slig.mLiveY : slig.mY2) - 5) != cam)
        {
            continue;
        }
        bool taken = false;
        for (const SligAt& live : world.mSligs)
        {
            taken = taken || (live.mId == slig.mId && (live.mPossessed || live.mAsleep));
        }
        if (!taken)
        {
            return true;
        }
    }
    return false;
}

bool Domain::BackgroundShooters(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& at = nav.Nodes()[node];
    if (!nav.Input().mIsAe || at.mHalf || world.mInvisible)
    {
        return false;
    }
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mZShoot && !slig.mPossessed && !slig.mAsleep && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            return true;
        }
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && !slig.mLive && slig.mHalf && slig.mState != 1 &&
            nav.CameraOf(slig.CentreX(), slig.mY2 - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

bool Domain::IntoZSight(const NavGraph& nav, const std::vector<ZSight>& sights, const NavEdge& e)
{
    return InZSight(nav, sights, e.mTo) && !InZSight(nav, sights, e.mFrom) && !nav.Nodes()[e.mFrom].mRide;
}

s32 Domain::MineJump(const NavGraph& nav, const Entity& mine, s32 dir, bool fromAbove)
{
    const s32 edge = MineJumpEdge(nav, mine, dir, fromAbove);
    return edge >= 0 ? nav.Edges()[edge].mFrom : -1;
}

// (fromAbove, AO: a hop or a fall down from a floor over the mine's, past it onto the mine's floor. The Stock Yards' way
// back, path 2: the hop from the ledge's end at 515,218 down into the pit at 415, past Mine#4013 at 514.)
s32 Domain::MineJumpEdge(const NavGraph& nav, const Entity& mine, s32 dir, bool fromAbove)
{
    const s32 scale = mine.mHalf ? 2 : 1;
    const s32 mx = mine.CentreX();
    s32 best = -1;
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& e = nav.Edges()[i];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        const bool kind = e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump || (fromAbove && e.mKind == EdgeKind::eFall);
        const bool height = fromAbove ? (mine.mY2 - from.mY) * scale >= 60 && (mine.mY2 - from.mY) * scale <= 160 && std::abs(to.mY - mine.mY2) * scale <= 10
                                      : std::abs(from.mY - mine.mY2) * scale <= 10;
        if (!kind || from.mHalf != mine.mHalf || !height || (mx - from.mX) * dir < 0 || (to.mX - mx) * dir <= 0 || (fromAbove && nav.Input().mIsAe) || (!fromAbove && (mx - from.mX) * dir == 0))
        {
            continue;
        }
        if (best < 0 || std::abs(from.mX - mx) < std::abs(nav.Nodes()[nav.Edges()[best].mFrom].mX - mx))
        {
            best = static_cast<s32>(i);
        }
    }
    return best;
}

// AE, saving them: Bonewerkz' Secret 22. A sad Mudokon kept for good by an awake Slig on its floor, its beat all on one
// screen under a security orb (no chanting there): that Slig is shot out of the screen from behind by another taken over
// somewhere else and sent round by teleporters (ClearSligTask's raid). The keeper, or null.
const Entity* SadKeeper(const NavGraph& nav, const World& world, const Entity& mud)
{
    if (!nav.Input().mIsAe || !nav.Input().mSaves || !mud.mSad || mud.mGone)
    {
        return nullptr;
    }
    const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
    const s32 cam = nav.CameraOf(mx, my - 5);
    bool orb = false;
    for (const Entity& o : world.mEntities)
    {
        orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
    }
    if (!orb)
    {
        return nullptr;
    }
    for (const Entity& k : world.mEntities)
    {
        if (k.mKind != EntityKind::eSlig || k.mGone || k.mState == 1 || k.mSwitch > 1 || k.mHalf != mud.mHalf || k.mBeatMax <= k.mBeatMin)
        {
            continue;
        }
        const s32 kx = k.mLive ? k.mLiveX : k.CentreX();
        const s32 ky = k.mLive ? k.mLiveY : k.mY2;
        if (std::abs(ky - my) <= 45 && std::abs(kx - mx) < 450 && nav.CameraOf(kx, ky - 5) == cam && nav.CameraOf(k.mBeatMin, ky - 5) == cam && nav.CameraOf(k.mBeatMax, ky - 5) == cam)
        {
            return &k;
        }
    }
    return nullptr;
}

// ... whether a Slig taken over on the floor `line` gets to a background floor the keeper can be shot from (in front of it,
// within a shot's reach of its beat), by teleporters with levers and drops off its floors' ends
static bool RaidReaches(const NavGraph& nav, const World& world, s32 line, const Entity& keeper)
{
    std::vector<s32> seen{line};
    const s32 ky = keeper.mLive ? keeper.mLiveY : keeper.mY2;
    for (std::size_t q = 0; q < seen.size() && q < 12; q++)
    {
        const s32 at = seen[q];
        s32 x1 = 1 << 30;
        s32 x2 = -(1 << 30);
        s32 y = 0;
        bool half = false;
        for (const NavNode& n : nav.Nodes())
        {
            if (n.mLine == at)
            {
                x1 = std::min(x1, n.mX);
                x2 = std::max(x2, n.mX);
                y = n.mY;
                half = n.mHalf;
            }
        }
        if (x1 > x2)
        {
            continue;
        }
        if (half && !keeper.mHalf && std::abs(ky - y) < 120 && keeper.mBeatMax >= x1 - 25 && keeper.mBeatMin <= x2 + 25)
        {
            return true;
        }
        const auto push = [&seen](s32 l)
        {
            if (l >= 0 && std::find(seen.begin(), seen.end(), l) == seen.end())
            {
                seen.push_back(l);
            }
        };
        for (const Entity& t : world.mEntities)
        {
            if (t.mKind != EntityKind::eTeleporter || t.mHalf != half || std::abs(t.mY2 - y) > 30 || t.CentreX() < x1 - 15 || t.CentreX() > x2 + 15 || t.mSwitch <= 1)
            {
                continue;
            }
            bool lever = false;
            for (const Entity& l : world.mEntities)
            {
                lever = lever || (l.mKind == EntityKind::eLever && l.mSwitch == t.mSwitch && l.mHalf == t.mHalf && std::abs(l.mY2 - t.mY2) <= 30);
            }
            for (const Entity& d : lever ? world.mEntities : NoneOf<Entity>())
            {
                if (d.mKind == EntityKind::eTeleporter && &d != &t && d.mCamera == t.mInputs[0] && d.mInputs[1] == t.mInputs[2])
                {
                    const s32 node = nav.NodeAt(d.CentreX(), d.mY2, d.mHalf, 30);
                    push(node < 0 ? -1 : nav.Nodes()[node].mLine);
                }
            }
        }
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind == EdgeKind::eFall && !e.mHung && e.mWell < 0 && from.mLine == at && to.mHalf == from.mHalf && to.mY > from.mY + 30)
            {
                push(to.mLine);
            }
        }
    }
    return false;
}

// ... and the cell to chant from for it: on a screen with no orb, where every awake Slig there gets round to it, off their
// floors (at the other scale, the chant takes one of them all the same: Abe::FindObjectToPossess). -1: none.
s32 RaidCell(const NavGraph& nav, const World& world, const std::vector<s32>& regions, const Entity& keeper)
{
    const s32 kcam = nav.CameraOf(keeper.mLive ? keeper.mLiveX : keeper.CentreX(), (keeper.mLive ? keeper.mLiveY : keeper.mY2) - 5);
    std::map<s32, std::vector<const Entity*>> byCam;
    for (const Entity& s : world.mEntities)
    {
        if (s.mKind != EntityKind::eSlig || s.mGone || s.mState == 1 || s.mSwitch > 1 || s.mId == keeper.mId)
        {
            continue;
        }
        const s32 sx = s.mLive ? s.mLiveX : s.CentreX();
        const s32 sy = s.mLive ? s.mLiveY : s.mY2;
        byCam[nav.CameraOf(sx, sy - 5)].push_back(&s);
    }
    for (const auto& cam : byCam)
    {
        if (cam.first == kcam)
        {
            continue;
        }
        bool orb = false;
        for (const Entity& o : world.mEntities)
        {
            orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam.first);
        }
        bool all = !orb && world.mGlukkons.empty();
        bool scaleOf[2] = {false, false};
        for (const Entity* s : all ? cam.second : std::vector<const Entity*>())
        {
            const s32 sx = s->mLive ? s->mLiveX : s->CentreX();
            const s32 sy = s->mLive ? s->mLiveY : s->mY2;
            const s32 node = nav.NodeAt(sx, sy, s->mHalf, 30);
            all = all && node >= 0 && RaidReaches(nav, world, nav.Nodes()[node].mLine, keeper);
            scaleOf[s->mHalf ? 1 : 0] = true;
        }
        if (!all)
        {
            continue;
        }
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (nav.CameraOf(c.mX, c.mY - 5) != cam.first || c.mRide || c.mHazard || c.mLow || nav.AtScreenEdge(static_cast<s32>(n)) || regions[n] < 0)
            {
                continue;
            }
            // (none of his scale there, so that it is one of them the chant takes; or off their floors)
            bool clear = !scaleOf[c.mHalf ? 1 : 0];
            if (!clear)
            {
                clear = true;
                for (const Entity* s : cam.second)
                {
                    clear = clear && !(s->mHalf == c.mHalf && std::abs((s->mLive ? s->mLiveY : s->mY2) - c.mY) <= 45);
                }
            }
            if (clear)
            {
                return static_cast<s32>(n);
            }
        }
    }
    return -1;
}

// AO: the screens of security claws whose alarm lets out Sligs (spawners on the alarm's switch): a shot there sets it off
std::set<s32> AlarmCams(const NavGraph& nav, const World& world)
{
    std::set<s32> cams;
    for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        const relive::Path_TLV* pClaw = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
        if (world.mEntities[k].mGone || !pClaw || pClaw->mTlvType != ReliveTypes::eSecurityClaw)
        {
            continue;
        }
        const s32 alarm = static_cast<const relive::Path_SecurityClaw*>(pClaw)->mAlarmSwitchId;
        for (const Entity& made : alarm > 1 ? world.mEntities : NoneOf<Entity>())
        {
            if (made.mKind == EntityKind::eSlig && !made.mGone && made.mSwitch == alarm)
            {
                cams.insert(nav.CameraOf(world.mEntities[k].mX1, world.mEntities[k].mY1));
            }
        }
    }
    return cams;
}

// AO: Domain.hpp. (Zulag 3's path 9: "On the next screen you can do anything BUT kill this Slig. A team of Commando Sligs
// is hiding in the ceiling"; Slig#3002 of 1503 under the claw of 1348, shoot_possessed_sligs off, so the Slig taken over
// for the voice lock two screens on walks by it: shot, the claw's alarm (SecurityClaw::VUpdate, kEventShooting) let the
// three out and they had it.)
// AO: Domain.hpp
bool Domain::OnAlarmCam(const NavGraph& nav, const World& world, s32 x, s32 y)
{
    return !nav.Input().mIsAe && AlarmCams(nav, world).count(nav.CameraOf(x, y - 5)) != 0;
}

// AO: Domain.hpp. (Rupture Farms return's path 4: the Slig of 2638 shot at him as he ran past it off the end at 2463, the
// claw of 2502 let out the alarm of 41, and back onto that screen from 3337 within its 180 frames the three spawners of
// 41 made their Sligs as he came, one behind him at 2688, and he was shot at 2549 each time.)
s32 Domain::AlarmLetsOut(const NavGraph& nav, const World& world, s32 cam, s32* frames)
{
    for (std::size_t k = 0; !nav.Input().mIsAe && k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        const relive::Path_TLV* pClaw = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
        if (world.mEntities[k].mGone || !pClaw || pClaw->mTlvType != ReliveTypes::eSecurityClaw)
        {
            continue;
        }
        const s32 alarm = static_cast<const relive::Path_SecurityClaw*>(pClaw)->mAlarmSwitchId;
        if (alarm <= 1 || world.Switch(alarm) == 0)
        {
            continue;
        }
        for (const Entity& made : world.mEntities)
        {
            if (made.mKind == EntityKind::eSlig && !made.mGone && made.mSwitch == alarm && nav.CameraOf(made.CentreX(), made.mY2 - 5) == cam)
            {
                if (frames)
                {
                    *frames = 30 + static_cast<const relive::Path_SecurityClaw*>(pClaw)->mAlarmDuration;
                }
                return alarm;
            }
        }
    }
    return 0;
}

// AO: Domain.hpp. (Rupture Farms return's path 4: the bell of 40 is pulled from its right, at 490, where the Slig lands.)
s32 Domain::SpawnLandsOn(const NavGraph& nav, const Entity& lever, const Entity& slig, s32* side, s32* aside)
{
    if (nav.Input().mIsAe || slig.mKind != EntityKind::eSlig || slig.mInputs[0] != 1)
    {
        return -1;
    }
    for (s32 s = 1; s >= -1; s -= 2)
    {
        const s32 use = UseNode(nav, lever, nullptr, s);
        if (use < 0)
        {
            continue;
        }
        const NavNode& at = nav.Nodes()[use];
        const s32 cell = NavGraph::GridStep(at.mHalf);
        if (std::abs(slig.mX1 - at.mX) > cell / 2 + 1 || slig.mY2 >= at.mY || nav.CameraOf(slig.mX1, slig.mY2) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        const s32 off = nav.NodeAt(at.mX + (slig.mOp == 1 ? cell : -cell), at.mY, at.mHalf, 10);
        if (off < 0 || nav.Nodes()[off].mLine != at.mLine || nav.Nodes()[off].mHazard)
        {
            continue;
        }
        if (side)
        {
            *side = at.mX > lever.CentreX() ? 1 : -1;
        }
        if (aside)
        {
            *aside = off;
        }
        return use;
    }
    return -1;
}

// AO: Domain.hpp. The Rupture Farms return's path 7: the lever of 74 sends the lift down with Slig#9008 on it, which walks
// the floor of 1274 off to the right. Chanted at from the lever's floor it walked off the screen as the chant took (lost, and
// back on every load of its screen while 74 is on). The guide: "flip the lever to lower the elevator. OOPS! A Slig is on that
// elevator! Run back to the right and jump to the ledge where you can chant and possess the Slig": from the ledge of 1464,1173
// it was his as it walked by under him, and burst (measured, p7b/m2/c.txt).
s32 Domain::SpawnWalkOffCell(const NavGraph& nav, const World& world, const Entity& lever, const Entity& slig, s32* side)
{
    if (nav.Input().mIsAe || slig.mKind != EntityKind::eSlig || slig.mInputs[0] == 1 || slig.mState == 1)
    {
        return -1;
    }
    const std::vector<NavNode>& nodes = nav.Nodes();
    const s32 cam = nav.CameraOf(slig.CentreX(), slig.mY2 - 5);
    const s32 cell = NavGraph::GridStep(slig.mHalf);
    s32 land = -1;
    for (std::size_t n = 0; n < nodes.size(); n++)
    {
        if (nodes[n].mHalf == slig.mHalf && std::abs(nodes[n].mX - slig.CentreX()) <= cell && nodes[n].mY > slig.mY2 && (land < 0 || nodes[n].mY < nodes[land].mY))
        {
            land = static_cast<s32>(n);
        }
    }
    if (land < 0 || nav.CameraOf(nodes[land].mX, nodes[land].mY - 5) != cam)
    {
        return -1;
    }
    const NavGraph::EdgeCost sligWays = SligWays(nav, world, false);
    const NavGraph::EdgeCost abeWays = [](const NavEdge& e) -> s32 { return e.mCost; };
    s32 best = -1;
    s32 bestCost = 0;
    s32 bestSide = 0;
    std::vector<s32> way;
    for (std::size_t c = 0; c < nodes.size(); c++)
    {
        const NavNode& at = nodes[c];
        const s32 atCam = nav.CameraOf(at.mX, at.mY - 5);
        if (at.mHalf != slig.mHalf || atCam == cam || at.mRide || at.mHazard || nav.AtScreenEdge(static_cast<s32>(c)))
        {
            continue;
        }
        bool watched = false;
        for (const Entity& e : world.mEntities)
        {
            watched = watched || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == atCam) ||
                      (e.mKind == EntityKind::eSlig && e.mId != slig.mId && !e.mGone && e.mSwitch <= 1 && e.mState != 1 &&
                       nav.CameraOf(e.mLive ? e.mLiveX : e.CentreX(), (e.mLive ? e.mLiveY : e.mY2) - 5) == atCam);
        }
        if (watched)
        {
            continue;
        }
        // (over a cell of a floor at the height it lands at, that it walks to)
        s32 under = -1;
        for (std::size_t u = 0; u < nodes.size() && under < 0; u++)
        {
            const NavNode& b = nodes[u];
            if (b.mHalf == at.mHalf && std::abs(b.mY - nodes[land].mY) <= 10 && b.mY - at.mY >= 60 && b.mY - at.mY <= 150 && std::abs(b.mX - at.mX) <= 4 * cell &&
                nav.CameraOf(b.mX, b.mY - 5) == atCam)
            {
                under = static_cast<s32>(u);
            }
        }
        if (under < 0 || !nav.FindPath(land, under, sligWays, way) || nav.FindPath(land, static_cast<s32>(c), sligWays, way))
        {
            continue;
        }
        for (s32 s = 1; s >= -1; s -= 2)
        {
            const s32 use = UseNode(nav, lever, nullptr, s);
            s32 cost = 0;
            if (use < 0 || !nav.FindPath(use, static_cast<s32>(c), abeWays, way, &cost))
            {
                continue;
            }
            if (best < 0 || cost < bestCost)
            {
                best = static_cast<s32>(c);
                bestCost = cost;
                bestSide = nodes[use].mX > lever.CentreX() ? 1 : -1;
            }
        }
    }
    if (best >= 0 && side)
    {
        *side = bestSide;
    }
    return best;
}

// AO: a lever that has a spawner over where he pulls it let out a Slig that comes down onto him already shooting the way the
// spawner faces (Slig::Brain_StartChasing): a cell the other way from under it first, then the chant. Its volley goes past
// him, and when it sees him after it waits its own delay before it shoots, by which time it is his. Walked to another Slig
// it can shoot and made to (ClearSligTask's ambush), as SligBursts' take-overs. The Rupture Farms return's path 4, the
// bell of 40: "As soon as you ring the bell ... a Slig appears ... chant to possess him then go right and kill both the
// Sligs in this room". (From the ledge he hangs from at 365 he was shot before he was up; from behind it, chanting at
// once, it was his at frame 123 after the pull, the Slig turned to him at 96 and waiting its 90.)
s32 Domain::ZoneTriggerCell(const NavGraph& nav, const std::vector<s32>& regions, const NavFeature& f)
{
    s32 hazard = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& node = nav.Nodes()[n];
        if ((f.mAnyScale || f.mHalf == node.mHalf) && node.mX >= f.mX1 && node.mX <= f.mX2 && node.mY - 5 >= f.mY1 && node.mY - 5 <= f.mY2 && n < regions.size() && regions[n] >= 0)
        {
            if (!node.mHazard)
            {
                return static_cast<s32>(n);
            }
            hazard = hazard < 0 ? static_cast<s32>(n) : hazard;
        }
    }
    return hazard;
}

void Domain::GiveChaseKillsTheirFloors(const World& world, bool isAe, std::vector<Goap::Action>& actions)
{
    if (isAe)
    {
        return;
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mSwitch <= 1 || e.mInputs[0] != 1 || e.mGone)
        {
            continue;
        }
        const Goap::Fact dead{Key::Mud(e.mId), 2};
        for (Goap::Action& a : actions)
        {
            if (std::find(a.mEffects.begin(), a.mEffects.end(), dead) == a.mEffects.end())
            {
                continue;
            }
            for (const Goap::Fact& f : {Goap::Fact{Key::Switch(World::ChaseSpawnSwitch(e.mId)), 1}, Goap::Fact{Key::Switch(World::ChaseZoneSwitch(e.mId)), 1}})
            {
                if (std::find(a.mEffects.begin(), a.mEffects.end(), f) == a.mEffects.end())
                {
                    a.mEffects.push_back(f);
                }
            }
        }
    }
}

// The kennel switches (World::KennelSwitch) of the zones the way from the Mudokon to its portal's cell goes through, on foot and
// down: what the rescue needs done before it
std::vector<Goap::Fact> Domain::LeadWayShooters(const NavGraph& nav, const World& world, const Entity& mud, const Entity& portal)
{
    std::vector<Goap::Fact> needs;
    const s32 from = nav.NodeAt(mud.mLive ? mud.mLiveX : mud.CentreX(), mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf, 30);
    const s32 to = UseNode(nav, portal, nullptr);
    if (from < 0 || to < 0 || from == to)
    {
        return needs;
    }
    std::vector<s32> way;
    const auto walks = [&nav](const NavEdge& e) -> s32
    {
        const bool on = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eHop;
        return on && !nav.Nodes()[e.mFrom].mRide && !nav.Nodes()[e.mTo].mRide ? e.mCost : -1;
    };
    if (!nav.FindPath(from, to, walks, way))
    {
        return needs;
    }
    // (and the ones of the map whose screen is not loaded now: where and how it starts them)
    std::vector<SligAt> all = world.mSligs;
    for (const Entity& ent : world.mEntities)
    {
        if (ent.mKind != EntityKind::eSlig || ent.mGone || ent.mLive || ent.mSwitch > 1 || ent.mState == 1 || ent.mInputs[7] != 1 || ent.mBeatMax <= ent.mBeatMin)
        {
            continue;
        }
        bool known = false;
        for (const SligAt& live : world.mSligs)
        {
            known = known || live.mId == ent.mId;
        }
        if (!known)
        {
            SligAt at;
            at.mX = ent.CentreX();
            at.mY = ent.mY2;
            at.mHalf = ent.mHalf;
            at.mFacingLeft = ent.mOp == 1;
            at.mSeen = false;
            at.mId = ent.mId;
            at.mZShoot = true;
            at.mBeatMin = ent.mBeatMin;
            at.mBeatMax = ent.mBeatMax;
            all.push_back(at);
        }
    }
    for (const SligAt& slig : all)
    {
        if (!slig.mZShoot || slig.mPossessed || slig.mAsleep || slig.mSelfCover || slig.mId == 0)
        {
            continue;
        }
        if (!ZCrossing::LeadEverFits(nav, way, slig))
        {
            needs.push_back({Key::Mud(slig.mId), 2});
        }
    }
    return needs;
}

// Whether a Slig walked off the end of its floor where a hoist goes down comes down on the floor the hoist lands on: it goes on
// the way it walked as it falls, some 50 over a drop of 380, so that floor has to go on two cells that way under it, or a wall
// a cell or two out has to stop it. (The Stock Yards' path 2: off 5649,317 by the pillar of 5624. Scrabania's path 1: off
// 3487,317 it came down at 3538, past the end of the floor of 3387..3487,696, and was gone down the pit: "Take over Slig#3003
// ... and shoot Slig#2005 with it" done with #2005 alive, and the hoist down onto its beat the only way out, a23.)
std::vector<u32> Domain::ChasersOver(const NavGraph& nav, const World& world, s32 node)
{
    std::vector<u32> out;
    if (node < 0 || node >= static_cast<s32>(nav.Nodes().size()))
    {
        return out;
    }
    const s32 line = nav.Nodes()[static_cast<std::size_t>(node)].mLine;
    for (const Entity& slig : world.mEntities)
    {
        SwapSpot spot;
        if (slig.mKind != EntityKind::eSlig || slig.mGone || !SwapSpotOf(nav, world, slig, spot) || std::find(spot.mDrops.begin(), spot.mDrops.end(), line) == spot.mDrops.end())
        {
            continue;
        }
        // (still up on its ledge: one seen down already is on that floor, and whatever is done there has it to deal with as
        // any Slig of the floor)
        bool down = false;
        for (const SligAt& at : world.mSligs)
        {
            down = down || (at.mId == slig.mId && at.mY > nav.Nodes()[static_cast<std::size_t>(spot.mTop)].mY + 40);
        }
        if (!down)
        {
            out.push_back(slig.mId);
        }
    }
    return out;
}

bool Domain::SwapSpotOf(const NavGraph& nav, const World& world, const Entity& slig, SwapSpot& spot)
{
    spot = SwapSpot{};
    // (one awake that comes after him, on a ledge it walks no set beat on: left to itself it walks off the ledge's end)
    if (nav.Input().mIsAe || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf || slig.mInputs[1] == 0 || slig.mInputs[6] != 0 ||
        slig.mBeatMax > slig.mBeatMin)
    {
        return false;
    }
    const s32 home = nav.NodeAt(slig.CentreX(), slig.mY2, false, 30);
    if (home < 0)
    {
        return false;
    }
    const s32 cell = NavGraph::GridStep(false);
    const s32 line = nav.Nodes()[static_cast<std::size_t>(home)].mLine;
    const s32 homeX = nav.Nodes()[static_cast<std::size_t>(home)].mX;
    const NavGraph::EdgeCost ways = SligWays(nav, world, false);
    // (the floors it may come down on: the first one under each end of its ledge's line, up to three cells out, as far as a run
    // takes it. Cells or none: a floor's end in a screen's void has no cells, and it lands there all the same.)
    const std::vector<NavLine>& lines = nav.Input().mLines;
    const NavLine& ledge = lines[static_cast<std::size_t>(line)];
    const s32 ledgeY = nav.Nodes()[static_cast<std::size_t>(home)].mY;
    for (const s32 dir : {-1, 1})
    {
        const s32 endX = dir < 0 ? std::min(ledge.mX1, ledge.mX2) : std::max(ledge.mX1, ledge.mX2);
        for (s32 k = 0; k <= 3; k++)
        {
            const s32 x = endX + dir * k * cell;
            s32 under = -1;
            for (std::size_t i = 0; i < lines.size(); i++)
            {
                const NavLine& l = lines[i];
                const s32 y = std::min(l.mY1, l.mY2);
                if ((l.mType == 0 || l.mType == 32) && static_cast<s32>(i) != line && x >= std::min(l.mX1, l.mX2) && x <= std::max(l.mX1, l.mX2) && std::abs(l.mY1 - l.mY2) <= 20 && y >= ledgeY + 40 &&
                    (under < 0 || y < std::min(lines[static_cast<std::size_t>(under)].mY1, lines[static_cast<std::size_t>(under)].mY2)))
                {
                    under = static_cast<s32>(i);
                }
            }
            if (under >= 0 && std::find(spot.mDrops.begin(), spot.mDrops.end(), under) == spot.mDrops.end())
            {
                spot.mDrops.push_back(under);
            }
        }
    }
    for (const s32 dir : {-1, 1})
    {
        // (the last cell of its ledge that way, nothing between it and that end)
        s32 end = home;
        for (;;)
        {
            const NavNode& at = nav.Nodes()[static_cast<std::size_t>(end)];
            const s32 next = nav.NodeAt(at.mX + dir * cell, at.mY, false, 8);
            if (next < 0 || nav.Nodes()[static_cast<std::size_t>(next)].mLine != line || nav.Nodes()[static_cast<std::size_t>(next)].mHazard)
            {
                break;
            }
            end = next;
        }
        const NavNode& top = nav.Nodes()[static_cast<std::size_t>(end)];
        if (NavGraph::FloorEndsBy(nav, end) != dir || top.mHazard || top.mLow || WallBetween(nav, homeX, top.mX + dir * (2 * cell + 1), top.mY, false))
        {
            continue;
        }
        // (where it comes down, walked off that end: two cells out, SligLandsOffLedgeEnd, on the first floor under there, on the
        // ledge's own screen: it stays to be taken over)
        s32 land = -1;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (!c.mHalf && !c.mRide && std::abs(c.mX - (top.mX + dir * 2 * cell)) <= cell / 2 && c.mY >= top.mY + 60 && (land < 0 || c.mY < nav.Nodes()[static_cast<std::size_t>(land)].mY))
            {
                land = static_cast<s32>(n);
            }
        }
        if (land < 0 || nav.Nodes()[static_cast<std::size_t>(land)].mHazard || nav.CameraOf(nav.Nodes()[static_cast<std::size_t>(land)].mX, nav.Nodes()[static_cast<std::size_t>(land)].mY - 5) != nav.CameraOf(top.mX, top.mY - 5))
        {
            continue;
        }
        if (spot.mEdge >= 0)
        {
            continue;
        }
        // (and from there no way of its own leads back up onto the ledge)
        std::vector<s32> way;
        if (nav.FindPath(land, [&nav, line](s32 x)
                         { return nav.Nodes()[static_cast<std::size_t>(x)].mLine == line; },
                         ways, way))
        {
            continue;
        }
        // (the running jump that catches a hoist under that end, from outside it: he hangs from the ledge's last cell. The one
        // with a full run before its take-off, else the longest there is.)
        s32 best = -1;
        s32 bestOff = 0;
        for (std::size_t i = 0; i < nav.Edges().size(); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            if (e.mKind != EdgeKind::eRunJump || e.mTo != end || e.mLeft != (dir > 0) || e.mFeature < 0 || nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)].mKind != FeatureKind::eHoist || e.mX2 != 0)
            {
                continue;
            }
            const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
            const s32 run = (e.mX - from.mX) * -dir;
            if (from.mHalf || from.mRide || from.mHazard || run < cell)
            {
                continue;
            }
            const s32 off = std::abs(run - 3 * cell);
            if (best < 0 || off < bestOff)
            {
                best = static_cast<s32>(i);
                bestOff = off;
            }
        }
        if (best < 0)
        {
            continue;
        }
        spot.mTop = end;
        spot.mLand = land;
        spot.mEdge = best;
    }
    return spot.mEdge >= 0;
}

s32 Domain::SligUseNode(const NavGraph& nav, const World& world, const Entity& lever, s32 from, s32 openSwitch, bool liveLifts, bool* faceLeft)
{
    // (either side of it that it can get to: ClearSligTask pulls it from wherever in its box it comes to. The Rupture Farms
    // return's path 11: the lever of 114 by the wall of 2338 is Abe's from the wall's side, the Slig's from the other; walked
    // to the wall's side, it stepped into the wall.)
    // (AO: with kennels either side, first the side away from the one the lever sets going itself, which lets its Slog out
    // first: pulled from there it faces that Slog. See KennelsAround.)
    s32 first = -1;
    s32 mid = 0;
    bool firstLeft = false;
    if (!nav.Input().mIsAe && KennelsAround(world, lever, &mid, &firstLeft))
    {
        first = firstLeft ? 1 : -1;
    }
    for (s32 side = first; side == first || side == -first; side = side == first ? -first : 2 * first)
    {
        bool left = false;
        const s32 cell = UseNode(nav, lever, &left, side);
        std::vector<s32> toCell;
        if (cell >= 0 && (cell == from || nav.FindPath(from, [cell](s32 x)
                                                       { return x == cell; },
                                                       SligWaysPastWalls(nav, world, liveLifts, openSwitch), toCell)))
        {
            if (faceLeft)
            {
                *faceLeft = left;
            }
            return cell;
        }
    }
    return -1;
}

bool Domain::SightBlocked(const NavInput& in, bool half, s32 x1, s32 y1, s32 x2, s32 y2, bool flying)
{
    const auto side = [](s64 ax, s64 ay, s64 bx, s64 by, s64 px, s64 py)
    {
        const s64 v = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
        return v > 0 ? 1 : v < 0 ? -1 : 0;
    };
    for (const NavLine& line : in.mLines)
    {
        // (floors, ceilings and walls: 0 to 3 at full scale, 4 to 7 at half)
        if ((line.mType < (half ? 4 : 0) || line.mType > (half ? 7 : 3)) && !(flying && line.mType == 17))
        {
            continue;
        }
        const s32 a = side(x1, y1, x2, y2, line.mX1, line.mY1);
        const s32 b = side(x1, y1, x2, y2, line.mX2, line.mY2);
        const s32 c = side(line.mX1, line.mY1, line.mX2, line.mY2, x1, y1);
        const s32 e = side(line.mX1, line.mY1, line.mX2, line.mY2, x2, y2);
        if (a * b < 0 && c * e < 0)
        {
            return true;
        }
    }
    return false;
}

std::vector<s32> Domain::SligsSeenOnTheFloorOf(const NavGraph& nav, const World& world, const Entity& lever)
{
    std::vector<s32> xs;
    const s32 cell = NavGraph::GridStep(lever.mHalf);
    const s32 leverX = lever.CentreX();
    const s32 cam = nav.CameraOf(leverX, lever.mY2 - 5);
    for (const SligAt& slig : world.mSligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mSeen && slig.mHalf == lever.mHalf && std::abs(slig.mY - lever.mY2) <= 30 && nav.CameraOf(slig.mX, lever.mY2 - 5) == cam)
        {
            xs.push_back(std::abs(slig.mX - leverX) < cell ? leverX + (slig.mFacingLeft ? -cell : cell) : slig.mX);
        }
    }
    return xs;
}

bool Domain::SligWalksOnScreenOf(const NavGraph& nav, const Entity& slig, s32 x, s32 y)
{
    const s32 cam = nav.CameraOf(x, y - 5);
    if (nav.CameraOf(slig.CentreX(), slig.mY2 - 5) == cam)
    {
        return true;
    }
    if (slig.mBeatMax <= slig.mBeatMin)
    {
        return false;
    }
    for (s32 bx = slig.mBeatMin; bx <= slig.mBeatMax + 374; bx += 375)
    {
        if (nav.CameraOf(std::min(bx, slig.mBeatMax), slig.mY2 - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

bool Domain::SpawnerOut(const NavInput& in, const World& world, std::size_t i)
{
    if (in.mIsAe || i >= world.mEntities.size() || i >= world.mTlvs.size())
    {
        return false;
    }
    const Entity& s = world.mEntities[i];
    const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
    return s.mKind == EntityKind::eSlig && !s.mGone && s.mSwitch > 1 && pTlv && pTlv->mTlvType == ReliveTypes::eSligSpawner && world.Switch(s.mSwitch) != 0;
}

bool Domain::ZoneLetsOut(const NavInput& in, const World& world, std::size_t i)
{
    if (in.mIsAe || !in.mSaves || i >= world.mEntities.size() || i >= world.mTlvs.size())
    {
        return false;
    }
    const Entity& s = world.mEntities[i];
    const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
    // (not one that comes out chasing: those run to him wherever he is, MarkSpawnTraps and the chasers' own ways)
    if (s.mKind != EntityKind::eSlig || s.mGone || s.mSwitch <= 1 || s.mInputs[0] == 1 || s.mState == 1 || !pTlv || pTlv->mTlvType != ReliveTypes::eSligSpawner || world.Switch(s.mSwitch) != 0)
    {
        return false;
    }
    return ZoneSetsSpawner(in, s);
}

s32 Domain::SpawnZoneWalk(const NavGraph& nav, const World& world, s32 from, const NavFeature& zone)
{
    if (nav.Input().mIsAe || from < 0 || zone.mKind != FeatureKind::eSwitchZone || zone.mA != 0 || zone.mSwitch <= 1 || world.Switch(zone.mSwitch) != 0)
    {
        return -1;
    }
    bool letsOut = false;
    for (std::size_t i = 0; i < world.mEntities.size() && !letsOut; i++)
    {
        letsOut = world.mEntities[i].mSwitch == zone.mSwitch && ZoneLetsOut(nav.Input(), world, i);
    }
    const bool fromHalf = nav.Nodes()[static_cast<std::size_t>(from)].mHalf;
    if (!letsOut || (!zone.mAnyScale && zone.mHalf != fromHalf))
    {
        return -1;
    }
    const auto in = [&nav, &zone, fromHalf](s32 n)
    {
        const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
        return c.mHalf == fromHalf && !c.mRide && c.mX >= zone.mX1 && c.mX <= zone.mX2 && c.mY - 5 >= zone.mY1 && c.mY - 5 <= zone.mY2;
    };
    if (in(from))
    {
        return from;
    }
    std::vector<s32> way;
    if (!nav.FindPath(from, in, SligWays(nav, world, false), way) || way.empty())
    {
        return -1;
    }
    return nav.Edges()[static_cast<std::size_t>(way.back())].mTo;
}

s32 Domain::SpawnerFloorY(const NavInput& in, const Entity& spawner)
{
    // (made at the top left of its TLV, AO Slig::Slig, and it falls from there)
    const s32 floorType = spawner.mHalf ? 4 : 0;
    s32 best = -1;
    for (const NavLine& line : in.mLines)
    {
        if (line.mType == floorType && line.mY1 == line.mY2 && std::min(line.mX1, line.mX2) <= spawner.CentreX() && std::max(line.mX1, line.mX2) >= spawner.CentreX() &&
            line.mY1 >= spawner.mY1 + 5 && (line.mY1 - 5) / in.mCamH == spawner.mY1 / in.mCamH && (best < 0 || line.mY1 < best))
        {
            best = line.mY1;
        }
    }
    return best;
}

std::vector<u32> Domain::SpawnedSligsLevel(const NavGraph& nav, const World& world, const NavNode& at, bool seenToo)
{
    std::vector<u32> out;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        const Entity& spawner = world.mEntities[k];
        // (or one not out yet whose switch a zone sets that the cell is in: standing there lets it out onto that floor. The Rupture
        // Farms return's path 15: the chant for #18022 from 5685,1175, in the zone of 60 that lets out the four over it, "Four other
        // Sligs fall from the sky and kill you"; planned first, he died there over a hundred times, and #13011 and #14006, the
        // guide's first two, were never gone for.)
        bool zoned = false;
        const relive::Path_TLV* pTlv = k < world.mTlvs.size() ? static_cast<const relive::Path_TLV*>(world.mTlvs[k]) : nullptr;
        if (!nav.Input().mIsAe && spawner.mKind == EntityKind::eSlig && !spawner.mGone && spawner.mSwitch > 1 && world.Switch(spawner.mSwitch) == 0 && pTlv &&
            pTlv->mTlvType == ReliveTypes::eSligSpawner)
        {
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                zoned = zoned || (f.mKind == FeatureKind::eSwitchZone && f.mA == 0 && f.mSwitch == spawner.mSwitch && (f.mAnyScale || f.mHalf == at.mHalf) && at.mX >= f.mX1 &&
                                  at.mX <= f.mX2 && at.mY - 5 >= f.mY1 && at.mY - 5 <= f.mY2);
            }
        }
        // (seenToo: or out and seen, one that walks no chase: it stays on that floor, GrenadeTarget::mStays)
        const bool seen = seenToo && spawner.mLive && spawner.mInputs[0] != 1;
        const s32 dropY = (SpawnerOut(nav.Input(), world, k) && (!spawner.mLive || seen)) || zoned ? SpawnerFloorY(nav.Input(), spawner) : -1;
        if (dropY >= 0 && spawner.mHalf == at.mHalf && spawner.mState != 1 && std::abs(dropY - at.mY) <= 40 && nav.CameraOf(spawner.CentreX(), dropY - 5) == nav.CameraOf(at.mX, at.mY - 5))
        {
            out.push_back(spawner.mId);
        }
    }
    return out;
}

bool Domain::WokenByPortal(const NavInput& in, const World& world, const Entity& slig, const Entity* only)
{
    if (in.mIsAe || !in.mSaves || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState != 1 || in.mCamW <= 0 || in.mCamH <= 0)
    {
        return false;
    }
    for (const SligAt& s : world.mSligs)
    {
        if (s.mSeen && s.mId == slig.mId && !s.mAsleep)
        {
            return false;
        }
    }
    const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
    const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
    for (const Entity& p : world.mEntities)
    {
        if ((!only || &p == only || p.mId == only->mId) && p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && !p.mGone && p.mHalf == slig.mHalf && std::abs(p.mY2 - sy) <= 150 &&
            p.CentreX() / in.mCamW == sx / in.mCamW && (p.mY2 - 5) / in.mCamH == (sy - 5) / in.mCamH)
        {
            return true;
        }
    }
    return false;
}

// AO: an enemy stopper between a Slig at sligX and a cell (x, y) on its floor that stops it coming that way, the cell as far
// in as the stopper's edge and 25 off it: the Slig turns at it (Slig::HandleEnemyStopper, which holds only the way it faces)
bool Domain::StopperKeepsOff(const World& world, s32 sligX, s32 x, s32 y, bool half)
{
    const s32 scale = half ? 2 : 1;
    for (const std::array<s32, 5>& s : world.mEnemyStoppers)
    {
        if (world.Switch(s[4]) != 0 || std::abs(s[2] - y) * scale > 30)
        {
            continue;
        }
        if ((s[3] == 0 || s[3] == 2) && sligX > s[1] && x <= s[1] - 25)
        {
            return true;
        }
        if ((s[3] == 1 || s[3] == 2) && sligX < s[0] && x >= s[0] + 25)
        {
            return true;
        }
    }
    return false;
}

bool Domain::AoPairShotCrossesMud(const World& world, const Entity& a, const Entity& b)
{
    const auto span = [](const Entity& e, s32& lo, s32& hi)
    {
        const s32 x = e.mLive ? e.mLiveX : e.CentreX();
        lo = std::min(lo, e.mBeatMax > e.mBeatMin ? std::min(e.mBeatMin, x) : x);
        hi = std::max(hi, e.mBeatMax > e.mBeatMin ? std::max(e.mBeatMax, x) : x);
    };
    s32 lo = 1 << 30;
    s32 hi = -(1 << 30);
    span(a, lo, hi);
    span(b, lo, hi);
    const s32 ay = a.mLive ? a.mLiveY : a.mY2;
    const s32 by = b.mLive ? b.mLiveY : b.mY2;
    for (const Entity& mud : world.mEntities)
    {
        const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
        const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
        if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mHalf == a.mHalf && std::abs(my - ay) <= 45 && std::abs(my - by) <= 45 && mx >= lo && mx <= hi)
        {
            return true;
        }
    }
    return false;
}

// AO: a floor a Slig that is awake walks, near the cell: up onto it from a Slog, it shoots him, and off it again he is back
// down with the Slog. By what is seen and by the map (it is a screen or two off when he sets off, and seen only as he comes
// onto it; 150 past the ends of its beat). The Stock Yards' way back, path 3: the Slig of 2588 on the ledge of 2513..2663,697
// over the tunnel, which is the way on: "roll through the tunnel below the Slig". (Its beat ends at 3425: the ledge of 3587
// past the gap, up out of the Slog's reach, is gone on from at once: "Run to the right before the Slig arrives".)
bool AoSligFloor(const NavGraph& nav, const World& world, const NavNode& node)
{
    if (nav.Input().mIsAe)
    {
        return false;
    }
    for (const SligAt& slig : world.mSligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && std::abs(slig.mY - node.mY) <= 30 && std::abs(slig.mX - node.mX) < 400)
        {
            return true;
        }
    }
    for (const Entity& slig : world.mEntities)
    {
        const s32 lo = slig.mBeatMax > slig.mBeatMin ? slig.mBeatMin : slig.CentreX();
        const s32 hi = slig.mBeatMax > slig.mBeatMin ? slig.mBeatMax : slig.CentreX();
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState != 1 && slig.mSwitch <= 1 && slig.mHalf == node.mHalf && std::abs(slig.mY2 - node.mY) <= 30 && node.mX >= lo - 150 &&
            node.mX <= hi + 150)
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
