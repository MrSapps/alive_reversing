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

s32 Domain::FleechFrames(const NavGraph& nav, const World& world, const NavEdge& e, s32 assume)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    const s32 scale = from.mHalf ? 2 : 1;
    // (a barrier that is shut stops it as it stops him)
    s32 condSwitch = 0;
    s32 condValue = 0;
    if (e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eBarrier && nav.Condition(e, &condSwitch, &condValue) && condSwitch != assume && world.Switch(condSwitch) != condValue)
    {
        return -1;
    }
    switch (e.mKind)
    {
        case EdgeKind::eWalk:
        case EdgeKind::eRoll:
            // (Fleech.cpp: a grid cell every seven frames)
            return std::max(1, std::abs(to.mX - from.mX) * scale * 28 / 100);
        case EdgeKind::eFall:
        case EdgeKind::eHoistDown:
            // (off the end of the floor: one that falls more than 300 px dies)
            return (to.mY - from.mY) * scale > 300 ? -1 : 21;
        case EdgeKind::eHoistUp:
            // (measured in the Mudanchee vault's path 2: at the foot of one to on its top in 40 frames. It
            // reaches 110 px.)
            return (from.mY - to.mY) * scale <= 110 ? 40 : -1;
        default:
            return -1;
    }
}

std::vector<s32> Domain::FleechTimes(const NavGraph& nav, const World& world, const std::vector<s32>& zone, s32 assume, bool away)
{
    std::vector<s32> times(nav.Nodes().size(), 100000);
    for (s32 n : zone)
    {
        times[n] = 0;
    }
    // (edges are kept by where they start: the few hundred there are get gone over until nothing changes)
    for (bool changed = true; changed;)
    {
        changed = false;
        for (const NavEdge& e : nav.Edges())
        {
            const s32 known = away ? e.mFrom : e.mTo;
            const s32 other = away ? e.mTo : e.mFrom;
            const s32 frames = times[known] < 100000 ? FleechFrames(nav, world, e, assume) : -1;
            if (frames >= 0 && times[known] + frames < times[other])
            {
                times[other] = times[known] + frames;
                changed = true;
            }
        }
    }
    return times;
}

std::vector<s32> Domain::FleechReach(const NavGraph& nav, s32 at)
{
    std::vector<s32> zone;
    const NavNode& a = nav.Nodes()[at];
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        if (n.mHalf == a.mHalf && std::abs(n.mY - a.mY) * (a.mHalf ? 2 : 1) <= 20 && std::abs(n.mX - a.mX) <= 4 * NavGraph::GridStep(a.mHalf))
        {
            zone.push_back(static_cast<s32>(i));
        }
    }
    return zone;
}

Domain::FleechLure Domain::LureFleeches(const NavGraph& nav, const World& world, const std::vector<s32>& homes, s32 target, const NavGraph::EdgeCost& abe, const NavGraph::EdgeCost& after, s32 assume, s32 from)
{
    FleechLure best;
    if (homes.empty() || target < 0)
    {
        return best;
    }
    const std::vector<s32> toZone = FleechTimes(nav, world, FleechReach(nav, target), assume);
    const NavGraph::EdgeCost fleech = [&](const NavEdge& e) -> s32
    {
        return FleechFrames(nav, world, e, assume);
    };
    // The way out after: to the nearest cell that one of them at the thing would be a long time getting to
    const std::vector<s32> fromZone = FleechTimes(nav, world, FleechReach(nav, target), assume, true);
    std::vector<s32> away;
    nav.FindPath(target, [&](s32 n)
                 { return fromZone[n] >= 150; }, [&](const NavEdge& e) -> s32
                 { return after(e) < 0 ? -1 : RunFrames(nav, e); }, away);
    // From the foot of a hoist: with him over them they make for the hoist and come up it after him, where on a
    // floor he doubles back under they would turn about and be there first
    std::set<s32> feet;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mKind == EdgeKind::eHoistUp)
        {
            feet.insert(e.mFrom);
        }
    }
    s32 bestThere = 0;
    for (s32 w : feet)
    {
        // Somewhere they can follow him to that is not by the thing itself
        if (toZone[w] < 60 || toZone[w] >= 100000)
        {
            continue;
        }
        // The cells they come by, each from where it is
        std::set<s32> theirs(homes.begin(), homes.end());
        bool come = false;
        s32 soonest = 100000;
        for (s32 home : homes)
        {
            std::vector<s32> out;
            s32 frames = 0;
            if (nav.FindPath(home, w, fleech, out, &frames) && !out.empty())
            {
                come = true;
                soonest = std::min(soonest, frames);
                for (s32 edge : out)
                {
                    theirs.insert(nav.Edges()[edge].mFrom);
                }
            }
        }
        if (!come)
        {
            continue;
        }
        theirs.erase(w);
        // (and he has to be there well before they are: a hoist's time before)
        s32 there = 0;
        if (from >= 0 && from != w)
        {
            std::vector<s32> to;
            if (!nav.FindPath(from, w, [&](const NavEdge& e) -> s32
                              { return abe(e) < 0 ? -1 : RunFrames(nav, e); }, to, &there) || there + 45 > soonest)
            {
                continue;
            }
        }
        // (the way they come, gone the other way round to show himself, where there is one for him: to within 40
        // of their frames of the thing, some 150 px from where they would have him. Without one he waits for
        // them.)
        std::vector<s32> show;
        nav.FindPath(w, [&](s32 n)
                     { return theirs.count(n) != 0 && toZone[n] < 40; }, [&](const NavEdge& e) -> s32
                     { return abe(e) < 0 || (!theirs.count(e.mTo) && e.mTo != w) ? -1 : RunFrames(nav, e); }, show);
        // (not by the way they come, but for its end: by the thing is where they set out from)
        std::vector<s32> back;
        if (!nav.FindPath(w, target, [&](const NavEdge& e) -> s32
                          { return abe(e) < 0 || (theirs.count(e.mTo) && toZone[e.mTo] >= 40) ? -1 : RunFrames(nav, e); }, back) || back.empty() || nav.Edges()[back[0]].mKind != EdgeKind::eHoistUp)
        {
            continue;
        }
        // What they lose on him over it: they follow where they can, and from where they cannot they make for
        // the thing as best they may
        s32 his = 0;
        s32 their = 0;
        s32 commit = w;
        bool following = true;
        for (s32 edge : back)
        {
            const NavEdge& e = nav.Edges()[edge];
            his += RunFrames(nav, e);
            if (following)
            {
                const s32 frames = FleechFrames(nav, world, e, assume);
                if (frames < 0)
                {
                    following = false;
                    their += toZone[e.mFrom];
                }
                else
                {
                    their += frames;
                }
            }
            if (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll)
            {
                commit = e.mFrom;
            }
        }
        const s32 lead = std::min(their, 100000) - his;
        // (of two as good the nearer)
        if (!best.mFound || lead > best.mLead || (lead == best.mLead && there < bestThere))
        {
            bestThere = there;
            best.mFound = true;
            best.mBait = w;
            best.mOut = show;
            best.mBack = back;
            best.mCommit = commit;
            best.mAway = away;
            best.mLead = lead;
        }
    }
    // (he sets out with them some 60 frames behind and needs 64 for a slap, the turn and a cell or two to the way
    // out: with less than this over the way back they are on him as he uses it)
    if (best.mFound && best.mLead < 15)
    {
        best.mFound = false;
    }
    return best;
}

Domain::FleechLead Domain::LeadFleeches(const NavGraph& nav, const World& world, s32 from, s32 assume)
{
    FleechLead best;
    if (from < 0)
    {
        return best;
    }
    // (what an edge costs him with the switch on)
    const NavGraph::EdgeCost abe = [&](const NavEdge& e) -> s32
    {
        s32 condSwitch = 0;
        s32 condValue = 0;
        if (nav.Condition(e, &condSwitch, &condValue) && (condSwitch == assume ? 1 : world.Switch(condSwitch)) != condValue)
        {
            return -1;
        }
        return std::max(1, e.mCost);
    };
    const NavGraph::EdgeCost follow = [&](const NavEdge& e) -> s32
    {
        return abe(e) < 0 ? -1 : FleechFrames(nav, world, e, assume);
    };
    // The ones it lets out: with a way to where he sets it once it is on, and none before
    const std::vector<s32> shut = FleechTimes(nav, world, {from});
    const std::vector<s32> open = FleechTimes(nav, world, {from}, assume);
    const bool half = nav.Nodes()[from].mHalf;
    std::vector<u32> group;
    for (const Entity& f : world.mEntities)
    {
        const s32 at = f.mKind == EntityKind::eFleech && !f.mGone && f.mInputs[1] == 0 && f.mHalf == half && world.mFleechKilled.count(f.mId) == 0 ? nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30) : -1;
        if (at >= 0 && shut[at] >= 100000 && open[at] < 100000)
        {
            group.push_back(f.mId);
        }
    }
    if (group.empty())
    {
        return best;
    }
    s32 bestFrames = 0;
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& e = nav.Edges()[i];
        const NavNode& a = nav.Nodes()[e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        const s32 scale = a.mHalf ? 2 : 1;
        if ((e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump) || a.mHalf != half || b.mHalf != half || std::abs(a.mY - b.mY) * scale > 10 || abe(e) < 0)
        {
            continue;
        }
        // Where one that cannot follow comes down: off the end of that floor, the way he went
        s32 land = -1;
        for (s32 k = a.mFirstEdge; k < a.mFirstEdge + a.mEdgeCount; k++)
        {
            const NavEdge& g = nav.Edges()[k];
            const NavNode& d = nav.Nodes()[g.mTo];
            if ((g.mKind == EdgeKind::eFall || g.mKind == EdgeKind::eHoistDown) && d.mY > a.mY + 20 / scale && (d.mX - a.mX) * (b.mX - a.mX) >= 0 && FleechFrames(nav, world, g, assume) >= 0 && (land < 0 || g.mKind == EdgeKind::eFall))
            {
                land = g.mTo;
            }
        }
        if (land < 0)
        {
            continue;
        }
        const NavNode& d = nav.Nodes()[land];
        // A Scrab whose floor that is, near enough for them to stay scared of it (Fleech.cpp: within six cells)
        const Entity* scrab = nullptr;
        for (const Entity& s : world.mEntities)
        {
            const s32 under = s.mKind == EntityKind::eScrab && !s.mGone && world.mScrabsKilled.count(s.mId) == 0 && s.mHalf == d.mHalf ? nav.NodeAt(s.CentreX(), s.mY2, s.mHalf, 30) : -1;
            if (under >= 0 && nav.Nodes()[under].mLine == d.mLine && std::abs(d.mX - s.CentreX()) * scale <= 150 && !WallBetween(nav, s.CentreX(), d.mX, d.mY, d.mHalf) && !GateBetween(nav, world, s.CentreX(), d.mX, d.mY, d.mHalf))
            {
                scrab = &s;
            }
        }
        if (!scrab)
        {
            continue;
        }
        std::vector<s32> way;
        s32 frames = 0;
        if (!nav.FindPath(from, e.mFrom, follow, way, &frames) || way.empty())
        {
            continue;
        }
        // Where he chants from: on the Scrab's screen, out of its reach, and not right over where they come down
        const s32 cam = nav.CameraOf(scrab->CentreX(), scrab->mY2 - 5);
        std::vector<s32> on;
        const auto spot = [&](s32 n) -> bool
        {
            const NavNode& at = nav.Nodes()[n];
            return !at.mLow && !at.mHazard && at.mHalf == half && at.mLine != d.mLine && nav.CameraOf(at.mX, at.mY - 5) == cam && std::abs(at.mX - a.mX) * scale > 75 && !ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, false);
        };
        if (!nav.FindPath(e.mTo, spot, [&](const NavEdge& g) -> s32
                          { return abe(g) < 0 || g.mTo == e.mFrom || nav.Nodes()[g.mTo].mLine == d.mLine ? -1 : abe(g); }, on))
        {
            continue;
        }
        if (!best.mFound || frames < bestFrames)
        {
            bestFrames = frames;
            best.mFound = true;
            best.mScrab = scrab->mId;
            best.mWay = way;
            best.mDrop = e.mFrom;
            best.mOver = static_cast<s32>(i);
            best.mLand = land;
            best.mSpot = on.empty() ? e.mTo : nav.Edges()[on.back()].mTo;
            best.mGroup = group;
        }
    }
    return best;
}

bool Domain::WallFleeches(const NavGraph& nav, const World& world, const Entity& lever, WallFry* fry)
{
    if (!nav.Input().mIsAe || lever.mKind != EntityKind::eLever || lever.mOp != 2 || lever.mSwitch <= 1)
    {
        return false;
    }
    WallFry out;
    out.mStand = UseNode(nav, lever, &out.mFaceLeft);
    if (out.mStand < 0)
    {
        return false;
    }
    const NavNode& at = nav.Nodes()[out.mStand];
    // Its walls: off to start with, on the floor he pulls it from, a few cells off
    bool walls = false;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mSwitch == lever.mSwitch && !f.mStartClosed && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) <= 30 && std::abs(f.mX1 - at.mX) <= 250)
        {
            out.mBeamX1 = walls ? std::min(out.mBeamX1, f.mX1) : f.mX1;
            out.mBeamX2 = walls ? std::max(out.mBeamX2, f.mX1) : f.mX1;
            walls = true;
        }
    }
    // (flashes only: a zone that puts the switch off again at once takes in the cell he pulls it from, InvisibleSwitch)
    bool flash = false;
    for (const NavFeature& z : nav.Input().mFeatures)
    {
        flash = flash || (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == lever.mSwitch && z.mA == 1 && z.mB <= 15 && z.Contains(at.mX, at.mY - 10));
    }
    if (!walls || !flash)
    {
        return false;
    }
    // (pulled from its side toward the walls: there sooner on the way back, with them after him. From the far side
    // he was there after the first of them had come through, and it had him.)
    {
        bool towardLeft = false;
        const s32 toward = UseNode(nav, lever, &towardLeft, out.mBeamX1 > lever.CentreX() ? 1 : -1);
        if (toward >= 0 && nav.Nodes()[toward].mY == at.mY && (nav.Nodes()[toward].mX > lever.CentreX()) == (out.mBeamX1 > lever.CentreX()))
        {
            out.mStand = toward;
            out.mFaceLeft = towardLeft;
        }
    }
    out.mWallY = at.mY;
    const s32 mid = (out.mBeamX1 + out.mBeamX2) / 2;
    // The Fleeches on a floor under the walls
    s32 minX = 0;
    s32 maxX = 0;
    for (const Entity& f : world.mEntities)
    {
        if (f.mKind != EntityKind::eFleech || f.mGone || world.mFleechKilled.count(f.mId) != 0 || f.mHalf != at.mHalf || std::abs(f.CentreX() - mid) > 400 || f.mY2 - at.mY < 40 ||
            f.mY2 - at.mY > 160 || (!out.mFleeches.empty() && std::abs(f.mY2 - out.mFloorY) > 30))
        {
            continue;
        }
        minX = out.mFleeches.empty() ? f.CentreX() : std::min(minX, f.CentreX());
        maxX = out.mFleeches.empty() ? f.CentreX() : std::max(maxX, f.CentreX());
        out.mFloorY = f.mY2;
        out.mFleeches.push_back(f.mId);
    }
    if (out.mFleeches.empty())
    {
        return false;
    }
    // ...and Mudokons along it, all on one side of them
    s32 mudX = 0;
    for (const Entity& m : world.mEntities)
    {
        if (m.mKind == EntityKind::eMudokon && !m.mGone && m.mHalf == at.mHalf && std::abs(m.mY2 - out.mFloorY) <= 30 && std::abs(m.CentreX() - mid) <= 600 && (m.CentreX() < minX || m.CentreX() > maxX))
        {
            if (!out.mMuds.empty() && (m.CentreX() < minX) != (mudX < minX))
            {
                return false;
            }
            mudX = m.CentreX();
            out.mMuds.push_back(m.mId);
        }
    }
    if (out.mMuds.empty())
    {
        return false;
    }
    const bool mudsLeft = mudX < minX;
    // The gate that shuts them in from the far side, and its lever
    s32 bestGap = 401;
    for (const NavFeature& g : nav.Input().mFeatures)
    {
        const s32 gx = (g.mX1 + g.mX2) / 2;
        const s32 gap = mudsLeft ? gx - maxX : minX - gx;
        if (g.mKind != FeatureKind::eBarrier || !g.mSolid || !g.mStartClosed || g.mSwitch <= 1 || g.mHalf != at.mHalf || std::abs(g.mY2 - out.mFloorY) > 30 || gap <= 0 || gap >= bestGap)
        {
            continue;
        }
        for (const Entity& l : world.mEntities)
        {
            if (l.mKind == EntityKind::eLever && l.mSwitch == g.mSwitch && UseNode(nav, l, nullptr) >= 0)
            {
                bestGap = gap;
                out.mFarLever = l.mId;
                out.mFarSwitch = g.mSwitch;
            }
        }
    }
    // The foot switch (that Abe sets) whose clocks open the gates on their floor
    for (const Entity& plate : world.mEntities)
    {
        if (plate.mKind != EntityKind::eFootSwitch || plate.mGone || plate.mInputs[0] != 0 || plate.mOp != 0 || plate.mSwitch <= 1 || plate.mHalf != at.mHalf)
        {
            continue;
        }
        std::vector<s32> clocked;
        for (const Entity& clock : world.mEntities)
        {
            if (clock.mKind != EntityKind::eSwitchLogic || !clock.mHoldOnly || clock.mInputs[0] != plate.mSwitch || clock.mSwitch <= 1)
            {
                continue;
            }
            for (const NavFeature& g : nav.Input().mFeatures)
            {
                if (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == clock.mSwitch && g.mHalf == at.mHalf && std::abs(g.mY2 - out.mFloorY) <= 30 &&
                    std::find(clocked.begin(), clocked.end(), clock.mSwitch) == clocked.end())
                {
                    clocked.push_back(clock.mSwitch);
                }
            }
        }
        if (!clocked.empty())
        {
            out.mPlate = plate.mSwitch;
            out.mClocked = clocked;
            break;
        }
    }
    *fry = out;
    return true;
}

bool Domain::FleechDrops(const NavGraph& nav, const World& world, const Entity& lever, FleechDrop* drop)
{
    if (!nav.Input().mIsAe || lever.mKind != EntityKind::eLever || lever.mOp != 2 || lever.mSwitch <= 1)
    {
        return false;
    }
    const s32 sw = lever.mSwitch;
    FleechDrop out;
    // Its trap door: on the lever's ledge, by it, opened by a clock each time the switch changes
    const NavFeature* trap = nullptr;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eTrapDoor || f.mHalf != lever.mHalf || f.mSwitch <= 1 || std::abs(f.mY1 - lever.mY2) > 30 || std::abs((f.mX1 + f.mX2) / 2 - lever.CentreX()) > 100)
        {
            continue;
        }
        bool clocked = false;
        for (const Entity& c : world.mEntities)
        {
            clocked = clocked || (c.mKind == EntityKind::eSwitchLogic && c.mHoldOnly && c.mInputs[0] == sw && c.mSwitch == f.mSwitch);
        }
        if (clocked)
        {
            trap = &f;
            break;
        }
    }
    if (!trap)
    {
        return false;
    }
    out.mGapX1 = trap->mX1;
    out.mGapX2 = trap->mX2;
    out.mGapY = trap->mY1;
    const s32 gapMid = (trap->mX1 + trap->mX2) / 2;
    // The Mudokon that sits on it
    for (const Entity& m : world.mEntities)
    {
        const s32 mx = m.mLive ? m.mLiveX : m.CentreX();
        const s32 my = m.mLive ? m.mLiveY : m.mY2;
        if (m.mKind == EntityKind::eMudokon && !m.mGone && !m.mRingGiver && m.mHalf == lever.mHalf && mx >= trap->mX1 && mx <= trap->mX2 && std::abs(my - trap->mY1) <= 12)
        {
            out.mDropped = m.mId;
        }
    }
    if (out.mDropped == 0)
    {
        return false;
    }
    // Where the lever is pulled from: off the trap door, on its ledge
    for (s32 side = -1; side <= 1 && out.mStand < 0; side += 2)
    {
        const s32 n = UseNode(nav, lever, nullptr, side);
        if (n >= 0 && nav.Nodes()[n].mTrapDoor < 0 && std::abs(nav.Nodes()[n].mY - trap->mY1) <= 10 && (nav.Nodes()[n].mX < trap->mX1 || nav.Nodes()[n].mX > trap->mX2))
        {
            out.mStand = n;
            out.mSide = nav.Nodes()[n].mX < lever.CentreX() ? -1 : 1;
        }
    }
    if (out.mStand < 0)
    {
        return false;
    }
    // The bird portal on the floor under the trap door
    for (const Entity& p : world.mEntities)
    {
        const s32 pn = p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && !p.mGone && p.mHalf == lever.mHalf ? nav.NodeAt(p.CentreX(), p.mY2, p.mHalf, 30) : -1;
        if (pn >= 0 && nav.Nodes()[pn].mY - trap->mY1 >= 40 && nav.Nodes()[pn].mY - trap->mY1 <= 200 && std::abs(p.CentreX() - gapMid) <= 150)
        {
            out.mPortal = p.mId;
            out.mFloorY = nav.Nodes()[pn].mY;
        }
    }
    const Entity* portal = world.Find(out.mPortal);
    if (!portal)
    {
        return false;
    }
    // Its gate, which the switch opens, and the one along that floor that the switch shuts
    s32 gate = -1;
    for (std::size_t fi = 0; fi < nav.Input().mFeatures.size(); fi++)
    {
        const NavFeature& g = nav.Input().mFeatures[fi];
        const s32 gx = (g.mX1 + g.mX2) / 2;
        if (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == sw && g.mStartClosed && g.mHalf == lever.mHalf && std::abs(g.mY2 - out.mFloorY) <= 30 && std::abs(gx - portal->CentreX()) <= 250 &&
            (gate < 0 || std::abs(gx - portal->CentreX()) < std::abs(out.mGateX - portal->CentreX())))
        {
            gate = static_cast<s32>(fi);
            out.mGateX = gx;
        }
    }
    if (gate < 0)
    {
        return false;
    }
    out.mPortalLeft = portal->CentreX() < out.mGateX;
    const s32 dir = out.mPortalLeft ? 1 : -1;
    out.mRoomX = out.mGateX + dir * 300;
    for (const NavFeature& g : nav.Input().mFeatures)
    {
        const s32 gx = (g.mX1 + g.mX2) / 2;
        if (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == sw && !g.mStartClosed && g.mHalf == lever.mHalf && std::abs(g.mY2 - out.mFloorY) <= 30 && (gx - out.mGateX) * dir > 0 &&
            (gx - out.mGateX) * dir < (out.mRoomX - out.mGateX) * dir)
        {
            out.mRoomX = gx;
        }
    }
    const s32 cell = NavGraph::GridStep(lever.mHalf);
    out.mGather = nav.NodeAt(out.mGateX + dir * cell, out.mFloorY, lever.mHalf, 10);
    if (out.mGather < 0 || nav.Nodes()[out.mGather].mY != out.mFloorY)
    {
        return false;
    }
    // The Fleeches the switch lets out: penned by a gate of it on another floor
    for (const NavFeature& g : nav.Input().mFeatures)
    {
        const s32 gx = (g.mX1 + g.mX2) / 2;
        if (g.mKind != FeatureKind::eBarrier || !g.mSolid || g.mSwitch != sw || !g.mStartClosed || g.mHalf != lever.mHalf || std::abs(g.mY2 - out.mFloorY) <= 30)
        {
            continue;
        }
        for (const Entity& f : world.mEntities)
        {
            if (f.mKind == EntityKind::eFleech && !f.mGone && world.mFleechKilled.count(f.mId) == 0 && f.mHalf == g.mHalf && std::abs(f.mY2 - g.mY2) <= 30 && std::abs(f.CentreX() - gx) <= 300 &&
                std::find(out.mFleeches.begin(), out.mFleeches.end(), f.mId) == out.mFleeches.end())
            {
                out.mFleeches.push_back(f.mId);
            }
        }
    }
    if (out.mFleeches.empty())
    {
        return false;
    }
    // The Mudokons of the portal's floor (none blind or sick: those want their own ways)
    for (const Entity& m : world.mEntities)
    {
        const s32 mx = m.mLive ? m.mLiveX : m.CentreX();
        const s32 my = m.mLive ? m.mLiveY : m.mY2;
        if (m.mKind != EntityKind::eMudokon || m.mGone || m.mRingGiver || m.mId == out.mDropped || m.mHalf != lever.mHalf || std::abs(my - out.mFloorY) > 12 || std::abs(mx - out.mGateX) > 800)
        {
            continue;
        }
        if (m.mBlind || m.mSick)
        {
            return false;
        }
        out.mMuds.push_back(m.mId);
    }
    *drop = out;
    return true;
}

} // namespace BotAe
