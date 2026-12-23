#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../Planner/DomainHelpers.hpp"

namespace BotAe {

bool Domain::CallSpot(const NavGraph& nav, const Entity& mud, const Entity& wheel, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    const s32 mudX = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
    const s32 dir = wheel.CentreX() > mudX ? 1 : -1;
    // (AE, saving them: and only to a wheel on its screen. A blind one that walks off the screen he is on, with him behind
    // it, stops there (Mudokon::Brain_ListeningToAbe_State_5). The Mines' path 4, Secret 7: called from 3387,980 to the
    // wheel at 3137, on the screen before, it stopped at 3337 each time.)
    if (nav.Input().mIsAe && nav.Input().mSaves && nav.CameraOf(wheel.CentreX(), wheel.mY2 - 5) != nav.CameraOf(mudX, mudY - 5))
    {
        return false;
    }
    return n.mHalf == mud.mHalf && !n.mLow && !n.mHazard && n.mTrapDoor < 0 && n.mSweep < 0 && (n.mX - mudX) * dir > 12 && nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(mudX, mudY - 5);
}

bool Domain::BlindWay(const NavGraph& nav, const World& world, s32 from, const Entity& portal, bool strict, std::vector<s32>& way, bool bringLifts)
{
    way.clear();
    const s32 at = nav.NodeAt(portal.CentreX(), portal.mY2, portal.mHalf, 30);
    if (at < 0 || from < 0)
    {
        return false;
    }
    // (with bringLifts: the stops a lift is ridden to, which Abe brings it to. The Mines' path 4, the blind Mudokon
    // of 562,2020 walked onto the lift of 412..462 at its bottom stop: "bring the blind Mudokon beside the
    // pull-ring-operated drill back up the lift with you".)
    std::vector<bool> ridden(bringLifts && !strict ? nav.Input().mFeatures.size() : 0, false);
    for (const NavEdge& e : ridden.empty() ? NoneOf<NavEdge>() : nav.Edges())
    {
        if (e.mKind == EdgeKind::eLift && nav.Nodes()[e.mTo].mLiftStop >= 0)
        {
            ridden[nav.Nodes()[e.mTo].mLiftStop] = true;
        }
    }
    // Onto a lift's platform, or down or up with it (Abe works it): only where the lift is, or will be brought
    const auto liftLets = [&](const NavEdge& e, bool now)
    {
        const NavNode& a = nav.Nodes()[e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        const NavNode* stop = e.mKind == EdgeKind::eLift ? &a : (b.mLiftStop >= 0 && a.mLiftStop < 0 ? &b : nullptr);
        if (!stop)
        {
            return true;
        }
        const NavFeature& f = nav.Input().mFeatures[stop->mLiftStop];
        return world.LiftAtStop(f.mX1, f.mX2, stop->mY, f.mA != 0) || (!now && (f.mSwitch > 1 || e.mKind == EdgeKind::eLift || (!ridden.empty() && ridden[stop->mLiftStop])));
    };
    std::vector<bool> goal(nav.Nodes().size(), false);
    std::vector<s32> open{at};
    goal[at] = true;
    while (!open.empty())
    {
        const NavNode& n = nav.Nodes()[open.back()];
        open.pop_back();
        for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount; i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& to = nav.Nodes()[e.mTo];
            // (a mine between it and the portal is no place to send it running from)
            s32 sw = 0;
            s32 value = 0;
            const bool shut = (nav.Condition(e, &sw, &value) && world.Switch(sw) != value) || !liftLets(e, true);
            if (e.mKind == EdgeKind::eWalk && !goal[e.mTo] && !shut && !(to.mHazard && to.mClear < 0) && to.mY == n.mY && std::abs(to.mX - portal.CentreX()) < 300)
            {
                goal[e.mTo] = true;
                open.push_back(e.mTo);
            }
        }
    }
    if (goal[from])
    {
        return true;
    }
    // A drill in the way: not while it runs, and only one a switch stops
    const auto drillLets = [&](s32 node, bool high)
    {
        const Entity* drill = DrillAt(nav, world, node, high);
        if (!drill)
        {
            return true;
        }
        // (the Brewery, loose: one that runs for good, no switch to it, is walked under as it rises, RescueTask::LeadBlind's
        // timed stretch. Zulag 7: "lead the blind Mudokon under each drill as it rises. Make sure to say 'Wait' early
        // enough for him to stop somewhere other than under the drill." No way known for #1000 and #11000, s22/brew/z7d.)
        // (a not-interactable drill runs whatever its start state: Zulag 7's Drill#11002 under #11000's ledge, start off)
        const bool timed = !strict && bringLifts && world.mBrewery && drill->mInputs[0] == 0 && drill->mSwitch <= 1;
        return strict ? !world.SweepLive(*drill) : ((drill->mInputs[0] == 1 && drill->mInputs[2] == 0) || (bringLifts && !world.SweepLive(*drill)) || timed);
    };
    const auto can = [&](const NavEdge& e)
    {
        const NavNode& a = nav.Nodes()[e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        // (it walks upright where Abe has to roll under a drill)
        const bool under = e.mKind == EdgeKind::eRoll && (a.mSweepHigh >= 0 || b.mSweepHigh >= 0) && (!a.mLow || a.mSweepHigh >= 0) && (!b.mLow || b.mSweepHigh >= 0);
        // (the hole of an open trap door is not something it can be timed into)
        if (e.mKind == EdgeKind::eFall && e.mFeature >= 0 && a.mTrapDoor != e.mFeature && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eTrapDoor)
        {
            return false;
        }
        if (!liftLets(e, strict))
        {
            return false;
        }
        // (AE, saving them, the Brewery: dropped onto a lift's platform only where the lift is now: anywhere on it, it goes off
        // with Abe. Zulag 7: the way down from 1362,460 onto the lift at 1387,620, which is walked onto at 460 and ridden down
        // once it is brought up, BlindEscortTask.)
        if (e.mKind == EdgeKind::eFall && b.mLiftStop >= 0 && world.mBrewery && nav.Input().mIsAe && nav.Input().mSaves)
        {
            const NavFeature& f = nav.Input().mFeatures[b.mLiftStop];
            if (!world.LiftAtStop(f.mX1, f.mX2, b.mY, f.mA != 0))
            {
                return false;
            }
        }
        if ((b.mHazard && b.mClear < 0) || (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eLift && !under) || !drillLets(e.mTo, false) || !drillLets(e.mTo, true))
        {
            return false;
        }
        s32 sw = 0;
        s32 value = 0;
        if (strict && nav.Condition(e, &sw, &value) && world.Switch(sw) != value)
        {
            return e.mKind == EdgeKind::eFall && a.mTrapDoor >= 0 && e.mFeature == a.mTrapDoor;
        }
        return true;
    };
    std::vector<s32> via(nav.Nodes().size(), -1);
    std::vector<s32> queue{from};
    s32 found = -1;
    for (std::size_t q = 0; q < queue.size() && found < 0; q++)
    {
        const NavNode& n = nav.Nodes()[queue[q]];
        for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount && found < 0; i++)
        {
            const NavEdge& e = nav.Edges()[i];
            if (e.mTo != from && via[e.mTo] < 0 && can(e))
            {
                via[e.mTo] = i;
                queue.push_back(e.mTo);
                found = goal[e.mTo] ? e.mTo : -1;
            }
        }
    }
    if (found < 0)
    {
        return false;
    }
    for (s32 n = found; n != from; n = nav.Edges()[via[n]].mFrom)
    {
        way.insert(way.begin(), via[n]);
    }
    return true;
}

static bool AbeFaces(s32 abeX, bool abeLeft, const Domain::Hearer& mud)
{
    return (mud.mX == abeX && mud.mFacingLeft != abeLeft) || (mud.mX > abeX && !abeLeft) || (mud.mX < abeX && abeLeft);
}

static s32 HelloDistance(s32 x1, s32 y1, s32 x2, s32 y2)
{
    const s32 dx = std::abs(x1 - x2);
    const s32 dy = std::abs(y1 - y2);
    return dx <= dy ? dy + dx / 2 : dx + dy / 2;
}

bool Domain::FaceForHello(s32 abeX, const Hearer& mud)
{
    return mud.mX == abeX ? !mud.mFacingLeft : mud.mX < abeX;
}

bool Domain::HelloReaches(s32 abeX, s32 abeY, bool abeLeft, const Hearer& mud, const std::vector<Hearer>& others)
{
    const bool facesMud = AbeFaces(abeX, abeLeft, mud);
    const s32 mudDist = HelloDistance(abeX, abeY, mud.mX, mud.mY);
    for (const Hearer& other : others)
    {
        const bool facesOther = AbeFaces(abeX, abeLeft, other);
        if (facesOther && !facesMud)
        {
            return false;
        }
        if (facesOther == facesMud && mudDist > HelloDistance(abeX, abeY, other.mX, other.mY))
        {
            return false;
        }
    }
    // (and the other way about: the others ask the same of it, and the nearer one he faces answers)
    for (const Hearer& other : others)
    {
        const bool facesOther = AbeFaces(abeX, abeLeft, other);
        const s32 otherDist = HelloDistance(abeX, abeY, other.mX, other.mY);
        if (!(facesMud && !facesOther) && !(facesMud == facesOther && otherDist > mudDist))
        {
            return false;
        }
    }
    return true;
}

s32 Domain::BeamTalkSpot(const NavGraph& nav, const World& world, s32 mudNode, s32 mudX, s32 carX, s32 dir)
{
    if (mudNode < 0 || dir == 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[mudNode];
    const s32 cell = NavGraph::GridStep(at.mHalf);
    const s32 lo = std::min(mudX, carX);
    const s32 hi = std::max(mudX, carX);
    std::vector<const BeamArea*> beams;
    for (const BeamArea& area : world.mBeamAreas)
    {
        // (one on its floor, still on, between it and the car)
        if (area.mHalf != at.mHalf || area.mY2 < at.mY - 30 || area.mY1 > at.mY + 5 || (area.mDisable > 1 && world.Switch(area.mDisable) != 0) || area.mX2 < lo || area.mX1 > hi)
        {
            continue;
        }
        beams.push_back(&area);
    }
    if (beams.empty())
    {
        return -1;
    }
    const s32 cam = nav.CameraOf(mudX, at.mY - 5);
    s32 best = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& node = nav.Nodes()[n];
        if (node.mLine != at.mLine || node.mHalf != at.mHalf || (node.mX - mudX) * dir <= 0 || node.mHazard || nav.CameraOf(node.mX, node.mY - 5) != cam || nav.AtScreenEdge(static_cast<s32>(n)))
        {
            continue;
        }
        bool inBeam = false;
        for (const BeamArea* area : beams)
        {
            inBeam = inBeam || (node.mX >= area->mX1 - cell && node.mX <= area->mX2 + cell);
        }
        if (!inBeam && (best < 0 || std::abs(node.mX - mudX) > std::abs(nav.Nodes()[best].mX - mudX)))
        {
            best = static_cast<s32>(n);
        }
    }
    return best;
}

s32 Domain::BlindLiftAway(const NavGraph& nav, const World& world, const std::vector<s32>& way)
{
    for (const s32 idx : way)
    {
        const NavEdge& e = nav.Edges()[idx];
        const NavNode& a = nav.Nodes()[e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        const s32 node = e.mKind == EdgeKind::eLift ? e.mFrom : (b.mLiftStop >= 0 && a.mLiftStop < 0 ? e.mTo : -1);
        if (node < 0)
        {
            continue;
        }
        const NavNode& stop = nav.Nodes()[node];
        const NavFeature& f = nav.Input().mFeatures[stop.mLiftStop];
        if (!world.LiftAtStop(f.mX1, f.mX2, stop.mY, f.mA != 0))
        {
            return node;
        }
    }
    return -1;
}

bool Domain::SickForNow(const NavGraph& nav, const World& world, const Entity& mud)
{
    return nav.Input().mIsAe && nav.Input().mSaves && world.CantCure(mud);
}

bool Domain::AngryWorker(const Entity& mud)
{
    // (its brain as last seen, once it has been: 8 is the one at the lever. Before that the map's word for it.)
    return mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mInputs[3] == 1 && (mud.mState < 100 || mud.mState / 100 == 8);
}

bool Domain::SlapLandsOnAnother(const World& world, const Entity& mud)
{
    if (mud.mKind != EntityKind::eMudokon || mud.mGone || !mud.mLive)
    {
        return false;
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mId != mud.mId && !e.mGone && e.mLive && e.mHalf == mud.mHalf && std::abs(e.mLiveX - mud.mLiveX) < 13 &&
            std::abs(e.mLiveY - mud.mLiveY) <= 10)
        {
            return true;
        }
    }
    return false;
}

void Domain::MudAt(const Entity& mud, s32& x, s32& y)
{
    const bool seen = mud.mLive || mud.mLiveY != 0;
    x = seen ? mud.mLiveX : mud.CentreX();
    y = seen ? mud.mLiveY : mud.mY2;
}

// AO: a Slig whose beat ends within two cells of a drop on its floor, "hello"ed to from another floor on the screen of that end, on
// the side it walks toward: it answers and walks on off the floor's end (hand measured, the Stock Yards' path 1, Slig#8007 walking
// to its stop at 5510 with the pit from 5547: pressed with it 55..75 px short of the stop it was gone 45 frames later; the guide's
// "hello" to the Slig). It can't shoot him from another floor. Gives its death and its hazard switch.
bool Domain::GreetFromAHang(const NavGraph& nav, s32 cell)
{
    if (cell < 0 || cell >= static_cast<s32>(nav.Nodes().size()))
    {
        return false;
    }
    // (a hoist down from the cell to where a hoist up from there comes back to it: the hang he waits at unseen, and goes up from and down to)
    for (const NavEdge& down : nav.Edges())
    {
        if (down.mFrom != cell || down.mKind != EdgeKind::eHoistDown)
        {
            continue;
        }
        for (const NavEdge& up : nav.Edges())
        {
            if (up.mKind == EdgeKind::eHoistUp && up.mFrom == down.mTo && up.mTo == cell)
            {
                return true;
            }
        }
    }
    return false;
}

// The Mudokons at their work within reach of a thing that drops at dropX onto the floor of floorY: its box and theirs meet
// (FallingItem.cpp), 20 and some 25 either way
std::vector<u32> Domain::MudokonsUnderTheDrop(const World& world, s32 dropX, s32 floorY, bool half)
{
    std::vector<u32> under;
    for (const Entity& e : world.mEntities)
    {
        const s32 x = e.mLive ? e.mLiveX : e.CentreX();
        const s32 y = e.mLive ? e.mLiveY : e.mY2;
        if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == half && std::abs(x - dropX) <= 45 && std::abs(y - floorY) <= 30)
        {
            under.push_back(e.mId);
        }
    }
    return under;
}

// AO, saving them: a way not along a floor (a jump, a fall, a hoist) that lands him within reach of the doves of a Mudokons'
// bird portal (AoDovesScared) from out of it. They fly off as he lands, and no chant opens it until he has been off its
// screen and back, where the way back may land him there again. The Rupture Farms return's path 16: the floor right of
// Mine#10011 by the portal of 3624, come onto by the hoist down to 3562 or the running jump over the mine to 3587, both
// within reach: #10000 was led and chanted for in vain for good. The guide clears the mine and leads them from the left.
bool Domain::MudokonLeft(const World& world)
{
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind == EntityKind::eMudokon && !mud.mGone)
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
