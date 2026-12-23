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
#include "../../Planner/DomainHelpers.hpp"

namespace BotAe {

bool Domain::ScrabReaches(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, bool charged, std::vector<Goap::Fact>* keep, std::vector<Goap::Fact>* shut, bool* canShut, bool still)
{
    if (canShut)
    {
        *canShut = true;
    }
    if (world.mInvisible || (charged && (world.mInvisCharge || world.mInvisComing)))
    {
        return false;
    }
    const s32 scale = half ? 2 : 1;
    bool reaches = false;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eScrab || e.mGone || e.mHalf != half || world.mScrabsKilled.count(e.mId))
        {
            continue;
        }
        // (the floor it is on now: one lured off a ledge is on the floor below the one the map put it on)
        const ScrabAt* own = world.ScrabOf(e.mId);
        if (std::abs((own ? own->mY : e.mY2) - y) * scale > 30)
        {
            continue;
        }
        // (nor one fighting another meanwhile, LooseScrabs)
        if (own && own->mFighting)
        {
            continue;
        }
        const auto parked = world.mScrabParked.find(e.mId);
        // One that waits before it strikes is run from, like a Slig that waits before it shoots (the Mudanchee
        // vault's path 3: "run right ahead of the Scrab and jump up"). Not one that was left shut in: where it
        // is there is nowhere to run to.
        if (e.mInputs[0] >= 30 && parked == world.mScrabParked.end() && !still)
        {
            continue;
        }
        // Where it is: where it was left, else where it is seen, else where the map puts it
        s32 sx = e.CentreX();
        bool possessed = false;
        if (parked != world.mScrabParked.end())
        {
            sx = parked->second;
        }
        else if (own)
        {
            sx = own->mX;
            possessed = own->mPossessed;
        }
        else
        {
            s32 best = 450 / scale;
            for (const ScrabAt& live : world.mScrabs)
            {
                if (live.mHalf == half && std::abs(live.mY - e.mY2) * scale <= 30 && std::abs(live.mX - e.CentreX()) < best)
                {
                    best = std::abs(live.mX - e.CentreX());
                    sx = live.mX;
                    possessed = live.mPossessed;
                }
            }
        }
        // (one left shut in has the whole of its stretch, however long; and so has any for a while there: it walks
        // its floor and comes. Mudanchee vault path 4's Scrab#3002, put at 1313 of the background, 958 off the ghost
        // lock at 1792 by the half scale, was taken to be too far off to come.)
        if (possessed || (std::abs(sx - x) * scale > 700 && parked == world.mScrabParked.end() && !still))
        {
            continue;
        }
        // The gates between, and of the shut and the open ones the nearest to it
        const NavFeature* shutGate = nullptr;
        const NavFeature* openGate = nullptr;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            const s32 gx = (f.mX1 + f.mX2) / 2;
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mHalf != half || std::abs(f.mY2 - y) * scale > 30 || gx <= std::min(sx, x) || gx >= std::max(sx, x))
            {
                continue;
            }
            const NavFeature*& which = world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0) ? shutGate : openGate;
            if (!which || std::abs(gx - sx) < std::abs((which->mX1 + which->mX2) / 2 - sx))
            {
                which = &f;
            }
        }
        // (or a wall: its floor may run on behind one)
        if (WallBetween(nav, sx, x, y, half))
        {
            continue;
        }
        if (shutGate)
        {
            if (keep && shutGate->mSwitch > 1)
            {
                keep->push_back({Key::Switch(shutGate->mSwitch), shutGate->mStartClosed ? 0 : 1});
            }
            continue;
        }
        reaches = true;
        if (!keep && !shut && !canShut)
        {
            return true;
        }
        if (openGate && openGate->mSwitch > 1)
        {
            if (shut)
            {
                shut->push_back({Key::Switch(openGate->mSwitch), openGate->mStartClosed ? 0 : 1});
            }
        }
        else if (canShut)
        {
            *canShut = false;
        }
    }
    return reaches;
}

s32 Domain::ScrabZone(const NavGraph& nav, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    s32 gates = 0;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == n.mHalf && std::abs(f.mY2 - n.mY) * (n.mHalf ? 2 : 1) <= 30 && (f.mX1 + f.mX2) / 2 < n.mX)
        {
            gates++;
        }
    }
    return n.mLine * 16 + gates;
}

// Whether the ways of the graph (any edge but a portal's) from one cell to another keep off the cells a Scrab gets at
// (ScrabReaches): false only when there are such ways and every one is past a Scrab
bool Domain::ClearOfScrabs(const NavGraph& nav, const World& world, s32 from, s32 to)
{
    if (from < 0 || to < 0)
    {
        return false;
    }
    return Walks(nav, world, from, to, true) || !Walks(nav, world, from, to, false);
}

// Whether a way from one cell to another over a Scrab's floor can be run as one timed stint (ScrabWaryTask): both ends are cells
// no Scrab gets at (ledges he is safe on and can wait on), and the graph has a way between them, any edge but a portal's
bool Domain::ScrabStint(const NavGraph& nav, const World& world, s32 from, s32 to)
{
    if (from < 0 || to < 0)
    {
        return false;
    }
    const NavNode& a = nav.Nodes()[static_cast<std::size_t>(from)];
    const NavNode& b = nav.Nodes()[static_cast<std::size_t>(to)];
    return !ScrabReaches(nav, world, a.mX, a.mY, a.mHalf) && !ScrabReaches(nav, world, b.mX, b.mY, b.mHalf) && Walks(nav, world, from, to, false);
}

bool Domain::Walks(const NavGraph& nav, const World& world, s32 from, s32 to, bool offScrabs)
{
    std::vector<char> seen(nav.Nodes().size(), 0);
    std::vector<s32> open{from};
    seen[static_cast<std::size_t>(from)] = 1;
    for (std::size_t k = 0; k < open.size() && k < 1500; k++)
    {
        const s32 at = open[k];
        if (at == to)
        {
            return true;
        }
        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(at)];
        for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount; i++)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(i)];
            if (e.mKind == EdgeKind::ePortal || seen[static_cast<std::size_t>(e.mTo)])
            {
                continue;
            }
            seen[static_cast<std::size_t>(e.mTo)] = 1;
            const NavNode& t = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
            if (!offScrabs || !ScrabReaches(nav, world, t.mX, t.mY, t.mHalf))
            {
                open.push_back(e.mTo);
            }
        }
    }
    return false;
}

bool Domain::SackOverPack(const NavGraph& nav, const World& world, s32 node, bool awake)
{
    if (node < 0)
    {
        return false;
    }
    // Down (falls, hoists down) and along (walks, rolls, hops) from where the sack is had, a screen's worth of cells
    std::vector<char> seen(nav.Nodes().size(), 0);
    std::vector<s32> open{node};
    seen[static_cast<std::size_t>(node)] = 1;
    for (std::size_t k = 0; k < open.size() && k < 120; k++)
    {
        const s32 at = open[k];
        if (at != node && (awake ? PackAwakeLevel(nav, world, at) : PackLevel(nav, world, at)))
        {
            return true;
        }
        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(at)];
        for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount; i++)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(i)];
            if ((e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown) && !seen[static_cast<std::size_t>(e.mTo)])
            {
                seen[static_cast<std::size_t>(e.mTo)] = 1;
                open.push_back(e.mTo);
            }
        }
    }
    return false;
}

std::vector<Domain::LooseScrab> Domain::LooseScrabs(const World& world, bool waiting)
{
    std::vector<LooseScrab> out;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eScrab || e.mGone || world.mScrabsKilled.count(e.mId) || world.mScrabParked.count(e.mId) || (e.mInputs[0] >= 30) != waiting)
        {
            continue;
        }
        const ScrabAt* own = world.ScrabOf(e.mId);
        // (nor one fighting another: it is after no one else meanwhile. The Scrabanian Temple's door 8: "The Scrabs ... will
        // duel to the death. Take advantage of their distraction by running to the right while they fight.")
        if (own && (own->mPossessed || own->mFighting))
        {
            continue;
        }
        LooseScrab scrab;
        scrab.mId = e.mId;
        scrab.mX = own ? own->mX : e.CentreX();
        scrab.mY = own ? own->mY : e.mY2;
        scrab.mHalf = e.mHalf;
        scrab.mDelay = e.mInputs[0];
        out.push_back(scrab);
    }
    return out;
}

std::vector<AoScrabLift> AoScrabLifts(const NavGraph& nav, const World& world)
{
    std::vector<AoScrabLift> out;
    for (const ScrabAt& scrab : nav.Input().mIsAe ? NoneOf<ScrabAt>() : world.mScrabs)
    {
        const LiftAt* on = nullptr;
        for (const LiftAt& lift : world.mLifts)
        {
            on = !on && scrab.mX >= lift.mX1 && scrab.mX <= lift.mX2 && std::abs(lift.mY - scrab.mY) <= 30 ? &lift : on;
        }
        const s32 at = on && !scrab.mPossessed ? nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30) : -1;
        if (at < 0)
        {
            continue;
        }
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1)
            {
                continue;
            }
            bool moves = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                moves = moves || (f.mKind == FeatureKind::eLiftStop && f.mSwitch == lever.mSwitch && std::abs(f.mX1 - on->mX1) <= 4 && std::abs(f.mY1 - on->mY) > 30);
            }
            const s32 use = moves ? Domain::UseNode(nav, lever, nullptr) : -1;
            if (use >= 0)
            {
                out.push_back({lever.mId, at, Domain::ScrabZone(nav, at), use});
            }
        }
    }
    // (or one whose floor takes in a lift's platform at the lift's stop there, waited for to step on it: from the lever,
    // where it can't get at him. The Scrabanian Temple's door 6: "head right to get the attention of the Scrab then run
    // left and jump to the safety of the ledge. When the Scrab comes sniffing around and steps on the elevator, throw the
    // lever to raise him to the top.")
    // (those seen, and those of the map whose screen isn't loaded: the door 6 one at the bells, 4538)
    std::vector<ScrabAt> scrabs = world.mScrabs;
    for (const Entity& en : world.mEntities)
    {
        if (en.mKind == EntityKind::eScrab && !en.mGone && !en.mLive)
        {
            ScrabAt s;
            s.mX = en.CentreX();
            s.mY = en.mY2 - 10;
            s.mHalf = en.mHalf;
            scrabs.push_back(s);
        }
    }
    for (const ScrabAt& scrab : nav.Input().mIsAe || !out.empty() ? NoneOf<ScrabAt>() : scrabs)
    {
        const s32 at = scrab.mPossessed ? -1 : nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        if (at < 0)
        {
            continue;
        }
        const s32 zone = Domain::ScrabZone(nav, at);
        for (std::size_t si = 0; zone >= 0 && si < nav.Input().mFeatures.size(); si++)
        {
            const NavFeature& stop = nav.Input().mFeatures[si];
            if (stop.mKind != FeatureKind::eLiftStop || stop.mHalf != scrab.mHalf)
            {
                continue;
            }
            const s32 cell = nav.NodeAt((stop.mX1 + stop.mX2) / 2, stop.mY1, scrab.mHalf, 30);
            if (cell < 0 || nav.Nodes()[cell].mLiftStop != static_cast<s32>(si))
            {
                continue;
            }
            // (it walks onto it: a way there along the floors at its height, the platform being a line of its own)
            std::vector<s32> walk;
            const NavGraph::EdgeCost walkOnly = [&nav](const NavEdge& e) -> s32
            {
                return e.mKind == EdgeKind::eWalk && !nav.Nodes()[e.mFrom].mRide ? e.mCost : -1;
            };
            if (!nav.FindPath(at, cell, walkOnly, walk))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1)
                {
                    continue;
                }
                bool moves = false;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    // (its own switch, or one a timer off it sets: the Scrabanian Temple's door 6, lever 184's timer sets 186,
                    // the lift's mover up)
                    bool sets = f.mSwitch == lever.mSwitch;
                    for (const Entity& logic : world.mEntities)
                    {
                        sets = sets || (logic.mKind == EntityKind::eSwitchLogic && logic.mSwitch == f.mSwitch && logic.mInputs[0] == lever.mSwitch);
                    }
                    moves = moves || (f.mKind == FeatureKind::eLiftStop && f.mSwitch > 1 && sets && std::abs(f.mX1 - stop.mX1) <= 4 && std::abs(f.mY1 - stop.mY1) > 30);
                }
                const s32 use = moves ? Domain::UseNode(nav, lever, nullptr) : -1;
                // (from a lever up out of its reach, on a ledge over its floor: door 6's at 1157 over the lift's stop at
                // 1257. Not door 8's, in the alcove beside the lift's top, which is pulled with the Scrab on it there.)
                if (use >= 0 && Domain::ScrabZone(nav, use) != zone && std::abs(nav.Nodes()[use].mY - stop.mY1) >= 50)
                {
                    AoScrabLift l{lever.mId, cell, zone, use, static_cast<s32>(si), {}};
                    std::set<s32> zones;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        std::vector<s32> way;
                        // (not a lift's platform: that is where the lift is brought to, before)
                        if (!nav.Nodes()[n].mRide && nav.Nodes()[n].mLiftStop < 0 && std::abs(nav.Nodes()[n].mY - nav.Nodes()[at].mY) <= 30 && nav.FindPath(at, static_cast<s32>(n), walkOnly, way))
                        {
                            zones.insert(Domain::ScrabZone(nav, static_cast<s32>(n)));
                        }
                    }
                    l.mZones.assign(zones.begin(), zones.end());
                    out.push_back(l);
                }
            }
        }
    }
    return out;
}

bool Domain::AoScrabOnLift(const NavGraph& nav, const World& world)
{
    return !AoScrabLifts(nav, world).empty();
}

bool OntoAoScrabFloor(const NavGraph& nav, const World& world, const NavEdge& e, const std::vector<AoScrabLift>& lifts)
{
    if (lifts.empty())
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    bool zone = false;
    for (const AoScrabLift& l : lifts)
    {
        zone = zone || l.mZone == Domain::ScrabZone(nav, e.mTo);
    }
    return zone && !Domain::ScrabReaches(nav, world, from.mX, from.mY, from.mHalf) && Domain::ScrabReaches(nav, world, to.mX, to.mY, to.mHalf);
}

} // namespace BotAe
