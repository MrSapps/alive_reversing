#include "Domain.hpp"
#include "FollowBelow.hpp"
#include "FartFlight.hpp"
#include "ThrowArc.hpp"
#include "../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>

namespace Bot {

// How far from its spawner, along and up or down together, a Slig or a lever is one for the flying Slig
static const s32 kFlierReach = 1200;
// How far to the side of a mine a flying Slig is safe from it going off (56 was not, 108 was)
static const s32 kMineBlast = 95;
// How far to each side of its point a flying Slig is, for what it flies past (17, and a little)
static const s32 kFlierSide = 20;
// How far over and under its point it is, for the floors it flies in beside
static const s32 kFlierOver = 24;
static const s32 kFlierUnder = 8;

const char* EntityKindName(EntityKind kind)
{
    switch (kind)
    {
        case EntityKind::eLever: return "Lever";
        case EntityKind::ePullRing: return "PullRing";
        case EntityKind::eWorkWheel: return "WorkWheel";
        case EntityKind::eMudokon: return "Mudokon";
        case EntityKind::eBirdPortal: return "BirdPortal";
        case EntityKind::eSwitchLogic: return "SwitchLogic";
        case EntityKind::eSlig: return "Slig";
        case EntityKind::eSecurityOrb: return "SecurityOrb";
        case EntityKind::eHandStone: return "HandStone";
        case EntityKind::eSlapLock: return "SlapLock";
        case EntityKind::eFleech: return "Fleech";
        case EntityKind::eScrab: return "Scrab";
        case EntityKind::eLaughingGas: return "LaughingGas";
        case EntityKind::eTeleporter: return "Teleporter";
        case EntityKind::eSligLock: return "SligLock";
        case EntityKind::eMine: return "Mine";
        case EntityKind::eUxb: return "UXB";
        case EntityKind::eCrawler: return "Crawler";
        case EntityKind::ePantsLocker: return "Locker";
        case EntityKind::eSligButton: return "SligButton";
        case EntityKind::eVoiceLock: return "VoiceLock";
        case EntityKind::eSlog: return "Slog";
        case EntityKind::eRockSack: return "RockSack";
        case EntityKind::eBrew: return "Brew";
        case EntityKind::eFlier: return "FlyingSlig";
        case EntityKind::eGreeter: return "Greeter";
        case EntityKind::eFlierSpawner: return "FlierSpawner";
        case EntityKind::eDrill: return "Drill";
        case EntityKind::eMineCar: return "MineCar";
        case EntityKind::eParamite: return "Paramite";
        case EntityKind::eFootSwitch: return "FootSwitch";
        case EntityKind::eSentry: return "Sentry";
        case EntityKind::eChimeLock: return "ChimeLock";
        case EntityKind::eMountBell: return "MountBell";
        case EntityKind::eDropper: return "Dropper";
        case EntityKind::eRingMud: return "RingMud";
        case EntityKind::eMovingBomb: return "MovingBomb";
        case EntityKind::eHoney: return "Honey";
        case EntityKind::eBeeNest: return "BeeNest";
        case EntityKind::eHoneySack: return "HoneySack";
        case EntityKind::eRollingBall: return "RollingBall";
        case EntityKind::eBeeHole: return "BeeHole";
        case EntityKind::eTimedMine: return "TimedMine";
    }
    return "?";
}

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

const Entity* Domain::DrillAt(const NavGraph& nav, const World& world, s32 node, bool high)
{
    const s32 feature = high ? nav.Nodes()[node].mSweepHigh : nav.Nodes()[node].mSweep;
    const Entity* drill = feature >= 0 ? world.Find(nav.Input().mFeatures[feature].mId) : nullptr;
    return drill && drill->mKind == EntityKind::eDrill ? drill : nullptr;
}

bool Domain::SlogPen::Shut(const World& world, s32 i) const
{
    // (SlamDoor: shut while the switch is the opposite of how it starts)
    return (world.Switch(mDoorSwitch[i]) != 0) != mStartClosed[i];
}

bool Domain::FindSlogPen(const NavGraph& nav, const World& world, const Entity& mud, const Entity& portal, SlogPen& pen)
{
    pen = SlogPen{};
    const s32 mx = mud.CentreX();
    const s32 px = portal.CentreX();
    if (!nav.Input().mIsAe || mud.mHalf || portal.mHalf || px <= mx || std::abs(portal.mY2 - mud.mY2) > 30)
    {
        return false;
    }
    const s32 at = nav.NodeAt(mx, mud.mY2, false, 12);
    if (at < 0)
    {
        return false;
    }
    pen.mFloorY = nav.Nodes()[at].mY;
    // The doors across its floor between it and the portal
    std::vector<const NavFeature*> doors;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 fx = (f.mX1 + f.mX2) / 2;
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && !f.mHalf && f.mSwitch > 1 && fx > mx && fx < px && std::abs(f.mY1 - pen.mFloorY) <= 30)
        {
            doors.push_back(&f);
        }
    }
    if (doors.size() != 4)
    {
        return false;
    }
    std::sort(doors.begin(), doors.end(), [](const NavFeature* a, const NavFeature* b)
              { return a->mX1 < b->mX1; });
    for (s32 i = 0; i < 4; i++)
    {
        pen.mDoorX[i] = (doors[i]->mX1 + doors[i]->mX2) / 2;
        pen.mDoorSwitch[i] = doors[i]->mSwitch;
        pen.mStartClosed[i] = doors[i]->mStartClosed;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eLever && !e.mHalf && e.mSwitch == pen.mDoorSwitch[i] && e.mY2 < pen.mFloorY - 40 && std::abs(e.CentreX() - pen.mDoorX[i]) < 400)
            {
                if (pen.mLever[i] != 0)
                {
                    return false;
                }
                pen.mLever[i] = e.mId;
            }
        }
        if (pen.mLever[i] == 0)
        {
            return false;
        }
    }
    // The foot switches of the floor, in the order the walk to the portal steps on them: the last door's in front of the
    // first door, the third's between the first two, the second's between the last two, the first's past the last
    const s32 from[4] = {mx, pen.mDoorX[0], pen.mDoorX[2], pen.mDoorX[3]};
    const s32 to[4] = {pen.mDoorX[0], pen.mDoorX[1], pen.mDoorX[3], px + 30};
    const s32 sw[4] = {pen.mDoorSwitch[3], pen.mDoorSwitch[2], pen.mDoorSwitch[1], pen.mDoorSwitch[0]};
    for (s32 i = 0; i < 4; i++)
    {
        bool found = false;
        for (const Entity& e : world.mEntities)
        {
            found = found || (e.mKind == EntityKind::eFootSwitch && e.mInputs[0] == 1 && !e.mHalf && e.mSwitch == sw[i] && std::abs(e.mY2 - pen.mFloorY) <= 30 && e.CentreX() > from[i] && e.CentreX() < to[i]);
        }
        if (!found)
        {
            return false;
        }
    }
    bool slog = false;
    for (const Entity& e : world.mEntities)
    {
        slog = slog || (e.mKind == EntityKind::eSlog && !e.mGone && !e.mHalf && std::abs(e.mY2 - pen.mFloorY) <= 30 && e.CentreX() > mx - 400 && e.CentreX() < px + 100);
    }
    // (one put there asleep is no entity: GameView keeps where it sleeps, and it is about as a Slog once woken)
    for (const RockAt& at : world.mSlogsAsleepAt)
    {
        slog = slog || (!at.mHalf && std::abs(at.mY - pen.mFloorY) <= 30 && at.mX > mx - 400 && at.mX < px + 100);
    }
    for (const SlogAt& at : world.mSlogs)
    {
        slog = slog || (std::abs(at.mY - pen.mFloorY) <= 30 && at.mX > mx - 400 && at.mX < px + 100);
    }
    if (!slog)
    {
        return false;
    }
    // The cells he works it from, on the floor of the levers
    const s32 cam = nav.CameraOf(mx, pen.mFloorY - 5);
    pen.mScreenEdge = (cam % 256 + 1) * nav.Input().mCamW;
    const Entity* last = world.Find(pen.mLever[3]);
    pen.mFarCell = last ? UseNode(nav, *last, nullptr) : -1;
    // (on to the far end of that floor: by the last lever he stands in the sight of the Slig of the background there,
    // which shot him as he chanted to burst it; at the end of the floor, as by hand, it didn't)
    if (pen.mFarCell >= 0)
    {
        const NavNode& use = nav.Nodes()[pen.mFarCell];
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            if (nav.Nodes()[n].mLine == use.mLine && nav.Nodes()[n].mX > nav.Nodes()[pen.mFarCell].mX)
            {
                pen.mFarCell = n;
            }
        }
    }
    for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (!c.mHalf && !c.mHazard && !c.mRide && c.mY < pen.mFloorY - 40 && pen.mFloorY - c.mY < 200 && c.mX > pen.mDoorX[1] && c.mX < pen.mDoorX[2] && nav.CameraOf(c.mX, c.mY - 5) == cam &&
            (pen.mCallCell < 0 || c.mX > nav.Nodes()[pen.mCallCell].mX))
        {
            pen.mCallCell = n;
        }
    }
    return pen.mFarCell >= 0 && pen.mCallCell >= 0 && nav.Nodes()[pen.mFarCell].mX > pen.mDoorX[3];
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
        return strict ? !world.SweepLive(*drill) : ((drill->mInputs[0] == 1 && drill->mInputs[2] == 0) || (bringLifts && !world.SweepLive(*drill)));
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

const Entity* Domain::SwitchLever(const World& world, s32 sw, bool half, s32* leverSwitch)
{
    if (sw <= 1)
    {
        return nullptr;
    }
    s32 via = sw;
    for (const Entity& logic : world.mEntities)
    {
        via = logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mSwitch == sw && logic.mInputs[0] > 1 ? logic.mInputs[0] : via;
    }
    for (s32 pass = 0; pass < 2; pass++)
    {
        const s32 want = pass == 0 ? sw : via;
        for (const Entity& e : pass == 1 && via == sw ? NoneOf<Entity>() : world.mEntities)
        {
            if ((e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing) && e.mSwitch == want && e.mOp == 2 && e.mHalf == half)
            {
                *leverSwitch = want;
                return &e;
            }
        }
    }
    return nullptr;
}

bool Domain::SackJump(const NavGraph& nav, const Entity& sack, s32* from, s32* takeoffX, bool* left)
{
    // (the run-up a running jump takes, see NavGraph::AddRunJumps)
    const s32 kRunUp = 3;
    const s32 step = NavGraph::GridStep(sack.mHalf);
    const s32 scale = sack.mHalf ? 2 : 1;
    const s32 cx = sack.CentreX();
    s32 bestDist = 0;
    bool found = false;
    // (and with none, one it hangs level with the floor of: he goes through it as he takes off. The Scrabanian
    // Temple's path 2, the sack at 209..233 beside the end of the ledge at 219.)
    for (s32 level = 0; level < 2 && !found; level++)
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // A ledge the sack hangs at head height beside, one to four cells off
        const s32 dist = std::abs(n.mX - cx);
        const bool height = level == 0 ? (n.mY - sack.mY2) * scale >= 15 && (n.mY - sack.mY2) * scale <= 75 : (n.mY - sack.mY1) * scale >= 5 && (n.mY - sack.mY2) * scale < 15;
        if (n.mHalf != sack.mHalf || n.mHazard || !height || dist * scale < 25 || dist * scale > 100)
        {
            continue;
        }
        const s32 dir = cx > n.mX ? 1 : -1;
        // No floor on from it towards the sack, and a floor not far below to come down on
        s32 fy = 0;
        if (nav.FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, &fy) >= 0)
        {
            continue;
        }
        s32 drop = 0;
        if (nav.FloorBelow(cx, n.mY + 5, n.mHalf, &fy, &drop) < 0 || drop * scale > 150 || nav.NodeAt(cx, fy, n.mHalf, 8) < 0)
        {
            continue;
        }
        // Room to get up to speed
        s32 start = static_cast<s32>(i);
        for (s32 k = 0; k < kRunUp && start >= 0; k++)
        {
            const s32 back = nav.NodeAt(nav.Nodes()[start].mX - dir * step, n.mY, n.mHalf, 8);
            start = back >= 0 && nav.Nodes()[back].mLine == n.mLine && !nav.Nodes()[back].mHazard && !nav.Nodes()[back].mLow ? back : -1;
        }
        if (start >= 0 && (!found || dist < bestDist))
        {
            found = true;
            bestDist = dist;
            *from = start;
            *takeoffX = n.mX;
            *left = dir < 0;
        }
    }
    return found;
}

bool Domain::AoSackOverGap(const NavGraph& nav, const Entity& sack, s32* from, s32* takeoffX, bool* left)
{
    if (nav.Input().mIsAe)
    {
        return false;
    }
    // (the run-up a running jump takes, see NavGraph::AddRunJumps)
    const s32 kRunUp = 3;
    const s32 step = NavGraph::GridStep(sack.mHalf);
    const s32 scale = sack.mHalf ? 2 : 1;
    const s32 sx = sack.mX1;
    bool found = false;
    s32 bestDist = 0;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // The end of a floor the sack hangs at head height beside, within two cells, with no floor under the sack
        // on that level
        const s32 dist = std::abs(n.mX - sx);
        if (n.mHalf != sack.mHalf || n.mHazard || dist == 0 || dist * scale > 50 || (n.mY - sack.mY2) * scale < 5 || (n.mY - sack.mY2) * scale > 75)
        {
            continue;
        }
        const s32 dir = sx > n.mX ? 1 : -1;
        s32 fy = 0;
        if (nav.FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, &fy) >= 0 || nav.FloorNear(sx, n.mY, n.mHalf, 12, &fy) >= 0)
        {
            continue;
        }
        // A running jump off it that way over the gap, to a floor past the sack
        bool across = false;
        for (const NavEdge& e : nav.Edges())
        {
            across = across || (e.mFrom == static_cast<s32>(i) && e.mKind == EdgeKind::eRunJump && (nav.Nodes()[e.mTo].mX - sx) * dir > 0 && std::abs(nav.Nodes()[e.mTo].mY - n.mY) <= 20);
        }
        if (!across)
        {
            continue;
        }
        // Room to get up to speed
        s32 start = static_cast<s32>(i);
        for (s32 k = 0; k < kRunUp && start >= 0; k++)
        {
            const s32 back = nav.NodeAt(nav.Nodes()[start].mX - dir * step, n.mY, n.mHalf, 8);
            start = back >= 0 && nav.Nodes()[back].mLine == n.mLine && !nav.Nodes()[back].mHazard && !nav.Nodes()[back].mLow ? back : -1;
        }
        if (start >= 0 && (!found || dist < bestDist))
        {
            found = true;
            bestDist = dist;
            *from = start;
            *takeoffX = n.mX;
            *left = dir < 0;
        }
    }
    return found;
}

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

bool Domain::GlukkonWay(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, const Entity& lock, std::vector<Goap::Fact>* needs, std::vector<s32>* nodes, std::vector<bool>* hops, std::vector<bool>* lifts, bool bringLifts)
{
    return GlukkonWayTo(nav, world, x, y, half, lock.mX1 + 3, lock.mX2 - 3, lock.mY2, needs, nodes, hops, lifts, bringLifts);
}

bool Domain::GlukkonWayTo(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 x1, s32 x2, s32 toY, std::vector<Goap::Fact>* needs, std::vector<s32>* nodes, std::vector<bool>* hops, std::vector<bool>* lifts, bool bringLifts)
{
    const s32 start = nav.NodeAt(x, y, half, 12);
    if (start < 0)
    {
        return false;
    }
    const s32 step = NavGraph::GridStep(half);
    const std::size_t count = nav.Nodes().size();
    struct Came final
    {
        s32 mFrom = -1;
        s32 mCost = -1;
        bool mHop = false;
        // (a ride on a lift a Slig works for it)
        bool mLift = false;
        // The switch the step waits on and the value it wants (0: none)
        s32 mSwitch = 0;
        s32 mValue = 0;
        // The lift stop the lift has to be brought to first (-1: none)
        s32 mLiftNeed = -1;
    };
    std::vector<Came> came(count);
    came[start].mCost = 0;
    std::vector<bool> done(count, false);
    const auto gate = [&](s32 x1, s32 x2, s32 floorY, s32& sw, s32& value)
    {
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == half && f.mX1 < std::max(x1, x2) && f.mX2 > std::min(x1, x2) && f.mY1 <= floorY + 4 && f.mY2 >= floorY - 40)
            {
                sw = f.mSwitch;
                value = f.mStartClosed ? 1 : 0;
                return true;
            }
        }
        return false;
    };
    // The frames until a drill that is going is in a cell (looked at every 60, as far as kGlukkonDrillAhead), or -1
    std::vector<s32> drillAt(count, -2);
    const auto drillIn = [&](s32 node)
    {
        if (drillAt[node] != -2)
        {
            return drillAt[node];
        }
        drillAt[node] = -1;
        const NavNode& n = nav.Nodes()[node];
        // (measured: Director Phleg died of one that came down on him as its point got to 40 over the floor)
        const s32 tall = half ? 23 : 45;
        for (s32 t = 0; t <= kGlukkonDrillAhead && drillAt[node] < 0; t += 60)
        {
            for (const SweepAt& sweep : world.mSweeps)
            {
                s32 ax = 0;
                s32 ay = 0;
                s32 bx = 0;
                s32 by = 0;
                if (sweep.mHalf == half && sweep.mPhase != 0 && sweep.At(t, ax, ay, bx, by) && ax < n.mX + step / 2 && bx > n.mX - step / 2 && ay <= n.mY && by >= n.mY - tall)
                {
                    drillAt[node] = t;
                    break;
                }
            }
        }
        return drillAt[node];
    };
    s32 goal = -1;
    for (;;)
    {
        s32 cur = -1;
        for (std::size_t n = 0; n < count; n++)
        {
            if (!done[n] && came[n].mCost >= 0 && (cur < 0 || came[n].mCost < came[cur].mCost))
            {
                cur = static_cast<s32>(n);
            }
        }
        if (cur < 0)
        {
            break;
        }
        done[cur] = true;
        const NavNode& at = nav.Nodes()[cur];
        if (at.mX >= x1 && at.mX <= x2 && std::abs(at.mY - toY) <= 30)
        {
            goal = cur;
            break;
        }
        const auto relax = [&](s32 to, bool hop, s32 sw, s32 value, bool lift = false)
        {
            if (to < 0 || done[to])
            {
                return;
            }
            // (onto a lift's stop on foot only where the lift is: there is no floor there without it. From another
            // cell of that stop it is: he is on the lift.)
            // (or, with bringLifts, once Abe has brought it there: Key::LiftAt)
            s32 liftNeed = -1;
            if (!lift && nav.Nodes()[to].mLiftStop >= 0 && nav.Nodes()[to].mLiftStop != at.mLiftStop)
            {
                const NavFeature& stop = nav.Input().mFeatures[nav.Nodes()[to].mLiftStop];
                if (!world.LiftAtStop(stop.mX1, stop.mX2, nav.Nodes()[to].mY, stop.mA != 0))
                {
                    if (!bringLifts)
                    {
                        return;
                    }
                    liftNeed = nav.Nodes()[to].mLiftStop;
                }
            }
            // (a cell with a mine that is still there: once the mine is gone. Not with a gate to wait on too.)
            if (nav.Nodes()[to].mHazard)
            {
                const Entity* mine = nullptr;
                for (const Entity& e : world.mEntities)
                {
                    if (e.mKind == EntityKind::eMine && !e.mGone && e.mHalf == half && std::abs(e.CentreX() - nav.Nodes()[to].mX) <= step / 2 && std::abs(e.mY2 - nav.Nodes()[to].mY) <= 30)
                    {
                        mine = &e;
                    }
                }
                if (mine && (sw > 1 || hop))
                {
                    return;
                }
                if (mine)
                {
                    sw = mine->mSwitch;
                    value = 1;
                }
            }
            // (a switch that is not as it has to be: dear, so that a way that waits on nothing is the one found)
            const bool waits = sw > 1 && (world.Switch(sw) != 0) != (value != 0);
            // (a cell a drill is in, or soon will be: not gone into; one it comes to later: dear, the dearer the
            // sooner, so that of two cells of a lift it waits in the one the drill gets to last. Bonewerkz'
            // Executive Office, measured: on the lift's near cell Director Phleg was drilled 40 frames on, with
            // 240 more to be had in its far one.)
            const s32 drill = drillIn(to);
            if (drill >= 0 && drill <= 60)
            {
                return;
            }
            const s32 cost = came[cur].mCost + 1 + (hop ? 2 : 0) + (lift ? 30 : 0) + (waits ? 1000 : 0) + (liftNeed >= 0 ? 1000 : 0) + (drill > 0 ? (kGlukkonDrillAhead + 60 - drill) / 6 : 0);
            if (came[to].mCost < 0 || cost < came[to].mCost)
            {
                came[to].mFrom = cur;
                came[to].mCost = cost;
                came[to].mHop = hop;
                came[to].mLift = lift;
                came[to].mSwitch = waits ? sw : 0;
                came[to].mValue = value;
                came[to].mLiftNeed = liftNeed;
            }
        };
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const s32 nx = at.mX + dir * step;
            s32 sw = 0;
            s32 value = 0;
            // (not through a wall: it is knocked back from one)
            if (nav.Walled(at.mX, nx, at.mY, half))
            {
                continue;
            }
            gate(at.mX, nx, at.mY, sw, value);
            const s32 next = nav.NodeAt(nx, at.mY, half, 12);
            if (next >= 0 && std::abs(nav.Nodes()[next].mX - nx) <= step / 2)
            {
                // (onto a trap door only while it is shut, and with a jump over it the other way: open, it walks
                // into the hole. Zulag 9's second executive office, the door of 192 opened by its voice lock.)
                const s32 door = nav.Nodes()[next].mTrapDoor;
                const bool onDoor = door >= 0 && door != at.mTrapDoor && nav.Input().mFeatures[door].mSwitch > 1 && sw == 0;
                if (onDoor)
                {
                    const NavFeature& trap = nav.Input().mFeatures[door];
                    relax(next, false, trap.mSwitch, trap.mStartClosed ? 0 : 1);
                    // (and walked onto open, down through it to the floor under: the way down a voice lock's door. Zulag
                    // 9's third executive office, the Glukkon by the door of 195 on its way to level 3.)
                    const NavNode& on = nav.Nodes()[next];
                    for (s32 down = 40; down <= 420; down += 10)
                    {
                        const s32 under = nav.NodeAt(on.mX, on.mY + down * (half ? 1 : 2) / 2, half, 5);
                        if (under >= 0 && std::abs(nav.Nodes()[under].mX - on.mX) <= step / 2)
                        {
                            relax(under, false, trap.mSwitch, trap.mStartClosed ? 1 : 0);
                            break;
                        }
                    }
                }
                else
                {
                    relax(next, false, sw, value);
                }
                if (!nav.Nodes()[next].mHazard && !onDoor)
                {
                    continue;
                }
            }
            // A jump over what is in the way (mines, a gap): it comes down kGlukkonJump cells on
            for (s32 k = kGlukkonJump; k <= kGlukkonJump && sw == 0; k++)
            {
                const s32 lx = at.mX + dir * k * step;
                const s32 land = nav.NodeAt(lx, at.mY, half, 12);
                if (land >= 0 && std::abs(nav.Nodes()[land].mX - lx) <= step / 2 && !nav.Nodes()[land].mHazard)
                {
                    s32 gsw = 0;
                    s32 gvalue = 0;
                    if (!gate(at.mX, lx, at.mY, gsw, gvalue) && !nav.Walled(at.mX, lx, at.mY, half))
                    {
                        relax(land, true, 0, 0);
                    }
                    break;
                }
            }
            // Off the end of the floor, down to the one under it
            if (next < 0)
            {
                for (s32 down = 30; down <= 200; down += 10)
                {
                    const s32 under = nav.NodeAt(nx, at.mY + down * (half ? 1 : 2) / 2, half, 5);
                    if (under >= 0 && std::abs(nav.Nodes()[under].mX - nx) <= step / 2)
                    {
                        relax(under, false, sw, value);
                        break;
                    }
                }
            }
        }
        // A lift it stands on, worked by a Slig it has told to (Slig.cpp: "Do it" to one that stands in the middle
        // of a lift at one of its floors): to the lift's other stops. From a cell of the platform that is not its
        // middle, which is the Slig's. (Bonewerkz' Executive Office: "make him 'Do it' again to work the lift".)
        if (at.mLiftStop >= 0)
        {
            const NavFeature& here = nav.Input().mFeatures[at.mLiftStop];
            if (std::abs(at.mX - (here.mX1 + here.mX2) / 2) >= step / 2)
            {
                for (std::size_t n = 0; n < count; n++)
                {
                    const NavNode& other = nav.Nodes()[n];
                    if (static_cast<s32>(n) != cur && other.mLiftStop >= 0 && other.mHalf == half && std::abs(other.mX - at.mX) <= 2 && std::abs(other.mY - at.mY) > 20 &&
                        std::abs(nav.Input().mFeatures[other.mLiftStop].mX1 - here.mX1) <= 12)
                    {
                        relax(static_cast<s32>(n), false, 0, 0, true);
                    }
                }
            }
        }
        // Down through a trap door it stands on, when that opens (it is open only a moment: whatever opens it
        // does so while the Glukkon stands there)
        if (at.mTrapDoor >= 0)
        {
            const NavFeature& trap = nav.Input().mFeatures[at.mTrapDoor];
            for (s32 down = 40; down <= 420 && trap.mSwitch > 1; down += 10)
            {
                const s32 under = nav.NodeAt(at.mX, at.mY + down * (half ? 1 : 2) / 2, half, 5);
                if (under >= 0 && std::abs(nav.Nodes()[under].mX - at.mX) <= step / 2)
                {
                    relax(under, false, trap.mSwitch, trap.mStartClosed ? 1 : 0);
                    break;
                }
            }
        }
        // A teleporter it stands in takes it to the other one when its switch changes
        for (const Entity& tele : world.mEntities)
        {
            // (one with no switch is where the other one comes out: it takes nothing back)
            if (tele.mKind != EntityKind::eTeleporter || tele.mSwitch <= 1 || tele.mHalf != half || at.mX < tele.mX1 || at.mX > tele.mX2 || std::abs(at.mY - tele.mY2) > 30)
            {
                continue;
            }
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind == EntityKind::eTeleporter && other.mId != tele.mId && other.mInputs[1] == tele.mInputs[2])
                {
                    // (taken as a wait on its switch being on: it is off until the lock there is answered, and by
                    // then he is gone from it)
                    relax(nav.NodeAt(other.CentreX(), other.mY2, half, 30), false, tele.mSwitch, 1);
                }
            }
        }
    }
    if (goal < 0)
    {
        return false;
    }
    std::vector<s32> way;
    for (s32 n = goal; n >= 0; n = came[n].mFrom)
    {
        way.push_back(n);
    }
    std::reverse(way.begin(), way.end());
    for (s32 n : way)
    {
        if (needs && came[n].mSwitch > 1)
        {
            needs->push_back({Key::Switch(came[n].mSwitch), came[n].mValue});
        }
        if (needs && came[n].mLiftNeed >= 0)
        {
            needs->push_back({Key::LiftAt(came[n].mLiftNeed), 1});
        }
        if (nodes)
        {
            nodes->push_back(n);
        }
        if (hops)
        {
            hops->push_back(came[n].mHop);
        }
        if (lifts)
        {
            lifts->push_back(came[n].mLift);
        }
    }
    return true;
}

s32 Domain::UseNode(const NavGraph& nav, const Entity& entity, bool* faceLeft, s32 firstSide)
{
    const s32 step = NavGraph::GridStep(entity.mHalf);
    const s32 cx = entity.CentreX();
    bool left = false;
    s32 node = -1;
    switch (entity.mKind)
    {
        case EntityKind::eLever:
        {
            // In its TLV, the lever one cell ahead
            const s32 leverX = nav.SnapUp(cx - step / 2, entity.mHalf);
            for (s32 i = 0; i < 2 && node < 0; i++)
            {
                const s32 side = i == 0 ? firstSide : -firstSide;
                const s32 x = leverX + side * step;
                if (x >= entity.mX1 && x <= entity.mX2)
                {
                    node = nav.NodeAt(x, entity.mY2, entity.mHalf, 30);
                    left = side > 0;
                    // (a cell nothing leads into is no place to stand, walled off as it is: the other side then)
                    bool into = false;
                    for (const NavEdge& e : nav.Edges())
                    {
                        into = into || e.mTo == node;
                    }
                    // (nor is one with a wall between it and the lever: Necrum's path 6, the lever at 412,360)
                    const s32 leverNode = nav.NodeAt(leverX, entity.mY2, entity.mHalf, 30);
                    bool reaches = leverNode < 0 || node < 0;
                    for (const NavEdge& e : nav.Edges())
                    {
                        reaches = reaches || (e.mFrom == node && e.mTo == leverNode) || (e.mFrom == leverNode && e.mTo == node);
                    }
                    // (nor one under a ceiling too low to stand up under: a lever is pulled standing. The Scrabanian
                    // Temple's path 2, the lever at 1565,795 with the overhang at 1529..1553 over its left side: rolled
                    // to 1539, he stayed crouched there until the Scrab came. Not one low only for a drill that goes by
                    // overhead: he stands up there when it is away, the Mines' path 4.)
                    if (node >= 0 && i == 0 && (!into || !reaches || (nav.Nodes()[node].mLow && nav.Nodes()[node].mSweepHigh < 0)))
                    {
                        node = -1;
                    }
                    // (nor, with another side to it, the cell a door stands in: every way into it waits on a
                    // switch. The Barracks' first path: Lever#7005 at 2187,1500 with the slam door it opens in
                    // the cell at 2162, pulled from 2212.)
                    if (node >= 0 && i == 0)
                    {
                        // (a door, shut, whose box that cell's middle is in: not an electric wall beside it, which
                        // the lever by it is there to turn off. The Mines' path 3, the Slogs' trap at 2337,1500.)
                        bool barred = false;
                        for (const NavFeature& f : nav.Input().mFeatures)
                        {
                            barred = barred || (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mStartClosed && f.mHalf == entity.mHalf && x >= f.mX1 && x <= f.mX2 && entity.mY2 >= f.mY1 - 10 && entity.mY2 <= f.mY2 + 10);
                        }
                        // (and no way into it that does not wait on a switch: a gate he can walk up to from one
                        // side is where its lever is pulled from as ever)
                        for (const NavEdge& e : nav.Edges())
                        {
                            s32 sw = 0;
                            s32 value = 0;
                            barred = barred && (e.mTo != node || nav.Condition(e, &sw, &value));
                        }
                        const s32 other = nav.NodeAt(leverX - side * step, entity.mY2, entity.mHalf, 30);
                        if (barred && other >= 0 && leverX - side * step >= entity.mX1 && leverX - side * step <= entity.mX2)
                        {
                            node = -1;
                        }
                    }
                }
            }
            break;
        }
        case EntityKind::ePullRing:
        {
            // Under the ring, on the floor he can jump up to it from: he reaches 75 and jumps 22
            s32 fy = 0;
            const s32 ringY = entity.mY1 + entity.mInputs[0];
            if (nav.FloorBelow(cx, ringY, entity.mHalf, &fy) >= 0 && fy - ringY <= (entity.mHalf ? 48 : 96))
            {
                node = nav.NodeAt(cx, fy, entity.mHalf, 8);
            }
            if (node < 0)
            {
                node = nav.NodeAt(cx, entity.mY2, entity.mHalf, 40);
            }
            break;
        }
        case EntityKind::eWorkWheel:
        case EntityKind::eHandStone:
        case EntityKind::eBrew:
            node = nav.NodeAt(cx, entity.mY2, entity.mHalf, 40);
            break;
        case EntityKind::eSlapLock:
        {
            // From the cell beside it, facing it (the slap reaches a cell ahead)
            for (s32 i = 0; i < 2 && node < 0; i++)
            {
                const s32 side = i == 0 ? firstSide : -firstSide;
                node = nav.NodeAt(cx + side * step, entity.mY2, entity.mHalf, 30);
                left = side > 0;
            }
            break;
        }
        case EntityKind::eBirdPortal:
        {
            // A few cells off, either side, with nothing between it and the portal
            const s32 at = nav.NodeAt(cx, entity.mY2, entity.mHalf, 30);
            s32 bestCells = 0;
            for (s32 side = -1; side <= 1 && at >= 0; side += 2)
            {
                s32 cur = at;
                for (s32 cells = 1; cells <= 3; cells++)
                {
                    s32 next = -1;
                    const NavNode& n = nav.Nodes()[cur];
                    for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount && next < 0; i++)
                    {
                        const NavEdge& e = nav.Edges()[i];
                        // (nor a door: a walk that waits on a switch. The final Zulag's Shrykull portal at 1287,980, with
                        // the slam door of 200, which its own rescue opens, two cells to the left of it.)
                        s32 sw = 0;
                        s32 value = 0;
                        // (AE, saving them all: or a roll that is one only for a drill going over it, with no ceiling: the Mudomo
                        // vault's path 15, the portal at 1262,719 under the drills that sorry to its angry worker stops. Chanted
                        // for from the portal's own cell, its doves were scared off, every time.)
                        const bool drillRoll = e.mKind == EdgeKind::eRoll && nav.Input().mIsAe && nav.Input().mSaves &&
                            !nav.CeilingOver(n.mX, n.mY, n.mHalf) && !nav.CeilingOver(nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY, n.mHalf);
                        if ((e.mKind == EdgeKind::eWalk || drillRoll) && nav.Nodes()[e.mTo].mLine == n.mLine && (nav.Nodes()[e.mTo].mX - n.mX) * side > 0 && !nav.Condition(e, &sw, &value))
                        {
                            next = e.mTo;
                        }
                    }
                    if (next < 0)
                    {
                        break;
                    }
                    cur = next;
                    if (cells > bestCells)
                    {
                        bestCells = cells;
                        node = cur;
                        left = side > 0;
                    }
                }
            }
            if (node < 0)
            {
                node = at;
            }
            break;
        }
        case EntityKind::eRockSack:
        {
            // It hangs over the floor: the cell under it
            s32 fy = 0;
            if (nav.FloorBelow(cx, entity.mY1, entity.mHalf, &fy) >= 0 && fy - entity.mY2 <= (entity.mHalf ? 50 : 100))
            {
                node = nav.NodeAt(cx, fy, entity.mHalf, 8);
            }
            // (AO's Abe does not jump up as high: one more than 75 over the floor is hit with a running jump off a
            // ledge beside it where there is one. The Scrabanian Temple's path 2: the sack at 564 hangs 84 over the
            // floor, out of reach of a jump up there, and level with the end of the ledge at 527: "jump off the
            // ledge to the right and get the rock that you knocked loose". 76 is an assumed bound: AO sacks at 76
            // or less have only ever been seen hit from under them.)
            s32 jumpFrom = -1;
            s32 takeoffX = 0;
            bool jumpLeft = false;
            if (node >= 0 && !nav.Input().mIsAe && (fy - entity.mY2) * (entity.mHalf ? 2 : 1) > 76 && SackJump(nav, entity, &jumpFrom, &takeoffX, &jumpLeft))
            {
                node = jumpFrom;
                left = jumpLeft;
            }
            else if (AoSackOverGap(nav, entity, &jumpFrom, &takeoffX, &jumpLeft))
            {
                node = jumpFrom;
                left = jumpLeft;
            }
            if (node < 0)
            {
                s32 takeoffX = 0;
                SackJump(nav, entity, &node, &takeoffX, &left);
            }
            break;
        }
        case EntityKind::eMine:
            node = nav.NodeAt(cx, entity.mY2, entity.mHalf, 30);
            break;
        case EntityKind::eMudokon:
            // Its own cell: where Abe stands to talk to it is up to the task
            node = nav.NodeAt(entity.mLive ? entity.mLiveX : cx, entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, 30);
            break;
        default:
            break;
    }
    if (faceLeft)
    {
        *faceLeft = left;
    }
    return node;
}

bool Domain::FlierFar(const NavInput& in, const FlierAt& flier, s32 abeX, s32 abeY, const NavNode* next)
{
    // Not one whose track is nowhere near him or the next thing he has to do: it sees what is on its screen, and
    // a screen is 375 by 260. (Bonewerkz' path 2: the one over the mines' floor at 2657..3660,1190, with him
    // at 1900,360. His place was taken for the near end of its track, and he hid from it for eighteen
    // thousand frames.)
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    if (!FlierTrack(in, flier.mX, flier.mY - 15, x1, y1, x2, y2, nullptr, nullptr, 3))
    {
        return false;
    }
    const s32 camW = std::max(1, in.mCamW);
    const auto far = [&](s32 x, s32 y)
    {
        return x < std::min(x1, x2) - camW || x > std::max(x1, x2) + camW || y < std::min(y1, y2) - 260 || y > std::max(y1, y2) + 260;
    };
    return far(abeX, abeY) && (!next || far(next->mX, next->mY));
}

bool Domain::TooFastToWalk(const NavGraph& nav, const World& world, const NavNode& cell)
{
    // (half his box, at a walk: a cell wide and a pixel stood, three more ahead of him walking)
    const s32 step = NavGraph::GridStep(cell.mHalf);
    const s32 mine = step / 2 + 4;
    // (wherever it is on its way down just now: asked while it was three frames from the floor the cell was said
    // to be clear, and that was when the walk under it was chosen)
    const std::vector<RockAt> fallers = world.FallersKnown();
    for (const RockAt& r : fallers)
    {
        if (r.mEvery <= 0 || r.mFallIn < 0 || r.mBoxX2 <= r.mBoxX1 || r.mHalf != cell.mHalf || r.mY > cell.mY + 5 || cell.mX + mine < r.mBoxX1 || cell.mX - mine > r.mBoxX2)
        {
            continue;
        }
        s32 fy = 0;
        if (nav.FloorBelow(r.mX, r.mY, r.mHalf, &fy) >= 0 && fy < cell.mY - 5)
        {
            continue;
        }
        // (through under it: its width and his at a walk, 9 frames a cell; it is back after its wait and the
        // few frames of its fall)
        const s32 through = (r.mBoxX2 - r.mBoxX1 + 2 * mine) * 9 / step;
        // (as long as its round is too long: at full scale the crate of 1675 in Bonewerkz' boilers, 19 wide and back
        // every 18, is 18 to walk under by this, and he was hit)
        if (through >= r.mEvery + 3)
        {
            return true;
        }
    }
    return false;
}

bool Domain::FallersBar(const NavGraph& nav, const World& world, const NavEdge& e)
{
    if (world.mFallers.empty() && world.mFallersAt.empty())
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    // (not a walk in under one where it can be hopped over, GoToTask::HopsOver: made dear, the way round by a drop
    // that ends under another was the cheaper. Where there is no clear cell three on to hop to, a walk in is
    // barred like the rest: a ledge that ends under the crate.)
    if (TooFastToWalk(nav, world, to))
    {
        if (e.mKind != EdgeKind::eWalk)
        {
            return true;
        }
        if (!TooFastToWalk(nav, world, from))
        {
            const s32 step = NavGraph::GridStep(from.mHalf);
            const s32 dir = to.mX > from.mX ? 1 : -1;
            const s32 over = nav.NodeAt(from.mX + dir * 3 * step, from.mY, from.mHalf, 4);
            return over < 0 || nav.Nodes()[over].mLine != from.mLine || TooFastToWalk(nav, world, nav.Nodes()[over]);
        }
        return false;
    }
    if (e.mKind != EdgeKind::eRunJump && e.mKind != EdgeKind::eHop)
    {
        return false;
    }
    // (wherever each is on its way down just now: counted only while it was over him, the jump was the way again
    // for the frames one of them was under his floor)
    s32 over = 0;
    const std::vector<RockAt> fallers = world.FallersKnown();
    for (const RockAt& r : fallers)
    {
        over += r.mEvery > 0 && r.mFallIn >= 0 && r.mHalf == from.mHalf && std::abs(r.mY - std::min(from.mY, to.mY)) < 200 && r.mX > std::min(from.mX, to.mX) && r.mX < std::max(from.mX, to.mX) ? 1 : 0;
    }
    return over >= 2;
}

bool Domain::FlierTrack(const NavInput& in, s32 fx, s32 fy, s32& x1, s32& y1, s32& x2, s32& y2, std::vector<std::pair<s32, s32>>* ends, std::vector<NavLine>* lines, s32 join)
{
    static const s32 kTrackLine = 8;
    // The line nearest to it, then every line that shares an end with one already taken
    std::vector<bool> taken(in.mLines.size(), false);
    s64 best = -1;
    s32 first = -1;
    for (std::size_t i = 0; i < in.mLines.size(); i++)
    {
        const NavLine& line = in.mLines[i];
        if (line.mType != kTrackLine)
        {
            continue;
        }
        const s64 mx = (line.mX1 + line.mX2) / 2 - fx;
        const s64 my = (line.mY1 + line.mY2) / 2 - fy;
        const s64 dist = mx * mx + my * my;
        if (best < 0 || dist < best)
        {
            best = dist;
            first = static_cast<s32>(i);
        }
    }
    if (first < 0)
    {
        return false;
    }
    taken[first] = true;
    for (bool more = true; more;)
    {
        more = false;
        for (std::size_t i = 0; i < in.mLines.size(); i++)
        {
            const NavLine& a = in.mLines[i];
            if (taken[i] || a.mType != kTrackLine)
            {
                continue;
            }
            for (std::size_t k = 0; k < in.mLines.size() && !taken[i]; k++)
            {
                const NavLine& b = in.mLines[k];
                // (the Barracks' path 14 has ends of one track three apart, 808,1442 and 811,1439: asked for with
                // 3 where its levers and its flying Sligs' ways are worked out. Everywhere at 3, its path 7 had
                // other Sligs for its flying Slig, from a deadly place.)
                const auto same = [join](s32 px, s32 py, s32 qx, s32 qy)
                {
                    return std::abs(px - qx) <= join && std::abs(py - qy) <= join;
                };
                if (taken[k] && (same(a.mX1, a.mY1, b.mX1, b.mY1) || same(a.mX1, a.mY1, b.mX2, b.mY2) || same(a.mX2, a.mY2, b.mX1, b.mY1) || same(a.mX2, a.mY2, b.mX2, b.mY2)))
                {
                    taken[i] = true;
                    more = true;
                }
            }
        }
    }
    bool any = false;
    std::vector<std::pair<s32, s32>> points;
    for (std::size_t i = 0; i < in.mLines.size(); i++)
    {
        if (!taken[i])
        {
            continue;
        }
        const NavLine& line = in.mLines[i];
        x1 = any ? std::min({x1, line.mX1, line.mX2}) : std::min(line.mX1, line.mX2);
        x2 = any ? std::max({x2, line.mX1, line.mX2}) : std::max(line.mX1, line.mX2);
        y1 = any ? std::min({y1, line.mY1, line.mY2}) : std::min(line.mY1, line.mY2);
        y2 = any ? std::max({y2, line.mY1, line.mY2}) : std::max(line.mY1, line.mY2);
        any = true;
        if (lines)
        {
            lines->push_back(line);
        }
        points.push_back({line.mX1, line.mY1});
        points.push_back({line.mX2, line.mY2});
    }
    if (ends)
    {
        // (an end is a point only one of its lines has)
        ends->clear();
        for (const std::pair<s32, s32>& p : points)
        {
            s32 count = 0;
            for (const std::pair<s32, s32>& q : points)
            {
                count += std::abs(p.first - q.first) <= 2 && std::abs(p.second - q.second) <= 2 ? 1 : 0;
            }
            if (count == 1)
            {
                ends->push_back(p);
            }
        }
    }
    return true;
}

std::vector<ThrowSpot> Domain::ThrowSpots(const NavGraph& nav, s32 x, s32 y, bool half, const World* world)
{
    // Which throw to like when several hit: the ones that roll along the floor are in the air the shortest
    // time, and a throw from the mine's own floor needs no climb
    static const ThrowSpot::Kind kKinds[] = {ThrowSpot::eDown, ThrowSpot::eCrouched, ThrowSpot::eUp, ThrowSpot::eForward, ThrowSpot::eLob};
    const s32 scale = half ? 2 : 1;
    // The mine sits in the middle of its cell, on its floor
    const s32 mineNode = nav.NodeAt(x, y, half, 12);
    const s32 mineX = mineNode >= 0 ? nav.Nodes()[mineNode].mX : x;
    const s32 mineY = mineNode >= 0 ? nav.Nodes()[mineNode].mY : y;
    std::vector<ThrowSpot> spots;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // (where a mine was is a place to stand once it is gone)
        // (nor where a drill comes by: a throw takes too long)
        // (AO: nor a cell by a screen's edge, which he can't stop in coming from inside the screen (GoToTask::CellGoal): the
        // stop slides him over onto the next screen. The Stock Yards' way back, path 3: the throw at the mines by the bird
        // portal from the left end of the ledge at 4336,697 took him over onto the Slig's screen, where it shot him.)
        if (n.mHalf != half || (n.mHazard && n.mClear < 0) || (n.mSweep >= 0 && (!world || world->SweepOver(n.mX, n.mY, n.mHalf))) ||
            (!nav.Input().mIsAe && nav.AtScreenEdge(static_cast<s32>(i))))
        {
            continue;
        }
        const s32 dy = (n.mY - mineY) * scale;
        const s32 dx = std::abs(n.mX - mineX) * scale;
        if (dx == 0 || dx > 450 || std::abs(dy) > 200)
        {
            continue;
        }
        // Not from inside the blast
        if (dx <= ThrowArc::kBlastX && std::abs(dy) <= ThrowArc::kBlastY)
        {
            continue;
        }
        // Crouching at the top of a hoist is climbing down it
        bool hoistTop = false;
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            hoistTop = hoistTop || nav.Edges()[e].mKind == EdgeKind::eHoistDown;
        }
        const s32 level = std::abs(dy) <= 10 ? 0 : (dy > 0 ? -1 : 1);
        const s32 cells = (dx + 12) / 25;
        for (std::size_t k = 0; k < sizeof(kKinds) / sizeof(kKinds[0]); k++)
        {
            const ThrowSpot::Kind kind = kKinds[k];
            // (under a low ceiling there is only the crouched throw)
            if ((n.mLow && kind != ThrowSpot::eCrouched) || (hoistTop && kind == ThrowSpot::eCrouched))
            {
                continue;
            }
            const ThrowArc::Point target{mineX, mineY};
            const ThrowArc::Flight flight = ThrowArc::Throw(nav, n.mX, n.mY, half, mineX < n.mX, kind, &target);
            const s32 hit = flight.mHit;
            if (hit < 0)
            {
                continue;
            }
            // (AO: nor from where the grenade's own blast reaches him, where it lies when it goes off)
            if (!nav.Input().mIsAe && !flight.mPoints.empty())
            {
                const ThrowArc::Point& end = flight.mPoints.back();
                if (std::abs(end.mX - n.mX) * scale <= ThrowArc::kGrenadeKillX && (n.mY - end.mY) * scale >= -ThrowArc::kGrenadeKillUp && (n.mY - end.mY) * scale <= ThrowArc::kGrenadeKillDown)
                {
                    continue;
                }
            }
            ThrowSpot spot;
            spot.mSure = flight.mSure;
            spot.mNode = static_cast<s32>(i);
            spot.mKind = kind;
            spot.mCells = cells;
            spot.mLevel = level;
            // (the ones that may miss last)
            spot.mOrder = (flight.mSure ? 0 : 100000) + (level == 0 ? 0 : 1000) + static_cast<s32>(k) * 100 + hit;
            if (n.mClear >= 0)
            {
                spot.mNeeds.push_back(nav.Input().mFeatures[n.mClear].mSwitch);
            }
            for (const NavNode& other : nav.Nodes())
            {
                // (nor another cell of the same mine: at half scale a mine is over two cells, and the rock that
                // gets to the nearer of them first has got to the mine. Bonewerkz' path 3: the one at 2584,91 was to
                // be gone before it could be thrown at, and there was no way out of the path.)
                if (other.mClear < 0 || other.mHalf != half || (other.mX == mineX && other.mY == mineY) ||
                    (mineNode >= 0 && nav.Nodes()[mineNode].mClear >= 0 && nav.Input().mFeatures[other.mClear].mSwitch == nav.Input().mFeatures[nav.Nodes()[mineNode].mClear].mSwitch))
                {
                    continue;
                }
                // Any blast on the screen knocks Abe over if he is standing (not crouched), and he falls on a mine
                // that is a cell or two from him (measured: Mines path 4, the first throw, one cell behind him)
                const s32 swNear = nav.Input().mFeatures[other.mClear].mSwitch;
                if (kind != ThrowSpot::eCrouched && std::abs(other.mX - n.mX) * scale <= 62 && std::abs(other.mY - n.mY) * scale <= 30 && std::find(spot.mNeeds.begin(), spot.mNeeds.end(), swNear) == spot.mNeeds.end())
                {
                    spot.mNeeds.push_back(swNear);
                }
                // A mine the rock gets to first takes it, and one by where he stands that the rock comes to at
                // all takes him with it: those have to be gone. (A blast sets no other mine off.)
                const s32 first = ThrowArc::HitFrame(flight, other.mX, other.mY, half, false);
                const bool nearHim = std::abs(other.mX - n.mX) * scale <= ThrowArc::kBlastX && std::abs(other.mY - n.mY) * scale <= ThrowArc::kBlastY;
                const s32 sw = nav.Input().mFeatures[other.mClear].mSwitch;
                if (first >= 0 && (first <= hit || nearHim) && std::find(spot.mNeeds.begin(), spot.mNeeds.end(), sw) == spot.mNeeds.end())
                {
                    spot.mNeeds.push_back(sw);
                }
            }
            // A slam door in the rock's way has to be open: shut it is a wall, eighty high, a cell wide
            for (const NavFeature& door : nav.Input().mFeatures)
            {
                if (door.mKind != FeatureKind::eBarrier || !door.mSolid || door.mHalf != half)
                {
                    continue;
                }
                const s32 left = door.mX1 - 5;
                const s32 right = door.mX1 + NavGraph::GridStep(half) + 5;
                const s32 top = door.mY2 - 88 / scale;
                const s32 bottom = door.mY2 + 6;
                bool through = false;
                for (s32 f = 0; f + 1 <= hit && f + 1 < static_cast<s32>(flight.mPoints.size()); f++)
                {
                    const ThrowArc::Point& a = flight.mPoints[f];
                    const ThrowArc::Point& b = flight.mPoints[f + 1];
                    through = through || (std::max(a.mX, b.mX) >= left && std::min(a.mX, b.mX) <= right && std::max(a.mY, b.mY) >= top && std::min(a.mY, b.mY) <= bottom);
                }
                if (through)
                {
                    spot.mOpen.push_back({door.mSwitch, door.mStartClosed ? 1 : 0});
                }
            }
            // (a crouched throw along the floor goes under a drill that is overhead)
            const s32 top = std::min(n.mY, mineY) - (level == 0 && kind == ThrowSpot::eCrouched ? 30 : 70) / scale;
            for (const Entity& drill : world ? world->mEntities : NoneOf<Entity>())
            {
                if (drill.mKind == EntityKind::eDrill && drill.mHalf == half && drill.mX1 <= std::max(n.mX, mineX) && drill.mX2 >= std::min(n.mX, mineX) && drill.mY1 <= std::max(n.mY, mineY) && drill.mY2 >= top)
                {
                    spot.mDrill = drill.mId;
                }
            }
            spots.push_back(spot);
        }
    }
    std::stable_sort(spots.begin(), spots.end(), [](const ThrowSpot& a, const ThrowSpot& b)
                     { return a.mOrder < b.mOrder; });
    return spots;
}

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
    return any;
}

// Down onto a floor into the beat of a Slig awake there that is so short that he lands in it wherever it is: it is
// never far enough off to be got by, and nor is there time to get off its floor. The Slig, or 0. (Zulag 14: down at
// 1650,980 by the Slig at 1625 bounded by 1575..1699, six times shot.)
// AE, saving them all: an edge onto another floor where a Paramite has too little of that floor behind it to back off from
// him (Domain::ParamiteCornered's rule), from where it is or, while it is not about, where the map puts it (one that
// patrols; not one up its web). A way of its own (Regions), and taken unseen (Crossings). The Mudomo vault's path 12 on
// the way back from path 11: up the hoist onto the floor of 1100 by the Paramite of 637, and the hop onto the narrow
// ledge of 612,940 with the Paramite of 612 on it: "Chant, then climb past the Paramite, and hop across the three narrow
// ledges".
static bool OntoCorneredParamite(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& at = nav.Nodes()[e.mTo];
    if (!nav.Input().mSaves || !nav.Input().mIsAe || at.mLine < 0 || at.mLine == nav.Nodes()[e.mFrom].mLine)
    {
        return false;
    }
    const NavLine& line = nav.Input().mLines[at.mLine];
    const s32 lo = std::min(line.mX1, line.mX2);
    const s32 hi = std::max(line.mX1, line.mX2);
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != at.mHalf)
        {
            continue;
        }
        s32 px = para.CentreX();
        s32 py = para.mY2;
        bool live = false;
        bool taken = para.mInputs[0] != 0;
        for (const ParamiteAt& p : world.mParamites)
        {
            if (p.mId == para.mId)
            {
                px = p.mX;
                py = p.mY;
                live = true;
                taken = p.mPossessed || p.Hidden();
            }
        }
        (void)live;
        const s32 on = nav.NodeAt(px, py, at.mHalf, 30);
        if (taken || on < 0 || nav.Nodes()[on].mLine != at.mLine || Domain::WallBetween(nav, px, at.mX, at.mY, at.mHalf) || Domain::GateBetween(nav, world, px, at.mX, at.mY, at.mHalf))
        {
            continue;
        }
        const s32 room = px >= at.mX ? hi - at.mX : at.mX - lo;
        if (room < 8 * NavGraph::GridStep(at.mHalf))
        {
            return true;
        }
    }
    return false;
}

static u32 NarrowBeatLanding(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    // (not into a shadow: he is not seen there wherever it is. Zulag 9's first level, "hop off the edge of your
    // platform to land in the shadows while the Slig's back is turned", down by the Slig of 500..576.)
    // (AO the same, with its map's beats: Scrabania's path 1, out of the well onto the floor of the bell, by the Slig
    // of 3412..3462)
    // (and out of a well, whichever way it throws him: Scrabania's path 1, up out of the well at 3600,785 onto the
    // floor of the bell, into that Slig's beat)
    if ((to.mY <= from.mY + 30 && e.mKind != EdgeKind::eWell) || to.mHidden || to.mHiddenStill)
    {
        return 0;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != to.mHalf || slig.mBeatMax <= slig.mBeatMin || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        const s32 cell = NavGraph::GridStep(slig.mHalf);
        const s32 at = Domain::SligNode(nav, slig);
        // (its bounds: it turns two cells short of each, Slig::Brain_21_Walking, so within six cells it walks two
        // at most. Into the bounds themselves: one beside them is got to as its back is turned, Zulag 9's first level,
        // the hop from 587,340 to 487 by the Slig of 500..576.)
        if (at >= 0 && nav.Nodes()[at].mLine == to.mLine && slig.mBeatMax - slig.mBeatMin <= 6 * cell && to.mX >= slig.mBeatMin && to.mX <= slig.mBeatMax)
        {
            // (nor with a shadow by the beat on that floor: he goes from it to it as the Slig turns, GoToTask. Zulag
            // 9's sixth level, "drop and immediately sneak one step forward to the shadow. When the Slig passes you,
            // sneak right to the shadow beside the SoulStorm Brew Machine".)
            bool shade = false;
            for (const NavNode& n : nav.Nodes())
            {
                shade = shade || (n.mLine == to.mLine && (n.mHidden || n.mHiddenStill) && n.mX >= slig.mBeatMin - 2 * cell && n.mX <= slig.mBeatMax + 2 * cell);
            }
            if (!shade)
            {
                return slig.mId;
            }
        }
    }
    return 0;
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
    return at.mHalf == lock.mHalf && at.mX >= lock.mX1 + 4 && at.mX <= lock.mX2 - 4 && at.mY >= lock.mY1 && at.mY <= lock.mY2;
}

// The naked Sligs and the armed ones on the floor a Slig taken over walks it shoots: the floor by a locker for
// guns that its way goes along is clear after, and that floor is no gate on its way, it is what clears it. The
// Barracks' Slig Bunks (path 7): "if ever you need another one, pull the lever on the upper left" for the Slig
// that walks to the lever of the electric wall past the locker at 1075, where a crawler has put on pants.
static void LockersCleared(const NavGraph& nav, const World& world, const std::vector<s32>& way, std::vector<Goap::Fact>& pre, std::vector<Goap::Fact>& gives)
{
    for (const Entity& locker : world.mEntities)
    {
        bool along = false;
        for (s32 edge : way)
        {
            const NavNode& n = nav.Nodes()[nav.Edges()[edge].mTo];
            along = along || (n.mHalf == locker.mHalf && std::abs(n.mY - locker.mY2) <= 30 && std::abs(n.mX - locker.CentreX()) <= World::kLockerReach);
        }
        if (locker.mKind == EntityKind::ePantsLocker && along)
        {
            gives.push_back({Key::Switch(locker.mSwitch), 1});
            pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(locker.mSwitch), 1}), pre.end());
        }
    }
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
        if (node >= 0 && on[node])
        {
            met.push_back(e.mId);
        }
    }
    return met;
}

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

bool Domain::GateBetween(const NavGraph& nav, const World& world, s32 x1, s32 x2, s32 y, bool half)
{
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 gx = (f.mX1 + f.mX2) / 2;
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == half && std::abs(f.mY2 - y) * (half ? 2 : 1) <= 30 && gx > std::min(x1, x2) && gx < std::max(x1, x2) && world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0))
        {
            return true;
        }
    }
    return false;
}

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

s32 Domain::RunFrames(const NavGraph& nav, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    const s32 cells = std::abs(to.mX - from.mX) / std::max(1, NavGraph::GridStep(from.mHalf));
    switch (e.mKind)
    {
        case EdgeKind::eWalk:
        case EdgeKind::eRoll:
            return 4 * std::max(1, cells);
        case EdgeKind::eFall:
        case EdgeKind::eHoistDown:
            return 21;
        case EdgeKind::eHoistUp:
            return 40;
        case EdgeKind::eHop:
            return 16;
        case EdgeKind::eRunJump:
            return 9 + 4 * cells;
        case EdgeKind::eWell:
            return 40;
        default:
            return std::max(6, e.mCost);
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

bool Domain::ParamitePack(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
{
    if (world.mParamites.empty())
    {
        return false;
    }
    const s32 at = nav.NodeAt(x, y, half, 12);
    if (at < 0)
    {
        return false;
    }
    s32 count = 0;
    for (const ParamiteAt& p : world.mParamites)
    {
        if (p.mPossessed || p.Hidden() || p.mHalf != half)
        {
            continue;
        }
        const s32 on = nav.NodeAt(p.mX, p.mY, p.mHalf, 30);
        count += on >= 0 && nav.Nodes()[on].mLine == nav.Nodes()[at].mLine && !WallBetween(nav, p.mX, x, y, half) && !GateBetween(nav, world, p.mX, x, y, half) ? 1 : 0;
    }
    return count >= 2;
}

bool Domain::ParamiteCornered(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
{
    // Paramite.cpp, Brain_Patrol_State_1_IdleForAbe: one on its own backs off from him while he is within six
    // cells of it, and turns on him ("HittingAbe") once the end of its floor is within two cells behind it. So a
    // place on its floor with less than those eight cells between it and the end on the Paramite's side is one
    // where it has nowhere left to go (measured: the Mudomo vault's path 12, up the hoist at 587,1100 with the
    // Paramite at 637 and the floor ending at 750: dead 36 frames later).
    const s32 at = nav.NodeAt(x, y, half, 12);
    if (at < 0 || nav.Nodes()[at].mLine < 0)
    {
        return false;
    }
    const NavLine& line = nav.Input().mLines[nav.Nodes()[at].mLine];
    const s32 lo = std::min(line.mX1, line.mX2);
    const s32 hi = std::max(line.mX1, line.mX2);
    const s32 cell = NavGraph::GridStep(half);
    for (const ParamiteAt& p : world.mParamites)
    {
        if (p.mPossessed || p.Hidden() || p.mHalf != half)
        {
            continue;
        }
        const s32 on = nav.NodeAt(p.mX, p.mY, p.mHalf, 30);
        if (on < 0 || nav.Nodes()[on].mLine != nav.Nodes()[at].mLine || WallBetween(nav, p.mX, x, y, half) || GateBetween(nav, world, p.mX, x, y, half))
        {
            continue;
        }
        const s32 room = p.mX >= x ? hi - x : x - lo;
        if (room < 8 * cell)
        {
            return true;
        }
    }
    return false;
}

bool Domain::ParamiteWall(const NavGraph& nav, s32 x1, s32 x2, s32 y, bool half)
{
    const s32 at = y - (half ? 10 : 20);
    for (const NavLine& line : nav.Input().mLines)
    {
        const bool is = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
        if (is && line.mX1 == line.mX2 && line.mX1 > std::min(x1, x2) && line.mX1 < std::max(x1, x2) && std::min(line.mY1, line.mY2) <= at && std::max(line.mY1, line.mY2) >= at)
        {
            return true;
        }
    }
    return false;
}

s32 Domain::ParamiteFloor(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 tolerance)
{
    const s32 n = nav.NodeAt(x, y, half, tolerance);
    const s32 cell = NavGraph::GridStep(half);
    if (n < 0 || std::abs(nav.Nodes()[n].mX - x) > cell / 2 + 1 || GateBetween(nav, world, nav.Nodes()[n].mX - cell / 2, nav.Nodes()[n].mX + cell / 2, nav.Nodes()[n].mY, half))
    {
        return -1;
    }
    if (nav.Nodes()[n].mLiftStop < 0)
    {
        return n;
    }
    for (const LiftAt& lift : world.mLifts)
    {
        if (nav.Nodes()[n].mX >= lift.mX1 && nav.Nodes()[n].mX <= lift.mX2 && std::abs(lift.mY - nav.Nodes()[n].mY) <= 6)
        {
            return n;
        }
    }
    return -1;
}

bool Domain::ParamiteRoute(const NavGraph& nav, const World& world, s32 from, s32 to, std::vector<ParaLeg>* legs, s32* cost, bool webHops)
{
    if (from < 0 || to < 0)
    {
        return false;
    }
    const bool half = nav.Nodes()[from].mHalf;
    const s32 cell = NavGraph::GridStep(half);
    const s32 scale = half ? 2 : 1;
    struct Way final
    {
        s32 mTo;
        s32 mCost;
        ParaLeg::Kind mKind;
        s32 mX;
    };
    // (Paramite.cpp looks for walls 20 over its feet, 10 at half its size: lower than a Scrab, so it goes under
    // blocks that stop one. The Mudomo vault's path 5, under the block at 1268 that hangs to 19 over the floor.)
    const auto wall = [&](s32 x1, s32 x2, s32 y)
    {
        const s32 at = y - 20 / scale;
        for (const NavLine& line : nav.Input().mLines)
        {
            const bool is = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
            if (is && line.mX1 == line.mX2 && line.mX1 > std::min(x1, x2) && line.mX1 < std::max(x1, x2) && std::min(line.mY1, line.mY2) <= at && std::max(line.mY1, line.mY2) >= at)
            {
                return true;
            }
        }
        return false;
    };
    const auto standable = [&](s32 n)
    {
        if (n < 0 || nav.Nodes()[n].mHalf != half)
        {
            return false;
        }
        // (not in a gate that is shut)
        if (GateBetween(nav, world, nav.Nodes()[n].mX - cell / 2, nav.Nodes()[n].mX + cell / 2, nav.Nodes()[n].mY, half))
        {
            return false;
        }
        if (nav.Nodes()[n].mLiftStop < 0)
        {
            return true;
        }
        for (const LiftAt& lift : world.mLifts)
        {
            if (nav.Nodes()[n].mX >= lift.mX1 && nav.Nodes()[n].mX <= lift.mX2 && std::abs(lift.mY - nav.Nodes()[n].mY) <= 6)
            {
                return true;
            }
        }
        return false;
    };
    const auto rocky = [&](s32 n)
    {
        for (const RockAt& r : world.mFallers)
        {
            if (r.mHalf == half && std::abs(r.mX - nav.Nodes()[n].mX) <= 40 / scale)
            {
                return true;
            }
        }
        return false;
    };
    const auto ways = [&](s32 n, std::vector<Way>& out)
    {
        const NavNode& a = nav.Nodes()[n];
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const s32 nx = a.mX + dir * cell;
            if (wall(a.mX, nx, a.mY) || GateBetween(nav, world, a.mX, nx, a.mY, half))
            {
                continue;
            }
            const s32 next = nav.NodeAt(nx, a.mY, half, 6);
            const bool on = standable(next) && std::abs(nav.Nodes()[next].mX - nx) <= cell / 2;
            if (on)
            {
                // (not to stand by where rocks fall, if it can be helped: one beside the gap they fall into is
                // under them. The sixth Mudomo vault: dead at 1378 by the rocks at 1393.)
                out.push_back({next, rocky(next) ? 40 : 1, ParaLeg::eWalk, 0});
            }
            // A gap within three cells: a hop to the fourth cell
            bool gap = !on;
            for (s32 k = 2; k <= 3 && !gap; k++)
            {
                const s32 gx = a.mX + dir * k * cell;
                const s32 g = nav.NodeAt(gx, a.mY, half, 6);
                gap = !(standable(g) && std::abs(nav.Nodes()[g].mX - gx) <= cell / 2);
            }
            const s32 hx = a.mX + dir * 4 * cell;
            const s32 over = nav.NodeAt(hx, a.mY, half, 8);
            if (gap && standable(over) && std::abs(nav.Nodes()[over].mX - hx) <= cell / 2 && !wall(a.mX, hx, a.mY) && !GateBetween(nav, world, a.mX, hx, a.mY, half))
            {
                out.push_back({over, rocky(over) ? 45 : 6, ParaLeg::eHop, 0});
            }
            if (on)
            {
                continue;
            }
            // No floor on: off the end to what is under it
            s32 fy = 0;
            s32 height = 0;
            if (nav.FloorBelow(nx, a.mY + 1, half, &fy, &height) >= 0 && height * scale < 170)
            {
                const s32 under = nav.NodeAt(nx, fy, half, 6);
                if (standable(under))
                {
                    out.push_back({under, 4 + height * scale / 25, ParaLeg::eFall, 0});
                }
            }
        }
        for (const NavLine& l : nav.Input().mLines)
        {
            if (l.mType != 8)
            {
                continue;
            }
            const s32 x = (l.mX1 + l.mX2) / 2;
            const s32 top = std::min(l.mY1, l.mY2);
            const s32 bottom = std::max(l.mY1, l.mY2);
            // (AE, saving them: hopped into from a floor beside it, up to four cells off and facing it: a hop that meets a
            // web has hold of it (Paramite::Motion_5_Hop, WebCollision), some 22 over the floor it went from. Then up it
            // or down it. The Mudomo vault's path 14, from the ledge at 662,700 to the web at 625, from 612,640 to the one
            // at 539, and from 537,720 to the one at 475: "jump left and hold up on the D-pad to grab the web. Climb up and
            // jump left again, slide down, jump left again and climb up again". Dear, so as to be the way only where it
            // is the only one.)
            if (webHops && nav.Input().mIsAe && nav.Input().mSaves && std::abs(x - a.mX) > cell / 2 && std::abs(x - a.mX) <= 4 * cell && top <= a.mY - 20 / scale && bottom >= a.mY - 25 / scale &&
                standable(n) && !wall(a.mX, x, a.mY))
            {
                s32 hopOver = nav.NodeAt(x - cell / 2, top, half, 20);
                hopOver = standable(hopOver) && std::abs(nav.Nodes()[hopOver].mX - x) <= cell ? hopOver : nav.NodeAt(x + cell / 2, top, half, 20);
                s32 hopFy = 1000000;
                for (s32 off : {0, -cell / 2, cell / 2})
                {
                    s32 y = 0;
                    if (nav.FloorBelow(x + off, bottom - 25, half, &y) >= 0 && y < hopFy)
                    {
                        hopFy = y;
                    }
                }
                const s32 hopUnder = hopFy - bottom <= 50 / scale ? nav.NodeAt(x, hopFy, half, 13) : -1;
                const bool overOk = standable(hopOver) && std::abs(nav.Nodes()[hopOver].mX - x) <= cell;
                const bool underOk = standable(hopUnder) && (!overOk || nav.Nodes()[hopOver].mY < nav.Nodes()[hopUnder].mY);
                const s32 hopCost = 30 + (bottom - top) * scale / 25;
                if (overOk && hopOver != n && nav.Nodes()[hopOver].mLine != a.mLine)
                {
                    out.push_back({hopOver, hopCost, ParaLeg::eHop, x});
                }
                if (underOk && hopUnder != n && nav.Nodes()[hopUnder].mLine != a.mLine)
                {
                    out.push_back({hopUnder, hopCost, ParaLeg::eHop, x});
                }
            }
            if (std::abs(x - a.mX) > cell)
            {
                continue;
            }
            // (at its top it steps off half a cell to a side, onto a floor within 20 of the top; at its foot onto
            // the floor within 50 under it)
            s32 over = nav.NodeAt(x - cell / 2, top, half, 20);
            over = standable(over) && std::abs(nav.Nodes()[over].mX - x) <= cell ? over : nav.NodeAt(x + cell / 2, top, half, 20);
            // (a web at the very end of the floor under it: looked for half a cell to either side as well)
            s32 fy = 1000000;
            for (s32 off : {0, -cell / 2, cell / 2})
            {
                s32 y = 0;
                if (nav.FloorBelow(x + off, bottom - 25, half, &y) >= 0 && y < fy)
                {
                    fy = y;
                }
            }
            s32 under = fy - bottom <= 50 / scale ? nav.NodeAt(x, fy, half, 13) : -1;
            if (!standable(over) || !standable(under) || std::abs(nav.Nodes()[over].mX - x) > cell || nav.Nodes()[over].mY >= nav.Nodes()[under].mY)
            {
                continue;
            }
            const s32 climb = 8 + (bottom - top) * scale / 25;
            if (n == under)
            {
                out.push_back({over, climb, ParaLeg::eWebUp, x});
            }
            if (n == over)
            {
                out.push_back({under, climb, ParaLeg::eWebDown, x});
            }
        }
    };
    const std::size_t count = nav.Nodes().size();
    std::vector<s32> best(count, 1000000);
    std::vector<s32> prev(count, -1);
    std::vector<Way> by(count, Way{-1, 0, ParaLeg::eWalk, 0});
    std::vector<char> done(count, 0);
    best[from] = 0;
    for (;;)
    {
        s32 at = -1;
        for (std::size_t i = 0; i < count; i++)
        {
            if (!done[i] && best[i] < 1000000 && (at < 0 || best[i] < best[at]))
            {
                at = static_cast<s32>(i);
            }
        }
        if (at < 0 || at == to)
        {
            break;
        }
        done[at] = 1;
        std::vector<Way> out;
        ways(at, out);
        for (const Way& w : out)
        {
            if (best[at] + w.mCost < best[w.mTo])
            {
                best[w.mTo] = best[at] + w.mCost;
                prev[w.mTo] = at;
                by[w.mTo] = w;
            }
        }
    }
    if (best[to] >= 1000000)
    {
        return false;
    }
    if (cost)
    {
        *cost = best[to];
    }
    if (legs)
    {
        std::vector<ParaLeg> back;
        for (s32 n = to; n != from; n = prev[n])
        {
            ParaLeg leg;
            leg.mKind = by[n].mKind;
            leg.mTo = n;
            leg.mX = by[n].mX;
            // (a walk that goes on is one walk)
            if (leg.mKind == ParaLeg::eWalk && !back.empty() && back.back().mKind == ParaLeg::eWalk)
            {
                continue;
            }
            back.push_back(leg);
        }
        legs->assign(back.rbegin(), back.rend());
    }
    return true;
}

std::vector<u32> Domain::ParamiteTour(const NavGraph& nav, const World& world, s32 from)
{
    std::vector<u32> tour;
    s32 at = from;
    for (;;)
    {
        const Entity* next = nullptr;
        s32 nextNode = -1;
        s32 nextCost = 0;
        for (const Entity& ring : world.mEntities)
        {
            if (ring.mKind != EntityKind::ePullRing || ring.mGone || ring.mSwitch <= 1 || world.Switch(ring.mSwitch) != 0 || std::find(tour.begin(), tour.end(), ring.mId) != tour.end())
            {
                continue;
            }
            const s32 under = UseNode(nav, ring, nullptr);
            s32 cost = 0;
            if (under >= 0 && at >= 0 && nav.Nodes()[under].mHalf == nav.Nodes()[at].mHalf && ParamiteRoute(nav, world, at, under, nullptr, &cost) && (!next || cost < nextCost))
            {
                next = &ring;
                nextNode = under;
                nextCost = cost;
            }
        }
        if (!next)
        {
            break;
        }
        tour.push_back(next->mId);
        at = nextNode;
    }
    return tour;
}

bool Domain::ParamiteOrdersFrom(const NavGraph& nav, const World& world, u32 paramite, s32 from, ParamiteOrders& out)
{
    out = ParamiteOrders{};
    if (from < 0 || !nav.Input().mIsAe)
    {
        return false;
    }
    const bool half = nav.Nodes()[from].mHalf;
    const s32 cell = NavGraph::GridStep(half);
    struct Other final
    {
        u32 mId;
        s32 mX;
        s32 mY;
        s32 mNode;
        s32 mCam;
    };
    std::vector<Other> others;
    for (const Entity& p : world.mEntities)
    {
        if (p.mKind != EntityKind::eParamite || p.mGone || p.mId == paramite || p.mHalf != half)
        {
            continue;
        }
        s32 px = p.CentreX();
        s32 py = p.mY2;
        bool down = p.mInputs[0] == 0;
        for (const ParamiteAt& live : world.mParamites)
        {
            if (live.mId == p.mId)
            {
                px = live.mX;
                py = live.mY;
                down = !live.Hidden() && !live.mPossessed;
            }
        }
        const s32 at = down ? nav.NodeAt(px, py, half, 20) : -1;
        if (at >= 0)
        {
            others.push_back({p.mId, px, py, at, nav.CameraOf(px, py - 5)});
        }
    }
    // (a ring straight over where one stands, of its size, still to pull)
    const auto ringOver = [&](s32 line, s32 x, const std::vector<u32>& not_)
    {
        for (const Entity& r : world.mEntities)
        {
            if (r.mKind != EntityKind::ePullRing || r.mGone || r.mHalf != half || r.mSwitch <= 1 || world.Switch(r.mSwitch) != 0 || std::find(not_.begin(), not_.end(), r.mId) != not_.end())
            {
                continue;
            }
            const s32 u = UseNode(nav, r, nullptr);
            if (u >= 0 && nav.Nodes()[u].mLine == line && std::abs(r.CentreX() - x) <= cell / 2)
            {
                return r.mId;
            }
        }
        return 0u;
    };
    std::set<s32> cams;
    for (const Other& o : others)
    {
        cams.insert(o.mCam);
    }
    for (const s32 cam : cams)
    {
        ParamiteOrders orders;
        std::set<s32> lines;
        for (const Other& o : others)
        {
            if (o.mCam != cam)
            {
                continue;
            }
            lines.insert(nav.Nodes()[o.mNode].mLine);
            const u32 work = ringOver(nav.Nodes()[o.mNode].mLine, o.mX, orders.mWork);
            if (work)
            {
                orders.mWork.push_back(work);
            }
        }
        if (orders.mWork.empty())
        {
            continue;
        }
        // Where it speaks from: a cell of that screen off their floors it can be walked to, the nearest of a few
        std::vector<s32> spots;
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (n.mHalf == half && !n.mRide && lines.count(n.mLine) == 0 && nav.CameraOf(n.mX, n.mY - 5) == cam && ParamiteFloor(nav, world, n.mX, n.mY, half) >= 0)
            {
                spots.push_back(static_cast<s32>(i));
            }
        }
        const NavNode& at = nav.Nodes()[from];
        std::sort(spots.begin(), spots.end(), [&](s32 a, s32 b)
                  { return std::abs(nav.Nodes()[a].mX - at.mX) + std::abs(nav.Nodes()[a].mY - at.mY) < std::abs(nav.Nodes()[b].mX - at.mX) + std::abs(nav.Nodes()[b].mY - at.mY); });
        std::set<s32> tried;
        for (const s32 spot : spots)
        {
            if (tried.size() >= 6 || !tried.insert(nav.Nodes()[spot].mLine).second)
            {
                continue;
            }
            if (spot == from || ParamiteRoute(nav, world, from, spot, nullptr))
            {
                orders.mTalk = spot;
                break;
            }
        }
        if (orders.mTalk < 0)
        {
            continue;
        }
        // Then each, followed toward it: its floor's end two cells on stops it, or a wall, or a gate the first rings do
        // not open (Paramite::Brain_8, Check_IsOnEndOfLine(dir, 2), WallHit a cell on)
        const s32 tx = nav.Nodes()[orders.mTalk].mX;
        for (const Other& o : others)
        {
            if (o.mCam != cam)
            {
                continue;
            }
            orders.mHeard.push_back(o.mId);
            const s32 dir = tx < o.mX ? -1 : 1;
            s32 x = nav.Nodes()[o.mNode].mX;
            for (s32 k = 0; k < 30; k++)
            {
                const s32 next = x + dir * cell;
                if (ParamiteFloor(nav, world, x + 2 * dir * cell, o.mY, half) < 0 || ParamiteWall(nav, x, next, o.mY, half))
                {
                    break;
                }
                // (a gate in the cell it goes into, or between: one standing on a cell's mark is in that cell)
                bool shut = false;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 gx = (f.mX1 + f.mX2) / 2;
                    if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == half && std::abs(f.mY2 - o.mY) * (half ? 2 : 1) <= 30 &&
                        (dir < 0 ? gx >= next - cell / 2 && gx < x : gx > x && gx <= next + cell / 2) && world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0))
                    {
                        bool opened = false;
                        for (const u32 id : orders.mWork)
                        {
                            const Entity* r = world.Find(id);
                            opened = opened || (r && r->mSwitch == f.mSwitch && f.mStartClosed);
                        }
                        shut = shut || !opened;
                    }
                }
                if (shut)
                {
                    break;
                }
                x = next;
            }
            std::vector<u32> taken = orders.mWork;
            taken.insert(taken.end(), orders.mFollow.begin(), orders.mFollow.end());
            const u32 follow = x != nav.Nodes()[o.mNode].mX ? ringOver(nav.Nodes()[o.mNode].mLine, x, taken) : 0u;
            if (follow)
            {
                orders.mFollow.push_back(follow);
            }
        }
        if (orders.mWork.size() + orders.mFollow.size() > out.mWork.size() + out.mFollow.size())
        {
            out = orders;
        }
    }
    return out.mTalk >= 0;
}

bool Domain::ParamiteWebElsewhere(const NavGraph& nav, const World& world, s32 topNode)
{
    const NavNode& top = nav.Nodes()[topNode];
    const s32 cam = nav.CameraOf(top.mX, top.mY - 5);
    // (the first floor under a web Paramite, where it comes down)
    const auto under = [&](const Entity& q)
    {
        s32 found = -1;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (!c.mRide && c.mHalf == top.mHalf && std::abs(c.mX - q.CentreX()) <= NavGraph::GridStep(top.mHalf) / 2 + 1 && c.mY > q.mY2 && (found < 0 || c.mY < nav.Nodes()[found].mY))
            {
                found = static_cast<s32>(n);
            }
        }
        return found;
    };
    const auto web = [&](const Entity& q)
    {
        return q.mKind == EntityKind::eParamite && !q.mGone && q.mInputs[0] != 0 && q.mInputs[1] > 1 && q.mHalf == top.mHalf && nav.CameraOf(q.CentreX(), q.mY2 - 5) == cam;
    };
    for (const Entity& p : world.mEntities)
    {
        if (!web(p) || std::abs(p.CentreX() - top.mX) > 250 || p.mY2 > top.mY)
        {
            continue;
        }
        const s32 over = under(p);
        if (over < 0 || nav.Nodes()[over].mLine != top.mLine)
        {
            continue;
        }
        for (const Entity& q : world.mEntities)
        {
            const s32 other = web(q) && q.mInputs[1] == p.mInputs[1] ? under(q) : -1;
            if (other >= 0 && nav.Nodes()[other].mLine != top.mLine)
            {
                return true;
            }
        }
    }
    return false;
}

bool Domain::ParamiteWebHoist(const NavGraph& nav, const World& world, const NavEdge& e)
{
    // (or the running jump that catches its hoist, NavGraph::AddLedgeCatches)
    const bool catches = e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist;
    if (nav.Input().mIsAe || (e.mKind != EdgeKind::eHoistUp && !catches))
    {
        return false;
    }
    const NavNode& top = nav.Nodes()[e.mTo];
    const s32 cam = nav.CameraOf(top.mX, top.mY - 5);
    for (const Entity& p : world.mEntities)
    {
        // (a web one of the map, within a few cells of the top, its switch set by a zone the top is in)
        if (p.mKind != EntityKind::eParamite || p.mGone || p.mInputs[0] == 0 || p.mInputs[1] <= 1 || p.mHalf != top.mHalf || std::abs(p.CentreX() - top.mX) > 250 || p.mY2 > top.mY ||
            nav.CameraOf(p.CentreX(), p.mY2 - 5) != cam)
        {
            continue;
        }
        // (and over the top's own floor: one that comes down onto another is no matter to the hang. The escape's cam 2:
        // of sw3's two, the one of 2553 comes down on the ledge of 2488..2663, his way on.)
        const s32 under = nav.NodeAt(p.CentreX(), top.mY, top.mHalf, 12);
        if (under < 0 || nav.Nodes()[under].mLine != top.mLine)
        {
            continue;
        }
        bool zone = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            zone = zone || (f.mKind == FeatureKind::eSwitchZone && f.mSwitch == p.mInputs[1] && (f.mAnyScale || f.mHalf == top.mHalf) && top.mX >= f.mX1 && top.mX <= f.mX2 && top.mY - 5 >= f.mY1 && top.mY - 5 <= f.mY2);
        }
        if (!zone)
        {
            continue;
        }
        if (world.Switch(p.mInputs[1]) == 0)
        {
            return true;
        }
        // (down already: while it is on the ledge's floor)
        for (const ParamiteAt& live : world.mParamites)
        {
            const s32 at = live.mId != p.mId || live.mPossessed || live.Hidden() ? -1 : nav.NodeAt(live.mX, live.mY, live.mHalf, 30);
            if (at >= 0 && nav.Nodes()[at].mLine == top.mLine)
            {
                return true;
            }
        }
    }
    return false;
}

bool Domain::PackLevel(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    s32 count = 0;
    s32 level = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eParamite || e.mGone || e.mHalf != n.mHalf || nav.CameraOf(e.CentreX(), e.mY2 - 5) != cam)
        {
            continue;
        }
        count++;
        level += std::abs(e.mY2 - n.mY) * (n.mHalf ? 2 : 1) <= 30 ? 1 : 0;
    }
    return count >= 2 && level >= 1;
}

bool Domain::FleechPen(const NavGraph& nav, const World& world, const Entity& lever, s32* gate, s32* open, s32* shut, std::vector<u32>* group)
{
    std::vector<u32> woken;
    for (const Entity& f : world.mEntities)
    {
        if (f.mKind == EntityKind::eFleech && !f.mGone && world.mFleechKilled.count(f.mId) == 0 && lever.mSwitch > 1 && f.mSwitch == lever.mSwitch && f.mHalf == lever.mHalf)
        {
            woken.push_back(f.mId);
        }
    }
    if (woken.empty())
    {
        return false;
    }
    for (std::size_t fi = 0; fi < nav.Input().mFeatures.size(); fi++)
    {
        const NavFeature& g = nav.Input().mFeatures[fi];
        if (g.mKind != FeatureKind::eBarrier || !g.mSolid || g.mSwitch <= 1 || g.mSwitch == lever.mSwitch || !g.mStartClosed || g.mHalf != lever.mHalf)
        {
            continue;
        }
        const s32 gx = (g.mX1 + g.mX2) / 2;
        const Entity* on = nullptr;
        const Entity* off = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eFootSwitch && e.mSwitch == g.mSwitch && e.mHalf == g.mHalf && std::abs(e.mY2 - g.mY2) <= 30)
            {
                on = e.mOp == 0 ? &e : on;
                off = e.mOp == 1 ? &e : off;
            }
        }
        const bool leverLeft = lever.CentreX() < gx;
        if (!on || !off || (on->CentreX() < gx) == leverLeft || (off->CentreX() < gx) != leverLeft)
        {
            continue;
        }
        const s32 a = nav.NodeAt(on->CentreX(), on->mY2, g.mHalf, 30);
        const s32 b = nav.NodeAt(off->CentreX(), off->mY2, g.mHalf, 30);
        if (a < 0 || b < 0)
        {
            continue;
        }
        *gate = static_cast<s32>(fi);
        *open = a;
        *shut = b;
        *group = woken;
        return true;
    }
    return false;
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

bool Domain::WebUp(const NavGraph& nav, s32 from, s32 to, s32* webX)
{
    // Paramite.cpp: one that is played grabs a web (a track line, type 8) within a cell ahead of it as it comes
    // down from a jump, climbs it while up is held, and at its top steps off onto a floor half a cell to a side
    // that lies within 20 of the top.
    const NavNode& a = nav.Nodes()[from];
    const NavNode& b = nav.Nodes()[to];
    if (a.mHalf != b.mHalf || b.mY >= a.mY)
    {
        return false;
    }
    const s32 cell = NavGraph::GridStep(a.mHalf);
    for (const NavLine& l : nav.Input().mLines)
    {
        const s32 x = (l.mX1 + l.mX2) / 2;
        const s32 top = std::min(l.mY1, l.mY2);
        const s32 bottom = std::max(l.mY1, l.mY2);
        if (l.mType != 8 || bottom < a.mY - 20 || top > a.mY - 20 || std::abs(b.mY - top) > 20)
        {
            continue;
        }
        // (the floor at its foot, and the one it steps off onto: half a cell to either side of its top)
        const s32 under = nav.NodeAt(x, a.mY, a.mHalf, 12);
        s32 over = nav.NodeAt(x + cell / 2, b.mY, b.mHalf, 12);
        over = over >= 0 && nav.Nodes()[over].mLine == b.mLine ? over : nav.NodeAt(x - cell / 2, b.mY, b.mHalf, 12);
        // (floor all the way to its foot: another floor's line at the same height counts, and so does a lift's
        // platform between the two)
        bool floor = under >= 0;
        for (s32 fx = std::min(a.mX, x); floor && fx <= std::max(a.mX, x); fx += cell)
        {
            floor = nav.NodeAt(fx, a.mY, a.mHalf, 6) >= 0;
        }
        if (!floor || over < 0 || nav.Nodes()[over].mLine != b.mLine || WallBetween(nav, a.mX, x, a.mY, a.mHalf) || WallBetween(nav, nav.Nodes()[over].mX, b.mX, b.mY, b.mHalf))
        {
            continue;
        }
        if (webX)
        {
            *webX = x;
        }
        return true;
    }
    return false;
}

u32 Domain::RideOntoSlig(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    // (onto it from another floor, or got on on it)
    if (!to.mRide || (from.mRide && from.mLine == to.mLine))
    {
        return 0;
    }
    for (const Entity& slig : world.mEntities)
    {
        const s32 at = slig.mKind == EntityKind::eSlig ? SligNode(nav, slig) : -1;
        if (at >= 0 && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && !slig.mHalf && nav.Nodes()[at].mLine == to.mLine)
        {
            return slig.mId;
        }
    }
    return 0;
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

s32 Domain::MountFrom(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& at = nav.Nodes()[node];
    const World::MountAt& mount = world.mMount;
    if (at.mRide || at.mHalf || at.mTwin < 0 || nav.AtScreenEdge(node))
    {
        return -1;
    }
    if (mount.mLive)
    {
        // (on a lift's platform with it, at whichever of its stops: the lift carries it as it does him)
        if (!mount.mRidden && mount.mPath == nav.Input().mPath && at.mLiftStop >= 0)
        {
            const NavFeature& stop = nav.Input().mFeatures[at.mLiftStop];
            if (mount.mX >= stop.mX1 && mount.mX <= stop.mX2)
            {
                return 0;
            }
            // (AO: or on a floor just over the platform, whose end is over it: told to follow him there, it walks off that end
            // and comes down onto the platform by him. Paramonia's path 5: "lower the elevator to the bottom. Call your Elum
            // and head to the top"; measured, from the lift at 8707,2247 the Elum at 8757,2150 came down to 8707,2246.)
            const s32 drop = at.mY - mount.mY;
            if (!nav.Input().mIsAe && drop > 40 && drop <= 150 && nav.CameraOf(at.mX, at.mY - 5) == nav.CameraOf(mount.mX, mount.mY - 5) &&
                std::abs(mount.mX - (stop.mX1 + stop.mX2) / 2) <= 125)
            {
                // (the ends of its own floor: the line of the cell nearest it, not another at that height across the shaft. The
                // floor of 8315..8619,2152 on the far side of the shaft had the ends of 8746..9001,2150 taken for 8557..8957.)
                s32 near = -1;
                for (std::size_t i = 0; i < nav.Nodes().size(); i++)
                {
                    const NavNode& n = nav.Nodes()[i];
                    if (!n.mRide && !n.mHalf && std::abs(n.mY - mount.mY) <= 12 && (near < 0 || std::abs(n.mX - mount.mX) < std::abs(nav.Nodes()[near].mX - mount.mX)))
                    {
                        near = static_cast<s32>(i);
                    }
                }
                s32 lo = 1000000;
                s32 hi = -1000000;
                for (const NavNode& n : nav.Nodes())
                {
                    if (near >= 0 && !n.mRide && n.mLine == nav.Nodes()[near].mLine)
                    {
                        lo = std::min(lo, n.mX);
                        hi = std::max(hi, n.mX);
                    }
                }
                const s32 step = NavGraph::GridStep(false);
                const bool overLeftEnd = lo <= hi && lo - step <= stop.mX2 && lo - step >= stop.mX1 - step;
                const bool overRightEnd = lo <= hi && hi + step >= stop.mX1 && hi + step <= stop.mX2 + step;
                if (overLeftEnd || overRightEnd)
                {
                    return 0;
                }
            }
        }
        if (mount.mRidden || mount.mPath != nav.Input().mPath || nav.CameraOf(at.mX, at.mY - 5) != nav.CameraOf(mount.mX, mount.mY - 5) || std::abs(at.mY - mount.mY) > 12)
        {
            return -1;
        }
        // (on its floor: the floor of the cell nearest it)
        s32 best = -1;
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (!n.mRide && !n.mHalf && std::abs(n.mY - mount.mY) <= 12 && (best < 0 || std::abs(n.mX - mount.mX) < std::abs(nav.Nodes()[best].mX - mount.mX)))
            {
                best = static_cast<s32>(i);
            }
        }
        if (best < 0 || nav.Nodes()[best].mLine != at.mLine)
        {
            return -1;
        }
        // (eating honey: not until it is off it, its honey's switch)
        for (const Entity& honey : world.mEntities)
        {
            if (mount.mEating && honey.mKind == EntityKind::eHoney && world.Switch(honey.mSwitch) == 0)
            {
                return honey.mSwitch;
            }
        }
        return 0;
    }
    // (BellHammer.cpp: it comes in at the left of the screen, some 450 below where he is as the bell is rung, and falls
    // to the floor there)
    for (const Entity& bell : mount.mSwitch > 1 ? world.mEntities : NoneOf<Entity>())
    {
        if (bell.mKind == EntityKind::eMountBell && bell.mSwitch == mount.mSwitch && at.mX / nav.Input().mCamW == bell.CentreX() / nav.Input().mCamW && at.mY >= bell.mY1 + 400)
        {
            return mount.mSwitch;
        }
    }
    return -1;
}

bool Domain::WantedAsItIs(const Goap::State& start, const Goap::Fact& goal, const std::vector<Goap::Action>& actions, bool spare)
{
    const Goap::Fact asItIs{goal.mKey, 0};
    std::vector<Goap::Fact> uses;
    for (const Goap::Action& a : actions)
    {
        bool needs = false;
        bool same = false;
        bool more = false;
        for (const Goap::Fact& p : a.mPre)
        {
            needs = needs || p == asItIs;
        }
        for (const Goap::Fact& e : a.mEffects)
        {
            same = same || e == goal;
            more = more || e.mKey != asItIs.mKey;
        }
        if (needs && !same && more)
        {
            if (!spare)
            {
                return true;
            }
            for (const Goap::Fact& e : a.mEffects)
            {
                if (e.mKey != asItIs.mKey && std::find(uses.begin(), uses.end(), e) == uses.end())
                {
                    uses.push_back(e);
                }
            }
        }
    }
    if (uses.empty())
    {
        return false;
    }
    // (AE, with every Mudokon to save: what it is wanted for is had another way too, after it is saved. The Mines' path 1:
    // #33001 by the lever of the teleporter of 115 under the orb of 3267, "Have Mudokon#33001 work Lever#33011", was left
    // for that for good, and Abe pulls that lever himself too. The walkthrough: "the third through the bird portal on the
    // far right".)
    const Goap::Plan plan = Goap::Planner::Find(start, {goal}, actions);
    if (!plan.mFound)
    {
        return true;
    }
    const Goap::State after = Goap::Planner::Apply(start, plan, actions);
    for (const Goap::Fact& use : uses)
    {
        if (!after.Has(use) && !Goap::Planner::Find(after, {use}, actions).mFound)
        {
            return true;
        }
    }
    return false;
}

bool Domain::WallBetween(const NavGraph& nav, s32 x1, s32 x2, s32 y, bool half)
{
    const s32 scale = half ? 2 : 1;
    for (const NavLine& line : nav.Input().mLines)
    {
        const bool wall = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
        if (!wall || line.mX1 != line.mX2 || line.mX1 <= std::min(x1, x2) || line.mX1 >= std::max(x1, x2))
        {
            continue;
        }
        const s32 top = std::min(line.mY1, line.mY2);
        const s32 bottom = std::max(line.mY1, line.mY2);
        // (one that stands on the floor, or the side of a block that hangs lower than a Scrab is tall: Scrab.cpp
        // looks for walls 45 px over its feet. Abe rolls under such a block and the Scrab after him is stopped.)
        if ((top <= y - 20 / scale && bottom >= y - 5) || (top <= y - 45 / scale && bottom >= y - 45 / scale))
        {
            return true;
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

s32 Domain::LureLanding(const NavGraph& nav, s32 top)
{
    const NavNode& t = nav.Nodes()[top];
    const s32 step = NavGraph::GridStep(t.mHalf);
    const auto onLine = [&](s32 x)
    {
        const s32 at = nav.NodeAt(x, t.mY, t.mHalf, 5);
        return at >= 0 && nav.Nodes()[at].mLine == t.mLine;
    };
    const bool left = onLine(t.mX - step);
    const bool right = onLine(t.mX + step);
    if (left == right)
    {
        return -1;
    }
    const s32 dir = left ? 1 : -1;
    // Floor within three cells at its height: it jumps (Scrab::Brain_ChasingEnemy_State_2_Running)
    for (s32 k = 1; k <= 3; k++)
    {
        if (nav.NodeAt(t.mX + dir * k * step, t.mY, t.mHalf, 10) >= 0)
        {
            return -1;
        }
    }
    // A wall there knocks it back
    for (const NavLine& line : nav.Input().mLines)
    {
        const bool wall = t.mHalf ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
        if (wall && line.mX1 == line.mX2 && (line.mX1 - t.mX) * dir > 0 && (line.mX1 - t.mX) * dir <= 2 * step && std::min(line.mY1, line.mY2) <= t.mY - 5 && std::max(line.mY1, line.mY2) >= t.mY - 20 / (t.mHalf ? 2 : 1))
        {
            return -1;
        }
    }
    // What is under where it leaves the floor
    s32 best = -1;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // (the nearest floor below, and of its cells the one under where it goes over)
        const s32 over = t.mX + dir * step;
        if (n.mHalf == t.mHalf && std::abs(n.mX - over) <= step && n.mY > t.mY + 20 && (best < 0 || n.mY < nav.Nodes()[best].mY || (n.mY == nav.Nodes()[best].mY && std::abs(n.mX - over) < std::abs(nav.Nodes()[best].mX - over))))
        {
            best = static_cast<s32>(i);
        }
    }
    return best;
}

std::vector<s32> Domain::PulledFirst(const NavGraph& nav, const World& world, const Entity& lever)
{
    // Levers that open a door between them, where pulling them wakes Fleeches (each its own, or the door's
    // switch all of them): the one the door is quickest to get to from is pulled last, so that he is through it
    // before a Fleech has crawled to him. The switches the others set come first.
    std::vector<s32> first;
    const auto wakes = [&](s32 sw)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eFleech && !e.mGone && sw > 1 && e.mSwitch == sw)
            {
                return true;
            }
        }
        return false;
    };
    for (const Entity& logic : world.mEntities)
    {
        if (logic.mKind != EntityKind::eSwitchLogic || std::find(std::begin(logic.mInputs), std::end(logic.mInputs), lever.mSwitch) == std::end(logic.mInputs))
        {
            continue;
        }
        bool fleeches = wakes(logic.mSwitch);
        for (s32 input : logic.mInputs)
        {
            fleeches = fleeches || wakes(input);
        }
        s32 door = -1;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eDoor && f.mSwitch == logic.mSwitch && door < 0)
            {
                door = nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30);
            }
        }
        if (!fleeches || door < 0)
        {
            continue;
        }
        const NavGraph::EdgeCost any = [](const NavEdge& e)
        {
            return e.mCost;
        };
        // (the last is one of those that wake a Fleech, if any does: the others are done before those)
        bool anyWakes = false;
        for (s32 input : logic.mInputs)
        {
            anyWakes = anyWakes || wakes(input);
        }
        s32 best = 0;
        s32 bestCost = -1;
        // (how far each is from the door, for the order of the rest: the furthest first, a sweep towards the door)
        std::vector<std::pair<s32, s32>> costs;
        for (const Entity& other : world.mEntities)
        {
            if ((other.mKind != EntityKind::eLever && other.mKind != EntityKind::ePullRing) || std::find(std::begin(logic.mInputs), std::end(logic.mInputs), other.mSwitch) == std::end(logic.mInputs) || other.mSwitch <= 1 || (anyWakes && !wakes(other.mSwitch)))
            {
                continue;
            }
            const s32 at = UseNode(nav, other, nullptr);
            std::vector<s32> way;
            s32 cost = 0;
            bool found = at >= 0 && nav.FindPath(at, door, any, way, &cost);
            // (in frames as he really takes them with a Fleech after him: a drop off a ledge is quicker than
            // three cells of floor, which the planner's costs have the other way round)
            cost = 0;
            for (s32 edge : way)
            {
                const NavEdge& e = nav.Edges()[edge];
                const s32 drop = std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY);
                cost += e.mKind == EdgeKind::eWalk ? 9 : (e.mKind == EdgeKind::eFall ? 12 + drop / 10 : (e.mKind == EdgeKind::eHop ? 23 : e.mCost));
            }
            if (found)
            {
                costs.push_back({other.mSwitch, cost});
            }
            if (found && (bestCost < 0 || cost < bestCost))
            {
                bestCost = cost;
                best = other.mSwitch;
            }
        }
        // And what wakes none (the walkthrough: "pull the rings first, because the levers wake up the Fleeches")
        // before what wakes one
        if (wakes(lever.mSwitch))
        {
            for (s32 input : logic.mInputs)
            {
                if (input > 1 && input != lever.mSwitch && !wakes(input) && std::find(first.begin(), first.end(), input) == first.end())
                {
                    first.push_back(input);
                }
            }
        }
        s32 own = -1;
        for (const std::pair<s32, s32>& c : costs)
        {
            own = c.first == lever.mSwitch ? c.second : own;
        }
        for (const std::pair<s32, s32>& c : costs)
        {
            if (own >= 0 && c.first != lever.mSwitch && c.second > own && std::find(first.begin(), first.end(), c.first) == first.end())
            {
                first.push_back(c.first);
            }
        }
        if (best == lever.mSwitch)
        {
            for (s32 input : logic.mInputs)
            {
                if (input > 1 && input != lever.mSwitch && std::find(first.begin(), first.end(), input) == first.end())
                {
                    first.push_back(input);
                }
            }
        }
    }
    return first;
}

// How far from where a thing falls he stands to throw under it: what it meets on its way down it kills, and it is
// some 40 either side (he was killed at 38)
static const s32 kFallerClear = 60;

// What a crossing onto a floor whose Sligs electric walls could get costs more with those Sligs still about
static const s32 kZapFloorCost = 1500;

// The longest delay of a switch logic's inputs (frames) that takes Mudokons to meet with levers: within more than
// that he pulls them one after the other himself
static const s32 kLeversTogether = 90;

bool Domain::SickForNow(const NavGraph& nav, const World& world, const Entity& mud)
{
    return nav.Input().mIsAe && nav.Input().mSaves && world.CantCure(mud);
}

bool Domain::ZoneCycled(const NavGraph& nav, s32 sw, s32 x, s32 y)
{
    if (sw <= 1 || !nav.Input().mIsAe)
    {
        return false;
    }
    for (const NavFeature& zone : nav.Input().mFeatures)
    {
        if (zone.mKind != FeatureKind::eSwitchZone || zone.mA != 2 || zone.mSwitch != sw || x < zone.mX1 || x > zone.mX2 || y < zone.mY1 || y > zone.mY2 + 20)
        {
            continue;
        }
        for (const NavFeature& door : nav.Input().mFeatures)
        {
            if (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == sw && door.mX2 >= zone.mX1 && door.mX1 <= zone.mX2 && door.mY1 >= zone.mY1 && door.mY1 <= zone.mY2)
            {
                return true;
            }
        }
    }
    return false;
}

bool Domain::AngryWorker(const Entity& mud)
{
    // (its brain as last seen, once it has been: 8 is the one at the lever. Before that the map's word for it.)
    return mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mInputs[3] == 1 && (mud.mState < 100 || mud.mState / 100 == 8);
}

bool Domain::PlanTogether(const NavGraph& nav, const World& world, const Entity& logic, Team& team, std::vector<Goap::Fact>& pre, const std::map<u32, s32>* ledDown)
{
    team = {};
    pre.clear();
    if (logic.mKind != EntityKind::eSwitchLogic)
    {
        return false;
    }
    std::vector<const Entity*> wheels;
    for (s32 input : logic.mInputs)
    {
        if (input <= 1)
        {
            continue;
        }
        // (or levers, where they only count pulled within a short while of each other: a Mudokon that listens pulls
        // the one it stands a cell from when told to work. Mudokon.cpp, Brain_ListeningToAbe_State_11; Bonewerkz'
        // first annex: "have him stand by the first lever. Hop across to the second lever, say Work and pull
        // your own lever at the same time".)
        const bool together = logic.mState > 0 && logic.mState <= kLeversTogether;
        const Entity* wheel = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if ((e.mKind == EntityKind::eWorkWheel || (together && e.mKind == EntityKind::eLever)) && e.mSwitch == input)
            {
                wheel = &e;
            }
        }
        if (!wheel || UseNode(nav, *wheel, nullptr) < 0)
        {
            return false;
        }
        bool have = false;
        for (const Entity* w : wheels)
        {
            have = have || w == wheel;
        }
        if (!have)
        {
            wheels.push_back(wheel);
        }
    }
    if (wheels.size() < 2)
    {
        return false;
    }

    // The wheels a Mudokon stands at already are its own: it is in the team as it stands
    std::vector<const Entity*> manned;
    std::vector<const Entity*> free;
    for (const Entity* w : wheels)
    {
        const Entity* at = nullptr;
        for (const Entity& e : world.mEntities)
        {
            const s32 x = e.mLive ? e.mLiveX : e.CentreX();
            const s32 y = e.mLive ? e.mLiveY : e.mY2;
            const bool taken = std::find(manned.begin(), manned.end(), &e) != manned.end();
            const bool by = w->mKind == EntityKind::eLever ? std::abs(x - w->CentreX()) <= (w->mHalf ? 20 : 40) : x >= w->mX1 && x <= w->mX2;
            if (!at && !taken && e.mKind == EntityKind::eMudokon && !e.mGone && !e.mBlind && !SickForNow(nav, world, e) && by && std::abs(y - w->mY2) < 30)
            {
                at = &e;
            }
        }
        if (at)
        {
            manned.push_back(at);
        }
        else
        {
            free.push_back(w);
        }
        team.mWheels.push_back(w->mId);
    }

    // The rest but one are for Mudokons brought along: they walk, drop off ledges and ride a lift Abe works,
    // nothing more
    const NavGraph::EdgeCost mudCost = [](const NavEdge& e)
    {
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
    };
    struct Candidate final
    {
        const Entity* mMud;
        s32 mCost;
        std::vector<s32> mPath;
        // The gates shut now on its way
        s32 mShut = 0;
        // Brought from its portal's floor, once led down there (Key::LedDown)
        bool mLedDown = false;
    };
    std::vector<Candidate> candidates;
    const s32 firstWheel = UseNode(nav, free.empty() ? *wheels[0] : *free[0], nullptr);
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || e.mGone || SickForNow(nav, world, e) || free.size() < 2 || std::find(manned.begin(), manned.end(), &e) != manned.end())
        {
            continue;
        }
        const s32 node = UseNode(nav, e, nullptr);
        Candidate c{&e, 0, {}};
        // (AE save_all: a blind one, to any free wheel it can walk to, as from its portal's floor below)
        const auto toAnyFree = [&](s32 from)
        {
            for (const Entity* w : free)
            {
                const s32 to = UseNode(nav, *w, nullptr);
                c.mPath.clear();
                c.mCost = 0;
                if (to >= 0 && nav.FindPath(from, to, mudCost, c.mPath, &c.mCost))
                {
                    return true;
                }
            }
            return false;
        };
        if (node >= 0 && (nav.FindPath(node, firstWheel, mudCost, c.mPath, &c.mCost) || (e.mBlind && nav.Input().mIsAe && nav.Input().mSaves && toAnyFree(node))))
        {
            for (s32 edge : c.mPath)
            {
                s32 sw = 0;
                s32 value = 0;
                // (a game's switch: not a UXB to be turned off on the way, which is a thing of its own)
                c.mShut += nav.Condition(nav.Edges()[edge], &sw, &value) && sw < 256 && world.Switch(sw) != value ? 1 : 0;
            }
            candidates.push_back(std::move(c));
        }
        // (AE save_all: a blind one with no way there as it stands, from the floor of its portal it is led down to first. The
        // Mines' path 4, Secret 7: "Walk the three blind Mudokons from the previous secret left past the bird portal ... They
        // should stop in front of the wheels")
        else if (ledDown && e.mBlind && ledDown->count(e.mId) != 0)
        {
            // (to any free wheel it can walk to: the first of the switch logic's may be up a hoist, Abe's. Secret 7's top wheel
            // of 174 at 3287,880, over the three at 980.)
            if (toAnyFree(ledDown->at(e.mId)))
            {
                c.mLedDown = true;
                // (after the ones there already: a way of its own first)
                c.mShut += 1;
                candidates.push_back(std::move(c));
            }
        }
    }
    // (the ones with the fewest gates shut on the way first, then the nearest: the final Zulag's wheels of 13 and
    // 14 were planned with the angry worker of 1250,1380 behind the gate of 12, which only the far side of them
    // opens, and not with the one of 1550,980 that the guide brings down the lifts)
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b)
                     { return a.mShut != b.mShut ? a.mShut < b.mShut : a.mCost < b.mCost; });
    if (candidates.size() + 1 < free.size())
    {
        return false;
    }
    candidates.resize(free.empty() ? 0 : free.size() - 1);

    // Where the ones brought come onto the wheels' floor: where they stand, or where the last drop or lift of
    // their way lets them off
    const Entity* abeWheel = free.empty() ? wheels[0] : free[0];
    team.mFromX = abeWheel->CentreX();
    if (!candidates.empty())
    {
        team.mFromX = candidates[0].mLedDown ? nav.Nodes()[ledDown->at(candidates[0].mMud->mId)].mX : candidates[0].mMud->CentreX();
        for (s32 edge : candidates[0].mPath)
        {
            const NavEdge& e = nav.Edges()[edge];
            team.mFromX = e.mKind == EdgeKind::eWalk ? team.mFromX : nav.Nodes()[e.mTo].mX;
        }
    }
    // Abe's wheel: the one furthest along their way, so they pass the others first: by the length of their way to it,
    // where they have one (as far as the floor goes that is the furthest in x; where one wheel is up a hoist from the
    // others it is the one they come round to the long way, if at all. The final Zulag: wheel 18 at 1437,1400, up
    // from the floor of wheel 17, "lead the Mudokon to the bottom wheel. Run and jump to the upper wheel".)
    const s32 mudFrom = candidates.empty() ? -1 : candidates[0].mLedDown ? ledDown->at(candidates[0].mMud->mId) : UseNode(nav, *candidates[0].mMud, nullptr);
    const auto mudWay = [&](const Entity* w)
    {
        std::vector<s32> way;
        s32 cost = 0;
        const s32 at = UseNode(nav, *w, nullptr);
        if (mudFrom < 0 || at < 0)
        {
            return std::abs(w->CentreX() - team.mFromX);
        }
        return nav.FindPath(mudFrom, at, mudCost, way, &cost) ? cost : 1000000;
    };
    s32 abeWay = -1;
    for (const Entity* w : free)
    {
        const s32 way = mudWay(w);
        if (way > abeWay)
        {
            abeWheel = w;
            abeWay = way;
        }
        team.mFree.push_back(w->mId);
    }
    for (const Entity* mud : manned)
    {
        team.mMuds.push_back(mud->mId);
        pre.push_back({Key::Mud(mud->mId), 0});
    }
    team.mAbeWheel = abeWheel->mId;
    // (and the way from his wheel to each of them: he goes to it to say "hello" and "work", and that way's gates are
    // wanted as well. The final Zulag: the three UXBs between wheel 205 and the Mudokon by wheel 204.)
    {
        const s32 from = UseNode(nav, *abeWheel, nullptr);
        const NavGraph::EdgeCost abeCost = [](const NavEdge& e)
        {
            return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop ? e.mCost : -1;
        };
        std::vector<const Entity*> told = manned;
        for (const Candidate& c : candidates)
        {
            told.push_back(c.mMud);
        }
        for (const Entity* mud : told)
        {
            std::vector<s32> way;
            const s32 to = UseNode(nav, *mud, nullptr);
            if (from < 0 || to < 0 || !nav.FindPath(from, to, abeCost, way, nullptr))
            {
                continue;
            }
            for (s32 edge : way)
            {
                s32 sw = 0;
                s32 value = 0;
                if (nav.Condition(nav.Edges()[edge], &sw, &value) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(sw), value}) == pre.end())
                {
                    pre.push_back({Key::Switch(sw), value});
                }
            }
        }
    }
    for (const Candidate& c : candidates)
    {
        team.mMuds.push_back(c.mMud->mId);
        pre.push_back({Key::Mud(c.mMud->mId), 0});
        if (c.mLedDown)
        {
            pre.push_back({Key::LedDown(c.mMud->mId), 1});
        }
        for (s32 edge : c.mPath)
        {
            const NavEdge& e = nav.Edges()[edge];
            s32 condSwitch = 0;
            s32 condValue = 0;
            // (and through a danger a switch stops, stopped: a Mudokon is not timed through drills as he is. The
            // final Zulag: "'Work' together, then get him to 'Follow me' again right past the drills to the lift",
            // the three of 210 at 1675..1799,980 that his wheels of 204 and 205 stop)
            bool danger = false;
            const NavNode& into = nav.Nodes()[e.mTo];
            for (const s32 sweep : {into.mSweep, into.mSweepHigh})
            {
                const NavFeature* f = sweep >= 0 ? &nav.Input().mFeatures[sweep] : nullptr;
                for (const Entity& drill : f && !danger ? world.mEntities : NoneOf<Entity>())
                {
                    // (a drill its switch turns on and off: Drill.cpp, one that starts on runs while that is off)
                    if (drill.mKind == EntityKind::eDrill && drill.mX1 == f->mX1 && drill.mY1 == f->mY1 && drill.mSwitch > 1 && drill.mInputs[0] == 1)
                    {
                        // (only where something here sets its switch that way: a lever either way, a wheel or what
                        // works together to on. Else it is timed, as Abe is: the final Zulag's at 1750,1380 of 3, which
                        // the hand stone at the start set for good, "Bring the Mudokon with you back to the left. Run
                        // under the drills.")
                        const s32 stopValue = drill.mInputs[1] ? 1 : 0;
                        bool settable = world.Switch(drill.mSwitch) == stopValue;
                        for (const Entity& by : world.mEntities)
                        {
                            settable = settable || (by.mSwitch == drill.mSwitch && (by.mKind == EntityKind::eLever || (stopValue == 1 && (by.mKind == EntityKind::eWorkWheel || by.mKind == EntityKind::eSwitchLogic))));
                        }
                        if (settable)
                        {
                            danger = true;
                            condSwitch = drill.mSwitch;
                            condValue = stopValue;
                        }
                    }
                }
            }
            if (danger || nav.Condition(e, &condSwitch, &condValue))
            {
                const Goap::Fact fact{Key::Switch(condSwitch), condValue};
                bool have = false;
                for (const Goap::Fact& p : pre)
                {
                    have = have || p == fact;
                }
                if (!have)
                {
                    pre.push_back(fact);
                }
            }
        }
    }
    // (a switch the way wants one way and then the other: a pen's lever that opens the one gate as it shuts the
    // other, pulled on the way with them in it (GoToTask, leading). Neither is wanted of it beforehand.)
    for (std::size_t i = 0; i < pre.size(); i++)
    {
        for (std::size_t j = i + 1; j < pre.size(); j++)
        {
            if (pre[i].mKey == pre[j].mKey && pre[i].mKey != Key::kRegion && pre[i].mValue != pre[j].mValue)
            {
                const u32 key = pre[i].mKey;
                pre.erase(std::remove_if(pre.begin(), pre.end(), [key](const Goap::Fact& f) { return f.mKey == key; }), pre.end());
                i = static_cast<std::size_t>(-1);
                break;
            }
        }
    }
    return true;
}

void Domain::MudAt(const Entity& mud, s32& x, s32& y)
{
    const bool seen = mud.mLive || mud.mLiveY != 0;
    x = seen ? mud.mLiveX : mud.CentreX();
    y = seen ? mud.mLiveY : mud.mY2;
}

bool Domain::PlanFromBelow(const NavGraph& nav, const World& world, const Entity& logic, s32 abeNode, Team& team, std::vector<Goap::Fact>& pre)
{
    team = {};
    pre.clear();
    if (!nav.Input().mIsAe || logic.mKind != EntityKind::eSwitchLogic || abeNode < 0)
    {
        return false;
    }
    // (in reach by any way at all, shut or not: what is out of it he never stands on)
    const std::vector<s32> reach = nav.CostsFrom(abeNode, [](const NavEdge& e)
                                                 { return e.mCost; });
    const auto inReach = [&reach](s32 n)
    {
        return n >= 0 && reach[n] >= 0;
    };
    std::vector<const Entity*> wheels;
    for (s32 input : logic.mInputs)
    {
        if (input <= 1)
        {
            continue;
        }
        const Entity* wheel = nullptr;
        for (const Entity& e : world.mEntities)
        {
            wheel = e.mKind == EntityKind::eWorkWheel && e.mSwitch == input ? &e : wheel;
        }
        if (!wheel)
        {
            return false;
        }
        if (std::find(wheels.begin(), wheels.end(), wheel) == wheels.end())
        {
            wheels.push_back(wheel);
        }
    }
    if (wheels.size() < 2)
    {
        return false;
    }
    // All on one floor of one screen, none of it in reach
    const s32 first = UseNode(nav, *wheels[0], nullptr);
    if (first < 0)
    {
        return false;
    }
    const s32 line = nav.Nodes()[first].mLine;
    const s32 floorY = nav.Nodes()[first].mY;
    const s32 cam = nav.CameraOf(wheels[0]->CentreX(), floorY - 5);
    s32 centre = 0;
    for (const Entity* w : wheels)
    {
        const s32 n = UseNode(nav, *w, nullptr);
        if (n < 0 || inReach(n) || nav.Nodes()[n].mLine != line || nav.CameraOf(w->CentreX(), floorY - 5) != cam)
        {
            return false;
        }
        centre += w->CentreX();
    }
    centre /= static_cast<s32>(wheels.size());
    // He leads from the floor under theirs on that screen (they follow his x along their own floor, and stop at a
    // wheel they come by whose switch is off: Mudokon::FindWheel)
    s32 lead = -1;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        const s32 node = static_cast<s32>(i);
        if (inReach(node) && !n.mRide && !n.mHazard && !n.mLow && n.mTrapDoor < 0 && n.mHalf == wheels[0]->mHalf && n.mY > floorY + 20 && n.mY - floorY <= 200 &&
            nav.CameraOf(n.mX, n.mY - 5) == cam && (lead < 0 || std::abs(n.mX - centre) < std::abs(nav.Nodes()[lead].mX - centre)))
        {
            lead = node;
        }
    }
    if (lead < 0)
    {
        return false;
    }
    // The Mudokons: on the wheels' floor already, or brought down onto it by a way of theirs that drops through a
    // trap door a lever of his opens, with nothing else on that way shut but by the same switch (the Mines' path 7:
    // the electric wall of 106 on their floor, the trap door of 106 at its end)
    const NavGraph::EdgeCost mudCost = [](const NavEdge& e)
    {
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall ? e.mCost : -1;
    };
    std::vector<const Entity*> there;
    std::vector<const Entity*> dropped;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || e.mGone || e.mBlind || e.mMood != MudMood::eNormal || SickForNow(nav, world, e) || e.mHalf != wheels[0]->mHalf)
        {
            continue;
        }
        s32 mx = 0;
        s32 my = 0;
        MudAt(e, mx, my);
        const s32 node = nav.NodeAt(mx, my, e.mHalf, 30);
        if (node < 0 || inReach(node))
        {
            continue;
        }
        if (nav.Nodes()[node].mLine == line)
        {
            there.push_back(&e);
            continue;
        }
        std::vector<s32> way;
        if (!nav.FindPath(node, [&nav, line](s32 n)
                          { return nav.Nodes()[n].mLine == line; }, mudCost, way))
        {
            continue;
        }
        s32 drop = -1;
        s32 barrier = -1;
        std::set<s32> switches;
        for (s32 idx : way)
        {
            const NavEdge& edge = nav.Edges()[idx];
            const FeatureKind kind = edge.mFeature >= 0 ? nav.Input().mFeatures[edge.mFeature].mKind : FeatureKind::eHoist;
            if (edge.mKind == EdgeKind::eFall && edge.mFeature >= 0 && kind == FeatureKind::eTrapDoor)
            {
                drop = drop < 0 ? idx : -2;
            }
            else if (kind == FeatureKind::eBarrier)
            {
                barrier = barrier < 0 ? edge.mFeature : barrier;
            }
            s32 sw = 0;
            if (nav.Condition(edge, &sw, nullptr))
            {
                switches.insert(sw);
            }
        }
        if (drop < 0)
        {
            continue;
        }
        const NavFeature& trap = nav.Input().mFeatures[nav.Edges()[drop].mFeature];
        if (switches.size() > 1 || (!switches.empty() && *switches.begin() != trap.mSwitch) || (barrier >= 0 && nav.Input().mFeatures[barrier].mSwitch != trap.mSwitch))
        {
            continue;
        }
        // (one lever for it, which he can get to, and a cell of its screen he can talk to it from)
        const Entity* lever = nullptr;
        for (const Entity& l : world.mEntities)
        {
            lever = l.mKind == EntityKind::eLever && l.mSwitch == trap.mSwitch && inReach(UseNode(nav, l, nullptr)) ? &l : lever;
        }
        bool talk = false;
        for (std::size_t i = 0; i < nav.Nodes().size() && !talk; i++)
        {
            const NavNode& n = nav.Nodes()[i];
            talk = inReach(static_cast<s32>(i)) && !n.mRide && nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(mx, my - 5);
        }
        if (!lever || !talk || (team.mDrop >= 0 && (drop != team.mDrop || lever->mId != team.mLever || barrier != team.mBarrier)))
        {
            continue;
        }
        team.mDrop = drop;
        team.mLever = lever->mId;
        team.mBarrier = barrier;
        team.mTrap = nav.Edges()[drop].mFeature;
        dropped.push_back(&e);
    }
    // Those on the floor first. The others are dropped the last of the game's objects first: each one comes down where
    // the one before it was left turning the wheel there, and a hello said to both is answered by the one that is
    // first in the game's list (Mudokon::IAmNearestToAbe: the two are as near, and the first to hear it stands up,
    // which the other then sees, Brain_3_TurnWheel). That has to be the one that has just come down.
    std::reverse(dropped.begin(), dropped.end());
    std::vector<const Entity*> muds = there;
    muds.insert(muds.end(), dropped.begin(), dropped.end());
    if (muds.size() < wheels.size())
    {
        return false;
    }
    muds.resize(wheels.size());
    bool drops = false;
    for (const Entity* m : muds)
    {
        drops = drops || std::find(dropped.begin(), dropped.end(), m) != dropped.end();
        team.mMuds.push_back(m->mId);
        pre.push_back({Key::Mud(m->mId), 0});
    }
    if (!drops)
    {
        team.mDrop = -1;
        team.mLever = 0;
        team.mTrap = -1;
        team.mBarrier = -1;
    }
    for (const Entity* w : wheels)
    {
        team.mWheels.push_back(w->mId);
        if (world.Switch(w->mSwitch) == 0)
        {
            team.mFree.push_back(w->mId);
        }
    }
    team.mBelow = true;
    team.mLead = lead;
    team.mFromX = centre;
    return true;
}

// The frames of the power to go unseen that a lock guarded by Fleeches is slapped and left with
static const s32 kUnseenUse = 150;

// What a throw through a running drill is taken to cost over one with nothing in the way: more than going round
// to its lever
static const s32 kPastDrillCost = 2500;
// How far a fart is flown at most (it has 900 frames at up to 4 pixels each), and how near a Slig it can get to
// nothing is crossed to on that Slig's floor until it is dead
static const s32 kFartReach = 2600;
static const s32 kFartSligZone = 300;
// The games' line type of a floor a mine car runs on
static const s32 kMineCarFloor = 11;

// Domain::Build's working: what it has worked out so far, shared between the parts of the path it goes through
struct Domain::Builder final
{
    Builder(const NavGraph& navIn, const World& worldIn, s32 abeNodeIn, const std::function<bool(s32 edge)>& edgeUsableIn, bool killsIn, bool savesIn)
        : mNav(navIn)
        , mWorld(worldIn)
        , mAbeNode(abeNodeIn)
        , mEdgeUsable(edgeUsableIn)
        , mKills(killsIn)
        , mSaves(savesIn)
        , mEdges(navIn.Edges())
    {
    }

    Domain Run();
    // What can be done with one thing of the path, by its kind (Entities)
    void UseThing(const Entity& entity, const std::string& name, DomainStep& step);
    void ScrabThing(const Entity& entity, const std::string& name, DomainStep& step);
    void FleechThing(const Entity& entity, const std::string& name, DomainStep& step);
    void SwitchLogicThing(const Entity& entity, const std::string& name, DomainStep& step);
    void MineCarThing(const Entity& entity, const std::string& name, DomainStep& step);
    void RockSackThing(const Entity& entity, const std::string& name, DomainStep& step);
    void PantsLockerThing(const Entity& entity, const std::string& name, DomainStep& step);
    void UxbThing(const Entity& entity, const std::string& name, DomainStep& step);
    void MineThing(const Entity& entity, const std::string& name, DomainStep& step);
    // AO: throws at a group of mines that set off several at once
    void MineGroupThrows(const Entity& entity, const std::string& name, DomainStep& step);
    void MudokonThing(const Entity& entity, const std::string& name, DomainStep& step);
    void GreeterUxb(const Entity& entity, const std::string& name, DomainStep& step);
    // The parts of the path's problem, in the order Run works them out
    void Start();
    void Crossings();
    void FleechLocks();
    void FleechScrabs();
    void Entities();
    void ParamitePacks();
    void ParamiteOrderSteps();
    void Exits();
    void TrapDoorSligs();
    void Farts();
    void Grenades();
    void NakedSligButtons();
    void VoiceLocks();
    void TimedTrapDoors();
    void SlogPens();
    void PenGates();
    void MudLevers();
    void GuardedLevers();
    void SligBursts();
    void KennelLure(const Entity& slig);
    void SpawnedSligTakeOvers();
    void RunPasts();
    void SligRollPasts();
    void DoorDraws();
    void ZoneSlogs();
    void TimedMines();
    void SligSmashes();
    void HangDrillSligs();
    void RingMuds();
    void PortalScreenChants();
    void FlyingMineRocks();
    void AlarmSligs();
    void LeadBees();
    void ParamiteCorners();
    void PlateLures();
    void PlateAmbushes();
    void RollingBalls();
    void ParamiteSmashes();
    void MeatDashes();
    void PickUps();
    void SlogMineLures();
    void Sentries();
    void ChimeLocks();
    void GlukkonCalls();
    void DrillSlogs();
    void Orbs();
    void Fliers();
    void SligLocks();
    void BrewMachines();
    void PantsSligs();
    void Zones();
    void FootSwitchGates();
    void ParamiteFleeches();
    void WallFries();
    void Scrabs();
    void DrillsOverMudokons();
    void BlindWheelCrews();
    void CarStopSligs();
    void FollowersBelow();
    void LiftCalls();
    void ShrykullZaps();
    void FartsFirstToHand();

    // An action for the planner, and the step it is
    void add(std::string name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost, const DomainStep& step);
    // A Glukkon that can be had to do things: one about, or one a switch calls in that is not about yet, where it
    // comes once that switch is on (mSpawn: that switch, 0 for none)
    struct GlukkonSource final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        bool mPossessed = false;
        s32 mSpawn = 0;
        // (called in and out: its switch is no matter any more)
        bool mOut = false;
    };
    std::vector<GlukkonSource> GlukkonSources() const;
    // AE, a run that saves Mudokons: the stretch beside the nearest gate on a cell's floor level that a toggle lever
    // works (one the Scrabs can be shut in behind, eScrabPen), on the cell's side of it: the one that is clear of
    // Scrabs once they are shut in on the other side. -1: none. The Mudanchee vault's path 2, camera 6: Scrab#6006
    // walks the left floor, the lift's top and the right one; shut in right of the gate of 287 (Lever#6003) it gets at
    // nothing left of it, the Mudokons' gate of 87 and its lever among them.
    s32 PenZone(s32 node) const;
    // What a Glukkon is had to do (first, then what its way needs): by one he is in, from where he stands; else
    // taken over from a cell of its screen, once no orb is over that screen. The cell goes in the step's mEdge, or
    // with takeOverInOther in its mOther (as the node + 1).
    void addForGlukkon(const GlukkonSource& glukkon, const std::string& what, const Goap::Fact& first, std::vector<Goap::Fact> needs, const std::vector<Goap::Fact>& gives, DomainStep step, bool takeOverInOther = false);
    // Being in the region of a cell
    Goap::Fact regionFact(s32 node) const
    {
        return Goap::Fact{Key::kRegion, mD.mRegions[node] + 1};
    }
    // Whether Paramites about (packAt) bar him from the region of a cell
    bool packBars(s32 target) const;
    // Whether he can get to a cell from where he is by any way at all, shut or not (AE: what is out of it, he never
    // stands on)
    bool AbeReaches(s32 node)
    {
        if (mAbeReach.empty() && mAbeNode >= 0)
        {
            mAbeReach = mNav.CostsFrom(mAbeNode, [](const NavEdge& e)
                                       { return e.mCost; });
        }
        return node >= 0 && mAbeNode >= 0 && mAbeReach[node] >= 0;
    }
    std::vector<s32> mAbeReach;

    const NavGraph& mNav;
    const World& mWorld;
    s32 mAbeNode;
    const std::function<bool(s32 edge)>& mEdgeUsable;
    bool mKills;
    bool mSaves;
    const std::vector<NavEdge>& mEdges;
    Domain mD;
    s32 mRegionCount = 0;
    // Switches that go on and off with another (a timer trigger's outputs): whatever sets the one sets them
    std::vector<std::pair<s32, s32>> mFollows;
    std::map<std::tuple<s32, s32, s32>, std::pair<s32, std::size_t>> mCheapest;
    // (Scrabs(): the stretches a Scrab sent away on a lift clears, for ChimeLocks())
    std::set<s32> mBellsClearable;
    std::set<s32> mLooseLines;
    // AE, with Mudokons to save (SligBursts): Sligs among Mudokons that a Slig taken over behind can shoot out of the
    // screen, for CarStopSligs
    std::set<u32> mShotFromBehind;
    // (and the half-scale Sligs that shoot them)
    std::set<u32> mShootsFromBehind;
    // AE, saving Mudokons: the doors Sligs are drawn to (Domain::FindDoorDraws), found in Start(): the floors they walk are
    // cut off from the rest, and gone onto with them dead
    std::vector<Domain::DoorDraw> mDoorDraws;
    // Switches an angry Mudokon keeps turning over at its lever: the Mudokon's id
    std::map<s32, u32> mCycledBy;
    // (where on those lines the Slogs are: x, and whether half-scale)
    std::multimap<s32, std::pair<s32, bool>> mLooseAt;
    // (where those that are AO's awake and not after him yet are)
    std::set<std::pair<s32, s32>> mIdleAoSlogs;
    // Domain::ZSights
    std::vector<ZSight> mZSights;
    std::map<s32, std::vector<u32>> mZapLines;
    std::map<u32, FleechLure> mLures;
    std::set<s32> mLetOut;
    std::set<u32> mHuntable;
    std::set<s32> mHuntGates;
    // A Slog dropped by a ring once a barrier is open (Key::Released): its entity, that barrier's switch fact, and
    // its floor (the ring's cell)
    struct Release final
    {
        u32 mSlog = 0;
        Goap::Fact mOpen;
        s32 mFloorY = 0;
        s32 mHalf = 0;
    };
    std::vector<Release> mReleases;
    std::vector<char> mPackAt;
    std::vector<GrenadeTarget> mGrenadeTargets;
    // What a crossing onto a Slig's floor by it was given to want first (BrewMachines: that Slig farted dead), by
    // the action's index: let go again by FartsFirstToHand where nothing known gets that without the crossing
    std::vector<std::pair<std::size_t, Goap::Fact>> mFartFirst;
    std::vector<Goap::Fact> mEatenAll;
    std::set<s32> mLinesAll;
};

void Domain::Builder::add(std::string name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost, const DomainStep& step)
{
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
        // (a switch as it is when the action is done: what the action itself wants of it, or of the output of a
        // logic it is an input of, which is on with its inputs on; else as it is now. An action that is planned
        // for later is planned in the state the ones before it leave.)
        const auto stateOf = [&pre, &world](s32 sw)
        {
            for (const Goap::Fact& p : pre)
            {
                if (p.mKey == Key::Switch(sw))
                {
                    return p.mValue;
                }
            }
            for (const Entity& logic : world.mEntities)
            {
                if (logic.mKind == EntityKind::eSwitchLogic && logic.mState > 0 && logic.mOp == 2 && std::find(std::begin(logic.mInputs), std::end(logic.mInputs), sw) != std::end(logic.mInputs))
                {
                    for (const Goap::Fact& p : pre)
                    {
                        if (p.mKey == Key::Switch(logic.mSwitch))
                        {
                            return p.mValue;
                        }
                    }
                }
            }
            return world.Switch(sw);
        };
        for (std::size_t i = 0; i < effects.size() && !follows.empty(); i++)
        {
            for (const std::pair<s32, s32>& f : follows)
            {
                // (a timer trigger toggles its outputs when its input changes, TimerTrigger.cpp: as the switches are
                // now, the output turned over if the input ends otherwise than it is now. One that is on already goes
                // off: Bonewerkz' first annex, the Mudokon's rescue switch toggles the two levers' switches, which are
                // on by then. And one that came on with its lever goes off with it: the Mudanchee vault's path 4,
                // the lever of 166 and the slam doors of 167 and 168, planned as off for both ways of the lever, the
                // lever was pulled to and fro for ever.)
                // (AE, saving them: as the game has it, for a gate's switch taken for on for good once the gate went,
                // World::mGatesGone: the trigger follows the switch, not the gate. The Mudanchee hub's slam door #9017
                // and Lever#9005: pulled, its sw144 counted on still, so pulling it again looked to stop the drills
                // of 151..171 it had stopped, and the plan in hand kept it, done at once six times.)
                const bool goneGate = mSaves && mNav.Input().mIsAe && world.mGatesGone.count(f.first) != 0;
                const s32 inNow = world.Switch(f.first, goneGate) != 0 ? 1 : 0;
                // (AE, saving them: the output as the action finds it, stateOf: Bonewerkz' first annex, the rescue of #5000
                // wants the walls of 107 on, so the levers' 105 and 106 are on then and its switch turns them off, and the
                // walls with them. Taken as they are now (off), the rescue left the walls on for good across the floor of
                // the lever of 128, the way out needed #5000 as it was, and the plan went for Secret 23 past the Sligs.)
                const s32 outNow = (mSaves && mNav.Input().mIsAe ? stateOf(f.second) : world.Switch(f.second)) != 0 ? 1 : 0;
                const s32 inAfter = effects[i].mValue != 0 ? 1 : 0;
                const Goap::Fact with{Key::Switch(f.second), inAfter != inNow ? 1 - outNow : outNow};
                bool have = false;
                for (const Goap::Fact& e : effects)
                {
                    have = have || e.mKey == with.mKey;
                }
                if (effects[i].mKey == Key::Switch(f.first) && !have)
                {
                    effects.push_back(with);
                }
            }
        }
        // And a switch logic that toggles its output when its inputs all come on, or all go off, within its delay
        // (MultiSwitchController): one thing that sets them all off at once turns its output back.
        for (const Entity& logic : world.mEntities)
        {
            if (logic.mKind != EntityKind::eSwitchLogic || logic.mState <= 0 || logic.mOp != 2 || logic.mSwitch <= 1 || stateOf(logic.mSwitch) == 0)
            {
                continue;
            }
            bool all = true;
            s32 inputs = 0;
            for (const s32 input : logic.mInputs)
            {
                if (input > 1)
                {
                    inputs++;
                    all = all && std::find(effects.begin(), effects.end(), Goap::Fact{Key::Switch(input), 0}) != effects.end();
                }
            }
            bool have = false;
            for (const Goap::Fact& e : effects)
            {
                have = have || e.mKey == Key::Switch(logic.mSwitch);
            }
            if (all && inputs >= 2 && !have)
            {
                effects.push_back({Key::Switch(logic.mSwitch), 0});
            }
        }
        // (AE, saving them: a gate taken away for good once it opened (World::mGatesGone) is open whatever its switch
        // does after, as World counts it: what sets that switch otherwise leaves it as it is. The Mudanchee hub's
        // slam door #9017 (sw144): Lever#9005 sets 144 off to stop the drills that Lever#9018 started with it, and
        // the rescue it is pulled for walks through where the door was.)
        if (mSaves && mNav.Input().mIsAe && !world.mGatesGone.empty())
        {
            for (std::size_t i = effects.size(); i-- > 0;)
            {
                const bool isSwitch = effects[i].mKey >= Key::Switch(0) && effects[i].mKey < Key::Switch(256);
                if (isSwitch && world.mGatesGone.count(static_cast<s32>(effects[i].mKey - Key::Switch(0))) != 0)
                {
                    effects.erase(effects.begin() + static_cast<std::ptrdiff_t>(i));
                }
            }
        }
        Goap::Action a;
        a.mName = std::move(name);
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mCost = cost;
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(std::move(a));
}

bool Domain::Builder::packBars(s32 target) const
{
    const NavGraph& nav = mNav;
    const s32 abeNode = mAbeNode;
    const Domain& d = mD;
    const std::vector<char>& packAt = mPackAt;
        if (packAt.empty())
        {
            return false;
        }
        const s32 region = d.mRegions[target];
        std::vector<char> ok(nav.Nodes().size(), 0);
        ok[target] = 1;
        for (bool changed = true; changed;)
        {
            changed = false;
            for (const NavEdge& e : nav.Edges())
            {
                if (ok[e.mTo] && !ok[e.mFrom] && !packAt[e.mFrom] && d.mRegions[e.mFrom] == region)
                {
                    ok[e.mFrom] = 1;
                    changed = true;
                }
            }
        }
        if (abeNode >= 0 && d.mRegions[abeNode] == region)
        {
            return !ok[abeNode];
        }
        bool entries = false;
        bool open = false;
        for (const NavEdge& e : nav.Edges())
        {
            if (d.mRegions[e.mTo] == region && d.mRegions[e.mFrom] != region)
            {
                entries = true;
                open = open || ok[e.mTo];
            }
        }
        return entries && !open;
}

Domain Domain::Build(const NavGraph& nav, const World& world, s32 abeNode, const std::function<bool(s32 edge)>& edgeUsable, bool kills, bool saves)
{
    Builder b(nav, world, abeNode, edgeUsable, kills, saves);
    return b.Run();
}

// A crossing given a Slig farted dead first (BrewMachines) where the only farts at it are flown from past that crossing:
// wanted first, it is never crossed. Let go of where nothing known gets the Slig dead without it. (Zulag 9's first
// executive office: its door lands 250 from Slig#8008, which a fart only gets from inside the office, and which the
// guide has the Glukkon back into the electric fence. The door was never gone through.)
void Domain::Builder::FartsFirstToHand()
{
    Domain& d = mD;
    for (const std::pair<std::size_t, Goap::Fact>& first : mFartFirst)
    {
        std::vector<Goap::Action> without = d.mActions;
        without.erase(without.begin() + static_cast<std::ptrdiff_t>(first.first));
        if (Goap::Planner::Short(d.mStart, {first.second}, without) >= 0)
        {
            continue;
        }
        std::vector<Goap::Fact>& pre = d.mActions[first.first].mPre;
        const auto it = std::find(pre.begin(), pre.end(), first.second);
        if (it != pre.end())
        {
            pre.erase(it);
        }
    }
}

Domain Domain::Builder::Run()
{
    Start();
    Crossings();
    FleechLocks();
    FleechScrabs();
    Entities();
    ParamitePacks();
    ParamiteOrderSteps();
    Exits();
    TrapDoorSligs();
    Farts();
    Grenades();
    NakedSligButtons();
    VoiceLocks();
    TimedTrapDoors();
    SlogPens();
    GlukkonCalls();
    DrillSlogs();
    Orbs();
    Fliers();
    SligLocks();
    BrewMachines();
    PantsSligs();
    Zones();
    FootSwitchGates();
    ParamiteFleeches();
    WallFries();
    Scrabs();
    DrillsOverMudokons();
    BlindWheelCrews();
    MudLevers();
    SligBursts();
    CarStopSligs();
    SpawnedSligTakeOvers();
    RunPasts();
    SligRollPasts();
    DoorDraws();
    ZoneSlogs();
    TimedMines();
    SligSmashes();
    HangDrillSligs();
    RingMuds();
    FlyingMineRocks();
    AlarmSligs();
    LeadBees();
    ParamiteCorners();
    PlateLures();
    PlateAmbushes();
    RollingBalls();
    ParamiteSmashes();
    MeatDashes();
    PickUps();
    SlogMineLures();
    Sentries();
    ChimeLocks();
    GuardedLevers();
    PenGates();
    FollowersBelow();
    LiftCalls();
    ShrykullZaps();
    FartsFirstToHand();
    PortalScreenChants();
    // Mudokons led to work wheels together past a Slog that a ring can drop: with it dead, not fed. A bone keeps it
    // a short while, which does for Abe on his own but not for leading a group by. (Zulag 5: the big Slog by the
    // bone sack, fed, was taken as out of the way of the wheels' Mudokons.) Only once no Slogs by a ring are left:
    // before that it reordered what comes first, and the Sloggies' drop failed.
    // A Slog let out to be dropped by a ring (TrapDoorSligs): the drop straight after the barrier that kept it is
    // opened, with only ways and levers between. Anything longer and it wanders off out of reach (Zulag 5's big
    // Slog: the plan went for bones in between). "pull the lever to open the right gate. Quickly climb back up
    // again. Go right across the top. The Slog will chase you."
    // (and over the top, off its floor: "Quickly climb back up again. Go right across the top." Walked along its
    // floor, it caught him.)
    for (const Release& release : mReleases)
    {
        const Goap::Fact released{Key::Released(release.mSlog), 1};
        if (mD.mStart.Has(release.mOpen))
        {
            mD.mStart.Set(released.mKey, 1);
        }
        for (Goap::Action& a : mD.mActions)
        {
            if (std::find(a.mEffects.begin(), a.mEffects.end(), release.mOpen) != a.mEffects.end())
            {
                a.mEffects.push_back(released);
                continue;
            }
            const DomainStep* step = a.mTag >= 0 && a.mTag < static_cast<s32>(mD.mSteps.size()) ? &mD.mSteps[a.mTag] : nullptr;
            bool keeps = step && step->mKind == StepKind::eUse;
            if (step && step->mKind == StepKind::eCross && step->mEdge >= 0 && step->mEdge < static_cast<s32>(mEdges.size()))
            {
                const NavNode& to = mNav.Nodes()[mEdges[step->mEdge].mTo];
                keeps = to.mHalf != release.mHalf || std::abs(to.mY - release.mFloorY) > 30;
            }
            if (!keeps && std::find(a.mPre.begin(), a.mPre.end(), released) == a.mPre.end())
            {
                a.mEffects.push_back({released.mKey, 0});
            }
        }
    }
    bool ringSlogsLeft = false;
    for (const Goap::Action& a : mD.mActions)
    {
        ringSlogsLeft = ringSlogsLeft || a.mName.rfind("Drop the Slogs through", 0) == 0;
    }
    for (const Entity& slog : ringSlogsLeft ? NoneOf<Entity>() : mWorld.mEntities)
    {
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mSwitch <= 1)
        {
            continue;
        }
        const Goap::Fact dead{Key::Mud(slog.mId), 2};
        bool kills = false;
        for (const Goap::Action& a : mD.mActions)
        {
            kills = kills || std::find(a.mEffects.begin(), a.mEffects.end(), dead) != a.mEffects.end();
        }
        if (!kills)
        {
            continue;
        }
        for (Goap::Action& a : mD.mActions)
        {
            if (a.mName.rfind("Work together", 0) != 0)
            {
                continue;
            }
            for (Goap::Fact& f : a.mPre)
            {
                if (f.mKey == Key::Switch(slog.mSwitch) && f.mValue == 1)
                {
                    f = dead;
                }
            }
        }
    }
    // (AO: a Slig taken over and walked over a kennel's invisible switch shoots the Slogs it lets out (ClearSligTask holds
    // facing it): the kennel's floor is open after, GameView's MarkAoKennels. The Rupture Farms return's path 18.)
    if (!mNav.Input().mIsAe)
    {
        for (std::size_t ai = 0; ai < mD.mActions.size() && ai < mD.mSteps.size(); ai++)
        {
            Goap::Action& a = mD.mActions[ai];
            const DomainStep& st = mD.mSteps[a.mTag];
            if (st.mKind != StepKind::eBurstSlig || (st.mOther == 0 && st.mTarget == 0))
            {
                continue;
            }
            const Entity* slig = mWorld.Find(st.mEntity);
            const s32 from = slig ? SligNode(mNav, *slig) : -1;
            for (std::size_t i = 0; from >= 0 && i < mWorld.mSlogSpawners.size(); i++)
            {
                const NavFeature* zone = nullptr;
                for (const NavFeature& f : mNav.Input().mFeatures)
                {
                    zone = f.mKind == FeatureKind::eSwitchZone && f.mSwitch == mWorld.mSlogSpawners[i][2] && f.mA == 0 ? &f : zone;
                }
                std::vector<s32> way;
                if (zone && mNav.FindPath(from, [&](s32 n)
                                          { const NavNode& c = mNav.Nodes()[n];
                                            return c.mX >= zone->mX1 && c.mX <= zone->mX2 && std::abs(c.mY - zone->mY2) <= 40; },
                                          SligWays(mNav, mWorld, false), way))
                {
                    a.mEffects.push_back({Key::Switch(World::KennelSwitch(i)), 1});
                }
            }
        }
    }
    // (AO: what kills a Slig sets its hazard switch too, which stands for it dead on the way out of a tunnel into its beat,
    // GameView's MarkAoTunnelSligs)
    if (!mNav.Input().mIsAe)
    {
        for (Goap::Action& a : mD.mActions)
        {
            std::vector<Goap::Fact> more;
            for (const Goap::Fact& f : a.mEffects)
            {
                const bool mud = f.mValue == 2 && f.mKey >= Key::Mud(0) && f.mKey < Key::Mud(1000000);
                const Entity* e = mud ? mWorld.Find(static_cast<u32>(f.mKey - Key::Mud(0))) : nullptr;
                if (e && e->mKind == EntityKind::eSlig)
                {
                    more.push_back({Key::Switch(World::HazardSwitch(e->mId)), 1});
                }
            }
            a.mEffects.insert(a.mEffects.end(), more.begin(), more.end());
        }
    }
    // AO: what sets switch 70 ends the game. GameEnderController (made by the first Slig that comes in paused, as the
    // ones of the lever's spawners do) waits for it, then plays the ending's movie. The Boardroom's last screen: "pull
    // the lever to add a few more Sligs to the party". The path has no way out but back, so the goal is this.
    if (!mNav.Input().mIsAe)
    {
        static const s32 kAoEndingSwitch = 70;
        for (Goap::Action& a : mD.mActions)
        {
            if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(kAoEndingSwitch), 1}) != a.mEffects.end())
            {
                a.mEffects.push_back({Key::kGameEnded, 1});
            }
        }
    }
    return mD;
}

// NavInput::mLiftsStay: onto the stop of a lift that isn't there now, and that no mover brings there: not until the lift has
// been brought there (Key::LiftAt, "Bring the lift"). Joined in a region with the floor, it was planned on and the way
// refused (EdgeCostFn): Scrabania's path 6, ridden east by the bottom stop at 1757 of the lift that stood at 797.
static bool OntoLiftAway(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (e.mKind == EdgeKind::eLift || to.mLiftStop < 0 || (from.mLiftStop >= 0 && NavGraph::SameShaft(nav.Input().mFeatures[from.mLiftStop], nav.Input().mFeatures[to.mLiftStop])))
    {
        return false;
    }
    const NavFeature& stop = nav.Input().mFeatures[to.mLiftStop];
    // (AE, saving them: the same for a lift a mover takes to a middle stop, as no one calls an AE lift either. FeeCo's path
    // 4: the lift of 176, at 680 and taken to 920 by the lever of 175, was planned to be got onto at its bottom stop at
    // 1140 from the portal's floor, over the Slogs' floor, and the rescues of #12000 and #13000 tried from there)
    bool aeMover = false;
    for (const std::array<s32, 2>& m : nav.Input().mIsAe && nav.Input().mSaves ? nav.Input().mMoverStops : std::vector<std::array<s32, 2>>{})
    {
        aeMover = aeMover || nav.Input().mFeatures[static_cast<std::size_t>(m[1])].mB == stop.mB;
    }
    if (!nav.Input().mLiftsStay && !aeMover)
    {
        return false;
    }
    return stop.mSwitch <= 1 && !world.LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0);
}

static s32 SlogMineBait(const NavGraph& nav, const World& world, const Domain::SlogMine& lure);
static const Entity* LureSlog(const World& world, u32 id);
static bool SmashableSlig(const NavGraph& nav, const World& world, const Entity& slig);

// AO: a lever that sets a Slog kennel of more than one Slog going on its own floor, near it: the Rupture Farms return's
// path 11, the lever of 114 at 2363,337 and the kennel of 99 at 2660, the lever of 113 at 1466,340 and the kennel of 13 at
// 1243. "Possessing that Slig. Pull the lever to turn off the electricity and start an almost endless stampede of Slogs
// coming at you from the right. Turn and let 'em have it." Pulled by Abe, they came after him without end.
static bool SetsKennel(const World& world, const Entity& lever)
{
    for (const std::array<s32, 4>& spawner : lever.mKind == EntityKind::eLever && lever.mSwitch > 1 ? world.mSlogSpawners : std::vector<std::array<s32, 4>>{})
    {
        if (spawner[2] == lever.mSwitch && spawner[3] > 1 && std::abs(spawner[1] - lever.mY2) <= 40 && std::abs(spawner[0] - lever.CentreX()) <= 640)
        {
            return true;
        }
    }
    return false;
}

// AO: onto a floor from another where a Slog is awake and not yet after him, by what is seen or, where its screen
// isn't loaded, by the map. It is angered by him coming within 100 of it, and is after him then (AO Slog::Brain_1_Idle),
// so the floor is one it is loose on (Key::kSlogLoose); not where a way out of the path comes first, between it and
// where he comes on, which he takes before he is by it (Scrabania's path 9: the bird portal at 4561, the Slog at 4650).
// On the floor of the two at 2438 and 2544 there is none: "head right and jump in the well before the Slogs can react".
// (how far on from where he comes down a way off the floor away from the Slog may be, in cells: 8 is some 32 frames of a
// run, well inside the time it takes to set off)
static const s32 kSlogRunOffCells = 8;
static bool OntoIdleAoSlogFloor(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (nav.Input().mIsAe || from.mLine == to.mLine)
    {
        return false;
    }
    std::vector<s32> xs;
    for (const SlogAt& slog : world.mSlogs)
    {
        if (!slog.mChasing && !slog.mAsleep && !world.SlogFed(slog) && std::abs(slog.mY - to.mY) <= 30)
        {
            xs.push_back(slog.mX);
        }
    }
    for (const Entity& en : world.mEntities)
    {
        // (not one seen already: the same Slog, where the map put it, some 12 off where it stands. The Stock Yards' way back,
        // path 3: seen at 504, put at 516, which came 49 off the drop to 565 and kept him up on the ledge)
        bool seen = false;
        for (const SlogAt& slog : world.mSlogs)
        {
            seen = seen || (std::abs(slog.mX - en.CentreX()) <= 60 && std::abs(slog.mY - en.mY2) <= 30);
        }
        if (en.mKind == EntityKind::eSlog && !en.mGone && !en.mLive && !seen && en.mHalf == to.mHalf && std::abs(en.mY2 - to.mY) <= 30)
        {
            xs.push_back(en.CentreX());
        }
    }
    for (const s32 x : xs)
    {
        const s32 at = nav.NodeAt(x, to.mY, to.mHalf, 30);
        if (at < 0 || nav.Nodes()[at].mLine != to.mLine)
        {
            continue;
        }
        bool exitFirst = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            const s32 fx = (f.mX1 + f.mX2) / 2;
            exitFirst = exitFirst || ((f.mKind == FeatureKind::ePortal || f.mKind == FeatureKind::ePathExit || (f.mKind == FeatureKind::eDoor && f.mDestPath >= 0)) && f.mHalf == to.mHalf &&
                                      std::abs(f.mY2 - to.mY) <= 40 && (fx - to.mX) * (x - fx) >= 0 && fx != x);
        }
        // (or a way along off the floor onto the next, a few cells on from where he comes down and away from it, with it two
        // cells off or more: it takes a while to see him, turn and set off (some 75 frames from coming down 61 off it) and
        // runs no faster than he does, so he is off its floor and on his way first. The Stock Yards' way back, path 3: the
        // Slog at 504 on the floor he comes in on, down off the ledge's end at 565 and the screen's edge at 615, then the
        // tunnel rolled through and the ledge of 3587 gone up onto, it some 230 behind: "There is a Slog on the next
        // screen but we will ignore him".)
        const s32 step = NavGraph::GridStep(to.mHalf);
        const s32 away = to.mX > x ? 1 : -1;
        // (back onto the floor he comes from is a way off after all where the Slog is one lured onto a mine (SlogMines): that
        // run back is the lure. The Stock Yards' path 4: the walk from 5360 over the screen's edge to 4711, where the word
        // to the Slog at 4389 is given; split off as a crossing of its own, it was walked to and fro until he died at 4749.)
        bool lureSlog = false;
        if (!exitFirst)
        {
            for (const Domain::SlogMine& lure : Domain::SlogMines(world, false))
            {
                const Entity* slog = LureSlog(world, lure.mSlog);
                lureSlog = lureSlog || (slog && std::abs((slog->mLive ? slog->mLiveX : slog->CentreX()) - x) <= 30);
            }
        }
        for (s32 n = 0; !exitFirst && 2 * std::abs(to.mX - x) >= 3 * step && n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& on = nav.Nodes()[n];
            if (on.mLine != to.mLine || (on.mX - to.mX) * away < 0 || std::abs(on.mX - to.mX) > kSlogRunOffCells * step)
            {
                continue;
            }
            for (s32 k = on.mFirstEdge; k < on.mFirstEdge + on.mEdgeCount; k++)
            {
                const NavEdge& off = nav.Edges()[k];
                const NavNode& next = nav.Nodes()[off.mTo];
                // (not back onto the floor he comes from: that is no way on. Scrabania's path 9, the walk from 1639 over the screen's
                // edge onto the floor of the two Slogs at 2438 and 2544, with the walk back over the edge as its way off: they were
                // walked up to and were after him for the rest of the path, and caught him by the bird portal.)
                exitFirst = exitFirst || ((off.mKind == EdgeKind::eWalk || off.mKind == EdgeKind::eRoll) && next.mLine != to.mLine && (lureSlog || next.mLine != from.mLine) && (next.mX - on.mX) * away > 0);
            }
        }
        if (!exitFirst)
        {
            return true;
        }
    }
    return false;
}

// AO: from where no Scrab can get at him onto where one can (Domain::ScrabReaches): a crossing of its own, which wants
// that floor clear of it where there is a way to clear it (Scrabs(): the lift that takes it away). The Scrabanian
// Temple's door 8, out of the alcove behind the stone wall at 4636 onto the lift's top with the Scrab on it.
// (only onto a stretch there is that way to clear: AoScrabLifts)
struct AoScrabLift final
{
    u32 mLever = 0;
    s32 mCell = -1;
    s32 mZone = -1;
    s32 mUse = -1;
    // (one to be waited for to step on: the lift's stop at its floor, the lift to be there first)
    s32 mStop = -1;
    // (and the stretches it walks, all cleared with it)
    std::vector<s32> mZones;
};
static std::vector<AoScrabLift> AoScrabLifts(const NavGraph& nav, const World& world)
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

static bool OntoAoScrabFloor(const NavGraph& nav, const World& world, const NavEdge& e, const std::vector<AoScrabLift>& lifts)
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

// The start state: the regions, the switches, where he is, what he has
void Domain::Builder::Start()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    s32& regionCount = mRegionCount;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
    // (a drop into the short beat of a Slig awake there is a way of its own: Crossings has it need that Slig dead; so is
    // one down in front of a Slig that faces it, LandsBySlig, which GoToTask keeps off)
    // (and getting on the beast he rides is a way of its own, there only where it is: MountFrom)
    mZSights = ZSights(nav, world);
    const std::vector<AoScrabLift> scrabLifts = AoScrabLifts(nav, world);
    mDoorDraws = nav.Input().mIsAe && mSaves ? FindDoorDraws(nav, world) : std::vector<DoorDraw>{};
    const std::vector<DoorDraw>& doorDraws = mDoorDraws;
    d.mRegions = nav.Regions(&regionCount, [&](s32 edge)
                             { return OntoDoorDrawFloor(nav, doorDraws, nav.Edges()[edge]) || NarrowBeatLanding(nav, world, nav.Edges()[edge]) != 0 || LandsBySlig(nav, world, nav.Edges()[edge], nullptr, true) || nav.Edges()[edge].mKind == EdgeKind::eMount ||
                                      RideOntoSlig(nav, world, nav.Edges()[edge]) != 0 || OntoLiftAway(nav, world, nav.Edges()[edge]) || IntoZSight(nav, mZSights, nav.Edges()[edge]) ||
                                      (SleeperWoken(nav, world, nav.Edges()[edge].mTo) != 0 && SleeperWoken(nav, world, nav.Edges()[edge].mFrom) == 0) ||
                                      SleeperWokenLanding(nav, world, nav.Edges()[edge]) != 0 ||
                                      OntoIdleAoSlogFloor(nav, world, nav.Edges()[edge]) || OntoAoScrabFloor(nav, world, nav.Edges()[edge], scrabLifts) ||
                                      Domain::ParamiteWebHoist(nav, world, nav.Edges()[edge]) || OntoCorneredParamite(nav, world, nav.Edges()[edge]) ||
                                      world.mMineBlocked.count(edge) != 0 ||
                                      // (AO: and a hoist up where bats fly, dear, so that the plan weighs it against another way
                                      // (NavGraph::BatHung): taken as part of a walk about a region, it was never weighed. The
                                      // Stock Yards' way back, path 3: up past the bats to 3687,216 before the portal past the mines.)
                                      (nav.Edges()[edge].mKind == EdgeKind::eHoistUp && nav.BatHung(nav.Edges()[edge].mTo)) ||
                                      LiftPastSligs(nav, world, nav.Edges()[edge], nullptr); },
                             [&](s32 sw)
                             { return world.GoneForGood(sw); });

    // Switches that go on and off with another (a timer trigger's outputs): whatever sets the one sets them
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] > 1 && e.mSwitch > 1)
        {
            follows.push_back({e.mInputs[0], e.mSwitch});
        }
    }

    for (s32 i = 0; i < 256; i++)
    {
        if (world.mSwitches[i] || world.mGatesGone.count(static_cast<s32>(i)) != 0 ? world.Switch(static_cast<s32>(i), world.mGatesGone.count(static_cast<s32>(i)) == 0) != 0 : false)
        {
            d.mStart.Set(Key::Switch(i), 1);
        }
    }
    // (AO: a Slog kennel's floor open, GameView's MarkAoKennels)
    for (std::size_t i = 0; !nav.Input().mIsAe && i < world.mSlogSpawners.size(); i++)
    {
        if (world.Switch(World::KennelSwitch(i)) != 0)
        {
            d.mStart.Set(Key::Switch(World::KennelSwitch(i)), 1);
        }
    }
    // (AO: a Slog the map has asleep, dead: its hazard switch, which the zone that wakes it (GameView's MarkZoneSlogs) and the
    // take-overs on its screen wait on. Without it the Rupture Farms return's path 8 kept the zone by the door of 390 shut after
    // the Slog of 291 was dead, and there was no way back out.)
    for (std::size_t i = 0; !nav.Input().mIsAe && i < world.mAoSlogsAsleep.size(); i++)
    {
        if (world.mAoSlogsAsleep[i].mGone)
        {
            d.mStart.Set(Key::Switch(World::HazardSwitch(world.mAoSlogsAsleep[i].mId)), 1);
        }
    }
    if (abeNode >= 0)
    {
        d.mStart.Set(Key::kRegion, d.mRegions[abeNode] + 1);
    }
    d.mStart.Set(world.CarriesMeat() ? Key::kMeat : Key::kRocks, world.mRocks);
    d.mStart.Set(Key::kInvis, world.mInvisEver ? 1 : 0);
    d.mStart.Set(Key::kInvisNow, world.mInvisCharge || world.mInvisible || world.mInvisComing ? 1 : 0);
    // (AE, saving them all: on, and nearly run out, with none held: as good as none for what is planned now. The Mudomo
    // vault's path 12: the power of the lock of 1380, used on the Fleeches of 1500, ran out on the way up to the Paramites
    // it was planned for; the lock of 612,1160 on the way gives it again)
    if (mSaves && nav.Input().mIsAe && world.mInvisible && !world.mInvisCharge && !world.mInvisComing && world.mInvisLeft < 150)
    {
        d.mStart.Set(Key::kInvisNow, 0);
    }
    d.mStart.Set(Key::kShrykull, world.mShrykull ? 1 : 0);
    if (world.mRing)
    {
        d.mStart.Set(Key::kRing, 1);
    }
}

// AO: a Slig spawner that a motion detector's alarm sets going (SligSpawner.cpp makes its Slig once): its Slig set going
// first, from where the beam sees him but the Slig can't get at him, hung from the ledge over the detector's floor, and the
// detector's floor gone onto only once it is gone. A hanging Abe trips no beam (MotionDetector.cpp: LedgeHang, like standing
// still), but being let down into one does. The Stock Yards' way back, path 2: "lower and hang to trip the motion sensor and
// sound the alarm. When the Slig arrives pull up when he falls into the pit". Gone into the pit first, he was there when
// its Slig came down off the ledge onto the UXB by him.
static bool InBeamArea(const NavNode& n, const BeamArea& area)
{
    return n.mHalf == area.mHalf && n.mX >= area.mX1 && n.mX <= area.mX2 && n.mY >= area.mY1 - 10 && n.mY <= area.mY2 + 10;
}

static std::vector<std::pair<const Entity*, const BeamArea*>> AlarmSpawners(const NavGraph& nav, const World& world)
{
    std::vector<std::pair<const Entity*, const BeamArea*>> out;
    // (over world.mEntities itself: the pointers kept are into it. Over `ae ? std::vector<Entity>{} : world.mEntities`, a
    // copy, they dangled once the loop was done, and the gate read a freed Entity's id: Slig#4014 one run, 0 (switch 1000,
    // never on) the next, from the same binary. The Stock Yards return's path 2: the alarm then went unplanned, and he
    // died under the Slig it lets loose until STUCK.)
    if (nav.Input().mIsAe)
    {
        return out;
    }
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eSlig || spawner.mSwitch <= 1 || spawner.mGone || world.Switch(World::HazardSwitch(spawner.mId)) != 0)
        {
            continue;
        }
        for (const BeamArea& area : world.mBeamAreas)
        {
            if (area.mAlarm == spawner.mSwitch && area.mHalf == spawner.mHalf && (area.mDisable <= 1 || world.Switch(area.mDisable) == 0))
            {
                out.push_back({&spawner, &area});
            }
        }
    }
    return out;
}

// From region to region: the crossings of the nav graph, with what each needs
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
        const auto key = std::make_tuple(rf, rt, barrier ? e.mFeature : (OntoLiftAway(nav, world, e) ? -2 - nav.Nodes()[e.mTo].mLiftStop : -1));
        const auto found = cheapest.find(key);
        if (found == cheapest.end() || cost < found->second.first)
        {
            cheapest[key] = {cost, i};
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
        s32 condSwitch = 0;
        s32 condValue = 0;
        const bool barrier = nav.Condition(e, &condSwitch, &condValue);
        if (cheapest[std::make_tuple(rf, rt, barrier ? e.mFeature : (OntoLiftAway(nav, world, e) ? -2 - nav.Nodes()[e.mTo].mLiftStop : -1))].second != i)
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
        if (looseThere)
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
        // (AO: onto the floor of a Slig he has run from this visit, near it: with it dead. The way past it that the plan had
        // was run from each time, and taken again, with no end: paramonia_temple path 7, the runjump at 2638 past the Sligs
        // of 2427 and 2503 woke them at each go, and the take-over from the ledge of 3487 was never planned as the way along
        // costs less. With it, that take-over is the way, as the walkthrough has it: "Possess the Slig and have him kill his
        // partner before exploding." From the first run: from the second, the Slig chasing him had turned back for home by
        // the time he chanted, and walked off the screen before it was had.)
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
        {
            std::vector<u32> facing;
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
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY),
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
            const s32 landsBy = SleeperWokenLanding(nav, world, e);
            if (landsBy != 0 && !d.mStart.Has({Key::Mud(static_cast<u32>(landsBy)), 2}) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(static_cast<u32>(landsBy)), 2}) == pre.end())
            {
                wokenBy = landsBy;
            }
        }
        const s32 beat = (beatTo >= 0 && beatTo != SligBeat(nav, world, e.mFrom) ? kSligBeatCost : 0) + slogFloor;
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
        // (AE, a run that saves Mudokons: off a lift at a stop its mover brings it to, the lift is there, for the walk back
        // onto it (Key::LiftAt). The Mines' path 4: up the lift of 161 from 1920 and off at 462,1500 for the portal at
        // 1812,1500; the way out after is back onto that stop, and as the lift was planned it stayed at 1920: "the way out
        // needs it as it is" for every Mudokon there.)
        if (mSaves && nav.Input().mIsAe && e.mKind != EdgeKind::eLift && nav.Nodes()[e.mFrom].mLiftStop >= 0 && nav.Nodes()[e.mTo].mLiftStop < 0 &&
            nav.Input().mFeatures[nav.Nodes()[e.mFrom].mLiftStop].mSwitch > 1)
        {
            gives.push_back({Key::LiftAt(nav.Nodes()[e.mFrom].mLiftStop), 1});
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
        const s32 crossCost = 100 + e.mCost + (both ? unseen(pre) : 0) + beat + (zapped.empty() ? 0 : kZapFloorCost) + throughGate + facingCost + (IntoZSight(nav, mZSights, e) ? 3000 : 0) + DismountBySleeper(nav, world, e) +
                              // (AO: and off the beast where a Slig in the background sees him: getting off is some 75 frames stood still.
                              // Paramonia's path 2, off at 4586,317 under the Slig of 4532 he was shot each time; ridden on without a stop
                              // to the next screen he was not (measured): "Don't stop or even pause or you will be dead")
                              (e.mKind == EdgeKind::eDismount && (InZSight(nav, mZSights, e.mTo) || ZShotScreen(nav, world, e.mTo)) ? 3000 : 0);
        const std::string crossName = "Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY);
        add(crossName, pre, gives, crossCost + (wokenBy != 0 ? kSleeperWokenCost : 0), step);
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
}

s32 Domain::Builder::PenZone(s32 node) const
{
    const NavGraph& nav = mNav;
    if (!mSaves || !nav.Input().mIsAe || node < 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[node];
    const s32 scale = at.mHalf ? 2 : 1;
    const NavFeature* best = nullptr;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1 || f.mHalf != at.mHalf || std::abs(f.mY2 - at.mY) * scale > 30)
        {
            continue;
        }
        // (and Mudokons to be had on that floor of its screen: that is what it is for)
        const s32 gx = (f.mX1 + f.mX2) / 2;
        const s32 cam = nav.CameraOf(gx, f.mY2 - 5);
        bool toggled = false;
        bool muds = false;
        for (const Entity& e : mWorld.mEntities)
        {
            toggled = toggled || (e.mKind == EntityKind::eLever && e.mSwitch == f.mSwitch && e.mOp == 2);
            muds = muds || (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == f.mHalf && std::abs(e.mY2 - f.mY2) * scale <= 30 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam);
        }
        if (toggled && muds && (!best || std::abs(gx - at.mX) < std::abs((best->mX1 + best->mX2) / 2 - at.mX)))
        {
            best = &f;
        }
    }
    if (!best)
    {
        return -1;
    }
    const s32 cell = NavGraph::GridStep(best->mHalf);
    const s32 gx = (best->mX1 + best->mX2) / 2;
    const s32 side = at.mX < gx ? nav.NodeAt(best->mX1 - cell / 2, best->mY2, best->mHalf, 30) : nav.NodeAt(best->mX2 + cell / 2, best->mY2, best->mHalf, 30);
    return side >= 0 ? ScrabZone(nav, side) : -1;
}

// The locks Fleeches guard that can be got at by leading them off
void Domain::Builder::FleechLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::map<u32, FleechLure>& lures = mLures;
    std::set<s32>& letOut = mLetOut;
    // The locks Fleeches guard that can be got at by leading them off, worked out first: a lever that lets them
    // out for that may be pulled with them awake behind its gate
    for (const Entity& entity : world.mEntities)
    {
        const s32 node = entity.mKind == EntityKind::eSlapLock && !entity.mGone && world.mLocksSlapped.count(entity.mId) == 0 ? UseNode(nav, entity, nullptr) : -1;
        FleechLure lure;
                // Or led off: got to follow him away from it and come back to by another way (the walkthrough's
        // way with the first of the Mudanchee vaults)
        if (entity.mKind == EntityKind::eSlapLock && node >= 0)
        {
            std::vector<s32> homes;
            bool guarded = false;
            for (const Entity& f : world.mEntities)
            {
                if (f.mKind != EntityKind::eFleech || f.mGone || world.mFleechKilled.count(f.mId) != 0 || f.mHalf != entity.mHalf)
                {
                    continue;
                }
                const s32 scale = f.mHalf ? 2 : 1;
                const s32 at = nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30);
                // (one on the lock's floor within reach of whoever stands at it guards it as well)
                guarded = guarded || (std::abs(f.CentreX() - entity.CentreX()) <= 40 && std::abs(f.mY2 - entity.mY2) <= 120) || (at >= 0 && nav.Nodes()[at].mLine == nav.Nodes()[node].mLine && std::abs(f.CentreX() - nav.Nodes()[node].mX) * scale <= 150);
                if (at >= 0 && std::abs(f.CentreX() - entity.CentreX()) * scale <= 300 && std::abs(f.mY2 - entity.mY2) * scale <= 240)
                {
                    homes.push_back(at);
                }
            }
            if (guarded && !homes.empty())
            {
                const s32 own = entity.mInputs[1] > 1 ? entity.mInputs[1] : -1;
                const auto cost = [&nav, &world](s32 on, s32 open)
                {
                    return [&nav, &world, on, open](const NavEdge& e) -> s32
                    {
                        s32 condSwitch = 0;
                        s32 condValue = 0;
                        if (nav.Condition(e, &condSwitch, &condValue) && condSwitch != open && (condSwitch == on ? 1 : world.Switch(condSwitch)) != condValue)
                        {
                            return -1;
                        }
                        return std::max(1, e.mCost);
                    };
                };
                lure = LureFleeches(nav, world, homes, node, cost(-1, -1), cost(own, -1));
                // Shut in with it they cannot be led anywhere: with the barrier that keeps them in opened
                // first (the walkthrough: "pull the lever on the ground and lead the Fleeches on a chase")
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    if (lure.mFound || f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1 || f.mHalf != entity.mHalf || world.Switch(f.mSwitch) == (f.mStartClosed ? 1 : 0))
                    {
                        continue;
                    }
                    // (from where he lets them out)
                    s32 lever = -1;
                    for (const Entity& l : world.mEntities)
                    {
                        if (l.mKind == EntityKind::eLever && l.mSwitch == f.mSwitch && lever < 0)
                        {
                            lever = UseNode(nav, l, nullptr);
                        }
                    }
                    lure = LureFleeches(nav, world, homes, node, cost(-1, f.mSwitch), cost(own, f.mSwitch), f.mSwitch, lever);
                    lure.mSwitch = f.mSwitch;
                    lure.mValue = f.mStartClosed ? 1 : 0;
                }
            }
        }
        if (lure.mFound)
        {
            lures[entity.mId] = lure;
            if (lure.mSwitch > 1)
            {
                letOut.insert(lure.mSwitch);
            }
        }
    }
}

// The Fleeches a Scrab can be taken over and walked to
void Domain::Builder::FleechScrabs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::set<u32>& huntable = mHuntable;
    std::set<s32>& huntGates = mHuntGates;
    // The Fleeches a Scrab can be taken over and walked to: the ones on the floor of its floor, with every gate
    // between open (the walkthrough's way with the Mudanchee vault's fifth: "possess the Scrab in the background.
    // Have him go right, kill the Fleeches, then return all the way to the left"). Chanted for from a place on its
    // screen that no Scrab gets to. Not where foot switches make a trap of the floor: that is the rampage's.
    for (const Entity& scrab : world.mEntities)
    {
        if (scrab.mKind != EntityKind::eScrab || scrab.mGone || world.mScrabsKilled.count(scrab.mId) != 0)
        {
            continue;
        }
        const ScrabAt* own = world.ScrabOf(scrab.mId);
        const s32 sx = own ? own->mX : scrab.CentreX();
        const s32 sy = own ? own->mY : scrab.mY2;
        const s32 under = nav.NodeAt(sx, sy, scrab.mHalf, 30);
        if (under < 0)
        {
            continue;
        }
        const s32 line = nav.Nodes()[under].mLine;
        const s32 scale = scrab.mHalf ? 2 : 1;
        const auto onLine = [&](const Entity& e)
        {
            const s32 at = e.mHalf == scrab.mHalf ? nav.NodeAt(e.CentreX(), e.mY2, e.mHalf, 30) : -1;
            return at >= 0 && nav.Nodes()[at].mLine == line;
        };
        bool trap = false;
        for (const Entity& f : world.mEntities)
        {
            trap = trap || (f.mKind == EntityKind::eFootSwitch && onLine(f));
        }
        std::vector<Goap::Fact> gates;
        std::vector<Goap::Fact> dead;
        std::vector<u32> group;
        std::vector<s32> ways;
        for (const Entity& f : world.mEntities)
        {
            if (trap || f.mKind != EntityKind::eFleech || f.mGone || f.mInputs[1] != 0 || world.mFleechKilled.count(f.mId) != 0 || !onLine(f) || WallBetween(nav, sx, f.CentreX(), sy, scrab.mHalf))
            {
                continue;
            }
            bool way = true;
            std::vector<Goap::Fact> open;
            for (const NavFeature& g : nav.Input().mFeatures)
            {
                const s32 gx = (g.mX1 + g.mX2) / 2;
                if (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mHalf == scrab.mHalf && std::abs(g.mY2 - sy) * scale <= 30 && gx > std::min(sx, f.CentreX()) && gx < std::max(sx, f.CentreX()))
                {
                    way = way && g.mSwitch > 1;
                    open.push_back({Key::Switch(g.mSwitch), g.mStartClosed ? 1 : 0});
                    ways.push_back(g.mSwitch);
                }
            }
            if (!way)
            {
                continue;
            }
            dead.push_back({Key::Mud(f.mId), 2});
            group.push_back(f.mId);
            for (const Goap::Fact& g : open)
            {
                if (std::find(gates.begin(), gates.end(), g) == gates.end())
                {
                    gates.push_back(g);
                }
            }
        }
        if (dead.empty())
        {
            continue;
        }
        // (from any screen its floor is on: it wanders, and comes to where it sees him. One it is not on now is dearer.)
        const s32 cam = nav.CameraOf(sx, sy - 5);
        std::set<s32> cams;
        for (const NavNode& on : nav.Nodes())
        {
            if (on.mLine == line)
            {
                cams.insert(nav.CameraOf(on.mX, on.mY - 5));
            }
        }
        std::set<std::pair<s32, s32>> from;
        bool any = false;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& spot = nav.Nodes()[n];
            if (spot.mLow || spot.mHazard || spot.mLine == line || cams.count(nav.CameraOf(spot.mX, spot.mY - 5)) == 0 || ScrabReaches(nav, world, spot.mX, spot.mY, spot.mHalf, false))
            {
                continue;
            }
            // (nor on the floor of any other Scrab, one that waits before it strikes among them)
            bool scrabs = false;
            for (const Entity& other : world.mEntities)
            {
                const s32 at = other.mKind == EntityKind::eScrab && !other.mGone && other.mHalf == spot.mHalf ? nav.NodeAt(other.CentreX(), other.mY2, other.mHalf, 30) : -1;
                scrabs = scrabs || (at >= 0 && nav.Nodes()[at].mLine == spot.mLine);
            }
            if (scrabs || !from.insert({d.mRegions[n], nav.CameraOf(spot.mX, spot.mY - 5)}).second)
            {
                continue;
            }
            DomainStep hunt;
            hunt.mKind = StepKind::eScrabHunt;
            hunt.mEntity = scrab.mId;
            hunt.mEdge = static_cast<s32>(n);
            // (not with the power to go unseen in hand: the chant would spend it)
            std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}};
            pre.insert(pre.end(), gates.begin(), gates.end());
            add("Have Scrab#" + std::to_string(scrab.mId) + " kill the Fleeches of its floor from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), pre, dead, nav.CameraOf(spot.mX, spot.mY - 5) == cam || nav.CameraOf(spot.mX, spot.mY - 5) == nav.CameraOf(scrab.CentreX(), scrab.mY2 - 5) ? 900 : 3000, hunt);
            any = true;
        }
        if (any)
        {
            huntable.insert(group.begin(), group.end());
            huntGates.insert(ways.begin(), ways.end());
        }
    }
}

// What can be done with each thing of the path: levers, locks, wheels, Mudokons, mines...
void Domain::Builder::Entities()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    bool& kills = mKills;
    Domain& d = mD;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
    std::map<u32, FleechLure>& lures = mLures;
    std::set<s32>& letOut = mLetOut;
    std::set<u32>& huntable = mHuntable;
    std::set<s32>& huntGates = mHuntGates;
    for (const Entity& entity : world.mEntities)
    {
        DomainStep step;
        step.mEntity = entity.mId;
        const std::string name = std::string(EntityKindName(entity.mKind)) + "#" + std::to_string(entity.mId);
        switch (entity.mKind)
        {
            case EntityKind::eLever:
            case EntityKind::ePullRing:
            case EntityKind::eWorkWheel:
            case EntityKind::eHandStone:
            case EntityKind::eSlapLock:
                UseThing(entity, name, step);
                break;
            case EntityKind::eScrab:
                ScrabThing(entity, name, step);
                break;
            case EntityKind::eFleech:
                FleechThing(entity, name, step);
                break;
            case EntityKind::eSwitchLogic:
                SwitchLogicThing(entity, name, step);
                break;
            case EntityKind::eMineCar:
                MineCarThing(entity, name, step);
                break;
            case EntityKind::eRockSack:
                RockSackThing(entity, name, step);
                break;
            case EntityKind::ePantsLocker:
                PantsLockerThing(entity, name, step);
                break;
            case EntityKind::eUxb:
                UxbThing(entity, name, step);
                break;
            case EntityKind::eMine:
                MineThing(entity, name, step);
                break;
            case EntityKind::eMudokon:
                MudokonThing(entity, name, step);
                break;
            default:
                break;
        }
    }
}

void Domain::Builder::UseThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    std::map<u32, FleechLure>& lures = mLures;
    std::set<s32>& letOut = mLetOut;
    std::set<u32>& huntable = mHuntable;
    std::set<s32>& huntGates = mHuntGates;
    // (a lock that has been slapped is done: its switch is as good as on)
    if (entity.mKind == EntityKind::eSlapLock && world.mLocksSlapped.count(entity.mId) != 0)
    {
        if (entity.mSwitch > 1)
        {
            d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        }
        return;
    }
    const s32 node = UseNode(nav, entity, nullptr);
    // A Fleech hanging over a lock bites whoever slaps it: it has to be dead first (the walkthrough has
    // a Scrab do it)
    std::vector<Goap::Fact> guards;
    // (the ones of them that are Paramites loose on its floor: see the last resort at the plain use)
    std::vector<Goap::Fact> packGuards;
    // (the gates that shut those Paramites out of where he works it, and whether every one of them has one)
    std::vector<Goap::Fact> packShut;
    bool packGated = true;
    // (the shut gates that keep Paramites out of where he works it now, and how many they keep out)
    std::vector<Goap::Fact> packKept;
    s32 shutOutNow = 0;
    s32 paramitesNear = 0;
    if (entity.mKind == EntityKind::eSlapLock)
    {
        for (const Entity& f : world.mEntities)
        {
            if (f.mKind == EntityKind::eFleech && f.mHalf == entity.mHalf && std::abs(f.CentreX() - entity.CentreX()) <= 40 && std::abs(f.mY2 - entity.mY2) <= 120)
            {
                // (nor one asleep on the floor by a lock that gives the power to go unseen: the slap
                // wakes it, and he is off and unseen before it strikes. The walkthrough's way with
                // the fifth of the Mudanchee vaults: "sneak up to the Ghost Lock and slap it. Run
                // back to the right and climb up. Turn invisible")
                // (unless a Scrab can be had to kill it first: then that is the way, and the power is
                // kept for something else)
                if (f.mInputs[0] != 0 && f.mInputs[1] == 0 && entity.mInputs[0] > 0 && huntable.count(f.mId) == 0)
                {
                    continue;
                }
                // (nor one that is under the lock's floor altogether: on the floor below, or hung
                // from the underside of this one. The Mudomo vault's path 12)
                if (node >= 0 && f.mY1 >= nav.Nodes()[node].mY - 5)
                {
                    continue;
                }
                // (not one with a floor between it and the lock: it hangs over that floor)
                bool floorBetween = false;
                for (const NavNode& n : nav.Nodes())
                {
                    floorBetween = floorBetween || (n.mHalf == f.mHalf && std::abs(n.mX - f.CentreX()) <= 13 && n.mY >= f.mY2 && n.mY < entity.mY2 - 20);
                }
                if (!floorBetween)
                {
                    guards.push_back({Key::Mud(f.mId), 2});
                }
            }
        }
    }
    // Paramites on the floor it is used from, with no wall between. Two or more hunt him along it: only
    // unseen then (the Mudomo vaults' path 10: "turn invisible and run past the Paramites ... quickly
    // go down and slap the Ghost Lock, then get back up before the invisibility wears off"). One alone
    // keeps off him until it is cornered, and near it he corners it: that one is drawn off with meat
    // ("throw some meat behind you to get rid of the Paramite, then slap the Ghost Lock").
    u32 shy = 0;
    Goap::Fact shyFact{0, 0};
    if ((entity.mKind == EntityKind::eSlapLock || entity.mKind == EntityKind::eLever) && node >= 0)
    {
        const NavNode& at = nav.Nodes()[node];
        std::vector<u32> pack;
        s32 nearest = 100000;
        for (const Entity& para : world.mEntities)
        {
            // (one that came down its web counts as well, once it is down: the second Mudomo vault's #3000, let go
            // at the right end of the locks' floor, was left out, and the plan went on to the second lock with no
            // gate shut behind him. Saving runs only)
            bool webDown = false;
            for (const ParamiteAt& live : world.mParamites)
            {
                webDown = webDown || (live.mId == para.mId && !live.Hidden() && !live.mPossessed);
            }
            if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != at.mHalf || (para.mInputs[0] != 0 && !(nav.Input().mSaves && webDown)) || !nav.Input().mIsAe)
            {
                continue;
            }
            s32 px = para.CentreX();
            s32 py = para.mY2;
            for (const ParamiteAt& live : world.mParamites)
            {
                if (live.mId == para.mId)
                {
                    px = live.mX;
                    py = live.mY;
                }
            }
            const s32 on = nav.NodeAt(px, py, para.mHalf, 30);
            // (of the gates between, the one nearest the lock: shut now, it is the one kept shut; open, with another
            // shut further off, that further one is no matter, as this one may be shut instead. The second Mudomo
            // vault: #3000 behind the first lock's gate 106, kept by it for the second lock, which can't be got to
            // with 106 shut, where the second lock's own gate 107 would do. Saving runs only)
            const NavFeature* nearGate = nullptr;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 gx = (f.mX1 + f.mX2) / 2;
                if (nav.Input().mSaves && f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && gx > std::min(px, at.mX) && gx < std::max(px, at.mX) &&
                    (!nearGate || std::abs(gx - at.mX) < std::abs((nearGate->mX1 + nearGate->mX2) / 2 - at.mX)))
                {
                    nearGate = &f;
                }
            }
            const bool nearOpen = nearGate && world.Switch(nearGate->mSwitch) == (nearGate->mStartClosed ? 1 : 0);
            // (one shut out now behind a gate: that gate kept shut while it is worked. The second Mudomo vault's
            // locks: shut in with the lock by the plate, the plan stepped on the other plate first, which let the
            // Paramites back in on him.)
            if (on >= 0 && nav.Nodes()[on].mLine == at.mLine && !WallBetween(nav, px, at.mX, at.mY, at.mHalf) && GateBetween(nav, world, px, at.mX, at.mY, at.mHalf) && !nearOpen)
            {
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 gx = (f.mX1 + f.mX2) / 2;
                    const bool shutNow = f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0);
                    if (shutNow && (!nearGate || &f == nearGate) && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && gx > std::min(px, at.mX) && gx < std::max(px, at.mX))
                    {
                        const Goap::Fact keepIt{Key::Switch(f.mSwitch), f.mStartClosed ? 0 : 1};
                        if (std::find(packKept.begin(), packKept.end(), keepIt) == packKept.end())
                        {
                            packKept.push_back(keepIt);
                        }
                        shutOutNow++;
                    }
                }
            }
            if (on >= 0 && nav.Nodes()[on].mLine == at.mLine && !WallBetween(nav, px, at.mX, at.mY, at.mHalf) && (!GateBetween(nav, world, px, at.mX, at.mY, at.mHalf) || nearOpen))
            {
                pack.push_back(para.mId);
                nearest = std::min(nearest, std::abs(px - at.mX));
                // (and the gate between, open now, that shuts it out: the one nearest him)
                const NavFeature* gate = nullptr;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 gx = (f.mX1 + f.mX2) / 2;
                    // (one in the gateway counts as beyond it: the gate comes down between)
                    const s32 slack = NavGraph::GridStep(at.mHalf) / 2;
                    if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && (gx - at.mX) * (px - at.mX) > 0 &&
                        std::abs(gx - at.mX) < std::abs(px - at.mX) + slack &&
                        (!gate || std::abs(gx - at.mX) < std::abs((gate->mX1 + gate->mX2) / 2 - at.mX)))
                    {
                        gate = &f;
                    }
                }
                const Goap::Fact shutIt = gate ? Goap::Fact{Key::Switch(gate->mSwitch), gate->mStartClosed ? 0 : 1} : Goap::Fact{};
                packGated = packGated && gate;
                if (gate && std::find(packShut.begin(), packShut.end(), shutIt) == packShut.end())
                {
                    packShut.push_back(shutIt);
                }
            }
        }
        paramitesNear = static_cast<s32>(pack.size()) + shutOutNow;
        if (pack.size() >= 2 || (pack.size() == 1 && nearest <= 250))
        {
            for (u32 id : pack)
            {
                guards.push_back({Key::Mud(id), 2});
                packGuards.push_back({Key::Mud(id), 2});
            }
            if (pack.size() == 1)
            {
                shy = pack[0];
                shyFact = {Key::Mud(shy), 2};
            }
        }
    }
    // (what it takes with the meat thrown: everything but that Paramite out of the way)
    const auto withMeat = [&shyFact](std::vector<Goap::Fact> pre)
    {
        pre.erase(std::remove(pre.begin(), pre.end(), shyFact), pre.end());
        return pre;
    };
    DomainStep meatStep;
    meatStep.mKind = StepKind::eMeatUse;
    meatStep.mEntity = entity.mId;
    meatStep.mOther = shy;
    // Or led off: got to follow him away from it and come back to by another way (the walkthrough's
    // way with the first of the Mudanchee vaults)
    const FleechLure lure = lures.count(entity.mId) ? lures[entity.mId] : FleechLure();
    if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0 && node >= 0 && !world.mInvisEver && entity.mSwitch <= 1)
    {
        step.mKind = StepKind::eUse;
        std::vector<Goap::Fact> pre{regionFact(node), {Key::kInvis, 0}};
        pre.insert(pre.end(), guards.begin(), guards.end());
        add("Get invisibility from " + name, pre, {{Key::kInvis, 1}, {Key::kInvisNow, 1}}, 150, step);
        if (shy)
        {
            add("Throw meat for Paramite#" + std::to_string(shy) + " and get invisibility from " + name, withMeat(pre), {{Key::kInvis, 1}, {Key::kInvisNow, 1}}, 300, meatStep);
            d.mActions.back().mSpend = {Key::kMeat, 1};
        }
    }
    // One that has given it already gives it again when its screen comes back (InvisAgainTask): off it and back.
    // FeeCo's Executive Offices (path 11): given at 932,376 for the way past the luggage, the power ran out, and the
    // drop to the Sligs' floor at 873,389 had no way: "Slap it, turn invisible and drop to the bottom level".
    // (AE, saving them all: a tomb's lock too, once slapped: it gives it again the same way, SlapLock.cpp's state 4 when
    // its screen comes back. The Mudomo vault's path 12 on the way back from path 11: the lock of 612,1160, slapped on the
    // way to path 15, on the way up to the Paramite of the ledge of 612,940; the guide's "slap the Ghost Lock to get the
    // invisibility ring. Chant, then climb past the Paramite")
    if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0 && node >= 0 && world.mInvisEver && (entity.mSwitch <= 1 || (mSaves && nav.Input().mIsAe && world.Switch(entity.mSwitch) == 1)))
    {
        DomainStep again;
        again.mKind = StepKind::eInvisAgain;
        again.mEntity = entity.mId;
        again.mEdge = node;
        std::vector<Goap::Fact> pre{regionFact(node), {Key::kInvisNow, 0}};
        pre.insert(pre.end(), guards.begin(), guards.end());
        add("Get invisibility again from " + name + ", off its screen and back", pre, {{Key::kInvisNow, 1}}, 400, again);
    }
    // A wheel on only while it is turned that calls a Glukkon in: turned till that is out (Zulag 14: "climb up
    // to the right and turn the wheel to summon a Glukkon. Possess him."). Its switch is planned as on: the
    // Glukkon out is planned with as if it were (addForGlukkon).
    if (node >= 0 && entity.mHoldOnly && entity.mKind == EntityKind::eWorkWheel && entity.mSwitch > 1)
    {
        bool calls = false;
        for (const GlukkonSpawn& spawn : world.mGlukkonSpawn)
        {
            calls = calls || spawn.mSwitch == entity.mSwitch;
        }
        bool out = false;
        for (const GlukkonAt& glukkon : world.mGlukkons)
        {
            out = out || (glukkon.mSpawnSwitch == entity.mSwitch && glukkon.mOut);
        }
        if (calls && !out)
        {
            step.mKind = StepKind::eUse;
            std::vector<Goap::Fact> pre{regionFact(node), {Key::Switch(entity.mSwitch), 0}};
            pre.insert(pre.end(), guards.begin(), guards.end());
            add("Call the Glukkon with " + name, pre, {{Key::Switch(entity.mSwitch), 1}}, 150, step);
        }
    }
    if (node < 0 || entity.mHoldOnly || entity.mSwitch <= 1)
    {
        return;
    }
    const u32 key = Key::Switch(entity.mSwitch);
    if (entity.mKind == EntityKind::eWorkWheel)
    {
        // A blind Mudokon on the wheel's floor can be called to it from anywhere on its screen that
        // is on the wheel's side of it: it walks until the wheel stops it
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || !mud.mBlind || mud.mGone || mud.mHalf != entity.mHalf)
            {
                continue;
            }
            const s32 mudNode = UseNode(nav, mud, nullptr);
            bool gets = mudNode >= 0 && nav.Nodes()[mudNode].mLine == nav.Nodes()[node].mLine;
            for (s32 cur = mudNode; gets && cur != node;)
            {
                const NavNode& n = nav.Nodes()[cur];
                s32 next = -1;
                for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount && next < 0; i++)
                {
                    const NavEdge& e = nav.Edges()[i];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    if (e.mKind == EdgeKind::eWalk && to.mLine == n.mLine && (to.mX - n.mX) * (nav.Nodes()[node].mX - n.mX) > 0 && !to.mHazard && to.mSweep < 0 && to.mSweepHigh < 0 && !nav.Condition(e, nullptr, nullptr))
                    {
                        next = e.mTo;
                    }
                }
                gets = next >= 0;
                cur = next;
            }
            if (!gets || mudNode == node)
            {
                continue;
            }
            std::set<s32> from;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                if (CallSpot(nav, mud, entity, static_cast<s32>(n)) && from.insert(d.mRegions[n]).second)
                {
                    DomainStep send;
                    send.mKind = StepKind::eSend;
                    send.mEntity = mud.mId;
                    send.mOther = entity.mId;
                    add("Send Mudokon#" + std::to_string(mud.mId) + " to " + name + " from " + std::to_string(nav.Nodes()[n].mX) + "," + std::to_string(nav.Nodes()[n].mY), {regionFact(static_cast<s32>(n)), {Key::Mud(mud.mId), 0}, {key, 0}}, {{key, 1}}, 250, send);
                }
            }
        }
    }
    step.mKind = StepKind::eUse;
    // A gate with a Scrab behind it is only opened with the power to go invisible in hand (the
    // walkthrough's way past the vault's second screen): it is there to keep the Scrab in. Shutting
    // one is fine.
    bool freesOn = false;
    bool freesOff = false;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        // (not a gate a Scrab is to be walked through to Fleeches: that one is opened for it)
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch != entity.mSwitch || huntGates.count(f.mSwitch) != 0)
        {
            continue;
        }
        for (const Entity& scrab : world.mEntities)
        {
            if (scrab.mKind == EntityKind::eScrab && !scrab.mGone && scrab.mHalf == f.mHalf && std::abs(scrab.mY2 - f.mY2) <= 30 && std::abs(scrab.CentreX() - (f.mX1 + f.mX2) / 2) <= 300)
            {
                freesOn = freesOn || f.mStartClosed;
                freesOff = freesOff || !f.mStartClosed;
            }
        }
    }
    // A Slig awake on its floor and screen whose beat never leaves that screen, with a security orb there so that it is
    // no Slig to take over (no chanting under an orb): sooner dead first, which only another can do. ClearSligTask finds it
    // so as it goes there and may give up, unless it raids from elsewhere: the plain use stays, dearer. (The Scrabanian
    // Temple's path 3, the hand stone of 3019 under the orb at 1603 with the Slig that walks 1308..1490: "Now go right and
    // kill the lone Slig then end your own miserable life".)
    std::vector<Goap::Fact> sligGuards;
    bool wakes = false;
    {
        const NavNode& at = nav.Nodes()[node];
        const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        for (const Entity& slig : orb && !world.mInvisCharge ? world.mEntities : NoneOf<Entity>())
        {
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 && slig.mBeatMax > slig.mBeatMin &&
                nav.CameraOf(slig.mBeatMin, sy - 5) == cam && nav.CameraOf(slig.mBeatMax, sy - 5) == cam && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                sligGuards.push_back({Key::Mud(slig.mId), 2});
            }
            // (AO: one asleep right by it, which the pull wakes, and it shoots him where he stands: dead first, and no plain
            // use at all. Zulag 2's path 3, the lever of 2500 with the Slig asleep at 2531 on it, under the claw of 2327.)
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            if (!nav.Input().mIsAe && slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState == 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 &&
                std::abs(sx - at.mX) <= 3 * NavGraph::GridStep(at.mHalf) && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                sligGuards.push_back({Key::Mud(slig.mId), 2});
                wakes = true;
            }
        }
        // (AO: switch 120 on wakes every Slig asleep, each as its screen comes up: Slig::Brain_Sleeping. Dead first, and
        // no plain use. Paramonia's path 1: the lever of 3376 pulled first, the Slig asleep at 2513 was awake as he came
        // onto its screen, by the rock sack and the bomb the walkthrough has kill it, and shot him; with the plain use
        // only dearer, it was still the one taken.)
        for (const Entity& slig : !nav.Input().mIsAe && entity.mSwitch == 120 ? world.mEntities : NoneOf<Entity>())
        {
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState == 1 && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                if (std::find(sligGuards.begin(), sligGuards.end(), Goap::Fact{Key::Mud(slig.mId), 2}) == sligGuards.end())
                {
                    sligGuards.push_back({Key::Mud(slig.mId), 2});
                }
                wakes = true;
            }
        }
    }
    if (entity.mOp == 0 || entity.mOp == 2)
    {
        std::vector<Goap::Fact> pre{regionFact(node), {key, 0}};
        pre.insert(pre.end(), guards.begin(), guards.end());
        // Nor is a gate opened onto a Fleech that sleeps just behind it: that one is killed first
        // (one that is awake there is led off, where that is what the gate is opened for: see the locks.
        // And one asleep on the floor sleeps on: a gate makes no noise, and he sneaks by it.)
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch != entity.mSwitch || !f.mStartClosed)
            {
                continue;
            }
            // (pulled from the other layer than its gate is in, what the gate lets out does not
            // get at him: the second Mudomo vault, whose levers are in the background)
            if (node >= 0 && nav.Nodes()[node].mHalf != f.mHalf)
            {
                continue;
            }
            for (const Entity& fl : world.mEntities)
            {
                const Goap::Fact dead{Key::Mud(fl.mId), 2};
                if (fl.mKind == EntityKind::eFleech && (fl.mInputs[1] != 0 || (fl.mInputs[0] == 0 && letOut.count(entity.mSwitch) == 0)) && fl.mHalf == f.mHalf && std::abs(fl.CentreX() - (f.mX1 + f.mX2) / 2) <= 80 && fl.mY2 <= f.mY2 + 10 && fl.mY2 >= f.mY2 - 120 && std::find(pre.begin(), pre.end(), dead) == pre.end())
                {
                    // (unless this lever is the one the Scrab is let through by)
                    bool scrabGate = false;
                    for (const Entity& scrab : world.mEntities)
                    {
                        scrabGate = scrabGate || (scrab.mKind == EntityKind::eScrab && std::abs(scrab.mY2 - f.mY2) <= 30 && std::abs(scrab.CentreX() - (f.mX1 + f.mX2) / 2) <= 300);
                    }
                    if (!scrabGate)
                    {
                        pre.push_back(dead);
                    }
                }
            }
        }
        if (freesOn)
        {
            pre.push_back({Key::kInvisNow, 1});
        }
        // On the floor of a Scrab that no gate can be shut on (there is none along that floor), in reach
        // of it, and got to from cells it does not get to with no crossing between that would ask for
        // it (a ledge over its floor):
        // unseen (the walkthrough's sixth Mudanchee vault: "use your invisibility power to slap that
        // other Ghost Lock, then jump back into the well")
        std::vector<Goap::Fact> scrabGates;
        // On a floor with a gate, a Scrab that can get to him where he works the thing, even one that waits before
        // it strikes: run from on the way, it gets him as he stands there. Its gate shut first, or unseen.
        // (Mudanchee vault path 4: the ghost lock at 1792,319, slapped with Scrab#3002 out on its floor past the
        // open slam door of lever 4003; he was killed there twelve times.)
        if (node >= 0)
        {
            const NavNode& at = nav.Nodes()[node];
            bool gated = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 by = f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf ? nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30) : -1;
                gated = gated || (by >= 0 && nav.Nodes()[by].mLine == at.mLine);
            }
            std::vector<Goap::Fact> shut;
            bool canShut = true;
            if (gated && ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, false, nullptr, &shut, &canShut, true) && canShut && !shut.empty())
            {
                scrabGates = shut;
            }
        }
        if (!freesOn && node >= 0)
        {
            const NavNode& at = nav.Nodes()[node];
            bool canShut = true;
            std::vector<Goap::Fact> shut;
            // (not on a floor with a gate anywhere along it: there the Scrabs are shut in behind it
            // first, or lured off, and the steps for that say so)
            bool gated = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 by = f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf ? nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30) : -1;
                gated = gated || (by >= 0 && nav.Nodes()[by].mLine == at.mLine);
            }
            if (!gated && ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, false, nullptr, &shut, &canShut) && !canShut)
            {
                bool mixed = false;
                for (std::size_t n = 0; n < nav.Nodes().size() && !mixed; n++)
                {
                    const NavNode& other = nav.Nodes()[n];
                    mixed = d.mRegions[n] == d.mRegions[node] && !ScrabReaches(nav, world, other.mX, other.mY, other.mHalf, false);
                }
                // (AE: AO has no power to go unseen, and its Scrab floors are crossed timed, ScrabWaryTask. The
                // Scrabanian Temple's path 9, the lever of 33 on the floor of the Scrab in the background.)
                if (mixed && nav.Input().mIsAe)
                {
                    pre.push_back({Key::kInvisNow, 1});
                }
            }
        }
        bool watchedOrb = false;
        // At a place a Slig watches, a security orb on its screen (no chant there, so it is not taken
        // over): unseen (the Mudanchee trial: "turn invisible and climb up. Go right and slap the 2
        // Ghost Locks")
        if (node >= 0 && std::find(pre.begin(), pre.end(), Goap::Fact{Key::kInvisNow, 1}) == pre.end() && !(entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0))
        {
            const NavNode& at = nav.Nodes()[node];
            bool watched = false;
            std::set<u32> orbs;
            std::vector<std::pair<s32, s32>> watchers;
            for (const SligAt& slig : world.Threats())
            {
                if (slig.mAsleep || slig.mPossessed || slig.mHalf != at.mHalf || std::abs(slig.mY - at.mY) > 45 || std::abs(slig.mX - at.mX) >= 450)
                {
                    continue;
                }
                watchers.push_back({slig.mX, slig.mY});
                for (const Entity& orb : world.mEntities)
                {
                    if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone &&
                        (nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(slig.mX, slig.mY - 5) || nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(at.mX, at.mY - 5)))
                    {
                        orbs.insert(orb.mId);
                    }
                    // (its screen or the thing's: its beat may cross both)
                    watched = watched || (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone &&
                                          (nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(slig.mX, slig.mY - 5) || nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(at.mX, at.mY - 5)));
                }
            }
            // (taking it over from the next screen, which has no orb, was tried: its beat has it
            // there some 50 frames at a time, and a chant needs more)
            // (only where the power to go unseen is to be had: in a path with no lock that gives it
            // there is nothing to wait for, and the thing is used as it always was. The Mines' path
            // 10: the Slig by the well at 1404,339 wakes as he lands, and with this asked for the
            // levers there were never pulled.)
            bool power = world.mInvisCharge || world.mInvisible || world.mInvisComing;
            for (const Entity& lock : world.mEntities)
            {
                // (one there is a way to from where he is, shut or not: FeeCo's Executive Offices, whose one
                // lock is a well back from the lever a Slig watches under an orb, and wells go one way)
                if (lock.mKind != EntityKind::eSlapLock || lock.mInputs[0] <= 0 || power)
                {
                    continue;
                }
                const s32 lockNode = UseNode(nav, lock, nullptr);
                if (abeNode < 0 || lockNode < 0)
                {
                    power = true;
                    continue;
                }
                std::vector<char> seen(nav.Nodes().size(), 0);
                std::vector<s32> open{abeNode};
                seen[abeNode] = 1;
                while (!open.empty() && !power)
                {
                    const s32 cur = open.back();
                    open.pop_back();
                    power = cur == lockNode;
                    for (s32 k = 0; k < nav.Nodes()[cur].mEdgeCount; k++)
                    {
                        const s32 to = nav.Edges()[nav.Nodes()[cur].mFirstEdge + k].mTo;
                        if (!seen[to])
                        {
                            seen[to] = 1;
                            open.push_back(to);
                        }
                    }
                }
            }
            // (or, in a path with a boom machine, with that orb blown up first: then the Sligs are taken
            // over as anywhere. The walkthrough of the Barracks' Slig bunks: "throw the grenade forward on
            // the fifth beep to blow up the Chant Protector along with the Slig. Possess and kill the
            // bottom Sligs, then go down to pull the lever".)
            bool boom = false;
            for (const Entity& machine : world.mEntities)
            {
                // (one he can get to as things are, or from the thing: the Barracks' path 1 has its
                // machine behind the gate this very lever opens, and the lever was never pulled)
                const s32 machineNode = machine.mKind == EntityKind::eRockSack && machine.mInputs[1] == 2 && !machine.mGone ? UseNode(nav, machine, nullptr) : -1;
                boom = boom || (machineNode >= 0 && (d.mRegions[machineNode] == d.mRegions[node] || (abeNode >= 0 && d.mRegions[machineNode] == d.mRegions[abeNode]) || world.mRocks > 0));
            }
            if (watched && power)
            {
                pre.push_back({Key::kInvisNow, 1});
                watchedOrb = true;
            }
            else if (watched && boom)
            {
                // (or, where each of those Sligs is one a grenade is thrown at, with them dead: that is
                // what the grenades are for, and the orb is nothing to him then. The Barracks' path 1:
                // the wheel at the top, watched by the Slig the second grenade is for, had the plan
                // throw a third at the orb, which missed every time.)
                std::vector<Goap::Fact> dead;
                const std::vector<GrenadeTarget> targets = GrenadeTargets(nav.Input(), world);
                for (const auto& w : watchers)
                {
                    const GrenadeTarget* is = nullptr;
                    for (const GrenadeTarget& t : targets)
                    {
                        if (!is && std::abs(t.mFloorY - w.second) <= 10 && w.first >= t.mLineX1 - 30 && w.first <= t.mLineX2 + 30)
                        {
                            is = &t;
                        }
                    }
                    if (!is)
                    {
                        dead.clear();
                        break;
                    }
                    dead.push_back({Key::Switch(World::HazardSwitch(is->mSlig)), 1});
                }
                if (!dead.empty())
                {
                    pre.insert(pre.end(), dead.begin(), dead.end());
                }
                for (u32 orb : orbs)
                {
                    if (dead.empty())
                    {
                        pre.push_back({Key::Switch(World::HazardSwitch(orb)), 1});
                    }
                }
            }
        }
        // (one that opens such a gate by way of something else, a timer in the Mudanchee vault's path 4,
        // is not held back: the crossings onto that Scrab's floor want its gate shut or him unseen)
        for (s32 first : PulledFirst(nav, world, entity))
        {
            pre.push_back({Key::Switch(first), 1});
        }
        std::vector<Goap::Fact> gives{{key, 1}};
        if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0)
        {
            gives.push_back({Key::kInvis, 1});
            gives.push_back({Key::kInvisNow, 1});
        }
        // (dear on a floor a Glukkon stands on with Sligs awake on its screen: that lever is the Glukkon's to
        // have pulled, by one of them. The Executive Office of Bonewerkz: gone for by Abe, he was shot.)
        s32 useCost = 150;
        if (node >= 0)
        {
            const NavNode& at = nav.Nodes()[node];
            bool glukkon = false;
            bool sligs = false;
            for (const GlukkonAt& g : world.mGlukkons)
            {
                glukkon = glukkon || (g.mHalf == at.mHalf && std::abs(g.mY - at.mY) <= 30 && nav.CameraOf(g.mX, g.mY - 5) == nav.CameraOf(at.mX, at.mY - 5));
            }
            for (const SligAt& slig : world.mSligs)
            {
                sligs = sligs || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == at.mHalf && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(at.mX, at.mY - 5));
            }
            // (or with Sligs the map puts on that screen: they drop in as he comes)
            for (const Entity& e : world.mEntities)
            {
                sligs = sligs || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == at.mHalf && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(at.mX, at.mY - 5));
            }
            useCost += glukkon && sligs ? 2000 : 0;
        }
        // (AO: dear, a lever that sets a Slog kennel going by it: that is for a Slig taken over to pull, and shoot what
        // comes out, Builder::SligBursts' pull. Not never: there may be no Slig for it.)
        if (!nav.Input().mIsAe && SetsKennel(world, entity))
        {
            useCost += 3000;
        }
        // A lever that makes a Slig level with him on a floor of its own: pulled, then at a run off his
        // floor to the hoist up to the Slig's and up to hang from it, unseen, until the Slig has walked
        // off that floor; then it is taken over from above, has a lever of the floor it went down to
        // pulled if one is wanted, and is burst. Pulled and stood by, it shoots 22 frames after it is made. (The brewery's fourth Zulag: "pull the next lever up top on
        // the right, immediately running forward as the Slig appears. Pull up to the ledge as he walks
        // off of it ... Possess the Slig. Position yourself to the right of the lever ... pull the lever".)
        u32 called = 0;
        const s32 ledge = entity.mKind == EntityKind::eLever && world.Switch(entity.mSwitch) == 0 ? SligCallLedge(nav, world, entity, &called) : -1;
        if (ledge >= 0)
        {
            const Entity* made = world.Find(called);
            const s32 lands = SligNode(nav, *made);
            DomainStep call;
            call.mKind = StepKind::eSligCall;
            call.mEntity = entity.mId;
            call.mOther = called;
            call.mEdge = 0;
            std::vector<Goap::Fact> callGives = gives;
            callGives.push_back({Key::Mud(called), 2});
            add("Call Slig#" + std::to_string(called) + " with " + name + " sw" + std::to_string(entity.mSwitch) + " hung under its floor until it walks off, take it over and burst it", pre, callGives, 700, call);
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind != EntityKind::eLever || other.mId == entity.mId || other.mSwitch <= 1 || other.mHalf != entity.mHalf || world.Switch(other.mSwitch) != 0 || std::abs(other.mY2 - entity.mY2) <= 45)
                {
                    continue;
                }
                const s32 by = UseNode(nav, other, nullptr);
                if (by < 0)
                {
                    continue;
                }
                const s32 line = nav.Nodes()[by].mLine;
                std::vector<Goap::Fact> gates;
                const std::vector<s32> way = SligWay(nav, lands, [&](s32 n)
                                                     { return nav.Nodes()[n].mLine == line && std::abs(nav.Nodes()[n].mX - other.CentreX()) <= 3 * NavGraph::GridStep(other.mHalf); }, &gates, nullptr);
                if (way.empty() || !gates.empty())
                {
                    continue;
                }
                DomainStep both = call;
                both.mEdge = static_cast<s32>(other.mId);
                std::vector<Goap::Fact> bothGives = callGives;
                bothGives.push_back({Key::Switch(other.mSwitch), 1});
                add("Call Slig#" + std::to_string(called) + " with " + name + " sw" + std::to_string(entity.mSwitch) + " hung under its floor until it walks off, take it over, have it pull Lever#" + std::to_string(other.mId) + " sw" + std::to_string(other.mSwitch) + " and burst it", pre, bothGives, 750, both);
            }
        }
        else
        {
            // (Paramites kept out by gates shut now: kept out while he is at it. Even one: shut in with him there it
            // is cornered, and turns on him)
            if (paramitesNear >= 1 && !packKept.empty())
            {
                for (const Goap::Fact& f : packKept)
                {
                    if (std::find(pre.begin(), pre.end(), f) == pre.end())
                    {
                        pre.push_back(f);
                    }
                }
            }
            if (!scrabGates.empty() && std::find(pre.begin(), pre.end(), Goap::Fact{Key::kInvisNow, 1}) == pre.end())
            {
                std::vector<Goap::Fact> unseenAt = pre;
                unseenAt.push_back({Key::kInvisNow, 1});
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on unseen by the Scrab", unseenAt, gives, useCost + 300, step);
                pre.insert(pre.end(), scrabGates.begin(), scrabGates.end());
            }
            if (!sligGuards.empty())
            {
                std::vector<Goap::Fact> guarded = pre;
                guarded.insert(guarded.end(), sligGuards.begin(), sligGuards.end());
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on, the Slig that watches it gone", guarded, gives, useCost, step);
            }
            if (!wakes)
            {
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on", pre, gives, useCost + (sligGuards.empty() ? 0 : 1500), step);
                // (AE, saving them: a gate let open on a Scrab, or with it shut in behind another gate first, PenZone)
                const s32 pen = freesOn ? PenZone(node) : -1;
                if (pen >= 0)
                {
                    std::vector<Goap::Fact> penned;
                    for (const Goap::Fact& f : pre)
                    {
                        if (!(f == Goap::Fact{Key::kInvisNow, 1}))
                        {
                            penned.push_back(f);
                        }
                    }
                    penned.push_back({Key::ScrabClear(pen), 1});
                    add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on, the Scrabs shut in", penned, gives, useCost + 100, step);
                }
            }
        }
        // With Paramites loose on its floor and nothing that rids it of them: all the same, dear, so that
        // any other way is taken first. One alone keeps off him until it is cornered, and the tries
        // differ. (The second Mudomo vault in the run from the Mines: the second Paramite stayed loose
        // on the locks' floor, nothing was offered for it, and there the run ended. For now: the run
        // is to get on, its deaths are counted later.)
        if (!packGuards.empty() && nav.Input().mIsAe)
        {
            std::vector<Goap::Fact> bare;
            for (const Goap::Fact& f : pre)
            {
                if (std::find(packGuards.begin(), packGuards.end(), f) == packGuards.end())
                {
                    bare.push_back(f);
                }
            }
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on with the Paramites of its floor about", bare, gives, 6000, step);
            // (or with them shut out behind gates: the second Mudomo vault's locks, each between two foot switches
            // and two gates, "stop on the first pressure plate beside the Ghost Lock to trap them outside")
            if (packGated && !packShut.empty())
            {
                std::vector<Goap::Fact> shutOut = bare;
                shutOut.insert(shutOut.end(), packShut.begin(), packShut.end());
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on with the Paramites shut out", shutOut, gives, useCost + 100, step);
            }
        }
        if (shy)
        {
            add("Throw meat for Paramite#" + std::to_string(shy) + " and use " + name + " sw" + std::to_string(entity.mSwitch) + " on", withMeat(pre), gives, 300, meatStep);
            d.mActions.back().mSpend = {Key::kMeat, 1};
        }
        // A lever with a trap door for the cell on its other side: from there too, where that is another
        // part of the path (he comes down on it, and what the lever does is open it under him. The
        // Mudomo hub at 3187,1140: "immediately pull the lever beside you or you're lunch".)
        if (entity.mKind == EntityKind::eLever && node >= 0)
        {
            s32 penGate = -1;
            s32 penOpen = -1;
            s32 penShut = -1;
            std::vector<u32> penGroup;
            if (FleechPen(nav, world, entity, &penGate, &penOpen, &penShut, &penGroup))
            {
                std::vector<Goap::Fact> penPre;
                std::vector<Goap::Fact> penGives = gives;
                for (const Goap::Fact& f : pre)
                {
                    bool ofGroup = false;
                    for (u32 id : penGroup)
                    {
                        ofGroup = ofGroup || (f.mKey == Key::Mud(id) && f.mValue == 2);
                    }
                    if (!ofGroup)
                    {
                        penPre.push_back(f);
                    }
                }
                for (u32 id : penGroup)
                {
                    penGives.push_back({Key::Mud(id), 2});
                }
                penGives.push_back(regionFact(penShut));
                DomainStep pen;
                pen.mKind = StepKind::eFleechPen;
                pen.mEntity = entity.mId;
                pen.mOther = static_cast<u32>(penGate);
                const NavFeature& pg = nav.Input().mFeatures[penGate];
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on and shut its Fleeches in behind the gate at " + std::to_string((pg.mX1 + pg.mX2) / 2) + "," + std::to_string(pg.mY2), penPre, penGives, 700, pen);
            }
        }
        if (entity.mKind == EntityKind::eLever && node >= 0)
        {
            const s32 alt = UseNode(nav, entity, nullptr, 1);
            if (alt >= 0 && alt != node && nav.Nodes()[alt].mTrapDoor >= 0 && d.mRegions[alt] != d.mRegions[node])
            {
                std::vector<Goap::Fact> altPre = pre;
                altPre[0] = regionFact(alt);
                DomainStep other = step;
                other.mOther = 1;
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on from the trap door", altPre, gives, 100, other);
            }
            // (or from its other side, where that is another region: dearer than the side it is pulled from as a
            // rule. Zulag 9's first executive office: the lever of 198 that turned the electric wall on, from the
            // gate's side of the wall, to turn it off again.)
            else if (alt >= 0 && alt != node && d.mRegions[alt] != d.mRegions[node])
            {
                std::vector<Goap::Fact> altPre = pre;
                altPre[0] = regionFact(alt);
                DomainStep other = step;
                other.mOther = 1;
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on from its other side", altPre, gives, useCost + 100, other);
            }
        }
        // A lock Fleeches guard: unseen they do not find him at it. The Mudanchee trial's last: its
        // door takes a while to open after the slap, the Fleeches of its room wake as he comes and
        // walk their ledges, and take no notice of him unseen, or seen but quiet on the floor below.
        // (with enough of the power's time left for the way there, the slap and the way down: some
        // 170 frames, measured there)
        if (!guards.empty() && !watchedOrb && !(entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0) &&
            (world.mInvisCharge || world.mInvisComing || !world.mInvisible || world.mInvisLeft >= kUnseenUse))
        {
            std::vector<Goap::Fact> unseenPre;
            for (const Goap::Fact& f : pre)
            {
                if (std::find(guards.begin(), guards.end(), f) == guards.end())
                {
                    unseenPre.push_back(f);
                }
            }
            unseenPre.push_back({Key::kInvisNow, 1});
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on unseen", unseenPre, gives, 450, step);
        }
        if (lure.mFound)
        {
            DomainStep lead;
            lead.mKind = StepKind::eFleechLure;
            lead.mEntity = entity.mId;
            std::vector<Goap::Fact> leadPre{regionFact(lure.mBait), {key, 0}};
            if (lure.mSwitch > 1)
            {
                leadPre.push_back({Key::Switch(lure.mSwitch), lure.mValue});
            }
            for (s32 first : PulledFirst(nav, world, entity))
            {
                leadPre.push_back({Key::Switch(first), 1});
            }
            add("Lead the Fleeches off and use " + name, leadPre, gives, 600, lead);
        }
        // Or what its gate keeps in is led to a Scrab and killed with it
        if (entity.mKind == EntityKind::eLever)
        {
            const FleechLead led = LeadFleeches(nav, world, node, entity.mSwitch);
            if (led.mFound)
            {
                DomainStep lead;
                lead.mKind = StepKind::eFleechLead;
                lead.mEntity = entity.mId;
                // (not with the power to go unseen in hand: the chant for the Scrab would spend it)
                std::vector<Goap::Fact> leadPre{regionFact(node), {key, 0}, {Key::kInvisNow, 0}};
                for (s32 first : PulledFirst(nav, world, entity))
                {
                    leadPre.push_back({Key::Switch(first), 1});
                }
                std::vector<Goap::Fact> leadGives{{key, 1}};
                for (u32 f : led.mGroup)
                {
                    leadGives.push_back({Key::Mud(f), 2});
                }
                add("Let the Fleeches out with " + name + " and lead them to Scrab#" + std::to_string(led.mScrab), leadPre, leadGives, 1500, lead);
            }
        }
        // Or a Paramite of the floor under a ring pulls it: taken over from a place on its screen that is
        // not on its level (alone it keeps off him, but cornered it strikes), where no orb stops the
        // chant. The Mudomo vaults' way with every ring that hangs over a pit.
        if (entity.mKind == EntityKind::ePullRing)
        {
            const NavNode& under = nav.Nodes()[node];
            const s32 scale = under.mHalf ? 2 : 1;
            for (const Entity& para : world.mEntities)
            {
                // (one that walks its floor, or one that comes down a web when a switch is set, which
                // his coming on its screen does: one that is spawned is not there to be taken over)
                if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != entity.mHalf || (para.mInputs[0] != 0 && para.mInputs[1] == 0))
                {
                    continue;
                }
                s32 px = para.CentreX();
                s32 py = para.mY2;
                bool down = para.mInputs[0] == 0;
                for (const ParamiteAt& live : world.mParamites)
                {
                    if (live.mId == para.mId)
                    {
                        px = live.mX;
                        py = live.mY;
                        down = !live.Hidden();
                    }
                }
                s32 at = nav.NodeAt(px, py, para.mHalf, 30);
                if (!down)
                {
                    // (up its web still: the floor it comes down on)
                    at = -1;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        const NavNode& below = nav.Nodes()[n];
                        if (below.mHalf == para.mHalf && below.mY > py - 10 && std::abs(below.mX - px) <= NavGraph::GridStep(para.mHalf) && (at < 0 || below.mY < nav.Nodes()[at].mY))
                        {
                            at = static_cast<s32>(n);
                        }
                    }
                }
                if (at < 0)
                {
                    continue;
                }
                // (the screen it is on is the one he chants on: the ring may be on another, along its
                // floor. The Mudomo vaults' path 7: the ring a screen on from the two below the ledge.)
                const s32 cam = nav.CameraOf(px, nav.Nodes()[at].mY - 5);
                bool watched = false;
                for (const Entity& o : world.mEntities)
                {
                    watched = watched || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
                }
                if (watched)
                {
                    continue;
                }
                // (on the ring's floor, or on one with a web up to it)
                const bool level = nav.Nodes()[at].mLine == under.mLine && !WallBetween(nav, px, under.mX, under.mY, under.mHalf) && !GateBetween(nav, world, px, under.mX, under.mY, under.mHalf);
                // (or one it can be walked to by a longer way: webs down, hops, other screens. Those
                // are for the round of all its rings, below.)
                const bool routed = !level && !WebUp(nav, at, node, nullptr);
                if (routed && !ParamiteRoute(nav, world, at, node, nullptr))
                {
                    continue;
                }
                // (the chant takes the nearest on his screen, Abe::FindObjectToPossess: from a place
                // that this one is the nearest to. The Mudomo vault's path 9, two of them on ledges
                // either side of the door: from under the left one the right one's ring was never got)
                const auto nearest = [&](const NavNode& spot)
                {
                    const auto far = [&](s32 x, s32 y)
                    {
                        return (x - spot.mX) * (x - spot.mX) + (y - spot.mY) * (y - spot.mY);
                    };
                    const s32 own = far(px, py);
                    for (const Entity& o : world.mEntities)
                    {
                        if (o.mKind != EntityKind::eParamite || o.mGone || o.mId == para.mId || o.mHalf != para.mHalf)
                        {
                            continue;
                        }
                        s32 ox = o.CentreX();
                        s32 oy = o.mY2;
                        for (const ParamiteAt& live : world.mParamites)
                        {
                            if (live.mId == o.mId)
                            {
                                ox = live.mX;
                                oy = live.mY;
                            }
                        }
                        if (nav.CameraOf(ox, oy - 5) == cam && far(ox, oy) <= own)
                        {
                            return false;
                        }
                    }
                    return true;
                };
                std::set<s32> from;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& spot = nav.Nodes()[n];
                    // (AE, saving them: not from on a plate, the next cell of that region instead: the Mudomo vault's path 3,
                    // the plate at 2414,1259 drops rocks on the Paramite's floor 170 frames on, before the chant had it)
                    bool onPlate = false;
                    if (nav.Input().mIsAe && mSaves)
                    {
                        for (const Entity& plate : world.mEntities)
                        {
                            onPlate = onPlate || (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mHalf == spot.mHalf && plate.mSwitch > 1 && std::abs(plate.mY2 - spot.mY) <= 30 &&
                                                  spot.mX >= plate.mX1 - 5 && spot.mX <= plate.mX2 + 5);
                        }
                    }
                    if (onPlate || spot.mLow || spot.mHazard || spot.mHalf || nav.CameraOf(spot.mX, spot.mY - 5) != cam || (!under.mHalf && std::abs(spot.mY - nav.Nodes()[at].mY) * scale <= 45) || !nearest(spot) || !from.insert(d.mRegions[n]).second)
                    {
                        continue;
                    }
                    DomainStep pull;
                    pull.mKind = StepKind::eParamitePull;
                    pull.mEntity = entity.mId;
                    pull.mOther = para.mId;
                    pull.mEdge = static_cast<s32>(n);
                    // (not with the power to go unseen in hand: the chant would spend it)
                    std::vector<Goap::Fact> pullPre{regionFact(static_cast<s32>(n)), {key, 0}, {Key::kInvisNow, 0}};
                    // (more than one that it can be walked to, or one that is not on its own floor's
                    // way: all of them in one go, and it is left under the last. The walkthrough of the
                    // first Mudomo vault: "continue left, climb up to the Ghost Lock and pull the ring
                    // to lower the lift ... climb down the web at the end. Pull the ring above the
                    // platform on the right")
                    const std::vector<u32> tour = ParamiteTour(nav, world, at);
                    if ((tour.size() >= 2 || routed) && !tour.empty() && tour[0] == entity.mId)
                    {
                        std::vector<Goap::Fact> tourPre{regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}};
                        std::vector<Goap::Fact> tourGives;
                        std::string names;
                        for (u32 id : tour)
                        {
                            const Entity* r = world.Find(id);
                            tourPre.push_back({Key::Switch(r->mSwitch), 0});
                            tourGives.push_back({Key::Switch(r->mSwitch), 1});
                            names += (names.empty() ? "PullRing#" : ", PullRing#") + std::to_string(id);
                        }
                        DomainStep all = pull;
                        all.mKind = StepKind::eParamiteTour;
                        add("Have Paramite#" + std::to_string(para.mId) + " pull " + names + " from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), tourPre, tourGives, 500 + 100 * static_cast<s32>(tour.size()), all);
                        continue;
                    }
                    if (routed)
                    {
                        continue;
                    }
                    add("Have Paramite#" + std::to_string(para.mId) + " pull " + name + " from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), pullPre, gives, 700, pull);
                }
            }
        }
    }
    if (entity.mOp == 1 || entity.mOp == 2)
    {
        std::vector<Goap::Fact> offPre{regionFact(node), {key, 1}};
        if (freesOff)
        {
            offPre.push_back({Key::kInvisNow, 1});
        }
        add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " off", offPre, {{key, 0}}, 150, step);
        const s32 alt = entity.mKind == EntityKind::eLever && node >= 0 ? UseNode(nav, entity, nullptr, 1) : -1;
        if (alt >= 0 && alt != node && d.mRegions[alt] != d.mRegions[node])
        {
            offPre[0] = regionFact(alt);
            DomainStep other = step;
            other.mOther = 1;
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " off from its other side", offPre, {{key, 0}}, 250, other);
        }
    }
}

void Domain::Builder::ScrabThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (entity.mGone || world.mScrabsKilled.count(entity.mId) != 0)
    {
        d.mStart.Set(Key::Mud(entity.mId), 2);
        return;
    }
    if (world.mScrabParked.count(entity.mId) != 0)
    {
        return;
    }
    // A floor of Scrabs with gates that foot switches open, and one that a foot switch shuts again:
    // from a ledge over it one Scrab is taken over, made to kill the rest and the Fleeches down
    // there, and walked in behind the gate that shuts
    const s32 under = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 30);
    if (under < 0)
    {
        return;
    }
    const s32 line = nav.Nodes()[under].mLine;
    bool trap = false;
    for (const Entity& f : world.mEntities)
    {
        const s32 at = f.mKind == EntityKind::eFootSwitch && f.mOp == 1 ? nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30) : -1;
        trap = trap || (at >= 0 && nav.Nodes()[at].mLine == line);
    }
    if (!trap)
    {
        return;
    }
    std::vector<Goap::Fact> gives;
    for (const Entity& other : world.mEntities)
    {
        const s32 at = other.mKind == EntityKind::eScrab || other.mKind == EntityKind::eFleech || other.mKind == EntityKind::eFootSwitch ? nav.NodeAt(other.CentreX(), other.mY2, other.mHalf, 30) : -1;
        if (at < 0 || nav.Nodes()[at].mLine != line)
        {
            continue;
        }
        if (other.mKind == EntityKind::eFootSwitch)
        {
            // (the gates that are only ever opened; the trap's ends shut)
            bool shutAgain = false;
            for (const Entity& off : world.mEntities)
            {
                shutAgain = shutAgain || (off.mKind == EntityKind::eFootSwitch && off.mSwitch == other.mSwitch && off.mOp == 1);
            }
            if (other.mOp == 0 && !shutAgain)
            {
                gives.push_back({Key::Switch(other.mSwitch), 1});
            }
        }
        else
        {
            gives.push_back({Key::Mud(other.mId), 2});
        }
    }
    // It has to be one that can get out to the rest: every shut gate between it and another of them
    // with the foot switch that opens it on this Scrab's side
    bool getsOut = true;
    for (const Entity& other : world.mEntities)
    {
        const s32 at = (other.mKind == EntityKind::eScrab || other.mKind == EntityKind::eFleech) && other.mId != entity.mId ? nav.NodeAt(other.CentreX(), other.mY2, other.mHalf, 30) : -1;
        if (at < 0 || nav.Nodes()[at].mLine != line)
        {
            continue;
        }
        for (const NavFeature& gate : nav.Input().mFeatures)
        {
            const s32 gx = (gate.mX1 + gate.mX2) / 2;
            if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || std::abs(gate.mY2 - entity.mY2) > 30 || gx <= std::min(entity.CentreX(), other.CentreX()) || gx >= std::max(entity.CentreX(), other.CentreX()) || world.Switch(gate.mSwitch) == (gate.mStartClosed ? 1 : 0))
            {
                continue;
            }
            bool opens = false;
            for (const Entity& sw : world.mEntities)
            {
                opens = opens || (sw.mKind == EntityKind::eFootSwitch && sw.mSwitch == gate.mSwitch && sw.mOp == (gate.mStartClosed ? 0 : 1) && (sw.CentreX() < gx) == (entity.CentreX() < gx));
            }
            getsOut = getsOut && opens;
        }
    }
    if (!getsOut)
    {
        return;
    }
    std::set<s32> from;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& spot = nav.Nodes()[n];
        if (spot.mHalf == entity.mHalf && spot.mY < entity.mY2 - 60 && spot.mY > entity.mY2 - 200 && nav.CameraOf(spot.mX, spot.mY - 5) == nav.CameraOf(entity.CentreX(), entity.mY2 - 5) && from.insert(d.mRegions[n]).second)
        {
            step.mKind = StepKind::eScrabRampage;
            step.mEdge = static_cast<s32>(n);
            add("Clear the floor with " + name + " from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), {regionFact(static_cast<s32>(n))}, gives, 2000, step);
        }
    }
}

void Domain::Builder::FleechThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (entity.mGone || world.mFleechKilled.count(entity.mId) != 0)
    {
        d.mStart.Set(Key::Mud(entity.mId), 2);
        return;
    }
    // A Scrab on the floor under it, a gate between the two, and that gate's lever on a ledge the
    // Scrab can't get to: from there the Scrab is taken over and made to kill it
    s32 floorY = 0;
    // (it hangs from the underside of a ledge: the floor is the one under that)
    if (nav.FloorBelow(entity.CentreX(), entity.mY1 + 20, entity.mHalf, &floorY) < 0)
    {
        return;
    }
    for (const Entity& scrab : world.mEntities)
    {
        // (the one on that floor a screen or so off, not one that happens to be at the same height elsewhere)
        if (scrab.mKind != EntityKind::eScrab || scrab.mGone || scrab.mHalf != entity.mHalf || std::abs(scrab.mY2 - floorY) > 30 || std::abs(scrab.CentreX() - entity.CentreX()) > 500)
        {
            continue;
        }
        for (const NavFeature& gate : nav.Input().mFeatures)
        {
            const s32 gateX = (gate.mX1 + gate.mX2) / 2;
            if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mHalf != entity.mHalf || std::abs(gate.mY2 - floorY) > 30 || gateX < std::min(scrab.CentreX(), entity.CentreX()) || gateX > std::max(scrab.CentreX(), entity.CentreX()))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                const s32 at = lever.mKind == EntityKind::eLever && lever.mSwitch == gate.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                if (at >= 0 && nav.Nodes()[at].mY < floorY - 60)
                {
                    step.mKind = StepKind::eScrabKill;
                    step.mOther = scrab.mId;
                    step.mEdge = static_cast<s32>(lever.mId);
                    add("Have Scrab#" + std::to_string(scrab.mId) + " kill " + name + " from Lever#" + std::to_string(lever.mId), {regionFact(at)}, {{Key::Mud(entity.mId), 2}}, 900, step);
                }
            }
        }
    }
}

void Domain::Builder::SwitchLogicThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
    // Done already: nothing to plan, and the Mudokons it took are free again
    if (world.Switch(entity.mSwitch) == (entity.mOp == 1 ? 0 : 1))
    {
        // (a tasks door's "all on" is no switch of the game's: it is not among the ones read)
        if (entity.mSwitch >= 256)
        {
            d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        }
        return;
    }
    // (one that only follows another switch is set with it: see add)
    if (entity.mHoldOnly)
    {
        return;
    }
    // AE, with Mudokons to save: wheels on a floor he can't get to, worked from the floor under it (PlanFromBelow).
    // He goes between the lever that drops them, the cells over them on their screen and that floor: one region.
    if (mSaves && nav.Input().mIsAe)
    {
        Team below;
        std::vector<Goap::Fact> belowPre;
        if (PlanFromBelow(nav, world, entity, mAbeNode, below, belowPre))
        {
            const Entity* lever = below.mLever ? world.Find(below.mLever) : nullptr;
            const s32 leverNode = lever ? UseNode(nav, *lever, nullptr) : -1;
            if (!lever || (leverNode >= 0 && d.mRegions[leverNode] == d.mRegions[below.mLead]))
            {
                s32 drops = 0;
                for (u32 id : below.mMuds)
                {
                    const Entity* mud = world.Find(id);
                    s32 mx = 0;
                    s32 my = 0;
                    if (mud)
                    {
                        MudAt(*mud, mx, my);
                    }
                    drops += mud && below.mDrop >= 0 && nav.NodeAt(mx, my, mud->mHalf, 30) >= 0 && nav.Nodes()[nav.NodeAt(mx, my, mud->mHalf, 30)].mLine != nav.Nodes()[nav.Edges()[below.mDrop].mTo].mLine ? 1 : 0;
                }
                belowPre.insert(belowPre.begin(), regionFact(below.mLead));
                step.mKind = StepKind::eTogether;
                add("Work together " + name + " sw" + std::to_string(entity.mSwitch) + " from " + std::to_string(nav.Nodes()[below.mLead].mX) + "," + std::to_string(nav.Nodes()[below.mLead].mY) + " under their floor, " +
                        std::to_string(drops) + " of them dropped onto it first",
                    belowPre, {{Key::Switch(entity.mSwitch), entity.mOp == 1 ? 0 : 1}}, 1500 + 800 * drops, step);
                return;
            }
        }
    }
    Team team;
    std::vector<Goap::Fact> teamPre;
    if (PlanTogether(nav, world, entity, team, teamPre))
    {
        const Entity* wheel = world.Find(team.mAbeWheel);
        teamPre.insert(teamPre.begin(), regionFact(UseNode(nav, *wheel, nullptr)));
        // (one of the team that works a lever in anger is sorried first: it follows no one as it is, and the
        // switch of its lever, which the wheels may want one way, is turned over and over until then. Zulag 5's
        // Mudokon at lever 139 on the ledge over the Sloggies' pit: "Bring the Mudokon here to the wheels".)
        for (u32 id : team.mMuds)
        {
            const Entity* mud = world.Find(id);
            const Goap::Fact calm{Key::Calm(id), 1};
            if (mud && AngryWorker(*mud) && std::find(teamPre.begin(), teamPre.end(), calm) == teamPre.end())
            {
                teamPre.push_back(calm);
            }
        }
        // Drills along the floor the Mudokons are brought by, that a lever stops or slows: that first. A
        // Mudokon is not timed under a drill as he is. (The brewery's third Zulag: "pulling the levers
        // to stop most of the drills ... The drills move slow enough now that you can lead the whole
        // group past them". Led back as they ran, the first one was drilled.)
        {
            s32 x1 = wheel->CentreX();
            s32 x2 = wheel->CentreX();
            for (u32 id : team.mMuds)
            {
                if (const Entity* mud = world.Find(id))
                {
                    x1 = std::min(x1, mud->mLive ? mud->mLiveX : mud->CentreX());
                    x2 = std::max(x2, mud->mLive ? mud->mLiveX : mud->CentreX());
                }
            }
            for (const Entity& drill : world.mEntities)
            {
                if (drill.mKind != EntityKind::eDrill || drill.mGone || drill.mInputs[0] != 1 || drill.mSwitch <= 1 || drill.mHalf != wheel->mHalf || std::abs(drill.mY2 - wheel->mY2) > 40 ||
                    drill.CentreX() < x1 || drill.CentreX() > x2)
                {
                    continue;
                }
                bool lever = false;
                for (const Entity& l : world.mEntities)
                {
                    lever = lever || (l.mKind == EntityKind::eLever && l.mSwitch == drill.mSwitch);
                }
                const Goap::Fact stopped{Key::Switch(drill.mSwitch), drill.mInputs[1] ? 1 : 0};
                if (lever && std::find(teamPre.begin(), teamPre.end(), stopped) == teamPre.end())
                {
                    teamPre.push_back(stopped);
                }
            }
            // And the ones by them that come down each time a lever is pulled, with a Mudokon at that
            // lever pulling it in anger: sorry to him first ("hop across and say Sorry to each of the top
            // Mudokons": the Mudokons of that Zulag sit between two pairs of such drills, and Abe was
            // drilled talking to them).
            for (const Entity& drill : world.mEntities)
            {
                if (drill.mKind != EntityKind::eDrill || drill.mGone || drill.mInputs[0] != 2 || drill.mSwitch <= 1 || drill.mHalf != wheel->mHalf || std::abs(drill.mY2 - wheel->mY2) > 40 ||
                    drill.CentreX() < x1 - 100 || drill.CentreX() > x2 + 100)
                {
                    continue;
                }
                for (const Entity& l : world.mEntities)
                {
                    if (l.mKind != EntityKind::eLever || l.mSwitch != drill.mSwitch)
                    {
                        continue;
                    }
                    for (const Entity& mud : world.mEntities)
                    {
                        const Goap::Fact calm{Key::Calm(mud.mId), 1};
                        if (AngryWorker(mud) && mud.CentreX() >= l.mX1 - 30 && mud.CentreX() <= l.mX2 + 30 && std::abs(mud.mY2 - l.mY2) < 30 && std::find(teamPre.begin(), teamPre.end(), calm) == teamPre.end())
                        {
                            teamPre.push_back(calm);
                        }
                    }
                }
            }
        }
        step.mKind = StepKind::eTogether;
        add("Work together " + name + " sw" + std::to_string(entity.mSwitch), teamPre, {{Key::Switch(entity.mSwitch), entity.mOp == 1 ? 0 : 1}}, 600, step);
        return;
    }
    // Several wheels that only count while they turn have to be turned at once: without Mudokons for
    // them there's nothing to do. (Ones that stay on are turned one after the other.)
    s32 wheelInputs = 0;
    for (s32 input : entity.mInputs)
    {
        for (const Entity& w : world.mEntities)
        {
            wheelInputs += input > 1 && w.mKind == EntityKind::eWorkWheel && w.mSwitch == input && w.mHoldOnly ? 1 : 0;
        }
    }
    if (wheelInputs >= 2)
    {
        return;
    }
    // (AE save_all: nor wheels whose logic wants them all on within a short while, a multi switch controller that sets its
    // inputs off again once that is past (MultiSwitchController::WaitingForAllOn): he can't turn two of them in time on his
    // own. Necrum's path 3, five wheels within 60 frames: with its sick Mudokons left out, he went round them one by one
    // and back to the first for 30,000 frames.)
    s32 wheelsOn = 0;
    const bool inTime = mSaves && nav.Input().mIsAe && entity.mSwitch < 256 && entity.mState > 0 && entity.mState <= kLeversTogether;
    for (s32 input : entity.mInputs)
    {
        for (const Entity& w : inTime ? world.mEntities : NoneOf<Entity>())
        {
            wheelsOn += input > 1 && w.mKind == EntityKind::eWorkWheel && w.mSwitch == input ? 1 : 0;
        }
    }
    if (wheelsOn >= 2)
    {
        return;
    }
    std::vector<Goap::Fact> pre;
    for (s32 input : entity.mInputs)
    {
        // 0 is no switch and 1 is the one that is always on
        if (input > 1)
        {
            const Goap::Fact fact{Key::Switch(input), 1};
            bool have = false;
            for (const Goap::Fact& p : pre)
            {
                have = have || p == fact;
            }
            if (!have)
            {
                pre.push_back(fact);
            }
        }
    }
    step.mKind = StepKind::eLogic;
    {
        std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), entity.mOp == 1 ? 0 : 1}};
        // (a tasks door with its hubs all on sets its own switch too: the Barracks' path 14, whose
        // door's 218 is what the hub's door to the war room wants of it)
        // (only where every hub is a lever's: with that switch in the plan the block is planned as
        // one thing, and the blocks whose hubs are wheels and locks were got through one switch at
        // a time, in an order the one plan does not keep. The Barracks' path 7 so planned went to
        // take its flying Slig over from 1287,620 first, and died there. To be mended there.)
        bool levers = true;
        for (s32 input : entity.mInputs)
        {
            bool lever = input <= 1;
            for (const Entity& l : world.mEntities)
            {
                lever = lever || (l.mKind == EntityKind::eLever && l.mSwitch == input);
            }
            levers = levers && lever;
        }
        if (levers && entity.mSwitch >= 256 && entity.mState > 1 && entity.mState < 256)
        {
            gives.push_back({Key::Switch(entity.mState), 1});
        }
        add(name + " sw" + std::to_string(entity.mSwitch), pre, gives, 1, step);
    }
}

void Domain::Builder::MineCarThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    Domain& d = mD;
    // From where it stands to either end of each of its floors that has a floor to get out on: which
    // of them it can get to is found by driving
    const s32 carX = entity.mLive ? entity.mLiveX : entity.CentreX();
    const s32 carY = entity.mLive ? entity.mLiveY : entity.mY2;
    const s32 node = nav.NodeAt(carX, carY, entity.mHalf, 30);
    if (node < 0)
    {
        return;
    }
    const s32 cell = NavGraph::GridStep(entity.mHalf);
    // The slam doors and the like across its floors have to be open
    std::vector<Goap::Fact> open = {regionFact(node)};
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eBarrier || f.mHalf != entity.mHalf || f.mSwitch <= 1)
        {
            continue;
        }
        for (const NavLine& line : nav.Input().mLines)
        {
            if (line.mType == kMineCarFloor && line.mY1 >= f.mY1 && line.mY1 <= f.mY2 && f.mX2 >= std::min(line.mX1, line.mX2) && f.mX1 <= std::max(line.mX1, line.mX2))
            {
                open.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                break;
            }
        }
    }
    // (AE, saving them: the UXBs on its floor that it is driven over on the way along that floor are blown up by it, as good
    // as turned off. The Mines' path 5: the three of 3237..3287 by the portal of 3312, "use the car to blow up the three
    // UXBs on the right by the bird portal". Without it they were turned off on foot, and he died at them a dozen times.
    // (RideCarTask stops short of one with a blind Mudokon past it and turns that one off on foot.))
    const auto ridden = [&](s32 from, s32 dest)
    {
        std::vector<Goap::Fact> gives{regionFact(dest)};
        const NavNode& a = nav.Nodes()[from];
        const NavNode& b = nav.Nodes()[dest];
        if (!mSaves || !nav.Input().mIsAe || a.mLine != b.mLine)
        {
            return gives;
        }
        for (const Entity& uxb : mWorld.mEntities)
        {
            const s32 ux = uxb.CentreX();
            if (uxb.mKind == EntityKind::eUxb && !uxb.mGone && uxb.mHalf == entity.mHalf && uxb.mSwitch > 1 && std::abs(uxb.mY2 - a.mY) <= 12 && ux > std::min(a.mX, b.mX) &&
                ux < std::max(a.mX, b.mX) + cell / 2 && (ux - a.mX) * (b.mX - a.mX) > 0)
            {
                gives.push_back({Key::Switch(uxb.mSwitch), 1});
            }
        }
        return gives;
    };
    // (AE, saving them: not from where it stands towards a blind Mudokon just behind it, a few cells off on its floor: one led
    // behind the car to be out of its way. The car stops for him at once and he is to be led past it, back the way he was
    // led from, which the UXBs there shut. The Mines' path 5: #9000 led back to 2212 from the car of 2287, then "Ride to
    // 1412,720" planned to go round to the portal of 3312 another way, failed ten times over 30,000 frames.)
    const auto towardLed = [&](s32 dest)
    {
        const NavNode& at = nav.Nodes()[node];
        const s32 dir = nav.Nodes()[dest].mX > at.mX ? 1 : -1;
        for (const Entity& mud : mSaves && nav.Input().mIsAe ? mWorld.mEntities : NoneOf<Entity>())
        {
            s32 mx = 0;
            s32 my = 0;
            MudAt(mud, mx, my);
            if (mud.mKind == EntityKind::eMudokon && mud.mBlind && !mud.mGone && mud.mHalf == entity.mHalf && !d.mStart.Has({Key::Mud(mud.mId), 1}) && std::abs(my - at.mY) <= 25 &&
                (mx - at.mX) * dir > 0 && std::abs(mx - at.mX) <= 4 * cell)
            {
                return true;
            }
        }
        return false;
    };
    std::set<s32> to;
    std::vector<s32> ends;
    for (const NavLine& line : nav.Input().mLines)
    {
        if (line.mType != kMineCarFloor)
        {
            continue;
        }
        for (s32 end = 0; end < 2; end++)
        {
            const s32 x = end == 0 ? std::min(line.mX1, line.mX2) + cell / 2 : std::max(line.mX1, line.mX2) - cell / 2;
            const s32 dest = nav.NodeAt(x, line.mY1 + (entity.mHalf ? 10 : 20), entity.mHalf, 12);
            if (dest < 0 || nav.Nodes()[dest].mHazard || d.mRegions[dest] == d.mRegions[node] || !to.insert(d.mRegions[dest]).second)
            {
                continue;
            }
            ends.push_back(dest);
            if (towardLed(dest))
            {
                continue;
            }
            step.mKind = StepKind::eRide;
            step.mEdge = dest;
            add("Ride " + name + " to " + std::to_string(nav.Nodes()[dest].mX) + "," + std::to_string(nav.Nodes()[dest].mY), open, ridden(node, dest), 600 + (std::abs(nav.Nodes()[dest].mX - carX) + std::abs(nav.Nodes()[dest].mY - carY)) / 6, step);
        }
    }
    // With Mudokons to save: to the stretches of its floors between their ends too, walled off for him on foot, that it comes
    // down into and is got out of (RideCarTask stops it short of the blind Mudokons there): to the cell of each that is
    // furthest from it, so it is driven through the stretch. The Mines' path 5: the floor of 1912..3337 between the walls of
    // 1900 and 3350, with #9000, #10005 and #10006, and their portal at 3312 past three UXBs ("use the car to blow up the
    // three UXBs on the right by the bird portal. Bring all 3 blind Mudokons to the bird portal and chant"): with the ends
    // alone they could never be had.
    std::map<s32, s32> stretch;
    for (const NavLine& line : mSaves ? nav.Input().mLines : NoneOf<NavLine>())
    {
        if (line.mType != kMineCarFloor)
        {
            continue;
        }
        const s32 lx1 = std::min(line.mX1, line.mX2);
        const s32 lx2 = std::max(line.mX1, line.mX2);
        const s32 floorY = line.mY1 + (entity.mHalf ? 10 : 20);
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            const s32 region = d.mRegions[n];
            if (c.mHalf != entity.mHalf || c.mHazard || c.mLow || std::abs(c.mY - floorY) > 12 || c.mX < lx1 || c.mX > lx2 || region < 0 || region == d.mRegions[node] || to.count(region) != 0)
            {
                continue;
            }
            // (AE: where it can stand: its middle no nearer a wall of its track across that floor than 13. Driven at the wall
            // it goes up it, from 13 short of it (measured: the wall of 1375, gone up at 1362). The Mines' path 5, the stretch
            // of 3312..3337 by the portal, with the wall of 3325: ridden "to 3337,720", it went up the wall and away.)
            bool byWall = false;
            for (const NavLine& wall : nav.Input().mIsAe ? nav.Input().mLines : NoneOf<NavLine>())
            {
                byWall = byWall || (wall.mType == (entity.mHalf ? kMineCarFloor + 4 : kMineCarFloor + 1) && wall.mX1 == wall.mX2 && std::abs(c.mX - wall.mX1) < 13 &&
                                    floorY - 20 >= std::min(wall.mY1, wall.mY2) && floorY - 20 <= std::max(wall.mY1, wall.mY2));
            }
            if (byWall)
            {
                continue;
            }
            const auto it = stretch.find(region);
            if (it == stretch.end() || std::abs(c.mX - carX) > std::abs(nav.Nodes()[it->second].mX - carX))
            {
                stretch[region] = static_cast<s32>(n);
            }
        }
    }
    for (const auto& [region, dest] : stretch)
    {
        if (towardLed(dest))
        {
            continue;
        }
        step.mKind = StepKind::eRide;
        step.mEdge = dest;
        add("Ride " + name + " to " + std::to_string(nav.Nodes()[dest].mX) + "," + std::to_string(nav.Nodes()[dest].mY), open, ridden(node, dest), 600 + (std::abs(nav.Nodes()[dest].mX - carX) + std::abs(nav.Nodes()[dest].mY - carY)) / 6, step);
    }
    // (and on from such a stretch, where the car was left: one he gets into on foot only off the car's floors is all the
    // car's, as he can't be there without it. The rides above are from where it is now alone, so with a Mudokon saved in
    // the stretch the way on was never seen: the path 5 portal of 3312, after which the car goes on up to 3937,200. The
    // domain made once he is there has the car where it is.)
    const auto onCarFloor = [&nav, &entity](const NavNode& c)
    {
        for (const NavLine& line : nav.Input().mLines)
        {
            if (line.mType == kMineCarFloor && c.mHalf == entity.mHalf && std::abs(c.mY - (line.mY1 + (entity.mHalf ? 10 : 20))) <= 12 && c.mX >= std::min(line.mX1, line.mX2) && c.mX <= std::max(line.mX1, line.mX2))
            {
                return true;
            }
        }
        return false;
    };
    // (AE: not counting a way in from a region that has no way into it: the Mines' path 5, the floor of 1437..2012,460 under
    // the ceiling the car hangs from, whose only way in on foot is the fall from the ledge of 1412,360, which nothing leads
    // to. With it counted the car was never ridden on from there, and the three blind Mudokons on it were "the way out needs
    // it as it is". The walkthrough: "Press square to drop down and crush the Slig ... lead the Mudokons to the right to
    // chant them free. Get back in the mine car and turn down the corner".)
    std::set<s32> enterable;
    for (const NavEdge& e : nav.Input().mIsAe ? mEdges : NoneOf<NavEdge>())
    {
        if (d.mRegions[e.mTo] != d.mRegions[e.mFrom])
        {
            enterable.insert(d.mRegions[e.mTo]);
        }
    }
    for (const auto& [region, from] : stretch)
    {
        bool carOnly = true;
        for (const NavEdge& e : mEdges)
        {
            const bool noWayIn = nav.Input().mIsAe && d.mRegions[e.mFrom] != d.mRegions[node] && enterable.count(d.mRegions[e.mFrom]) == 0;
            carOnly = carOnly && !(d.mRegions[e.mTo] == region && d.mRegions[e.mFrom] != region && !onCarFloor(nav.Nodes()[e.mFrom]) && !noWayIn);
        }
        std::vector<s32> onTo = ends;
        for (const auto& [other, dest] : stretch)
        {
            onTo.push_back(dest);
        }
        for (const s32 dest : carOnly ? onTo : std::vector<s32>())
        {
            if (d.mRegions[dest] == region)
            {
                continue;
            }
            std::vector<Goap::Fact> pre = open;
            pre[0] = regionFact(from);
            step.mKind = StepKind::eRide;
            step.mEdge = dest;
            add("Ride " + name + " on from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY) + " to " + std::to_string(nav.Nodes()[dest].mX) + "," + std::to_string(nav.Nodes()[dest].mY), pre, ridden(from, dest),
                600 + (std::abs(nav.Nodes()[dest].mX - nav.Nodes()[from].mX) + std::abs(nav.Nodes()[dest].mY - nav.Nodes()[from].mY)) / 6, step);
        }
    }
}

void Domain::Builder::RockSackThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    s32 node = UseNode(nav, entity, nullptr);
    bool sleeper = false;
    // (AO: not by a Slig asleep on its floor, which the grenade coming out wakes, and it shoots him as he takes it: Zulag
    // 3's Door #3, path 7, the boom machine of 1404 and the Slig asleep at 1453. Grenades from another path for that one.)
    for (const Entity& slig : !nav.Input().mIsAe && node >= 0 ? mWorld.mEntities : NoneOf<Entity>())
    {
        const NavNode& at = nav.Nodes()[node];
        // (where it lies now, or a cell more off its TLV's middle while its screen isn't loaded: Paramonia's path 1, the
        // sack of 2351 and the Slig asleep at 2513 of the TLV 2524..2548, which hears to 6 cells, woke as he came down
        // from the jump into it at 2363 and shot him)
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState == 1 && slig.mSwitch <= 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 &&
            std::abs(sx - at.mX) <= 150 + (slig.mLive ? 0 : NavGraph::GridStep(at.mHalf)) && !mD.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            node = -1;
            sleeper = true;
            break;
        }
    }
    // (AO: one that hangs out past the end of a floor, over a drop: hopped into off that end, a rock comes out and falls to
    // the floor below, where it is picked up (PickUps). The Stock Yards' way back, path 4's sack of 3540,317 past the end of
    // 3312..3487: "enter the lower level and when it's safe, jump into the sack to free a rock". Measured: the hop
    // 3487,317->3587,680 goes through it, and the rock lies at 3562,680 by where he lands. The rock picked up is worth the
    // sack's rock_amount, and the sack gives again whenever he has none (AO RockSack::VUpdate).)
    // (nor that, by the Slig asleep that kept him from it on foot: the rock comes down by it, and its fall and his walk
    // to it wake it. Paramonia's path 1, the hop off 2413,705 through the sack of 2351: the rock at 2387, 126 from the
    // Slig asleep at 2513, and shot as he went for it.)
    if (node < 0 && !sleeper && !nav.Input().mIsAe && entity.mInputs[1] != 1 && entity.mInputs[1] != 2 && entity.mInputs[1] != 3)
    {
        const s32 sx = entity.CentreX();
        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& a = nav.Nodes()[e.mFrom];
            const NavNode& b = nav.Nodes()[e.mTo];
            if ((e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump) || a.mHalf != entity.mHalf || a.mRide || b.mY < a.mY || std::abs(entity.mY1 - a.mY) > 30 ||
                (sx - a.mX) * (b.mX - sx) <= 0 || std::abs(sx - a.mX) > 100 / (a.mHalf ? 2 : 1))
            {
                continue;
            }
            step.mKind = StepKind::eRocks;
            step.mEdge = i;
            step.mOther = 1;
            // (not while a rock is out of his hands: it keeps the sack from giving (World::mThrowablesOut). The Stock Yards'
            // way back, path 4: with the sack's rock lying below, he hopped into it again and again for nothing.)
            if (mWorld.mThrowablesOut == 0)
            {
                add("Get rocks from " + name + " on the " + nav.EdgeName(e) + " " + std::to_string(a.mX) + "," + std::to_string(a.mY) + "->" + std::to_string(b.mX) + "," + std::to_string(b.mY),
                    {regionFact(e.mFrom), {Key::kRocks, 0}}, {regionFact(e.mTo), {Key::kRocks, entity.mInputs[0] > 0 ? entity.mInputs[0] : 1}}, 300 + e.mCost, step);
            }
            // (and a rock in hand thrown down off that end first, for the sack to give again: it gives only to one who has
            // none. The rock lies on the floor below by the sack's, and is picked up with it. The Stock Yards' way back, path
            // 4: one of the sack's two gone on the flying mines, the one left kept it from giving the two path 3 wants;
            // spent on a mine instead, the throw missed or killed him.)
            DomainStep away = step;
            away.mOther = 2;
            add("Throw a rock down off " + std::to_string(a.mX) + "," + std::to_string(a.mY) + " for " + name, {regionFact(e.mFrom)}, {}, 150, away);
            mD.mActions.back().mSpend = {Key::kRocks, 1};
            return;
        }
    }
    // (AO: nor a sack of rocks while a rock is out of his hands, World::mThrowablesOut. Meat out is gone once eaten or after
    // a while lying: GetRocksTask waits for it)
    if (node >= 0 && (nav.Input().mIsAe || entity.mInputs[1] == 1 || entity.mInputs[1] == 2 || entity.mInputs[1] == 3 || mWorld.mThrowablesOut == 0))
    {
        step.mKind = StepKind::eRocks;
        // (a sack gives nothing to Abe while he has some)
        const u32 what = entity.mInputs[1] == 1 ? Key::kMeat : Key::kRocks;
        add(std::string(entity.mInputs[1] == 1 ? "Get meat from " : entity.mInputs[1] == 2 ? "Get a grenade from " : entity.mInputs[1] == 3 ? "Get bones from " : "Get rocks from ") + name, {regionFact(node), {what, 0}}, {{what, entity.mInputs[0] > 0 ? entity.mInputs[0] : 5}}, 300, step);
    }
}

void Domain::Builder::PantsLockerThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const World& world = mWorld;
    Domain& d = mD;
    // (the floor by it is clear as things are)
    if (world.Switch(entity.mSwitch))
    {
        d.mStart.Set(Key::Switch(entity.mSwitch), 1);
    }
}

// AE, saving them: a Greeter on a UXB's floor, kept from it by a slam door. The UXB is armed from the cell beside it away
// from the Greeter while the door keeps it off; then, with the door open, he hangs from the ledge over the UXB till the
// beam is on him and pulls up, and it comes after him onto the bomb. Necrum's path 5, secret 12: "activate the UXB, back
// up and run-jump over it to grab the ledge above ... jump to end up hanging over the active UXB again. Wait until the
// Greeter's beam is on you and pull up, prompting the Greeter to chase you and blow himself up."
void Domain::Builder::GreeterUxb(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (!mSaves || !nav.Input().mIsAe || entity.mSwitch <= 1)
    {
        return;
    }
    const s32 at = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 12);
    if (at < 0)
    {
        return;
    }
    const NavNode& on = nav.Nodes()[at];
    for (const Entity& greeter : world.mEntities)
    {
        if (greeter.mKind != EntityKind::eGreeter || greeter.mGone || greeter.mHalf != entity.mHalf || std::abs(greeter.mY2 - entity.mY2) > 30 || std::abs(greeter.CentreX() - entity.CentreX()) > 300)
        {
            continue;
        }
        // (the slam doors between them on that floor: shut to arm it, open for the lure)
        std::vector<s32> doors;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && f.mSwitch > 1 && f.mHalf == entity.mHalf && f.mY1 <= on.mY && f.mY2 >= on.mY - 40 &&
                f.mX2 >= std::min(greeter.CentreX(), entity.CentreX()) && f.mX1 <= std::max(greeter.CentreX(), entity.CentreX()))
            {
                doors.push_back(static_cast<s32>(&f - nav.Input().mFeatures.data()));
            }
        }
        if (doors.empty())
        {
            continue;
        }
        const s32 away = entity.CentreX() > greeter.CentreX() ? 1 : -1;
        const s32 stand = nav.NodeAt(on.mX + away * NavGraph::GridStep(entity.mHalf), on.mY, entity.mHalf, 12);
        if (entity.mGone && stand >= 0 && stand != at && nav.Nodes()[stand].mLine == on.mLine && !nav.Nodes()[stand].mHazard && !nav.Nodes()[stand].mLow)
        {
            std::vector<Goap::Fact> pre{regionFact(stand), {Key::Mud(greeter.mId), 0}, {Key::Switch(entity.mSwitch), 1}};
            for (s32 k : doors)
            {
                const NavFeature& f = nav.Input().mFeatures[k];
                pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 0 : 1});
            }
            DomainStep arm = step;
            arm.mKind = StepKind::eDisarm;
            arm.mEdge = stand;
            arm.mOther = 2;
            add("Arm " + name + " for Greeter#" + std::to_string(greeter.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), pre, {{Key::Switch(entity.mSwitch), 0}}, 300, arm);
        }
        // The ledge over it: a hoist down onto its cell
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mKind != EdgeKind::eHoistDown || e.mTo != at)
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(e.mFrom), {Key::Mud(greeter.mId), 0}, {Key::Switch(entity.mSwitch), 0}};
            for (s32 k : doors)
            {
                const NavFeature& f = nav.Input().mFeatures[k];
                pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
            }
            DomainStep lure = step;
            lure.mKind = StepKind::eGreeterLure;
            lure.mEdge = e.mFrom;
            lure.mOther = greeter.mId;
            add("Lure Greeter#" + std::to_string(greeter.mId) + " onto " + name + " from the hang at " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY), pre,
                {{Key::Mud(greeter.mId), 2}, {Key::Switch(entity.mSwitch), 1}}, 600, lure);
            break;
        }
    }
}

void Domain::Builder::UxbThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    GreeterUxb(entity, name, step);
    if (entity.mGone)
    {
        d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        // One that is off, lying in the beat of a Slig awake on its floor: slapped on, the Slig walks into it. From a
        // cell beside it, and off that floor before the Slig comes by. (Scrabania's path 1: "sneak to the left and arm
        // the bomb then roll to the right off the ledge. The Slig will eventually trip the bomb".)
        // (gone is off, as its TLV or the live one has it; one blown up is no more there, which the arming finds)
        const s32 at = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 12);
        for (const Entity& slig : at >= 0 ? world.mEntities : NoneOf<Entity>())
        {
            if (ArmableFor(nav, world, slig) != &entity || d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            for (s32 side = -1; side <= 1; side += 2)
            {
                const s32 stand = nav.NodeAt(nav.Nodes()[at].mX + side * NavGraph::GridStep(entity.mHalf), nav.Nodes()[at].mY, entity.mHalf, 12);
                if (stand < 0 || stand == at || nav.Nodes()[stand].mLow || nav.Nodes()[stand].mHazard || nav.Nodes()[stand].mLine != nav.Nodes()[at].mLine)
                {
                    continue;
                }
                // (on the side of it the floor goes off to another on, away from the bomb: off he goes that way as the
                // Slig comes back. Not between it and the end of a floor with no way off: back over the bomb is in the
                // Slig's face. Scrabania's path 1, the floor at 697 walled at 3351: "arm the bomb then roll to the
                // right off the ledge".)
                bool off = false;
                for (s32 cur = stand, guard = 0; cur >= 0 && !off && guard < 64; guard++)
                {
                    s32 next = -1;
                    const NavNode& c = nav.Nodes()[cur];
                    for (s32 k = c.mFirstEdge; k < c.mFirstEdge + c.mEdgeCount; k++)
                    {
                        const NavEdge& w = nav.Edges()[k];
                        const NavNode& to = nav.Nodes()[w.mTo];
                        if (to.mRide || (to.mX - c.mX) * side <= 0)
                        {
                            continue;
                        }
                        if (to.mLine == c.mLine && w.mKind == EdgeKind::eWalk)
                        {
                            next = w.mTo;
                        }
                        else if (to.mLine != c.mLine && (w.mKind == EdgeKind::eFall || w.mKind == EdgeKind::eHoistDown || w.mKind == EdgeKind::eWalk))
                        {
                            off = true;
                        }
                    }
                    // (a hoist down at the floor's end faces back: down from the cell itself)
                    for (s32 k = c.mFirstEdge; k < c.mFirstEdge + c.mEdgeCount && next < 0; k++)
                    {
                        const NavEdge& w = nav.Edges()[k];
                        off = off || (w.mKind == EdgeKind::eHoistDown && !nav.Nodes()[w.mTo].mRide);
                    }
                    cur = next;
                }
                if (!off)
                {
                    continue;
                }
                step.mKind = StepKind::eDisarm;
                step.mEdge = stand;
                step.mOther = 1;
                add("Arm " + name + " for Slig#" + std::to_string(slig.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), {regionFact(stand), {Key::Mud(slig.mId), 0}},
                    {{Key::Mud(slig.mId), 2}}, 400, step);
            }
        }
        return;
    }
    // From the cell on either side of it, on its floor. (One with a UXB of its own is stood in once
    // that is off.)
    const s32 cell = NavGraph::GridStep(entity.mHalf);
    const s32 at = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 12);
    for (s32 side = -1; at >= 0 && side <= 1; side += 2)
    {
        const s32 stand = nav.NodeAt(nav.Nodes()[at].mX + side * cell, nav.Nodes()[at].mY, entity.mHalf, 12);
        if (stand < 0 || stand == at)
        {
            continue;
        }
        const NavNode& on = nav.Nodes()[stand];
        // (AE, saving them: or from a trap door beside it that a zone opens by turns, done between its openings:
        // DisarmTask. Necrum's path 5, secret 12: "roll to the UXB, deactivate it, and roll forward before the
        // trapdoor drops away".)
        const bool timedDoor = mSaves && on.mTrapDoor >= 0 && on.mY == nav.Nodes()[at].mY &&
                               Domain::ZoneCycled(nav, nav.Input().mFeatures[on.mTrapDoor].mSwitch, on.mX, on.mY);
        // (low there is no bar to it: it is done crouched, and the doors of secret 12 are under the ledge of 320)
        if ((on.mLow && !timedDoor) || (on.mHazard && on.mClear < 0) || (on.mLine != nav.Nodes()[at].mLine && !timedDoor))
        {
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(stand)};
        std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), 1}};
        // (from the door: done from the cell before it, which the task rolls onto it from, timed, and it ends on the
        // UXB's cell, rolled on there before the door opens)
        if (timedDoor)
        {
            const s32 before = nav.NodeAt(on.mX + side * cell, on.mY, entity.mHalf, 12);
            if (before < 0 || before == at || nav.Nodes()[before].mTrapDoor >= 0 || (nav.Nodes()[before].mHazard && nav.Nodes()[before].mClear < 0))
            {
                continue;
            }
            pre[0] = regionFact(before);
            // (the cell before it the UXB beside that, off by then: the second of secret 12's, done from 2387 after 2412)
            if (nav.Nodes()[before].mHazard)
            {
                pre.push_back({Key::Switch(nav.Input().mFeatures[nav.Nodes()[before].mClear].mSwitch), 1});
            }
            gives.push_back(regionFact(at));
        }
        if (on.mClear >= 0)
        {
            pre.push_back({Key::Switch(nav.Input().mFeatures[on.mClear].mSwitch), 1});
        }
        step.mKind = StepKind::eDisarm;
        step.mEdge = stand;
        add("Turn off " + name + " from " + std::to_string(on.mX) + "," + std::to_string(on.mY), pre, gives, 260, step);
    }
}

void Domain::Builder::MineThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (entity.mGone)
    {
        d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        return;
    }
    // From any region there is a place to throw from
    // A drill that goes where the rock would fly takes most throws: with it stopped first if it can
    // be, and past it as it runs at a price
    std::set<std::pair<s32, u32>> from;
    const std::vector<ThrowSpot> spots = ThrowSpots(nav, entity.CentreX(), entity.mY2, entity.mHalf, &world);
    for (const ThrowSpot& spot : spots)
    {
        const Entity* drill = spot.mDrill ? world.Find(spot.mDrill) : nullptr;
        if (drill && !(drill->mInputs[0] == 1 && drill->mInputs[2] == 0 && drill->mSwitch > 1))
        {
            drill = nullptr;
        }
        if (from.insert({d.mRegions[spot.mNode], drill ? drill->mId : 0}).second)
        {
            step.mKind = StepKind::eBlow;
            step.mEdge = spot.mNode;
            std::vector<Goap::Fact> pre{regionFact(spot.mNode)};
            for (s32 need : spot.mNeeds)
            {
                pre.push_back({Key::Switch(need), 1});
            }
            for (const std::pair<s32, s32>& open : spot.mOpen)
            {
                pre.push_back({Key::Switch(open.first), open.second});
            }
            // (a throw that may miss is taken back and tried again: dearer)
            const s32 cost = spot.mSure ? 300 : 500;
            const std::string blow = "Blow up " + name + " from " + std::to_string(nav.Nodes()[spot.mNode].mX) + "," + std::to_string(nav.Nodes()[spot.mNode].mY);
            if (drill)
            {
                add(blow + " past Drill#" + std::to_string(drill->mId), pre, {{Key::Switch(entity.mSwitch), 1}}, cost + kPastDrillCost, step);
                d.mActions.back().mSpend = {Key::kRocks, 1};
                pre.push_back({Key::Switch(drill->mSwitch), drill->mInputs[1] ? 1 : 0});
            }
            // (and a Slig asleep by it that its blast reaches is dead: SleeperMines)
            std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), 1}};
            for (const SleeperMine& sleeper : SleeperMines(world))
            {
                if (sleeper.mMine == entity.mId && sleeper.mBlastKills)
                {
                    gives.push_back({Key::Switch(World::HazardSwitch(sleeper.mSlig)), 1});
                }
            }
            add(blow, pre, gives, cost, step);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
    MineGroupThrows(entity, name, step);
}

// AO, rocks: a throw that sets this mine off and others of its group with it, whatever their blink (ThrowArc::RockMinesSure):
// from that very cell with that very throw (BlowMineTask's kind). The Stock Yards' way back, path 3, the four mines by the
// bird portal: "throw a rock to take out 3 of the bombs by the portal ... stand on the left edge of the screen and throw the
// rock straight up". One rock each, he had none left for path 2's Mine#4010; the up throw from 4361,697 takes three.
void Domain::Builder::MineGroupThrows(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe || !world.mRealRocks)
    {
        return;
    }
    const s32 scale = entity.mHalf ? 2 : 1;
    std::vector<ThrowArc::Point> mines;
    std::vector<s32> switches;
    bool group = false;
    for (const Entity& m : world.mEntities)
    {
        if (m.mKind != EntityKind::eMine || m.mGone || m.mHalf != entity.mHalf)
        {
            continue;
        }
        mines.push_back({m.CentreX(), m.mY2});
        switches.push_back(m.mSwitch);
        group = group || (m.mId != entity.mId && std::abs(m.CentreX() - entity.CentreX()) * scale <= 120 && std::abs(m.mY2 - entity.mY2) * scale <= 20);
    }
    if (!group)
    {
        return;
    }
    const s32 target = static_cast<s32>(std::find(switches.begin(), switches.end(), entity.mSwitch) - switches.begin());
    const s32 cam = nav.CameraOf(entity.CentreX(), entity.mY2 - 5);
    static const ThrowSpot::Kind kKinds[] = {ThrowSpot::eUp, ThrowSpot::eDown, ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eCrouched};
    std::set<std::pair<s32, std::vector<s32>>> done;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // (as ThrowSpots has it: not from a mine's cell or a screen's edge, on the mine's screen)
        if (n.mHalf != entity.mHalf || n.mHazard || n.mRide || nav.AtScreenEdge(static_cast<s32>(i)) || nav.CameraOf(n.mX, n.mY - 5) != cam ||
            std::abs(n.mX - entity.CentreX()) * scale > 450 || std::abs(n.mY - entity.mY2) * scale > 200)
        {
            continue;
        }
        bool hoistTop = false;
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            hoistTop = hoistTop || nav.Edges()[e].mKind == EdgeKind::eHoistDown;
        }
        for (const ThrowSpot::Kind kind : kKinds)
        {
            if ((n.mLow && kind != ThrowSpot::eCrouched) || (hoistTop && kind == ThrowSpot::eCrouched))
            {
                continue;
            }
            // What it does: what it did when last thrown (World::mGroupThrowsSeen), else what it is sure to do, else, dearer, what
            // it does on half the tries or more, else, dearer still, on any. What it does depends on the order the game has the
            // mines in, which a plan can't know, and one that takes only some of them is taken back (BlowMineTask) and planned
            // again as it went. The Stock Yards' way back, path 3: the sure throw from 4436 took only two of the three as the
            // mines were after the run in from the left, and the forward throw from 4411, or the up throw from 4386, took the
            // three; worked out, neither of those took them.
            std::vector<s32> met;
            s32 cost = 300;
            const auto seen = world.mGroupThrowsSeen.find({static_cast<s32>(i), static_cast<s32>(kind)});
            if (seen != world.mGroupThrowsSeen.end())
            {
                for (std::size_t m = 0; m < switches.size(); m++)
                {
                    if (std::find(seen->second.begin(), seen->second.end(), switches[m]) != seen->second.end())
                    {
                        met.push_back(static_cast<s32>(m));
                    }
                }
            }
            else
            {
                met = ThrowArc::RockMinesSure(nav, n.mX, n.mY, n.mHalf, entity.CentreX() < n.mX, kind, mines);
                if (met.size() < 2 || std::find(met.begin(), met.end(), target) == met.end())
                {
                    const std::vector<s32> counts = ThrowArc::RockMinesCounts(nav, n.mX, n.mY, n.mHalf, entity.CentreX() < n.mX, kind, mines);
                    for (const s32 least : {8, 1})
                    {
                        met.clear();
                        for (std::size_t m = 0; m < counts.size(); m++)
                        {
                            if (counts[m] >= least)
                            {
                                met.push_back(static_cast<s32>(m));
                            }
                        }
                        cost = least == 8 ? 450 : 550;
                        if (met.size() >= 2 && std::find(met.begin(), met.end(), target) != met.end())
                        {
                            break;
                        }
                    }
                }
            }
            if (met.size() < 2 || std::find(met.begin(), met.end(), target) == met.end())
            {
                continue;
            }
            // (none of them going up by him)
            bool near = false;
            std::vector<s32> also;
            for (const s32 m : met)
            {
                near = near || (std::abs(mines[static_cast<std::size_t>(m)].mX - n.mX) * scale <= ThrowArc::kBlastX && std::abs(mines[static_cast<std::size_t>(m)].mY - n.mY) * scale <= ThrowArc::kBlastY);
                if (m != target)
                {
                    also.push_back(switches[static_cast<std::size_t>(m)]);
                }
            }
            std::sort(also.begin(), also.end());
            std::vector<s32> key = also;
            key.push_back(-cost);
            if (near || !done.insert({d.mRegions[i], key}).second)
            {
                continue;
            }
            step.mKind = StepKind::eBlow;
            step.mEdge = static_cast<s32>(i);
            step.mOther = 1 + static_cast<u32>(kind);
            step.mAlso = also;
            std::string blow = "Blow up " + name + " from " + std::to_string(n.mX) + "," + std::to_string(n.mY);
            std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), 1}};
            for (std::size_t k = 0; k < also.size(); k++)
            {
                blow += (k == 0 ? " and with it the mines of switch " : ", ") + std::to_string(also[k]);
                gives.push_back({Key::Switch(also[k]), 1});
            }
            add(blow, {regionFact(static_cast<s32>(i))}, gives, cost, step);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
    step.mOther = 0;
    step.mAlso.clear();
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
    const s32 led = entity.mLive && (std::abs(entity.mLiveX - entity.CentreX()) > 40 || std::abs(entity.mLiveY - entity.mY2) > 20) ? nav.NodeAt(entity.mLiveX, entity.mLiveY, entity.mHalf, 20) : -1;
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
    for (bool more = true; more;)
    {
        more = false;
        for (const NavEdge& edge : nav.Edges())
        {
            // (a hop along one floor is over something lying on it, which can be dealt with: not a gap)
            const bool sameFloor = nav.Nodes()[edge.mFrom].mLine == nav.Nodes()[edge.mTo].mLine;
            const bool can = edge.mKind == EdgeKind::eWalk || edge.mKind == EdgeKind::eFall || edge.mKind == EdgeKind::eLift || edge.mKind == EdgeKind::eRoll || ((edge.mKind == EdgeKind::eHop || edge.mKind == EdgeKind::eRunJump) && sameFloor);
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
        if (d.mRegions[pnode] != d.mRegions[node])
        {
            const NavGraph::EdgeCost mudCost = [](const NavEdge& e)
            {
                return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
            };
            if (!nav.FindPath(node, pnode, mudCost, across))
            {
                continue;
            }
        }
        const s32 dist = std::abs(portal.CentreX() - entity.CentreX()) + std::abs(portal.mY2 - entity.mY2) * 4 + (across.empty() ? 0 : 2000);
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
    std::vector<Goap::Fact> effects{{Key::Mud(entity.mId), 1}};
    if (entity.mSwitch > 1)
    {
        effects.push_back({Key::Switch(entity.mSwitch), 1});
    }
    std::vector<Goap::Fact> pre{regionFact(node), {Key::Mud(entity.mId), 0}};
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
                if (const Entity* drill = DrillAt(nav, world, e.mTo, high != 0))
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
    if (!entity.mBlind && mSaves && nav.Input().mIsAe)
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
    if (mSaves && nav.Input().mIsAe && world.mBarracks)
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
    for (const s32 idx : bestAcross)
    {
        s32 condSwitch = 0;
        s32 condValue = 0;
        // (AE, saving them: not trap doors a zone over the screen opens by turns while he is on it: they drop it when they
        // open. Necrum's path 5, secret 12: "get them to Follow me onto the trapdoor".)
        const NavEdge& acrossEdge = nav.Edges()[idx];
        if (nav.Condition(acrossEdge, &condSwitch, &condValue) && mSaves && Domain::ZoneCycled(nav, condSwitch, nav.Nodes()[acrossEdge.mFrom].mX, nav.Nodes()[acrossEdge.mFrom].mY))
        {
            continue;
        }
        if (nav.Condition(nav.Edges()[idx], &condSwitch, &condValue) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(condSwitch), condValue}) == pre.end())
        {
            pre.push_back({Key::Switch(condSwitch), condValue});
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
    add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId), pre, effects, 400 + bestDist / 4, step);
    d.mRescuable.push_back(entity.mId);
    // AE, with Mudokons to save: one on a floor he can never get to, on its portal's screen: chanted for from a cell of
    // that screen he can get to, and it goes by its own way (the chant opens the portal, and those on its screen that
    // can make for it do: Brain_1_Chisle, Brain_3_TurnWheel). The Mines' path 7: "Make them Work all three wheels ...
    // then chant to free them. Go left and chant 2 screens later to save a whack of Mudokons", the nine of camera 15
    // on the trap doors behind the walls at 401 and 651, and the three at the wheels over him.
    if (mSaves && nav.Input().mIsAe && !entity.mBlind && !AbeReaches(node) && mAbeNode >= 0)
    {
        s32 mx = 0;
        s32 my = 0;
        MudAt(entity, mx, my);
        const s32 px = best->CentreX();
        const s32 py = best->mY2;
        const s32 cam = nav.CameraOf(px, py - 5);
        std::map<s32, s32> spots;
        for (std::size_t i = 0; nav.CameraOf(mx, my - 5) == cam && i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            const s32 at = static_cast<s32>(i);
            // (not so near that its birds fly off: RescueTask)
            if (!AbeReaches(at) || n.mRide || n.mHazard || n.mLow || n.mTrapDoor >= 0 || n.mHalf != best->mHalf || nav.CameraOf(n.mX, n.mY - 5) != cam || (std::abs(n.mX - px) <= 110 && std::abs(n.mY - py) <= 40))
            {
                continue;
            }
            auto it = spots.find(d.mRegions[at]);
            if (it == spots.end() || std::abs(n.mX - px) + std::abs(n.mY - py) < std::abs(nav.Nodes()[it->second].mX - px) + std::abs(nav.Nodes()[it->second].mY - py))
            {
                spots[d.mRegions[at]] = at;
            }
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
            from[0] = regionFact(spot.second);
            // (and not from a floor a Slog that is after him is loose on: it is got rid of first. Bonewerkz' first annex,
            // Secret 23: chanted for from 2712,1240 with the Slog of 1562 after him, dead 8 times; the bone under the crates
            // of 2525 was thrown only on the way out, and crushed it at once. The walkthrough: "throw it so that the Slog
            // gets crushed by the falling boxes. Now go down and roll off-screen to the right ... for another secret area".)
            if (mLooseLines.count(nav.Nodes()[spot.second].mLine) != 0)
            {
                from.push_back({Key::kSlogLoose, 0});
            }
            add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId) + " by a chant from " + std::to_string(nav.Nodes()[spot.second].mX) + "," + std::to_string(nav.Nodes()[spot.second].mY), from, leaves, 500 + bestDist / 4, chant);
        }
    }
}


// AE, saving them: a Paramite taken over to pull the rings it can get to, then walked to a screen of other Paramites to
// have them pull theirs by GameSpeak (ParamiteOrdersFrom), and let go there (ParamiteTourTask). From a cell of its own
// screen it is the nearest Paramite to, at either size. The Mudomo vault's path 14, Secret 16: Abe comes out of the well
// into the pit at 654,638 (half size), the Paramite of 687,700 pulls the ring of 462 that opens the pit's trap doors
// under him, climbs to the plate at 412,379 of camera 9, and there "All o' ya" and "Work" have the two of camera 9
// pull 171 and 172 (sw45: the Mudokons' floor), and "All o' ya", "Follow me", "Work" 173 and 174 (sw175).
void Domain::Builder::ParamiteOrderSteps()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mGone)
        {
            continue;
        }
        s32 px = para.CentreX();
        s32 py = para.mY2;
        bool down = para.mInputs[0] == 0;
        for (const ParamiteAt& live : world.mParamites)
        {
            if (live.mId == para.mId)
            {
                px = live.mX;
                py = live.mY;
                down = !live.Hidden() && !live.mPossessed;
            }
        }
        const s32 at = down ? nav.NodeAt(px, py, para.mHalf, 30) : -1;
        if (at < 0)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(px, nav.Nodes()[at].mY - 5);
        ParamiteOrders orders;
        if (!ParamiteOrdersFrom(nav, world, para.mId, at, orders) || nav.CameraOf(nav.Nodes()[orders.mTalk].mX, nav.Nodes()[orders.mTalk].mY - 5) == cam)
        {
            continue;
        }
        bool watched = false;
        for (const Entity& o : world.mEntities)
        {
            watched = watched || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        if (watched)
        {
            continue;
        }
        // (its own round without the others' rings, then theirs)
        std::vector<u32> rings = ParamiteTour(nav, world, at);
        rings.erase(std::remove_if(rings.begin(), rings.end(), [&](u32 id)
                                   { return std::find(orders.mWork.begin(), orders.mWork.end(), id) != orders.mWork.end() || std::find(orders.mFollow.begin(), orders.mFollow.end(), id) != orders.mFollow.end(); }),
                    rings.end());
        rings.insert(rings.end(), orders.mWork.begin(), orders.mWork.end());
        rings.insert(rings.end(), orders.mFollow.begin(), orders.mFollow.end());
        std::vector<Goap::Fact> pre{regionFact(at), {Key::kInvisNow, 0}};
        std::vector<Goap::Fact> gives;
        std::string names;
        for (const u32 id : rings)
        {
            const Entity* r = world.Find(id);
            pre.push_back({Key::Switch(r->mSwitch), 0});
            gives.push_back({Key::Switch(r->mSwitch), 1});
            names += (names.empty() ? "PullRing#" : ", PullRing#") + std::to_string(id);
        }
        // (the chant takes the nearest on his screen: from where this one is the nearest)
        const auto nearest = [&](const NavNode& spot)
        {
            const auto far = [&](s32 x, s32 y)
            {
                return (x - spot.mX) * (x - spot.mX) + (y - spot.mY) * (y - spot.mY);
            };
            const s32 own = far(px, py);
            for (const ParamiteAt& o : world.mParamites)
            {
                if (o.mId != para.mId && !o.Hidden() && nav.CameraOf(o.mX, o.mY - 5) == cam && far(o.mX, o.mY) <= own)
                {
                    return false;
                }
            }
            return true;
        };
        std::set<s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& spot = nav.Nodes()[n];
            if (spot.mLow || spot.mHazard || nav.CameraOf(spot.mX, spot.mY - 5) != cam || (spot.mHalf == para.mHalf && std::abs(spot.mY - nav.Nodes()[at].mY) <= 45) || !nearest(spot) ||
                !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eParamiteOrders;
            step.mOther = para.mId;
            step.mEdge = static_cast<s32>(n);
            pre[0] = regionFact(static_cast<s32>(n));
            add("Have Paramite#" + std::to_string(para.mId) + " pull " + names + ", the last by GameSpeak at " + std::to_string(nav.Nodes()[orders.mTalk].mX) + "," + std::to_string(nav.Nodes()[orders.mTalk].mY) + ", from " +
                    std::to_string(spot.mX) + "," + std::to_string(spot.mY),
                pre, gives, 600 + 100 * static_cast<s32>(rings.size()), step);
        }
    }
}

// Paramites that team up over the way out
void Domain::Builder::ParamitePacks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    std::vector<char>& packAt = mPackAt;
    // Paramites that team up over the way out, in a path that has meat and no lock that makes him invisible: meat
    // is thrown for them first (the walkthrough's way with the fifth Mudomo vault: "At the top, toss the meat up
    // to the right, then climb up left and run to the exit"). The way out is barred when no way to it keeps off
    // their level, from where he is or from where its part of the path is come into.
    {
        bool invisLock = false;
        s32 paramites = 0;
        for (const Entity& e : world.mEntities)
        {
            invisLock = invisLock || (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0);
            paramites += e.mKind == EntityKind::eParamite && !e.mGone ? 1 : 0;
        }
        if (world.CarriesMeat() && !invisLock && paramites >= 2 && !world.mInvisible && !world.mInvisCharge)
        {
            packAt.resize(nav.Nodes().size(), 0);
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                packAt[n] = PackLevel(nav, world, static_cast<s32>(n)) ? 1 : 0;
            }
        }
        bool meatOut = false;
        if (abeNode >= 0)
        {
            const s32 cam = nav.CameraOf(nav.Nodes()[abeNode].mX, nav.Nodes()[abeNode].mY - 5);
            for (const RockAt& r : world.mRocksDown)
            {
                meatOut = meatOut || nav.CameraOf(r.mX, r.mY - 5) == cam;
            }
            for (const RockAt& r : world.mRocksFlying)
            {
                meatOut = meatOut || nav.CameraOf(r.mX, r.mY - 5) == cam;
            }
        }
        d.mStart.Set(Key::kPackFed, meatOut ? 1 : 0);
    }
    // AO: and a door or well out of his part of the path that is on their level: meat for them first too. The Paramonian
    // Temple's escape, cam 11: down off the ledge of 219 to the door at 440,319, between the two of 305 and 379. The
    // walkthrough: "throw BOTH pieces of meat to the right and jump down and enter the door". Measured: from 290,219 both
    // thrown up to the right came down at 565, the two ate there, and he hopped down from 340 and went in at 440.
    if (!packAt.empty() && !nav.Input().mIsAe)
    {
        std::set<s32> fed;
        const std::size_t count = d.mActions.size();
        for (std::size_t i = 0; i < count; i++)
        {
            const DomainStep s = d.mSteps[d.mActions[i].mTag];
            if (s.mKind != StepKind::eCross || s.mOther != 0 || s.mEdge < 0)
            {
                continue;
            }
            const NavEdge& e = nav.Edges()[s.mEdge];
            if ((e.mKind != EdgeKind::eDoor && e.mKind != EdgeKind::eWell) || !packAt[e.mFrom])
            {
                continue;
            }
            d.mActions[i].mPre.push_back({Key::kPackFed, 1});
            if (fed.insert(e.mFrom).second)
            {
                DomainStep feed;
                feed.mKind = StepKind::eMeatFeed;
                feed.mEdge = e.mFrom;
                // (the meat as a thing spent, not a fact wanted: Goap facts are equal or not, and the sack of cam 10 gives two)
                add("Throw meat for the Paramites on the way to the " + nav.EdgeName(e) + " at " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY),
                    {regionFact(e.mFrom)}, {{Key::kPackFed, 1}}, 300, feed);
                d.mActions.back().mSpend = {Key::kMeat, 1};
            }
        }
    }
}

// The ways out of the path
void Domain::Builder::Exits()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::set<u32>& huntable = mHuntable;
    // The end of the game: the brewery's "Final Exit" wheel, turned ("Climb up and turn the wheel marked 'Final
    // Exit'"). The game takes it from there, to whichever ending he has earned.
    for (const Entity& wheel : world.mGameEnds ? world.mEntities : NoneOf<Entity>())
    {
        const s32 node = wheel.mKind == EntityKind::eWorkWheel && wheel.mSwitch == 100 ? UseNode(nav, wheel, nullptr) : -1;
        if (node >= 0 && world.Switch(100) == 0)
        {
            DomainStep step;
            step.mKind = StepKind::eUse;
            step.mEntity = wheel.mId;
            add("Turn the Final Exit, WorkWheel#" + std::to_string(wheel.mId) + " sw100", {regionFact(node), {Key::Switch(100), 0}}, {{Key::Switch(100), 1}, {Key::kExited, 1}}, 150, step);
        }
    }
    for (std::size_t i = 0; i < nav.Exits().size(); i++)
    {
        DomainStep step;
        step.mKind = StepKind::eExit;
        step.mEdge = static_cast<s32>(i);
        const NavExit& x = nav.Exits()[i];
        const NavFeature& f = nav.Input().mFeatures[x.mFeature];
        if (x.mNode < 0)
        {
            add("Exit by switch " + std::to_string(f.mSwitch) + " to path " + std::to_string(f.mDestPath), {{Key::Switch(f.mSwitch), 1}}, {{Key::kExited, 1}}, 50, step);
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(x.mNode)};
        // A lock in the path that makes him invisible, and Fleeches in it: that is how they are meant to be got
        // past, so not out without it
        bool lock = false;
        bool fleeches = false;
        for (const Entity& e : world.mEntities)
        {
            // (a lock that gives the power and nothing else: one with a ghost is on the way to a door anyhow)
            lock = lock || (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0 && e.mSwitch <= 1);
            fleeches = fleeches || e.mKind == EntityKind::eFleech;
        }
        if (lock && fleeches)
        {
            pre.push_back({Key::kInvis, 1});
        }
        if (f.mKind == FeatureKind::eDoor && f.mStartClosed && f.mSwitch > 0)
        {
            pre.push_back({Key::Switch(f.mSwitch), 1});
        }
        // (and one that starts open shuts once its switch is on, Door.cpp: Hub 2's doors to the Zulags it has done,
        // gone for again and again in the run through the brewery)
        // (a door's own switch, not a tasks door's "all on", which the door acts on only while it is shown: the
        // Mudomo hub's door to path 7 was gone through with it so)
        if (f.mKind == FeatureKind::eDoor && !f.mStartClosed && f.mSwitch > 1 && f.mSwitch < 256)
        {
            pre.push_back({Key::Switch(f.mSwitch), 0});
        }
        // (a well that leads out only with its switch on)
        if (f.mKind == FeatureKind::eWellExpress && f.mSwitch > 1 && f.mDestPath < 0 && f.mOnDestPath >= 0)
        {
            pre.push_back({Key::Switch(f.mSwitch), 1});
        }
        // (one under a drill that a switch sets going: with that off. He stands there a while going in.)
        for (const Entity& drill : world.mEntities)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            if (x.mNode >= 0 && drill.mKind == EntityKind::eDrill && drill.mInputs[0] == 1 && drill.mSwitch > 1 && drill.mHalf == at.mHalf && at.mX >= drill.mX1 - 14 && at.mX <= drill.mX2 + 14 && at.mY >= drill.mY1 &&
                at.mY <= drill.mY2 + 10)
            {
                pre.push_back({Key::Switch(drill.mSwitch), drill.mInputs[1] ? 1 : 0});
            }
        }
        // AE, saving them all: a way out on the floor of a Paramite on its own, with too little of that floor behind it
        // for it to back off from him (ParamiteCornered, from where it is or where the map puts it while it is not
        // about yet): only unseen. The Mudomo vault's path 12, door #8007 to the secret of path 15 at 787,1120, up the
        // hoist at 912 by the Paramite of 887 with the floor ending at 750: he died there over 400 times. The
        // walkthrough parks it first; the lock of 612,1160 makes him invisible, and that does as well.
        if (mSaves && nav.Input().mIsAe && x.mNode >= 0 && nav.Nodes()[x.mNode].mLine >= 0)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            const NavLine& line = nav.Input().mLines[at.mLine];
            const s32 lo = std::min(line.mX1, line.mX2);
            const s32 hi = std::max(line.mX1, line.mX2);
            bool cornered = false;
            for (const Entity& para : world.mEntities)
            {
                if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != at.mHalf)
                {
                    continue;
                }
                s32 px = para.CentreX();
                s32 py = para.mY2;
                bool taken = false;
                for (const ParamiteAt& p : world.mParamites)
                {
                    if (p.mId == para.mId)
                    {
                        px = p.mX;
                        py = p.mY;
                        taken = p.mPossessed || p.Hidden();
                    }
                }
                const s32 on = nav.NodeAt(px, py, at.mHalf, 30);
                if (taken || on < 0 || nav.Nodes()[on].mLine != at.mLine || WallBetween(nav, px, at.mX, at.mY, at.mHalf) || GateBetween(nav, world, px, at.mX, at.mY, at.mHalf))
                {
                    continue;
                }
                const s32 room = px >= at.mX ? hi - at.mX : at.mX - lo;
                cornered = cornered || room < 8 * NavGraph::GridStep(at.mHalf);
            }
            if (cornered && std::find(pre.begin(), pre.end(), Goap::Fact{Key::kInvisNow, 1}) == pre.end())
            {
                pre.push_back({Key::kInvisNow, 1});
            }
        }
        // Fleeches asleep by the way out that a Scrab can be had to kill: dead first (they wake as he comes up)
        for (const Entity& fl : world.mEntities)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            if (fl.mKind == EntityKind::eFleech && huntable.count(fl.mId) != 0 && fl.mHalf == at.mHalf && std::abs(fl.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && std::abs(fl.CentreX() - at.mX) * (at.mHalf ? 2 : 1) <= 100)
            {
                pre.push_back({Key::Mud(fl.mId), 2});
            }
        }
        // AO: a Slig awake that stands on the way out, a door: dead first (it doesn't make way). The Rupture Farms return's
        // path 4, the Slig on the door of 4636 to path 8: gone for with it there, Abe was shot twelve times over.
        for (const Entity& guard : world.mEntities)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            if (!nav.Input().mIsAe && f.mKind == FeatureKind::eDoor && guard.mKind == EntityKind::eSlig && !guard.mGone && guard.mState != 1 && guard.mSwitch <= 1 && guard.mHalf == at.mHalf &&
                std::abs(guard.CentreX() - at.mX) <= NavGraph::GridStep(at.mHalf) && std::abs(guard.mY2 - at.mY) <= 20 && !d.mStart.Has({Key::Mud(guard.mId), 2}))
            {
                pre.push_back({Key::Mud(guard.mId), 2});
            }
        }
        // AO: a bird portal on a floor a Slig is awake on, on its screen: dead first. It is chanted open, and he stands there
        // the while. Paramonia's path 9, the portal of 1482 to the temple with the Slig of 1425: shot as he chanted.
        if (!nav.Input().mIsAe && f.mKind == FeatureKind::ePortal && x.mNode >= 0)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            // (from the map's Sligs too, as LiftPastSligs: one on a screen not loaded yet is there all the same)
            for (const Entity& slig : world.mEntities)
            {
                if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mSwitch > 1 || slig.mHalf != at.mHalf || world.mFleechKilled.count(slig.mId) != 0 ||
                    d.mStart.Has({Key::Mud(slig.mId), 2}))
                {
                    continue;
                }
                const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
                const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
                bool taken = false;
                for (const SligAt& live : world.mSligs)
                {
                    taken = taken || (live.mId == slig.mId && (live.mPossessed || live.mAsleep));
                }
                if (!taken && std::abs(sy - at.mY) <= 20 && std::abs(sx - at.mX) <= 250 && nav.CameraOf(sx, sy - 5) == nav.CameraOf(at.mX, at.mY - 5))
                {
                    pre.push_back({Key::Mud(slig.mId), 2});
                }
            }
        }
        if (packBars(x.mNode))
        {
            pre.push_back({Key::kPackFed, 1});
            DomainStep feed;
            feed.mKind = StepKind::eMeatFeed;
            feed.mEdge = x.mNode;
            add("Throw meat for the Paramites on the way to the exit at " + std::to_string(nav.Nodes()[x.mNode].mX) + "," + std::to_string(nav.Nodes()[x.mNode].mY), {regionFact(x.mNode), {Key::kMeat, 1}}, {{Key::kPackFed, 1}}, 300, feed);
            d.mActions.back().mSpend = {Key::kMeat, 1};
        }
        std::vector<Goap::Fact> exited{{Key::kExited, 1}};
        if (nav.Nodes()[x.mNode].mRide)
        {
            exited.push_back({Key::kRodeOut, 1});
        }
        add(ExitName(nav, x), pre, exited,
            // (one that says it leads to this very path, in another level: dear, the last of the ways out to be tried.
            // Bonewerkz' Executive Office, the door Abe comes out of: it leads back in.)
            // (and dearer each time it has been gone for: of the ways to one path the one not tried yet is next.
            // FeeCo's hub has three doors to its path 9, which are three places: back from Bonewerkz he went
            // by the one to the ledge with the lever again and again, never by the one to the Barracks' floor.)
            200 + (f.mDestPath >= 0 && f.mDestPath == nav.Input().mPath ? 2000 : 0) + 700 * std::min(5, world.mExitUses.count(static_cast<s32>(i)) ? world.mExitUses.at(static_cast<s32>(i)) : 0), step);
    }
}

// A Slig that walks over a trap door a lever opens
void Domain::Builder::TrapDoorSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // Slogs on the floor under a pull ring, between the trap doors it opens: they are let out after him from a
    // floor over them and shut away by a slam door, then come running back at him at the ring over a trap door
    // (SlogRingTask). Gone for good, with the danger of their floor.
    for (const Entity& ring : world.mEntities)
    {
        if (ring.mKind != EntityKind::ePullRing || ring.mGone || ring.mSwitch <= 1)
        {
            continue;
        }
        const s32 at = UseNode(nav, ring, nullptr);
        if (at < 0)
        {
            continue;
        }
        const NavNode& under = nav.Nodes()[at];
        bool doors = false;
        bool onDoor = false;
        for (const NavFeature& door : nav.Input().mFeatures)
        {
            if (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == under.mHalf && std::abs(door.mY1 - under.mY) < 40)
            {
                doors = true;
                onDoor = onDoor || (under.mX >= door.mX1 - 12 && under.mX <= door.mX2 + 12);
            }
        }
        if (!doors || onDoor)
        {
            continue;
        }
        // (one action for each Slog of that floor: those further off once what is shut between them and the trap
        // doors is open. Zulag 5's Slog by the bone sack, let out by lever 140: "toss down a bone, then climb down
        // and get under the pull ring ... pull the ring to send him crashing down.")
        std::vector<std::pair<Goap::Fact, std::vector<Goap::Fact>>> each;
        for (const Entity& slog : world.mEntities)
        {
            if (slog.mKind != EntityKind::eSlog || slog.mGone || world.mFleechKilled.count(slog.mId) != 0 || slog.mHalf != under.mHalf || std::abs(slog.mY2 - under.mY) > 40 || std::abs(slog.CentreX() - under.mX) > 600)
            {
                continue;
            }
            // (by the nearest such ring to it only: Zulag 5's Sloggies are the pit ring's, not the Sligs')
            bool nearer = false;
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind == EntityKind::ePullRing && other.mId != ring.mId && !other.mGone && other.mHalf == ring.mHalf && std::abs(other.CentreX() - slog.CentreX()) < std::abs(ring.CentreX() - slog.CentreX()))
                {
                    const s32 ou = UseNode(nav, other, nullptr);
                    nearer = nearer || (ou >= 0 && std::abs(nav.Nodes()[ou].mY - under.mY) < 40);
                }
            }
            if (nearer)
            {
                continue;
            }
            std::vector<Goap::Fact> opens;
            s32 nearestOpen = -1;
            if (std::abs(slog.CentreX() - under.mX) > 200)
            {
                // (the nearest of the ring's trap doors on its side)
                s32 doorEdge = under.mX;
                for (const NavFeature& door : nav.Input().mFeatures)
                {
                    if (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == under.mHalf && std::abs(door.mY1 - under.mY) < 40 && (door.mX1 - under.mX) * (slog.CentreX() - under.mX) > 0)
                    {
                        doorEdge = slog.CentreX() < under.mX ? door.mX1 : door.mX2;
                    }
                }
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 fx = (f.mX1 + f.mX2) / 2;
                    if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == under.mHalf && f.mY1 <= under.mY + 4 && f.mY2 >= under.mY - 40 && fx > std::min(slog.CentreX(), doorEdge) && fx < std::max(slog.CentreX(), doorEdge))
                    {
                        opens.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                        if (nearestOpen < 0 || std::abs(fx - slog.CentreX()) < std::abs(nearestOpen - slog.CentreX()))
                        {
                            nearestOpen = fx;
                            mReleases.erase(std::remove_if(mReleases.begin(), mReleases.end(), [&](const Release& r) { return r.mSlog == slog.mId; }), mReleases.end());
                            mReleases.push_back({slog.mId, opens.back(), under.mY, under.mHalf});
                        }
                    }
                }
            }
            each.push_back({{Key::Switch(World::HazardSwitch(slog.mId)), 1}, opens});
        }
        // (from the nearest cell over the floor on the ring's screen)
        s32 over = -1;
        const s32 cam = nav.CameraOf(under.mX, under.mY - 5);
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf == under.mHalf && !node.mHazard && node.mY <= under.mY - 60 && node.mY >= under.mY - 160 && nav.CameraOf(node.mX, node.mY - 5) == cam &&
                (over < 0 || std::abs(node.mX - under.mX) < std::abs(nav.Nodes()[over].mX - under.mX)))
            {
                over = static_cast<s32>(n);
            }
        }
        if (each.empty() || over < 0)
        {
            continue;
        }
        DomainStep drop;
        drop.mKind = StepKind::eSlogRing;
        drop.mEntity = ring.mId;
        drop.mEdge = at;
        // (the near ones together, as one; each further one by itself)
        std::vector<Goap::Fact> near;
        for (const auto& one : each)
        {
            if (one.second.empty())
            {
                near.push_back(one.first);
            }
        }
        if (!near.empty())
        {
            add("Drop the Slogs through the trap doors of PullRing#" + std::to_string(ring.mId), {regionFact(over)}, near, 900, drop);
        }
        for (const auto& one : each)
        {
            if (!one.second.empty())
            {
                std::vector<Goap::Fact> pre{regionFact(over)};
                pre.insert(pre.end(), one.second.begin(), one.second.end());
                // (straight after it is let out: Run() ties Key::Released to that)
                pre.push_back({Key::Released(one.first.mKey - Key::Switch(World::HazardSwitch(0))), 1});
                // (with a bone to toss it over the far trap door with, where there are any: SlogRingTask)
                const bool bones = !world.CarriesMeat();
                // (mOther 1: by the bone over the far trap door, SlogRingTask)
                DomainStep farDrop = drop;
                farDrop.mOther = bones ? 1 : 0;
                // (cheap: it is rid of for good, where a bone keeps it only for a while)
                add("Drop Slog " + std::to_string(one.first.mKey - Key::Switch(World::HazardSwitch(0))) + " through the trap doors of PullRing#" + std::to_string(ring.mId), pre, {one.first, {Key::Mud(one.first.mKey - Key::Switch(World::HazardSwitch(0))), 2}}, 40, farDrop);
                if (bones)
                {
                    d.mActions.back().mSpend = {Key::kRocks, 1};
                }
            }
        }
    }
    // A Slig that walks over a trap door a lever opens: the lever is pulled as it is on the door, and until it
    // has gone down nothing is crossed onto its floor near there (AO's Rupture Farms, path 16: the Slig at
    // 3600,313 that walks over the trap door at 3539, and the lever on the ledge over it)
    for (const Entity& lever : world.mEntities)
    {
        // (or a pull ring over their own floor, between the doors: Zulag 5, "Sneak on the next screen behind the
        // Sligs to the middle. Pull the ring when they're over the trapdoors to drop them to their doom.")
        if ((lever.mKind != EntityKind::eLever && lever.mKind != EntityKind::ePullRing) || lever.mGone || lever.mSwitch <= 1)
        {
            continue;
        }
        const s32 at = UseNode(nav, lever, nullptr);
        for (std::size_t fi = 0; at >= 0 && fi < nav.Input().mFeatures.size(); fi++)
        {
            const NavFeature& door = nav.Input().mFeatures[fi];
            // (or under a meat saw the lever brings down: path 18's second screen)
            // (the lever's own switch, or one a timer sets off it: the Barracks' first path, where Lever#7005's 157
            // opens the trap door on 156 the guard by the well stands on)
            bool sets = door.mSwitch == lever.mSwitch;
            for (const Entity& logic : world.mEntities)
            {
                sets = sets || (door.mKind == FeatureKind::eTrapDoor && logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mSwitch == door.mSwitch && logic.mInputs[0] == lever.mSwitch);
            }
            if ((door.mKind != FeatureKind::eTrapDoor && door.mKind != FeatureKind::eSaw) || !sets)
            {
                continue;
            }
            const s32 dx = (door.mX1 + door.mX2) / 2;
            for (const Entity& slig : world.mEntities)
            {
                const bool sameFloor = std::abs(nav.Nodes()[at].mY - door.mY1) < 40;
                const bool ringBeside = lever.mKind == EntityKind::ePullRing && sameFloor && (nav.Nodes()[at].mX < door.mX1 - 12 || nav.Nodes()[at].mX > door.mX2 + 12);
                if (slig.mKind != EntityKind::eSlig || slig.mGone || world.mFleechKilled.count(slig.mId) != 0 || slig.mState == 1 || slig.mHalf != door.mHalf || std::abs(slig.mY2 - door.mY1) > 40 || std::abs(slig.CentreX() - dx) > 250 || (sameFloor && !ringBeside))
                {
                    continue;
                }
                // (not one whose beat never takes it over the door: Zulag 1's Slig #2004 walks 1025..1224, the doors
                // are at 851 and 951, and "the Slig never was on the trap door" was tried for ever)
                if (slig.mBeatMax > slig.mBeatMin && (door.mX2 < slig.mBeatMin - 10 || door.mX1 > slig.mBeatMax + 10))
                {
                    continue;
                }
                DomainStep drop;
                drop.mKind = StepKind::eSligDrop;
                drop.mEntity = lever.mId;
                drop.mOther = slig.mId;
                drop.mEdge = static_cast<s32>(fi);
                const Goap::Fact down{Key::Mud(slig.mId), 2};
                // (through a door a timer opens it is not let down at all: see below)
                if (door.mSwitch == lever.mSwitch)
                add(std::string(door.mKind == FeatureKind::eSaw ? "Saw Slig#" : "Drop Slig#") + std::to_string(slig.mId) + (door.mKind == FeatureKind::eSaw ? " with the meat saw at " : " through the trap door at ") + std::to_string(dx) + "," + std::to_string(door.mY1) + " with Lever#" + std::to_string(lever.mId), {regionFact(at)}, {down}, 400, drop);
                for (Goap::Action& a : d.mActions)
                {
                    const DomainStep& s = d.mSteps[a.mTag];
                    // (where a timer opens the door, the lever is not pulled while the Slig is there to come
                    // down: it lands alive on the floor under the door, which is the lever's, and walks it from
                    // then on. The Barracks' first path: pulled as the guard at 1962,1400 turned its back, with a
                    // cell sneaked to the hoist at 2187 and up it at once, he got away; but the Slig then
                    // walks the floor the way on goes over, and every way past it measured there killed him.
                    // The walkthrough does it; the way past the guard into the well behind it needs no lever.)
                    if (door.mSwitch != lever.mSwitch && s.mKind == StepKind::eUse && s.mEntity == lever.mId)
                    {
                        a.mPre.push_back(down);
                        continue;
                    }
                    // (and no way out is taken that goes from the lever along its floor near there: where a
                    // hoist joins the lever's ledge and that floor they are one region, with nothing to cross)
                    // (a saw's only so far: a trap door's floor has always been another region)
                    if (door.mKind == FeatureKind::eSaw && s.mKind == StepKind::eExit && s.mEdge >= 0)
                    {
                        std::vector<s32> way;
                        if (nav.FindPath(at, nav.Exits()[s.mEdge].mNode, [](const NavEdge& e) -> s32
                                         { return e.mCost; },
                                         way))
                        {
                            for (const s32 e : way)
                            {
                                const NavNode& to = nav.Nodes()[nav.Edges()[e].mTo];
                                if (to.mHalf == door.mHalf && std::abs(to.mY - door.mY1) <= 30 && std::abs(to.mX - dx) <= 450)
                                {
                                    a.mPre.push_back(down);
                                    break;
                                }
                            }
                        }
                        continue;
                    }
                    if (s.mKind != StepKind::eCross || s.mEdge < 0)
                    {
                        continue;
                    }
                    const NavNode& from = nav.Nodes()[nav.Edges()[s.mEdge].mFrom];
                    const NavNode& to = nav.Nodes()[nav.Edges()[s.mEdge].mTo];
                    if (to.mHalf == door.mHalf && std::abs(to.mY - door.mY1) <= 30 && std::abs(to.mX - dx) <= 450 && std::abs(from.mY - door.mY1) > 30)
                    {
                        a.mPre.push_back(down);
                    }
                }
            }
        }
    }
    // The Sligs over a pull ring's trap doors whose open floor is kept off until they are all down (GameView's
    // MarkRingSligs): that is so once each has gone down
    for (const Entity& ring : world.mEntities)
    {
        std::vector<Goap::Fact> each;
        for (const Entity& slig : world.mEntities)
        {
            if (ring.mKind == EntityKind::ePullRing && slig.mKind == EntityKind::eSlig && slig.mInputs[4] == static_cast<s32>(ring.mId) + 1 && !slig.mGone && world.mFleechKilled.count(slig.mId) == 0)
            {
                each.push_back({Key::Mud(slig.mId), 2});
            }
        }
        const Goap::Fact down{Key::Switch(World::HazardSwitch(ring.mId)), 1};
        if (ring.mKind != EntityKind::ePullRing)
        {
            continue;
        }
        if (world.Switch(World::HazardSwitch(ring.mId)))
        {
            d.mStart.Set(down.mKey, 1);
            continue;
        }
        DomainStep logic;
        logic.mKind = StepKind::eLogic;
        add("The Sligs over the trap doors of PullRing#" + std::to_string(ring.mId) + " are down", each, {down}, 1, logic);
    }
}

// A Brew drunk and its fart taken along: to a flying Slig, by a mine, under a Slig
void Domain::Builder::Farts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A Brew can also be drunk and taken along: the fart it gives is then made where a flying Slig can be got at
    // from (the cells he comes into a region at, out of that Slig's own stretch and with no orb on the screen),
    // and until the Slig is dead nothing is crossed into the stretch its track goes along.
    d.mStart.Set(Key::kBrew, world.mBrew ? 1 : 0);
    {
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            const s32 at = brew.mKind == EntityKind::eBrew && !brew.mGone ? UseNode(nav, brew, nullptr) : -1;
            if (at < 0)
            {
                continue;
            }
            machines = true;
            DomainStep drink;
            drink.mKind = StepKind::eDrink;
            drink.mEntity = brew.mId;
            for (s32 k = 0; k < std::min(brew.mState, 8); k++)
            {
                add("Drink at Brew#" + std::to_string(brew.mId), {regionFact(at), {Key::kBrew, 0}, {Key::BrewsUsed(brew.mId), k}}, {{Key::kBrew, 1}, {Key::BrewsUsed(brew.mId), k + 1}}, 150, drink);
            }
        }
        const std::size_t crossings = d.mActions.size();
        for (const Entity& flier : world.mEntities)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            std::vector<std::pair<s32, s32>> ends;
            if (flier.mKind == EntityKind::eFlier && world.Switch(flier.mSwitch))
            {
                d.mStart.Set(Key::Switch(flier.mSwitch), 1);
            }
            if (!machines || flier.mKind != EntityKind::eFlier || flier.mGone || world.mFleechKilled.count(flier.mId) != 0 || !FlierTrack(nav.Input(), flier.CentreX(), (flier.mY1 + flier.mY2) / 2, x1, y1, x2, y2, &ends))
            {
                continue;
            }
            // (not one with a security orb on its screen: the Brew is for the orb, and the flying Slig is taken over
            // once that is gone. Terminal 5: its machine has two Brews, and both went on the flying Slig under
            // the Chant Protector, the first one missing.)
            bool underOrb = false;
            for (const Entity& e : world.mEntities)
            {
                underOrb = underOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mCamera == flier.mCamera);
            }
            if (underOrb)
            {
                continue;
            }
            const auto inZone = [&](s32 node)
            {
                const NavNode& n = nav.Nodes()[node];
                return n.mHalf == flier.mHalf && n.mX >= x1 - 50 && n.mX <= x2 + 50 && n.mY >= y1 - 60 && n.mY <= y2 + 140;
            };
            const Goap::Fact dead{Key::Switch(flier.mSwitch), 1};
            const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), flier.mHalf, nullptr);
            std::set<s32> regions;
            for (std::size_t ai = 0; ai < crossings; ai++)
            {
                const DomainStep s = d.mSteps[d.mActions[ai].mTag];
                if (s.mKind != StepKind::eCross || s.mEdge < 0)
                {
                    continue;
                }
                const s32 node = nav.Edges()[s.mEdge].mTo;
                const NavNode& n = nav.Nodes()[node];
                if (n.mHalf != flier.mHalf || inZone(node) || !regions.insert(d.mRegions[node]).second)
                {
                    continue;
                }
                bool orb = false;
                for (const Entity& e : world.mEntities)
                {
                    orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), (e.mY1 + e.mY2) / 2) == nav.CameraOf(n.mX, n.mY - 20));
                }
                std::vector<FartFlight::Point> corners;
                s32 length = 0;
                s32 bestLen = -1;
                for (const std::pair<s32, s32>& end : ends)
                {
                    if (!orb && FartFlight::Route(nav.Input(), n.mHalf, {n.mX, n.mY - 28}, {end.first, end.second - 20}, kFartReach / 2, corners, &length, &gates) && (bestLen < 0 || length < bestLen))
                    {
                        bestLen = length;
                    }
                }
                if (bestLen < 0)
                {
                    regions.erase(d.mRegions[node]);
                    continue;
                }
                DomainStep bomb;
                bomb.mKind = StepKind::eFartBomb;
                bomb.mEntity = flier.mId;
                bomb.mEdge = node;
                add("Fly a fart from " + std::to_string(n.mX) + "," + std::to_string(n.mY) + " to FlyingSlig#" + std::to_string(flier.mId), {regionFact(node), {Key::kBrew, 1}}, {dead, {Key::kBrew, 0}}, 500 + bestLen / 3, bomb);
            }
        }
    }

    // The fart a Brew gives can also be left by a mine: made two cells from it with his back to it, it hangs there
    // and goes off 220 frames later, by which time he is well away. For where an orb watches the screen (no
    // chanting, so no flying it): Feeco's lobby.
    for (const Entity& mine : world.mEntities)
    {
        if (mine.mKind != EntityKind::eMine || mine.mGone)
        {
            continue;
        }
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            machines = machines || (brew.mKind == EntityKind::eBrew && !brew.mGone);
        }
        const s32 cell = NavGraph::GridStep(mine.mHalf);
        for (s32 side = -1; machines && side <= 1; side += 2)
        {
            const s32 stand = nav.NodeAt(mine.CentreX() + side * 2 * cell, mine.mY2, mine.mHalf, 12);
            const s32 between = nav.NodeAt(mine.CentreX() + side * cell, mine.mY2, mine.mHalf, 12);
            if (stand < 0 || between < 0 || nav.Nodes()[stand].mHazard || nav.Nodes()[stand].mLine != nav.Nodes()[between].mLine)
            {
                continue;
            }
            DomainStep drop;
            drop.mKind = StepKind::eFartBomb;
            drop.mEntity = mine.mId;
            drop.mEdge = stand;
            add("Leave a fart by Mine#" + std::to_string(mine.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), {regionFact(stand), {Key::kBrew, 1}}, {{Key::Switch(mine.mSwitch), 1}, {Key::kBrew, 0}}, 450, drop);
        }
    }

    // And under a Slig that stands on a floor a little over his (Feeco's lobby: the one on the platform by the
    // door at 2162,900, from the floor 80 under it): the blast reaches 60 up from 28 over his feet. Until it is
    // dead nothing is crossed onto its floor near it, as with one a fart is flown at.
    for (const Entity& slig : world.mEntities)
    {
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            machines = machines || (brew.mKind == EntityKind::eBrew && !brew.mGone);
        }
        if (!machines || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        s32 fy = 0;
        const s32 feet = slig.mY2 - 4;
        if (nav.FloorBelow(slig.CentreX(), feet + 20, slig.mHalf, &fy) < 0 || fy - feet < 30 || fy - feet > 84)
        {
            continue;
        }
        const s32 stand = nav.NodeAt(slig.CentreX(), fy, slig.mHalf, 14);
        if (stand < 0 || nav.Nodes()[stand].mHazard)
        {
            continue;
        }
        const Goap::Fact dead{Key::Mud(slig.mId), 2};
        for (Goap::Action& a : d.mActions)
        {
            const DomainStep& s = d.mSteps[a.mTag];
            s32 node = -1;
            if (s.mKind == StepKind::eExit && s.mEdge >= 0)
            {
                node = nav.Exits()[s.mEdge].mNode;
            }
            else if (s.mKind == StepKind::eCross && s.mEdge >= 0)
            {
                node = nav.Edges()[s.mEdge].mTo;
            }
            else if (s.mKind == StepKind::eRocks || s.mKind == StepKind::eUse)
            {
                // (and what is done standing on its floor: the bone bag by that door, where it shot him six
                // times over. The walkthrough: the fart, "clear out until it blows", then "hit the Bone Sack".)
                const Entity* thing = world.Find(s.mEntity);
                node = thing ? UseNode(nav, *thing, nullptr) : -1;
            }
            if (node >= 0 && nav.Nodes()[node].mHalf == slig.mHalf && std::abs(nav.Nodes()[node].mY - feet) <= 30 && std::abs(nav.Nodes()[node].mX - slig.CentreX()) <= kFartSligZone)
            {
                a.mPre.push_back(dead);
            }
        }
        DomainStep drop;
        drop.mKind = StepKind::eFartBomb;
        drop.mEntity = slig.mId;
        drop.mEdge = stand;
        add("Leave a fart under Slig#" + std::to_string(slig.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), {regionFact(stand), {Key::kBrew, 1}}, {dead, {Key::kBrew, 0}}, 450, drop);
    }
}

// Sligs a flying Slig or a grenade can get at
void Domain::Builder::Grenades()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<GrenadeTarget>& grenadeTargets = mGrenadeTargets;
    // Sligs he can't take over (a security orb on their screen) that a flying Slig can get at: the one a spawner
    // makes is taken over from a cell of its screen where he isn't seen, flown to a place off each Slig's level
    // and its grenades thrown at them. Until one is dead nothing is crossed onto its floor near it
    // (FeatureKind::eDanger). (The Slig Barracks' path 1: "possess the flying Slig. Fly him upwards and blow up
    // the Sligs there".)
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind == EntityKind::eSlig && world.Switch(World::HazardSwitch(slig.mId)))
        {
            d.mStart.Set(Key::Switch(World::HazardSwitch(slig.mId)), 1);
        }
    }
    // Sligs he can't take over on a floor with no shadow, in a path with a boom machine: a grenade from it is
    // thrown onto the floor of each, from each stretch of floor there is a place to throw from on. Until one is
    // dead nothing is crossed onto its floor (FeatureKind::eDanger). (The Barracks' path 1: "From the shadows on
    // the far left, toss the grenade to the middle ledge... Stand on the middle ledge and toss it to the Slig at
    // the top".)
    for (const Entity& orb : world.mEntities)
    {
        if (orb.mKind == EntityKind::eSecurityOrb && orb.mGone)
        {
            d.mStart.Set(Key::Switch(World::HazardSwitch(orb.mId)), 1);
        }
    }
    // AO: a Slig on the floor under a trap door, with a boom machine in the path: a grenade thrown onto the door from by the
    // lever that opens it, and dropped onto the Slig's floor as it walks in under (TrapGrenadeTask). Zulag 2's path 3: the
    // Slig asleep at 2531 by the lift's lever under the claw of 2327, the trap door of 2425 and its lever of 2526.
    bool aoMachine = false;
    for (std::size_t k = 0; !nav.Input().mIsAe && k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        aoMachine = aoMachine || (world.mEntities[k].mKind == EntityKind::eRockSack && !world.mEntities[k].mGone &&
                                  static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
    }
    for (std::size_t fi = 0; aoMachine && fi < nav.Input().mFeatures.size(); fi++)
    {
        const NavFeature& trap = nav.Input().mFeatures[fi];
        if (trap.mKind != FeatureKind::eTrapDoor || trap.mSwitch <= 1)
        {
            continue;
        }
        const s32 trapX = (trap.mX1 + trap.mX2) / 2;
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch != trap.mSwitch || lever.mHalf != trap.mHalf)
            {
                continue;
            }
            bool faceLeft = false;
            const s32 use = UseNode(nav, lever, &faceLeft);
            if (use < 0 || std::abs(nav.Nodes()[use].mY - trap.mY1) > 20)
            {
                continue;
            }
            const NavNode& at = nav.Nodes()[use];
            const bool left = trapX < at.mX;
            s32 kind = -1;
            for (ThrowSpot::Kind k : {ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eDown})
            {
                const ThrowArc::Flight f = ThrowArc::Grenade(nav.Input(), at.mX, at.mY, at.mHalf, left, k);
                const ThrowArc::Point& end = f.mPoints.back();
                if (kind < 0 && end.mX >= trap.mX1 && end.mX <= trap.mX2 && std::abs(end.mY - at.mY) <= 6)
                {
                    kind = static_cast<s32>(k);
                }
            }
            for (const Entity& slig : kind >= 0 ? world.mEntities : NoneOf<Entity>())
            {
                const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
                const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
                if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mHalf != trap.mHalf || sy - trap.mY1 < 60 || sy - trap.mY1 > 160 ||
                    std::abs(sx - trapX) > 200 || d.mStart.Has({Key::Mud(slig.mId), 2}))
                {
                    continue;
                }
                DomainStep drop;
                drop.mKind = StepKind::eTrapGrenade;
                drop.mEntity = slig.mId;
                drop.mOther = lever.mId;
                drop.mEdge = use;
                // (the trap door's feature and the throw: fi * 16 + kind)
                drop.mTarget = static_cast<u32>(fi) * 16 + static_cast<u32>(kind);
                add("Drop a grenade through the trap door of " + std::to_string(trapX) + " on Slig#" + std::to_string(slig.mId), {regionFact(use), {Key::Mud(slig.mId), 0}},
                    {{Key::Mud(slig.mId), 2}, {Key::Switch(World::HazardSwitch(slig.mId)), 1}}, 700, drop);
                d.mActions.back().mSpend = {Key::kRocks, 1};
            }
        }
    }
    grenadeTargets = GrenadeTargets(nav.Input(), world);
    for (const GrenadeTarget& target : grenadeTargets)
    {
        const Entity* slig = world.Find(target.mSlig);
        std::set<s32> from;
        for (const GrenadeShot& shot : target.mShots)
        {
            const s32 node = slig ? nav.NodeAt(shot.mX, shot.mY, slig->mHalf, 12) : -1;
            if (node < 0 || !from.insert(d.mRegions[node]).second)
            {
                continue;
            }
            DomainStep toss;
            toss.mKind = StepKind::eGrenade;
            toss.mEntity = target.mSlig;
            toss.mEdge = node;
            // (from where he isn't seen before anywhere else)
            // (a security orb over that floor is not got with it: tried in the Barracks' path 7, where the one at
            // 450,40 hangs 40 to 60 over the floor the grenade went off on at 435 and was still there. The
            // walkthrough has it thrown "on the fifth beep", to go off in the air by the orb: not built.)
            // (AO: and it dead, which a lever it lies by waits on: Zulag 2's path 3, the lever of 3450)
            std::vector<Goap::Fact> blown{{Key::Switch(World::HazardSwitch(target.mSlig)), 1}};
            if (!nav.Input().mIsAe)
            {
                blown.push_back({Key::Mud(target.mSlig), 2});
            }
            add("Throw a grenade at Slig#" + std::to_string(target.mSlig) + " from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY), {regionFact(node)}, blown, shot.mHidden ? 400 : 600, toss);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
}

// A button for naked Sligs with one of them on its floor
void Domain::Builder::NakedSligButtons()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A button for naked Sligs with one of them on its floor: taken over from a cell of its screen that is not
    // on that floor, once no orb is over that screen. (The walkthrough of the Barracks' Slig bunks: "possess a
    // naked Slig, move him in front of the green button controlling the slam doors and hold up".)
    for (const Entity& button : world.mEntities)
    {
        s32 crawlerX = 0;
        if (button.mKind != EntityKind::eSligButton || button.mSwitch <= 1 || !CrawlerFor(nav.Input(), world, button, &crawlerX))
        {
            continue;
        }
        const s32 now = world.Switch(button.mSwitch);
        const s32 after = button.mOp == 0 ? 1 : button.mOp == 1 ? 0 : (now ? 0 : 1);
        if (now == after)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(crawlerX, button.mY2 - 5);
        std::vector<Goap::Fact> orbs;
        for (const Entity& orb : world.mEntities)
        {
            if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone && nav.CameraOf(orb.mX1, orb.mY1) == cam)
            {
                orbs.push_back({Key::Switch(World::HazardSwitch(orb.mId)), 1});
            }
        }
        std::set<s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf != button.mHalf || node.mHazard || std::abs(node.mY - button.mY2) <= 45 || nav.CameraOf(node.mX, node.mY - 5) != cam || !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            DomainStep press;
            press.mKind = StepKind::eCrawlerButton;
            press.mEntity = button.mId;
            press.mEdge = static_cast<s32>(n);
            std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::Switch(button.mSwitch), now}};
            pre.insert(pre.end(), orbs.begin(), orbs.end());
            add("Press SligButton#" + std::to_string(button.mId) + " sw" + std::to_string(button.mSwitch) + " with a naked Slig taken over from " + std::to_string(node.mX) + "," + std::to_string(node.mY), pre, {{Key::Switch(button.mSwitch), after}}, 900, press);
        }
    }
}

// The Glukkons about, and one a switch calls in that is not about yet (Zulag 1: the lever at 2400 calls one in
// at 2337, and again each time it dies)
std::vector<Domain::Builder::GlukkonSource> Domain::Builder::GlukkonSources() const
{
    std::vector<GlukkonSource> sources;
    for (const GlukkonAt& glukkon : mWorld.mGlukkons)
    {
        sources.push_back({glukkon.mX, glukkon.mY, glukkon.mHalf, glukkon.mPossessed, glukkon.mSpawnSwitch, glukkon.mOut});
    }
    for (const GlukkonSpawn& spawn : mWorld.mGlukkonSpawn)
    {
        bool about = false;
        for (const GlukkonAt& glukkon : mWorld.mGlukkons)
        {
            about = about || glukkon.mSpawnSwitch == spawn.mSwitch;
        }
        if (!about)
        {
            sources.push_back({spawn.mX, spawn.mY, spawn.mHalf, false, spawn.mSwitch, false});
        }
    }
    return sources;
}

void Domain::Builder::addForGlukkon(const GlukkonSource& glukkon, const std::string& what, const Goap::Fact& first, std::vector<Goap::Fact> needs, const std::vector<Goap::Fact>& gives, DomainStep step, bool takeOverInOther)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // (one a switch calls in: while that switch is on, which it is no more once it is dead)
    // (not the one he is in: it is here, whatever its switch. Zulag 9's third executive office: through the
    // teleporter the game had set 187 back to 0, and the plan was for another Glukkon.)
    // (nor one out already: a wheel that is on only while turned calls it in and goes off again. Zulag 14's at
    // 675,860.)
    if (glukkon.mSpawn > 1 && !glukkon.mPossessed && !glukkon.mOut)
    {
        needs.push_back({Key::Switch(glukkon.mSpawn), 1});
    }
    if (glukkon.mPossessed)
    {
        // (from where he stands in his trance: a step of his own first is the Glukkon let go of. The
        // Barracks' war room, planned as "off the ledge, then the last lock with the Glukkon".)
        std::vector<Goap::Fact> pre{first};
        if (mAbeNode >= 0)
        {
            pre.push_back(regionFact(mAbeNode));
        }
        pre.insert(pre.end(), needs.begin(), needs.end());
        add(what, pre, gives, 300, step);
        return;
    }
    const s32 cam = nav.CameraOf(glukkon.mX, glukkon.mY - 5);
    std::vector<Goap::Fact> pre{first};
    for (const Entity& orb : world.mEntities)
    {
        if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone && nav.CameraOf(orb.mX1, orb.mY1) == cam)
        {
            pre.push_back({Key::Switch(World::HazardSwitch(orb.mId)), 1});
        }
    }
    pre.insert(pre.end(), needs.begin(), needs.end());
    // (one a switch calls in: from off its floor, where it can be: that floor is its Sligs'. Zulag 1: from 2262,460
    // the second time, Abe was shot by the Slig that came down to the lift's floor.)
    std::vector<s32> order;
    for (s32 pass = 0; pass < 2; pass++)
    {
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const bool off = std::abs(nav.Nodes()[n].mY - glukkon.mY) > 40;
            if (glukkon.mSpawn <= 1 ? pass == 0 : off == (pass == 0))
            {
                order.push_back(static_cast<s32>(n));
            }
        }
    }
    const auto watchedAt = [&](const NavNode& node)
    {
        for (const SligAt& slig : world.mSligs)
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= 30 && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
            {
                return true;
            }
        }
        // (or one a spawner with its switch on drops onto that floor, out yet or not: lever 206 there)
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch > 1 && world.Switch(e.mSwitch) != 0 && e.mHalf == node.mHalf && e.mY2 < node.mY &&
                nav.CameraOf(e.CentreX(), node.mY - 5) == cam)
            {
                // (the first floor under where it drops, and no other: there, the floor at 1499, not the platform of
                // 1399 beside it)
                s32 land = -1;
                for (const NavNode& other : nav.Nodes())
                {
                    if (other.mHalf == node.mHalf && other.mY > e.mY2 && std::abs(other.mX - e.CentreX()) <= 13 && (land < 0 || other.mY < land))
                    {
                        land = other.mY;
                    }
                }
                if (land >= 0 && std::abs(node.mY - land) <= 30)
                {
                    return true;
                }
            }
        }
        return false;
    };
    bool anyClear = false;
    for (const NavNode& node : nav.Nodes())
    {
        anyClear = anyClear || (node.mHalf == glukkon.mHalf && !node.mHazard && nav.CameraOf(node.mX, node.mY - 5) == cam && !watchedAt(node));
    }
    std::set<s32> from;
    for (const s32 n : order)
    {
        const NavNode& node = nav.Nodes()[n];
        // (not from a lift's platform: his body rides it when the Glukkon has it worked, and the screen shown is
        // still the one he was taken from when he is himself again, as the game has it. Zulag 14: from 412,980 on
        // the lift of 46, he came to at 1400 with 780's screen up, where no chant took a Slig and no Mudokon heard.)
        if (node.mHalf != glukkon.mHalf || node.mHazard || node.mLiftStop >= 0 || nav.CameraOf(node.mX, node.mY - 5) != cam)
        {
            continue;
        }
        // (not from a floor an awake Slig walks on that screen, where there is somewhere else on it: the chant is
        // done in its sight. Zulag 9's second executive office: "pull the lever and immediately jump to the upper
        // platform. Possess the Glukkon"; he waited above for the Slig to leave the floor under him, for good.)
        if ((anyClear && watchedAt(node)) || !from.insert(mD.mRegions[n]).second)
        {
            continue;
        }
        if (takeOverInOther)
        {
            step.mOther = static_cast<u32>(n) + 1;
        }
        else
        {
            step.mEdge = static_cast<s32>(n);
        }
        std::vector<Goap::Fact> at{regionFact(static_cast<s32>(n))};
        at.insert(at.end(), pre.begin(), pre.end());
        add(what + " taken over from " + std::to_string(node.mX) + "," + std::to_string(node.mY), at, gives, 600, step);
    }
}

// A voice lock with a Glukkon on its floor
void Domain::Builder::VoiceLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<GlukkonSource> sources = GlukkonSources();
    // A voice lock with a Glukkon on its floor and nothing shut between them: walked into the lock's box, it says
    // what the lock wants said. (The walkthrough of the Barracks' war room: "possess General Dripik! Move him in
    // front of the Glukkon Phone, say "Hey", then "Do it"".)
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eVoiceLock || lock.mSwitch <= 1)
        {
            continue;
        }
        for (const GlukkonSource& glukkon : sources)
        {
            std::vector<Goap::Fact> needs;
            if (glukkon.mHalf != lock.mHalf || !GlukkonWay(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, lock, &needs, nullptr, nullptr, nullptr, glukkon.mSpawn > 1))
            {
                continue;
            }
            const s32 now = world.Switch(lock.mSwitch);
            DomainStep say;
            say.mKind = StepKind::eVoiceLock;
            say.mEntity = lock.mId;
            say.mEdge = -1;
            addForGlukkon(glukkon, "Answer VoiceLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with the Glukkon", {Key::Switch(lock.mSwitch), now}, needs, {{Key::Switch(lock.mSwitch), now ? 0 : 1}}, say);
        }
    }
    // A mine in the way that a Glukkon a switch calls in again is walked onto: gone with it, and the next one is
    // called in. ("At the end, have the Glukkon walk onto the mines, blowing one up in the process ... summon
    // another Glukkon. With him, follow the same path as the last and blow up the other mine by the lever.")
    for (const Entity& mine : world.mEntities)
    {
        if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mSwitch <= 1)
        {
            continue;
        }
        for (const GlukkonSource& glukkon : sources)
        {
            const s32 step = NavGraph::GridStep(glukkon.mHalf);
            std::vector<Goap::Fact> needs;
            if (glukkon.mSpawn <= 1 || glukkon.mHalf != mine.mHalf || !GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, mine.CentreX() - step / 2, mine.CentreX() + step / 2, mine.mY2, &needs, nullptr, nullptr, nullptr, true))
            {
                continue;
            }
            std::vector<Goap::Fact> pre;
            for (const Goap::Fact& need : needs)
            {
                if (need.mKey != Key::Switch(mine.mSwitch))
                {
                    pre.push_back(need);
                }
            }
            DomainStep walk;
            walk.mKind = StepKind::eVoiceLock;
            walk.mEntity = mine.mId;
            walk.mEdge = -1;
            addForGlukkon(glukkon, "Blow up Mine#" + std::to_string(mine.mId) + " with the Glukkon", {Key::Switch(mine.mSwitch), 0}, pre, {{Key::Switch(mine.mSwitch), 1}, {Key::Switch(glukkon.mSpawn), 0}}, walk);
        }
    }
    // A lift that one of them rides, brought to a stop by Abe riding it there (Key::LiftAt). ("With Abe, bring the
    // lift back down, climb back up via the yellow ledges to the left, and summon another Glukkon.")
    // (and any, where a lift is only where it is ridden to, NavInput::mLiftsStay: Scrabania's path 6, the lift of 4576
    // taken down to 1757 on the way back from the ring Mudokon, for the beast to be ridden up on later)
    // (and AE, a run that saves Mudokons: a lift a mover brought to a stop, ridden off since, is back there once he rides it
    // there. The Mines' path 4: the lift of 161 taken down to 1920 for the ring of the Slig's drills, and the way out from
    // the portal at 1812,1500 is onto its stop at 437,1500. Thought out again at 1062,1400 every rescue there was "the way
    // out needs it as it is", and he left #7008, #11006, #11007 and #14005.)
    if (!world.mGlukkonSpawn.empty() || nav.Input().mLiftsStay || (nav.Input().mIsAe && nav.Input().mSaves))
    {
        for (std::size_t i = 0; i < mEdges.size(); i++)
        {
            const NavEdge& e = mEdges[i];
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eLift || from.mLiftStop < 0 || to.mLiftStop < 0)
            {
                continue;
            }
            const NavFeature& stop = nav.Input().mFeatures[from.mLiftStop];
            if (!world.LiftAtStop(stop.mX1, stop.mX2, from.mY, stop.mA != 0))
            {
                continue;
            }
            DomainStep ride;
            ride.mKind = StepKind::eCross;
            ride.mEdge = static_cast<s32>(i);
            // (and gone from the stop it was at: it can't be at both. Paramonia's path 5: brought down to 2247 and then planned to be
            // stood on at 1782 still, for the drop from there to the ledge of the beast)
            std::vector<Goap::Fact> bring{regionFact(e.mFrom)};
            std::vector<u32> past;
            LiftPastSligs(nav, world, e, &past);
            for (const u32 slig : past)
            {
                bring.push_back({Key::Mud(slig), 2});
            }
            // (AO only: in AE, giving the stop it left 0 changed the planning in the Brewery's path 10 and the full run got stuck there)
            std::vector<Goap::Fact> gives{regionFact(e.mTo), {Key::LiftAt(to.mLiftStop), 1}};
            if (GetGameType() == GameType::eAo)
            {
                gives.push_back({Key::LiftAt(from.mLiftStop), 0});
            }
            add("Bring the lift from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " to " + std::to_string(to.mX) + "," + std::to_string(to.mY), bring,
                gives, 150 + e.mCost, ride);
        }
    }
}

// A trap door that shuts by itself
void Domain::Builder::TimedTrapDoors()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A trap door that shuts by itself and puts its switch back (TrapDoor.cpp: open for its stay-open time, 60
    // frames in FeeCo's path 9): what it opens is not a thing to cross some time after its lever, but at once,
    // by the quickest way, as one thing to do. ("Pull the lever before climbing back up. You have to run to make
    // it through the trapdoor in time.")
    {
        std::set<s32> timed;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            // (AE's: AO's trap doors all shut by themselves, 20 frames on, and are got through as they were)
            if (nav.Input().mIsAe && f.mKind == FeatureKind::eTrapDoor && f.mB > 0 && f.mSwitch > 1)
            {
                timed.insert(f.mSwitch);
            }
        }
        // (those a lever opens: one that a zone he walks into opens is crossed as it was. The Barracks' path
        // 14 has both.)
        // (AE, in a run that saves Mudokons: or one a lever opens through the switches it sets going, of which the door's
        // is not the first. The Mines' path 4, Secret 6: the lever at 3587,720 sets 170, which opens the trap door of 172
        // at 3450 for a while: "pull the lever and run into the gap yourself to join them". Its timer turns the door's
        // switch over, whichever way the lever goes: the door has put that back as it shut, and the planned value of a
        // switch that follows another is not what it is by then.)
        const bool anyEffect = mSaves && nav.Input().mIsAe;
        const auto opensIt = [anyEffect](const Goap::Action& a, s32 sw, s32 value, bool anyValue)
        {
            for (std::size_t k = 0; k < a.mEffects.size() && (k == 0 || anyEffect); k++)
            {
                if (a.mEffects[k].mKey == Key::Switch(sw) && (anyValue || k > 0 || a.mEffects[k].mValue == value))
                {
                    return true;
                }
            }
            return false;
        };
        for (auto it = timed.begin(); it != timed.end();)
        {
            bool lever = false;
            for (const Goap::Action& a : d.mActions)
            {
                lever = lever || (d.mSteps[a.mTag].mKind == StepKind::eUse && opensIt(a, *it, 0, true));
            }
            it = lever ? std::next(it) : timed.erase(it);
        }
        std::vector<Goap::Action> through;
        for (std::size_t i = 0; !timed.empty() && i < d.mActions.size();)
        {
            const DomainStep& step = d.mSteps[d.mActions[i].mTag];
            s32 sw = 0;
            s32 open = 0;
            if (step.mKind == StepKind::eCross && step.mEdge >= 0 && nav.Condition(nav.Edges()[step.mEdge], &sw, &open) && timed.count(sw) != 0 && world.Switch(sw) != open)
            {
                through.push_back(d.mActions[i]);
                d.mActions.erase(d.mActions.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            i++;
        }
        const std::size_t count = d.mActions.size();
        std::map<s32, std::vector<s32>> fromLever;
        for (const Goap::Action& cross : through)
        {
            const DomainStep crossStep = d.mSteps[cross.mTag];
            s32 sw = 0;
            s32 open = 0;
            nav.Condition(nav.Edges()[crossStep.mEdge], &sw, &open);
            for (std::size_t i = 0; i < count; i++)
            {
                const Goap::Action lever = d.mActions[i];
                const DomainStep leverStep = d.mSteps[lever.mTag];
                if (leverStep.mKind != StepKind::eUse || !opensIt(lever, sw, open, false))
                {
                    continue;
                }
                // (from where the lever is pulled to where the crossing starts by some way at all: the Mines' path 7,
                // the lever of 106 on the walkway at 1237,640 over a trap door that only the Mudokons' floor under it
                // comes to, planned as his way down to their wheels)
                const Entity* leverEntity = world.Find(leverStep.mEntity);
                const s32 leverNode = leverEntity ? UseNode(nav, *leverEntity, nullptr) : -1;
                if (leverNode >= 0)
                {
                    auto known = fromLever.find(leverNode);
                    if (known == fromLever.end())
                    {
                        known = fromLever.emplace(leverNode, nav.CostsFrom(leverNode, [](const NavEdge& e)
                                                                          { return e.mCost; }))
                                    .first;
                    }
                    if (known->second[nav.Edges()[crossStep.mEdge].mFrom] < 0)
                    {
                        continue;
                    }
                }
                std::vector<Goap::Fact> pre = lever.mPre;
                for (const Goap::Fact& fact : cross.mPre)
                {
                    if (fact.mKey != Key::kRegion && fact.mKey != Key::Switch(sw))
                    {
                        pre.push_back(fact);
                    }
                }
                DomainStep both;
                both.mKind = StepKind::eTimedDoor;
                both.mEntity = leverStep.mEntity;
                both.mEdge = crossStep.mEdge;
                // (the value the lever is used for: its own switch's, the door's where that is the first)
                both.mOther = static_cast<u32>(lever.mEffects[0].mValue);
                add(lever.mName + " and at once " + cross.mName, pre, cross.mEffects, lever.mCost + cross.mCost, both);
            }
        }
    }
}

// Slogs awake on a stretch of floor, in a level with bones
void Domain::Builder::SlogPens()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::map<u32, FleechLure>& lures = mLures;
    // Slogs that are awake on a stretch of floor, in a level with bones (GameView's MarkSlogPens): a bone thrown
    // onto it from a cell over it. From 50 or more over their floor: a Slog that can't get at him goes for a bone
    // at once, one he stands by has him first. Where the bone comes to lie is known before it is thrown (ThrowArc:
    // a bone flies as a rock does).
    {
        for (const World::SlogFloor& floor : world.mSlogFloors)
        {
            d.mStart.Set(Key::Switch(floor.mSwitch), world.Switch(floor.mSwitch));
        }
        // A stretch (x1..x2 of the floor at floorY) that is come onto along the floor only from some region: through
        // a tunnel, say. A bone thrown onto it from over it is no use from there: he would have to get down and
        // round to it, and the Slogs come out to where he is as well as he gets in. The bones are thrown away from
        // the stretch, onto the floor of the screen he stands on, from a cell out of their reach in that region or
        // in one with a way down into it; he waits by the way in while they eat, and goes as they start on the
        // last (FeedAwayTask). pen: its Slogs wait where the map put them until they are drawn out after him
        // first. Gives back the regions this is so for. (Terminal 4: "Go across the top into the cage on the left
        // to get the Sloggie to chase you back to the previous screen. Throw another bone and roll through the
        // tunnel".)
        // (the regions the last call made its actions for)
        std::set<s32> served;
        // (and whether the stretch it was for has any way down onto it from over it)
        bool overAny = false;
        const auto away = [&](s32 x1, s32 x2, s32 floorY, bool half, s32 eats, const std::vector<Goap::Fact>& gives, const Entity* pen)
        {
            std::set<s32> above;
            std::map<s32, s32> along;
            const auto on = [&](const NavNode& node)
            {
                return node.mHalf == half && node.mX >= x1 && node.mX <= x2 && std::abs(node.mY - floorY) <= 10;
            };
            for (std::size_t i = 0; i < nav.Edges().size(); i++)
            {
                const NavEdge& edge = nav.Edges()[i];
                const NavNode& to = nav.Nodes()[edge.mTo];
                const NavNode& fromNode = nav.Nodes()[edge.mFrom];
                if (!on(to) || on(fromNode) || fromNode.mHalf != half)
                {
                    continue;
                }
                if (fromNode.mY <= floorY - 50)
                {
                    above.insert(d.mRegions[edge.mFrom]);
                }
                else if (std::abs(fromNode.mY - floorY) <= 10 && d.mRegions[edge.mFrom] != d.mRegions[edge.mTo])
                {
                    along[d.mRegions[edge.mFrom]] = edge.mFrom;
                }
            }
            std::set<s32> round;
            served.clear();
            overAny = !above.empty();
            if (pen)
            {
                d.mStart.Set(Key::SlogsOut(pen->mId), world.SlogsOut(*pen) ? 1 : 0);
            }
            for (const auto& way : along)
            {
                if (above.count(way.first) != 0)
                {
                    continue;
                }
                // (the regions he can throw from: that one, and those with a way down into it)
                std::set<s32> stands{way.first};
                for (const NavEdge& edge : nav.Edges())
                {
                    if (d.mRegions[edge.mTo] == way.first && nav.Nodes()[edge.mFrom].mY <= nav.Nodes()[edge.mTo].mY - 50 && std::abs(nav.Nodes()[edge.mTo].mY - floorY) <= 10 && above.count(d.mRegions[edge.mFrom]) == 0)
                    {
                        stands.insert(d.mRegions[edge.mFrom]);
                    }
                }
                round.insert(stands.begin(), stands.end());
                const NavNode& in = nav.Nodes()[way.second];
                const s32 penCam = nav.CameraOf((x1 + x2) / 2, floorY - 5);
                const s32 camW = nav.Input().mCamW;
                s32 drawAt = -1;
                s32 throwAt = -1;
                s32 throwMargin = 0;
                u32 throwAim = 0;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& node = nav.Nodes()[n];
                    if (stands.count(d.mRegions[n]) == 0 || node.mHalf != half || node.mHazard || node.mLow || node.mY > floorY - 50 || node.mY < floorY - 200)
                    {
                        continue;
                    }
                    // (drawn out from over their own screen: his voice reaches them there)
                    if (nav.CameraOf(node.mX, node.mY - 5) == penCam && (drawAt < 0 || std::abs(node.mX - in.mX) < std::abs(nav.Nodes()[drawAt].mX - in.mX)))
                    {
                        drawAt = static_cast<s32>(n);
                    }
                    // The bone as far from the way in as it goes on his screen, off the stretch: what he has is the
                    // time they take to it from under him, to eat it, and from it to the way in, less his own way
                    // there
                    const s32 left = camW > 0 ? (node.mX / camW) * camW : node.mX - 300;
                    for (s32 far = 300; far >= 100; far -= 50)
                    {
                        const auto off = [&](s32 downX)
                        {
                            return (downX < x1 - 30 || downX > x2 + 30) && std::abs(downX - in.mX) >= far;
                        };
                        u32 aim = 0;
                        s32 frames = 0;
                        s32 downX = 0;
                        if (BoneThrow(nav, static_cast<s32>(n), left, left + (camW > 0 ? camW - 1 : 600), floorY, aim, frames, &downX, off))
                        {
                            // (a Slog runs some six pixels a frame; his way is the graph's, off the stretch)
                            const s32 theirs = std::abs(downX - node.mX) / 6 + eats + std::abs(downX - in.mX) / 6;
                            std::vector<s32> route;
                            s32 his = 0;
                            const NavGraph::EdgeCost plain = [&](const NavEdge& e) -> s32
                            {
                                return on(nav.Nodes()[e.mTo]) ? -1 : std::max(1, e.mCost);
                            };
                            if (!nav.FindPath(static_cast<s32>(n), way.second, plain, route, &his))
                            {
                                break;
                            }
                            if (throwAt < 0 || theirs - his > throwMargin)
                            {
                                throwAt = static_cast<s32>(n);
                                throwMargin = theirs - his;
                                throwAim = aim;
                            }
                            break;
                        }
                    }
                }
                if ((pen && drawAt < 0) || throwAt < 0)
                {
                    continue;
                }
                const std::string where = " the Slogs' floor at " + std::to_string(x1) + ".." + std::to_string(x2) + "," + std::to_string(floorY);
                std::vector<Goap::Fact> pre{regionFact(throwAt)};
                if (pen)
                {
                    DomainStep draw;
                    draw.mKind = StepKind::eDrawSlogs;
                    draw.mEntity = pen->mId;
                    draw.mEdge = drawAt;
                    add("Draw the Slogs out of" + where + " from " + std::to_string(nav.Nodes()[drawAt].mX) + "," + std::to_string(nav.Nodes()[drawAt].mY), {regionFact(drawAt), {Key::SlogsOut(pen->mId), 0}}, {{Key::SlogsOut(pen->mId), 1}}, 150, draw);
                    pre.push_back({Key::SlogsOut(pen->mId), 1});
                }
                // Where he waits by the way in, on his feet and off the stretch: the cell the way in starts from, or
                // the first one back from it that he can stand in (a tunnel's own cells are low)
                s32 waitAt = way.second;
                for (s32 back = 0; back < 6 && nav.Nodes()[waitAt].mLow; back++)
                {
                    s32 next = -1;
                    for (s32 k = 0; k < nav.Nodes()[waitAt].mEdgeCount; k++)
                    {
                        const NavEdge& e = nav.Edges()[nav.Nodes()[waitAt].mFirstEdge + k];
                        const NavNode& to = nav.Nodes()[e.mTo];
                        if ((e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && std::abs(to.mY - floorY) <= 10 && std::abs(to.mX - (x1 + x2) / 2) > std::abs(nav.Nodes()[waitAt].mX - (x1 + x2) / 2))
                        {
                            next = e.mTo;
                        }
                    }
                    if (next < 0)
                    {
                        break;
                    }
                    waitAt = next;
                }
                DomainStep feed;
                feed.mKind = StepKind::eFeedAway;
                feed.mEntity = pen ? pen->mId : 0;
                feed.mEdge = throwAt;
                feed.mOther = throwAim | (static_cast<u32>(waitAt) << 8);
                add("Throw a bone away from" + where + " from " + std::to_string(nav.Nodes()[throwAt].mX) + "," + std::to_string(nav.Nodes()[throwAt].mY), pre, gives, 250, feed);
                served.insert(stands.begin(), stands.end());
                // (two of them: FeedAwayTask. On one, where one is all he has and a sack gives nothing until it is
                // gone: the dearer way.)
                d.mActions.back().mSpend = {Key::kRocks, 2};
                add("Throw a bone away from" + where + " from " + std::to_string(nav.Nodes()[throwAt].mX) + "," + std::to_string(nav.Nodes()[throwAt].mY) + " (the last)", pre, gives, 900, feed);
                d.mActions.back().mSpend = {Key::kRocks, 1};
            }
            return round;
        };
        std::set<std::pair<s32, s32>> pens;
        for (const Entity& slog : world.mEntities)
        {
            // (as things stand: a bone lies there, or the Slog is no more)
            if (slog.mKind == EntityKind::eSlog && world.Switch(slog.mSwitch) != 0)
            {
                d.mStart.Set(Key::Switch(slog.mSwitch), 1);
            }
            if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[3] <= slog.mInputs[2] || !pens.insert({slog.mInputs[2], slog.mInputs[4]}).second)
            {
                continue;
            }
            const s32 x1 = slog.mInputs[2];
            const s32 x2 = slog.mInputs[3];
            const s32 floorY = slog.mInputs[4];
            std::vector<Goap::Fact> fed;
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind == EntityKind::eSlog && other.mInputs[2] == x1 && other.mInputs[3] == x2 && other.mInputs[4] == floorY)
                {
                    fed.push_back({Key::Switch(other.mSwitch), 1});
                }
            }
            struct Way final
            {
                s32 mFrames = 0;
                s32 mNode = -1;
                DomainStep mStep;
                std::string mWhere;
            };
            std::map<s32, Way> quickest;
            std::map<std::pair<u32, s32>, Way> lures;
            // The cells he goes down onto their floor from
            std::vector<s32> entries;
            for (const NavEdge& edge : nav.Edges())
            {
                const NavNode& to = nav.Nodes()[edge.mTo];
                const NavNode& fromNode = nav.Nodes()[edge.mFrom];
                if (to.mHalf == slog.mHalf && to.mX >= x1 && to.mX <= x2 && std::abs(to.mY - floorY) <= 10 && fromNode.mY <= floorY - 50)
                {
                    entries.push_back(edge.mFrom);
                }
            }
            const std::set<s32> roundRegions = away(x1, x2, floorY, slog.mHalf, slog.mInputs[0], fed, &slog);
            const std::set<s32> awayRegions = served;
            // (only a stretch with no way down onto it from anywhere: one with a ledge over it is fed from the ledge.
            // Terminal 4's long floor was thrown at from its own level otherwise, seven deaths.)
            const bool noLedge = !overAny;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                // From their own floor, a cell or two short of the stretch, where it is come onto along the floor only
                // and there is nowhere over it to draw them out from: the bone lies on their screen when he comes
                // onto it. (Bonewerkz' path 2, the three behind the slam door by the last door: "Throw down the
                // bone, then step on the pressure plate. Hurry up and go through the door before the Slogs finish
                // their snack.")
                const bool level = noLedge && roundRegions.count(d.mRegions[n]) != 0 && awayRegions.count(d.mRegions[n]) == 0 && node.mHalf == slog.mHalf && !node.mHazard && !node.mLow && std::abs(node.mY - floorY) <= 10 &&
                                   (node.mX < x1 || node.mX > x2) && node.mX >= x1 - 3 * NavGraph::GridStep(node.mHalf) && node.mX <= x2 + 3 * NavGraph::GridStep(node.mHalf);
                // (from the stretch's screen or the one next to it: a bone flies on over a screen's edge)
                if (!level && (node.mHalf != slog.mHalf || node.mHazard || node.mLow || node.mY > floorY - 50 || node.mY < floorY - 200 || node.mX < x1 - 100 || node.mX > x2 + 100))
                {
                    continue;
                }
                // (the Slogs come as near him as their stretch lets them)
                const s32 slogsAt = std::max(x1, std::min(x2, node.mX));
                // (and from there to where he goes down to them: the bone is not there for long)
                s32 walk = 0;
                if (!entries.empty())
                {
                    walk = 1000000;
                    for (const s32 entry : entries)
                    {
                        walk = d.mRegions[entry] == d.mRegions[n] ? std::min(walk, std::abs(nav.Nodes()[entry].mX - node.mX) / 3) : walk;
                    }
                    walk = walk == 1000000 ? 0 : walk;
                }
                u32 aim = 0;
                s32 frames = 0;
                // (not from a region that comes onto the stretch along the floor only: see above)
                const bool round = roundRegions.count(d.mRegions[n]) != 0;
                if (level ? BoneThrow(nav, static_cast<s32>(n), x1, x2, floorY, aim, frames, nullptr, nullptr, true, &world) : !round && BoneThrow(nav, static_cast<s32>(n), x1, x2, floorY, aim, frames, nullptr, nullptr, false, &world))
                {
                    DomainStep feed;
                    feed.mKind = StepKind::eFeedSlogs;
                    feed.mEntity = slog.mId;
                    feed.mEdge = static_cast<s32>(n);
                    feed.mOther = aim;
                    auto best = quickest.find(d.mRegions[n]);
                    if (best == quickest.end() || frames + walk < best->second.mFrames)
                    {
                        quickest[d.mRegions[n]] = {frames + walk, static_cast<s32>(n), feed, " the Slogs at " + std::to_string(x1) + ".." + std::to_string(x2) + "," + std::to_string(floorY) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY)};
                    }
                }
                // A plate on their floor that anything stepping on it sets, between where they are and where
                // the bone comes down: they go over it for the bone. (FeeCo's path 9: "Toss a bone through the
                // electric wall; the Sloggie will walk over the pressure plate that turns it off." A bone goes
                // through an electric wall.) The bone is eaten by the time he is there: this gives the plate's
                // switch, not the Slogs fed.
                for (const Entity& plate : world.mEntities)
                {
                    const s32 px = plate.CentreX();
                    if (plate.mKind != EntityKind::eFootSwitch || plate.mGone || plate.mInputs[0] != 1 || plate.mOp != 0 || plate.mSwitch <= 1 || world.Switch(plate.mSwitch) != 0 || plate.mHalf != slog.mHalf || px < x1 || px > x2 ||
                        std::abs(plate.mY2 - floorY) > 30 || std::abs(px - slogsAt) < 25)
                    {
                        continue;
                    }
                    const auto past = [px, slogsAt](s32 downX)
                    {
                        return (px - slogsAt) * (downX - px) > 0 && std::abs(downX - px) >= 25;
                    };
                    if (BoneThrow(nav, static_cast<s32>(n), x1, x2, floorY, aim, frames, nullptr, past))
                    {
                        DomainStep lure;
                        lure.mKind = StepKind::eFeedSlogs;
                        lure.mEntity = slog.mId;
                        lure.mEdge = static_cast<s32>(n);
                        lure.mOther = aim | (static_cast<u32>(plate.mSwitch) << 8);
                        auto was = lures.find({plate.mId, d.mRegions[n]});
                        if (was == lures.end() || frames < was->second.mFrames)
                        {
                            lures[{plate.mId, d.mRegions[n]}] = {frames, static_cast<s32>(n), lure, " the Slogs at " + std::to_string(x1) + ".." + std::to_string(x2) + "," + std::to_string(floorY) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY)};
                        }
                    }
                }
            }
            for (const auto& entry : quickest)
            {
                add("Throw a bone to" + entry.second.mWhere, {regionFact(entry.second.mNode)}, fed, 250, entry.second.mStep);
                // (with them after him he is not down there and back on one: another as he lands, and one more for
                // what he has to do there. "Throw another bone so that you'll have time to pull the lever and get
                // back up.")
                // (what he has, where that is less: "Throw down your last bone and run to the exit")
                d.mActions.back().mSpend = {Key::kRocks, world.SlogsOut(slog) ? std::max(1, std::min(3, world.mRocks)) : 1};
            }
            for (const auto& entry : lures)
            {
                const Entity* plate = world.Find(entry.first.first);
                const std::vector<Goap::Fact> gives{{Key::Switch(plate->mSwitch), 1}};
                add("Throw a bone past FootSwitch#" + std::to_string(plate->mId) + " sw" + std::to_string(plate->mSwitch) + " for" + entry.second.mWhere, {regionFact(entry.second.mNode), {Key::Switch(plate->mSwitch), 0}}, gives, 300, entry.second.mStep);
                d.mActions.back().mSpend = {Key::kRocks, 1};
            }
        }
        // The stretches no Slog starts on: with Slogs after him, come onto along the floor from their own stretch
        for (const World::SlogFloor& floor : world.mSlogFloors)
        {
            // (its own only: he waits by the way onto it, which is no use for what he has to do elsewhere)
            const std::vector<Goap::Fact> gives{{Key::Switch(floor.mSwitch), 1}};
            away(floor.mX1, floor.mX2, floor.mFloorY, floor.mHalf, 55, gives, nullptr);
        }
    }
}

// A Slog on a stretch of floor that a gate (a slam door) opens onto, with a lever or ring of that gate's on the far
// side: whatever he does out there past the gate's own ways and lever is done with the gate shut behind him. A bone
// keeps a Slog a while only: then it comes after him, through the gate and on wherever he went. (Zulag 7: "pull the
// ring as soon as the Slog goes for the second bone, trapping him behind the slamdoor". Fed and left, the first
// came down the shaft of the lift at 1187 after him.)
void Domain::Builder::PenGates()
{
    const NavGraph& nav = mNav;
    Domain& d = mD;
    std::set<std::tuple<s32, s32, s32>> seen;
    for (const Entity& slog : mWorld.mEntities)
    {
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[3] <= slog.mInputs[2] || !seen.insert({slog.mInputs[2], slog.mInputs[3], slog.mInputs[4]}).second)
        {
            continue;
        }
        const s32 x1 = slog.mInputs[2];
        const s32 x2 = slog.mInputs[3];
        const s32 floorY = slog.mInputs[4];
        std::set<s32> inside;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf == slog.mHalf && node.mX >= x1 && node.mX <= x2 && std::abs(node.mY - floorY) <= 10)
            {
                inside.insert(d.mRegions[n]);
            }
        }
        // The gates: barriers that are solid, of a switch, crossed from the stretch's regions
        const auto gateOf = [&nav](const NavEdge& e, s32& sw, s32& open)
        {
            if (!nav.Condition(e, &sw, &open) || sw <= 1)
            {
                return false;
            }
            for (const s32 f : {e.mFeature, e.mFence})
            {
                if (f >= 0 && nav.Input().mFeatures[f].mKind == FeatureKind::eBarrier && nav.Input().mFeatures[f].mSolid && !nav.Input().mFeatures[f].mBeam && nav.Input().mFeatures[f].mSwitch == sw)
                {
                    return true;
                }
            }
            return false;
        };
        std::map<s32, s32> gates;
        for (const NavEdge& e : mEdges)
        {
            s32 sw = 0;
            s32 open = 0;
            if (gateOf(e, sw, open) && (inside.count(d.mRegions[e.mFrom]) != 0 || inside.count(d.mRegions[e.mTo]) != 0) && d.mRegions[e.mFrom] != d.mRegions[e.mTo])
            {
                gates[sw] = open;
            }
        }
        for (const auto& gate : gates)
        {
            const s32 sw = gate.first;
            const Goap::Fact shut{Key::Switch(sw), gate.second == 0 ? 1 : 0};
            // (the regions out past it: by its own crossings only)
            std::set<s32> out;
            bool grew = true;
            while (grew)
            {
                grew = false;
                for (const NavEdge& e : mEdges)
                {
                    s32 esw = 0;
                    s32 open = 0;
                    const s32 from = d.mRegions[e.mFrom];
                    const s32 to = d.mRegions[e.mTo];
                    if (gateOf(e, esw, open) && esw == sw && (inside.count(from) != 0 || out.count(from) != 0) && inside.count(to) == 0 && out.insert(to).second)
                    {
                        grew = true;
                    }
                }
            }
            // (shut from out there)
            bool lever = false;
            for (const Goap::Action& a : d.mActions)
            {
                const DomainStep& step = d.mSteps[a.mTag];
                lever = lever || (step.mKind == StepKind::eUse && std::find(a.mEffects.begin(), a.mEffects.end(), shut) != a.mEffects.end() &&
                                  std::any_of(a.mPre.begin(), a.mPre.end(), [&out](const Goap::Fact& f) { return f.mKey == Key::kRegion && out.count(f.mValue - 1) != 0; }));
            }
            if (!lever)
            {
                continue;
            }
            for (Goap::Action& a : d.mActions)
            {
                const DomainStep& step = d.mSteps[a.mTag];
                const bool there = std::any_of(a.mPre.begin(), a.mPre.end(), [&out](const Goap::Fact& f) { return f.mKey == Key::kRegion && out.count(f.mValue - 1) != 0; });
                const bool ofGate = std::any_of(a.mPre.begin(), a.mPre.end(), [sw](const Goap::Fact& f) { return f.mKey == Key::Switch(sw); }) ||
                                    std::any_of(a.mEffects.begin(), a.mEffects.end(), [sw](const Goap::Fact& f) { return f.mKey == Key::Switch(sw); });
                if (!there || ofGate)
                {
                    continue;
                }
                if (step.mKind == StepKind::eCross && step.mEdge >= 0 && step.mEdge < static_cast<s32>(mEdges.size()))
                {
                    s32 esw = 0;
                    s32 open = 0;
                    const NavEdge& e = mEdges[step.mEdge];
                    if (inside.count(d.mRegions[e.mTo]) != 0 || (gateOf(e, esw, open) && esw == sw))
                    {
                        continue;
                    }
                }
                a.mPre.push_back(shut);
            }
        }
    }
}

// A lever a Mudokon stands a cell from, under a security orb: hello and work, said from its screen, and it pulls
// it. (Zulag 9's first screen: "Tell the Mudokon to 'Work' the lever, then hop off the edge of your platform".)
void Domain::Builder::MudLevers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind != EntityKind::eMudokon || mud.mGone || mud.mBlind || SickForNow(nav, world, mud) || AngryWorker(mud) || mud.mFollowing)
        {
            continue;
        }
        const s32 mx = mud.CentreX();
        const s32 cell = NavGraph::GridStep(mud.mHalf);
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mHalf != mud.mHalf || world.Switch(lever.mSwitch) != 0 || std::abs(lever.mY2 - mud.mY2) > 30)
            {
                continue;
            }
            const bool beside = (mx + cell >= lever.mX1 && mx + cell <= lever.mX2) || (mx - cell >= lever.mX1 && mx - cell <= lever.mX2);
            if (!beside)
            {
                continue;
            }
            const s32 cam = nav.CameraOf(mx, mud.mY2 - 5);
            // (where a security orb watches the lever: Abe at it is zapped, a Mudokon is not. Elsewhere he pulls it
            // himself.)
            bool orb = false;
            for (const Entity& e : world.mEntities)
            {
                orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5));
            }
            if (!orb)
            {
                continue;
            }
            std::set<s32> regions;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                // (within two cells of it: a Mudokon that listens does as it is told only with him that near, else it
                // comes over to him. Mudokon.cpp, Brain_4_ListeningToAbe: VIsObjNearby(two grid sizes))
                if (nav.CameraOf(node.mX, node.mY - 5) == cam && node.mHalf == mud.mHalf && !node.mHazard && std::abs(node.mX - mx) <= 2 * cell && std::abs(node.mY - mud.mY2) <= 70 && regions.insert(d.mRegions[n]).second)
                {
                    DomainStep step;
                    step.mKind = StepKind::eMudLever;
                    step.mEntity = mud.mId;
                    step.mOther = lever.mId;
                    add("Have Mudokon#" + std::to_string(mud.mId) + " work Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY),
                        {regionFact(static_cast<s32>(n)), {Key::Mud(mud.mId), 0}, {Key::Switch(lever.mSwitch), 0}}, {{Key::Switch(lever.mSwitch), 1}}, 100, step);
                }
            }
        }
    }
}

// A lever an awake Slig stands guard over for good: its beat all on the lever's screen, by the lever's floor, with a
// security orb there (no chanting it over: the orb zaps him as he chants). Pulled, he is shot: not while it is about.
// (Zulag 9's first screen: lever 174 by the Slig of 512..576 under the orb at 565,374. Tried for want of anything
// else, he was shot there each time.)
// A Glukkon on the screen cam, or about to be: one that is about, or one that a switch on calls in there (or the
// switch "calling" is about to be set). A chant there takes it before any Slig, Abe::FindObjectToPossess.
static bool GlukkonOn(const NavGraph& nav, const World& world, s32 cam, s32 calling)
{
    for (const GlukkonAt& g : world.mGlukkons)
    {
        if (!g.mPossessed && nav.CameraOf(g.mX, g.mY - 5) == cam)
        {
            return true;
        }
    }
    for (const GlukkonSpawn& spawn : world.mGlukkonSpawn)
    {
        if (spawn.mSwitch > 1 && (world.Switch(spawn.mSwitch) != 0 || spawn.mSwitch == calling) && nav.CameraOf(spawn.mX, spawn.mY - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

void Domain::Builder::GuardedLevers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::map<u32, std::vector<u32>> guarded;
    // (and of those, the lever on the beat of one Slig with a shadow beside it: pulled from there behind its back,
    // BackPullTask)
    std::map<u32, std::pair<u32, s32>> behind;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mGone)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        // (or a Glukkon there: the chant takes it, not the Slig, Abe::FindObjectToPossess. Zulag 9's third executive
        // office, the lever of 189 on the beat of the Slig at 1612..1762: "Possess the Glukkon, then ... tell a Slig
        // below to "C'mere" and "Do it" to pull the lever below.")
        const bool glukkon = GlukkonOn(nav, world, cam, 0);
        if (!orb && !glukkon)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            // (the lever on its beat itself: one beside the beat is pulled as it walks off, ClearSligTask's sortie)
            // (or, with no beat known for it, one that stands right by the lever: Zulag 9's sixth level, the Slig
            // kept between two enemy stoppers at 587 beside the lever of 178)
            const s32 sx = slig.CentreX();
            const bool byIt = slig.mBeatMax <= slig.mBeatMin && std::abs(sx - lever.CentreX()) <= 75 && nav.CameraOf(sx, slig.mY2 - 5) == cam;
            // (asleep or not, the one right by it: the pull wakes it)
            // (one a spawner over that floor has let out too, its switch on: whether it is down yet or not, it
            // walks the floor it drops onto. There, the one 187 lets out with the Glukkon.)
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch > 1 && world.Switch(slig.mSwitch) != 0)
            {
                if (slig.mHalf == lever.mHalf && slig.mY2 < lever.mY2 && nav.CameraOf(sx, lever.mY2 - 5) == cam && std::abs(sx - lever.CentreX()) <= 200)
                {
                    guarded[lever.mId].push_back(slig.mId);
                }
                continue;
            }
            // (nor one on the far side of a gate that this lever shuts, between it and the lever: shut, it keeps it
            // off. FeeCo's Executive Offices, the lever of 17 by the slam door at 1975 with the two Sligs beyond it,
            // "pull it, all while the Sligs are at the left side, raising a slamdoor to prevent them from shooting you")
            bool shutOff = false;
            const s32 slx = slig.mLive ? slig.mLiveX : sx;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 gx = (f.mX1 + f.mX2) / 2;
                // (where it is now or where its beat takes it: the way to the lever is timed for it to be beyond)
                const s32 farX = lever.CentreX() > gx ? std::min(slx, slig.mBeatMax > slig.mBeatMin ? slig.mBeatMin : slx) : std::max(slx, slig.mBeatMax > slig.mBeatMin ? slig.mBeatMax : slx);
                shutOff = shutOff || (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch == lever.mSwitch && f.mHalf == lever.mHalf && std::abs(f.mY2 - lever.mY2) <= 40 && world.Switch(f.mSwitch) == (f.mStartClosed ? 1 : 0) &&
                                      gx > std::min(farX, lever.CentreX()) && gx < std::max(farX, lever.CentreX()));
            }
            if (shutOff)
            {
                continue;
            }
            // (the Glukkon there is for those a spawner lets out, above: a Slig of the map's under it is taken over
            // or got by as it was)
            // (on its floor: half as far at half scale. Zulag 4's second part, the Sligs on the ledge at 329 over the
            // lever of 172 at 369, "Sneak to the lever and pull it, then sneak back a bit and hoist up to each ledge
            // as they turn away")
            if (orb && slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && (slig.mState != 1 || byIt) && slig.mHalf == lever.mHalf && std::abs(slig.mY2 - lever.mY2) <= (lever.mHalf ? 20 : 40) &&
                (byIt || (slig.mBeatMax > slig.mBeatMin && nav.CameraOf(slig.mBeatMin, slig.mY2 - 5) == cam && nav.CameraOf(slig.mBeatMax, slig.mY2 - 5) == cam && lever.mX2 >= slig.mBeatMin && lever.mX1 <= slig.mBeatMax)))
            {
                guarded[lever.mId].push_back(slig.mId);
                // (a shadow a cell or two from where it is pulled, on its floor, with the beat going on past the lever
                // away from it: FeeCo's Executive Offices, the lever of 14 on the beat at 1725..1800 of the Slig above
                // the teleporter, "When the top Slig turns away, sneak ahead one step, pull the lever, turn and sneak
                // back one step, all before he turns back around")
                const s32 use = UseNode(nav, lever, nullptr);
                const s32 cell = NavGraph::GridStep(lever.mHalf);
                for (std::size_t n = 0; !byIt && use >= 0 && n < nav.Nodes().size(); n++)
                {
                    const NavNode& shade = nav.Nodes()[n];
                    const NavNode& at = nav.Nodes()[use];
                    const s32 off = shade.mX - at.mX;
                    const s32 beyond = off < 0 ? slig.mBeatMax - at.mX : at.mX - slig.mBeatMin;
                    if (static_cast<s32>(n) != use && shade.mLine == at.mLine && (shade.mHidden || shade.mHiddenStill) && !shade.mHazard && std::abs(off) <= 2 * cell && beyond >= 2 * cell &&
                        (behind.count(lever.mId) == 0 || std::abs(off) < std::abs(nav.Nodes()[behind[lever.mId].second].mX - at.mX)))
                    {
                        behind[lever.mId] = {slig.mId, static_cast<s32>(n)};
                    }
                }
            }
        }
    }
    if (guarded.empty())
    {
        return;
    }
    // (once that Slig is no more it is a lever like any other: a fart flown to it, say. Zulag 9's sixth level, the
    // lever of 175 by the well: "Possess the Slig and explode him. ... Pull the lever by the well".)
    const std::size_t count = d.mActions.size();
    for (std::size_t ai = 0; ai < count; ai++)
    {
        const DomainStep step = d.mSteps[d.mActions[ai].mTag];
        const auto it = step.mKind == StepKind::eUse ? guarded.find(step.mEntity) : guarded.end();
        if (it == guarded.end())
        {
            continue;
        }
        // (the one Slig of it gone or not: from the shadow behind its back)
        const auto back = behind.find(step.mEntity);
        if (back != behind.end() && it->second.size() == 1 && step.mOther == 0)
        {
            Goap::Action a = d.mActions[ai];
            DomainStep pull = step;
            pull.mKind = StepKind::eBackPull;
            pull.mOther = back->second.first;
            pull.mEdge = back->second.second;
            add(a.mName + " from the shadow at " + std::to_string(mNav.Nodes()[pull.mEdge].mX) + " behind Slig#" + std::to_string(pull.mOther) + "'s back", a.mPre, a.mEffects, a.mCost + 200, pull);
        }
        for (u32 slig : it->second)
        {
            d.mActions[ai].mPre.push_back({Key::Mud(slig), 2});
        }
    }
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

s32 Domain::SleeperWoken(const NavGraph& nav, const World& world, s32 node)
{
    // The Slig asleep at his level on the screen of a riding cell, within the reach of its waking up of it (with a cell
    // more): the beast's steps there wake it (Slig::Brain_Sleeping). 0: none.
    const NavNode& at = nav.Nodes()[node];
    for (const Entity& slig : at.mRide ? world.mEntities : NoneOf<Entity>())
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState != 1 || slig.mSwitch > 1 || slig.mHalf != at.mHalf || std::abs(slig.mY2 - at.mY) > 30 ||
            nav.CameraOf(slig.CentreX(), slig.mY2 - 5) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        const s32 wake = std::max(1, slig.mInputs[2]) * NavGraph::GridStep(slig.mHalf);
        if (std::abs(slig.CentreX() - at.mX) <= wake + NavGraph::GridStep(slig.mHalf))
        {
            return static_cast<s32>(slig.mId);
        }
    }
    return 0;
}

s32 Domain::SleeperWokenLanding(const NavGraph& nav, const World& world, const NavEdge& e)
{
    // (measured on Zulag 3's Door #2, path 5's second screen: sneaking from 1264 to 1364 over the Slig asleep at 1364,794 it
    // slept on, walking it woke; the hop down at 1389 to 1489 woke it, 125 off, and it shot him, 9 deaths. Its waking reach is
    // 6 cells (its TLV's), on any floor of its screen, by x alone: VIsObjNearby.)
    if (nav.Input().mIsAe || (e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eRunJump && e.mKind != EdgeKind::eHoistDown))
    {
        return 0;
    }
    const NavNode& at = nav.Nodes()[e.mTo];
    if (at.mRide)
    {
        return 0;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState != 1 || slig.mSwitch > 1 || slig.mHalf != at.mHalf ||
            nav.CameraOf(slig.CentreX(), slig.mY2 - 5) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        const s32 wake = std::max(1, slig.mInputs[2]) * NavGraph::GridStep(slig.mHalf);
        if (std::abs(slig.CentreX() - at.mX) > wake + NavGraph::GridStep(slig.mHalf))
        {
            continue;
        }
        // (not where the path's way out is a few cells along the floor from the landing, away from it: he is gone by the time
        // it is up. Rupture Farms' path 20: down at 340,715 by the Slig asleep at 590, out at 240, "Lower yourself down to
        // the next two ledges and roll left off of this screen"; by hand, down and rolled left, he was in the Stock Yards.
        // With it to be dead first, the plan threw grenades at the Slig of the floor below for a way to it, shot 61 times.)
        if (ExitAway(nav, e.mTo, slig.CentreX()) < 0)
        {
            return static_cast<s32>(slig.mId);
        }
    }
    return 0;
}

s32 Domain::ExitAway(const NavGraph& nav, s32 node, s32 x)
{
    if (nav.Input().mIsAe || node < 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[node];
    for (std::size_t i = 0; i < nav.Exits().size(); i++)
    {
        const NavExit& ex = nav.Exits()[i];
        const NavNode* by = ex.mNode >= 0 ? &nav.Nodes()[ex.mNode] : nullptr;
        if (by && by->mLine == at.mLine && std::abs(by->mX - at.mX) <= 4 * NavGraph::GridStep(at.mHalf) && (by->mX - at.mX) * (x - at.mX) < 0)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

s32 Domain::DismountBySleeper(const NavGraph& nav, const World& world, const NavEdge& e)
{
    // Off the beast on the screen of a Slig asleep at its level: dear. Left there it is told to wait (Bot::FollowingEndangers),
    // and his voice wakes it (Slig::Brain_Sleeping); let follow, its steps do. Off it on the screen before and on at a sneak.
    // Scrabania's path 8: "dismount after the last gap so you can sneak onto the next screen", the Slig asleep at 1539,319.
    if (e.mKind != EdgeKind::eDismount)
    {
        return 0;
    }
    const NavNode& at = nav.Nodes()[e.mTo];
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState == 1 && slig.mSwitch <= 1 && slig.mHalf == at.mHalf && std::abs(slig.mY2 - at.mY) <= 30 &&
            nav.CameraOf(slig.CentreX(), slig.mY2 - 5) == nav.CameraOf(at.mX, at.mY - 5))
        {
            return 1500;
        }
    }
    return 0;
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

bool Domain::LiftPastSligs(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs)
{
    // (Paramonia's path 5: the tower's lift of 35 taken up from 2247 to 318 with the beast stops at 1296 and at 816, and
    // the Slig of 8621 on the floor of 816 shot him there, six times. The walkthrough has them got first: "Possess the Slig
    // that took a quick shot at you on your way up ... say "Hi" to the Slig before dropping down and shooting him".)
    // (and a well gone into on a floor a Slig is awake on, on its screen: it shoots him on the way to it. Paramonia's path 9,
    // the well of 427,317 with the Slig of 583 that turns to and fro there, eleven deaths: "chant to take over the Slig in the
    // background. Use him to kill the other Slig on the right then destroy him ... then hop in the well".)
    if (nav.Input().mIsAe || (e.mKind != EdgeKind::eLift && e.mKind != EdgeKind::eWell))
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = e.mKind == EdgeKind::eWell ? from : nav.Nodes()[e.mTo];
    const s32 y1 = std::min(from.mY, to.mY) - 10;
    const s32 y2 = std::max(from.mY, to.mY) + 10;
    bool any = false;
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mSwitch > 1 || slig.mHalf != from.mHalf || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        if (sy < y1 || sy > y2 || std::abs(sx - from.mX) > 250 || nav.CameraOf(sx, sy - 5) != nav.CameraOf(from.mX, sy - 5))
        {
            continue;
        }
        bool taken = false;
        for (const SligAt& live : world.mSligs)
        {
            taken = taken || (live.mId == slig.mId && (live.mPossessed || live.mAsleep));
        }
        if (taken)
        {
            continue;
        }
        any = true;
        if (sligs)
        {
            sligs->push_back(slig.mId);
        }
    }
    return any;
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

bool Domain::LandsBySlig(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs, bool overEdge)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    // (AO: or in over a screen's edge, which shows him the Slig no sooner than it sees him. The Rupture Farms return's
    // path 4: in at 1264,317 in front of the Slig of 1513 that stands at its beat's end facing him across the lift,
    // shot at 1374 three hundred times. "Possess him then go right and kill both the Sligs in this room.")
    const bool edge = overEdge && !nav.Input().mIsAe && e.mKind == EdgeKind::eWalk && std::abs(to.mX - from.mX) > 3 * NavGraph::GridStep(to.mHalf) &&
                      nav.CameraOf(to.mX, to.mY - 5) != nav.CameraOf(from.mX, from.mY - 5);
    // (hung from the end of its floor he is not seen: GoToTask::Sentry; hidden stood still where he lands is enough:
    // he stands. Zulag 9, out of the well at 412,460.)
    if (to.mHidden || to.mHiddenStill || e.mHung || (!edge && std::abs(to.mY - from.mY) * (to.mHalf ? 2 : 1) <= 30) ||
        (e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eHoistDown && e.mKind != EdgeKind::eWell && !edge))
    {
        return false;
    }
    const s32 scale = to.mHalf ? 2 : 1;
    // (one not seen yet, its screen not loaded, is where and how the map starts it)
    std::vector<SligAt> all = world.mSligs;
    for (const Entity& ent : world.mEntities)
    {
        // (not a spawner's: there is none there until its switch makes one, and that one is live)
        if (ent.mKind != EntityKind::eSlig || ent.mGone || ent.mLive || ent.mSwitch > 1)
        {
            continue;
        }
        bool seen = false;
        for (const SligAt& live : world.mSligs)
        {
            seen = seen || (live.mHalf == ent.mHalf && std::abs(live.mY - ent.mY2) <= 45 && std::abs(live.mX - ent.CentreX()) < 400);
        }
        if (!seen)
        {
            SligAt at;
            at.mX = ent.CentreX();
            at.mY = ent.mY2;
            at.mHalf = ent.mHalf;
            at.mAsleep = ent.mState == 1;
            at.mFacingLeft = ent.mOp == 1;
            at.mSeen = false;
            at.mId = ent.mId;
            all.push_back(at);
        }
    }
    bool any = false;
    for (const SligAt& slig : all)
    {
        if (slig.mPossessed || slig.mAsleep || slig.mHalf != to.mHalf || std::abs(slig.mY - to.mY) * scale > 30)
        {
            continue;
        }
        // (a hop down beside one that looks one way and the other is timed to its turn where it is made, GoToTask:
        // which way it looks now is no matter here, and a way that is there or not by that has him walk to and fro
        // between two ways)
        if (e.mKind == EdgeKind::eHop && nav.Input().mIsAe)
        {
            continue;
        }
        // (one turning round faces the way it turns to: Motion_5_TurnAroundStanding in both games. AO's Monsaic Lines'
        // path 1: off the ledge at 9731 behind the Slig at 9681 as it turned, and it shot him as he landed.)
        const bool facesLeft = slig.mMotion == 5 ? !slig.mFacingLeft : slig.mFacingLeft;
        const bool sees = edge ? nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(to.mX, to.mY - 5) && !WallBetween(nav, slig.mX, to.mX, to.mY, to.mHalf)
                               : std::abs(slig.mX - to.mX) * scale < 250;
        if (sees && (to.mX < slig.mX) == facesLeft)
        {
            any = true;
            if (sligs)
            {
                sligs->push_back(slig.mId);
            }
        }
    }
    return any;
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

// (asNow false: as the plan may leave it, the mines on the way taken for gone (a plan blows them up first): whether there
// is such a cell at all, for the planning)
s32 Domain::SlogMineRefuge(const NavGraph& nav, const World& world, const Entity& mine, s32 edge, bool asNow)
{
    if (edge < 0)
    {
        return -1;
    }
    const s32 scale = mine.mHalf ? 2 : 1;
    const NavNode& land = nav.Nodes()[nav.Edges()[edge].mTo];
    const s32 side = land.mX < mine.CentreX() ? -1 : 1;
    // (a mine's cell once that mine is gone is a cell like any other: the pit's at 365 was blown up before)
    const auto live = [&](s32 x)
    {
        bool any = false;
        for (const Entity& m : world.mEntities)
        {
            any = any || (m.mKind == EntityKind::eMine && !m.mGone && m.mHalf == mine.mHalf && std::abs(m.CentreX() - x) * scale <= 12 && std::abs(m.mY2 - land.mY) * scale <= 15);
        }
        return any;
    };
    // (the nearest cell out of the blast he can walk to from where he lands, with no live mine on the way; a cell further
    // than that if he can: nearer, the Slog leaps at him over the mine and misses it. Hand checked: crouched at 365, 149
    // off, it ran onto Mine#4013 at 514; at 390 and 415, stood, it leapt over it at him.)
    s32 best = -1;
    s32 farther = -1;
    const s32 cell = NavGraph::GridStep(mine.mHalf);
    for (s32 x = land.mX, k = 0; k < 24; x += side * cell, k++)
    {
        const s32 n = nav.NodeAt(x, land.mY, land.mHalf, 12);
        if (n < 0 || nav.Nodes()[n].mLine != land.mLine || nav.Nodes()[n].mRide)
        {
            break;
        }
        if (live(nav.Nodes()[n].mX))
        {
            if (asNow)
            {
                break;
            }
            continue;
        }
        const s32 off = (nav.Nodes()[n].mX - mine.CentreX()) * side * scale;
        if (off > ThrowArc::kBlastX && best < 0)
        {
            best = n;
        }
        if (off > ThrowArc::kBlastX + NavGraph::GridStep(false) && farther < 0)
        {
            farther = n;
        }
    }
    return farther >= 0 ? farther : best;
}

// AO's bells (ChimeLock): taken over with the chant from anywhere on their screen, and their code rung on them. The song
// has to be learned first (its stone, a hand stone that sets the bells' password switch): bells that come in without it
// count no notes. (Monsaic Lines: "Use the Stone to learn the Bell Song", "chant to possess the bells and open the
// door".)
void Domain::Builder::ChimeLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eChimeLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(lock.mX1, lock.mY1 + 40);
        // (AO: not from the floor of a Paramite that patrols it where there is somewhere else: the chant and the song take
        // a while, and one that follows him there pairs up with it. The Paramonian Temple's path 4, camera 6: rung from
        // 1539,1757, the one that came after him from camera 7 and the one of 1456 went for him together, six deaths; from
        // the ledge of 1077..1406,1660 over it, out of their way, the bells were his (d23/e4.txt).)
        const auto paramiteFloor = [&world](const NavNode& at)
        {
            for (const Entity& para : world.mEntities)
            {
                if (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mInputs[5] != 0 && para.mHalf == at.mHalf && std::abs(para.mInputs[5] - at.mY) <= 10 &&
                    at.mX >= para.mInputs[6] && at.mX <= para.mInputs[7])
                {
                    return true;
                }
            }
            return false;
        };
        bool elsewhere = false;
        for (std::size_t n = 0; n < nav.Nodes().size() && !nav.Input().mIsAe; n++)
        {
            const NavNode& at = nav.Nodes()[n];
            elsewhere = elsewhere || (!at.mHazard && !at.mLow && mD.mRegions[n] >= 0 && nav.CameraOf(at.mX, at.mY - 5) == cam && !paramiteFloor(at));
        }
        // (keyed by region * 2, + 1 for a cell on such a floor: those are kept, at a higher cost, for where the somewhere
        // else is not to be got to. The Paramonian Temple's path 2: 1289,320 is out of reach (region 12, past the door),
        // and the bells were never rung; from 1464 and 1439, with the door's Paramite drawn off, they were (d1/h/u1.txt))
        std::map<s32, s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& at = nav.Nodes()[n];
            if (at.mHazard || at.mLow || nav.CameraOf(at.mX, at.mY - 5) != cam)
            {
                continue;
            }
            const s32 key = d.mRegions[n] * 2 + (elsewhere && paramiteFloor(at) ? 1 : 0);
            // (the nearest no loose Scrab gets at him on before the nearest of all: the bells are rung from anywhere
            // on their screen, one that waits before it strikes counted too. The Scrabanian Temple's path 6: from the ledge at 697 over the floor the Scrab
            // of 4426 walks.)
            const auto it = from.find(key);
            const bool scrabbed = ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, true, nullptr, nullptr, nullptr, true);
            const bool itScrabbed = it != from.end() && ScrabReaches(nav, world, nav.Nodes()[it->second].mX, nav.Nodes()[it->second].mY, nav.Nodes()[it->second].mHalf, true, nullptr, nullptr, nullptr, true);
            if (it == from.end() || (itScrabbed && !scrabbed) || (itScrabbed == scrabbed && std::abs(at.mX - lock.mX1) < std::abs(nav.Nodes()[it->second].mX - lock.mX1)))
            {
                from[key] = static_cast<s32>(n);
            }
        }
        for (const auto& at : from)
        {
            DomainStep step;
            step.mKind = StepKind::eBells;
            step.mEntity = lock.mId;
            step.mEdge = at.second;
            std::vector<Goap::Fact> pre{regionFact(at.second)};
            if (lock.mInputs[0] > 1)
            {
                pre.push_back({Key::Switch(lock.mInputs[0]), 1});
            }
            // (AO: rung from a stretch a Scrab sent away on a lift walks, with it sent away, Scrabs(): the Scrabanian
            // Temple's door 6, rung under the Scrab, which was led off its floor but not sent away, and was on him)
            const s32 zone = ScrabZone(nav, at.second);
            if (mBellsClearable.count(zone))
            {
                pre.push_back({Key::ScrabClear(zone), 1});
            }
            add("Ring the bells of ChimeLock#" + std::to_string(lock.mId) + " from " + std::to_string(nav.Nodes()[at.second].mX) + "," + std::to_string(nav.Nodes()[at.second].mY), pre,
                {{Key::Switch(lock.mSwitch), 1}}, (at.first & 1) != 0 ? 900 : 300, step);
        }
    }
}

// A sentry (AO's SlingMudokon) is got past by saying its password back to it, from out of its reach on its floor: it
// is gone then. (Monsaic Lines: "Mimic his calls ("high, high, fart") to pass.")
void Domain::Builder::Sentries()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& sentry : world.mEntities)
    {
        // (one that is gone, as things stand)
        if (sentry.mKind == EntityKind::eSentry && world.Switch(sentry.mSwitch) != 0)
        {
            d.mStart.Set(Key::Switch(sentry.mSwitch), 1);
        }
        if (sentry.mKind != EntityKind::eSentry || sentry.mGone)
        {
            continue;
        }
        const s32 scale = sentry.mHalf ? 2 : 1;
        const s32 cam = nav.CameraOf(sentry.CentreX(), sentry.mY2 - 5);
        std::map<s32, s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& at = nav.Nodes()[n];
            const s32 off = std::abs(at.mX - sentry.CentreX()) * scale;
            if (at.mHalf != sentry.mHalf || std::abs(at.mY - sentry.mY2) * scale > 10 || nav.CameraOf(at.mX, at.mY - 5) != cam || off <= kSentryReach + 25 || off > kSentryReach + 100 || at.mHazard)
            {
                continue;
            }
            // (the nearest such cell of each region)
            const auto it = from.find(d.mRegions[n]);
            if (it == from.end() || off < std::abs(nav.Nodes()[it->second].mX - sentry.CentreX()) * scale)
            {
                from[d.mRegions[n]] = static_cast<s32>(n);
            }
        }
        for (const auto& at : from)
        {
            DomainStep step;
            step.mKind = StepKind::ePassword;
            step.mEntity = sentry.mId;
            step.mEdge = at.second;
            add("Say the password to Sentry#" + std::to_string(sentry.mId) + " from " + std::to_string(nav.Nodes()[at.second].mX) + "," + std::to_string(nav.Nodes()[at.second].mY), {regionFact(at.second)},
                {{Key::Switch(sentry.mSwitch), 1}}, 300, step);
        }
    }
}

// (the floor walked from the Slog the other way from the mine, a cell at a time and over the gap to the next screen, to the
// first hoist up onto the end of a ledge with three cells of it behind; the cell it is set on him from on its screen, out of
// its reach, with an even number of cells to the hoist, at least four, the gap counted as none: a run from a stand let go of
// four cells short slides to a stop on such a cell, Prim::mSlide. Measured from 2638 the slide stopped at 3587, under the
// ledge; from 2663 it stopped at 3562 or 3612, never there, and the walk of the last cell let the Slog have him.)
Domain::SlogLedge Domain::SlogMineLedge(const NavGraph& nav, const World& world, const SlogMine& lure)
{
    SlogLedge out;
    const Entity* slog = LureSlog(world, lure.mSlog);
    if (nav.Input().mIsAe || !lure.mRunPast || !slog)
    {
        return out;
    }
    const s32 scale = lure.mHalf ? 2 : 1;
    const s32 cell = NavGraph::GridStep(lure.mHalf);
    const s32 sx = slog->mLive ? slog->mLiveX : slog->CentreX();
    const s32 cam = nav.CameraOf(sx, lure.mFloorY - 5);
    // (the next cell of n's floor the way dir: a step, or over a screen's gap (gap set); -1 at its end)
    const auto next = [&nav, scale, cell](s32 n, s32 dir, bool& gap)
    {
        const NavNode& at = nav.Nodes()[n];
        for (s32 k = 0; k < at.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[at.mFirstEdge + k];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind == EdgeKind::eWalk && to.mHalf == at.mHalf && !to.mRide && std::abs(to.mY - at.mY) * scale <= 10 && (to.mX - at.mX) * dir > 0)
            {
                gap = std::abs(to.mX - at.mX) > 2 * cell;
                return e.mTo;
            }
        }
        return -1;
    };
    const s32 away = -lure.mDir;
    s32 n = nav.NodeAt(sx, lure.mFloorY, lure.mHalf, 12);
    std::vector<std::pair<s32, s32>> walked; // (cell, cells from the Slog's)
    for (s32 cells = 0, k = 0; n >= 0 && k < 64 && !nav.Nodes()[n].mHazard; k++)
    {
        walked.push_back({n, cells});
        const NavNode& at = nav.Nodes()[n];
        for (s32 i = 0; i < at.mEdgeCount && out.mFoot < 0; i++)
        {
            const NavEdge& e = nav.Edges()[at.mFirstEdge + i];
            const NavNode& top = nav.Nodes()[e.mTo];
            bool gap = false;
            if (e.mKind != EdgeKind::eHoistUp || top.mHalf != at.mHalf || (at.mY - top.mY) * scale < 90 || next(e.mTo, lure.mDir, gap) >= 0)
            {
                continue;
            }
            // (its end over the floor, towards the Slog, and three cells of it the other way, no gap between)
            s32 back = e.mTo;
            for (s32 j = 0; j < 3 && back >= 0; j++)
            {
                back = next(back, away, gap);
                back = gap ? -1 : back;
            }
            if (back < 0)
            {
                continue;
            }
            out.mFoot = n;
            out.mTop = e.mTo;
            out.mRunUp = back;
        }
        if (out.mFoot >= 0)
        {
            break;
        }
        bool gap = false;
        n = next(n, away, gap);
        cells += gap ? 0 : 1;
    }
    if (out.mFoot < 0)
    {
        return SlogLedge{};
    }
    const s32 footCells = walked.back().second;
    for (const auto& w : walked)
    {
        const NavNode& at = nav.Nodes()[w.first];
        const s32 toFoot = footCells - w.second;
        // (out of the 100 that angers it, with a little to spare: from 2638, 210 off, it only barked as he turned to go. Not
        // 200: where it stands idle moves, and at 2440 that cell was 198 off and none would do)
        if (nav.CameraOf(at.mX, at.mY - 5) == cam && (at.mX - sx) * away * scale >= 175 && toFoot >= 4 && toFoot % 2 == 0)
        {
            out.mBait = w.first;
            break;
        }
    }
    return out.mBait >= 0 ? out : SlogLedge{};
}

// Where a Slog is called from to be lured onto a mine (SlogMines): the end of its floor nearer the mine, on its screen,
// past where it is kept off from (-1: nowhere, or no jump over the mine)
static s32 SlogMineBait(const NavGraph& nav, const World& world, const Domain::SlogMine& lure)
{
    const Entity* slog = LureSlog(world, lure.mSlog);
    const Entity* mine = world.Find(lure.mMine);
    if (!slog || !mine || (Domain::MineJump(nav, *mine, lure.mDir) < 0 && (nav.Input().mIsAe || Domain::MineJump(nav, *mine, lure.mDir, true) < 0)))
    {
        return -1;
    }
    // (AO, run past: by a ledge the other way, where there is one, SlogMineLedge)
    const Domain::SlogLedge ledge = Domain::SlogMineLedge(nav, world, lure);
    if (ledge.mBait >= 0)
    {
        return ledge.mBait;
    }
    const s32 scale = lure.mHalf ? 2 : 1;
    const s32 sx = slog->mLive ? slog->mLiveX : slog->CentreX();
    s32 bait = -1;
    const s32 cam = nav.CameraOf(sx, lure.mFloorY - 5);
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& at = nav.Nodes()[n];
        if (at.mHalf != lure.mHalf || std::abs(at.mY - lure.mFloorY) * scale > 10 || nav.CameraOf(at.mX, at.mY - 5) != cam)
        {
            continue;
        }
        // (run past: from its other side, out of the 100 that angers it, the nearest such cell)
        if (lure.mRunPast)
        {
            if ((sx - at.mX) * lure.mDir * scale >= 125 && (bait < 0 || (sx - at.mX) * lure.mDir < (sx - nav.Nodes()[bait].mX) * lure.mDir))
            {
                bait = static_cast<s32>(n);
            }
            continue;
        }
        if ((at.mX - sx) * lure.mDir * scale <= Domain::kSlogMineKeepOff + 25)
        {
            continue;
        }
        if (bait < 0 || (at.mX - sx) * lure.mDir > (nav.Nodes()[bait].mX - sx) * lure.mDir)
        {
            bait = static_cast<s32>(n);
        }
    }
    // (AO: none on its floor: from a floor over it on its screen, out of its leap, with a way down past the mine and a
    // cell out of its blast on the far side (MineJumpEdge, SlogMineRefuge). The Stock Yards' way back, path 2: the Slog
    // asleep at 1407 and Mine#4013 at 514 a screen off: "Move to the right and chant to wake the Slog then head back left and
    // make your way back down to the floor ... the Slog comes running in to dispose of the mine below you". Hand checked:
    // the chant from 1314,218 woke it, he hopped down from 515,218 into the pit and crouched at 365, and it ran onto 514.)
    // (the cell of those nearest the way down, not one by its screen's edge: back down before the Slog gets there. Called
    // from 1414 he came down past the mine as it went up, 25 frames short of a stand crouched out of the blast.)
    const s32 down = Domain::MineJumpEdge(nav, *mine, lure.mDir, true);
    if (bait < 0 && !nav.Input().mIsAe && Domain::SlogMineRefuge(nav, world, *mine, down, false) >= 0)
    {
        const s32 downX = nav.Nodes()[nav.Edges()[down].mFrom].mX;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& at = nav.Nodes()[n];
            if (at.mHalf != lure.mHalf || at.mHazard || at.mRide || (lure.mFloorY - at.mY) * scale < 90 || nav.CameraOf(at.mX, at.mY - 5) != cam || nav.AtScreenEdge(static_cast<s32>(n)))
            {
                continue;
            }
            if (bait < 0 || std::abs(at.mX - downX) < std::abs(nav.Nodes()[bait].mX - downX))
            {
                bait = static_cast<s32>(n);
            }
        }
    }
    return bait;
}

// A Slog lured onto a mine (SlogMines): the word from the end of its floor nearer the mine, on its screen, past where it
// is kept off from, and the jump over the mine from its side
void Domain::Builder::SlogMineLures()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const SlogMine& lure : SlogMines(world, nav.Input().mIsAe))
    {
        const Entity* slog = LureSlog(world, lure.mSlog);
        const Entity* mine = world.Find(lure.mMine);
        if (!slog || !mine || d.mStart.Has({Key::Switch(World::HazardSwitch(lure.mSlog)), 1}))
        {
            continue;
        }
        const s32 bait = SlogMineBait(nav, world, lure);
        if (bait < 0)
        {
            // (no lure to be had: its floor isn't shut for it, GameView's MarkSlogMines, there being no way to open it. The
            // Rupture Farms return's path 18, the Slog after him and the mines of 1503..1554 a screen off: no cell to call it
            // from, and the way on over its floor shut for good.)
            d.mStart.Set(Key::Switch(World::HazardSwitch(lure.mSlog)), 1);
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eSlogMine;
        step.mEntity = lure.mSlog;
        step.mOther = lure.mMine;
        step.mEdge = bait;
        add("Lure Slog#" + std::to_string(lure.mSlog) + " onto Mine#" + std::to_string(lure.mMine) + " from " + std::to_string(nav.Nodes()[bait].mX) + "," + std::to_string(nav.Nodes()[bait].mY), {regionFact(bait)},
            {{Key::Switch(World::HazardSwitch(lure.mSlog)), 1}, {Key::Switch(mine->mSwitch), 1}}, 500, step);
    }
}

// AO: a Slig a spawner makes when a Slog kennel's trigger zone is walked into: into the zone as far as the first cell of it a
// running jump goes from up onto a ledge over its floor, and up there at once; the Slig taken over from the ledge, the Slog
// under it shot first, and the kennel let out from where it stands (ClearSligTask's ambush, KennelGoing). The Rupture Farms
// return's path 11, camera 3: "Run onto this screen and turn just as you come out from under the ledge and run back left with a
// Slog and a Slig on your tail. Jump to the left ledge and pull up to safety. Chant to possess the Slig then shoot the Slog. Go
// back to the right and kill a much smaller group of Slogs as they charge out of their kennel." Measured by hand
// (rf/exp/br_k10.txt): walked from under the ledge of 3362,215 to 3437, turned, a running jump from there caught it 26 frames
// after the zone was walked into, up held; the Slog was under the ledge 28 frames later, the Slig at 3612. Taken over by a
// chant of 200 frames, walked to 3362 and fired at the Slog, then at the kennel of 3709: all 33 were shot, none got to it.
void Domain::Builder::KennelLure(const Entity& slig)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || world.Switch(slig.mSwitch) != 0)
    {
        return;
    }
    // (the kennel the same switch lets out, and its zone)
    s32 kennel = -1;
    for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
    {
        const std::array<s32, 4>& sp = world.mSlogSpawners[i];
        if (sp[2] == slig.mSwitch && sp[3] > 1 && std::abs(sp[1] - slig.mY2) <= 40)
        {
            kennel = static_cast<s32>(i);
        }
    }
    const NavFeature* zone = nullptr;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        zone = f.mKind == FeatureKind::eSwitchZone && f.mSwitch == slig.mSwitch && f.mA == 0 && f.mHalf == slig.mHalf ? &f : zone;
    }
    if (kennel < 0 || !zone)
    {
        return;
    }
    // (a running jump from a cell of the zone's floor in it up onto a ledge out of it: the one that goes in least)
    s32 best = -1;
    s32 bestIn = 0;
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& e = nav.Edges()[i];
        const NavNode& t = nav.Nodes()[e.mFrom];
        const NavNode& l = nav.Nodes()[e.mTo];
        const bool inZone = t.mHalf == zone->mHalf && t.mX >= zone->mX1 && t.mX <= zone->mX2 && std::abs(t.mY - zone->mY2) <= 30;
        if (e.mKind != EdgeKind::eRunJump || !inZone || l.mY > t.mY - 40 || (l.mX >= zone->mX1 && l.mX <= zone->mX2) || l.mHazard || l.mLow)
        {
            continue;
        }
        const s32 in = std::min(t.mX - zone->mX1, zone->mX2 - t.mX);
        if (best < 0 || in < bestIn)
        {
            best = static_cast<s32>(i);
            bestIn = in;
        }
    }
    if (best < 0)
    {
        return;
    }
    const NavEdge& jump = nav.Edges()[best];
    DomainStep step;
    step.mKind = StepKind::eBurstSlig;
    step.mEntity = slig.mId;
    step.mEdge = jump.mTo;
    step.mLure = jump.mFrom + 1;
    // (and what the way down from the ledge to the zone waits on: the mines between, there till the ring's power has blown them
    // up. Wanted only the ledge, it was planned first of all, from the start of the path, and gone for over the floor of the
    // Slig that is to be taken over first; and with the mines still there no way at all.)
    std::vector<Goap::Fact> pre{regionFact(jump.mTo), {Key::Mud(slig.mId), 0}, {Key::Switch(slig.mSwitch), 0}};
    std::vector<s32> way;
    if (!nav.FindPath(jump.mTo, jump.mFrom, [](const NavEdge& e) -> s32
                      { return e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop ? -1 : e.mCost; },
                      way))
    {
        return;
    }
    for (const s32 i : way)
    {
        s32 sw = 0;
        s32 value = 0;
        if (nav.Condition(nav.Edges()[i], &sw, &value))
        {
            bool kennelDanger = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                kennelDanger = kennelDanger || (f.mKind == FeatureKind::eDanger && f.mA == 1 && f.mSwitch == sw);
            }
            const Goap::Fact need{Key::Switch(sw), value};
            if (!kennelDanger && std::find(pre.begin(), pre.end(), need) == pre.end())
            {
                pre.push_back(need);
            }
        }
    }
    add("Set off the kennel of switch " + std::to_string(slig.mSwitch) + " at " + std::to_string(nav.Nodes()[jump.mFrom].mX) + ", back up to " + std::to_string(nav.Nodes()[jump.mTo].mX) + "," +
            std::to_string(nav.Nodes()[jump.mTo].mY) + " and take over Slig#" + std::to_string(slig.mId) + " from there",
        pre,
        {{Key::Mud(slig.mId), 2}, {Key::Switch(slig.mSwitch), 1}, {Key::Switch(World::KennelSwitch(static_cast<std::size_t>(kennel))), 1}}, 1200, step);
}

void Domain::Builder::SligBursts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& slig : world.mEntities)
    {
        // (AO: one a spawner has made, there now: as any other. Zulag 3's path 7, the Slig the lever of 74 sends down on the
        // lift at 415: "OOPS! A Slig is on that elevator! ... chant and possess the Slig", taken over as it comes down.)
        const bool made = !nav.Input().mIsAe && slig.mSwitch > 1 && slig.mLive && world.Switch(slig.mSwitch) != 0;
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch > 1 && !made && !d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            KennelLure(slig);
        }
        if (slig.mKind != EntityKind::eSlig || slig.mGone || (slig.mSwitch > 1 && !made) || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        const s32 cam = nav.CameraOf(sx, sy - 5);
        bool alone = true;
        for (const Entity& other : world.mEntities)
        {
            alone = alone && !(other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                               nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam);
        }
        // (AO: two on a screen, the other shoots the one taken over, and is taken over next: "possess a Slig. When he gets
        // shot, possess the other and kill him", Zulag 3's Door #3, path 9's Sligs of 355 and 403 by the lever of 305)
        u32 pair = 0;
        if (!alone && !nav.Input().mIsAe)
        {
            s32 others = 0;
            for (const Entity& other : world.mEntities)
            {
                if (other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                    nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam && !d.mStart.Has({Key::Mud(other.mId), 2}))
                {
                    others++;
                    pair = other.mId;
                }
            }
            pair = others == 1 && slig.mId < pair ? pair : 0;
        }
        // (AE, saving them, the Barracks: Sligs in the background, two or more on a screen: taken over one at a time from
        // a cover he stands in, where they can't shoot him as he chants, the nearest first (Abe::FindObjectToPossess takes
        // the nearest), each burst before the next. Block 1, path 10's first screen: the two of 1933..1959,339 and
        // 2102..2154,399 over the boom machine, never both looking away for the 80 frames out from under it and up.)
        const auto liveOf = [&world](const Entity& e) -> const SligAt*
        {
            const SligAt* live = nullptr;
            for (const SligAt& at : world.mSligs)
            {
                live = std::abs(at.mX - (e.mLive ? e.mLiveX : e.CentreX())) <= 40 && std::abs(at.mY - (e.mLive ? e.mLiveY : e.mY2)) <= 40 ? &at : live;
            }
            return live;
        };
        std::vector<const Entity*> zOthers;
        bool zChain = false;
        if (!alone && pair == 0 && nav.Input().mIsAe && mSaves && world.mBarracks && slig.mHalf)
        {
            const SligAt* self = liveOf(slig);
            zChain = self && self->mZShoot && !self->mPossessed && !self->mAsleep;
            for (const Entity& other : world.mEntities)
            {
                if (zChain && other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                    nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam && !d.mStart.Has({Key::Mud(other.mId), 2}))
                {
                    const SligAt* live = liveOf(other);
                    zChain = live && live->mZShoot && !live->mPossessed && !live->mAsleep;
                    zOthers.push_back(&other);
                }
            }
        }
        if (!alone && pair == 0 && !zChain)
        {
            continue;
        }
        std::vector<Goap::Fact> orbs;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam)
            {
                orbs.push_back({Key::Switch(World::HazardSwitch(e.mId)), 1});
            }
        }
        // (AO: a claw on its screen, which zaps any chant there: drawn off the screen instead, to be taken over on the next
        // one when it has come after him (the plan made again from where it is then). From a ledge over its floor with a
        // drop off the end of it, towards the nearer edge of the screen. Zulag 2's path 10: the Slig asleep at 4411 by the
        // lever of the kennel, with the claw of 4401: "Wait for the Slig to turn his back (facing right) then run off the
        // ledge and back into the other room ... You should now be in a position to safely possess the Slig below".)
        bool lured = false;
        if (!nav.Input().mIsAe && !orbs.empty() && slig.mSwitch <= 1)
        {
            const s32 camLeft = sx / 1024 * 1024;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mHalf != slig.mHalf || nav.CameraOf(node.mX, node.mY - 5) != cam || sy - node.mY < 60 || sy - node.mY > 150 || mD.mRegions[n] < 0)
                {
                    continue;
                }
                const bool left = node.mX - camLeft < camLeft + 1024 - node.mX;
                bool drop = false;
                for (s32 k = 0; k < node.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[node.mFirstEdge + k];
                    drop = drop || (e.mKind == EdgeKind::eFall && e.mLeft == left && nav.Nodes()[e.mTo].mY > node.mY + 40);
                }
                // (and only one that can come after him onto the next screen that way, along its floors: not through a
                // tunnel it can't get under, the Slig of 2577 past the one of 2426..2501, drawn off over and over)
                const s32 from = SligNode(nav, slig);
                const s32 nextCam = nav.CameraOf(left ? camLeft - 300 : camLeft + 1024 + 300, sy - 5);
                std::vector<s32> follow;
                if (!drop || from < 0 || !nav.FindPath(from, [&nav, nextCam, sy](s32 x)
                                                        { return nav.CameraOf(nav.Nodes()[x].mX, nav.Nodes()[x].mY - 5) == nextCam && std::abs(nav.Nodes()[x].mY - sy) <= 30; },
                                                        SligWays(nav, world, false), follow))
                {
                    continue;
                }
                DomainStep lure;
                lure.mKind = StepKind::eLureSlig;
                lure.mEntity = slig.mId;
                lure.mEdge = static_cast<s32>(n);
                lure.mOther = left ? 1 : 0;
                add("Lure Slig#" + std::to_string(slig.mId) + " off its screen from " + std::to_string(node.mX) + "," + std::to_string(node.mY), {regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}}, orbs, 1500, lure);
                lured = true;
                break;
            }
        }
        // (AO: or, with no ledge over its floor, from its own floor at the edge of its screen, for one that goes after what it
        // has seen: seen there, it says "Freeze" and waits before it shoots (Slig::Brain_SpottedEnemy); gone off its screen in
        // that wait, it comes after him onto the next one (ToChase), where he is by then off its floor, in a cell to take it
        // over from. The Paramonian Temple's path 1, the Slig of 2588 by the lift, with the orb of 2634: "head right and get
        // the Slig to follow you. Run back and jump in the well to reappear in the background where you can safely chant to
        // possess your host".)
        if (!nav.Input().mIsAe && !orbs.empty() && slig.mSwitch <= 1 && !lured && slig.mState != 1 && slig.mInputs[1] == 1 && slig.mInputs[3] > 0)
        {
            const s32 from = SligNode(nav, slig);
            for (std::size_t n = 0; n < nav.Nodes().size() && from >= 0 && !lured; n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mHalf != slig.mHalf || node.mHazard || node.mRide || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mY - sy) > 10 || mD.mRegions[n] < 0)
                {
                    continue;
                }
                // (the last cell of the screen, a walk over its edge onto the next, along the same floor)
                for (s32 k = 0; k < node.mEdgeCount && !lured; k++)
                {
                    const NavEdge& out = nav.Edges()[node.mFirstEdge + k];
                    const NavNode& over = nav.Nodes()[out.mTo];
                    const s32 nextCam = nav.CameraOf(over.mX, over.mY - 5);
                    if (out.mKind != EdgeKind::eWalk || nextCam == cam || std::abs(over.mY - node.mY) > 10)
                    {
                        continue;
                    }
                    bool nextOrb = false;
                    for (const Entity& e : world.mEntities)
                    {
                        nextOrb = nextOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nextCam);
                    }
                    std::vector<s32> follow;
                    if (nextOrb || !nav.FindPath(from, [&nav, nextCam, sy](s32 x)
                                                 { return nav.CameraOf(nav.Nodes()[x].mX, nav.Nodes()[x].mY - 5) == nextCam && std::abs(nav.Nodes()[x].mY - sy) <= 30; },
                                                 SligWays(nav, world, false), follow))
                    {
                        continue;
                    }
                    // Where he waits for it, off its floor on that screen: of its scale first, then of the other (the
                    // take-over is planned again from there, with it on that screen)
                    s32 hide = -1;
                    for (s32 pass = 0; pass < 2 && hide < 0; pass++)
                    {
                        for (std::size_t h = 0; h < nav.Nodes().size(); h++)
                        {
                            const NavNode& c = nav.Nodes()[h];
                            if ((c.mHalf != slig.mHalf) != (pass == 1) || c.mHazard || c.mRide || c.mLow || nav.AtScreenEdge(static_cast<s32>(h)) || nav.CameraOf(c.mX, c.mY - 5) != nextCam ||
                                (c.mHalf == slig.mHalf && std::abs(c.mY - sy) <= 40) || mD.mRegions[h] < 0)
                            {
                                continue;
                            }
                            if (hide < 0 || std::abs(c.mX - over.mX) < std::abs(nav.Nodes()[hide].mX - over.mX))
                            {
                                hide = static_cast<s32>(h);
                            }
                        }
                    }
                    if (hide < 0)
                    {
                        continue;
                    }
                    // (begun a cell in from the edge: a cell over the screen's gap is stopped short of, on the screen before)
                    s32 at = static_cast<s32>(n);
                    for (s32 j = 0; j < node.mEdgeCount; j++)
                    {
                        const NavEdge& in = nav.Edges()[node.mFirstEdge + j];
                        const NavNode& c = nav.Nodes()[in.mTo];
                        if (in.mKind == EdgeKind::eWalk && (c.mX > node.mX) == (over.mX < node.mX) && c.mHalf == node.mHalf && std::abs(c.mY - node.mY) <= 10 &&
                            nav.CameraOf(c.mX, c.mY - 5) == cam && !c.mHazard && mD.mRegions[in.mTo] == mD.mRegions[n])
                        {
                            at = in.mTo;
                            break;
                        }
                    }
                    DomainStep lure;
                    lure.mKind = StepKind::eLureSlig;
                    lure.mEntity = slig.mId;
                    lure.mEdge = at;
                    lure.mOther = over.mX < node.mX ? 1 : 0;
                    lure.mTarget = static_cast<u32>(hide) + 1;
                    add("Lure Slig#" + std::to_string(slig.mId) + " off its screen, seen from " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY) + ", to " +
                            std::to_string(nav.Nodes()[hide].mX) + "," + std::to_string(nav.Nodes()[hide].mY),
                        {regionFact(at), {Key::Mud(slig.mId), 0}}, orbs, 1500, lure);
                    lured = true;
                }
            }
        }
        // (from the other scale too, only where there is no cell of its own scale on its screen to do it from, and no
        // Slig of the other scale there for the chant to go to first: the chant takes one of either
        // (Abe::FindObjectToPossess; AE's would sooner have one of his scale). Scrabania's path 1: "You are now in the
        // background and can possess the Slig in the foreground".)
        bool otherScale = world.mTakeOverAcross || zChain;
        for (const Entity& other : world.mEntities)
        {
            otherScale = otherScale && !(other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf != slig.mHalf &&
                                         nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam);
        }
        std::set<s32> regions;
        bool any = false;
        for (s32 pass = 0; pass < (otherScale ? 2 : 1) && !any; pass++)
        {
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                // (nor a cell by a screen's edge where the floor goes on far off: stopped at, the stop slides him over onto
                // the other screen, and back for it he goes over again. Monsaic Lines' path 1, the take-over from 9456,1172.)
                // (AO: nor a cell in a screen's void, past its first or last cell he can stand in: told to stop there, he stops
                // short of it and the task waits for him to be on it for good. Paramonia's path 9, the take-over from 245,266, 11
                // into the void of the ledge of 245..323 and the way back to path 8: stood at 258, "too many steps", twice.)
                const s32 nodeLocal = node.mX - (node.mX >= 0 ? node.mX / 1024 : (node.mX - 1023) / 1024) * 1024;
                const bool atEdge = nav.AtScreenEdge(n) || (!nav.Input().mIsAe && (nodeLocal < 256 || nodeLocal > 624));
                // (AO: or a screen the rest of its beat takes it onto, where it comes by under him: the Rupture Farms return's
                // path 18, the Slig of 2305..3651 seen first off on the right, taken over from the ledge of 2363,215 on the left)
                const s32 nodeCam = nav.CameraOf(node.mX, node.mY - 5);
                const bool beatCam = !nav.Input().mIsAe && slig.mBeatMax > slig.mBeatMin && std::abs(sy - node.mY) <= 150 &&
                                     (nodeCam == nav.CameraOf(slig.mBeatMin, sy - 5) || nodeCam == nav.CameraOf(slig.mBeatMax, sy - 5));
                // (and not from a screen of its beat with an orb or claw of its own, unless that is gone: the orbs looked at
                // are those of the Slig's screen. Zulag 2's path 10: drawn off onto the next screen, it was to be taken over
                // from the ledge by the lever again, under the claw of 4401.)
                bool nodeOrb = false;
                for (const Entity& e : nodeCam != cam ? world.mEntities : NoneOf<Entity>())
                {
                    nodeOrb = nodeOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nodeCam);
                }
                // (AO: nor by an electric wall, which the chant's arms reach: Zulag 3's first path, burnt chanting at 365,694 by
                // the wall of 390)
                bool byWall = false;
                for (const NavFeature& f : nav.Input().mIsAe ? NoneOf<NavFeature>() : nav.Input().mFeatures)
                {
                    byWall = byWall || (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == node.mHalf && node.mX >= f.mX1 - 40 && node.mX <= f.mX2 + 40 && node.mY >= f.mY1 && node.mY - 40 <= f.mY2);
                }
                if ((node.mHalf != slig.mHalf) != (pass == 1) || node.mRide || node.mHazard || node.mLow || atEdge || (nodeCam != cam && !beatCam) || nodeOrb || byWall || std::abs(node.mY - sy) <= 40 || !regions.insert(d.mRegions[n]).second)
                {
                    continue;
                }
                // (the chain: from a cover he stands in, with each of the others nearer to it than this one burst first)
                if (zChain && (!node.mZCover || node.mHalf))
                {
                    regions.erase(d.mRegions[n]);
                    continue;
                }
                any = true;
                std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}};
                pre.insert(pre.end(), orbs.begin(), orbs.end());
                const auto far = [&node](const Entity& e)
                {
                    const s32 dx = (e.mLive ? e.mLiveX : e.CentreX()) - node.mX;
                    const s32 dy = (e.mLive ? e.mLiveY : e.mY2) - node.mY;
                    return dx * dx + dy * dy;
                };
                for (const Entity* other : zOthers)
                {
                    if (far(*other) <= far(slig))
                    {
                        pre.push_back({Key::Mud(other->mId), 2});
                    }
                }
                // (AO: and the Slogs the map has asleep on the screen chanted on dead first: the chant wakes them, and they
                // come for him. The Rupture Farms return's path 8, the Slog of 3449 under the Slig of 3512: chanted at from
                // 3337, it woke and had him. "When you reach the next sleeping Slog do the same thing you did before".)
                // (not one whose floor is below a ledge he chants from: woken, it jumps up at him under the ledge and gets
                // nowhere. Zulag 3's first path, "turn and run to the right and jump to the ledge. Everyone is awake ...
                // Possess the Slig and have the Slog follow you": measured by hand (rfr/h13c.txt), chanting at 1514,694 the
                // Slog of 1555,796 woke and did Slog_JumpUpwards under him, and the Slig was his.)
                for (const Entity& slog : world.mAoSlogsAsleep)
                {
                    if (!nav.Input().mIsAe && !slog.mGone && slog.mHalf == node.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == nodeCam && !d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}) &&
                        node.mY >= slog.mY2 - 60)
                    {
                        pre.push_back({Key::Switch(World::HazardSwitch(slog.mId)), 1});
                    }
                }
                DomainStep step;
                step.mKind = StepKind::eBurstSlig;
                step.mEntity = slig.mId;
                step.mEdge = static_cast<s32>(n);
                if (pair != 0)
                {
                    step.mPair = pair + 1;
                    pre.push_back({Key::Mud(pair), 0});
                    add("Take over Slig#" + std::to_string(slig.mId) + " for Slig#" + std::to_string(pair) + " to shoot, then that one, from " + std::to_string(node.mX) + "," + std::to_string(node.mY), pre,
                        {{Key::Mud(slig.mId), 2}, {Key::Mud(pair), 2}}, 900, step);
                    continue;
                }
                add("Take over Slig#" + std::to_string(slig.mId) + " and burst it from " + std::to_string(node.mX) + "," + std::to_string(node.mY), pre, {{Key::Mud(slig.mId), 2}}, 600, step);
                const std::size_t burst = d.mActions.size() - 1;
                // AE, for a run that saves Mudokons: or walked onto a mine on a floor it can get to first, which blows up with it,
                // where nothing else clears that mine. The Mines' path 2, Secret 4: "possess the Slig below and walk him onto
                // the mine below him", the mine of 3511,1740 in front of the door the Mudokons are behind, with no rocks there.
                // (Measured: run off the end of its floor at 3524,1680 it came down past the mine, at 3481,1740, and walked back
                // right onto it, the two went up together, and he was back by his chant at 3485,1621.)
                const s32 sligNode = nav.Input().mIsAe && mSaves ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                for (const Entity& mine : sligNode >= 0 ? world.mEntities : NoneOf<Entity>())
                {
                    if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mSwitch <= 1 || mine.mHalf != slig.mHalf || d.mStart.Has({Key::Switch(mine.mSwitch), 1}))
                    {
                        continue;
                    }
                    const s32 mineNode = nav.NodeAt(mine.CentreX(), mine.mY2, mine.mHalf, 30);
                    std::vector<s32> way;
                    if (mineNode < 0 || mineNode == sligNode || !nav.FindPath(sligNode, mineNode, SligWaysOnto(nav, world, mineNode), way))
                    {
                        continue;
                    }
                    DomainStep onto = step;
                    onto.mOnto = mine.mId + 1;
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and walk it onto Mine#" + std::to_string(mine.mId), pre,
                        {{Key::Mud(slig.mId), 2}, {Key::Switch(mine.mSwitch), 1}}, 700, onto);
                }
                // (AO: or the Slog set on another Slig it can't shoot, a wall between: "Here boy", along to that one's screen,
                // "Get 'em", and the Slog called back and shot. Zulag 2's path 10: "possess the Slig and command the Slog
                // to follow you to the right. Have him attack the other Slig before you kill him and yourself": the Slig of
                // 2577 past the tunnel of 2426..2501.)
                const s32 setFrom = !nav.Input().mIsAe ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                // (AO: and one the map has asleep, woken by the Slig's call)
                std::vector<Entity> slogs = setFrom >= 0 && nav.Input().mSligsPullLevers ? world.mEntities : std::vector<Entity>{};
                if (setFrom >= 0 && nav.Input().mSligsPullLevers)
                {
                    slogs.insert(slogs.end(), world.mAoSlogsAsleep.begin(), world.mAoSlogsAsleep.end());
                }
                for (const Entity& slog : slogs)
                {
                    if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mHalf != slig.mHalf || slog.mInputs[3] > slog.mInputs[2])
                    {
                        continue;
                    }
                    for (const Entity& other : world.mEntities)
                    {
                        if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                        {
                            continue;
                        }
                        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                        const s32 tcam = nav.CameraOf(tx, ty - 5);
                        std::vector<s32> way;
                        if (!nav.FindPath(setFrom, [&nav, ty, tcam](s32 x)
                                          { const NavNode& c = nav.Nodes()[x];
                                            return std::abs(c.mY - ty) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == tcam; },
                                          SligWays(nav, world, false), way))
                        {
                            continue;
                        }
                        const s32 end = way.empty() ? setFrom : nav.Edges()[way.back()].mTo;
                        if (!WallBetween(nav, nav.Nodes()[end].mX, tx, nav.Nodes()[end].mY, other.mHalf))
                        {
                            continue;
                        }
                        DomainStep set = step;
                        set.mTarget = other.mId + 1;
                        set.mSetSlog = slog.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and set Slog#" + std::to_string(slog.mId) + " on Slig#" + std::to_string(other.mId),
                            pre, {{Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}, {Key::kSlogLoose, 0}}, 700, set);
                    }
                }
                // (AO: on a floor a Slog is loose on, it shoots that first, ClearSligTask's ambush: the Slog dealt with too.
                // Zulag 2's path 10: "possess the Slig and command the Slog to follow you", from the hidden ledge of
                // 1464,216 with the Slog after him below.)
                const s32 sligAt = !nav.Input().mIsAe ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                if (sligAt >= 0 && mLooseLines.count(nav.Nodes()[sligAt].mLine) != 0)
                {
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot the Slogs of its floor with it", pre,
                        {{Key::Mud(slig.mId), 2}, {Key::kSlogLoose, 0}}, 650, step);
                    // (and on to another Slig it can get to after, shot too: the Slog was to have got that one. Zulag 2's path
                    // 10: "Have him attack the other Slig before you kill him and yourself", the Slig of 2577.)
                    for (const Entity& other : nav.Input().mSligsPullLevers ? world.mEntities : NoneOf<Entity>())
                    {
                        if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                        {
                            continue;
                        }
                        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                        const s32 tcam = nav.CameraOf(tx, ty - 5);
                        std::vector<s32> way;
                        if (!nav.FindPath(sligAt, [&nav, tx, ty, tcam, &other](s32 x)
                                          { const NavNode& c = nav.Nodes()[x];
                                            return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                                   !WallBetween(nav, c.mX, tx, c.mY, other.mHalf); },
                                          SligWays(nav, world, false), way))
                        {
                            continue;
                        }
                        DomainStep both = step;
                        both.mTarget = other.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot the Slogs of its floor and Slig#" + std::to_string(other.mId) + " with it", pre,
                            {{Key::Mud(slig.mId), 2}, {Key::kSlogLoose, 0}, {Key::Mud(other.mId), 2}}, 640, both);
                    }
                }
                // Or walked first to a lever it can get to, by its floors, lifts and drops, and made to pull it there: what
                // he can't get to himself. Scrabania's path 7: "climb the left ledges to the screen above and chant to
                // possess the Slig. Have him go to the right and kill the sleeping Slig. Take the elevator down then drop
                // to the ground and pull the lever."
                s32 from = nav.Input().mSligsPullLevers ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                // (AO: one stood in the void past a screen's edge, where no cell is: from the nearest cell of its floor, a few
                // cells off. Paramonia's path 9, Slig#1008 at 661 past the edge at 624 of the floor of 245..622: no cell, so it
                // was never walked to shoot Slig#2003, and the way out that needs that one dead was never found. "Use him to
                // kill the other Slig on the right then destroy him".)
                for (s32 k = 1; from < 0 && !nav.Input().mIsAe && nav.Input().mSligsPullLevers && k <= 3; k++)
                {
                    for (const s32 side : {-1, 1})
                    {
                        const s32 near = nav.NodeAt(sx + side * k * NavGraph::GridStep(slig.mHalf), sy, slig.mHalf, 30);
                        if (from < 0 && near >= 0 && !nav.Nodes()[near].mRide)
                        {
                            from = near;
                        }
                    }
                }
                for (const Entity& lever : from >= 0 ? world.mEntities : NoneOf<Entity>())
                {
                    if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || world.Switch(lever.mSwitch) != 0 || lever.mHalf != slig.mHalf)
                    {
                        continue;
                    }
                    const s32 use = SligUseNode(nav, world, lever, from, 0, false, nullptr);
                    if (use < 0)
                    {
                        continue;
                    }
                    DomainStep pull = step;
                    pull.mOther = lever.mId + 1;
                    // (AO: with the Slogs the map has asleep on the lever's screen dead too: its shots there wake them, and they are
                    // loose on the floors he goes back by. The Rupture Farms return's path 8: the Slig pulled lever 46 at 2462 and
                    // woke the Slog asleep at 2428 below; on his way back to lever 85 it had him six times.)
                    std::vector<Goap::Fact> pullPre = pre;
                    const s32 leverCam = nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
                    for (const Entity& slog : world.mAoSlogsAsleep)
                    {
                        const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog.mId)), 1};
                        if (!nav.Input().mIsAe && !slog.mGone && slog.mHalf == lever.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == leverCam && !d.mStart.Has(dead) &&
                            std::find(pullPre.begin(), pullPre.end(), dead) == pullPre.end())
                        {
                            pullPre.push_back(dead);
                        }
                    }
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " with it",
                        pullPre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}}, 900, pull);
                    // (AO: and on from a lever that sets a Slog kennel going to another such, once the first has let out all it
                    // has: both are its to pull, as Abe's pulls are dear (UseThing). The Rupture Farms return's path 11: "Let your
                    // gun cool down then head to the left. Pull the lever in this room from the right side and shoot the Slog
                    // coming in from the left", the lever of 114 and then the one of 113 past the wall 114 turns off.)
                    for (const Entity& next : !nav.Input().mIsAe && SetsKennel(world, lever) ? world.mEntities : NoneOf<Entity>())
                    {
                        if (next.mId == lever.mId || next.mGone || next.mHalf != slig.mHalf || world.Switch(next.mSwitch) != 0 || !SetsKennel(world, next))
                        {
                            continue;
                        }
                        if (SligUseNode(nav, world, next, use, lever.mSwitch, false, nullptr) < 0)
                        {
                            continue;
                        }
                        DomainStep both = pull;
                        both.mLever2 = next.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " and then Lever#" + std::to_string(next.mId) + " sw" + std::to_string(next.mSwitch) + " with it",
                            pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Switch(next.mSwitch), 1}}, 950, both);
                    }
                    // (and on from the lever to where another Slig is level with it on its screen, and shoot that, a little cheaper
                    // than the pull alone: the Slig taken over is spent either way, and a Slig the plan has no use for dead
                    // now may well be in the way of what comes after, which a plan for the lever alone doesn't see: the
                    // Scrabanian Temple's path 3, "Pull the lever to light the torch ... Now go right and kill the lone Slig
                    // then end your own miserable life", the Slig that watches the hand stone)
                    for (const Entity& other : world.mEntities)
                    {
                        if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                        {
                            continue;
                        }
                        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                        const s32 tcam = nav.CameraOf(tx, ty - 5);
                        std::vector<s32> on;
                        if (!nav.FindPath(use, [&nav, tx, ty, tcam](s32 x)
                                          { const NavNode& c = nav.Nodes()[x];
                                            return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                                   (nav.Input().mIsAe || !WallBetween(nav, c.mX, tx, c.mY, c.mHalf)); },
                                          SligWays(nav, world, false), on))
                        {
                            continue;
                        }
                        DomainStep both = pull;
                        both.mTarget = other.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " with it, then shoot Slig#" + std::to_string(other.mId),
                            pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Mud(other.mId), 2}}, 890, both);
                    }
                }
                // Or walked to where another Slig is level with it on its screen, within the 200 of a shot
                // (ClearSligTask::AsSlig), and made to shoot it, across a gap too:
                // one he can't get past himself. Scrabania's path 8: "Possess the Slig and have him head to the right
                // until he can shoot another Slig across the gap."
                for (const Entity& other : from >= 0 ? world.mEntities : NoneOf<Entity>())
                {
                    if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                    {
                        continue;
                    }
                    const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                    const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                    const s32 tcam = nav.CameraOf(tx, ty - 5);
                    std::vector<s32> way;
                    if (!nav.FindPath(from, [&nav, tx, ty, tcam](s32 x)
                                      { const NavNode& c = nav.Nodes()[x];
                                        return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                                   (nav.Input().mIsAe || !WallBetween(nav, c.mX, tx, c.mY, c.mHalf)); },
                                      SligWays(nav, world, false), way))
                    {
                        continue;
                    }
                    DomainStep shoot = step;
                    shoot.mTarget = other.mId + 1;
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot Slig#" + std::to_string(other.mId) + " with it",
                        pre, {{Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}}, 900, shoot);
                    // (it bursts all the same after: taken over only to burst it, a Slig it could shoot is a waste, so that
                    // costs more. Scrabania's path 8: looking about, the Slig asleep at 1528 was burst, and with it went the
                    // only way to the guard of the gap to path 9. Left for if the shot keeps failing.)
                    d.mActions[burst].mCost = std::max(d.mActions[burst].mCost, d.mActions.back().mCost + 1);
                }
            }
        }
        // (AE, with Mudokons to save: or, a half-scale one, taken over from a cell of its screen off its floor, walked along
        // its floor to over a Slig in front that walks among Mudokons, and made to shoot it out of the screen (Down + Throw,
        // Bullet.cpp's ePossessedSligZBullet_1: the nearest bigger thing within a cell of its x on the screen),
        // ClearSligTask::LeverStep. The Mines' path 10: "possess the Slig in the background with you ... Use him to shoot
        // the other in the foreground (very carefully, from the right edge of the screen when the target Slig is also on the
        // right)", the Slig of 1287 among the four blind Mudokons, where the car stops; left, it shot him as he got out of the
        // car. From the ledge of 1055..1120,560, 40 over the Slig's floor: at half scale that is a floor of its own, which
        // the take-overs above, at 40 whatever the scale, don't count.)
        const s32 behindAt = nav.Input().mIsAe && mSaves && slig.mHalf ? nav.NodeAt(sx, sy, true, 30) : -1;
        s32 behindX1 = sx;
        s32 behindX2 = sx;
        for (const NavNode& c : behindAt >= 0 ? nav.Nodes() : NoneOf<NavNode>())
        {
            if (c.mHalf && c.mLine == nav.Nodes()[behindAt].mLine)
            {
                behindX1 = std::min(behindX1, c.mX);
                behindX2 = std::max(behindX2, c.mX);
            }
        }
        for (const Entity& other : behindAt >= 0 ? world.mEntities : NoneOf<Entity>())
        {
            if (other.mKind != EntityKind::eSlig || other.mGone || other.mSwitch > 1 || other.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
            {
                continue;
            }
            const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
            const s32 ty = other.mLive ? other.mLiveY : other.mY2;
            const s32 tcam = nav.CameraOf(tx, ty - 5);
            if (tx < behindX1 - 25 || tx > behindX2 + 25 || ty <= sy || nav.CameraOf(std::max(behindX1, std::min(behindX2, tx)), sy - 5) != tcam)
            {
                continue;
            }
            bool among = false;
            for (const Entity& mud : world.mEntities)
            {
                among = among || (mud.mKind == EntityKind::eMudokon && !mud.mGone && !mud.mHalf && std::abs(mud.mY2 - ty) <= 30 && nav.CameraOf(mud.CentreX(), mud.mY2 - 5) == tcam &&
                                  !d.mStart.Has({Key::Mud(mud.mId), 1}) && !d.mStart.Has({Key::Mud(mud.mId), 2}));
            }
            std::set<s32> from;
            for (std::size_t n = 0; among && n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (!node.mHalf || node.mRide || node.mHazard || node.mLow || nav.AtScreenEdge(static_cast<s32>(n)) || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mY - sy) <= 20 ||
                    d.mRegions[n] < 0 || !from.insert(d.mRegions[n]).second)
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}};
                pre.insert(pre.end(), orbs.begin(), orbs.end());
                DomainStep shoot;
                shoot.mKind = StepKind::eBurstSlig;
                shoot.mEntity = slig.mId;
                shoot.mEdge = static_cast<s32>(n);
                shoot.mTarget = other.mId + 1;
                add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot Slig#" + std::to_string(other.mId) + " from behind with it",
                    pre, {{Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}}, 900, shoot);
                mShotFromBehind.insert(other.mId);
                mShootsFromBehind.insert(slig.mId);
            }
        }
    }
}

// AO: the screens of security claws whose alarm lets out Sligs (spawners on the alarm's switch): a shot there sets it off
static std::set<s32> AlarmCams(const NavGraph& nav, const World& world)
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

// AO: a lever that has a spawner over where he pulls it let out a Slig that comes down onto him already shooting the way the
// spawner faces (Slig::Brain_StartChasing): a cell the other way from under it first, then the chant. Its volley goes past
// him, and when it sees him after it waits its own delay before it shoots, by which time it is his. Walked to another Slig
// it can shoot and made to (ClearSligTask's ambush), as SligBursts' take-overs. The Rupture Farms return's path 4, the
// bell of 40: "As soon as you ring the bell ... a Slig appears ... chant to possess him then go right and kill both the
// Sligs in this room". (From the ledge he hangs from at 365 he was shot before he was up; from behind it, chanting at
// once, it was his at frame 123 after the pull, the Slig turned to him at 96 and waiting its 90.)
void Domain::Builder::SpawnedSligTakeOvers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || world.Switch(lever.mSwitch) != 0)
        {
            continue;
        }
        for (std::size_t i = 0; i < world.mEntities.size() && i < world.mTlvs.size(); i++)
        {
            const Entity& slig = world.mEntities[i];
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mLive || slig.mSwitch != lever.mSwitch || slig.mHalf != lever.mHalf || slig.mInputs[0] != 1 || !pTlv ||
                pTlv->mTlvType != ReliveTypes::eSligSpawner || d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            // (it comes down onto the cell he pulls from, the side of the lever that is, and waits a while before it shoots
            // at what it sees)
            s32 side = 0;
            const s32 use = SpawnLandsOn(nav, lever, slig, &side);
            if (use < 0 || d.mRegions[use] < 0 || static_cast<const relive::Path_Slig*>(pTlv)->mShootOnSightDelay < 60)
            {
                continue;
            }
            // (not one on the screen of a security claw whose alarm lets out Sligs: the shot sets it off, Sligs come down on
            // the floors there, and the one taken over is no use against them where it has to be back for him. The Rupture
            // Farms return's path 4, the Slig of 2651 by the claw of 2514: three let out onto the floor of 774 that is his
            // way on, and he was shot there sixty times.)
            const std::set<s32> alarmCams = AlarmCams(nav, world);
            // (where it shoots each other Slig it can get to from: the cell it is walked to, and from which it can get back to
            // his floor, the lift it took down ridden back up for him (ClearSligTask): not one it can only drop down to)
            const auto reach = [&](s32 from, const Entity& other, s32* cost = nullptr) -> s32
            {
                const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                const s32 tcam = nav.CameraOf(tx, ty - 5);
                if (alarmCams.count(tcam) != 0)
                {
                    return -1;
                }
                std::vector<s32> way;
                if (!nav.FindPath(from, [&nav, tx, ty, tcam](s32 x)
                                  { const NavNode& c = nav.Nodes()[x];
                                    return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                           !WallBetween(nav, c.mX, tx, c.mY, c.mHalf); },
                                  SligWays(nav, world, false), way, cost))
                {
                    return -1;
                }
                const s32 end = way.empty() ? from : nav.Edges()[way.back()].mTo;
                std::vector<s32> back;
                if (end != use && !nav.FindPath(end, use, SligWays(nav, world, false), back))
                {
                    return -1;
                }
                return end;
            };
            std::vector<std::pair<const Entity*, s32>> targets;
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                {
                    continue;
                }
                const s32 end = reach(use, other);
                if (end < 0)
                {
                    continue;
                }
                targets.push_back({&other, end});
                DomainStep step;
                step.mKind = StepKind::eUse;
                step.mEntity = lever.mId;
                step.mOther = side == 1 ? 1 : 0;
                step.mTarget = other.mId + 1;
                add("Use Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " on, take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" +
                        std::to_string(other.mId) + " with it",
                    {regionFact(use), {Key::Switch(lever.mSwitch), 0}}, {{Key::Switch(lever.mSwitch), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}}, 600, step);
            }
            // (and on from there to a second, a little cheaper: the guide's way has the one Slig kill all it can get to, "go right
            // and kill both the Sligs in this room. Take the elevator down ... Continue down and head right and kill the Slig
            // across the gap". Walked on after its first alone, it was burst, and the Slig of 2651 across the gap of the claw's
            // screen shot him there.)
            for (const auto& first : targets)
            {
                for (const auto& second : targets)
                {
                    if (first.first == second.first || reach(first.second, *second.first) < 0)
                    {
                        continue;
                    }
                    DomainStep step;
                    step.mKind = StepKind::eUse;
                    step.mEntity = lever.mId;
                    step.mOther = side == 1 ? 1 : 0;
                    step.mTarget = first.first->mId + 1;
                    step.mTargetsAfter = {second.first->mId + 1};
                    add("Use Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " on, take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" +
                            std::to_string(first.first->mId) + ", then Slig#" + std::to_string(second.first->mId) + " with it",
                        {regionFact(use), {Key::Switch(lever.mSwitch), 0}},
                        {{Key::Switch(lever.mSwitch), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(first.first->mId), 2}, {Key::Mud(second.first->mId), 2}}, 590, step);
                }
            }
            // (and all it can get to, one after the other, the nearest next each time, cheaper still: the Rupture Farms return's
            // path 4, the two by the lift's top and the two by its bottom, which the plan with two of them left to come down on
            // the floor of 774 under the lift, in his way)
            std::vector<const Entity*> chain;
            for (s32 at = use; chain.size() < targets.size();)
            {
                const Entity* next = nullptr;
                s32 nextEnd = -1;
                s32 nextCost = 0;
                for (const auto& t : targets)
                {
                    s32 cost = 0;
                    const s32 end = std::find(chain.begin(), chain.end(), t.first) == chain.end() ? reach(at, *t.first, &cost) : -1;
                    if (end >= 0 && (!next || cost < nextCost))
                    {
                        next = t.first;
                        nextEnd = end;
                        nextCost = cost;
                    }
                }
                if (!next)
                {
                    break;
                }
                chain.push_back(next);
                at = nextEnd;
            }
            if (chain.size() >= 3)
            {
                DomainStep step;
                step.mKind = StepKind::eUse;
                step.mEntity = lever.mId;
                step.mOther = side == 1 ? 1 : 0;
                step.mTarget = chain[0]->mId + 1;
                std::string names = std::to_string(chain[0]->mId);
                std::vector<Goap::Fact> gives{{Key::Switch(lever.mSwitch), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(chain[0]->mId), 2}};
                for (std::size_t k = 1; k < chain.size(); k++)
                {
                    step.mTargetsAfter.push_back(chain[k]->mId + 1);
                    names += ", Slig#" + std::to_string(chain[k]->mId);
                    gives.push_back({Key::Mud(chain[k]->mId), 2});
                }
                add("Use Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " on, take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" + names + " with it",
                    {regionFact(use), {Key::Switch(lever.mSwitch), 0}}, gives, 580, step);
            }
        }
    }
}

// AO: in over a screen's edge in front of a Slig across a gap (LandsBySlig's overEdge), where his floor there ends in a drop
// out of its sight soon enough: at a run from a cell before the edge, over it, along and off the end without a stop,
// quicker than its wait to shoot at what it sees (in its sight from the cell after the edge to a cell past the end, as
// long as the floor from the edge's cell to its end at a run's 6.24 a frame). Where its screen has a claw whose alarm lets out Sligs (its shots set
// it off) on at a run off that screen too, before they are down. Measured, the Rupture Farms return's path 4: from
// 1614,675 at a run, in at 2313 at frame 14 in front of the Slig of 2651 (its wait 30; 2288..2463 at a run is 28), seen at
// 16, off the end at 2475 at 41, its shot at 47 past him as he fell, the alarm's Sligs down at 80 and he on the next screen at 3337,774 at 78. Stopped at 2538,774, they
// got him.
void Domain::Builder::RunPasts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe)
    {
        return;
    }
    const std::set<s32> alarmCams = AlarmCams(nav, world);
    const std::vector<NavEdge>& edges = nav.Edges();
    const std::vector<NavNode>& nodes = nav.Nodes();
    // (the next cell along the line of node n the way dir, by a walk, or -1)
    const auto along = [&](s32 n, s32 dir, bool overEdge) -> s32
    {
        for (const NavEdge& w : edges)
        {
            if (w.mFrom == n && w.mKind == EdgeKind::eWalk && (nodes[w.mTo].mX - nodes[n].mX) * dir > 0 &&
                (overEdge ? std::abs(nodes[w.mTo].mX - nodes[n].mX) > 3 * NavGraph::GridStep(nodes[n].mHalf) : nodes[w.mTo].mLine == nodes[n].mLine))
            {
                return w.mTo;
            }
        }
        return -1;
    };
    for (const NavEdge& e : edges)
    {
        const NavNode& from = nodes[e.mFrom];
        const NavNode& to = nodes[e.mTo];
        const s32 cell = NavGraph::GridStep(to.mHalf);
        std::vector<u32> facing;
        if (e.mKind != EdgeKind::eWalk || std::abs(to.mX - from.mX) <= 3 * cell || d.mRegions[e.mFrom] < 0 || !LandsBySlig(nav, world, e, &facing, true) || LandsBySlig(nav, world, e) || facing.size() != 1)
        {
            continue;
        }
        const Entity* slig = world.Find(facing[0]);
        if (!slig || d.mStart.Has({Key::Mud(slig->mId), 2}))
        {
            continue;
        }
        const s32 dir = to.mX > from.mX ? 1 : -1;
        // (along to the end of that floor and the drop off it)
        s32 at = e.mTo;
        for (s32 k = 0; k < 40; k++)
        {
            const s32 next = along(at, dir, false);
            if (next < 0)
            {
                break;
            }
            at = next;
        }
        s32 land = -1;
        for (const NavEdge& w : edges)
        {
            if (w.mFrom == at && w.mKind == EdgeKind::eFall && w.mLeft == (dir < 0) && nodes[w.mTo].mY > nodes[at].mY + 45)
            {
                land = w.mTo;
            }
        }
        // (its own wait to shoot, as it was seen or as the map has it; out of its level where he lands; not on his floor)
        s32 delay = slig->mInputs[3];
        for (const SligAt& s : world.mSligs)
        {
            delay = s.mId == slig->mId && s.mSightDelay > 0 ? s.mSightDelay : delay;
        }
        const s32 sx = slig->mLive ? slig->mLiveX : slig->CentreX();
        const s32 sy = slig->mLive ? slig->mLiveY : slig->mY2;
        const s32 sligNode = nav.NodeAt(sx, sy, slig->mHalf, 30);
        if (land < 0 || std::abs(nodes[land].mY - sy) <= 45 || (sligNode >= 0 && nodes[sligNode].mLine == to.mLine) ||
            std::abs(nodes[at].mX - to.mX) * 100 / 624 > delay)
        {
            continue;
        }
        // (only as measured: a drop he goes off, not the end of a line that another one at its height goes on from, which
        // a run goes straight over; and the Slig the only one on its screen at that height. Zulag 3's path 12: the floor of
        // 214 is three lines, 1264..1539, 1564 and 1589..1639, a fall said to be at 1589; he ran on at 214 into the Slig of
        // 1514 and the two by it and was shot, five times over.)
        if (nav.NodeAt(nodes[at].mX + dir * cell, nodes[at].mY, to.mHalf, 12) >= 0)
        {
            continue;
        }
        bool others = false;
        for (const Entity& o : world.mEntities)
        {
            const s32 ox = o.mLive ? o.mLiveX : o.CentreX();
            const s32 oy = o.mLive ? o.mLiveY : o.mY2;
            // (of the map: not one a spawner lets out, which is not there yet. The Rupture Farms return's path 4, camera 4: the alarm's
            // spawner that drops its Slig on the floor of 4004 took the run past away, and the bot walked in over the edge in front of 4004.)
            others = others || (o.mKind == EntityKind::eSlig && o.mId != slig->mId && !o.mGone && o.mSwitch <= 1 && !d.mStart.Has({Key::Mud(o.mId), 2}) &&
                                   std::abs(oy - sy) <= 45 && nav.CameraOf(ox, oy - 5) == nav.CameraOf(sx, sy - 5));
        }
        if (others)
        {
            continue;
        }
        // (on off that screen, where an alarm there lets Sligs out: along the floor he lands on and over the next edge)
        s32 target = land;
        if (alarmCams.count(nav.CameraOf(sx, sy - 5)) != 0)
        {
            target = -1;
            for (s32 k = 0, n = land; k < 40 && n >= 0 && target < 0; k++)
            {
                target = along(n, dir, true);
                n = along(n, dir, false);
            }
        }
        if (target < 0 || d.mRegions[target] < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eRunPast;
        step.mEntity = slig->mId;
        step.mEdge = e.mFrom;
        step.mOther = static_cast<u32>(target);
        add("Run past Slig#" + std::to_string(slig->mId) + " from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " off the end at " + std::to_string(nodes[at].mX) + "," +
                std::to_string(nodes[at].mY) + " and on to " + std::to_string(nodes[target].mX) + "," + std::to_string(nodes[target].mY),
            {regionFact(e.mFrom)}, {regionFact(target)}, 400, step);
    }
}

// AE, for a run that saves Mudokons: past a Slig of the map awake on a floor of a screen that is not loaded, by a roll. The
// game makes it the moment its screen is shown, where the map has it and facing the map's way, stood there for a while
// (Slig::Brain_Paused), and it waits before it shoots at what it sees (Slig::Brain_SpottedEnemy) unless that comes at it.
// - In: walked off a ledge onto its floor two cells in front of it, then crouched, turned and rolled past it without a stop
//   on along its floor off its screen: it shoots as the roll comes at it, and a roll is not knocked down by a shot. Measured
//   in the Mines' path 2, off 812,720 past the Slig of 787,880 to 712: two shots of its three, a third of his health left.
//   (Down a hoist instead he lands a cell from it, and is shot three times as he lands.)
// - Out: from off its screen along its floor in behind its back, a stop on the first cell of its screen (shown, it is
//   made then), and after a few frames on past it without a stop to the way up off its floor on the far side, and up: it
//   sees him there and waits. Measured on the same floor: in to 762, then past to 812 and up the hoist, unhurt whether the
//   roll went 5 or 70 frames after the stop; 1 frame after, it shot him; stopped in its cell, it shot him at once.
// The guide's way into Secret 5: "walk off the edge. You will then have just enough time to duck and roll left past the
// Slig ... roll back only one space into the previous screen ... roll one space past him and quickly climb back up". The
// plain ways up off that floor want the Slig dead while there is such a way past it.
std::vector<Domain::DoorDraw> Domain::FindDoorDraws(const NavGraph& nav, const World& world)
{
    std::vector<DoorDraw> out;
    const std::vector<NavEdge>& edges = nav.Edges();
    const std::vector<NavNode>& nodes = nav.Nodes();
    for (std::size_t i = 0; i < edges.size(); i++)
    {
        const NavEdge& e = edges[i];
        if (e.mKind != EdgeKind::eDoor)
        {
            continue;
        }
        const NavNode& from = nodes[e.mFrom];
        const NavNode& to = nodes[e.mTo];
        const s32 cam = nav.CameraOf(to.mX, to.mY - 5);
        if (from.mLine == to.mLine || nav.CameraOf(from.mX, from.mY - 5) != cam || (from.mHalf == to.mHalf && std::abs(from.mY - to.mY) <= 40))
        {
            continue;
        }
        bool bad = false;
        std::vector<u32> sligs;
        for (const Entity& s : world.mEntities)
        {
            // (an orb on the door's screen zaps the chant)
            bad = bad || (s.mKind == EntityKind::eSecurityOrb && !s.mGone && nav.CameraOf(s.mX1, s.mY1) == cam);
            if (s.mKind != EntityKind::eSlig || s.mGone || s.mSwitch > 1)
            {
                continue;
            }
            const s32 at = nav.NodeAt(s.CentreX(), s.mY2, s.mHalf, 30);
            if (at < 0 || nodes[at].mLine != to.mLine)
            {
                continue;
            }
            // (by the map: asleep, or on the door's screen already, it is not drawn there)
            bad = bad || s.mState == 1 || nav.CameraOf(s.CentreX(), s.mY2 - 5) == cam;
            sligs.push_back(s.mId);
        }
        if (bad || sligs.empty() || sligs.size() > 2)
        {
            continue;
        }
        DoorDraw draw;
        draw.mEdge = static_cast<s32>(i);
        draw.mLine = to.mLine;
        draw.mSligs = sligs;
        out.push_back(draw);
    }
    return out;
}

bool Domain::OntoDoorDrawFloor(const NavGraph& nav, const std::vector<DoorDraw>& draws, const NavEdge& e)
{
    for (const DoorDraw& draw : draws)
    {
        if (nav.Nodes()[e.mTo].mLine == draw.mLine && nav.Nodes()[e.mFrom].mLine != draw.mLine)
        {
            return true;
        }
    }
    return false;
}

// AE, for a run that saves Mudokons: Sligs drawn to a door and taken over from its far end (Domain::DoorDraw). And every way
// onto their floor (cut off from the rest, Start()) with them dead.
void Domain::Builder::DoorDraws()
{
    const NavGraph& nav = mNav;
    Domain& d = mD;
    for (const DoorDraw& draw : mDoorDraws)
    {
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(draw.mEdge)];
        if (d.mRegions[e.mFrom] < 0)
        {
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(e.mFrom)};
        std::vector<Goap::Fact> effects;
        std::string name = "Draw ";
        for (std::size_t k = 0; k < draw.mSligs.size(); k++)
        {
            name += (k > 0 ? " and Slig#" : "Slig#") + std::to_string(draw.mSligs[k]);
            pre.push_back({Key::Mud(draw.mSligs[k]), 0});
            effects.push_back({Key::Mud(draw.mSligs[k]), 2});
        }
        const NavNode& at = nav.Nodes()[e.mFrom];
        DomainStep step;
        step.mKind = StepKind::eDoorDraw;
        step.mEdge = draw.mEdge;
        step.mEntity = draw.mSligs[0];
        step.mOther = draw.mSligs.size() > 1 ? draw.mSligs[1] + 1 : 0;
        add(name + " to the door at " + std::to_string(at.mX) + "," + std::to_string(at.mY) + " and take them over", pre, effects, 900, step);
    }
    for (Goap::Action& action : d.mActions)
    {
        if (mDoorDraws.empty())
        {
            break;
        }
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(action.mTag)];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(st.mEdge)];
        for (const DoorDraw& draw : mDoorDraws)
        {
            if (nav.Nodes()[e.mTo].mLine != draw.mLine || nav.Nodes()[e.mFrom].mLine == draw.mLine)
            {
                continue;
            }
            for (const u32 id : draw.mSligs)
            {
                const Goap::Fact dead{Key::Mud(id), 2};
                if (std::find(action.mPre.begin(), action.mPre.end(), dead) == action.mPre.end())
                {
                    action.mPre.push_back(dead);
                }
            }
        }
    }
}

void Domain::Builder::SligRollPasts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!nav.Input().mIsAe || !mSaves)
    {
        return;
    }
    const std::vector<NavEdge>& edges = nav.Edges();
    const std::vector<NavNode>& nodes = nav.Nodes();
    // (the next cell the way dir along the floor at height y, by a walk or a roll, or -1)
    const auto along = [&](s32 n, s32 dir, s32 y) -> s32
    {
        const NavNode& at = nodes[n];
        for (s32 k = 0; k < at.mEdgeCount; k++)
        {
            const NavEdge& w = edges[at.mFirstEdge + k];
            const NavNode& to = nodes[w.mTo];
            if ((w.mKind == EdgeKind::eWalk || w.mKind == EdgeKind::eRoll) && (to.mX - at.mX) * dir > 0 && std::abs(to.mX - at.mX) <= NavGraph::GridStep(at.mHalf) && std::abs(to.mY - y) <= 10)
            {
                return w.mTo;
            }
        }
        return -1;
    };
    const s32 cell = NavGraph::GridStep(false);
    std::vector<std::pair<s32, u32>> guarded;
    for (const Entity& slig : world.mEntities)
    {
        // (of the map, awake, full scale (as measured), not made yet; the only one of its screen at that height)
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mLive || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 sx = slig.CentreX();
        const s32 sy = slig.mY2;
        const bool facesLeft = slig.mOp == 1;
        const s32 cam = nav.CameraOf(sx, sy - 5);
        bool others = false;
        for (const Entity& o : world.mEntities)
        {
            others = others || (o.mKind == EntityKind::eSlig && o.mId != slig.mId && !o.mGone && !d.mStart.Has({Key::Mud(o.mId), 2}) && std::abs(o.mY2 - sy) <= 45 && nav.CameraOf(o.CentreX(), o.mY2 - 5) == cam);
        }
        if (others)
        {
            continue;
        }
        // (from a cell of its floor, the way dir, past it and a cell on from the first cell off its screen, or that one where
        // the floor stops there: -1 if it stops first)
        const auto pastTo = [&](s32 n, s32 dir) -> s32
        {
            for (s32 k = 0; k < 10 && n >= 0; k++)
            {
                if ((nodes[n].mX - sx) * dir > 0 && nav.CameraOf(nodes[n].mX, nodes[n].mY - 5) != cam)
                {
                    const s32 on = along(n, dir, sy);
                    return on >= 0 ? on : n;
                }
                n = along(n, dir, sy);
            }
            return -1;
        };
        // In: a walk off a ledge on another screen onto its floor, at most two cells in front of it
        for (std::size_t i = 0; i < edges.size(); i++)
        {
            const NavEdge& e = edges[i];
            const NavNode& from = nodes[e.mFrom];
            const NavNode& land = nodes[e.mTo];
            if (e.mKind != EdgeKind::eFall || e.mHung || e.mWell >= 0 || land.mHalf || std::abs(land.mY - sy) > 10 || d.mRegions[e.mFrom] < 0 || nav.CameraOf(from.mX, from.mY - 5) == cam ||
                nav.CameraOf(land.mX, land.mY - 5) != cam || (land.mX < sx) != facesLeft || land.mX == sx || std::abs(land.mX - sx) > 2 * cell)
            {
                continue;
            }
            const s32 to = pastTo(e.mTo, land.mX < sx ? 1 : -1);
            if (to < 0 || d.mRegions[to] < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eDropPast;
            step.mEntity = slig.mId;
            step.mEdge = static_cast<s32>(i);
            step.mOther = static_cast<u32>(to);
            add("Drop past Slig#" + std::to_string(slig.mId) + " from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " and roll on to " + std::to_string(nodes[to].mX) + "," +
                    std::to_string(nodes[to].mY),
                {regionFact(e.mFrom), {Key::Mud(slig.mId), 0}}, {regionFact(to)}, 800, step);
        }
        // Out: from the last cell of its floor off its screen behind its back, past it to a hoist up at most two cells in
        // front of it
        const s32 dir = facesLeft ? -1 : 1;
        for (std::size_t n = 0; n < nodes.size(); n++)
        {
            const NavNode& q = nodes[n];
            if (q.mHalf || std::abs(q.mY - sy) > 10 || (q.mX - sx) * dir >= 0 || nav.CameraOf(q.mX, q.mY - 5) == cam || d.mRegions[n] < 0)
            {
                continue;
            }
            const s32 first = along(static_cast<s32>(n), dir, sy);
            if (first < 0 || nav.CameraOf(nodes[first].mX, nodes[first].mY - 5) != cam || (nodes[first].mX - sx) * dir >= 0)
            {
                continue;
            }
            s32 r = first;
            while (r >= 0 && (nodes[r].mX - sx) * dir <= 0)
            {
                r = along(r, dir, sy);
            }
            for (s32 k = 0; k < 2 && r >= 0; k++, r = along(r, dir, sy))
            {
                const NavNode& at = nodes[r];
                for (s32 j = 0; j < at.mEdgeCount; j++)
                {
                    const s32 up = at.mFirstEdge + j;
                    const NavEdge& e = edges[up];
                    if (e.mKind != EdgeKind::eHoistUp || nodes[e.mTo].mY > sy - 45 || d.mRegions[e.mTo] < 0)
                    {
                        continue;
                    }
                    DomainStep step;
                    step.mKind = StepKind::eRollPast;
                    step.mEntity = slig.mId;
                    step.mEdge = up;
                    step.mOther = static_cast<u32>(n);
                    step.mTarget = static_cast<u32>(first) + 1;
                    add("Roll past Slig#" + std::to_string(slig.mId) + " from " + std::to_string(q.mX) + "," + std::to_string(q.mY) + " to " + std::to_string(at.mX) + "," + std::to_string(at.mY) + " and up to " +
                            std::to_string(nodes[e.mTo].mX) + "," + std::to_string(nodes[e.mTo].mY),
                        {regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}}, {regionFact(e.mTo)}, 300, step);
                    guarded.push_back({up, slig.mId});
                }
            }
        }
    }
    // (the plain crossing up such a hoist with the Slig dead: GoToTask stopped in its cell on the way and was shot)
    for (Goap::Action& action : d.mActions)
    {
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(action.mTag)];
        for (const std::pair<s32, u32>& g : guarded)
        {
            std::vector<Goap::Fact>& pre = action.mPre;
            const Goap::Fact dead{Key::Mud(g.second), 2};
            if (st.mKind == StepKind::eCross && st.mEdge == g.first && std::find(pre.begin(), pre.end(), dead) == pre.end())
            {
                pre.push_back(dead);
            }
        }
    }
}

// AO: a Slog the map has asleep that an invisible switch on its floor wakes (its anger switch, GameView's MarkZoneSlogs: that
// zone's floor waits on it dead): from the last cell short of the zone, between it and the Slog, crouched, a grenade held 64
// frames (four beeps) and rolled at the Slog, then a roll away from it through the zone. The Rupture Farms return's path 8, the
// Slog of 291 and the zone of 406..507 by the door of 390: "Crouch and roll a grenade after 4 beeps to the left to kill the
// sleeping Slog in the kennel while you roll to the right." Measured by hand (rf/exp/z4v_k2): from 390, the grenade came back
// off the Slog to 353 and went off there as he rolled; it died, he got to 540. Staying crouched at 390 the blast had him.
void Domain::Builder::ZoneSlogs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (nav.Input().mIsAe || slog.mGone || slog.mInputs[5] <= 1 || world.Switch(slog.mInputs[5], true) != 0 ||
            d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}))
        {
            continue;
        }
        const s32 sx = slog.CentreX();
        for (const NavFeature& z : nav.Input().mFeatures)
        {
            if (z.mKind != FeatureKind::eSwitchZone || z.mSwitch != slog.mInputs[5] || z.mA != 0 || !(z.mAnyScale || z.mHalf == slog.mHalf) || z.mY1 > slog.mY2 + 20 ||
                z.mY2 < slog.mY2 - 20 || (sx >= z.mX1 && sx <= z.mX2))
            {
                continue;
            }
            // (the cell of its floor nearest the zone on the Slog's side of it, 75..150 from the Slog)
            const s32 toZone = z.mX1 > sx ? 1 : -1;
            s32 best = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                const s32 off = (c.mX - sx) * toZone;
                const bool inZone = c.mX >= z.mX1 && c.mX <= z.mX2;
                if (c.mRide || c.mHalf != slog.mHalf || std::abs(c.mY - slog.mY2) > 20 || inZone || off < 75 || off > 150 || d.mRegions[n] < 0 ||
                    (best >= 0 && off <= (nav.Nodes()[best].mX - sx) * toZone))
                {
                    continue;
                }
                best = static_cast<s32>(n);
            }
            if (best < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eZoneSlog;
            step.mEntity = slog.mId;
            step.mEdge = best;
            step.mOther = 64;
            add("Roll a grenade at Slog#" + std::to_string(slog.mId) + " asleep from " + std::to_string(nav.Nodes()[best].mX) + "," + std::to_string(nav.Nodes()[best].mY) + " and roll away",
                {regionFact(best)}, {{Key::Switch(World::HazardSwitch(slog.mId)), 1}}, 300, step);
            d.mActions.back().mSpend = {Key::kRocks, 1};
            break;
        }
    }
    // (and any the map has asleep, from a cell of its floor by the edge of its screen: rolled at it held 48 frames (three
    // beeps) and off that screen at a roll, where the blast gets it as it comes. The Rupture Farms return's path 8: "Another
    // Slog is sleeping so get a grenade ready and crouch and roll it right after 3 beeps while you back to the previous
    // screen". Measured by hand (rf/exp/z4v_m2, m3): from 1314 at the Slog of 1417, back to 590 on the screen before; it woke,
    // came for the grenade and was gone when he went back in.)
    // (held 40, not 48: the grenade stops short of the Slog, its bounce wakes it, it runs on the way it faces and turns back
    // for the grenade, and the blast is to get it on the way back. Held 48 it went off too soon for that, and a Slog that ran
    // further first lived to chase him down: Zulag 4's path 8, rolled from 3337 at the Slog of 3449, 25 of 32 tries killed
    // it, and from 2338 at the Slog of 2440, 24 of 32. Held 36, 40 or 44 every one of 32 did (z48/t, a wait of 2..95
    // frames before each), and 52..60 fewer than 48.)
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (nav.Input().mIsAe || slog.mGone || d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}))
        {
            continue;
        }
        const s32 sx = slog.CentreX();
        s32 best = -1;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            const s32 off = std::abs(c.mX - sx);
            const s32 camX = (c.mX / nav.Input().mCamW) * nav.Input().mCamW;
            const s32 away = c.mX < sx ? -1 : 1;
            const s32 toEdge = away < 0 ? c.mX - (camX + 240) : camX + 615 - c.mX;
            if (c.mRide || c.mHalf != slog.mHalf || std::abs(c.mY - slog.mY2) > 20 || off < 75 || off > 150 || toEdge < 0 || toEdge > 60 || d.mRegions[n] < 0 ||
                nav.CameraOf(c.mX, c.mY - 5) != nav.CameraOf(sx, slog.mY2 - 5) || (best >= 0 && std::abs(off - 100) >= std::abs(std::abs(nav.Nodes()[best].mX - sx) - 100)))
            {
                continue;
            }
            best = static_cast<s32>(n);
        }
        if (best < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eZoneSlog;
        step.mEntity = slog.mId;
        step.mEdge = best;
        step.mOther = 40;
        add("Roll a grenade at Slog#" + std::to_string(slog.mId) + " asleep from " + std::to_string(nav.Nodes()[best].mX) + "," + std::to_string(nav.Nodes()[best].mY) + " and roll off its screen",
            {regionFact(best)}, {{Key::Switch(World::HazardSwitch(slog.mId)), 1}}, 400, step);
        d.mActions.back().mSpend = {Key::kRocks, 1};
    }
}

const Entity* Domain::TimedMineFor(const NavGraph& nav, const World& world, const Entity& slig, s32* arm, s32* retreat)
{
    const s32 sligAt = !nav.Input().mIsAe && slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 ? SligNode(nav, slig) : -1;
    if (sligAt < 0)
    {
        return nullptr;
    }
    const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
    const NavNode& at = nav.Nodes()[sligAt];
    const s32 cell = NavGraph::GridStep(at.mHalf);
    for (const Entity& mine : world.mEntities)
    {
        // (by it on its floor, within the blast: GroundExplosion's widest is 80 either way)
        const s32 mx = mine.CentreX();
        // (and only one as quick as the one it was measured with, 30 frames: Paramonia's path 1, the mine of 2492 that ticks
        // 90, slapped from 2463 by the Slig of 2536, which shot him first six times over)
        if (mine.mKind != EntityKind::eTimedMine || mine.mGone || mine.mHalf != slig.mHalf || std::abs(mx - sx) > 60 || mx == sx || mine.mInputs[0] <= 0 ||
            mine.mInputs[0] > 30)
        {
            continue;
        }
        const s32 away = sx > mx ? -1 : 1;
        const s32 by = nav.NodeAt(mx + away * cell, at.mY, at.mHalf, 12);
        if (by < 0 || nav.Nodes()[by].mLine != at.mLine)
        {
            continue;
        }
        // (and back along that way out of it: 150 off, as measured)
        s32 back = -1;
        for (std::size_t n = 0; n < nav.Nodes().size() && back < 0; n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (c.mLine == at.mLine && (c.mX - mx) * away >= 150 && (c.mX - mx) * away < 175)
            {
                back = static_cast<s32>(n);
            }
        }
        // (with a low ceiling between, rolled under: the tube that hides him from the Slig while he waits and rolls back,
        // its walls in the way of its sight. Out in the open he is shot as he turns to roll back.)
        bool tube = false;
        for (const NavNode& c : back >= 0 ? nav.Nodes() : NoneOf<NavNode>())
        {
            tube = tube || (c.mLine == at.mLine && c.mLow && (c.mX - nav.Nodes()[back].mX) * away < 0 && (c.mX - nav.Nodes()[by].mX) * away > 0);
        }
        if (back < 0 || !tube)
        {
            continue;
        }
        if (arm)
        {
            *arm = by;
        }
        if (retreat)
        {
            *retreat = back;
        }
        return &mine;
    }
    return nullptr;
}

// AO: a Slig by a timed mine on its floor, got with the mine: to the cell beside it on the far side from the Slig, crouched
// (by a roll, under the low ceiling there), the mine slapped, and back out of its blast at a roll while it ticks. The Rupture
// Farms return's path 4: "Quickly roll into the tube and arm the bomb and roll back out. The Slig will wake up but only in
// time to die and not shoot you." Measured: rolled from 3337 to 3562 and the mine of 3587 slapped, back at 3437; the Slig of
// 3612, woken by the roll, gone as it shot, him untouched. The same with the Slig woken by the alarm before he came.
void Domain::Builder::TimedMines()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& slig : nav.Input().mIsAe ? NoneOf<Entity>() : world.mEntities)
    {
        s32 arm = -1;
        s32 retreat = -1;
        const Entity* mine = slig.mKind == EntityKind::eSlig ? TimedMineFor(nav, world, slig, &arm, &retreat) : nullptr;
        if (!mine || d.mRegions[arm] < 0 || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eArmMine;
        step.mTarget = slig.mId + 1;
        step.mEntity = mine->mId;
        step.mEdge = arm;
        step.mOther = static_cast<u32>(retreat);
        add("Arm TimedMine#" + std::to_string(mine->mId) + " from " + std::to_string(nav.Nodes()[arm].mX) + "," + std::to_string(nav.Nodes()[arm].mY) + " for Slig#" +
                std::to_string(slig.mId),
            {regionFact(arm)}, {{Key::Mud(slig.mId), 2}}, 300, step);
    }
    // (and a Slog the map has asleep on the far side of a timed mine on its floor: the mine slapped from the cell beside it
    // away from the Slog, and off at a run, which wakes the Slog; it comes after him and is at the mine as it goes off
    // (ArmMineTask's slog). paramonia_temple path 7: "Crouch and arm the bomb then roll/run to the right. The Slog will wake
    // up and chase you arriving at the bomb about the same time it goes off." The mine of 411 ticks 60 frames, the Slog of
    // 291; measured, ran from 440 to 590 and it was gone.)
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (nav.Input().mIsAe || slog.mGone || d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}))
        {
            continue;
        }
        const s32 sx = slog.CentreX();
        for (const Entity& mine : world.mEntities)
        {
            const s32 mx = mine.CentreX();
            if (mine.mKind != EntityKind::eTimedMine || mine.mGone || mine.mHalf != slog.mHalf || std::abs(mine.mY2 - slog.mY2) > 20 || std::abs(mx - sx) < 60 ||
                std::abs(mx - sx) > 200 || mine.mInputs[0] <= 0 || mine.mInputs[0] > 90)
            {
                continue;
            }
            const s32 away = mx > sx ? 1 : -1;
            const s32 arm = nav.NodeAt(mx + away * NavGraph::GridStep(slog.mHalf), slog.mY2, slog.mHalf, 12);
            if (arm < 0 || d.mRegions[arm] < 0)
            {
                continue;
            }
            // (and on along that floor out of its blast, as far as he ran)
            s32 back = -1;
            for (std::size_t n = 0; n < nav.Nodes().size() && back < 0; n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mLine == nav.Nodes()[arm].mLine && !c.mHazard && (c.mX - mx) * away >= 170 && (c.mX - mx) * away < 200)
                {
                    back = static_cast<s32>(n);
                }
            }
            if (back < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eArmMine;
            step.mEntity = mine.mId;
            step.mEdge = arm;
            step.mOther = static_cast<u32>(back);
            step.mSetSlog = slog.mId + 1;
            add("Arm TimedMine#" + std::to_string(mine.mId) + " from " + std::to_string(nav.Nodes()[arm].mX) + "," + std::to_string(nav.Nodes()[arm].mY) + " for Slog#" +
                    std::to_string(slog.mId),
                {regionFact(arm)}, {{Key::Switch(World::HazardSwitch(slog.mId)), 1}}, 300, step);
            break;
        }
    }
}

NavGraph::EdgeCost Domain::SligWays(const NavGraph& nav, const World& world, bool liveLifts)
{
    // (along floors, on lifts and down off ends: a Slig neither hops nor climbs. Not down onto a lift's stop: the lift is
    // ridden, and where it is the floor goes on onto it. Scrabania's path 7, off 6509,1179 onto the stop of 1259 under
    // the lift that stood at 1179 beside it.)
    // (and onto a lift's stop, or off one on it, only where the lift is: walked onto where it isn't, it goes down the shaft.
    // The same lift's 1259 stop, the lift up at 1179.)
    return [&nav, &world, liveLifts](const NavEdge& e) -> s32
    {
        // (nor off the side of a lift's platform where the lift goes on down: ridden down, not dropped off. Off 6584,1179 it
        // came down by the lift's stop at 1259 with the lift still up. Off its bottom stop, as ever.)
        bool lower = false;
        const NavNode& at = nav.Nodes()[e.mFrom];
        if (e.mKind == EdgeKind::eFall && at.mLiftStop >= 0)
        {
            const NavFeature& stop = nav.Input().mFeatures[static_cast<std::size_t>(at.mLiftStop)];
            for (const NavFeature& other : nav.Input().mFeatures)
            {
                lower = lower || (other.mKind == FeatureKind::eLiftStop && other.mB == stop.mB && other.mY1 > stop.mY1 + 20);
            }
        }
        const bool ways = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eLift || (e.mKind == EdgeKind::eFall && nav.Nodes()[e.mTo].mLiftStop < 0 && !lower);
        // (a hazard gone for good is no bar: Scrabania's path 8, the mines the ring has blown up)
        const NavNode& onto = nav.Nodes()[e.mTo];
        const bool hazard = onto.mHazard && !(onto.mClear >= 0 && world.Switch(nav.Input().mFeatures[static_cast<std::size_t>(onto.mClear)].mSwitch) != 0);
        if (!ways || nav.Nodes()[e.mFrom].mRide || onto.mRide || hazard || (liveLifts && OntoLiftAway(nav, world, e)))
        {
            return -1;
        }
        const s32 stop = nav.Nodes()[e.mFrom].mLiftStop;
        if (liveLifts && e.mKind == EdgeKind::eLift && stop >= 0)
        {
            const NavFeature& f = nav.Input().mFeatures[static_cast<std::size_t>(stop)];
            if (!world.LiftAtStop(f.mX1, f.mX2, nav.Nodes()[e.mFrom].mY, f.mA != 0))
            {
                return -1;
            }
        }
        return e.mCost;
    };
}

NavGraph::EdgeCost Domain::SligWaysOnto(const NavGraph& nav, const World& world, s32 mineNode)
{
    const NavGraph::EdgeCost base = SligWays(nav, world, true);
    return [&nav, base, mineNode](const NavEdge& e) -> s32
    {
        if (e.mTo == mineNode && e.mFrom != mineNode && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall) && !nav.Nodes()[e.mFrom].mRide)
        {
            return e.mCost;
        }
        return e.mFrom == mineNode ? -1 : base(e);
    };
}

NavGraph::EdgeCost Domain::SligWaysPastWalls(const NavGraph& nav, const World& world, bool liveLifts, s32 openSwitch)
{
    // (AO: an electric wall that is on kills it, and the plain way doesn't know walls. The Rupture Farms return's path 11: sent
    // to the lever of 113 first, past the wall of 114 at 2338 that the other lever turns off, it was burnt there.)
    const NavGraph::EdgeCost base = SligWays(nav, world, liveLifts);
    return [&nav, &world, base, openSwitch](const NavEdge& e) -> s32
    {
        s32 sw = 0;
        s32 value = 0;
        if (!nav.Input().mIsAe && nav.BeamOf(e) >= 0 && nav.Condition(e, &sw, &value) && sw != openSwitch && world.Switch(sw) != value)
        {
            return -1;
        }
        return base(e);
    };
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

bool Domain::KennelsAround(const World& world, const Entity& lever, s32* midX, bool* firstLeft)
{
    // (where a Slog comes out: the left of its kennel's box. The Rupture Farms return's path 11, the lever of 113 between the
    // kennels of 1231..1255 (its own switch) and 1671..1695 (115, a timer 30 frames on): they come out one at a time, the
    // game's count of Slogs being for them all. The guide: "Pull the lever in this room from the right side and shoot the Slog
    // coming in from the left with a SINGLE shot. Turn and shoot the Slog now coming from behind you." Measured by hand
    // (rf/exp/br_s3.txt): the Slig taken over stood at 1489, pulled facing left; a tap of fire, the hit 6 frames on, it can
    // turn 5 after the hit, the turn takes 12, and turned at once for the other kennel each time, all 24 were shot, none nearer
    // than 81 (they leap from about 60). Pulled from 1439 facing right, the first from the left got it as it turned.)
    s32 left = -1;
    s32 right = -1;
    s32 own = 0;
    const s32 cx = lever.CentreX();
    for (const std::array<s32, 4>& sp : world.mSlogSpawners)
    {
        const s32 out = sp[0] - 12;
        if (sp[3] <= 1 || std::abs(sp[1] - lever.mY2) > 40 || std::abs(sp[0] - cx) > 640)
        {
            continue;
        }
        if (sp[0] < cx && (left < 0 || out > left))
        {
            left = out;
        }
        if (sp[0] > cx && (right < 0 || out < right))
        {
            right = out;
        }
        if (sp[2] == lever.mSwitch && (own == 0 || std::abs(sp[0] - cx) < std::abs(own - cx)))
        {
            own = sp[0];
        }
    }
    if (left < 0 || right < 0)
    {
        return false;
    }
    *midX = (left + right) / 2;
    if (firstLeft)
    {
        *firstLeft = own != 0 ? own < cx : cx - left < right - cx;
    }
    return true;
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

// A thing dropped from the ceiling by a lever onto the beat of a Slig awake under it: pulled as the Slig walks under it.
// (Scrabania's path 1: "Wait for the Slig to come back and walk across the crack in the ground that looks like an X.
// Pull the lever to smash the Slig.")
void Domain::Builder::SligSmashes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& drop : world.mEntities)
    {
        if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch <= 1 || world.Switch(drop.mSwitch) != 0)
        {
            continue;
        }
        // (where it lands: the first floor under it)
        s32 floorY = 0;
        s32 landLine = -1;
        for (const NavNode& n : nav.Nodes())
        {
            if (!n.mRide && n.mHalf == drop.mHalf && std::abs(n.mX - drop.CentreX()) <= NavGraph::GridStep(drop.mHalf) && n.mY > drop.mY1 && (landLine < 0 || n.mY < floorY))
            {
                landLine = n.mLine;
                floorY = n.mY;
            }
        }
        for (const Entity& slig : landLine >= 0 ? world.mEntities : NoneOf<Entity>())
        {
            const s32 at = slig.mKind == EntityKind::eSlig ? SligNode(nav, slig) : -1;
            if (at < 0 || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != drop.mHalf || d.mStart.Has({Key::Mud(slig.mId), 2}) || nav.Nodes()[at].mLine != landLine ||
                slig.mBeatMax <= slig.mBeatMin || drop.CentreX() < slig.mBeatMin || drop.CentreX() > slig.mBeatMax)
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                const s32 use = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == drop.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                // (not from its floor: it would see him at the lever)
                if (use < 0 || nav.Nodes()[use].mLine == landLine)
                {
                    continue;
                }
                DomainStep step;
                step.mKind = StepKind::eSmashSlig;
                step.mEntity = lever.mId;
                step.mOther = slig.mId;
                step.mEdge = use;
                add("Drop Dropper#" + std::to_string(drop.mId) + " on Slig#" + std::to_string(slig.mId) + " with Lever#" + std::to_string(lever.mId), {regionFact(use), {Key::Mud(slig.mId), 0}},
                    {{Key::Mud(slig.mId), 2}}, 400, step);
            }
        }
    }
}

// AE, saving them: a Slig awake that stands under a drill a lever of its own floor drops (by way of a timer or not), that
// lever reached by a hop onto its floor from a ledge that is climbed up to from below. Hung from the ledge until it turns
// its back, up, and the hop over to hang from the end of its floor; up again as it next turns its back, and the lever
// pulled: the drill comes down on it before it has turned round (HangDrillSligTask). TrapSligTask::Find wants the lever
// off the Slig's floor. Bonewerkz' path 3, Secret 24, the Slig of 562,860 under the drill of 550..575 and the lever of
// 587: "Jump and hang from the right ledge, hoist up, turn around and hop after the Slig turns away, to hang from the
// middle platform. When he turns again, immediately hoist up and pull the lever to kill him." The Mudokons level with it
// on its screen are rescued once it is dead: the plan with it alive went onto the lift of its floor and he was shot.
void Domain::Builder::HangDrillSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!nav.Input().mIsAe || !nav.Input().mSaves)
    {
        return;
    }
    for (const Entity& slig : world.mEntities)
    {
        const s32 at = slig.mKind == EntityKind::eSlig ? SligNode(nav, slig) : -1;
        if (at < 0 || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = nav.Nodes()[at].mY;
        bool found = false;
        for (const Entity& drill : world.mEntities)
        {
            // (one that comes down once when its switch goes on, onto the Slig where it stands, and a beat no wider than
            // the drill and two cells each side: it turns on the spot under it, Slig::WaitOrWalk stopping it two cells
            // short of an end. The bounds of Secret 24's Slig are 525..624, the drill 550..575.)
            if (drill.mKind != EntityKind::eDrill || drill.mGone || drill.mInputs[0] != 2 || drill.mHalf != slig.mHalf || drill.mSwitch <= 1 || world.Switch(drill.mSwitch) != 0 ||
                drill.mX2 - drill.mX1 > drill.mY2 - drill.mY1 || std::abs(drill.mY2 - sy) > 15 || sx < drill.mX1 || sx > drill.mX2 ||
                (slig.mBeatMax > slig.mBeatMin && (slig.mBeatMin < drill.mX1 - 2 * NavGraph::GridStep(slig.mHalf) || slig.mBeatMax > drill.mX2 + 2 * NavGraph::GridStep(slig.mHalf))))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mHalf != slig.mHalf || world.Switch(lever.mSwitch) != 0)
                {
                    continue;
                }
                bool drops = lever.mSwitch == drill.mSwitch;
                for (const Entity& timer : world.mEntities)
                {
                    drops = drops || (timer.mKind == EntityKind::eSwitchLogic && timer.mHoldOnly && timer.mInputs[0] == lever.mSwitch && timer.mSwitch == drill.mSwitch && timer.mInputs[5] <= 5);
                }
                if (!drops)
                {
                    continue;
                }
                const s32 lx = lever.CentreX();
                for (std::size_t i = 0; i < nav.Edges().size(); i++)
                {
                    // (the hop lands on the Slig's floor a cell from the lever, the lever between there and the Slig, from
                    // a ledge on the far side of it)
                    const NavEdge& hop = nav.Edges()[i];
                    if (hop.mKind != EdgeKind::eHop)
                    {
                        continue;
                    }
                    const NavNode& land = nav.Nodes()[hop.mTo];
                    const NavNode& from = nav.Nodes()[hop.mFrom];
                    if (land.mLine != nav.Nodes()[at].mLine || from.mLine == land.mLine || std::abs(lx - land.mX) > 30 || (lx - land.mX) * (sx - land.mX) <= 0 || std::abs(sx - land.mX) <= std::abs(lx - land.mX) ||
                        (from.mX - land.mX) * (sx - land.mX) >= 0 || std::abs(from.mY - land.mY) > 45)
                    {
                        continue;
                    }
                    s32 hoist = -1;
                    for (std::size_t k = 0; k < nav.Edges().size() && hoist < 0; k++)
                    {
                        const NavEdge& up = nav.Edges()[k];
                        if (up.mKind == EdgeKind::eHoistUp && up.mTo == hop.mFrom && nav.Nodes()[up.mFrom].mY > from.mY + 40)
                        {
                            hoist = static_cast<s32>(k);
                        }
                    }
                    if (hoist < 0)
                    {
                        continue;
                    }
                    DomainStep step;
                    step.mKind = StepKind::eHangDrillSlig;
                    step.mEntity = lever.mId;
                    step.mOther = slig.mId;
                    step.mEdge = static_cast<s32>(i);
                    step.mTarget = static_cast<u32>(hoist);
                    add("Drop Drill#" + std::to_string(drill.mId) + " on Slig#" + std::to_string(slig.mId) + " with Lever#" + std::to_string(lever.mId) + ", hung from its floor's end at " + std::to_string(land.mX) + "," +
                            std::to_string(land.mY),
                        {regionFact(nav.Edges()[static_cast<std::size_t>(hoist)].mFrom), {Key::Mud(slig.mId), 0}, {Key::Switch(lever.mSwitch), 0}},
                        {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, regionFact(hop.mTo)}, 400, step);
                    found = true;
                }
            }
        }
        if (!found)
        {
            continue;
        }
        // (the rescues of the Mudokons level with it on its screen: with it dead)
        const s32 cam = nav.CameraOf(sx, sy - 5);
        for (Goap::Action& a : d.mActions)
        {
            const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
            const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
            if (!mud || mud->mGone || mud->mHalf != slig.mHalf)
            {
                continue;
            }
            // (where it is, or where the map put it: one on a lift the zone by it has sent down is back up on it after)
            const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
            const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
            const bool level = (std::abs(my - sy) <= 30 && nav.CameraOf(mx, my - 5) == cam) || (std::abs(mud->mY2 - sy) <= 30 && nav.CameraOf(mud->CentreX(), mud->mY2 - 5) == cam);
            if (level && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(slig.mId), 2}) == a.mPre.end())
            {
                a.mPre.push_back({Key::Mud(slig.mId), 2});
            }
        }
    }
    // A Mudokon the map puts on a lift's stop that a lift mover brings the lift to, carried off it now (a zone has sent the
    // lift down): brought back up by that mover's switch before it is rescued. Secret 24: #20022 on lift 21, sent down
    // into the drills of 28 by the zone of switch 20, "You should pull that Mudokon out of the fire in the nick of time"
    // with the lever of 29. Led off the lift at the bottom instead, it was drilled.
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        if (!mud || mud->mGone || !mud->mLive)
        {
            continue;
        }
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eLiftStop && f.mSwitch > 1 && world.Switch(f.mSwitch) == 0 && mud->CentreX() >= f.mX1 && mud->CentreX() <= f.mX2 && std::abs(mud->mY2 - f.mY1) <= 10 &&
                std::abs(mud->mLiveY - f.mY1) > 30 && mud->mLiveX >= f.mX1 && mud->mLiveX <= f.mX2 && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(f.mSwitch), 1}) == a.mPre.end())
            {
                a.mPre.push_back({Key::Switch(f.mSwitch), 1});
            }
        }
    }
}

// AO's ring Mudokons: hello, and its code back, from beside it: the ring's power, or its lever pulled. And with the
// ring's power, a chant on a screen with bombs blows them up. (Scrabania's path 2: "obtain the Spirit Rings by saying
// 'Hello' then repeating the following whistles ... head right and chant to eliminate the mine"; "Say 'Hello' then
// offer up the password ... to make him pull the lever".)
// A rock lying on a floor: from the cell on it, crouched (Abe::Motion_21_StandToCrouch picks up what is under him)
void Domain::Builder::PickUps()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    for (const RockAt& rock : world.mLooseRocks)
    {
        const s32 cell = nav.NodeAt(rock.mX, rock.mY, rock.mHalf, 12);
        if (cell < 0 || nav.Nodes()[cell].mHazard || nav.Nodes()[cell].mRide || std::abs(nav.Nodes()[cell].mX - rock.mX) > NavGraph::GridStep(rock.mHalf) / 2)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::ePickUp;
        step.mEdge = cell;
        const std::size_t index = static_cast<std::size_t>(&rock - world.mLooseRocks.data());
        add("Pick up the rock at " + std::to_string(rock.mX) + "," + std::to_string(rock.mY), {regionFact(cell), {Key::kRocks, world.mRocks}, {Key::RockTaken(index), 0}},
            {{Key::kRocks, world.mRocks + 1}, {Key::RockTaken(index), 1}}, 150, step);
    }
}

// AO: a way past flying mines that never leave the time for it (GoToTask, World::mMineBlocked): rocks thrown at them from
// where he stands before it, each as one comes to where the rock goes (RockBombsTask). A rock sets one off
// (MovingBomb::VOnThrowableHit) and its blast takes those by it. The Stock Yards' way back, path 4: "Four mines are
// circling in a pretty cool pattern. If you are good you can take all four out with the 2 rocks you brought with you."
// (one rock to the plan: what is left is planned for again once it has gone up)
void Domain::Builder::FlyingMineRocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // (not where what he throws is grenades: one goes through a flying mine and off where it lands. Zulag 3's Door #2,
    // path 5, the mines of the lever of 329: 4 deaths "with rocks" that were the boom machine's grenades.)
    if (nav.Input().mIsAe || !world.mRealRocks)
    {
        return;
    }
    std::set<std::pair<s32, std::vector<u32>>> done;
    for (const auto& blocked : world.mMineBlocked)
    {
        if (blocked.first < 0 || blocked.first >= static_cast<s32>(nav.Edges().size()))
        {
            continue;
        }
        // (from a cell or two back from where the way past them begins, on its floor and in its region: there the mines
        // come round within reach of his arm as he throws, which is wider than he is. The Stock Yards' way back, path 4: at
        // 4461 the four that circle by the way out come to 4491, and he stood there with the rock in his hand till one had
        // him.)
        s32 from = nav.Edges()[blocked.first].mFrom;
        {
            const NavNode& start = nav.Nodes()[from];
            const s32 back = nav.Edges()[blocked.first].mLeft ? 1 : -1;
            const s32 cell = NavGraph::GridStep(start.mHalf);
            for (s32 k = 2; k >= 1; k--)
            {
                const s32 n = nav.NodeAt(start.mX + back * k * cell, start.mY, start.mHalf, 12);
                if (n >= 0 && nav.Nodes()[n].mLine == start.mLine && !nav.Nodes()[n].mHazard && !nav.AtScreenEdge(n) && mD.mRegions[n] == mD.mRegions[from])
                {
                    from = n;
                    break;
                }
            }
        }
        std::vector<Goap::Fact> gives;
        std::vector<u32> live;
        for (const u32 id : blocked.second)
        {
            const Entity* bomb = world.Find(id);
            if (bomb && world.Switch(bomb->mSwitch) == 0)
            {
                gives.push_back({Key::Switch(bomb->mSwitch), 1});
                live.push_back(id);
            }
        }
        if (gives.empty() || !done.insert({from, live}).second)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eRockBombs;
        step.mEdge = from;
        add("Blow up the " + std::to_string(live.size()) + " flying mines by " + std::to_string(nav.Nodes()[nav.Edges()[blocked.first].mTo].mX) + "," + std::to_string(nav.Nodes()[nav.Edges()[blocked.first].mTo].mY) +
                " with rocks from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY),
            {regionFact(from)}, gives, 300, step);
        mD.mActions.back().mSpend = {Key::kRocks, 1};
    }
    // (and a flying mine going round the screen of a sack hopped into (RockSackThing), while it goes: from the cell of the
    // floor hopped off that is farthest from it on that screen, step.mOther 3, which Bot::Replan sees to before stocking up
    // there. Timed, the hops and the ways to and from the sack died to it again and again, and he left with a rock short.
    // The Stock Yards' way back, path 4: "Pick up the rock and climb back up on the left. You can now throw the rock and take
    // out the hovering mine. Make sure you are standing far to the left so the shockwave doesn't kill you.")
    std::set<s32> sackEdges;
    for (const DomainStep& sack : mD.mSteps)
    {
        if (sack.mKind == StepKind::eRocks && (sack.mOther == 1 || sack.mOther == 2) && sack.mEdge >= 0 && sack.mEdge < static_cast<s32>(nav.Edges().size()))
        {
            sackEdges.insert(sack.mEdge);
        }
    }
    for (const s32 edge : sackEdges)
    {
        const s32 offNode = nav.Edges()[edge].mFrom;
        const NavNode& off = nav.Nodes()[offNode];
        const s32 cam = nav.CameraOf(off.mX, off.mY - 5);
        bool going = false;
        for (const BombCycle::Seen& seen : world.mBombs)
        {
            going = going || (seen.mHalf == off.mHalf && nav.CameraOf(seen.mX / 256, seen.mY / 256 - 5) == cam);
        }
        std::vector<Goap::Fact> gives;
        std::vector<u32> live;
        s32 bombX = 0;
        s32 bombY = 0;
        for (const Entity& bomb : going ? world.mEntities : NoneOf<Entity>())
        {
            if (bomb.mKind == EntityKind::eMovingBomb && !bomb.mGone && world.Switch(bomb.mSwitch) == 0 && bomb.mHalf == off.mHalf && nav.CameraOf(bomb.CentreX(), bomb.mY2 - 5) == cam)
            {
                gives.push_back({Key::Switch(bomb.mSwitch), 1});
                live.push_back(bomb.mId);
                bombX = bomb.CentreX();
                bombY = bomb.mY2;
            }
        }
        if (gives.empty())
        {
            continue;
        }
        // (the farthest on the floor hopped off, else in its region)
        s32 from = -1;
        s32 fromDist = -1;
        for (s32 pass = 0; pass < 2 && from < 0; pass++)
        {
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& at = nav.Nodes()[n];
                if (at.mHalf != off.mHalf || at.mHazard || at.mRide || at.mLow || nav.AtScreenEdge(n) || nav.CameraOf(at.mX, at.mY - 5) != cam || mD.mRegions[n] != mD.mRegions[offNode] ||
                    (pass == 0 && at.mLine != off.mLine))
                {
                    continue;
                }
                const s32 dist = std::abs(at.mX - bombX) + std::abs(at.mY - bombY);
                if (dist > fromDist)
                {
                    from = n;
                    fromDist = dist;
                }
            }
        }
        if (from < 0 || !done.insert({from, live}).second)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eRockBombs;
        step.mEdge = from;
        step.mOther = 3;
        add("Blow up the " + std::to_string(live.size()) + " flying mines by the rock sack hopped into off " + std::to_string(off.mX) + "," + std::to_string(off.mY) + " with rocks from " +
                std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY),
            {regionFact(from)}, gives, 300, step);
        mD.mActions.back().mSpend = {Key::kRocks, 1};
    }
}

void Domain::Builder::AlarmSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    for (const auto& alarm : AlarmSpawners(nav, world))
    {
        std::set<s32> regions;
        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& top = nav.Nodes()[e.mFrom];
            if (e.mKind != EdgeKind::eHoistDown || InBeamArea(top, *alarm.second) || !InBeamArea(nav.Nodes()[e.mTo], *alarm.second) || top.mRide || !regions.insert(mD.mRegions[e.mFrom]).second)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eAlarmHang;
            step.mEdge = e.mFrom;
            step.mEntity = alarm.first->mId;
            step.mOther = static_cast<u32>(alarm.second->mAlarm);
            add("Set off the alarm for Slig#" + std::to_string(alarm.first->mId) + " hung from " + std::to_string(top.mX) + "," + std::to_string(top.mY), {regionFact(e.mFrom)},
                {{Key::Switch(World::HazardSwitch(alarm.first->mId)), 1}}, 400, step);
        }
    }
}

// AO: the beast he rides eating honey is only got off it by bees: a nest's swarm let out after him, and led past it (Elum's
// VTakeDamage from the BeeSwarm, then Brain_1_HoneyAddiction gives the honey up). From three cells past it on the side
// away from the nest. Scrabania's path 4: "Pull the lever and jump back down. Run to the left right past the Elum. The
// bees will swarm him until he loses his appetite."
// AO: Paramites up webs over a floor (they come down once he is past them, Paramite::Brain_1_SurpriseWeb), with a foot switch
// on the way back whose rocks come down behind it, on the side they come from: run in past them to set them coming down, back
// at a run to the rocks' far side, to the switch through what is between at a roll as they follow, off the switch a cell and
// on again as they set upon him: the rocks come down on them (PlateAmbushTask). Measured, paramonia_temple path 5 (build-bot/
// t2/p5m.txt): run from 3612 to 4561 past the webs of 4436 and 4536, back at a run to 3612, 40 frames there, walked to 3562
// and rolled to the switch of 9 at 3412: its rock had one of them at 3662; off to 3387, and on again 50 frames after the roll
// ended, as the other two ran at him: the rocks had both. The walkthrough: "Drop and roll in mid-run to slip beneath the
// barrier and roll across the plate just in time to crush the pursuing Paramites." What it gives: the corners of the
// Paramites that patrol that floor (World::ParamiteCornerSwitch), gone with them.
void Domain::Builder::PlateAmbushes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe)
    {
        return;
    }
    // (the webs that are dead: their floors open, GameView's MarkPlateWebs)
    for (const Entity& web : world.mEntities)
    {
        if (web.mKind == EntityKind::eParamite && web.mInputs[0] != 0 && world.Switch(World::HazardSwitch(web.mId)) != 0)
        {
            mD.mStart.Set(Key::Switch(World::HazardSwitch(web.mId)), 1);
        }
    }
    for (const Entity& plate : world.mAoPlates)
    {
        if (plate.mGone || plate.mInputs[0] != 1 || plate.mSwitch <= 1)
        {
            continue;
        }
        const s32 px = plate.CentreX();
        const s32 cell = NavGraph::GridStep(plate.mHalf);
        // (its rocks, all on one side of it within 220)
        s32 dir = 0;
        s32 far = 0;
        for (const Entity& drop : world.mEntities)
        {
            if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch != plate.mSwitch || drop.mHalf != plate.mHalf || drop.mY2 >= plate.mY2)
            {
                continue;
            }
            const s32 off = drop.CentreX() - px;
            if (std::abs(off) < 50 || std::abs(off) > 220 || (dir != 0 && (off > 0 ? 1 : -1) != dir))
            {
                dir = 99;
                break;
            }
            dir = off > 0 ? 1 : -1;
            far = dir > 0 ? std::max(far, drop.CentreX()) : (far == 0 ? drop.CentreX() : std::min(far, drop.CentreX()));
        }
        if (dir != 1 && dir != -1)
        {
            continue;
        }
        // (the webs beyond them, and the floor under: that of a Paramite of the map that patrols, by its height)
        s32 webFar = 0;
        for (const Entity& web : world.mEntities)
        {
            const s32 wx = web.CentreX();
            if (web.mKind == EntityKind::eParamite && !web.mGone && web.mInputs[0] != 0 && web.mHalf == plate.mHalf && (wx - far) * dir > 300 && (wx - far) * dir < 1500)
            {
                webFar = webFar == 0 ? wx : (dir > 0 ? std::max(webFar, wx) : std::min(webFar, wx));
            }
        }
        if (webFar == 0)
        {
            continue;
        }
        std::vector<Goap::Fact> gives;
        // (the webs' own: their floor is shut till they are dead, GameView's MarkPlateWebs)
        for (const Entity& web : world.mEntities)
        {
            const s32 wx = web.CentreX();
            if (web.mKind == EntityKind::eParamite && web.mInputs[0] != 0 && web.mHalf == plate.mHalf && (wx - far) * dir > 300 && (wx - far) * dir < 1500)
            {
                if (web.mGone)
                {
                    mD.mStart.Set(Key::Switch(World::HazardSwitch(web.mId)), 1);
                }
                else
                {
                    gives.push_back({Key::Switch(World::HazardSwitch(web.mId)), 1});
                }
            }
        }
        s32 floorY = 0;
        for (const Entity& para : world.mEntities)
        {
            if (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mInputs[5] != 0 && para.mHalf == plate.mHalf && para.mInputs[6] <= webFar + 30 && para.mInputs[7] >= webFar - 30)
            {
                floorY = para.mInputs[5];
                for (s32 side = 0; side <= 1; side++)
                {
                    if (world.Switch(World::ParamiteCornerSwitch(para.mId, side)) == 0)
                    {
                        gives.push_back({Key::Switch(World::ParamiteCornerSwitch(para.mId, side)), 1});
                    }
                }
            }
        }
        if (gives.empty())
        {
            continue;
        }
        // (the cells: past the last web, the rocks' far side, two cells back from there toward the switch, the switch, and
        // the cell off it on the near side)
        const s32 past = nav.NodeAt(webFar + dir * cell, floorY, plate.mHalf, 12);
        // (a foot switch's TLV reaches down below the floor it is set in: its bottom is some 22 under it)
        const s32 back = nav.NodeAt(far, plate.mY2, plate.mHalf, 30);
        const s32 on = nav.NodeAt(px, plate.mY2, plate.mHalf, 30);
        const s32 off = on >= 0 ? nav.NodeAt(nav.Nodes()[on].mX - dir * cell, nav.Nodes()[on].mY, plate.mHalf, 12) : -1;
        if (past < 0 || back < 0 || on < 0 || off < 0 || mD.mRegions[back] < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::ePlateAmbush;
        step.mEntity = static_cast<u32>(on);
        step.mEdge = back;
        step.mOther = static_cast<u32>(past) | (static_cast<u32>(off) << 16);
        add("Set the web Paramites by " + std::to_string(webFar) + " coming down and drop the rocks of foot switch " + std::to_string(plate.mSwitch) + " at " + std::to_string(px) +
                " on them",
            {regionFact(back)}, gives, 900, step);
    }
}

// AO: a Paramite that patrols its floor, led over a foot switch that drops a rock behind him, onto it. One on its own
// follows him some 200 behind as he walks away from it, and stops when he does (measured: paramonia_temple path 5, from
// 560 by the Paramite of 465, walked right without a stop over the switch of 8 at 2577..2601 and on to 2676, it came on
// behind him from screen to screen, and the rock of 2503 had it at 2477, about 30 frames after he was on the switch;
// stopped at 2638, it stopped at 2438 and the rock missed). Away from its floor it is no longer to be feared at its
// corners (World::ParamiteCornerSwitch), dead or not. The walkthrough: "you will capture the attention of a Paramite who
// will follow you to the previous screen ... Keep on running to the right crossing a pressure plate and crushing the
// pursuing Paramite."
void Domain::Builder::PlateLures()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mInputs[0] != 0 || para.mInputs[5] == 0)
        {
            continue;
        }
        const s32 sw0 = World::ParamiteCornerSwitch(para.mId, 0);
        const s32 sw1 = World::ParamiteCornerSwitch(para.mId, 1);
        // (its corners as they are now, meat or no meat: ParamiteCorners sets them only when he carries some, and with none
        // a Paramite crushed by the rock of a foot switch was still feared at its corner. paramonia_temple path 5.)
        for (const s32 sw : {sw0, sw1})
        {
            if (world.Switch(sw) != 0)
            {
                mD.mStart.Set(Key::Switch(sw), 1);
            }
        }
        if (para.mGone || (world.Switch(sw0) != 0 && world.Switch(sw1) != 0))
        {
            continue;
        }
        const s32 floorY = para.mInputs[5];
        s32 px = para.mX1;
        bool away = false;
        for (const ParamiteAt& p : world.mParamites)
        {
            if (p.mId == para.mId)
            {
                px = p.mX;
                away = std::abs(p.mY - floorY) > 30;
            }
        }
        const s32 cell = NavGraph::GridStep(para.mHalf);
        bool added = away;
        for (const Entity& plate : world.mAoPlates)
        {
            if (added || plate.mGone || plate.mInputs[0] != 1 || plate.mSwitch <= 1 || plate.mHalf != para.mHalf || std::abs(plate.mY2 - floorY) > 30)
            {
                continue;
            }
            const s32 fx = plate.CentreX();
            const s32 dir = fx > px ? 1 : -1;
            // (a rock it drops behind him, between it and the switch)
            bool rock = false;
            for (const Entity& drop : world.mEntities)
            {
                const s32 behind = (fx - drop.CentreX()) * dir;
                rock = rock || (drop.mKind == EntityKind::eDropper && !drop.mGone && drop.mSwitch == plate.mSwitch && drop.mHalf == para.mHalf && drop.mY2 < floorY &&
                                (drop.CentreX() - px) * dir > 0 && behind >= 50 && behind <= 220);
            }
            if (!rock)
            {
                continue;
            }
            // (from three to five cells from it on that side, and on to two to five cells past the switch: along floors of
            // its height and walks alone, screen to screen. Past 2589 the floor goes on to 2663, at the screen's edge.)
            s32 from = -1;
            s32 to = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mHalf != para.mHalf || c.mRide || c.mHazard || std::abs(c.mY - floorY) > 10 || mD.mRegions[n] < 0)
                {
                    continue;
                }
                const s32 off = (c.mX - px) * dir;
                if (off >= 3 * cell && off <= 5 * cell && nav.CameraOf(c.mX, c.mY - 5) == nav.CameraOf(px, floorY - 5) && (from < 0 || off < (nav.Nodes()[from].mX - px) * dir))
                {
                    from = static_cast<s32>(n);
                }
                const s32 past = (c.mX - fx) * dir;
                if (past >= 2 * cell && past <= 5 * cell && (to < 0 || past < (nav.Nodes()[to].mX - fx) * dir))
                {
                    to = static_cast<s32>(n);
                }
            }
            if (from < 0 || to < 0)
            {
                continue;
            }
            std::vector<s32> way;
            const NavGraph::EdgeCost walks = [&nav, floorY](const NavEdge& e) -> s32
            {
                return e.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[e.mTo].mY - floorY) <= 10 ? 1 : -1;
            };
            if (!nav.FindPath(from, to, walks, way))
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::ePlateLure;
            step.mEntity = para.mId;
            step.mEdge = from;
            step.mOther = static_cast<u32>(to);
            add("Lead Paramite#" + std::to_string(para.mId) + " from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY) + " over the foot switch of " +
                    std::to_string(plate.mSwitch) + " at " + std::to_string(fx) + " to " + std::to_string(nav.Nodes()[to].mX),
                {regionFact(from)}, {{Key::Switch(sw0), 1}, {Key::Switch(sw1), 1}}, 600, step);
            added = true;
        }
    }
}

// AO: meat thrown to draw a Paramite off the corner of its floor (GameView's MarkParamiteCorners, World::ParamiteCornerSwitch):
// from a cell of that screen outside the corner, landing on its floor past the corner's inner end (away from it), so that
// it goes for the meat and eats it there (Paramite::Brain_5_SpottedMeat sees nothing else) while he is in the corner.
// FindMeat wants the meat on the screen shown, and under 100 off its height.
void Domain::Builder::ParamiteCorners()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || !world.CarriesMeat())
    {
        return;
    }
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mInputs[0] != 0 || para.mInputs[5] == 0)
        {
            continue;
        }
        const s32 floorY = para.mInputs[5];
        const s32 lo = para.mInputs[6];
        const s32 hi = para.mInputs[7];
        // (where it is now, or where the map puts it)
        s32 paraX = para.mX1;
        for (const ParamiteAt& p : world.mParamites)
        {
            paraX = p.mId == para.mId ? p.mX : paraX;
        }
        // (sides 0 and 1 its corners, 2 meat to keep it busy wherever it is: RollingBalls())
        for (s32 side = 0; side <= 2; side++)
        {
            const s32 sw = World::ParamiteCornerSwitch(para.mId, side);
            if (world.Switch(sw) != 0)
            {
                mD.mStart.Set(Key::Switch(sw), 1);
            }
            if (para.mGone || (side < 2 && para.mInputs[3 + side] == 0))
            {
                continue;
            }
            const s32 z1 = side == 0 ? lo : side == 1 ? para.mInputs[4] : paraX;
            const s32 z2 = side == 0 ? para.mInputs[3] : side == 1 ? hi : paraX - 1;
            // (its screen: that of the corner's cells, or its own; none, nothing to draw it off from)
            s32 cam = side == 2 ? nav.CameraOf(paraX, floorY - 5) : -1;
            for (const NavNode& c : nav.Nodes())
            {
                if (cam < 0 && c.mHalf == para.mHalf && !c.mRide && std::abs(c.mY - floorY) <= 10 && c.mX >= z1 && c.mX <= z2)
                {
                    cam = nav.CameraOf(c.mX, c.mY - 5);
                }
            }
            if (cam < 0)
            {
                continue;
            }
            std::map<s32, std::pair<s32, u32>> best;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf != para.mHalf || c.mHazard || c.mLow || mD.mRegions[n] < 0 || nav.CameraOf(c.mX, c.mY - 5) != cam || nav.AtScreenEdge(n) ||
                    (std::abs(c.mY - floorY) <= 10 && c.mX >= z1 && c.mX <= z2) || c.mY < floorY - 200 || c.mY > floorY + 10)
                {
                    continue;
                }
                for (s32 facing = 0; facing <= 1; facing++)
                {
                    const bool left = facing == 1;
                    u32 found = 0;
                    // (the lob first: measured, it comes down by him; thrown up facing left from 1614 it went on over the
                    // floor's end at 1502 and down to the floor under it)
                    for (const ThrowSpot::Kind kind : {ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eUp})
                    {
                        const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                        for (const ThrowArc::Point& pt : flight.mPoints)
                        {
                            if (pt.mY < floorY - 12)
                            {
                                continue;
                            }
                            // (where it comes down: on the floor, on that screen. In the corner by it will do: measured at 1614,1279
                            // in the Paramonian Temple's path 2, meat lobbed up came down at 1515 by the Paramite at 1525, and he
                            // ran past them to the hoist at 1514 and down it. Thrown on to the right it went over the screen's
                            // edge and came down on the next.)
                            if (std::abs(pt.mY - floorY) <= 12 && pt.mX > lo && pt.mX < hi && nav.CameraOf(pt.mX, floorY - 5) == cam)
                            {
                                found = static_cast<u32>(kind) * 2 + (left ? 1 : 0) + 1;
                            }
                            break;
                        }
                        if (found)
                        {
                            break;
                        }
                    }
                    const s32 dist = std::abs(c.mX - (side == 0 ? z2 : z1));
                    auto was = best.find(mD.mRegions[n]);
                    if (found && (was == best.end() || dist < std::abs(nav.Nodes()[was->second.first].mX - (side == 0 ? z2 : z1))))
                    {
                        best[mD.mRegions[n]] = {n, found - 1};
                    }
                }
            }
            // (the meat a spend only: facts match by equality, and a pre of one piece fails him carrying two)
            // (and for a corner, the others of its floor dealt with first: one piece draws off one, and another driven along
            // the floor into the corner goes for him with it. The Paramonian Temple's path 2: the one of camera 9 backed
            // off ahead of him into camera 8, by the one at the door, flattened by the rock of 2398 first in the guide.)
            std::vector<Goap::Fact> pre;
            for (const Entity& q : side < 2 ? world.mEntities : NoneOf<Entity>())
            {
                // (where it is now: one follows him off its own floor. The Paramonian Temple's path 4, the one of 2577,818 came
                // down after him to the floor of 1757 by the chime.)
                s32 qx = q.mX1;
                s32 qy = q.mY2;
                for (const ParamiteAt& live : world.mParamites)
                {
                    qx = live.mId == q.mId ? live.mX : qx;
                    qy = live.mId == q.mId ? live.mY : qy;
                }
                // (and one whose own floor gets to the corner: the floor of the one by the door goes on over the gap at 3462..3556
                // that the others of cameras 11 and 12 stay on their side of, and keeping them busy for it had him go to and fro
                // for meat till the one of camera 11 came on into camera 12 and killed him by the plate)
                const bool reaches = q.mInputs[5] == 0 || std::abs(q.mInputs[5] - floorY) > 10 || (q.mInputs[6] <= z2 && q.mInputs[7] >= z1);
                if (&q != &para && q.mKind == EntityKind::eParamite && !q.mGone && q.mInputs[0] == 0 && q.mHalf == para.mHalf && std::abs(qy - floorY) <= 30 && qx >= lo && qx <= hi && reaches)
                {
                    pre.push_back({Key::Switch(World::ParamiteCornerSwitch(q.mId, 2)), 1});
                }
            }
            for (const auto& entry : best)
            {
                pre.push_back(regionFact(entry.second.first));
                DomainStep step;
                step.mKind = StepKind::eMeatCorner;
                step.mEntity = para.mId;
                step.mEdge = entry.second.first;
                step.mOther = entry.second.second | (static_cast<u32>(side) << 8);
                add((side == 2 ? "Throw meat to keep Paramite#" + std::to_string(para.mId) + " busy at " + std::to_string(paraX) + "," + std::to_string(floorY) :
                                 "Throw meat to draw Paramite#" + std::to_string(para.mId) + " off the corner at " + std::to_string(z1) + ".." + std::to_string(z2) + "," + std::to_string(floorY)) +
                        " from " +
                        std::to_string(nav.Nodes()[entry.second.first].mX) + "," + std::to_string(nav.Nodes()[entry.second.first].mY),
                    pre, {{Key::Switch(sw), 1}}, 250, step);
                mD.mActions.back().mSpend = {Key::kMeat, 1};
                pre.pop_back();
            }
        }
    }
    // Or the honey sack hung over it knocked down with meat: its bees come out after him and set upon the Paramite on their
    // way, and it is stung to death (as Domain's KnockSack for the beast at honey; KnockSackTask). Its corners and its
    // being busy are had for good then, so it is the cheaper way: meat thrown to draw it off left it eating by the hoist
    // up at 590, where the one that drops off its web at 546 joined it, and the two killed him on his way out. The Paramonian Temple's path 2, the torch lever's Paramite: "Throw the meat to knock
    // the bee hive down. The bees will swarm the Paramite as he devours the meat." Measured: thrown forward from the ledge at
    // 590,2156 facing left (a ledge a little over the sack's top), the meat knocked the sack of 326,2162 down, the Paramite at
    // 337 was stung to death and he was not.
    for (const Entity& sack : world.mEntities)
    {
        if (sack.mKind != EntityKind::eHoneySack || sack.mGone)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(sack.mX1, sack.mY1);
        for (const Entity& para : world.mEntities)
        {
            if (para.mKind != EntityKind::eParamite || para.mGone || para.mInputs[0] != 0 || para.mInputs[5] == 0 || para.mHalf != sack.mHalf || std::abs(para.mX1 - sack.mX1) > 60 ||
                para.mInputs[5] < sack.mY1 || para.mInputs[5] - sack.mY1 > 150 || nav.CameraOf(para.mX1, para.mInputs[5] - 5) != cam)
            {
                continue;
            }
            s32 bestNode = -1;
            s32 bestThrow = 0;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf != sack.mHalf || c.mHazard || nav.CameraOf(c.mX, c.mY - 5) != cam || mD.mRegions[n] < 0 || std::abs(c.mX - sack.mX1) < 100 || std::abs(c.mX - sack.mX1) > 300 ||
                    c.mY < sack.mY1 - 60 || c.mY - sack.mY1 > 200 || (std::abs(c.mY - para.mInputs[5]) <= 10 && c.mX >= para.mInputs[6] && c.mX <= para.mInputs[7]) ||
                    (bestNode >= 0 && std::abs(c.mX - sack.mX1) >= std::abs(nav.Nodes()[bestNode].mX - sack.mX1)))
                {
                    continue;
                }
                const bool left = sack.mX1 < c.mX;
                for (const ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eUp})
                {
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                    bool hit = false;
                    for (const ThrowArc::Point& pt : flight.mPoints)
                    {
                        hit = hit || (std::abs(pt.mX - sack.mX1) <= 14 && pt.mY >= sack.mY1 - 45 && pt.mY <= sack.mY1 + 2);
                    }
                    if (hit)
                    {
                        bestNode = n;
                        bestThrow = static_cast<s32>(kind) * 2 + (left ? 1 : 0);
                        break;
                    }
                }
            }
            if (bestNode < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eKnockSack;
            step.mEntity = sack.mId;
            step.mEdge = bestNode;
            step.mOther = static_cast<u32>(bestThrow);
            add("Knock down HoneySack#" + std::to_string(sack.mId) + " onto Paramite#" + std::to_string(para.mId) + " from " + std::to_string(nav.Nodes()[bestNode].mX) + "," + std::to_string(nav.Nodes()[bestNode].mY),
                {regionFact(bestNode)},
                {{Key::Switch(World::ParamiteCornerSwitch(para.mId, 0)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 1)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 2)), 1}}, 200, step);
            mD.mActions.back().mSpend = {Key::kMeat, 1};
        }
    }
}

// AO: a rolling ball let go by stepping on its plate (GameView's LinkRollingBalls), and outrun: it rolls along that floor,
// crushing what is on it, so from the plate at a run the way it goes to the nearest hoist up off that floor, and up.
// From the cell before the plate on that side. The Paramonian Temple's path 2: "The Paramites will run toward the meat and
// trip a huge stone disk which will starting rolling towards them and YOU ... Retreat to the left screen and jump to that
// ledge as the stone rolls beneath you." Measured: on the plate at 5485,324, at a run from there to 4586 and up the hoist,
// hung from it at frame 72 after the plate, the ball under him some ten frames later; walked the last cells, crushed.
void Domain::Builder::RollingBalls()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& ball : world.mEntities)
    {
        if (ball.mKind != EntityKind::eRollingBall || ball.mSwitch <= 1 || ball.mInputs[6] != 1 || ball.mInputs[1] <= 1 || world.Switch(ball.mSwitch) != 0 ||
            world.Switch(ball.mInputs[1]) != 0)
        {
            continue;
        }
        const s32 plate = nav.NodeAt((ball.mInputs[2] + ball.mInputs[3]) / 2, ball.mInputs[4], ball.mHalf, 30);
        if (plate < 0)
        {
            continue;
        }
        const s32 dir = ball.mInputs[0];
        const NavNode& on = nav.Nodes()[plate];
        // (the side the ball comes from is the far one: he comes to the plate from the side it rolls on to)
        if ((ball.CentreX() - on.mX) * dir > 0)
        {
            continue;
        }
        const s32 before = nav.NodeAt(on.mX + dir * NavGraph::GridStep(on.mHalf), on.mY, on.mHalf, 6);
        if (before < 0 || mD.mRegions[before] < 0)
        {
            continue;
        }
        s32 best = -1;
        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eHoistUp || from.mHalf != on.mHalf || std::abs(from.mY - on.mY) > 10 || (from.mX - on.mX) * dir <= 0 || to.mY > on.mY - 50 ||
                (best >= 0 && std::abs(from.mX - on.mX) >= std::abs(nav.Nodes()[nav.Edges()[best].mFrom].mX - on.mX)))
            {
                continue;
            }
            best = i;
        }
        if (best < 0)
        {
            continue;
        }
        const NavEdge& up = nav.Edges()[best];
        // (and a Paramite on that floor on the way back, off the plate's screen, busy with meat or dead: one on its own backs
        // off from him as he goes to the plate, over the screen's edge onto the plate's, and two there go for him together.
        // The Paramonian Temple's path 2: the one of camera 11 came on ahead of him into camera 12 and they killed him by
        // the plate, six times. "Throw the meat to occupy the Paramite ... Continue to the next screen".)
        std::vector<Goap::Fact> pre{regionFact(before)};
        const s32 footX = nav.Nodes()[up.mFrom].mX;
        const s32 plateCam = nav.CameraOf(on.mX, on.mY - 5);
        for (const Entity& para : world.mEntities)
        {
            if (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mHalf == on.mHalf && std::abs(para.mY2 - on.mY) <= 30 &&
                para.mX1 >= std::min(footX, on.mX) - 200 && para.mX1 <= std::max(footX, on.mX) && nav.CameraOf(para.mX1, para.mY2 - 5) != plateCam)
            {
                pre.push_back({Key::Switch(World::ParamiteCornerSwitch(para.mId, 2)), 1});
            }
        }
        DomainStep step;
        step.mKind = StepKind::eRollBall;
        step.mEntity = ball.mId;
        step.mEdge = best;
        step.mOther = static_cast<u32>(before);
        add("Set off RollingBall#" + std::to_string(ball.mId) + " from the plate at " + std::to_string(on.mX) + "," + std::to_string(on.mY) + " and up at " +
                std::to_string(nav.Nodes()[up.mFrom].mX) + " out of its way",
            pre, {{Key::Switch(ball.mSwitch), 1}, {Key::Switch(ball.mInputs[1]), 1}, regionFact(up.mTo)}, 400, step);
    }
}

// AO: a Paramite on its own flattened by the thing a lever drops (FallingItem): meat thrown from by the lever to come down
// under it, and the lever pulled as it eats there (Paramite::Brain_5_SpottedMeat sees nothing else). The Paramonian
// Temple's path 2, camera 9: "The lever drops a rock which can be used to smash the Paramite. Toss some meat so it lands
// where the boulder will land and while the Paramite is eating you can flatten him." Left be, that one backed off ahead of
// him into camera 8, and with the one by the door there they went for him together.
void Domain::Builder::ParamiteSmashes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || !world.CarriesMeat())
    {
        return;
    }
    for (const Entity& drop : world.mEntities)
    {
        if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch <= 1 || world.Switch(drop.mSwitch) != 0)
        {
            continue;
        }
        // (where it lands: the first floor under it)
        s32 floorY = 0;
        s32 landLine = -1;
        for (const NavNode& n : nav.Nodes())
        {
            if (!n.mRide && n.mHalf == drop.mHalf && std::abs(n.mX - drop.CentreX()) <= NavGraph::GridStep(drop.mHalf) && n.mY > drop.mY1 && (landLine < 0 || n.mY < floorY))
            {
                landLine = n.mLine;
                floorY = n.mY;
            }
        }
        if (landLine < 0)
        {
            continue;
        }
        const s32 dropX = drop.CentreX();
        for (const Entity& para : world.mEntities)
        {
            // (the one of the dropper's screen: a floor that goes on over the screens has others on it, which this is not for)
            if (para.mKind != EntityKind::eParamite || para.mGone || para.mInputs[0] != 0 || para.mInputs[5] == 0 || para.mHalf != drop.mHalf || std::abs(para.mInputs[5] - floorY) > 10 ||
                dropX < para.mInputs[6] || dropX > para.mInputs[7] || nav.CameraOf(para.mX1, para.mY2 - 5) != nav.CameraOf(dropX, floorY - 5))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                const s32 use = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == drop.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                if (use < 0 || mD.mRegions[use] < 0)
                {
                    continue;
                }
                const NavNode& at = nav.Nodes()[use];
                const bool left = dropX < at.mX;
                u32 found = 0;
                for (const ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eUp})
                {
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, at.mX, at.mY, at.mHalf, left, kind);
                    for (const ThrowArc::Point& pt : flight.mPoints)
                    {
                        if (pt.mY < floorY - 12)
                        {
                            continue;
                        }
                        if (std::abs(pt.mY - floorY) <= 12 && std::abs(pt.mX - dropX) <= 15)
                        {
                            found = static_cast<u32>(kind) * 2 + (left ? 1 : 0) + 1;
                        }
                        break;
                    }
                    if (found)
                    {
                        break;
                    }
                }
                if (!found)
                {
                    continue;
                }
                // (cheaper than meat to keep it busy, which is had for a while only: this is for good, and the meat is left
                // lying by the rock to be picked up again. Measured: the meat at 2390 picked up from 2413 after it.)
                DomainStep step;
                step.mKind = StepKind::eSmashParamite;
                step.mEntity = lever.mId;
                step.mEdge = use;
                step.mOther = (found - 1) | (para.mId << 8);
                add("Drop Dropper#" + std::to_string(drop.mId) + " on Paramite#" + std::to_string(para.mId) + " at meat, with Lever#" + std::to_string(lever.mId) + " from " + std::to_string(at.mX) + "," +
                        std::to_string(at.mY),
                    {regionFact(use)},
                    {{Key::Switch(World::ParamiteCornerSwitch(para.mId, 0)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 1)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 2)), 1}, {Key::Switch(drop.mSwitch), 1}}, 200, step);
                mD.mActions.back().mSpend = {Key::kMeat, 1};
            }
        }
    }
}

// AO: meat thrown from the screen before, over its edge, onto the floor of the Paramites by a hoist up, and at a run past
// them as they eat to that hoist and up it (Paramite::Brain_5_SpottedMeat sees nothing else; they spot it once its screen is
// shown, as he comes onto it). The Paramonian Temple's path 4, camera 6: "throw the meat to the left to occupy the
// remaining Paramites as you run to the left and jump to the ledge". Measured (d23/e4.txt): thrown forward facing left from
// 2313,1760 on camera 7 it came over the gap and down by the wall at 1378; the one that had followed him there and the one of
// 1456 both ate at 1389, under the hoist, from 4930 to 4978; at a run from 2313 he was at its foot at 4950 and hung from the
// ledge at 4970 (a run of 250 from the screen's edge). Gone along the floor, the two went for him together, six deaths.
void Domain::Builder::MeatDashes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || !world.CarriesMeat())
    {
        return;
    }
    for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
    {
        const NavEdge& up = nav.Edges()[i];
        if (up.mKind != EdgeKind::eHoistUp)
        {
            continue;
        }
        const NavNode& foot = nav.Nodes()[up.mFrom];
        // (the foot is in the corner of their floor, and so most often one region with the ledge: the way into it along the
        // floor is what waits on them)
        if (foot.mRide || mD.mRegions[up.mFrom] < 0 || mD.mRegions[up.mTo] < 0)
        {
            continue;
        }
        // (only where it is their corner that bars the way: up there by the hoist, and along the floor into the stretch of its foot. The
        // Paramonian Temple's path 2: the hoist up at 2513,1278 by the bee hole, gone up as meat was eaten, stung to death six
        // times)
        const auto corner = [&nav](s32 clear)
        {
            const NavFeature* f = clear >= 0 ? &nav.Input().mFeatures[clear] : nullptr;
            return f && f->mKind == FeatureKind::eDanger && f->mSwitch >= World::ParamiteCornerSwitch(0, 0) && f->mSwitch < 800000;
        };
        if (up.mClear >= 0 && !corner(up.mClear))
        {
            continue;
        }
        bool barred = false;
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& to = nav.Nodes()[e.mTo];
            barred = barred || (to.mHalf == foot.mHalf && std::abs(to.mY - foot.mY) <= 10 && std::abs(nav.Nodes()[e.mFrom].mY - foot.mY) <= 10 &&
                                std::abs(to.mX - foot.mX) <= 6 * NavGraph::GridStep(foot.mHalf) && corner(e.mClear));
        }
        if (!barred)
        {
            continue;
        }
        // (and a short run from the screen's edge he comes in at: they eat for some fifty frames)
        const s32 local = foot.mX - (foot.mX >= 0 ? foot.mX / 1024 : (foot.mX - 1023) / 1024) * 1024;
        // (a floor that Paramites patrol)
        bool paramites = false;
        for (const Entity& para : world.mEntities)
        {
            paramites = paramites || (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mInputs[5] != 0 && para.mHalf == foot.mHalf &&
                                      std::abs(para.mInputs[5] - foot.mY) <= 10 && foot.mX >= para.mInputs[6] && foot.mX <= para.mInputs[7]);
        }
        if (!paramites)
        {
            continue;
        }
        const s32 footCam = nav.CameraOf(foot.mX, foot.mY - 5);
        const s32 near = 3 * NavGraph::GridStep(foot.mHalf);
        s32 bestNode = -1;
        u32 bestThrow = 0;
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (c.mRide || c.mHalf != foot.mHalf || c.mHazard || c.mLow || mD.mRegions[n] < 0 || mD.mRegions[n] == mD.mRegions[up.mTo] || std::abs(c.mY - foot.mY) > 10 || std::abs(c.mX - foot.mX) > 1500 ||
                nav.CameraOf(c.mX, c.mY - 5) == footCam || nav.AtScreenEdge(n) || (bestNode >= 0 && std::abs(c.mX - foot.mX) >= std::abs(nav.Nodes()[bestNode].mX - foot.mX)))
            {
                continue;
            }
            const bool left = c.mX > foot.mX;
            if ((left ? 615 - local : local - 240) > 300)
            {
                continue;
            }
            u32 found = 0;
            for (const ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob})
            {
                const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                for (const ThrowArc::Point& pt : flight.mPoints)
                {
                    if (pt.mY < foot.mY - 12)
                    {
                        continue;
                    }
                    if (std::abs(pt.mY - foot.mY) <= 12 && std::abs(pt.mX - foot.mX) <= near && nav.CameraOf(pt.mX, foot.mY - 5) == footCam)
                    {
                        found = static_cast<u32>(kind) * 2 + (left ? 1 : 0) + 1;
                    }
                    break;
                }
                if (found)
                {
                    break;
                }
            }
            if (found)
            {
                bestNode = n;
                bestThrow = found - 1;
            }
        }
        if (bestNode < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eMeatDash;
        step.mEdge = i;
        step.mOther = bestThrow | (static_cast<u32>(bestNode) << 8);
        add("Throw meat over to the Paramites by the hoist at " + std::to_string(foot.mX) + "," + std::to_string(foot.mY) + " from " + std::to_string(nav.Nodes()[bestNode].mX) + "," +
                std::to_string(nav.Nodes()[bestNode].mY) + " and run up it as they eat",
            {regionFact(bestNode)}, {regionFact(up.mTo)}, 400, step);
        mD.mActions.back().mSpend = {Key::kMeat, 1};
    }
}

void Domain::Builder::LeadBees()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const World::MountAt& mount = world.mMount;
    for (const Entity& honey : world.mEntities)
    {
        if (honey.mKind != EntityKind::eHoney || world.Switch(honey.mSwitch) != 0)
        {
            continue;
        }
        for (const Entity& nest : world.mEntities)
        {
            if (nest.mKind != EntityKind::eBeeNest || nest.mGone || nest.mSwitch <= 1)
            {
                continue;
            }
            const s32 dir = nest.CentreX() < mount.mX ? 1 : -1;
            const s32 want = mount.mX + dir * 3 * NavGraph::GridStep(false);
            s32 cell = -1;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf || c.mHazard || std::abs(c.mY - mount.mY) > 12 || (c.mX - mount.mX) * dir < 2 * NavGraph::GridStep(false) ||
                    nav.CameraOf(c.mX, c.mY - 5) != nav.CameraOf(mount.mX, mount.mY - 5))
                {
                    continue;
                }
                if (cell < 0 || std::abs(c.mX - want) < std::abs(nav.Nodes()[cell].mX - want))
                {
                    cell = n;
                }
            }
            if (cell < 0)
            {
                continue;
            }
            // (from wherever he is when they come out, at once: they are after him for only so long, BeeSwarm's chase time.
            // The way there is the task's own, at a run. Pulled at the lever of 3603,316, they were gone by the time he
            // was down by the beast crossing by crossing.)
            std::vector<Goap::Fact> pre;
            if (world.Switch(nest.mSwitch) == 0)
            {
                pre.push_back({Key::Switch(nest.mSwitch), 1});
                // (from where its lever is: there next, before anything else)
                for (const Entity& lever : world.mEntities)
                {
                    const s32 at = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == nest.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                    if (at >= 0 && pre.size() == 1)
                    {
                        pre.push_back(regionFact(at));
                    }
                }
            }
            else if (world.mBeesAfter.empty())
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eLeadBees;
            step.mEntity = honey.mId;
            step.mOther = nest.mId;
            step.mEdge = cell;
            add("Lead the bees of BeeNest#" + std::to_string(nest.mId) + " past the beast at Honey#" + std::to_string(honey.mId) + " to " + std::to_string(nav.Nodes()[cell].mX) + "," + std::to_string(nav.Nodes()[cell].mY),
                pre, {{Key::Switch(honey.mSwitch), 1}}, 300, step);
        }
        // Or the honey sack hung over it knocked down with a rock: its bees come out after him, and set upon the beast on
        // their way (HoneySack::VOnThrowableHit, then the honey is gone). From the nearest cell of its screen a throw hits
        // it from, worked out with ThrowArc; the sack's box is about it, over the top of its TLV. Paramonia's path 2,
        // measured: from the lift top at 1539,322 facing left, the lob (throw with right held) hit the sack of 1468,226 at
        // 1468,197 coming down, and it fell; thrown forward (passing 1468,245) or up (1488,232) it missed.
        for (const Entity& sack : nav.Input().mIsAe ? NoneOf<Entity>() : world.mEntities)
        {
            if (sack.mKind != EntityKind::eHoneySack || sack.mGone || std::abs(sack.mX1 - honey.CentreX()) > 150 ||
                nav.CameraOf(sack.mX1, sack.mY1) != nav.CameraOf(honey.CentreX(), honey.mY2 - 5))
            {
                continue;
            }
            const s32 cam = nav.CameraOf(sack.mX1, sack.mY1);
            s32 best = -1;
            s32 bestThrow = 0;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf != sack.mHalf || c.mHazard || nav.CameraOf(c.mX, c.mY - 5) != cam || nav.AtScreenEdge(n) || mD.mRegions[n] < 0 ||
                    std::abs(c.mX - sack.mX1) < 25 || std::abs(c.mX - sack.mX1) > 250 || c.mY < sack.mY1 || c.mY - sack.mY1 > 200 ||
                    (best >= 0 && std::abs(c.mX - sack.mX1) >= std::abs(nav.Nodes()[best].mX - sack.mX1)))
                {
                    continue;
                }
                const bool left = sack.mX1 < c.mX;
                for (const ThrowSpot::Kind kind : {ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eUp})
                {
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                    bool hit = false;
                    for (const ThrowArc::Point& p : flight.mPoints)
                    {
                        hit = hit || (std::abs(p.mX - sack.mX1) <= 14 && p.mY >= sack.mY1 - 45 && p.mY <= sack.mY1 + 2);
                    }
                    if (hit)
                    {
                        best = n;
                        bestThrow = static_cast<s32>(kind) * 2 + (left ? 1 : 0);
                        break;
                    }
                }
            }
            if (best < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eKnockSack;
            step.mEntity = sack.mId;
            step.mEdge = best;
            step.mOther = static_cast<u32>(bestThrow);
            add("Knock down HoneySack#" + std::to_string(sack.mId) + " onto the beast at Honey#" + std::to_string(honey.mId) + " from " + std::to_string(nav.Nodes()[best].mX) + "," + std::to_string(nav.Nodes()[best].mY),
                {regionFact(best)}, {{Key::Switch(honey.mSwitch), 1}}, 400, step);
            mD.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
}

void Domain::Builder::RingMuds()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // (an AO moving bomb that has gone off is gone for good: its hazard switch is on)
    for (const Entity& bomb : world.mEntities)
    {
        if (bomb.mKind == EntityKind::eMovingBomb && world.Switch(bomb.mSwitch) != 0)
        {
            d.mStart.Set(Key::Switch(bomb.mSwitch), 1);
        }
    }
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind != EntityKind::eRingMud || mud.mGone)
        {
            continue;
        }
        // (the lift kind stands on a ledge a little over its TLV's foot: Paramonia's path 2, the one of 289..315,1174 on
        // the floor at 1151)
        const s32 at = nav.NodeAt(mud.CentreX(), mud.mY2, mud.mHalf, mud.mInputs[0] == 2 ? 30 : 12);
        if (at < 0)
        {
            continue;
        }
        std::vector<Goap::Fact> gives;
        if (mud.mInputs[0] == 2)
        {
            // (AO: the lift it brings down, to its bottom stop. Paramonia's path 2, measured: its code said back, the lift of
            // 35 came down from 994 to 1275)
            for (s32 f = 0; f < static_cast<s32>(nav.Input().mFeatures.size()); f++)
            {
                const NavFeature& stop = nav.Input().mFeatures[f];
                if (stop.mKind == FeatureKind::eLiftStop && stop.mB == mud.mInputs[1] && stop.mC == 2)
                {
                    gives.push_back({Key::LiftAt(f), 1});
                }
            }
        }
        else if (mud.mInputs[0] == 1)
        {
            gives.push_back({Key::kRing, 1});
        }
        else
        {
            const s32 lever = RingMudLever(world, mud);
            if (lever > 1)
            {
                gives.push_back({Key::Switch(lever), 1});
            }
        }
        if (gives.empty())
        {
            continue;
        }
        // (from anywhere on its screen near it, the nearest cell of each region: it hears him there. Scrabania's path 2: the
        // one at 1318,800 stands against the wall at 1303, at the end of its floor; the sentry at 2628,1758 is told the
        // password from the lift across the gap)
        std::map<s32, s32> nearest;
        const s32 cam = nav.CameraOf(mud.CentreX(), mud.mY2 - 5);
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            // (of either scale: it listens for what he says, wherever on its screen he says it, Brain_2_SingSequenceIdle.
            // Scrabania's path 6, the one in the background on the ledge at 5608,704, over the bat pit from the floor.)
            if (c.mRide || c.mHazard || nav.CameraOf(c.mX, c.mY - 5) != cam || std::abs(c.mX - mud.CentreX()) > 400 || nav.AtScreenEdge(n))
            {
                continue;
            }
            const auto found = nearest.find(mD.mRegions[n]);
            if (found == nearest.end() || std::abs(c.mX - mud.CentreX()) + std::abs(c.mY - mud.mY2) < std::abs(nav.Nodes()[found->second].mX - mud.CentreX()) + std::abs(nav.Nodes()[found->second].mY - mud.mY2))
            {
                nearest[mD.mRegions[n]] = n;
            }
        }
        for (const auto& near : nearest)
        {
            const s32 stand = near.second;
            DomainStep step;
            step.mKind = StepKind::eRingMud;
            step.mEntity = mud.mId;
            step.mEdge = stand;
            // (a lever that sets going a moving bomb within the ring's reach of where he stands: with the ring in hand, for the
            // chant that has to come next. Scrabania's path 2: the sentry's lever of 41 sets the two by the lift going round
            // over its platform he tells it the password from.)
            std::vector<Goap::Fact> needs{regionFact(stand)};
            const NavNode& at = nav.Nodes()[stand];
            bool ring = false;
            for (const Entity& bomb : world.mEntities)
            {
                for (const Goap::Fact& g : bomb.mKind == EntityKind::eMovingBomb && !bomb.mGone && bomb.mInputs[0] > 1 ? gives : NoneOf<Goap::Fact>())
                {
                    ring = ring || (g.mKey == Key::Switch(bomb.mInputs[0]) && nav.CameraOf(bomb.CentreX(), bomb.mY2 - 5) == nav.CameraOf(at.mX, at.mY - 5) &&
                                    std::abs(bomb.CentreX() - at.mX) <= World::kRingReach && std::abs(bomb.mY2 - at.mY) <= World::kRingReach);
                }
            }
            if (ring)
            {
                needs.push_back({Key::kRing, 1});
            }
            add(std::string(mud.mInputs[0] == 1 ? "Get the ring from" : mud.mInputs[0] == 2 ? "Have bring down its lift" : "Have pull its lever") + " RingMud#" + std::to_string(mud.mId) + " from " + std::to_string(at.mX) + "," + std::to_string(at.mY),
                needs, gives, 200, step);
        }
    }
    // The ring's power: on each screen with bombs, from the cell nearest them in each region that is three cells or
    // more from every one of them (they go up round him)
    std::map<s32, std::vector<const Entity*>> byCamera;
    for (const Entity& e : world.mEntities)
    {
        if ((e.mKind == EntityKind::eUxb || e.mKind == EntityKind::eMine || e.mKind == EntityKind::eMovingBomb) && !e.mGone && world.Switch(e.mSwitch) == 0)
        {
            byCamera[nav.CameraOf(e.CentreX(), e.mY2 - 5)].push_back(&e);
        }
    }
    bool rings = false;
    for (const Entity& mud : world.mEntities)
    {
        rings = rings || (mud.mKind == EntityKind::eRingMud && !mud.mGone && mud.mInputs[0] == 1);
    }
    for (const auto& screen : rings || world.mRing ? byCamera : std::map<s32, std::vector<const Entity*>>{})
    {
        std::vector<Goap::Fact> gives{{Key::kRing, 0}};
        // (moving bombs that wait for a switch to set them going, the real one: as still as mines until then, or set going first, so
        // that the chant has them where they have gone. Scrabania's path 2, the two by its bottom lift: "When both
        // mines are together on the right furthest from you chant", once the sentry has pulled the lever of 41)
        std::vector<Goap::Fact> starts;
        for (const Entity* e : screen.second)
        {
            gives.push_back({Key::Switch(e->mSwitch), 1});
            if (e->mKind == EntityKind::eMovingBomb && e->mInputs[0] > 1 && world.Switch(e->mInputs[0], true) == 0)
            {
                starts.push_back({Key::Switch(e->mInputs[0]), 1});
            }
        }
        for (const bool started : {false, true})
        {
        if (started && starts.empty())
        {
            continue;
        }
        std::map<s32, std::pair<s32, s32>> best;
        std::map<s32, s32> entries;
        for (s32 node = 0; node < static_cast<s32>(nav.Nodes().size()); node++)
        {
            const NavNode& at = nav.Nodes()[node];
            // (in the way of one of the screen's own moving bombs is no matter: that comes to him and goes up with the chant)
            bool ownBomb = false;
            for (const Entity* e : at.mHazard && at.mClear >= 0 ? screen.second : std::vector<const Entity*>{})
            {
                ownBomb = ownBomb || (e->mKind == EntityKind::eMovingBomb && nav.Input().mFeatures[at.mClear].mSwitch == e->mSwitch);
            }
            // (not by a screen's edge: he can't stop there, NavGraph::AtScreenEdge; but come to from the screen past it,
            // there he stops, and from where it is the only cell out of the blasts: Scrabania's path 8, the end of the mines'
            // floor at 2663, come back to from the sentry's screen, "head back and wait for the mine to stop on the left side
            // of the screen and chant")
            // (a lift's platform too, where lifts are planned on (NavInput::mLiftsStay): Scrabania's path 2, the two bombs the
            // sentry's lever sets going are chanted at from the lift it is told the password from)
            if (at.mRide || (at.mHazard && !ownBomb) || at.mLow || (at.mLiftStop >= 0 && !nav.Input().mLiftsStay) || nav.CameraOf(at.mX, at.mY - 5) != screen.first)
            {
                continue;
            }
            // (three cells or more from the bombs that stay where they are. The ring's pulse only gets a moving bomb some
            // 200 off, so where one is further than that the cell is only had on its track, where it comes to him: the
            // chant waits for it, ShrykullTask. Scrabania's path 2, "head right and chant to eliminate the mine": onto its
            // floor by the lever of 58, where his coming sets it going.)
            // (and further from the moving bombs that wait to be set going: theirs is an air explosion, World::kBombClear)
            s32 nearest = 100000;
            bool outOfReach = false;
            bool byStill = false;
            for (const Entity* e : screen.second)
            {
                if (e->mKind == EntityKind::eMovingBomb && !started && e->mInputs[0] > 1 && world.Switch(e->mInputs[0], true) == 0)
                {
                    // (and as far as a mine's blast on the floor: Scrabania's path 2, from 2413,1658, 71 along and 31 down from
                    // the still one of 2305..2379,1689 by the bottom lift (102, just past kBombClear), he went up with it every
                    // time, 30 deaths. "When both mines are together on the right furthest from you chant": set going first.)
                    const s32 scale = at.mHalf ? 2 : 1;
                    byStill = byStill || std::abs(e->CentreX() - at.mX) + std::abs(e->mY2 - at.mY) < World::kBombClear ||
                              (std::abs(e->CentreX() - at.mX) <= 116 / scale && std::abs(e->mY2 - at.mY) <= 53 / scale);
                }
                else if (e->mKind != EntityKind::eMovingBomb)
                {
                    nearest = std::min(nearest, std::abs(e->CentreX() - at.mX) + std::abs(e->mY2 - at.mY));
                    // (out of the reach of what they go up in, GroundExplosion: 113 either way and 50 up and down at its
                    // biggest, of where he is (GroundExplosion::DealDamageRect tests the place of what it hits, not its box),
                    // and a few pixels more. Scrabania's path 4: from 3362,801, 89 off the mines of 3451..3525, he went up
                    // with them; path 8: the mines of 2353..2552 chanted at from the end of their floor at 2663, 123 off.)
                    const s32 scale = at.mHalf ? 2 : 1;
                    byStill = byStill || (std::abs(e->CentreX() - at.mX) <= 116 / scale && std::abs(e->mY2 - at.mY) <= 53 / scale);
                }
                else if (!ownBomb && (std::abs(e->CentreX() - at.mX) > World::kRingReach || std::abs(e->mY2 - at.mY) > World::kRingReach))
                {
                    outOfReach = true;
                }
            }
            if (nearest < 3 * NavGraph::GridStep(at.mHalf) || byStill)
            {
                continue;
            }
            // (on a bomb's track, the chant is had from where he steps onto it: the walk there is the chant task's own, so
            // that it is chanted at as soon as it comes, ShrykullTask)
            s32 entry = node;
            for (const NavEdge& in : nav.Edges())
            {
                entry = ownBomb && in.mTo == node && !nav.Nodes()[in.mFrom].mHazard && in.mKind == EdgeKind::eWalk ? in.mFrom : entry;
            }
            if (ownBomb && entry == node)
            {
                continue;
            }
            const s32 score = (outOfReach ? 100000 : 0) + std::min(nearest, 99999);
            const auto found = best.find(mD.mRegions[entry]);
            if (found == best.end() || score < found->second.first)
            {
                best[mD.mRegions[entry]] = {score, node};
                entries[mD.mRegions[entry]] = entry;
            }
        }
        for (const auto& from : best)
        {
            const s32 cell = from.second.second;
            DomainStep step;
            step.mKind = StepKind::eRingBlast;
            step.mEdge = cell;
            std::vector<Goap::Fact> needs{regionFact(entries[from.first]), {Key::kRing, 1}};
            needs.insert(needs.end(), started ? starts.begin() : starts.end(), starts.end());
            add("Blow up the bombs of screen " + std::to_string(screen.first) + " with the ring from " + std::to_string(nav.Nodes()[cell].mX) + "," + std::to_string(nav.Nodes()[cell].mY) + (started ? " once they go" : ""),
                needs, gives, 250, step);
        }
        }
    }
}

s32 Domain::RingMudLever(const World& world, const Entity& mud)
{
    // (the one a cell in front of it, Mudokon::Brain_6_LeverUse)
    const s32 dir = mud.mOp == 1 ? -1 : 1;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch > 1 && lever.mHalf == mud.mHalf && std::abs(lever.mY2 - mud.mY2) <= 30 &&
            (lever.CentreX() - mud.CentreX()) * dir > 0 && std::abs(lever.CentreX() - mud.CentreX()) <= 2 * NavGraph::GridStep(mud.mHalf))
        {
            return lever.mSwitch;
        }
    }
    return 0;
}

// A lever a Slig comes down to when a Glukkon calls for help
void Domain::Builder::GlukkonCalls()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    // A lever on a floor that a Slig comes down onto when a Glukkon he is in calls for help: the Glukkon goes to
    // the cell a lever is pulled from, calls, has the Slig come to it and says "Do it" (a Slig that listens pulls
    // the lever a cell from it: Slig::Brain_4_ListeningToGlukkon). The walkthrough of the Barracks' war room:
    // "Have him follow you to the left and pull the lever there while you're standing on the trapdoor."
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1 || lever.mGone)
        {
            continue;
        }
        // (where the Slig comes down)
        s32 spawnX = 0;
        bool spawner = false;
        for (const Entity& s : world.mEntities)
        {
            if (s.mKind == EntityKind::eSlig && s.mSwitch > 1 && std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), s.mSwitch) != world.mGlukkonHelp.end() && s.mHalf == lever.mHalf &&
                std::abs(s.CentreX() - lever.CentreX()) <= 300 && s.mY2 < lever.mY2 && lever.mY2 - s.mY2 <= 260)
            {
                spawner = true;
                spawnX = s.CentreX();
            }
        }
        const s32 now = world.Switch(lever.mSwitch);
        const s32 after = lever.mOp == 0 ? 1 : lever.mOp == 1 ? 0 : (now ? 0 : 1);
        const s32 cell = NavGraph::GridStep(lever.mHalf);
        const s32 leverX = nav.SnapUp(lever.CentreX() - cell / 2, lever.mHalf);
        for (const GlukkonAt& glukkon : world.mGlukkons)
        {
            // (one he is in, or one he can be: the task takes it over first where it is not his yet. The Executive
            // Office of Bonewerkz: the first thing Director Phleg has done is a lever pulled.)
            // (a Slig to do it: one that comes down at a call for help, or one that is with the Glukkon now, which
            // it brings along. The last lever of Bonewerkz' Executive Office has no spawner over it.)
            // (brought along on foot or on a lift it works for the Glukkon, but not down off the end of a floor: it does
            // not follow that. Zulag 9's third executive office: the Glukkon dropped by the voice lock of 195 to the
            // lever of 196, the Slig stayed above. The last of Bonewerkz' Executive Office: "go to the lift on the
            // left here and go down. Stand to the left of the lever with the Slig".)
            const bool sameFloor = std::abs(lever.mY2 - glukkon.mY) <= 30;
            bool follows = sameFloor;
            if (!follows && glukkon.mPossessed)
            {
                std::vector<s32> wayNodes;
                std::vector<bool> wayLifts;
                follows = GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, lever.CentreX() - 3 * cell, lever.CentreX() + 3 * cell, lever.mY2, nullptr, &wayNodes, nullptr, &wayLifts);
                for (std::size_t i = 1; follows && i < wayNodes.size(); i++)
                {
                    follows = wayLifts[i] || std::abs(nav.Nodes()[wayNodes[i]].mY - nav.Nodes()[wayNodes[i - 1]].mY) <= 30;
                }
            }
            bool with = false;
            for (const SligAt& slig : world.mSligs)
            {
                with = with || (glukkon.mPossessed && !slig.mPossessed && !slig.mAsleep && slig.mHalf == glukkon.mHalf && std::abs(slig.mY - glukkon.mY) <= 20 && follows &&
                                nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(glukkon.mX, glukkon.mY - 5) && (!sameFloor || FloorOpen(nav.Input(), world, slig.mX, lever.CentreX(), lever.mY2 + 4, lever.mHalf)));
            }
            // (or one of the path's Sligs that is on the lever's own floor and screen already, which the Glukkon goes
            // down to: that screen need not be loaded while the Glukkon is above it. There, the Slig of level 3, "use
            // the Slig to pull the lever (aren't you glad you kept him alive now?)")
            bool onFloor = false;
            for (const Entity& e : world.mEntities)
            {
                const s32 ex = e.mLive ? e.mLiveX : e.CentreX();
                const s32 ey = e.mLive ? e.mLiveY : e.mY2;
                // (with nothing shut between it and the lever: Zulag 9's first executive office, the Slig behind the
                // gate whose own lever is on the Glukkon's side)
                // (or one a spawner has let out, its switch on and it seen: Zulag 9's offices, the Slig 187 lets out with
                // the Glukkon, down on the floor of the lever of 189)
                onFloor = onFloor || (e.mKind == EntityKind::eSlig && !e.mGone && (e.mSwitch <= 1 || (world.Switch(e.mSwitch) != 0 && e.mLive)) && e.mState != 1 && e.mHalf == lever.mHalf && std::abs(ey - lever.mY2) <= 30 &&
                                nav.CameraOf(ex, ey - 5) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5) && FloorOpen(nav.Input(), world, ex, lever.CentreX(), lever.mY2 + 4, lever.mHalf));
            }
            // (with the one he is in: a plan of it from the start is the Barracks' and FeeCo's, left as they were. Or
            // with one on the lever's screen already, on its floor or the one over it, which the task takes over first:
            // Zulag 9's offices, the Glukkon at 1762,878 over the lever of 189, with the one he had been in left down at
            // 1499.)
            const bool glukkonThere = glukkon.mY <= lever.mY2 + 30 && lever.mY2 - glukkon.mY <= 260 && nav.CameraOf(glukkon.mX, glukkon.mY - 5) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
            onFloor = onFloor && (glukkon.mPossessed || glukkonThere);
            with = with || onFloor;
            if ((!spawner && !with) || now == after || glukkon.mHalf != lever.mHalf)
            {
                continue;
            }
            // Where the Glukkon stands: the cell next to the lever if it can get there, else the nearest one of
            // the lever's screen and floor that it can, on the side away from where the Slig comes down (the
            // Slig stops at a lever on its way to what calls it). Not within a mine's blast, if the Slig's way
            // goes over mines: the Barracks' war room, "stand one step back from the gate".
            // (or, with the Slig on the lever's floor already, the floor under the lever, from which it is called to
            // the lever over it: Zulag 9's second executive office, "Tell the Slig to move to beside the lever, pull it")
            s32 underY = -1;
            for (const NavNode& n : onFloor ? nav.Nodes() : NoneOf<NavNode>())
            {
                if (n.mHalf == lever.mHalf && std::abs(n.mX - leverX) <= cell && n.mY > lever.mY2 + 30 && n.mY <= lever.mY2 + 260 && (underY < 0 || n.mY < underY) &&
                    nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5))
                {
                    underY = n.mY;
                }
            }
            bool added = false;
            // (first, with a Slig there already, a place got to with nothing to open: it hears him through a gate
            // between them, SligLeverTask. Zulag 9's first executive office, "tell the Slig to "C'mere" to beside
            // the gate, then "Do it" to pull the lever"; planned with the gate opened first, which only Abe could,
            // in front of that Slig.)
            for (s32 free = with && !spawner ? 1 : 0; free >= 0 && !added; free--)
            for (s32 pass = 0; pass < (underY >= 0 ? 2 : 1) && !added; pass++)
            for (s32 k = pass == 0 ? 1 : 0; k <= (pass == 0 ? 10 : 1) && !added; k++)
            {
                for (s32 side = -1; side <= 1 && !added; side += 2)
                {
                    const s32 sx = leverX + side * k * cell;
                    const s32 stand = nav.NodeAt(sx, pass == 0 ? lever.mY2 : underY, lever.mHalf, 30);
                    if (stand < 0 || std::abs(nav.Nodes()[stand].mX - sx) > cell / 2 || nav.Nodes()[stand].mHazard || nav.CameraOf(sx, lever.mY2 - 5) != nav.CameraOf(lever.CentreX(), lever.mY2 - 5) ||
                        (k > 1 && (sx < leverX) == (spawnX < leverX)))
                    {
                        continue;
                    }
                    bool blast = false;
                    for (const Entity& mine : world.mEntities)
                    {
                        blast = blast || (mine.mKind == EntityKind::eMine && !mine.mGone && mine.mHalf == lever.mHalf && std::abs(mine.mY2 - lever.mY2) <= 30 && mine.CentreX() > std::min(spawnX, sx) &&
                                          mine.CentreX() < std::max(spawnX, sx) && std::abs(mine.CentreX() - sx) < 120);
                    }
                    std::vector<Goap::Fact> needs;
                    if (blast || !GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, sx - 5, sx + 5, nav.Nodes()[stand].mY, &needs))
                    {
                        continue;
                    }
                    bool own = false;
                    for (const Goap::Fact& f : needs)
                    {
                        own = own || f.mKey == Key::Switch(lever.mSwitch);
                    }
                    if (own || (free == 1 && !needs.empty()))
                    {
                        continue;
                    }
                    DomainStep order;
                    order.mKind = StepKind::eSligLever;
                    order.mEntity = lever.mId;
                    order.mEdge = stand;
                    std::vector<Goap::Fact> pre{{Key::Switch(lever.mSwitch), now}};
                    if (abeNode >= 0)
                    {
                        pre.push_back(regionFact(abeNode));
                    }
                    pre.insert(pre.end(), needs.begin(), needs.end());
                    add("Have a Slig pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + (after ? " on" : " off") + " for the Glukkon at " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), pre,
                        {{Key::Switch(lever.mSwitch), after}}, 400, order);
                    added = true;
                }
            }
        }
    }
    // A lever on the floor under a Glukkon, with a Slig of that floor on its screen: the Glukkon stands over the
    // floor on the side of the lever away from the Slig, and "Come here" brings the Slig along its floor under it
    // past the lever, where it stops; "Do it" and it pulls it. (Zulag 1: "At the bottom, stand over the trapdoor.
    // Get the bottom Slig's attention with "All o' ya" and have him "C'mere" to beside the lower lever, then "Do
    // it" to pull it." Only a summoned Glukkon's: one that comes again.)
    const std::vector<GlukkonSource> sources = GlukkonSources();
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1 || lever.mGone)
        {
            continue;
        }
        const s32 now = world.Switch(lever.mSwitch);
        const s32 after = lever.mOp == 0 ? 1 : lever.mOp == 1 ? 0 : (now ? 0 : 1);
        const s32 cell = NavGraph::GridStep(lever.mHalf);
        const s32 leverX = lever.CentreX();
        const s32 cam = nav.CameraOf(leverX, lever.mY2 - 5);
        if (now == after)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            // (one of the floor, or one a call for help brings down onto it: "yell "Help" at the Slig Machine")
            const bool help = slig.mSwitch > 1 && std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), slig.mSwitch) != world.mGlukkonHelp.end();
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || (slig.mSwitch > 1 && !help) || slig.mHalf != lever.mHalf ||
                (help ? (lever.mY2 - slig.mY2 < 0 || lever.mY2 - slig.mY2 > 100) : std::abs(slig.mY2 - lever.mY2) > 30) || nav.CameraOf(slig.CentreX(), lever.mY2 - 5) != cam || std::abs(slig.CentreX() - leverX) < cell)
            {
                continue;
            }
            const s32 side = slig.CentreX() < leverX ? 1 : -1;
            for (const GlukkonSource& glukkon : sources)
            {
                if (glukkon.mSpawn <= 1 || glukkon.mHalf != lever.mHalf)
                {
                    continue;
                }
                // (the nearest cell over the floor past the lever, a cell or more past it)
                s32 stand = -1;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& node = nav.Nodes()[n];
                    const s32 past = (node.mX - leverX) * side;
                    if (node.mHalf != lever.mHalf || node.mHazard || past < cell || past > 4 * cell || node.mY > lever.mY2 - 50 || node.mY < lever.mY2 - 160 || nav.CameraOf(node.mX, node.mY - 5) != cam)
                    {
                        continue;
                    }
                    if (stand < 0 || past < (nav.Nodes()[stand].mX - leverX) * side)
                    {
                        stand = static_cast<s32>(n);
                    }
                }
                std::vector<Goap::Fact> needs;
                if (stand < 0 || !GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, nav.Nodes()[stand].mX - 5, nav.Nodes()[stand].mX + 5, nav.Nodes()[stand].mY, &needs, nullptr, nullptr, nullptr, true))
                {
                    continue;
                }
                bool own = false;
                for (const Goap::Fact& f : needs)
                {
                    own = own || f.mKey == Key::Switch(lever.mSwitch);
                }
                if (own)
                {
                    continue;
                }
                DomainStep order;
                order.mKind = StepKind::eSligLever;
                order.mEntity = lever.mId;
                order.mEdge = stand;
                addForGlukkon(glukkon, "Have the Slig under it pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + (after ? " on" : " off") + " for the Glukkon at " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY),
                              {Key::Switch(lever.mSwitch), now}, needs, {{Key::Switch(lever.mSwitch), after}}, order, true);
            }
        }
    }
}

// Drills over Slogs asleep
void Domain::Builder::DrillSlogs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // Drills that a switch sets going, over Slogs the map has put to sleep: on, they kill them where they lie; off
    // again, their cells can be crossed onto (GameView: MarkDrilledSlogs). One thing to do, at the lever of that
    // switch: on, until the Slogs are dead, and off. (Bonewerkz' Executive Office: "Stand beside the lever and
    // pull it twice, once to drill the Slogs and once to turn the drills back off.")
    {
        std::map<s32, std::vector<Goap::Fact>> drilled;
        std::map<s32, s32> offValue;
        for (const Entity& drill : world.mEntities)
        {
            if (drill.mKind != EntityKind::eDrill || drill.mInputs[0] != 1 || drill.mSwitch <= 1)
            {
                continue;
            }
            const s32 dead = World::HazardSwitch(drill.mId);
            d.mStart.Set(Key::Switch(dead), world.Switch(dead));
            if (world.SlogsAsleepUnder(drill) > 0)
            {
                drilled[drill.mSwitch].push_back({Key::Switch(dead), 1});
                offValue[drill.mSwitch] = drill.mInputs[1] ? 1 : 0;
            }
        }
        for (const Entity& lever : world.mEntities)
        {
            const auto found = drilled.find(lever.mSwitch);
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mOp != 2 || found == drilled.end())
            {
                continue;
            }
            const s32 node = UseNode(nav, lever, nullptr);
            if (node < 0)
            {
                continue;
            }
            DomainStep twice;
            twice.mKind = StepKind::eDrillSlogs;
            twice.mEntity = lever.mId;
            add("Drill the Slogs asleep under the drills of switch " + std::to_string(lever.mSwitch) + " with Lever#" + std::to_string(lever.mId), {regionFact(node), {Key::Switch(lever.mSwitch), offValue[lever.mSwitch]}}, found->second, 300, twice);
        }
    }
}

// Security orbs to be blown up
void Domain::Builder::Orbs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<GrenadeTarget>& grenadeTargets = mGrenadeTargets;
    for (const OrbTarget& target : OrbTargets(nav.Input(), world))
    {
        const Entity* orb = world.Find(target.mOrb);
        // (AO: not with a Slig asleep at its level on the blast's screen, which the bang wakes, and it shoots him
        // where he threw from. Zulag 2's path 2, the claw of 2327 and the Slig asleep at 2538: taken over instead.)
        bool sleeper = false;
        const s32 blastX = target.mBomb ? target.mBombX : orb ? orb->CentreX() : 0;
        const s32 blastY = target.mBomb ? target.mBombY : orb ? orb->mY2 : 0;
        for (const Entity& slig : !nav.Input().mIsAe && (orb || target.mBomb) ? world.mEntities : NoneOf<Entity>())
        {
            sleeper = sleeper || (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState == 1 && slig.mSwitch <= 1 && std::abs(slig.mY2 - blastY) <= 120 &&
                nav.CameraOf(slig.CentreX(), slig.mY2 - 5) == nav.CameraOf(blastX, blastY - 5) && !d.mStart.Has({Key::Mud(slig.mId), 2}));
        }
        if (sleeper)
        {
            continue;
        }
        std::set<s32> from;
        for (const OrbShot& shot : target.mShots)
        {
            const s32 node = orb ? nav.NodeAt(shot.mX, shot.mY, orb->mHalf, 12) : -1;
            if (node < 0 || !from.insert(d.mRegions[node]).second)
            {
                continue;
            }
            DomainStep toss;
            toss.mKind = StepKind::eGrenadeOrb;
            toss.mEntity = target.mOrb;
            toss.mEdge = node;
            // (a Slig a grenade is for on the floor it is thrown from: that one first)
            std::vector<Goap::Fact> pre{regionFact(node)};
            for (const GrenadeTarget& slig : grenadeTargets)
            {
                if (slig.mFloorY == shot.mY && shot.mX >= slig.mLineX1 && shot.mX <= slig.mLineX2)
                {
                    pre.push_back({Key::Switch(World::HazardSwitch(slig.mSlig)), 1});
                }
            }
            // (a bomb its switch sets going: that on, or it never comes to the stopper)
            for (const NavFeature& m : target.mBomb ? nav.Input().mFeatures : NoneOf<NavFeature>())
            {
                if (m.mKind == FeatureKind::eFlyingMine && m.mId == target.mOrb && m.mA > 1)
                {
                    pre.push_back({Key::Switch(m.mA), 1});
                }
            }
            add(std::string(target.mBomb ? "Burst a grenade by the moving bomb #" : "Burst a grenade by SecurityOrb#") + std::to_string(target.mOrb) + " from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY), pre, {{Key::Switch(World::HazardSwitch(target.mOrb)), 1}}, shot.mHidden ? 450 : 700, toss);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
}

// Flying Sligs: the levers under their tracks, and taking them over
void Domain::Builder::Fliers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    // A lever under the track of a flying Slig that is about, or of one its own switch lets out of a spawner: he
    // stands still for the pull with it over him, so that is dear (where a flying Slig of his own can pull it for
    // him, below, that is the way). The Barracks' path 14: the levers of switches 208 and 214 on the long floor.
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& use = d.mSteps[a.mTag];
        const Entity* lever = use.mKind == StepKind::eUse ? world.Find(use.mEntity) : nullptr;
        if (!nav.Input().mIsAe || !lever || lever->mKind != EntityKind::eLever)
        {
            continue;
        }
        const auto over = [&](s32 fx, s32 fy)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            if (!FlierTrack(nav.Input(), fx, fy, x1, y1, x2, y2, nullptr, nullptr, 3) || lever->CentreX() < x1 - 60 || lever->CentreX() > x2 + 60 || lever->mY2 < y1 || lever->mY2 > y2 + 120)
            {
                return false;
            }
            // (not where the track only just comes onto the lever's screen, 60 of it or less: it sees what is
            // on the screen it is on itself, and is there a few frames of its round. The lever of 208 at 1564,
            // on the screen from 1500, with the track of the flying Slig of 1186 to 1551.)
            const s32 camW = nav.Input().mCamW;
            const s32 lo = (lever->CentreX() / camW) * camW;
            return std::min(x2, lo + camW - 1) - std::max(x1, lo) > 60;
        };
        bool under = false;
        for (const FlierAt& f : world.mFliers)
        {
            under = under || (f.mHalf == lever->mHalf && over(f.mX, f.mY - 15));
        }
        for (const Entity& spawner : world.mEntities)
        {
            // (one that is on has let its flying Slig out already, seen yet or not; and one the lever's switch
            // goes to, whichever way: turned over it lets out another)
            bool lets = spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && spawner.mHalf == lever->mHalf && world.Switch(spawner.mSwitch) != 0 && world.mNoFlier.count(spawner.mId) == 0;
            for (const Goap::Fact& e : a.mEffects)
            {
                lets = lets || (spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && spawner.mHalf == lever->mHalf && e.mKey == Key::Switch(spawner.mSwitch));
            }
            if (lets)
            {
                under = under || over(spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2);
            }
        }
        if (under)
        {
            a.mCost += 1500;
        }
    }
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eFlierSpawner || world.mNoFlier.count(spawner.mId) != 0)
        {
            continue;
        }
        // (a spawner that a switch turns on, off now, with something to do that turns it on: that first)
        bool turnedOn = spawner.mSwitch <= 1 || world.Switch(spawner.mSwitch) != 0;
        bool canTurnOn = false;
        // (what turns it on done already, its switch not yet through the timer between them: as good as on.
        // The Barracks' path 14: planned on the frame the lever of 210 was pulled, with 213 still off, the
        // flying Slig was not to be had and he went for the next lever himself.)
        bool onItsWay = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(spawner.mSwitch), 1}) != a.mEffects.end())
            {
                canTurnOn = true;
                const Goap::Fact& own = a.mEffects.front();
                onItsWay = onItsWay || (own.mKey != Key::Switch(spawner.mSwitch) && own.mKey >= Key::Switch(0) && own.mKey < Key::Switch(256) && world.Switch(static_cast<s32>(own.mKey - Key::Switch(0))) == own.mValue);
            }
        }
        // (nor with a flying Slig of the map's by it to be had: two of them are one too many. Terminal 5: its
        // spawner on, the one taken over met the other at 20 pixels and the grenade for it burst both.)
        bool mapFlier = false;
        const Entity* ownFlier = nullptr;
        for (const Entity& flier : world.mEntities)
        {
            if (!ownFlier && flier.mKind == EntityKind::eFlier && !flier.mGone && flier.mHalf == spawner.mHalf && world.mFleechKilled.count(flier.mId) == 0 && world.Switch(flier.mSwitch) == 0 &&
                std::abs(flier.CentreX() - spawner.CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner.mY1 + spawner.mY2) / 2) <= 1000)
            {
                ownFlier = &flier;
            }
            mapFlier = mapFlier || (flier.mKind == EntityKind::eFlier && !flier.mGone && flier.mHalf == spawner.mHalf && world.mFleechKilled.count(flier.mId) == 0 && world.Switch(flier.mSwitch) == 0 &&
                                    std::abs(flier.CentreX() - spawner.CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner.mY1 + spawner.mY2) / 2) <= 1000);
        }
        const bool wantsOn = !turnedOn && canTurnOn && !onItsWay && !mapFlier;
        // The cells he can get to without going onto the floor of any of those Sligs
        const std::vector<FlierTarget> targets = FlierTargets(nav.Input(), world, spawner);
        // (where he stands on the floor of one of them there is no bombing it from, but a lever or a lock the
        // flying Slig is wanted for is another matter: then nothing is kept off)
        bool onTheirs = false;
        const auto guarded = [&nav, &targets, &onTheirs](s32 node)
        {
            if (onTheirs)
            {
                return false;
            }
            for (const FlierTarget& target : targets)
            {
                if (OnFlierTargetsFloor(nav, target, node))
                {
                    return true;
                }
            }
            return false;
        };
        std::vector<u8> reach(nav.Nodes().size(), 0);
        if (abeNode < 0)
        {
            continue;
        }
        onTheirs = guarded(abeNode);
        std::vector<s32> open{abeNode};
        reach[abeNode] = 1;
        // (how each cell was come to: the cell before it, and the edge if it was one)
        std::vector<std::pair<s32, s32>> cameBy(nav.Nodes().size(), {-1, -1});
        while (!open.empty())
        {
            const s32 at = open.back();
            open.pop_back();
            // (the cells of a region are walked between without an edge)
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                if (!reach[n] && d.mRegions[n] == d.mRegions[at] && !guarded(static_cast<s32>(n)))
                {
                    reach[n] = 1;
                    cameBy[n] = {at, -1};
                    open.push_back(static_cast<s32>(n));
                }
            }
            for (std::size_t ei = 0; ei < nav.Edges().size(); ei++)
            {
                const NavEdge& edge = nav.Edges()[ei];
                // (not through what is shut as things are: the place to take it over from is one he can get to now)
                // (but into the stretch of the flying Slig that is to be taken over: that is where it is had)
                s32 sw = 0;
                s32 value = 0;
                if (edge.mFrom == at && !reach[edge.mTo] && nav.Condition(edge, &sw, &value) && world.Switch(sw) != value && !(ownFlier && sw == ownFlier->mSwitch))
                {
                    continue;
                }
                if (edge.mFrom == at && !reach[edge.mTo] && !guarded(edge.mTo))
                {
                    reach[edge.mTo] = 1;
                    cameBy[edge.mTo] = {at, static_cast<s32>(ei)};
                    open.push_back(edge.mTo);
                }
            }
        }
        // (not by its own track only, though it is off: the Barracks' path 7 has one flying about already by
        // a spawner that is off, and that one is taken over from a screen of its own track)
        s32 spot = FlierSpot(nav, world, spawner, reach, false);
        // (no place for it but on screens with security orbs: from one of those once its orb is gone, where
        // something here gets rid of that orb. Terminal 5: the Chant Protector over the Brew machine's screen is
        // blown up with a fart, and the flying Slig taken over from that screen then.)
        s32 orbGone = 0;
        if (spot < 0)
        {
            for (const Entity& orb : world.mEntities)
            {
                if (orb.mKind != EntityKind::eSecurityOrb || orb.mGone || spot >= 0)
                {
                    continue;
                }
                // (a Brew machine about: a fart is flown at an orb, further on)
                bool can = false;
                for (const Entity& brew : world.mEntities)
                {
                    can = can || (brew.mKind == EntityKind::eBrew && !brew.mGone);
                }
                if (!can)
                {
                    continue;
                }
                World without = world;
                for (Entity& e : without.mEntities)
                {
                    e.mGone = e.mGone || e.mId == orb.mId;
                }
                spot = FlierSpot(nav, without, spawner, reach, false);
                orbGone = spot >= 0 ? World::HazardSwitch(orb.mId) : 0;
            }
        }
        if (spot < 0)
        {
            continue;
        }
        // The way to that place goes into the stretch of the flying Slig to be had: he is to be at the way in, the
        // step goes on from there by itself, and what is done with it sees it gone (it is burst at the end).
        // Terminal 5: the one under the Chant Protector, whose grenades got him on the mines' floor six times in
        // a row.
        std::vector<Goap::Fact> flierGone;
        s32 wayIn = spot;
        if (ownFlier)
        {
            flierGone.push_back({Key::Switch(ownFlier->mSwitch), 1});
            for (s32 at = spot; at >= 0 && cameBy[at].first >= 0; at = cameBy[at].first)
            {
                s32 sw = 0;
                s32 value = 0;
                if (cameBy[at].second >= 0 && nav.Condition(nav.Edges()[cameBy[at].second], &sw, &value) && sw == ownFlier->mSwitch && world.Switch(sw) != value)
                {
                    wayIn = cameBy[at].first;
                }
            }
        }
        // One step for those that can be got at as things are, and one for each that something has to be opened
        // for first
        std::vector<Goap::Fact> gives;
        std::string names;
        DomainStep bomb;
        bomb.mKind = StepKind::eFlierBomb;
        bomb.mEntity = spawner.mId;
        bomb.mEdge = spot;
        const std::string from = " with the flying Slig of FlierSpawner#" + std::to_string(spawner.mId) + " from " + std::to_string(nav.Nodes()[spot].mX) + "," + std::to_string(nav.Nodes()[spot].mY);
        for (const FlierTarget& target : targets)
        {
            if (onTheirs)
            {
                break;
            }
            // (its floor is a stretch nothing is crossed into until it is dead: GameView::BuildNavInput)
            const Goap::Fact dead{Key::Switch(World::HazardSwitch(target.mSlig)), 1};
            if (!target.mShots.empty())
            {
                gives.push_back(dead);
                names += " #" + std::to_string(target.mSlig);
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(wayIn)};
            for (const std::pair<s32, s32>& need : target.mNeeds)
            {
                pre.push_back({Key::Switch(need.first), need.second});
            }
            if (orbGone != 0)
            {
                pre.push_back({Key::Switch(orbGone), 1});
            }
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            add("Bomb Slig #" + std::to_string(target.mSlig) + from + " once the way to it is open", pre, {dead}, 800, bomb);
        }
        if (!gives.empty())
        {
            std::vector<Goap::Fact> pre{regionFact(wayIn)};
            if (orbGone != 0)
            {
                pre.push_back({Key::Switch(orbGone), 1});
            }
            gives.insert(gives.end(), flierGone.begin(), flierGone.end());
            // (its spawner off, and a lever for it: on first. Terminal 5: each flying Slig that is burst turns
            // the spawner off again.)
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            add("Bomb Sligs" + names + from, pre, gives, 800, bomb);
        }
        // A lever it can fly to it pulls for him: what his own pull of it needs and gives, but for where he
        // stands. (The Barracks' path 1: "the right lever deactivates the electric walls and opens the door",
        // on a floor he can't get to.)
        std::vector<s32> which;
        const std::vector<NavLine> shut = FartFlight::Gates(nav.Input(), spawner.mHalf, &world, &which);
        const s32 fromX = spawner.CentreX();
        const s32 fromY = (spawner.mY1 + spawner.mY2) / 2;
        for (const Entity& lever : world.mEntities)
        {
            // (as far as a Slig it bombs: Zulag 11's at 1962,1200, the way on, "go up after the door marked 'A', kill
            // the flying Slig and pull the lever", 1,940 from where it is let out)
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mHalf != spawner.mHalf || std::abs(lever.CentreX() - fromX) + std::abs(lever.mY2 - fromY) > 2 * kFlierReach)
            {
                continue;
            }
            bool way = false;
            for (s32 side = 0; side < 2 && !way; side++)
            {
                const FlierFlight::Shot pull = FlierFlight::LeverPull(lever.CentreX(), lever.mY2 - 4, side == 1);
                std::vector<std::pair<s32, s32>> corners;
                way = FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, pull.mX, pull.mY, &shut, corners, &world);
            }
            const std::string own = "Use " + std::string(EntityKindName(lever.mKind)) + "#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " o";
            const std::size_t count = d.mActions.size();
            for (std::size_t ai = 0; way && ai < count; ai++)
            {
                const DomainStep own_step = d.mSteps[d.mActions[ai].mTag];
                const std::string name = d.mActions[ai].mName;
                if (own_step.mKind != StepKind::eUse || own_step.mEntity != lever.mId || (name != own + "n" && name != own + "ff"))
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(wayIn)};
                for (const Goap::Fact& fact : d.mActions[ai].mPre)
                {
                    if (fact.mKey != Key::kRegion)
                    {
                        pre.push_back(fact);
                    }
                }
                if (wantsOn)
                {
                    // (and not the lever that turns it on, with the flying Slig it lets out)
                    if (std::find(d.mActions[ai].mEffects.begin(), d.mActions[ai].mEffects.end(), Goap::Fact{Key::Switch(spawner.mSwitch), 1}) != d.mActions[ai].mEffects.end())
                    {
                        continue;
                    }
                    pre.push_back({Key::Switch(spawner.mSwitch), 1});
                }
                DomainStep pull;
                pull.mKind = StepKind::eFlierPull;
                pull.mEntity = spawner.mId;
                pull.mOther = lever.mId;
                pull.mEdge = spot;
                std::vector<Goap::Fact> effects = d.mActions[ai].mEffects;
                effects.insert(effects.end(), flierGone.begin(), flierGone.end());
                if (orbGone != 0)
                {
                    pre.push_back({Key::Switch(orbGone), 1});
                }
                add("Have the flying Slig of FlierSpawner#" + std::to_string(spawner.mId) + " pull " + name.substr(4), pre, effects, 700, pull);
            }
        }
        // A Slig lock it can fly into the box of: it says the code back as one that walks does. (The Barracks'
        // Slig bunks: "possess the flying Slig... Talk to the Slig Lock".)
        for (const Entity& lock : world.mEntities)
        {
            if (lock.mKind != EntityKind::eSligLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0 || world.mLockCodes.count(lock.mId) == 0 || lock.mHalf != spawner.mHalf ||
                std::abs(lock.CentreX() - fromX) + std::abs((lock.mY1 + lock.mY2) / 2 - fromY) > kFlierReach)
            {
                continue;
            }
            std::vector<std::pair<s32, s32>> corners;
            if (!FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, lock.CentreX(), (lock.mY1 + lock.mY2) / 2, &shut, corners, &world))
            {
                continue;
            }
            DomainStep speak;
            speak.mKind = StepKind::eFlierLock;
            speak.mEntity = spawner.mId;
            speak.mOther = lock.mId;
            speak.mEdge = spot;
            // (with the spawner turned on, as for a lever: the Barracks' Slig Bunks, the flying Slig lost and its
            // spawner off again, "have Abe climb up here and pull the lever")
            std::vector<Goap::Fact> pre{regionFact(spot)};
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            add("Open SligLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with the flying Slig of FlierSpawner#" + std::to_string(spawner.mId), pre, {{Key::Switch(lock.mSwitch), 1}}, 900, speak);
        }
    }
}

// A Slig lock, answered by a Slig taken over
void Domain::Builder::SligLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // A Slig lock: a Slig that Abe has taken over says its code back to it. The Slig is one a spawner makes when
    // its lever is pulled, taken over from by the lever (on its screen, with no orb there), and walked to the
    // lock (SligWay): what is shut on its way has to be open first, and the Sligs it walks into it shoots.
    // (Feeco's path 3: "pull the lever to summon a Slig, then possess him. Walk him right. Say Hi to the Slig
    // Lock, then repeat after it".)
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eSligLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0 || world.mLockCodes.count(lock.mId) == 0)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch <= 1 || slig.mHalf != lock.mHalf)
            {
                continue;
            }
            const s32 start = SligNode(nav, slig);
            if (start < 0)
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                // (or a wheel: Zulag 14, "Climb to the upper wheel and turn it to summon a Slig ... possess the
                // Slig ... talk to the Slig Voice Lock")
                if ((lever.mKind != EntityKind::eLever && lever.mKind != EntityKind::eWorkWheel) || lever.mSwitch != slig.mSwitch)
                {
                    continue;
                }
                const s32 stand = UseNode(nav, lever, nullptr);
                if (stand < 0)
                {
                    continue;
                }
                const s32 cam = nav.CameraOf(nav.Nodes()[stand].mX, nav.Nodes()[stand].mY - 5);
                bool orb = false;
                for (const Entity& e : world.mEntities)
                {
                    orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
                }
                // (and none with a Glukkon on that screen: see below)
                if (GlukkonOn(nav, world, cam, lever.mSwitch))
                {
                    continue;
                }
                // (with an orb there: taken over from out of a well on the lock's screen, where it comes after him.
                // The brewery's fourth Zulag: "Pull the lever to summon a Slig. When he passes right, climb down
                // behind him and run left. He'll chase you, so jump into the well on the next screen. Possess
                // him from the background.")
                if ((orb && SligLockPerch(nav, world, lock, slig) < 0) || nav.CameraOf(nav.Nodes()[start].mX, nav.Nodes()[start].mY - 5) != cam)
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(stand)};
                const std::vector<s32> way = SligWay(nav, start, [&](s32 n)
                                                     { return AtSligLock(nav, lock, n); }, &pre, nullptr);
                if (way.empty() && !AtSligLock(nav, lock, start))
                {
                    continue;
                }
                // (what it opens itself is no gate on its way, nor what the lever that calls it opens)
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lock.mSwitch), 1}), pre.end());
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lever.mSwitch), 1}), pre.end());
                std::vector<Goap::Fact> gives{{Key::Switch(lock.mSwitch), 1}};
                LockersCleared(nav, world, way, pre, gives);
                for (u32 met : SligsMet(nav, world, start, way, slig.mId))
                {
                    gives.push_back({Key::Mud(met), 2});
                }
                DomainStep step;
                step.mKind = StepKind::eSligLock;
                step.mEntity = lock.mId;
                step.mOther = slig.mId;
                step.mEdge = static_cast<s32>(lever.mId);
                const std::string name = "Open SligLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with Slig#" + std::to_string(slig.mId) + " called by " + EntityKindName(lever.mKind) + "#" + std::to_string(lever.mId);
                add(name, pre, gives, 600 + 20 * static_cast<s32>(way.size()), step);
                // And on from the lock, the Sligs of the map it can get to with what is open then, killed with it
                // before it is burst (Zulag 14: "Take the lift down. Kill all of the Sligs, moving left to the
                // end."): SligLockTask, mKill
                const s32 at = way.empty() ? start : nav.Edges()[way.back()].mTo;
                std::vector<u32> kill;
                std::vector<Goap::Fact> killPre = pre;
                std::vector<Goap::Fact> killGives = gives;
                for (const Entity& other : world.mEntities)
                {
                    const s32 otherAt = other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mState != 1 && other.mHalf == slig.mHalf ? SligNode(nav, other) : -1;
                    if (otherAt < 0 || mD.mStart.Has({Key::Mud(other.mId), 2}) || std::find(gives.begin(), gives.end(), Goap::Fact{Key::Mud(other.mId), 2}) != gives.end())
                    {
                        continue;
                    }
                    const s32 line = nav.Nodes()[otherAt].mLine;
                    std::vector<Goap::Fact> gates;
                    const std::vector<s32> on = SligWay(nav, at, [&](s32 n)
                                                        { return nav.Nodes()[n].mLine == line; }, &gates, nullptr);
                    if (on.empty() && nav.Nodes()[at].mLine != line)
                    {
                        continue;
                    }
                    // (only through what is open now, or what the lock and its caller open)
                    bool shut = false;
                    for (const Goap::Fact& g : gates)
                    {
                        shut = shut || (!(g == Goap::Fact{Key::Switch(lock.mSwitch), 1}) && !(g == Goap::Fact{Key::Switch(lever.mSwitch), 1}) && !mD.mStart.Has(g));
                    }
                    if (!shut)
                    {
                        kill.push_back(other.mId);
                        killGives.push_back({Key::Mud(other.mId), 2});
                    }
                }
                if (!kill.empty())
                {
                    std::string names;
                    for (u32 id : kill)
                    {
                        names += " #" + std::to_string(id);
                    }
                    DomainStep killStep = step;
                    killStep.mKill = kill;
                    add(name + ", then kill Sligs" + names + " with it", killPre, killGives, 900 + 20 * static_cast<s32>(way.size()) + 200 * static_cast<s32>(kill.size()), killStep);
                }
            }
        }
    }

    // And a Slig the map puts there, taken over by his chant from a place on its screen (with no orb on it): Zulag
    // 12, "possess the lower Slig and talk to the Slig Voice Lock", the one by the security door at 775..901,980
    // that opens the tunnel's doors (switch 103).
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eSligLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0 || world.mLockCodes.count(lock.mId) == 0)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            // (AO: from the screen next to it too, Zulag 2's start: "possess the Slig. Have him go left until you reach the voice
            // print machine", the Slig of 1342 and the machine of 456)
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mHalf != lock.mHalf || std::abs(slig.CentreX() - lock.CentreX()) > (nav.Input().mIsAe ? 800 : 1100))
            {
                continue;
            }
            const s32 start = SligNode(nav, slig);
            if (start < 0)
            {
                continue;
            }
            const s32 cam = nav.CameraOf(nav.Nodes()[start].mX, nav.Nodes()[start].mY - 5);
            bool orb = false;
            for (const Entity& e : world.mEntities)
            {
                orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
            }
            if (orb || GlukkonOn(nav, world, cam, 0))
            {
                continue;
            }
            // (from the place on its screen furthest from it that is off its floor, or on it if there is none: the best of each
            // region, as one may be got to and another not. AO, Zulag 2's start: the ledge of 1464..1639,699 has a wall at
            // 1603, and the far side of it, the best, can't be got to.)
            std::map<s32, std::pair<s32, s32>> bestOf;
            s32 stand = -1;
            s32 standScore = -1;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mHalf != slig.mHalf || node.mHazard || nav.CameraOf(node.mX, node.mY - 5) != cam || mD.mRegions[n] < 0)
                {
                    continue;
                }
                const s32 score = std::abs(node.mX - slig.CentreX()) + (std::abs(node.mY - slig.mY2) > 30 ? 1000 : 0);
                if (score > standScore)
                {
                    standScore = score;
                    stand = n;
                }
                auto it = bestOf.find(mD.mRegions[n]);
                if (it == bestOf.end() || score > it->second.first)
                {
                    bestOf[mD.mRegions[n]] = {score, n};
                }
            }
            // (AE as it was: the one best of all, the first of them)
            if (nav.Input().mIsAe)
            {
                bestOf.clear();
                if (stand >= 0)
                {
                    bestOf[mD.mRegions[stand]] = {standScore, stand};
                }
            }
            for (const auto& [region, best] : bestOf)
            {
                const s32 from = best.second;
                std::vector<Goap::Fact> pre{regionFact(from)};
                const std::vector<s32> way = SligWay(nav, start, [&](s32 n)
                                                     { return AtSligLock(nav, lock, n); }, &pre, nullptr);
                if (way.empty() && !AtSligLock(nav, lock, start))
                {
                    continue;
                }
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lock.mSwitch), 1}), pre.end());
                std::vector<Goap::Fact> gives{{Key::Switch(lock.mSwitch), 1}};
                LockersCleared(nav, world, way, pre, gives);
                for (u32 met : SligsMet(nav, world, start, way, slig.mId))
                {
                    gives.push_back({Key::Mud(met), 2});
                }
                DomainStep step;
                step.mKind = StepKind::eSligLock;
                step.mEntity = lock.mId;
                step.mOther = slig.mId;
                // (no lever: the place it is taken over from, as -1 - node)
                step.mEdge = -1 - from;
                add("Open SligLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with Slig#" + std::to_string(slig.mId) + " taken over from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY), pre, gives, 700 + 20 * static_cast<s32>(way.size()), step);
            }
        }
    }

    // A lever only a Slig gets to: the Slig of a spawner, called and taken over as for a lock, walked there and has
    // it pull it. (Zulag 10: "pull the lever, then possess the Slig that appears. Go right and kill the other Sligs
    // as you go ... Go left and teleport to the background near Abe, and pull the right lever to turn off the last
    // electric fence.")
    for (const Entity& target : world.mEntities)
    {
        if (target.mKind != EntityKind::eLever || target.mSwitch <= 1 || world.Switch(target.mSwitch) != 0)
        {
            continue;
        }
        bool faceLeft = false;
        const s32 at = UseNode(nav, target, &faceLeft);
        if (at < 0)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch <= 1 || slig.mSwitch == target.mSwitch)
            {
                continue;
            }
            const s32 start = SligNode(nav, slig);
            if (start < 0)
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mSwitch != slig.mSwitch || lever.mId == target.mId)
                {
                    continue;
                }
                const s32 stand = UseNode(nav, lever, nullptr);
                if (stand < 0)
                {
                    continue;
                }
                const s32 cam = nav.CameraOf(nav.Nodes()[stand].mX, nav.Nodes()[stand].mY - 5);
                bool orb = false;
                for (const Entity& e : world.mEntities)
                {
                    orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
                }
                // (nor with a Glukkon on that screen: the chant takes it before the Slig, Abe::FindObjectToPossess.
                // Zulag 9's third executive office, where the Glukkon is the one to call the Slig.)
                orb = orb || GlukkonOn(nav, world, cam, lever.mSwitch);
                if (orb || nav.CameraOf(nav.Nodes()[start].mX, nav.Nodes()[start].mY - 5) != cam)
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(stand), {Key::Switch(target.mSwitch), 0}};
                const std::vector<s32> way = SligWay(nav, start, [at](s32 n)
                                                     { return n == at; }, &pre, nullptr);
                if (way.empty() && start != at)
                {
                    continue;
                }
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(target.mSwitch), 1}), pre.end());
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lever.mSwitch), 1}), pre.end());
                std::vector<Goap::Fact> gives{{Key::Switch(target.mSwitch), 1}};
                LockersCleared(nav, world, way, pre, gives);
                for (u32 met : SligsMet(nav, world, start, way, slig.mId))
                {
                    gives.push_back({Key::Mud(met), 2});
                }
                DomainStep step;
                step.mKind = StepKind::eSligLock;
                step.mEntity = target.mId;
                step.mOther = slig.mId;
                step.mEdge = static_cast<s32>(lever.mId);
                add("Pull Lever#" + std::to_string(target.mId) + " sw" + std::to_string(target.mSwitch) + " with Slig#" + std::to_string(slig.mId) + " called by Lever#" + std::to_string(lever.mId), pre, gives, 900 + 20 * static_cast<s32>(way.size()), step);
            }
        }
    }
}

// A Brew machine, its farts flown to mines, Sligs and orbs
void Domain::Builder::BrewMachines()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A Brew machine: the fart he has after a Brew can be flown through the air to a mine or a Slig and set off
    // there (FartFlight), from where he drank it. Not with an orb on the machine's screen: it is flown by
    // chanting. And until a Slig the fart can get to is dead, nothing is crossed onto its floor near it.
    for (const Entity& brew : world.mEntities)
    {
        if (brew.mKind != EntityKind::eBrew || brew.mGone)
        {
            continue;
        }
        const s32 at = UseNode(nav, brew, nullptr);
        // (with an orb on the machine's screen, once that is gone: a fart got there by other means, say. Zulag 9's
        // sixth level, "fart while on the edge and move all the way right before it explodes, taking out the Chant
        // Protector ... Drink more brews and fly your farts up the shaft". Planned with it there, the farts at the
        // Sligs up the shaft were not known of until it was gone, and there was no way out.)
        std::vector<Goap::Fact> orbsGone;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mCamera == brew.mCamera)
            {
                orbsGone.push_back({Key::Switch(World::HazardSwitch(e.mId)), 1});
            }
        }
        if (at < 0)
        {
            continue;
        }
        const NavNode& stand = nav.Nodes()[at];
        const FartFlight::Point from{stand.mX, stand.mY - 28};
        // (an orb with a flying Slig under it is what the Brew is for: nothing else until that orb is gone. A
        // machine has only so many: Terminal 5's two went on two mines, and the Chant Protector stayed.)
        u32 orbFirst = 0;
        for (const Entity& flier : world.mEntities)
        {
            for (const Entity& orbOver : world.mEntities)
            {
                if (orbFirst == 0 && flier.mKind == EntityKind::eFlier && !flier.mGone && world.Switch(flier.mSwitch) == 0 && orbOver.mKind == EntityKind::eSecurityOrb && !orbOver.mGone && orbOver.mCamera == flier.mCamera)
                {
                    orbFirst = orbOver.mId;
                }
            }
        }
        for (const Entity& target : world.mEntities)
        {
            if (orbFirst != 0 && target.mId != orbFirst)
            {
                continue;
            }
            const bool mine = target.mKind == EntityKind::eMine;
            const bool slig = target.mKind == EntityKind::eSlig && world.mFleechKilled.count(target.mId) == 0;
            // (or a security orb: gone, he can chant on its screen. Terminal 5: "Fart and possess it, and fly it up
            // top to blow up the Chant Protector on the screen above".)
            const bool orbTarget = target.mKind == EntityKind::eSecurityOrb;
            if ((!mine && !slig && !orbTarget) || target.mGone || (target.mHalf != stand.mHalf && !orbTarget))
            {
                continue;
            }
            // (an orb hangs: to just under it)
            const FartFlight::Point to{target.CentreX(), orbTarget ? target.mY2 + 14 : target.mY2 - 25};
            // (not where the blast, or the mine's own, would get him)
            if (std::abs(to.mX - stand.mX) < 150 && std::abs(to.mY - stand.mY) < 150)
            {
                continue;
            }
            // Round every gate and trap door if it can be, else through the ones that can be opened, with them
            // open first
            std::vector<FartFlight::Point> corners;
            s32 length = 0;
            std::vector<Goap::Fact> pre{regionFact(at), {Key::kBrew, 0}};
            pre.insert(pre.end(), orbsGone.begin(), orbsGone.end());
            std::vector<s32> which;
            const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), stand.mHalf, nullptr, &which);
            if (!FartFlight::Route(nav.Input(), stand.mHalf, from, to, kFartReach, corners, &length, &gates))
            {
                if (!FartFlight::Route(nav.Input(), stand.mHalf, from, to, kFartReach, corners, &length))
                {
                    continue;
                }
                bool can = true;
                for (std::size_t g = 0; g < gates.size(); g++)
                {
                    if (FartFlight::Through(from, corners, gates[g]))
                    {
                        const NavFeature& f = nav.Input().mFeatures[which[g]];
                        can = can && f.mSwitch > 1;
                        pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                    }
                }
                if (!can)
                {
                    continue;
                }
            }
            DomainStep bomb;
            bomb.mKind = StepKind::eFartBomb;
            bomb.mEntity = target.mId;
            bomb.mOther = brew.mId;
            const Goap::Fact done = mine ? Goap::Fact{Key::Switch(target.mSwitch), 1} : orbTarget ? Goap::Fact{Key::Switch(World::HazardSwitch(target.mId)), 1} : Goap::Fact{Key::Mud(target.mId), 2};
            if (slig)
            {
                for (Goap::Action& a : d.mActions)
                {
                    const DomainStep& s = d.mSteps[a.mTag];
                    s32 node = -1;
                    if (s.mKind == StepKind::eExit && s.mEdge >= 0)
                    {
                        node = nav.Exits()[s.mEdge].mNode;
                    }
                    else if (s.mKind == StepKind::eCross && s.mEdge >= 0)
                    {
                        node = nav.Edges()[s.mEdge].mTo;
                    }
                    // (onto its floor, not along it: Zulag 9's sixth level, "When the Slig passes you, sneak right to
                    // the shadow beside the SoulStorm Brew Machine")
                    const bool along = s.mKind == StepKind::eCross && s.mEdge >= 0 && node >= 0 && std::abs(nav.Nodes()[nav.Edges()[s.mEdge].mFrom].mY - nav.Nodes()[node].mY) <= 10;
                    if (node >= 0 && !along && nav.Nodes()[node].mHalf == target.mHalf && std::abs(nav.Nodes()[node].mY - target.mY2) <= 30 &&
                        std::abs(nav.Nodes()[node].mX - target.CentreX()) <= kFartSligZone)
                    {
                        a.mPre.push_back(done);
                        mFartFirst.push_back({static_cast<std::size_t>(&a - d.mActions.data()), done});
                    }
                }
            }
            // (a mine's blast at it sets off the other mines it reaches too: the fart's own blast, 60 to each side.
            // A mine's going off sets off no other, Mine::VTakeDamage. FeeCo's Terminal 2: the four by its door at
            // 1275..1350,440, "blow up the mines preventing you from reaching the door" with one Brew, were planned
            // a Brew each, and the machine's three were not enough.)
            std::vector<Goap::Fact> gives{done};
            for (const Entity& other : mine ? world.mEntities : NoneOf<Entity>())
            {
                if (other.mKind == EntityKind::eMine && !other.mGone && other.mId != target.mId && other.mHalf == target.mHalf && other.mSwitch > 1 && std::abs(other.mY2 - target.mY2) <= 20 &&
                    std::abs(other.CentreX() - target.CentreX()) <= FartFlight::kBlastX)
                {
                    gives.push_back({Key::Switch(other.mSwitch), 1});
                }
            }
            // (it drinks there: one of the machine's Brews)
            for (s32 k = 0; k < std::min(brew.mState, 8); k++)
            {
                std::vector<Goap::Fact> preK = pre;
                preK.push_back({Key::BrewsUsed(brew.mId), k});
                std::vector<Goap::Fact> givesK = gives;
                givesK.push_back({Key::BrewsUsed(brew.mId), k + 1});
                add("Fly a fart from " + std::string(EntityKindName(brew.mKind)) + "#" + std::to_string(brew.mId) + " to " + EntityKindName(target.mKind) + "#" + std::to_string(target.mId), preK, givesK, 400 + length / 3, bomb);
            }
        }
    }
    // And at a security orb with the Brew in him, from wherever a fart gets to it: the machine may be where none
    // does. (The brewery's first hub: "drink a Brew, then go back down to the bottom ... Fart and possess it, then
    // blow up the Chant Protector on the screen with the Glukkon". The machine is at the top of the lift's
    // shaft, which the lift he rode up fills.) Not from the orb's own screen, nor any other orb's: it is flown
    // by chanting.
    {
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            machines = machines || (brew.mKind == EntityKind::eBrew && !brew.mGone);
        }
        // (or the Brew in him now, the machine's last: Zulag 12, the one drunk for the Slig by the last wheel)
        machines = machines || world.mBrew;
        const std::size_t before = d.mActions.size();
        std::set<u32> zoned;
        // (and at a Slig the same way: Zulag 12, "drink one last brew, but save your fart for later ... Go right
        // along the bottom and stop on the first empty screen. Now, fart and possess it, fly it right under the
        // tunnel and blow up the Slig", the one by the wheel at 1750,860, out of a fart's reach from the machine)
        for (const Entity& orb : world.mEntities)
        {
            const bool isSlig = orb.mKind == EntityKind::eSlig && orb.mSwitch <= 1 && orb.mState != 1;
            if (!machines || (orb.mKind != EntityKind::eSecurityOrb && !isSlig) || orb.mGone)
            {
                continue;
            }
            const FartFlight::Point to{orb.CentreX(), isSlig ? orb.mY2 - 25 : orb.mY2 + 14};
            std::set<s32> regions;
            for (std::size_t ai = 0; ai < before; ai++)
            {
                const DomainStep s2 = d.mSteps[d.mActions[ai].mTag];
                if (s2.mKind != StepKind::eCross || s2.mEdge < 0)
                {
                    continue;
                }
                s32 node = nav.Edges()[s2.mEdge].mTo;
                // (at a Slig: from the place of that region nearest it on its floor, no nearer than its blast: a fart
                // only lasts so long. Zulag 12: from 812,980 the one by the last wheel at 1800 was not got.)
                // (and at an orb from the place of that region nearest it that is not on an orb's screen, where the
                // chant that flies the fart is zapped: Zulag 12's fart for the orb at 4005 from 1262,480 was lost)
                if (regions.count(d.mRegions[node]) == 0)
                {
                    s32 nearest = -1;
                    for (s32 m = 0; m < static_cast<s32>(nav.Nodes().size()); m++)
                    {
                        const NavNode& c = nav.Nodes()[m];
                        if (d.mRegions[m] != d.mRegions[node] || c.mHazard || c.mLow || c.mLiftStop >= 0 || c.mHalf != orb.mHalf || (isSlig && std::abs(c.mY - orb.mY2) > 30) || std::abs(c.mX - to.mX) < 180)
                        {
                            continue;
                        }
                        bool onOrbScreen = false;
                        for (const Entity& e : world.mEntities)
                        {
                            onOrbScreen = onOrbScreen || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), (e.mY1 + e.mY2) / 2) == nav.CameraOf(c.mX, c.mY - 20));
                        }
                        if (onOrbScreen)
                        {
                            continue;
                        }
                        if (nearest < 0 || std::abs(c.mX - to.mX) < std::abs(nav.Nodes()[nearest].mX - to.mX))
                        {
                            nearest = m;
                        }
                    }
                    if (nearest >= 0 && (isSlig || std::abs(nav.Nodes()[nearest].mX - to.mX) + std::abs(nav.Nodes()[nearest].mY - to.mY) < std::abs(nav.Nodes()[node].mX - to.mX) + std::abs(nav.Nodes()[node].mY - to.mY)))
                    {
                        node = nearest;
                    }
                }
                const NavNode& n = nav.Nodes()[node];
                if (n.mHazard || n.mLow || n.mLiftStop >= 0 || regions.count(d.mRegions[node]) != 0 || (std::abs(to.mX - n.mX) < 150 && std::abs(to.mY - n.mY) < 150))
                {
                    continue;
                }
                bool watched = false;
                for (const Entity& e : world.mEntities)
                {
                    watched = watched || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), (e.mY1 + e.mY2) / 2) == nav.CameraOf(n.mX, n.mY - 20));
                }
                std::vector<FartFlight::Point> corners;
                s32 length = 0;
                // (round every gate if it can be, else through the ones a switch opens, with them open first: "Pull
                // the lever on the upper ledge again to drop the barrier. Fart and possess it")
                std::vector<Goap::Fact> pre{regionFact(node), {Key::kBrew, 1}};
                std::vector<s32> which;
                const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), n.mHalf, nullptr, &which);
                const FartFlight::Point from{n.mX, n.mY - 28};
                // (nor in the sweep of a motion detector's beam: the fart and the chant for it are not keeping still,
                // and a Greeter that a beam sees him in comes and zaps him. Zulag 12: "go left very carefully past
                // the Greeter's motion sensors. Climb up to the SoulStorm Brew Machine, drink one, fart and possess
                // it", not from by the Greeter's beams at 1637,480.)
                // (and the Greeters' floors near where the map has them: their beams are not seen from off their
                // screen. Zulag 12's at 1637 and 1712 on the floor at 480.)
                for (const Entity& e : world.mEntities)
                {
                    watched = watched || (e.mKind == EntityKind::eGreeter && e.mHalf == n.mHalf && std::abs(e.mY2 - n.mY) <= 30 && std::abs(e.CentreX() - n.mX) <= 250);
                }
                for (const BeamAt& b : world.mBeams)
                {
                    const s32 margin = b.mDrift256 != 0 ? 100 : 60;
                    watched = watched || (b.mHalf == n.mHalf && n.mY >= b.mY1 - 10 && n.mY <= b.mY2 + 60 && n.mX >= b.mMinX - margin && n.mX <= b.mMaxX + margin);
                }
                if (watched)
                {
                    continue;
                }
                if (!FartFlight::Route(nav.Input(), n.mHalf, from, to, kFartReach / 2, corners, &length, &gates))
                {
                    if (!FartFlight::Route(nav.Input(), n.mHalf, from, to, kFartReach / 2, corners, &length))
                    {
                        continue;
                    }
                    bool can = true;
                    for (std::size_t g = 0; g < gates.size(); g++)
                    {
                        if (FartFlight::Through(from, corners, gates[g]))
                        {
                            const NavFeature& f = nav.Input().mFeatures[which[g]];
                            can = can && f.mSwitch > 1;
                            pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                        }
                    }
                    if (!can)
                    {
                        continue;
                    }
                }
                // (one place a region, but not one whose way needs a gate opened while another of that region may
                // not: Zulag 12's first place of the region by the wheel, at 662,980, has its fart through the
                // tunnel's door)
                if (pre.size() <= 2)
                {
                    regions.insert(d.mRegions[node]);
                }
                DomainStep bomb;
                bomb.mKind = StepKind::eFartBomb;
                bomb.mEntity = orb.mId;
                bomb.mEdge = node;
                if (isSlig)
                {
                    if (n.mHalf != orb.mHalf)
                    {
                        continue;
                    }
                    // (flown from there, not left under it: FartBombTask::kFlyFrom)
                    bomb.mOther = 0xFFFFFFFFu;
                    add("Fly a fart from " + std::to_string(n.mX) + "," + std::to_string(n.mY) + " to Slig#" + std::to_string(orb.mId), pre, {{Key::Mud(orb.mId), 2}, {Key::kBrew, 0}}, 500 + length / 3, bomb);
                    // (and, as for one a fart from the machine gets, the ways onto its floor by it need it dead: the
                    // plan then drinks before it goes down, where the machine is out of reach)
                    if (zoned.insert(orb.mId).second)
                    {
                        for (std::size_t ai = 0; ai < before; ai++)
                        {
                            Goap::Action& a = d.mActions[ai];
                            const DomainStep& s3 = d.mSteps[a.mTag];
                            s32 into = -1;
                            if (s3.mKind == StepKind::eExit && s3.mEdge >= 0)
                            {
                                into = nav.Exits()[s3.mEdge].mNode;
                            }
                            else if (s3.mKind == StepKind::eCross && s3.mEdge >= 0)
                            {
                                into = nav.Edges()[s3.mEdge].mTo;
                            }
                            // (and what is used from there: Zulag 12's wheel at 1750,860 is turned from its floor,
                            // the Slig's, which is walked onto inside a region)
                            else if (s3.mKind == StepKind::eUse && s3.mEntity != 0)
                            {
                                const Entity* used = world.Find(s3.mEntity);
                                into = used ? UseNode(nav, *used, nullptr) : -1;
                            }
                            // (a thing used may be up a hoist from its floor: Zulag 12's wheel at 1750,860)
                            const s32 over = s3.mKind == StepKind::eUse ? 120 : 30;
                            // (onto its floor, not along it from where he is on it already: Zulag 9's sixth level, "When
                            // the Slig passes you, sneak right to the shadow beside the SoulStorm Brew Machine", the Brew
                            // for that fart there by the Slig's back)
                            const bool along = s3.mKind == StepKind::eCross && s3.mEdge >= 0 && into >= 0 && std::abs(nav.Nodes()[nav.Edges()[s3.mEdge].mFrom].mY - nav.Nodes()[into].mY) <= 10;
                            if (into >= 0 && !along && nav.Nodes()[into].mHalf == orb.mHalf && nav.Nodes()[into].mY <= orb.mY2 + 30 && nav.Nodes()[into].mY >= orb.mY2 - over &&
                                std::abs(nav.Nodes()[into].mX - orb.CentreX()) <= kFartSligZone)
                            {
                                a.mPre.push_back({Key::Mud(orb.mId), 2});
                                mFartFirst.push_back({ai, {Key::Mud(orb.mId), 2}});
                            }
                        }
                    }
                    continue;
                }
                add("Fly a fart from " + std::to_string(n.mX) + "," + std::to_string(n.mY) + " to SecurityOrb#" + std::to_string(orb.mId), pre, {{Key::Switch(World::HazardSwitch(orb.mId)), 1}, {Key::kBrew, 0}}, 500 + length / 3, bomb);
            }
        }
    }
}

// A Slig on a floor only a lift goes to, and naked Sligs
void Domain::Builder::PantsSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A Slig on a floor only a lift goes to, where a Glukkon's call for help sends a naked Slig for pants: that
    // one, come after him through an open gate whose lever is off its floor, is shut in, taken over from the
    // lever and ridden up the lift to shoot it (PantsSligTask). Until then nothing is drunk or used on that Slig's
    // floor. (The brewery's first hub: "Say Hi to the Brewmaster Glukkon. He'll call for help and wake the
    // sleeping naked Slig ... pull the lever once the Slig comes in, trapping him. Possess him ... Ride it all
    // the way up and shoot the other Slig".)
    for (const Entity& crawler : world.mEntities)
    {
        if (crawler.mKind != EntityKind::eCrawler || crawler.mGone || crawler.mInputs[0] <= 1 || std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), crawler.mInputs[0]) == world.mGlukkonHelp.end())
        {
            continue;
        }
        const Entity* locker = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::ePantsLocker && !e.mGone && e.mHalf == crawler.mHalf &&
                (!locker || std::abs(e.CentreX() - crawler.CentreX()) + std::abs(e.mY2 - crawler.mY2) < std::abs(locker->CentreX() - crawler.CentreX()) + std::abs(locker->mY2 - crawler.mY2)))
            {
                locker = &e;
            }
        }
        if (!locker)
        {
            continue;
        }
        const s32 floorY = locker->mY2;
        const s32 step = NavGraph::GridStep(locker->mHalf);
        bool added = false;
        for (const NavFeature& gate : nav.Input().mFeatures)
        {
            if (added || gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mHalf != locker->mHalf || std::abs(gate.mY2 - floorY) > 30 || world.Switch(gate.mSwitch) != 0)
            {
                continue;
            }
            const s32 gateX = (gate.mX1 + gate.mX2) / 2;
            const s32 side = gateX > locker->CentreX() ? 1 : -1;
            const s32 helloNode = nav.NodeAt(locker->CentreX() + side * 3 * step, floorY, locker->mHalf, 12);
            for (const Entity& lever : world.mEntities)
            {
                const s32 at = lever.mKind == EntityKind::eLever && lever.mSwitch == gate.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                if (added || at < 0 || helloNode < 0 || std::abs(nav.Nodes()[at].mY - floorY) <= 45)
                {
                    continue;
                }
                for (const Entity& target : world.mEntities)
                {
                    if (added || target.mKind != EntityKind::eSlig || target.mGone || target.mHalf != locker->mHalf || target.mY2 > floorY - 100 || world.mFleechKilled.count(target.mId) != 0)
                    {
                        continue;
                    }
                    bool lift = false;
                    for (const NavFeature& f : nav.Input().mFeatures)
                    {
                        for (const NavFeature& g : nav.Input().mFeatures)
                        {
                            lift = lift || (f.mKind == FeatureKind::eLiftStop && g.mKind == FeatureKind::eLiftStop && std::abs(f.mY1 - floorY) <= 12 && (f.mX1 - gateX) * side > 0 && std::abs(g.mX1 - f.mX1) <= 2 &&
                                            std::abs(g.mY1 - target.mY2) <= 30);
                        }
                    }
                    if (!lift)
                    {
                        continue;
                    }
                    const Goap::Fact dead{Key::Mud(target.mId), 2};
                    // (what is drunk or used on its floor waits for that)
                    for (Goap::Action& a : d.mActions)
                    {
                        const DomainStep& s2 = d.mSteps[a.mTag];
                        const Entity* thing = s2.mKind == StepKind::eDrink || s2.mKind == StepKind::eUse ? world.Find(s2.mEntity) : nullptr;
                        if (thing && thing->mHalf == target.mHalf && std::abs(thing->mY2 - target.mY2) <= 30 && std::abs(thing->CentreX() - target.CentreX()) <= 400)
                        {
                            a.mPre.push_back(dead);
                        }
                    }
                    DomainStep call;
                    call.mKind = StepKind::ePantsSlig;
                    call.mEntity = target.mId;
                    call.mOther = lever.mId;
                    call.mEdge = helloNode;
                    add("Kill Slig#" + std::to_string(target.mId) + " with the Slig a Glukkon calls, from " + std::to_string(nav.Nodes()[helloNode].mX) + "," + std::to_string(nav.Nodes()[helloNode].mY) + " and Lever#" + std::to_string(lever.mId),
                        {regionFact(helloNode)}, {dead}, 900, call);
                    added = true;
                }
            }
        }
    }
    // (AE, saving them: a Greeter blown up)
    for (const Entity& greeter : mSaves && nav.Input().mIsAe ? world.mEntities : NoneOf<Entity>())
    {
        if (greeter.mKind == EntityKind::eGreeter && greeter.mGone)
        {
            d.mStart.Set(Key::Mud(greeter.mId), 2);
        }
    }
    for (const Entity& slig : world.mEntities)
    {
        // (gone, or dropped through a trap door: World::mFleechKilled holds whatever was got rid of that way)
        // (or seen on a floor under the one it was put on: down a trap door whoever opened it)
        if (slig.mKind == EntityKind::eSlig && (slig.mGone || world.mFleechKilled.count(slig.mId) != 0 || (slig.mLive && (slig.mLiveY - slig.mY2) * (slig.mHalf ? 2 : 1) > 60)))
        {
            d.mStart.Set(Key::Mud(slig.mId), 2);
        }
    }
}

// A zone that sets a switch when he is in it
void Domain::Builder::Zones()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // A zone that sets a switch when he is in it (an invisible switch): being there is a thing to do like pulling
    // a lever. The Barracks' path 14: the trap door at 1700,1420 is opened by the zone over it.
    {
        std::set<s32> done;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eSwitchZone || f.mA != 0 || f.mSwitch <= 1 || world.Switch(f.mSwitch) != 0 || done.count(f.mSwitch) != 0)
            {
                continue;
            }
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if ((f.mAnyScale || f.mHalf == node.mHalf) && !node.mHazard && node.mX >= f.mX1 && node.mX <= f.mX2 && node.mY - 5 >= f.mY1 && node.mY - 5 <= f.mY2)
                {
                    DomainStep zone;
                    zone.mKind = StepKind::eZone;
                    zone.mEdge = static_cast<s32>(n);
                    zone.mOther = static_cast<u32>(f.mSwitch);
                    add("Walk into the zone of switch " + std::to_string(f.mSwitch) + " at " + std::to_string(node.mX) + "," + std::to_string(node.mY), {regionFact(static_cast<s32>(n)), {Key::Switch(f.mSwitch), 0}}, {{Key::Switch(f.mSwitch), 1}}, 150, zone);
                    done.insert(f.mSwitch);
                    break;
                }
            }
        }
    }
}

// With the Shrykull's power: a chant from a screen zaps what is on it (Shrykull::CanKill: in the current camera).
// From each region with a cell on a screen where there are UXBs or mines still on, or Sligs, fliers or orbs: its
// cell nearest them. The final Zulag: "Roll left 2 screens, stand and chant to destroy all that stands in your way.
// Climb up and turn the wheel marked 'Final Exit'": the hoist at 662,980 comes up on the UXB at 662,920.
void Domain::Builder::ShrykullZaps()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (!world.mShrykull)
    {
        return;
    }
    std::map<s32, std::vector<const Entity*>> byCamera;
    for (const Entity& e : world.mEntities)
    {
        const bool bomb = (e.mKind == EntityKind::eUxb || e.mKind == EntityKind::eMine) && !e.mGone;
        const bool foe = (e.mKind == EntityKind::eSlig || e.mKind == EntityKind::eFlier || e.mKind == EntityKind::eSecurityOrb) && !e.mGone;
        if (bomb || foe)
        {
            const s32 x = e.mLive ? e.mLiveX : e.CentreX();
            const s32 y = e.mLive ? e.mLiveY : e.mY2;
            byCamera[nav.CameraOf(x, y - 5)].push_back(&e);
        }
    }
    for (const auto& screen : byCamera)
    {
        bool bombs = false;
        s32 sumX = 0;
        s32 sumY = 0;
        std::vector<Goap::Fact> gives{{Key::kShrykull, 0}};
        for (const Entity* e : screen.second)
        {
            const bool bomb = e->mKind == EntityKind::eUxb || e->mKind == EntityKind::eMine;
            bombs = bombs || bomb;
            sumX += e->mLive ? e->mLiveX : e->CentreX();
            sumY += e->mLive ? e->mLiveY : e->mY2;
            gives.push_back({Key::Switch(bomb ? e->mSwitch : World::HazardSwitch(e->mId)), 1});
        }
        // (only where there is a bomb to be rid of: a Slig or a flier alone has its own ways, and the power is had once)
        if (screen.first < 0 || !bombs)
        {
            continue;
        }
        const s32 n = static_cast<s32>(screen.second.size());
        const s32 cx = sumX / n;
        const s32 cy = sumY / n;
        std::map<s32, s32> best;
        for (s32 node = 0; node < static_cast<s32>(nav.Nodes().size()); node++)
        {
            const NavNode& at = nav.Nodes()[node];
            if (at.mHazard || at.mLow || at.mLiftStop >= 0 || nav.CameraOf(at.mX, at.mY - 5) != screen.first)
            {
                continue;
            }
            const s32 region = mD.mRegions[node];
            const auto found = best.find(region);
            const auto far = [&](s32 m)
            {
                return std::abs(nav.Nodes()[m].mX - cx) + std::abs(nav.Nodes()[m].mY - cy);
            };
            if (found == best.end() || far(node) < far(found->second))
            {
                best[region] = node;
            }
        }
        for (const auto& from : best)
        {
            DomainStep step;
            step.mKind = StepKind::eShrykull;
            step.mEdge = from.second;
            add("Zap the screen of " + std::to_string(cx) + "," + std::to_string(cy) + " as the Shrykull from " + std::to_string(nav.Nodes()[from.second].mX) + "," + std::to_string(nav.Nodes()[from.second].mY), {regionFact(from.second), {Key::kShrykull, 1}}, gives, 300, step);
        }
    }
}

// Mudokons that follow under him, a floor down, press the plates of their floor for him (FollowBelow): a plate of
// theirs is worked from over it, by watching. (Zulag 13: the slam door at 1600,1120 is opened by them going over the
// plate at 1550 under it.)
void Domain::Builder::FollowersBelow()
{
    const FollowBelow::Result below = FollowBelow::Find(mNav, mWorld, mAbeNode);
    for (const FollowBelow::Plate& plate : below.mPlates)
    {
        s32 from = plate.mFrom.front();
        for (const s32 cell : plate.mFrom)
        {
            from = std::abs(mNav.Nodes()[cell].mX - plate.mX) < std::abs(mNav.Nodes()[from].mX - plate.mX) ? cell : from;
        }
        for (s32 value = 0; value <= 1; value++)
        {
            if ((plate.mOp == 0 && value == 0) || (plate.mOp == 1 && value == 1))
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(from), {Key::Switch(plate.mSwitch), 1 - value}};
            for (const auto& open : plate.mOpen)
            {
                pre.push_back({Key::Switch(open.first), open.second});
            }
            DomainStep step;
            step.mKind = StepKind::eLeadBelow;
            step.mEntity = plate.mId;
            step.mOther = static_cast<u32>(value);
            add("Get the Mudokons under him over FootSwitch#" + std::to_string(plate.mId) + " sw" + std::to_string(plate.mSwitch) + (value ? " on" : " off"), pre, {{Key::Switch(plate.mSwitch), value}}, 300, step);
        }
    }
}

// Foot switches that turn a gate over
void Domain::Builder::FootSwitchGates()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A foot switch that turns a gate over each time it is stepped on (the second Mudomo vault's locks, each
    // between two of them and two gates: in over one, which shuts him in with the lock, and out over the other):
    // stepping on it is a thing to do like pulling a lever
    for (const Entity& plate : world.mEntities)
    {
        if (plate.mKind != EntityKind::eFootSwitch || plate.mGone || plate.mOp != 2 || plate.mSwitch <= 1)
        {
            continue;
        }
        bool gate = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            // (an electric wall too: Zulag 13's at 1375, off by the plate at 1300..1324 that toggles switch 118)
            gate = gate || (f.mKind == FeatureKind::eBarrier && (f.mSolid || f.mBeam) && f.mSwitch == plate.mSwitch);
        }
        const s32 on = nav.NodeAt(plate.CentreX(), plate.mY2, plate.mHalf, 30);
        if (!gate || on < 0)
        {
            continue;
        }
        // (either way: it turns over each time, so a plan may shut the gates with one and open them again with
        // another. In over one and shut in with the lock, and out over the other: as planned only the way the
        // switch is now, the way out was never there to plan.)
        for (s32 now = 0; now <= 1; now++)
        {
            DomainStep stepOn;
            stepOn.mKind = StepKind::eStepOn;
            stepOn.mEntity = plate.mId;
            stepOn.mEdge = on;
            // (the switch as it is to be after, plus one: the task is done when it is so)
            stepOn.mOther = static_cast<u32>((now ? 0 : 1) + 1);
            add("Step on FootSwitch#" + std::to_string(plate.mId) + " sw" + std::to_string(plate.mSwitch) + (now ? " off" : " on"), {regionFact(on), {Key::Switch(plate.mSwitch), now}}, {{Key::Switch(plate.mSwitch), now ? 0 : 1}, {Key::kPlate, static_cast<s32>(plate.mId)}}, 60, stepOn);
        }
    }
    // (and a gate that is shut is opened from the one of them nearest to it: on the way from another he would
    // step on that one too, and shut it again. Measured there: in and out of the cell at 1287 four times.)
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& s = d.mSteps[a.mTag];
        if (s.mKind != StepKind::eCross || s.mEdge < 0 || nav.Edges()[s.mEdge].mFeature < 0)
        {
            continue;
        }
        const NavFeature& f = nav.Input().mFeatures[nav.Edges()[s.mEdge].mFeature];
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1 || (world.Switch(f.mSwitch) == 0) != f.mStartClosed)
        {
            continue;
        }
        // (of those on the side he comes from: one behind the gate can't be stepped on before it. Zulag 13's slam door
        // at 1600,1120 is opened by the plate at 1650 behind it, or by those of the floor under it at 1550 and 1750.)
        const s32 gx = (f.mX1 + f.mX2) / 2;
        const s32 fromX = nav.Nodes()[nav.Edges()[s.mEdge].mFrom].mX;
        const Entity* nearest = nullptr;
        for (const Entity& plate : world.mEntities)
        {
            // (and near it: a vault's lock is between two of them, a cell or two off its gates. Not from in the
            // gate's own cell, which has no side.)
            if (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mOp == 2 && plate.mSwitch == f.mSwitch && plate.mHalf == f.mHalf && std::abs(plate.mY2 - f.mY2) <= 30 &&
                (plate.CentreX() < gx) == (fromX < gx) && std::abs(fromX - gx) > 6 && std::abs(plate.CentreX() - gx) <= 4 * NavGraph::GridStep(f.mHalf) &&
                (!nearest || std::abs(plate.CentreX() - gx) < std::abs(nearest->CentreX() - gx)))
            {
                nearest = &plate;
            }
        }
        if (nearest)
        {
            a.mPre.push_back({Key::kPlate, static_cast<s32>(nearest->mId)});
        }
    }
}

// AE, saving them: Fleeches fried with a lever's electric wall that only flashes (Domain::WallFleeches): one action
// that lets them out, leads them back through the wall and pulls the lever as they come. It gives what it opens on
// the way: the gate beyond them, and the foot switch on the way over the top whose clocks open the gates on the
// Mudokons' side. Those Mudokons are rescued only once the Fleeches are dead.
void Domain::Builder::WallFries()
{
    if (!mNav.Input().mIsAe || !mSaves)
    {
        return;
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        WallFry fry;
        if (lever.mKind != EntityKind::eLever || !WallFleeches(mNav, mWorld, lever, &fry))
        {
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(fry.mStand)};
        std::vector<Goap::Fact> gives{regionFact(fry.mStand)};
        std::vector<Goap::Fact> dead;
        for (u32 id : fry.mFleeches)
        {
            pre.push_back({Key::Mud(id), 0});
            dead.push_back({Key::Mud(id), 2});
        }
        gives.insert(gives.end(), dead.begin(), dead.end());
        if (fry.mFarLever != 0)
        {
            gives.push_back({Key::Switch(fry.mFarSwitch), 1});
        }
        if (fry.mPlate > 1)
        {
            gives.push_back({Key::Switch(fry.mPlate), 1});
        }
        for (s32 sw : fry.mClocked)
        {
            gives.push_back({Key::Switch(sw), 1});
        }
        DomainStep step;
        step.mKind = StepKind::eWallFry;
        step.mEntity = lever.mId;
        add("Fry the Fleeches with Lever#" + std::to_string(lever.mId) + "'s electric wall", pre, gives, 800, step);
        for (Goap::Action& a : mD.mActions)
        {
            const DomainStep& s = mD.mSteps[a.mTag];
            if (s.mKind != StepKind::eRescue || std::find(fry.mMuds.begin(), fry.mMuds.end(), s.mEntity) == fry.mMuds.end())
            {
                continue;
            }
            for (const Goap::Fact& f : dead)
            {
                if (std::find(a.mPre.begin(), a.mPre.end(), f) == a.mPre.end())
                {
                    a.mPre.push_back(f);
                }
            }
        }
    }
}

// Fleeches on a floor a Paramite walks
void Domain::Builder::ParamiteFleeches()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<Goap::Fact>& eatenAll = mEatenAll;
    std::set<s32>& linesAll = mLinesAll;
    // Fleeches loose on a floor a Paramite walks, with no ring for it to pull: it is taken over and made to eat
    // them (the walkthrough of the second Mudomo vault: "Possess him, then go right to get the other Paramite.
    // Have him follow and attack all of the Fleeches, then bring him all the way back to the right"). Until then
    // nothing is done on those floors and no way is taken onto them.
    for (const ParamiteAt& live : world.mParamites)
    {
        const s32 at = live.mPossessed || live.Hidden() || live.mId == 0 ? -1 : nav.NodeAt(live.mX, live.mY, live.mHalf, 30);
        if (at < 0 || !ParamiteTour(nav, world, at).empty())
        {
            continue;
        }
        std::vector<Goap::Fact> eaten;
        std::vector<Goap::Fact> behind;
        std::vector<Goap::Fact> behindOpen;
        std::set<s32> lines;
        for (const Entity& f : world.mEntities)
        {
            if (f.mKind != EntityKind::eFleech || f.mGone || f.mInputs[1] != 0 || f.mHalf != live.mHalf || world.mFleechKilled.count(f.mId) != 0)
            {
                continue;
            }
            const s32 on = nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30);
            // (by the ways it walks and hops along its floors, not a hop onto a web: the Mudomo vault's path 12, the
            // Paramite of 637,1100 reached the Fleeches of 1500 only by the web at 625, so every way down onto their
            // floor waited for it to eat them, and from 487,1380, where it can't be taken over, there was no plan)
            if (on >= 0 && ParamiteRoute(nav, world, at, on, nullptr, nullptr, false))
            {
                eaten.push_back({Key::Mud(f.mId), 2});
                lines.insert(nav.Nodes()[on].mLine);
            }
            else if (on >= 0 && nav.Nodes()[on].mLine == nav.Nodes()[at].mLine)
            {
                // (along its floor behind gates that are shut now: eaten too with them open first. The second
                // Mudomo vault: "pulling both levers along the way", then the Paramite. Sent before the lever of
                // 106, it could not get to the four in the locks' rooms, and he was eaten there by them.)
                bool walled = WallBetween(nav, live.mX, f.CentreX(), live.mY, live.mHalf);
                std::vector<Goap::Fact> open;
                for (const NavFeature& g : nav.Input().mFeatures)
                {
                    const s32 gx = (g.mX1 + g.mX2) / 2;
                    if (g.mKind != FeatureKind::eBarrier || !g.mSolid || g.mHalf != live.mHalf || std::abs(g.mY2 - nav.Nodes()[at].mY) * (live.mHalf ? 2 : 1) > 30 || gx <= std::min(live.mX, f.CentreX()) || gx >= std::max(live.mX, f.CentreX()))
                    {
                        continue;
                    }
                    walled = walled || g.mSwitch <= 1;
                    const Goap::Fact o{Key::Switch(g.mSwitch), g.mStartClosed ? 1 : 0};
                    if (std::find(open.begin(), open.end(), o) == open.end())
                    {
                        open.push_back(o);
                    }
                }
                if (!walled && !open.empty())
                {
                    behind.push_back({Key::Mud(f.mId), 2});
                    for (const Goap::Fact& o : open)
                    {
                        if (std::find(behindOpen.begin(), behindOpen.end(), o) == behindOpen.end())
                        {
                            behindOpen.push_back(o);
                        }
                    }
                }
            }
        }
        if (eaten.empty())
        {
            continue;
        }
        // (with the gates open: all of them)
        std::vector<Goap::Fact> eatenOpen = eaten;
        eatenOpen.insert(eatenOpen.end(), behind.begin(), behind.end());
        for (const Goap::Fact& f : behind)
        {
            if (std::find(eatenAll.begin(), eatenAll.end(), f) == eatenAll.end())
            {
                eatenAll.push_back(f);
            }
        }
        for (const Goap::Fact& f : eaten)
        {
            if (std::find(eatenAll.begin(), eatenAll.end(), f) == eatenAll.end())
            {
                eatenAll.push_back(f);
            }
        }
        linesAll.insert(lines.begin(), lines.end());
        const s32 cam = nav.CameraOf(live.mX, live.mY - 5);
        bool watched = false;
        for (const Entity& o : world.mEntities)
        {
            watched = watched || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        std::set<s32> from;
        for (std::size_t n = 0; !watched && n < nav.Nodes().size(); n++)
        {
            const NavNode& spot = nav.Nodes()[n];
            // (from a place on its screen that is not on its floors, and that it is the nearest Paramite to)
            if (spot.mLow || spot.mHazard || nav.CameraOf(spot.mX, spot.mY - 5) != cam || lines.count(spot.mLine) != 0 || (spot.mHalf == live.mHalf && std::abs(spot.mY - live.mY) * (spot.mHalf ? 2 : 1) <= 45))
            {
                continue;
            }
            bool nearest = true;
            for (const ParamiteAt& other : world.mParamites)
            {
                const auto far = [&](const ParamiteAt& p)
                {
                    return (p.mX - spot.mX) * (p.mX - spot.mX) + (p.mY - spot.mY) * (p.mY - spot.mY);
                };
                nearest = nearest && (&other == &live || other.Hidden() || nav.CameraOf(other.mX, other.mY - 5) != cam || far(other) > far(live));
            }
            if (!nearest || !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            DomainStep clear;
            clear.mKind = StepKind::eParamiteClear;
            clear.mOther = live.mId;
            clear.mEdge = static_cast<s32>(n);
            add("Have Paramite#" + std::to_string(live.mId) + " eat the Fleeches of its floor from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), {regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}}, eaten, 900, clear);
            if (!behind.empty())
            {
                std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}};
                pre.insert(pre.end(), behindOpen.begin(), behindOpen.end());
                add("Have Paramite#" + std::to_string(live.mId) + " eat the Fleeches of its floor from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY) + " with its gates open", pre, eatenOpen, 900, clear);
            }
        }
    }
    // What is done on those floors, and the ways onto them, wait for that
    if (!eatenAll.empty())
    {
        // (AE, saving them all: a way onto them is taken unseen as well, dearly: the Mudomo vault's path 12 back from path
        // 15, down from 487,1380 onto the Fleeches of 1500 with the Paramite of 637 able to walk to them by then, and none
        // to be taken over from there; the lock of 1380 by it gives the power, "a crowd after him" the first time down)
        std::vector<Goap::Action> unseenWays;
        for (Goap::Action& a : d.mActions)
        {
            const DomainStep& s = d.mSteps[a.mTag];
            s32 where = -1;
            if (s.mKind == StepKind::eUse)
            {
                const Entity* e = world.Find(s.mEntity);
                where = e ? UseNode(nav, *e, nullptr) : -1;
            }
            else if (s.mKind == StepKind::eCross && s.mEdge >= 0 && linesAll.count(nav.Nodes()[nav.Edges()[s.mEdge].mFrom].mLine) == 0)
            {
                where = nav.Edges()[s.mEdge].mTo;
            }
            if (where >= 0 && linesAll.count(nav.Nodes()[where].mLine) != 0)
            {
                if (mSaves && nav.Input().mIsAe && s.mKind == StepKind::eCross && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 0}) == a.mPre.end())
                {
                    Goap::Action unseen = a;
                    if (std::find(unseen.mPre.begin(), unseen.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) == unseen.mPre.end())
                    {
                        unseen.mPre.push_back({Key::kInvisNow, 1});
                    }
                    unseen.mCost += 1000;
                    unseenWays.push_back(unseen);
                }
                a.mPre.insert(a.mPre.end(), eatenAll.begin(), eatenAll.end());
            }
        }
        d.mActions.insert(d.mActions.end(), unseenWays.begin(), unseenWays.end());
    }
}

// AE, with Mudokons to save: the car is stopped short of blind Mudokons on its floor, and he gets out there (RideCarTask).
// A Slig that walks among them, and that a Slig taken over behind can shoot (SligBursts), is dead before the car is driven
// to that floor. (The Mines' path 10: the car comes down the wall at 1412 onto the screen of the four blind Mudokons, by
// the Slig of 1287, and it shot him the moment he was out, 160 times over.)
void Domain::Builder::CarStopSligs()
{
    if (!mSaves || !mNav.Input().mIsAe || mShotFromBehind.empty())
    {
        return;
    }
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (Goap::Action& action : d.mActions)
    {
        const DomainStep& step = d.mSteps[action.mTag];
        // (and the Slig that is to shoot it, asleep: taken over before a lever on its floor and screen is pulled. The
        // lever's pull and the walk by it wake it, and woken next to him it is run from, off where it can be taken over
        // from. The Mines' path 10: Lever#19001 at 860,600 by the Slig asleep at 938, fled up the well at 1261.)
        const Entity* lever = step.mKind == StepKind::eUse ? world.Find(step.mEntity) : nullptr;
        for (const u32 id : lever ? mShootsFromBehind : std::set<u32>{})
        {
            const Entity* slig = world.Find(id);
            const Goap::Fact gone{Key::Mud(id), 2};
            if (slig && slig->mState == 1 && slig->mHalf == lever->mHalf && std::abs(slig->mY2 - lever->mY2) <= 30 &&
                nav.CameraOf(slig->CentreX(), slig->mY2 - 5) == nav.CameraOf(lever->CentreX(), lever->mY2 - 5) && !d.mStart.Has(gone) &&
                std::find(action.mPre.begin(), action.mPre.end(), gone) == action.mPre.end())
            {
                action.mPre.push_back(gone);
            }
        }
        if (step.mKind != StepKind::eRide || step.mEdge < 0)
        {
            continue;
        }
        const NavNode& dest = nav.Nodes()[step.mEdge];
        for (const NavLine& line : nav.Input().mLines)
        {
            const s32 lx1 = std::min(line.mX1, line.mX2);
            const s32 lx2 = std::max(line.mX1, line.mX2);
            const s32 floorY = line.mY1 + (dest.mHalf ? 10 : 20);
            if (line.mType != kMineCarFloor || dest.mX < lx1 || dest.mX > lx2 || std::abs(dest.mY - floorY) > 12)
            {
                continue;
            }
            for (const u32 id : mShotFromBehind)
            {
                const Entity* slig = world.Find(id);
                const Goap::Fact dead{Key::Mud(id), 2};
                if (!slig || slig->mHalf != dest.mHalf || d.mStart.Has(dead) || std::find(action.mPre.begin(), action.mPre.end(), dead) != action.mPre.end())
                {
                    continue;
                }
                const s32 tx = slig->mLive ? slig->mLiveX : slig->CentreX();
                const s32 ty = slig->mLive ? slig->mLiveY : slig->mY2;
                const s32 tcam = nav.CameraOf(tx, ty - 5);
                if (tx < lx1 || tx > lx2 || std::abs(ty - floorY) > 30)
                {
                    continue;
                }
                bool blind = false;
                for (const Entity& mud : world.mEntities)
                {
                    blind = blind || (mud.mKind == EntityKind::eMudokon && mud.mBlind && !mud.mGone && mud.mHalf == dest.mHalf && std::abs(mud.mY2 - floorY) <= 30 &&
                                      nav.CameraOf(mud.CentreX(), mud.mY2 - 5) == tcam && !d.mStart.Has({Key::Mud(mud.mId), 1}) && !d.mStart.Has({Key::Mud(mud.mId), 2}));
                }
                if (blind)
                {
                    action.mPre.push_back(dead);
                }
            }
        }
    }
}

// Scrabs got out of the way without a Scrab's death
// AE, with Mudokons to save: wheels that only count turned together, whose team is blind Mudokons that walk to them from
// the floor of their portal: each led down there first and left there (Key::LedDown, RescueTask::LeadDownOnly), not chanted
// through, then the work together, and their rescues after. The Mines' path 4, Secret 7: the four wheels of 174..177 at
// 3137..3287 (a multi switch that wants them all on within 60 frames, MultiSwitchController) that bring the lift of 179
// down to the four Mudokons over them, and Secret 6's three blind ones on the trap doors at 580, their portal at 3437,980:
// "Get them on the bottom level, but DO NOT CHANT TO FREE THEM yet ... Walk the three blind Mudokons from the previous
// secret left past the bird portal ... Go to the top wheel and all "Work" together to bring the lift down".
void Domain::Builder::BlindWheelCrews()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe)
    {
        return;
    }
    // (the cell of the portal's floor each blind one's rescue leads it to, and that rescue)
    std::map<u32, s32> ledDown;
    std::map<u32, std::size_t> rescueOf;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        const DomainStep& st = d.mSteps[d.mActions[i].mTag];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        const Entity* portal = mud ? world.Find(st.mOther) : nullptr;
        const s32 node = portal ? UseNode(nav, *portal, nullptr) : -1;
        if (!mud || !mud->mBlind || mud->mGone || node < 0 || ledDown.count(mud->mId) != 0)
        {
            continue;
        }
        ledDown[mud->mId] = node;
        rescueOf[mud->mId] = i;
        // (one there already, on the portal's floor where RescueTask's lead ends (LeadBlind, its way there empty): led
        // down. Without it, its "Lead ... down" was planned again each time it was done, on the same frame for ever.)
        std::vector<s32> way;
        const s32 mudNode = UseNode(nav, *mud, nullptr);
        if (mudNode >= 0 && BlindWay(nav, world, mudNode, *portal, true, way) && way.empty())
        {
            d.mStart.Set(Key::LedDown(mud->mId), 1);
        }
    }
    std::set<u32> leads;
    for (const Entity& logic : ledDown.empty() ? NoneOf<Entity>() : world.mEntities)
    {
        if (logic.mKind != EntityKind::eSwitchLogic || logic.mHoldOnly || world.Switch(logic.mSwitch) == (logic.mOp == 1 ? 0 : 1))
        {
            continue;
        }
        bool planned = false;
        for (const Goap::Action& a : d.mActions)
        {
            planned = planned || (d.mSteps[a.mTag].mKind == StepKind::eTogether && d.mSteps[a.mTag].mEntity == logic.mId);
        }
        Team team;
        std::vector<Goap::Fact> pre;
        if (planned || !Domain::PlanTogether(nav, world, logic, team, pre, &ledDown))
        {
            continue;
        }
        std::vector<u32> led;
        for (const Goap::Fact& f : pre)
        {
            if (f.mKey > Key::LedDown(0) && f.mKey < Key::LedDown(0) + 1000000 && f.mValue == 1)
            {
                led.push_back(f.mKey - Key::LedDown(0));
            }
        }
        const Entity* wheel = world.Find(team.mAbeWheel);
        const s32 wheelNode = wheel ? UseNode(nav, *wheel, nullptr) : -1;
        if (led.empty() || wheelNode < 0 || d.mRegions[wheelNode] < 0)
        {
            continue;
        }
        pre.insert(pre.begin(), regionFact(wheelNode));
        DomainStep step;
        step.mKind = StepKind::eTogether;
        step.mEntity = logic.mId;
        const std::string name = std::string(EntityKindName(logic.mKind)) + "#" + std::to_string(logic.mId);
        add("Work together " + name + " sw" + std::to_string(logic.mSwitch) + ", " + std::to_string(led.size()) + " of them led down to it", pre,
            {{Key::Switch(logic.mSwitch), logic.mOp == 1 ? 0 : 1}}, 600 + 200 * static_cast<s32>(led.size()), step);
        for (const u32 id : led)
        {
            if (!leads.insert(id).second)
            {
                continue;
            }
            const Goap::Action rescue = d.mActions[rescueOf[id]];
            const DomainStep rescueStep = d.mSteps[rescue.mTag];
            std::vector<Goap::Fact> leadPre = rescue.mPre;
            leadPre.push_back({Key::LedDown(id), 0});
            DomainStep down;
            down.mKind = StepKind::eLeadOff;
            down.mEntity = id;
            down.mOther = rescueStep.mOther;
            // (no drill: down to the portal's floor)
            down.mEdge = 0;
            add("Lead Mudokon#" + std::to_string(id) + " down to the floor of BirdPortal#" + std::to_string(rescueStep.mOther), leadPre, {{Key::LedDown(id), 1}}, rescue.mCost, down);
        }
    }
}

void Domain::Builder::DrillsOverMudokons()
{
    // A lever that starts a drill over a blind Mudokon: with Mudokons to save, it is led out from under it first
    // (the Mines' path 4: Lever#11000 at 637,1500 starts the drill over the ledge of the two blind ones at 512 and
    // 637,1400. The walkthrough: "have the 2 blind Mudokons 'Follow me' right until they drop down to your level.
    // Be sure to have them 'Wait' once they're both down. ... Go left again and pull the lever".)
    if (!mSaves)
    {
        return;
    }
    const World& world = mWorld;
    Domain& d = mD;
    std::set<u32> led;
    const std::size_t count = d.mActions.size();
    for (std::size_t i = 0; i < count; i++)
    {
        const DomainStep step = d.mSteps[d.mActions[i].mTag];
        const Entity* lever = step.mKind == StepKind::eUse ? world.Find(step.mEntity) : nullptr;
        if (!lever || lever->mSwitch <= 1)
        {
            continue;
        }
        for (const Entity& drill : world.mEntities)
        {
            if (drill.mKind != EntityKind::eDrill || drill.mSwitch != lever->mSwitch || world.SweepRuns(drill))
            {
                continue;
            }
            for (const Entity& mud : world.mEntities)
            {
                const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
                const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
                if (mud.mKind != EntityKind::eMudokon || mud.mGone || !mud.mBlind || !Domain::UnderDrill(drill, mud, x, y))
                {
                    continue;
                }
                // (by the way to the portal its rescue would take)
                u32 portal = 0;
                for (const Goap::Action& a : d.mActions)
                {
                    const DomainStep& rescue = d.mSteps[a.mTag];
                    portal = portal ? portal : (rescue.mKind == StepKind::eRescue && rescue.mEntity == mud.mId ? rescue.mOther : 0);
                }
                const s32 node = UseNode(mNav, mud, nullptr);
                if (!portal || node < 0)
                {
                    continue;
                }
                d.mActions[i].mPre.push_back({Key::OffDrill(mud.mId), 1});
                if (led.insert(mud.mId).second)
                {
                    DomainStep off;
                    off.mKind = StepKind::eLeadOff;
                    off.mEntity = mud.mId;
                    off.mOther = portal;
                    off.mEdge = static_cast<s32>(drill.mId);
                    add("Lead Mudokon#" + std::to_string(mud.mId) + " from under Drill#" + std::to_string(drill.mId), {regionFact(node), {Key::Mud(mud.mId), 0}, {Key::OffDrill(mud.mId), 0}}, {{Key::OffDrill(mud.mId), 1}}, 400, off);
                }
            }
        }
    }
}

// A cell in a shut gate itself (the gate's middle): got to from neither side. The Mudanchee vault's path 2: the cell at
// 287 in the gate at 275..300 was taken for one the Scrab shut in right of it got to, and the stretch left of the gate
// never clear; the shutting was planned again and again, x/w7b/b8.
static bool InShutGate(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == n.mHalf && std::abs(f.mY2 - n.mY) * (n.mHalf ? 2 : 1) <= 30 && (f.mX1 + f.mX2) / 2 == n.mX &&
            world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0))
        {
            return true;
        }
    }
    return false;
}

void Domain::Builder::Scrabs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // Scrabs got out of the way without a Scrab's death: lured off the end of their floor (the Mudanchee vault's
    // path 5: "hang again until the Scrab runs over to you, pull back up as he falls over the edge"), and shut in
    // behind a gate by its lever ("pull the lever when the Scrab moves to the right to trap him by the door").
    // What either makes safe is a stretch of floor (ScrabZone); whatever has to be done from a cell a Scrab can
    // get at him on now wants its stretch clear first, where there is a way to clear it.
    {
        std::vector<LooseScrab> loose = LooseScrabs(world);
        // (AO: those that wait before they strike are lured off too: the Scrabanian Temple's path 7, "when the Scrab
        // chases you run to the right ledge and jump up", the one on the lever's ledge, 45 frames' wait)
        for (const LooseScrab& waits : nav.Input().mIsAe ? std::vector<LooseScrab>() : LooseScrabs(world, true))
        {
            loose.push_back(waits);
        }
        const auto reached = [&](s32 node)
        {
            const NavNode& n = nav.Nodes()[node];
            return ScrabReaches(nav, world, n.mX, n.mY, n.mHalf);
        };
        // (and for what wants its stretch clear, AO: the ones that wait before they strike too, still)
        const auto reachedAny = [&](s32 node)
        {
            const NavNode& n = nav.Nodes()[node];
            return ScrabReaches(nav, world, n.mX, n.mY, n.mHalf, true, nullptr, nullptr, nullptr, !nav.Input().mIsAe);
        };
        const auto scrabsIn = [&](s32 zone)
        {
            s32 count = 0;
            for (const LooseScrab& scrab : loose)
            {
                const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
                count += at >= 0 && ScrabZone(nav, at) == zone ? 1 : 0;
            }
            return count;
        };
        std::set<s32> clearable;
        std::set<s32> bellsClearable;
        std::set<s32> landings;
        std::set<s32> tops;
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mKind != EdgeKind::eHoistUp || !tops.insert(e.mTo).second)
            {
                continue;
            }
            const s32 landing = LureLanding(nav, e.mTo);
            const s32 zone = ScrabZone(nav, e.mTo);
            if (landing < 0 || scrabsIn(zone) == 0 || reached(e.mFrom))
            {
                continue;
            }
            const NavNode& t = nav.Nodes()[e.mTo];
            DomainStep step;
            step.mKind = StepKind::eScrabLure;
            step.mEdge = e.mTo;
            add("Lure the Scrabs off the ledge at " + std::to_string(t.mX) + "," + std::to_string(t.mY), {regionFact(e.mFrom)}, {{Key::ScrabClear(zone), 1}, regionFact(e.mTo)}, 400, step);
            clearable.insert(zone);
            landings.insert(ScrabZone(nav, landing));
        }
        for (std::size_t fi = 0; fi < nav.Input().mFeatures.size(); fi++)
        {
            const NavFeature& f = nav.Input().mFeatures[fi];
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1)
            {
                continue;
            }
            const s32 step2 = NavGraph::GridStep(f.mHalf);
            const s32 nl = nav.NodeAt(f.mX1 - step2 / 2, f.mY2, f.mHalf, 30);
            const s32 nr = nav.NodeAt(f.mX2 + step2 / 2, f.mY2, f.mHalf, 30);
            if (nl < 0 || nr < 0)
            {
                continue;
            }
            const s32 zl = ScrabZone(nav, nl);
            const s32 zr = ScrabZone(nav, nr);
            // (AE, saving them: and one on a floor walked onto from the gate's, a lift's platform or the floor past it.
            // The Mudanchee vault's path 2, Secret 15: Scrab #6006 on the lift or left of it as he came in by the portal
            // was in neither stretch, no plan until it walked back right, 60 to 200 frames of the 888 the drills over the
            // Mudokons leave, and one of them cut down: nec/sa15s1, nec/pen2)
            s32 nearGate = 0;
            if (nav.Input().mIsAe && nav.Input().mSaves && scrabsIn(zl) + scrabsIn(zr) == 0)
            {
                std::set<s32> walked{nl};
                std::vector<s32> todo{nl};
                while (!todo.empty())
                {
                    const s32 n = todo.back();
                    todo.pop_back();
                    for (const NavEdge& e : nav.Edges())
                    {
                        if (e.mKind == EdgeKind::eWalk && e.mFrom == n && walked.insert(e.mTo).second)
                        {
                            todo.push_back(e.mTo);
                        }
                    }
                }
                for (const LooseScrab& scrab : loose)
                {
                    const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
                    nearGate += at >= 0 && walked.count(at) ? 1 : 0;
                }
            }
            if (zl == zr || (scrabsIn(zl) + scrabsIn(zr) + nearGate == 0 && !landings.count(zl) && !landings.count(zr)))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mSwitch != f.mSwitch || lever.mOp != 2)
                {
                    continue;
                }
                const s32 at = UseNode(nav, lever, nullptr);
                if (at < 0 || ScrabZone(nav, at) == zl || ScrabZone(nav, at) == zr)
                {
                    continue;
                }
                for (s32 side = 0; side < 2; side++)
                {
                    // side 1: the Scrabs left of the gate, the stretch right of it clear
                    DomainStep step;
                    step.mKind = StepKind::eScrabPen;
                    step.mEntity = lever.mId;
                    step.mOther = static_cast<u32>(fi);
                    step.mEdge = side;
                    add("Shut the Scrabs in " + std::string(side ? "left" : "right") + " of the gate at " + std::to_string((f.mX1 + f.mX2) / 2) + "," + std::to_string(f.mY2) + " with Lever#" + std::to_string(lever.mId),
                        {regionFact(at)}, {{Key::ScrabClear(side ? zr : zl), 1}, {Key::ScrabClear(side ? zl : zr), 0}, {Key::Switch(f.mSwitch), f.mStartClosed ? 0 : 1}}, 600, step);
                    clearable.insert(side ? zr : zl);
                }
            }
        }
        // AO: a Scrab on a lift's platform, sent away on it by a lever that sets the lift's mover going (and back empty
        // with it again: LiftMover.cpp takes the lift back when its switch goes off). The Scrabanian Temple's door 8:
        // "Pull the lever in this little alcove to lower the elevator (and the Scrab) down below ... pull the lever to
        // raise the elevator back up. If the Scrab is still on it then lower it and try again".
        for (const AoScrabLift& l : AoScrabLifts(nav, world))
        {
            DomainStep step;
            step.mKind = StepKind::eScrabLift;
            step.mEntity = l.mLever;
            step.mEdge = l.mCell;
            // (1: one waited for to step on it, ScrabLiftTask's lure)
            step.mOther = l.mStop >= 0 ? 1 : 0;
            std::vector<Goap::Fact> pre{regionFact(l.mUse)};
            if (l.mStop >= 0)
            {
                const NavFeature& stop = nav.Input().mFeatures[l.mStop];
                // (with the lever off, its mover lets the lift down to the stop, and pulled on it takes the Scrab up with
                // it. Not brought down by riding it: the mover takes it back up as he steps off. The Scrabanian Temple's
                // door 6, lever 184 left on from opening the well of 185.)
                const Entity* lever = world.Find(l.mLever);
                if (lever && !world.LiftAtStop(stop.mX1, stop.mX2, nav.Nodes()[l.mCell].mY, stop.mA != 0))
                {
                    pre.push_back(world.Switch(lever->mSwitch) != 0 ? Goap::Fact{Key::Switch(lever->mSwitch), 0} : Goap::Fact{Key::LiftAt(l.mStop), 1});
                }
            }
            std::vector<Goap::Fact> gives{{Key::ScrabClear(l.mZone), 1}};
            for (const s32 z : l.mZones)
            {
                if (z != l.mZone && z >= 0)
                {
                    gives.push_back({Key::ScrabClear(z), 1});
                    bellsClearable.insert(z);
                    mBellsClearable.insert(z);
                }
            }
            add("Send the Scrab on the lift at " + std::to_string(nav.Nodes()[l.mCell].mX) + "," + std::to_string(nav.Nodes()[l.mCell].mY) + " away with Lever#" + std::to_string(l.mLever), pre, gives, 500, step);
            clearable.insert(l.mZone);
            if (l.mStop >= 0)
            {
                mBellsClearable.insert(l.mZone);
            }
        }
        // As things stand: a stretch is clear when a Scrab can get at none of its cells
        // (the stretches a Scrab sent away on a lift walks are only wanted clear for the bells rung on them: crossed
        // onto, they are the way to the lever it is sent away with)
        std::set<s32> stand = clearable;
        stand.insert(bellsClearable.begin(), bellsClearable.end());
        for (s32 zone : stand)
        {
            bool clear = true;
            for (std::size_t i = 0; i < nav.Nodes().size() && clear; i++)
            {
                clear = ScrabZone(nav, static_cast<s32>(i)) != zone || !reachedAny(static_cast<s32>(i)) || (mSaves && nav.Input().mIsAe && InShutGate(nav, world, static_cast<s32>(i)));
            }
            d.mStart.Set(Key::ScrabClear(zone), clear ? 1 : 0);
        }
        // What is done from a cell: there with no Scrab that can get at him
        for (std::size_t i = 0; i < d.mActions.size() && !clearable.empty(); i++)
        {
            const DomainStep& st = d.mSteps[d.mActions[i].mTag];
            s32 node = -1;
            switch (st.mKind)
            {
                case StepKind::eCross:
                    node = nav.Edges()[st.mEdge].mFrom;
                    // (AO: onto it from where none can get at him, OntoAoScrabFloor: where it leads)
                    if (!nav.Input().mIsAe && !reached(node))
                    {
                        node = nav.Edges()[st.mEdge].mTo;
                    }
                    break;
                case StepKind::eUse:
                case StepKind::eScrabPen:
                {
                    const Entity* entity = world.Find(st.mEntity);
                    node = entity ? UseNode(nav, *entity, nullptr) : -1;
                    break;
                }
                case StepKind::eExit:
                    node = nav.Exits()[st.mEdge].mNode;
                    break;
                // (and the bells rung from a cell: the Scrabanian Temple's door 6, rung under the Scrab, which was led off
                // its floor but not sent away, and was on him)
                case StepKind::eBells:
                    node = st.mEdge;
                    break;
                default:
                    break;
            }
            // (the bells whatever the Scrab is doing now: one led off and back again is on him as he chants)
            if (node >= 0 && (reachedAny(node) || st.mKind == StepKind::eBells) && (clearable.count(ScrabZone(nav, node)) || (st.mKind == StepKind::eBells && bellsClearable.count(ScrabZone(nav, node)))))
            {
                d.mActions[i].mPre.push_back({Key::ScrabClear(ScrabZone(nav, node)), 1});
            }
        }
    }
}


// Everything that can be made true from the start, never mind the order or what it undoes
struct Reach final
{
    std::vector<bool> mReached;
    std::set<s32> mRegions;
    std::set<std::pair<u32, s32>> mFacts;
    const Goap::State* mStart = nullptr;

    bool Holds(const Goap::Fact& f) const
    {
        if (f.mKey == Key::kRegion)
        {
            return mRegions.count(f.mValue) != 0;
        }
        return mFacts.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && mStart->Get(f.mKey) == 0);
    }
};

static Reach MakeReach(const Domain& d)
{
    Reach r;
    r.mStart = &d.mStart;
    r.mReached.assign(d.mActions.size(), false);
    r.mRegions.insert(d.mStart.Get(Key::kRegion));
    for (const Goap::Fact& f : d.mStart.Facts())
    {
        r.mFacts.insert({f.mKey, f.mValue});
    }
    bool grew = true;
    while (grew)
    {
        grew = false;
        for (std::size_t i = 0; i < d.mActions.size(); i++)
        {
            if (r.mReached[i])
            {
                continue;
            }
            bool ok = true;
            for (const Goap::Fact& p : d.mActions[i].mPre)
            {
                ok = ok && r.Holds(p);
            }
            if (d.mActions[i].mSpend.mKey)
            {
                bool some = false;
                for (const auto& f : r.mFacts)
                {
                    some = some || (f.first == d.mActions[i].mSpend.mKey && f.second > 0);
                }
                ok = ok && some;
            }
            if (!ok)
            {
                continue;
            }
            r.mReached[i] = true;
            grew = true;
            for (const Goap::Fact& e : d.mActions[i].mEffects)
            {
                if (e.mKey == Key::kRegion)
                {
                    r.mRegions.insert(e.mValue);
                }
                else
                {
                    r.mFacts.insert({e.mKey, e.mValue});
                }
            }
        }
    }
    return r;
}

std::vector<s32> Domain::ReachableRegions() const
{
    const Reach r = MakeReach(*this);
    return std::vector<s32>(r.mRegions.begin(), r.mRegions.end());
}

std::vector<Goap::Fact> Domain::Reachable() const
{
    const Reach r = MakeReach(*this);
    // Only what some action is waiting for: a switch nothing needs is best left alone (it may well set off a trap)
    std::vector<Goap::Fact> out;
    for (const auto& f : r.mFacts)
    {
        if (mStart.Get(f.first) == f.second)
        {
            continue;
        }
        bool wanted = false;
        for (const Goap::Action& a : mActions)
        {
            // (not by the action that only undoes it: a lever's other way)
            bool undoes = false;
            for (const Goap::Fact& e : a.mEffects)
            {
                undoes = undoes || e.mKey == f.first;
            }
            for (const Goap::Fact& p : a.mPre)
            {
                wanted = wanted || (!undoes && p.mKey == f.first && p.mValue == f.second);
            }
        }
        if (wanted)
        {
            out.push_back({f.first, f.second});
        }
    }
    return out;
}

std::string Domain::Frontier() const
{
    const Reach r = MakeReach(*this);
    s32 cells = 0;
    for (s32 region : mRegions)
    {
        cells += r.mRegions.count(region + 1) ? 1 : 0;
    }
    std::string out = "in reach: " + std::to_string(r.mRegions.size()) + " regions, " + std::to_string(cells) + " of " + std::to_string(mRegions.size()) + " cells.";
    // What stands at the edge of that
    s32 listed = 0;
    for (std::size_t i = 0; i < mActions.size() && listed < 8; i++)
    {
        if (r.mReached[i] || mActions[i].mPre.empty() || !r.Holds(mActions[i].mPre[0]))
        {
            continue;
        }
        for (const Goap::Fact& p : mActions[i].mPre)
        {
            if (!r.Holds(p))
            {
                out += " Blocked: " + mActions[i].mName + " needs " + (p.mKey >= 1000000 ? "Mudokon#" + std::to_string(p.mKey - 1000000) : p.mKey >= 1000 ? "switch " + std::to_string(p.mKey - 1000) : "fact " + std::to_string(p.mKey)) + "=" + std::to_string(p.mValue) + ".";
                listed++;
            }
        }
    }
    return out;
}

SideTrip Domain::WeighSideTrip(const NavGraph& nav, const World& world, s32 entryNode, const std::function<bool(const NavFeature&)>& leadsOn)
{
    SideTrip trip;
    // Everything that can be got to, shut doors and all: what opens them isn't looked into from here
    const std::vector<s32> costs = nav.CostsFrom(entryNode, [](const NavEdge& e)
                                                 { return e.mCost; });
    const auto inReach = [&costs](s32 node)
    {
        return node >= 0 && costs[node] >= 0;
    };
    bool portal[2] = {false, false};
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eBirdPortal && e.mRescuePortal && inReach(UseNode(nav, e, nullptr)))
        {
            portal[e.mHalf ? 1 : 0] = true;
        }
    }
    for (const Entity& e : world.mEntities)
    {
        // (nor a sick one he can't cure yet)
        if (e.mKind != EntityKind::eMudokon || e.mGone || SickForNow(nav, world, e))
        {
            continue;
        }
        trip.mThere++;
        const s32 node = UseNode(nav, e, nullptr);
        if (inReach(node))
        {
            trip.mMudokons++;
            trip.mRescuable += portal[e.mHalf ? 1 : 0] ? 1 : 0;
        }
        else if (nav.Input().mIsAe && node >= 0)
        {
            // AE: one on a floor he can't get to, that walks (or drops) to a portal, with a cell he can get to on its
            // screen and on the portal's: talked to and chanted for from there (Domain::PlanFromBelow, the chant in
            // MudokonThing). The Mines' path 7, all twelve of them.
            const auto seen = [&](s32 x, s32 y)
            {
                for (std::size_t i = 0; i < nav.Nodes().size(); i++)
                {
                    if (inReach(static_cast<s32>(i)) && nav.CameraOf(nav.Nodes()[i].mX, nav.Nodes()[i].mY - 5) == nav.CameraOf(x, y - 5))
                    {
                        return true;
                    }
                }
                return false;
            };
            bool saved = false;
            for (const Entity& p : seen(e.CentreX(), e.mY2) ? world.mEntities : NoneOf<Entity>())
            {
                std::vector<s32> way;
                const s32 pnode = p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && p.mHalf == e.mHalf && !saved ? UseNode(nav, p, nullptr) : -1;
                saved = saved || (pnode >= 0 && seen(p.CentreX(), p.mY2) && nav.FindPath(node, pnode, [](const NavEdge& edge)
                                                                              { return edge.mKind == EdgeKind::eWalk || edge.mKind == EdgeKind::eFall ? edge.mCost : -1; }, way));
            }
            trip.mRescuable += saved ? 1 : 0;
        }
    }
    for (const NavExit& x : nav.Exits())
    {
        if ((x.mNode < 0 || inReach(x.mNode)) && (!leadsOn || leadsOn(nav.Input().mFeatures[x.mFeature])))
        {
            trip.mWayBack = true;
        }
    }
    return trip;
}

std::string Domain::Text() const
{
    std::string out = "start";
    for (const Goap::Fact& f : mStart.Facts())
    {
        out += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
    }
    out += "\n";
    for (const Goap::Action& a : mActions)
    {
        out += a.mName + " cost " + std::to_string(a.mCost) + " needs";
        for (const Goap::Fact& f : a.mPre)
        {
            out += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        out += " gives";
        for (const Goap::Fact& f : a.mEffects)
        {
            out += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        out += "\n";
    }
    return out;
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

bool Domain::BoneThrow(const NavGraph& nav, s32 node, s32 x1, s32 x2, s32 floorY, u32& aim, s32& frames, s32* downX, const std::function<bool(s32 downX)>& wanted, bool otherScreen, const World* world)
{
    static const ThrowSpot::Kind kKinds[] = {ThrowSpot::eDown, ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob};
    const NavNode& from = nav.Nodes()[node];
    // (down on the screen he throws from: a Slog goes for a bone on the screen shown, and a stretch may be
    // screens long. FeeCo's path 4: 26 to 1449.)
    const s32 cam = nav.CameraOf(from.mX, floorY - 5);
    bool found = false;
    for (s32 side = 0; side < 2; side++)
    {
        // (not with an electric wall within his arm's reach the way he throws: the arm goes out some 45 past
        // him, and the wall kills what is within 4 of its beam. FeeCo's path 9, from the cell by the wall.)
        bool wall = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            wall = wall || (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == from.mHalf && std::abs(f.mY2 - from.mY) <= 60 && (side == 1 ? f.mX1 < from.mX && f.mX1 > from.mX - 62 : f.mX1 > from.mX && f.mX1 < from.mX + 62));
        }
        if (wall)
        {
            continue;
        }
        for (const ThrowSpot::Kind kind : kKinds)
        {
            // (a bone flies as a rock does)
            const ThrowArc::Flight flight = ThrowArc::Throw(nav, from.mX, from.mY, from.mHalf, side == 1, kind);
            s32 at = -1;
            for (std::size_t k = 1; k < flight.mPoints.size() && at < 0; k++)
            {
                if (flight.mPoints[k].mY >= floorY - 4 && flight.mPoints[k - 1].mY < floorY - 4)
                {
                    at = static_cast<s32>(k);
                }
            }
            if (at < 0 || (found && at >= frames))
            {
                continue;
            }
            // (not one that comes down on another floor first: a bone rolls where a rock skips. Off the wall by
            // the door of FeeCo's path 9 it lay on the ledge and rolled along it for 50 frames. Off a wall in
            // the air is no matter.)
            bool touched = false;
            for (s32 k = 2; k < at && !touched; k++)
            {
                touched = flight.mPoints[k - 1].mY > flight.mPoints[k - 2].mY && flight.mPoints[k].mY < flight.mPoints[k - 1].mY;
            }
            if (touched)
            {
                continue;
            }
            const ThrowArc::Point& end = flight.mPoints[at];
            const bool goesLeft = flight.mPoints[at - 1].mX > end.mX;
            // (and it rolls on the way it flew, a few cells: off the screen it is no bone to them. Terminal 4's cage:
            // down at 315 and at rest at 407, a screen's edge at 375, and the Slogs had him at the lever.)
            // (from over the floor it has a few cells of roll in it; thrown along the floor he stands on it rolls
            // half a screen. Into a wall is no matter: it comes back off it.)
            // (one thrown down skips on a long way past where it first comes down: Zulag 5, from 1037,360 down
            // at 876, then 768, and it lay at 738)
            const s32 roll = std::abs(from.mY - floorY) <= 10 ? 220 : kind == ThrowSpot::eDown ? 140 : 100;
            const s32 rest = end.mX + (goesLeft ? -roll : roll);
            const s32 camW = std::max(1, nav.Input().mCamW);
            // (past the stretch's end that way: a wall there stops it, a screen's edge does not)
            bool off = goesLeft ? rest < x1 && x1 % camW == 0 : rest > x2 && x2 % camW == camW - 1;
            // (nor a slam door at that end that is open: it rolls on out through it. Zulag 5's Slog pen, the gate at
            // 762: thrown down from 1037 it came down at 768 and lay at 738, and the Slog was shut out by lever 140.)
            if (world && !off && (goesLeft ? rest < x1 : rest > x2))
            {
                const s32 edge = goesLeft ? x1 : x2;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    if (f.mKind == FeatureKind::eBarrier && f.mSwitch > 1 && f.mHalf == from.mHalf && std::abs((f.mX1 + f.mX2) / 2 - edge) <= 30 && f.mY1 <= floorY + 4 && f.mY2 >= floorY - 40 &&
                        FloorOpen(nav.Input(), *world, std::min(rest, edge) , std::max(rest, edge), floorY + 4, from.mHalf))
                    {
                        off = true;
                    }
                }
            }
            // (nor one that comes down or rolls to the far side of an open gate across the stretch, away from most of
            // it: the Slogs go out through it after the bone. Zulag 7's third pen, the gate at 1300 of 1225..1449:
            // thrown from over 1412 it came down at 1255 and lay at 1173, and the Slog had him at the ring.)
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (!world || off)
                {
                    break;
                }
                const s32 gx = (f.mX1 + f.mX2) / 2;
                if (f.mKind != FeatureKind::eBarrier || f.mBeam || !f.mSolid || f.mSwitch <= 1 || f.mHalf != from.mHalf || gx < x1 - 30 || gx > x2 + 30 || f.mY1 > floorY + 4 || f.mY2 < floorY - 40)
                {
                    continue;
                }
                const s32 inner = x2 - gx > gx - x1 ? 1 : -1;
                const s32 lo = std::min({end.mX, rest, gx}) - 1;
                const s32 hi = std::max({end.mX, rest, gx}) + 1;
                if (((end.mX - gx) * inner < 25 || (rest - gx) * inner < 0) && FloorOpen(nav.Input(), *world, lo, hi, floorY + 4, from.mHalf))
                {
                    off = true;
                }
            }
            if (end.mX < x1 + 15 || end.mX > x2 - 15 || (!otherScreen && nav.CameraOf(end.mX, floorY - 5) != cam) || off || (wanted && !wanted(end.mX)))
            {
                continue;
            }
            found = true;
            aim = static_cast<u32>(kind * 2 + side);
            frames = at;
            if (downX)
            {
                *downX = end.mX;
            }
        }
    }
    return found;
}

s32 Domain::FlierSpot(const NavGraph& nav, const World& world, const Entity& spawner, const std::vector<u8>& reach, bool ownOnly)
{
    const s32 cam = nav.CameraOf(spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2);
    // Where he isn't seen, if there is such a cell; else the cell furthest from the track it flies along (the
    // Barracks' path 1: the ledge at 2187,860, which is where the walkthrough takes it over from)
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    std::vector<NavLine> track;
    FlierTrack(nav.Input(), spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2, x1, y1, x2, y2, nullptr, &track);
    // A flying Slig that is there already flies a track of its own, and is taken over from any screen that
    // goes through: the one where he is furthest from it. (The Barracks' path 7: the one at 1424,598 comes down
    // to 838 over the floor at 980, and the walkthrough has him "go right all the way and possess" it there;
    // from the ledge at 620 by its lock, 40 under its track, it had him every time.)
    std::set<s32> cams{cam};
    // (and the one its spawner makes, or one that has come by its wings on that track, where that track goes)
    for (const NavLine& line : track)
    {
        cams.insert(nav.CameraOf(line.mX1, line.mY1));
        cams.insert(nav.CameraOf(line.mX2, line.mY2));
    }

    for (const Entity& flier : world.mEntities)
    {
        // (one by the spawner: the Barracks' path 14 has four tracks, and one two screens off is no way to
        // this spawner's)
        if (ownOnly || flier.mKind != EntityKind::eFlier || flier.mGone || flier.mHalf != spawner.mHalf ||
            std::abs(flier.CentreX() - spawner.CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner.mY1 + spawner.mY2) / 2) > 1000)
        {
            continue;
        }
        std::vector<NavLine> own;
        FlierTrack(nav.Input(), flier.CentreX(), (flier.mY1 + flier.mY2) / 2, x1, y1, x2, y2, nullptr, &own);
        for (const NavLine& line : own)
        {
            cams.insert(nav.CameraOf(line.mX1, line.mY1));
            cams.insert(nav.CameraOf(line.mX2, line.mY2));
            track.push_back(line);
        }
    }
    // (and one that is about, wherever it has come from: a naked Slig that came by wings at a locker. Where it
    // is counts as its track. The Barracks' path 7: the one that hangs at 1417,828 over the floor at 980.)
    for (const FlierAt& f : world.mFliers)
    {
        if (!ownOnly && f.mHalf == spawner.mHalf && std::abs(f.mX - spawner.CentreX()) + std::abs(f.mY - (spawner.mY1 + spawner.mY2) / 2) <= 1000)
        {
            cams.insert(nav.CameraOf(f.mX, f.mY - 20));
            track.push_back(NavLine{f.mX, f.mY, f.mX, f.mY, 8});
        }
    }
    // (or is still to come by them: the screen of the locker for wings is one a flying Slig comes to be on. He
    // waits there for it, as the walkthrough has it: "he'll be back and you'll get him then".)
    for (const RockAt& locker : world.mWingLockers)
    {
        if (ownOnly)
        {
            break;
        }
        cams.insert(nav.CameraOf(locker.mX, locker.mY - 20));
        track.push_back(NavLine{locker.mX, locker.mY - 40, locker.mX, locker.mY - 40, 8});
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSecurityOrb && !e.mGone)
        {
            cams.erase(nav.CameraOf(e.mX1, e.mY1));
        }
    }
    if (cams.empty())
    {
        return -1;
    }
    s32 best = -1;
    s64 bestFar = -1;
    s32 nearBest = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& node = nav.Nodes()[n];
        if (!reach[n] || node.mHazard || node.mLow || node.mHalf != spawner.mHalf || node.mTrapDoor >= 0 || node.mLiftStop >= 0 || cams.count(nav.CameraOf(node.mX, node.mY - 5)) == 0)
        {
            continue;
        }
        if (node.mHidden)
        {
            return static_cast<s32>(n);
        }
        // (out of the sight of all of the tracks, their ends and their middles: the Barracks' path 14,
        // the cage at 487,1380 by the track at 537, which is where the walkthrough takes it over from)
        // (of every track there is by it, not only the spawner's: the Barracks' path 7 has a flying Slig on a
        // track of its own that sees the place the spawner's does not)
        bool covered = !track.empty();
        for (std::size_t k = 0; k < track.size() && covered; k++)
        {
            const NavLine& line = track[k];
            const s32 half = node.mHalf ? 15 : 30;
            covered = SightBlocked(nav.Input(), node.mHalf, line.mX1, line.mY1, node.mX, node.mY - half) && SightBlocked(nav.Input(), node.mHalf, line.mX2, line.mY2, node.mX, node.mY - half) &&
                      SightBlocked(nav.Input(), node.mHalf, (line.mX1 + line.mX2) / 2, (line.mY1 + line.mY2) / 2, node.mX, node.mY - half);
        }
        // (and no Slig that walks on its level and screen: out of the flying Slig's sight there he is in
        // theirs. The Barracks' path 7, at 1287,620.)
        for (const Entity& e : world.mEntities)
        {
            covered = covered && !(e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == node.mHalf && std::abs(e.mY2 - node.mY) <= 45 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(node.mX, node.mY - 5));
        }
        for (const SligAt& slig : world.mSligs)
        {
            covered = covered && !(!slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(node.mX, node.mY - 5));
        }
        if (covered)
        {
            return static_cast<s32>(n);
        }
        // (else out of the sight of what of them is on his screen: a flying Slig a screen off is no matter.
        // Terminal 5: "roll left under the crates and stand up. Chant when the flying Slig appears", the pocket at
        // 887,460 that a track three screens long sees into from far off, under the crates.)
        bool nearCovered = !track.empty();
        const s32 own = nav.CameraOf(node.mX, node.mY - 5);
        for (std::size_t k = 0; k < track.size() && nearCovered; k++)
        {
            const NavLine& line = track[k];
            const s32 half = node.mHalf ? 15 : 30;
            const std::pair<s32, s32> points[] = {{line.mX1, line.mY1}, {line.mX2, line.mY2}, {(line.mX1 + line.mX2) / 2, (line.mY1 + line.mY2) / 2}};
            for (const std::pair<s32, s32>& point : points)
            {
                nearCovered = nearCovered && (nav.CameraOf(point.first, point.second) != own || SightBlocked(nav.Input(), node.mHalf, point.first, point.second, node.mX, node.mY - half));
            }
        }
        for (const Entity& e : world.mEntities)
        {
            nearCovered = nearCovered && !(e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == node.mHalf && std::abs(e.mY2 - node.mY) <= 45 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == own);
        }
        for (const SligAt& slig : world.mSligs)
        {
            nearCovered = nearCovered && !(!slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == own);
        }
        if (nearCovered && nearBest < 0)
        {
            nearBest = static_cast<s32>(n);
        }
        s64 far = 1000000;
        for (const NavLine& line : track)
        {
            const s64 lx = line.mX2 - line.mX1;
            const s64 ly = line.mY2 - line.mY1;
            const s64 sq = lx * lx + ly * ly;
            s64 t1000 = sq == 0 ? 0 : ((node.mX - line.mX1) * lx + (node.mY - 40 - line.mY1) * ly) * 1000 / sq;
            t1000 = std::max<s64>(0, std::min<s64>(1000, t1000));
            const s64 dx = line.mX1 + lx * t1000 / 1000 - node.mX;
            const s64 dy = line.mY1 + ly * t1000 / 1000 - (node.mY - 40);
            far = std::min(far, dx * dx + dy * dy);
        }
        if (far > bestFar)
        {
            bestFar = far;
            best = static_cast<s32>(n);
        }
    }
    return nearBest >= 0 ? nearBest : best;
}

bool Domain::OnFlierTargetsFloor(const NavGraph& nav, const FlierTarget& target, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    return !target.mMine && std::abs(n.mY - target.mFloorY) <= kFlierTargetY && std::abs(n.mX - target.mX) <= kFlierTargetX;
}

bool Domain::FlierWay(const NavInput& built, bool half, s32 fromX, s32 fromY, s32 toX, s32 toY, const std::vector<NavLine>* shut, std::vector<std::pair<s32, s32>>& corners, const World* world)
{
    corners.clear();
    // (without the floors NavGraph::Build makes of a lift's stops: a shaft is a way down through the air, Zulag 11's
    // at 1179..1247 and 2129..2197. The platform itself is somewhere in it, and flown into it pushes it back.)
    NavInput in = built;
    in.mLines.erase(std::remove_if(in.mLines.begin(), in.mLines.end(), [&built, world](const NavLine& line)
                                   {
                                       for (const NavFeature& f : built.mFeatures)
                                       {
                                           if (f.mKind == FeatureKind::eLiftStop && line.mY1 == line.mY2 && line.mY1 == f.mY1 && line.mX1 == f.mX1 + 4 && line.mX2 == f.mX2 - 4)
                                           {
                                               return !world || !world->LiftAtStop(f.mX1, f.mX2, f.mY1, f.mA != 0);
                                           }
                                       }
                                       return false;
                                   }),
                   in.mLines.end());
    // It is 17 to each side of its point: every floor and ceiling as much longer at each end, every wall there
    // again as far to each side, so that the way keeps its sides clear of their ends (measured in the Barracks'
    // path 1: flown up past the end of a ledge with its point two pixels clear of it, it hung under the ledge)
    std::vector<NavLine> more;
    if (shut)
    {
        more = *shut;
    }
    for (const NavLine& line : in.mLines)
    {
        const bool flat = std::abs(line.mX2 - line.mX1) >= std::abs(line.mY2 - line.mY1);
        const s32 floorTypes[] = {half ? 4 : 0, half ? 7 : 3, half ? 18 : 17, half ? 36 : 32};
        const s32 wallTypes[] = {half ? 5 : 1, half ? 6 : 2, half ? 18 : 17};
        if (flat && std::find(std::begin(floorTypes), std::end(floorTypes), line.mType) != std::end(floorTypes))
        {
            NavLine wide = line;
            (wide.mX1 < wide.mX2 ? wide.mX1 : wide.mX2) -= kFlierSide;
            (wide.mX1 < wide.mX2 ? wide.mX2 : wide.mX1) += kFlierSide;
            wide.mType = 0;
            more.push_back(wide);
            // (and it is 23 over its point and 8 under: not in sideways past the end of a floor at the floor's
            // own height. Between the ends of two floors 26 apart, one 20 higher than the other, the way went
            // on the grid and the flying Slig did not.)
            // (a little nearer the floor's end than the floor is made longer by: where a grenade is thrown
            // from under the end of a floor it is right at that)
            const s32 lo = std::min(wide.mX1, wide.mX2);
            const s32 hi = std::max(wide.mX1, wide.mX2);
            more.push_back(NavLine{lo + 3, (lo == wide.mX1 ? wide.mY1 : wide.mY2) - kFlierUnder, lo + 3, (lo == wide.mX1 ? wide.mY1 : wide.mY2) + kFlierOver, 1});
            more.push_back(NavLine{hi - 3, (hi == wide.mX1 ? wide.mY1 : wide.mY2) - kFlierUnder, hi - 3, (hi == wide.mX1 ? wide.mY1 : wide.mY2) + kFlierOver, 1});
        }
        else if (!flat && std::find(std::begin(wallTypes), std::end(wallTypes), line.mType) != std::end(wallTypes))
        {
            for (const s32 side : {-kFlierSide, kFlierSide})
            {
                NavLine beside = line;
                beside.mX1 += side;
                beside.mX2 += side;
                beside.mType = 1;
                more.push_back(beside);
            }
        }
    }
    // Where it starts may be nearer a wall than it flies by one (where its spawner puts it, by the wall of its
    // shaft: the Barracks' path 7, at 1436 with the wall at 1453): from there it comes away from the wall first
    for (const NavLine& line : in.mLines)
    {
        const bool flat = std::abs(line.mX2 - line.mX1) >= std::abs(line.mY2 - line.mY1);
        const s32 wallTypes[] = {half ? 5 : 1, half ? 6 : 2, half ? 18 : 17};
        if (!flat && std::find(std::begin(wallTypes), std::end(wallTypes), line.mType) != std::end(wallTypes) && fromY >= std::min(line.mY1, line.mY2) && fromY <= std::max(line.mY1, line.mY2) &&
            std::abs(fromX - line.mX1) <= kFlierSide)
        {
            fromX = line.mX1 + (fromX < line.mX1 ? -(kFlierSide + 1) : kFlierSide + 1);
        }
    }
    std::vector<FartFlight::Point> way;
    if (!FartFlight::Route(in, half, FartFlight::Point{fromX, fromY}, FartFlight::Point{toX, toY}, 4000, way, nullptr, &more))
    {
        // The way is looked for on a grid 25 wide, and a gap it fits through with little to spare may lie
        // between two of the grid's columns: looked for again with everything a little to one side. (The
        // Barracks' path 7: down the shaft between the end of the floor at 1400 and the wall at 1450, which
        // leaves its point ten pixels, 1420 to 1430: the walkthrough's "fly your Slig all the way to the bottom".)
        bool found = false;
        for (const s32 shift : {12, 6, 18})
        {
            NavInput moved = in;
            for (NavLine& line : moved.mLines)
            {
                line.mX1 += shift;
                line.mX2 += shift;
            }
            std::vector<NavLine> movedMore = more;
            for (NavLine& line : movedMore)
            {
                line.mX1 += shift;
                line.mX2 += shift;
            }
            if (FartFlight::Route(moved, half, FartFlight::Point{fromX + shift, fromY}, FartFlight::Point{toX + shift, toY}, 4000, way, nullptr, &movedMore))
            {
                for (FartFlight::Point& p : way)
                {
                    p.mX -= shift;
                }
                found = true;
                break;
            }
        }
        if (!found)
        {
            return false;
        }
    }
    std::set<std::pair<s32, s32>> screens;
    for (const NavLine& line : in.mLines)
    {
        // (its ends, each a pixel in along it: a floor that ends on the side of a screen is not in the next one)
        const s32 dx = line.mX2 > line.mX1 ? 1 : line.mX2 < line.mX1 ? -1 : 0;
        const s32 dy = line.mY2 > line.mY1 ? 1 : line.mY2 < line.mY1 ? -1 : 0;
        screens.insert({(line.mX1 + dx) / in.mCamW, (line.mY1 + dy) / in.mCamH});
        screens.insert({(line.mX2 - dx) / in.mCamW, (line.mY2 - dy) / in.mCamH});
    }
    for (const FartFlight::Point& p : way)
    {
        if (screens.count({p.mX / in.mCamW, p.mY / in.mCamH}) == 0)
        {
            return false;
        }
        corners.push_back({p.mX, p.mY});
    }
    return true;
}

// The Slog of a lure (SlogMines): one of the map, or AO's asleep at the start (World::mAoSlogsAsleep)
static const Entity* LureSlog(const World& world, u32 id)
{
    const Entity* slog = world.Find(id);
    for (std::size_t i = 0; !slog && i < world.mAoSlogsAsleep.size(); i++)
    {
        slog = world.mAoSlogsAsleep[i].mId == id ? &world.mAoSlogsAsleep[i] : nullptr;
    }
    return slog;
}

std::vector<Domain::SlogMine> Domain::SlogMines(const World& world, bool isAe)
{
    std::vector<SlogMine> out;
    // (AO: and one asleep at the start, kept out of World::mEntities: woken by him, it runs onto a mine as well. The Stock
    // Yards' way back, path 2: the Slog asleep at 1407 and Mine#4013 at 514, "chant to wake the Slog ... the Slog comes
    // running in to dispose of the mine below you".)
    std::vector<const Entity*> slogs;
    for (const Entity& e : world.mEntities)
    {
        slogs.push_back(&e);
    }
    // (by the World's own list: not a copy of it, whose entries are gone after the loop)
    for (std::size_t i = 0; !isAe && i < world.mAoSlogsAsleep.size(); i++)
    {
        slogs.push_back(&world.mAoSlogsAsleep[i]);
    }
    for (const Entity* slogAt : slogs)
    {
        const Entity& slog = *slogAt;
        // (one awake, of no stretch it keeps to with others: pens are SlogPens')
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[3] > slog.mInputs[2] || world.mFleechKilled.count(slog.mId) != 0)
        {
            continue;
        }
        const s32 scale = slog.mHalf ? 2 : 1;
        const s32 sx = slog.mLive ? slog.mLiveX : slog.CentreX();
        const s32 sy = slog.mLive ? slog.mLiveY : slog.mY2;
        const Entity* best = nullptr;
        for (const Entity& mine : world.mEntities)
        {
            // (AO: or just behind it, run past: SlogMine::mRunPast)
            const s32 off = std::abs(mine.CentreX() - sx) * scale;
            if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mHalf != slog.mHalf || std::abs(mine.mY2 - sy) * scale > 15 || off > kSlogMineReach ||
                (off <= kSlogMineKeepOff && (isAe || slog.mState == 1 || off < 30)))
            {
                continue;
            }
            if (!best || std::abs(mine.CentreX() - sx) < std::abs(best->CentreX() - sx))
            {
                best = &mine;
            }
        }
        if (!best)
        {
            continue;
        }
        SlogMine at;
        at.mSlog = slog.mId;
        at.mMine = best->mId;
        at.mDir = best->CentreX() > sx ? 1 : -1;
        at.mFloorY = sy;
        at.mHalf = slog.mHalf;
        at.mRunPast = std::abs(best->CentreX() - sx) * scale <= kSlogMineKeepOff;
        // (its floor away from the mine, as far as it would come at him there, and a little of it towards the mine)
        const s32 keepOff = kSlogMineKeepOff / scale;
        const s32 away = 4 * kSlogMineKeepOff / scale;
        at.mX1 = at.mDir > 0 ? sx - away : sx - keepOff;
        at.mX2 = at.mDir > 0 ? sx + keepOff : sx + away;
        // (run past: it and the mine, and a cell either side)
        if (at.mRunPast)
        {
            const s32 cell = NavGraph::GridStep(slog.mHalf);
            at.mX1 = std::min(sx, best->CentreX()) - cell;
            at.mX2 = std::max(sx, best->CentreX()) + cell;
        }
        out.push_back(at);
    }
    return out;
}

std::vector<Domain::SleeperMine> Domain::SleeperMines(const World& world)
{
    std::vector<SleeperMine> out;
    for (const Entity& slig : world.mEntities)
    {
        // (a Slig of the map, that starts asleep: mInputs[2] its wake distance in cells, mInputs[3] its wait to shoot)
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState != 1 || slig.mInputs[2] <= 0 || slig.mInputs[3] >= World::kOutrunDelay)
        {
            continue;
        }
        const s32 scale = slig.mHalf ? 2 : 1;
        const s32 wake = slig.mInputs[2] * NavGraph::GridStep(slig.mHalf);
        for (const Entity& mine : world.mEntities)
        {
            if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mHalf != slig.mHalf || std::abs(mine.mY2 - slig.mY2) * scale > 30 || std::abs(mine.CentreX() - slig.CentreX()) > wake)
            {
                continue;
            }
            SleeperMine at;
            at.mSlig = slig.mId;
            at.mMine = mine.mId;
            at.mBlastKills = std::abs(mine.CentreX() - slig.CentreX()) * scale <= ThrowArc::kBlastX;
            at.mFloorY = slig.mY2;
            at.mX1 = slig.CentreX() - wake;
            at.mX2 = slig.CentreX() + wake;
            at.mHalf = slig.mHalf;
            out.push_back(at);
        }
    }
    return out;
}

std::vector<Domain::GrenadeTarget> Domain::GrenadeTargets(const NavInput& in, const World& world)
{
    std::vector<GrenadeTarget> targets;
    // (AO too: Zulag 2's path 3, the Slig asleep by the lever of 3450 under the claw of 3359: "Toss a grenade to the right to
    // kill the Slig")
    const auto screen = [&in](s32 x, s32 y)
    {
        return std::make_pair(x / in.mCamW, y / in.mCamH);
    };
    // (as NavGraph has it: all of him in the zone)
    const auto hidden = [&in](s32 x, s32 y, bool half)
    {
        for (const NavFeature& f : in.mFeatures)
        {
            if (f.mKind == FeatureKind::eInvisibleZone && x - (half ? 13 : 25) >= f.mX1 && x + (half ? 13 : 25) <= f.mX2 && y >= f.mY1 + 40 && y <= f.mY2 + 4)
            {
                return true;
            }
        }
        return false;
    };
    for (const Entity& slig : world.mEntities)
    {
        // A locker for guns with Sligs about on its floor that came by theirs at it: they are thrown at as one
        // of the map is, the locker standing for them (its switch is on again when none is left). They are not
        // taken over: chanted at they run off along their floor. (The walkthrough of the Barracks' Slig bunks:
        // "the Sligs move from screen to screen so you can't possess them. You'll just have to go and keep
        // getting grenades and toss them down to the Sligs until all are dead".)
        bool lockerSligs = false;
        if (slig.mKind == EntityKind::ePantsLocker)
        {
            for (const SligAt& s : world.mSligs)
            {
                lockerSligs = lockerSligs || (s.mSeen && !s.mAsleep && !s.mPossessed && s.mHalf == slig.mHalf && std::abs(s.mY - slig.mY2) <= 20 && std::abs(s.mX - slig.CentreX()) <= 600);
            }
        }
        if (!lockerSligs && (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || world.mFleechKilled.count(slig.mId) != 0))
        {
            continue;
        }
        bool machine = false;
        bool orb = lockerSligs;
        // (AO's boom machine is a sack to the rest of the bot, mInputs[1] 0: known by its TLV)
        for (std::size_t k = 0; !in.mIsAe && k < world.mEntities.size() && k < world.mTlvs.size(); k++)
        {
            const Entity& e = world.mEntities[k];
            machine = machine || (e.mKind == EntityKind::eRockSack && !e.mGone && e.mHalf == slig.mHalf && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
        }
        for (const Entity& e : world.mEntities)
        {
            machine = machine || (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 2 && !e.mGone && e.mHalf == slig.mHalf);
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && screen(e.mX1, e.mY1) == screen(slig.CentreX(), slig.mY1));
        }
        if (!machine)
        {
            continue;
        }
        // The floor it stands on: the first under the top of where the map puts it
        const s32 floorType = slig.mHalf ? 4 : 0;
        const NavLine* floor = nullptr;
        for (const NavLine& line : in.mLines)
        {
            if (line.mType == floorType && line.mY1 == line.mY2 && std::min(line.mX1, line.mX2) <= slig.CentreX() && std::max(line.mX1, line.mX2) >= slig.CentreX() && line.mY1 >= slig.mY1 + 5 && line.mY1 - slig.mY1 <= 60 && (!floor || line.mY1 < floor->mY1))
            {
                floor = &line;
            }
        }
        if (!floor)
        {
            continue;
        }
        // (or an orb over a screen its floor goes on into: chanted at, it runs off to there. The Barracks' path
        // 7, the one on the ledge 987..1387 with the orb at 1175: "the Sligs move from screen to screen so you
        // can't possess them".)
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mHalf == slig.mHalf && e.mY1 / in.mCamH == (floor->mY1 - 5) / in.mCamH &&
                          e.mX1 / in.mCamW >= std::min(floor->mX1, floor->mX2) / in.mCamW && e.mX1 / in.mCamW <= std::max(floor->mX1, floor->mX2) / in.mCamW);
        }
        // AO: or one awake on a screen with no orb that he can't take over (it shoots as he chants) and that sees him
        // anywhere on its screen: thrown at from the screen before, over the gap between the screens, and in after it
        // before it goes off. An AO Slig is not there while its screen is not the one he is on (Slig::ShouldStillBeAlive)
        // and is put back where the map has it as he comes in, so it is there for the blast only if he is too, and has
        // not yet turned to him. The Rupture Farms return's path 4, the Slig on the door of 4636 to path 8 ("Ready your
        // grenade and after 4 beeps throw it straight up to surprise and kill the Slig on duty here"): thrown from 3687,774
        // it went over to 4655 and went off 44 frames after he was in, the Slig still with its back to him (it turns
        // 57..71 frames after he comes in, and shoots some 50 after that). Thrown from in its screen it went off 5..10
        // frames before the shot.
        const bool offScreen = !orb && !in.mIsAe && slig.mKind == EntityKind::eSlig && slig.mState != 1;
        if (!orb && !offScreen)
        {
            continue;
        }
        // (the orbs that are there turn a grenade back)
        std::vector<ThrowArc::Box> off;
        for (const Entity& e : world.mEntities)
        {
            // (AO's claw doesn't turn one back: it only zaps a chant)
            if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mHalf == slig.mHalf && in.mIsAe)
            {
                off.push_back(ThrowArc::BoxOf(e.mX1, e.mY1, e.mHalf, world.mOrbBox));
            }
        }
        GrenadeTarget target;
        target.mSlig = slig.mId;
        target.mFloorY = floor->mY1;
        const s32 camX = (slig.CentreX() / in.mCamW) * in.mCamW;
        target.mLineX1 = std::min(floor->mX1, floor->mX2);
        target.mLineX2 = std::max(floor->mX1, floor->mX2);
        target.mX1 = std::max(std::min(floor->mX1, floor->mX2), camX);
        target.mX2 = std::min(std::max(floor->mX1, floor->mX2), camX + in.mCamW);
        // (the ones from a locker go where they will along their floor)
        if (lockerSligs)
        {
            target.mX1 = target.mLineX1;
            target.mX2 = target.mLineX2;
        }
        // A shadow on it: gone by unseen, as such floors always were
        bool shadow = false;
        const s32 cell = NavGraph::GridStep(slig.mHalf);
        for (s32 x = target.mX1 + cell / 2; x < target.mX2 && !shadow; x += cell)
        {
            shadow = hidden(x, target.mFloorY, slig.mHalf);
        }
        // (but not for one thrown at from off its screen: it sees him in its shadow as well, and he goes in after the throw)
        if (shadow && !offScreen)
        {
            continue;
        }
        for (const NavLine& line : in.mLines)
        {
            if (line.mType != floorType || line.mY1 != line.mY2 || &line == floor || std::abs(line.mY1 - target.mFloorY) > 200)
            {
                continue;
            }
            // (off its screen: the floors of the screens either side, over the gap)
            const s32 reach = offScreen ? 300 + in.mCamW - 368 : 300;
            const s32 lo = std::max(std::min(line.mX1, line.mX2), target.mX1 - reach);
            const s32 hi = std::min(std::max(line.mX1, line.mX2), target.mX2 + reach);
            for (s32 x = (lo / cell) * cell + cell / 2; x + cell / 2 <= hi; x += cell)
            {
                if (x - cell / 2 < lo)
                {
                    continue;
                }
                // (off its screen: from the next screen's last two cells on the side of the Slig's, thrown that way, so
                // that he is in on its screen well before the grenade goes off: 76 frames of flight from the throw)
                const s32 inCam = x % in.mCamW;
                const s32 sligCam = slig.CentreX() / in.mCamW;
                const bool fromLeft = x / in.mCamW == sligCam - 1 && inCam >= 615 - cell && inCam <= 615 + cell / 2;
                const bool fromRight = x / in.mCamW == sligCam + 1 && inCam <= 240 + cell && inCam >= 240 - cell / 2;
                if (offScreen && ((!fromLeft && !fromRight) || line.mY1 / in.mCamH != target.mFloorY / in.mCamH))
                {
                    continue;
                }
                // (and thrown down: flat, under an orb the others come back off)
                for (s32 way = 0; way < 8; way++)
                {
                    GrenadeShot shot;
                    shot.mX = x;
                    shot.mY = line.mY1;
                    shot.mFaceLeft = way % 2 == 1;
                    shot.mKind = way / 2 == 0 ? ThrowSpot::eLob : way / 2 == 1 ? ThrowSpot::eUp : way / 2 == 2 ? ThrowSpot::eForward : ThrowSpot::eDown;
                    if (offScreen && shot.mFaceLeft != fromRight)
                    {
                        continue;
                    }
                    // Where it goes off, and from a little to either side of the cell's middle much the same:
                    // he does not stand to the pixel
                    bool good = true;
                    s32 ends[3] = {};
                    for (s32 k = 0; k < 3 && good; k++)
                    {
                        const ThrowArc::Flight flight = ThrowArc::Grenade(in, x + (k - 1) * 2, line.mY1, slig.mHalf, shot.mFaceLeft, shot.mKind, ThrowArc::kFuse, &off, true);
                        const ThrowArc::Point& end = flight.mPoints.back();
                        good = !flight.mUnder && std::abs(end.mY - target.mFloorY) <= 3 && end.mX >= target.mX1 && end.mX <= target.mX2;
                        ends[k] = end.mX;
                    }
                    good = good && std::abs(ends[0] - ends[1]) <= 15 && std::abs(ends[2] - ends[1]) <= 15;
                    shot.mLandX = ends[1];
                    if (!good || std::abs(shot.mLandX - x) * (slig.mHalf ? 2 : 1) < ThrowArc::kGrenadeKillX ||
                        (offScreen && std::abs(shot.mLandX - slig.CentreX()) > kGrenadeSure - 15))
                    {
                        continue;
                    }
                    shot.mHidden = hidden(x, line.mY1, slig.mHalf) || offScreen;
                    shot.mOffScreen = offScreen;
                    target.mShots.push_back(shot);
                }
            }
        }
        std::stable_sort(target.mShots.begin(), target.mShots.end(), [](const GrenadeShot& a, const GrenadeShot& b)
                         { return a.mHidden && !b.mHidden; });
        if (!target.mShots.empty())
        {
            targets.push_back(target);
        }
    }
    return targets;
}

std::string Domain::ExitName(const NavGraph& nav, const NavExit& x)
{
    // (one that needs no place to stand, a level loader, by where it is)
    const NavFeature& f = nav.Input().mFeatures[x.mFeature];
    const s32 ex = x.mNode >= 0 ? nav.Nodes()[x.mNode].mX : (f.mX1 + f.mX2) / 2;
    const s32 ey = x.mNode >= 0 ? nav.Nodes()[x.mNode].mY : f.mY2;
    return "Exit " + std::to_string(ex) + "," + std::to_string(ey) + " to path " + std::to_string(f.mDestPath);
}

bool Domain::FloorOpen(const NavInput& in, const World& world, s32 x1, s32 x2, s32 y, bool half)
{
    for (const NavFeature& f : in.mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == half && f.mX2 >= std::min(x1, x2) && f.mX1 <= std::max(x1, x2) && f.mY1 <= y && f.mY2 >= y - 40 &&
            f.mSwitch > 1 && (world.Switch(f.mSwitch) != 0) != f.mStartClosed)
        {
            return false;
        }
    }
    return true;
}

bool Domain::CrawlerFor(const NavInput& in, const World& world, const Entity& button, s32* x)
{
    // (the ones about; and the ones of the map whose screen is not: they are where the map has them)
    for (const RockAt& crawler : world.mCrawlers)
    {
        if (crawler.mHalf == button.mHalf && std::abs(crawler.mY - button.mY2) <= 20 && FloorOpen(in, world, crawler.mX, button.CentreX(), crawler.mY, crawler.mHalf))
        {
            if (x)
            {
                *x = crawler.mX;
            }
            return true;
        }
    }
    if (world.mCrawlers.empty() && !world.mCrawlerMine)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eCrawler && !e.mGone && e.mHalf == button.mHalf && std::abs(e.mY2 - button.mY2) <= 20 && FloorOpen(in, world, e.CentreX(), button.CentreX(), button.mY2, e.mHalf))
            {
                if (x)
                {
                    *x = e.CentreX();
                }
                return true;
            }
        }
    }
    return false;
}

bool Domain::BlastGetsOrb(s32 atX, s32 atY, s32 orbX, s32 orbY, bool half, bool aoClaw)
{
    const s32 scale = half ? 2 : 1;
    const s32 dx = std::abs(atX - orbX) * scale;
    const s32 dy = (atY - orbY) * scale;
    // (AO's claw: the air explosion's last box is 60 either side, 60 up and 30 down (AirExplosion.cpp), and any of it
    // that touches the claw does for it; some of that kept back for the claw's swing)
    if (aoClaw)
    {
        return dx <= 60 && dy >= -20 && dy <= 60;
    }
    return dx <= 40 && dy >= -50 && dy <= 50;
}

std::vector<Domain::OrbTarget> Domain::OrbTargets(const NavInput& in, const World& world)
{
    std::vector<OrbTarget> targets;
    // (AO too: a claw goes at any blow, AO's SecurityClaw::VTakeDamage. Zulag 3's Door #3, path 7: "throw another grenade
    // after 4 beeps to destroy the anti-chant droid on this screen", the claw of 2602)
    // (as NavGraph has it: all of him in the zone)
    const auto hidden = [&in](s32 x, s32 y, bool half)
    {
        for (const NavFeature& f : in.mFeatures)
        {
            if (f.mKind == FeatureKind::eInvisibleZone && x - (half ? 13 : 25) >= f.mX1 && x + (half ? 13 : 25) <= f.mX2 && y >= f.mY1 + 40 && y <= f.mY2 + 4)
            {
                return true;
            }
        }
        return false;
    };
    // (AO: and the moving bombs where they wait at their stoppers, a grenade timed to go off by one there: Zulag 3's Door #2,
    // path 5, "throw a grenade to blow up a mine ... Wait for the left mine to stop briefly then hit it with a grenade".
    // As an orb of their own there, its id the bomb's.)
    std::vector<Entity> candidates = world.mEntities;
    std::vector<std::pair<s32, s32>> bombAt(candidates.size(), {0, 0});
    for (const NavFeature& stop : in.mIsAe ? NoneOf<NavFeature>() : in.mFeatures)
    {
        if (stop.mKind != FeatureKind::eBombStopper)
        {
            continue;
        }
        const NavFeature* bomb = nullptr;
        for (const NavFeature& m : in.mFeatures)
        {
            // (the nearest of them, gone or not: one gone, its stopper is no other's. Zulag 3's Door #2, path 5: with the
            // left mine got, its stopper went to the right one, and four grenades went off where that one never comes.)
            if (m.mKind == FeatureKind::eFlyingMine && m.mHalf == stop.mHalf && std::abs(m.mX1 - stop.mX1) < 300 && std::abs(m.mY1 - stop.mY1) < 200 &&
                world.Find(m.mId) &&
                (!bomb || std::abs(m.mX1 - stop.mX1) < std::abs(bomb->mX1 - stop.mX1)))
            {
                bomb = &m;
            }
        }
        if (!bomb || world.Find(bomb->mId)->mGone)
        {
            continue;
        }
        Entity fake;
        fake.mKind = EntityKind::eSecurityOrb;
        fake.mId = bomb->mId;
        fake.mHalf = stop.mHalf;
        // (it stops with its foot some 10 under the stopper's bottom, its box 24 up from there: Door #2's at 533,649..673
        // held the mine at 537,683)
        const s32 bx = (stop.mX1 + stop.mX2) / 2;
        const s32 by = stop.mY2 + 10;
        fake.mX1 = bx;
        fake.mY1 = by - 24;
        fake.mX2 = bx;
        fake.mY2 = by;
        candidates.push_back(fake);
        bombAt.push_back({bx, by});
    }
    // (the flying mines' tracks, for the bombs' throws)
    const std::vector<BombCycle::Track> mineTracks = candidates.size() > world.mEntities.size() ? BombCycle::Tracks(in) : std::vector<BombCycle::Track>{};
    for (std::size_t ci = 0; ci < candidates.size(); ci++)
    {
        const Entity& orb = candidates[ci];
        const bool isBomb = ci >= world.mEntities.size();
        if (orb.mKind != EntityKind::eSecurityOrb || orb.mGone)
        {
            continue;
        }
        bool machine = false;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            const Entity& e = world.mEntities[k];
            // (AO's boom machine is a sack to the rest of the bot, mInputs[1] 0: known by its TLV)
            const bool aoMachine = !in.mIsAe && k < world.mTlvs.size() && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine;
            machine = machine || (e.mKind == EntityKind::eRockSack && (in.mIsAe ? e.mInputs[1] == 2 : aoMachine) && !e.mGone && e.mHalf == orb.mHalf);
        }
        if (!machine)
        {
            continue;
        }
        // (it comes back off the orb itself, and off the others there are; AO's claw is no wall to it)
        std::vector<ThrowArc::Box> off;
        for (const Entity& e : world.mEntities)
        {
            if (in.mIsAe && e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mHalf == orb.mHalf)
            {
                off.push_back(ThrowArc::BoxOf(e.mX1, e.mY1, e.mHalf, world.mOrbBox));
            }
        }
        OrbTarget target;
        target.mOrb = orb.mId;
        target.mBomb = isBomb;
        target.mBombX = bombAt[ci].first;
        target.mBombY = bombAt[ci].second;
        const s32 floorType = orb.mHalf ? 4 : 0;
        const s32 cell = NavGraph::GridStep(orb.mHalf);
        const s32 scale = orb.mHalf ? 2 : 1;
        // (for a moving bomb, not from where a mine's track goes by him: he waits there till it comes to its stopper, and
        // a mine going round comes into him first. Zulag 3's Door #2, path 5: from 362,793 under the left mine's way down,
        // to throw at the right one, he died 6 times.)
        const auto onTrack = [&mineTracks, &orb, scale](s32 x, s32 y)
        {
            // (as he throws, holding it the while: his box reaches some 32 to a side. Zulag 3's Door #2, path 5, at 440,693 on
            // the middle platform, 22 clear of the left mine's track, and dead as it came up by him with the grenade held)
            const BombCycle::Box him{x - 32 / scale, y - 55 / scale, x + 32 / scale, y};
            for (const BombCycle::Track& track : mineTracks)
            {
                // (the round of one whose lines lead into one: those it goes along once, as it sets off)
                const std::vector<s32> xs = BombCycle::Track::Round(track.mXs, track.mLoopFrom);
                const std::vector<s32> ys = BombCycle::Track::Round(track.mYs, track.mLoopFrom);
                for (std::size_t i = 0; track.mHalf == orb.mHalf && i < xs.size(); i++)
                {
                    const std::size_t j = i + 1 < xs.size() ? i + 1 : i;
                    const s32 steps = std::max(1, std::max(std::abs(xs[j] - xs[i]), std::abs(ys[j] - ys[i])) / 2);
                    for (s32 k = 0; k <= steps; k++)
                    {
                        const s32 mx = xs[i] + (xs[j] - xs[i]) * k / steps;
                        const s32 my = ys[i] + (ys[j] - ys[i]) * k / steps;
                        // (its box about where it is, as BombCycle's WokenWay has it)
                        if (BombCycle::Box{mx - 13 / scale, my - 26 / scale, mx + 13 / scale, my - 2 / scale}.Meets(him))
                        {
                            return true;
                        }
                    }
                }
            }
            return false;
        };
        for (const NavLine& line : in.mLines)
        {
            if (line.mType != floorType || line.mY1 != line.mY2 || std::abs(line.mY1 - orb.mY1) > 200)
            {
                continue;
            }
            const s32 lo = std::max(std::min(line.mX1, line.mX2), orb.mX1 - 300);
            const s32 hi = std::min(std::max(line.mX1, line.mX2), orb.mX1 + 300);
            for (s32 x = (lo / cell) * cell + cell / 2; x + cell / 2 <= hi; x += cell)
            {
                // (from the orb's own screen: off it the orb is not there to be blown up. The Barracks' path 7:
                // four grenades from 887 and 987 went off by the orb at 1175 on the next screen, and it stayed.)
                if (x - cell / 2 < lo || x / in.mCamW != orb.mX1 / in.mCamW || (line.mY1 - 5) / in.mCamH != orb.mY1 / in.mCamH || (isBomb && onTrack(x, line.mY1)))
                {
                    continue;
                }
                // The throw from this cell that goes off nearest the orb, and does so a little sooner or later
                // and from a little to either side too
                OrbShot bestShot;
                s32 bestOff = -1;
                for (s32 way = 0; way < 6; way++)
                {
                    const bool left = way % 2 == 1;
                    const ThrowSpot::Kind kind = way / 2 == 0 ? ThrowSpot::eLob : way / 2 == 1 ? ThrowSpot::eUp : ThrowSpot::eForward;
                    // (held longer it flies for fewer frames of the same flight)
                    const ThrowArc::Flight flights[3] = {
                        ThrowArc::Grenade(in, x - 2, line.mY1, orb.mHalf, left, kind, ThrowArc::kFuse, &off),
                        ThrowArc::Grenade(in, x, line.mY1, orb.mHalf, left, kind, ThrowArc::kFuse, &off),
                        ThrowArc::Grenade(in, x + 2, line.mY1, orb.mHalf, left, kind, ThrowArc::kFuse, &off)};
                    if (flights[0].mUnder || flights[1].mUnder || flights[2].mUnder)
                    {
                        continue;
                    }
                    for (s32 hold = 4; hold <= ThrowArc::kFuse - 8; hold += 2)
                    {
                        bool good = true;
                        for (s32 k = 0; k < 9 && good; k++)
                        {
                            const ThrowArc::Point& end = flights[k % 3].mPoints[ThrowArc::kFuse - hold + (k / 3 - 1) * 2];
                            good = BlastGetsOrb(end.mX, end.mY, orb.mX1, orb.mY1, orb.mHalf, !in.mIsAe);
                        }
                        const ThrowArc::Point at = flights[1].mPoints[ThrowArc::kFuse - hold];
                        // (not from where it goes off by him: his box is in the blast 85 from it, and under it)
                        if (!good || (std::abs(at.mX - x) * scale < ThrowArc::kGrenadeKillX && std::abs(at.mY - line.mY1) * scale < ThrowArc::kGrenadeKillDown + 30))
                        {
                            continue;
                        }
                        const s32 off = std::abs(at.mX - orb.mX1) + std::abs(at.mY - (orb.mY1 + 12 / scale));
                        if (bestOff < 0 || off < bestOff)
                        {
                            bestOff = off;
                            bestShot.mX = x;
                            bestShot.mY = line.mY1;
                            bestShot.mFaceLeft = left;
                            bestShot.mKind = kind;
                            bestShot.mHold = hold;
                            bestShot.mAtX = at.mX;
                            bestShot.mAtY = at.mY;
                        }
                    }
                }
                if (bestOff >= 0)
                {
                    bestShot.mHidden = hidden(x, line.mY1, orb.mHalf);
                    target.mShots.push_back(bestShot);
                }
            }
        }
        std::stable_sort(target.mShots.begin(), target.mShots.end(), [](const OrbShot& a, const OrbShot& b)
                         { return a.mHidden && !b.mHidden; });
        if (!target.mShots.empty())
        {
            targets.push_back(target);
        }
    }
    return targets;
}

std::vector<Domain::FlierTarget> Domain::FlierTargets(const NavInput& marked, const World& world, const Entity& spawner)
{
    // (without the floors kept off for its targets, GameView's MarkFlierTargets: those are no walls in the air, and
    // with them in the planning saw every grenade and way blocked. Zulag 11's Sligs at 1650 and 1750.)
    NavInput in = marked;
    // (nor the floors NavGraph::Build makes of a lift's stops: the platform is at one of them, and the shaft is the
    // way down through the air. Zulag 11's flying Slig, down the lift shafts at 1179..1247 and 2129..2197.)
    in.mLines.erase(std::remove_if(in.mLines.begin(), in.mLines.end(), [&marked, &world](const NavLine& line)
                                   {
                                       for (const NavFeature& f : marked.mFeatures)
                                       {
                                           if (f.mKind == FeatureKind::eLiftStop && line.mY1 == line.mY2 && line.mY1 == f.mY1 && line.mX1 == f.mX1 + 4 && line.mX2 == f.mX2 - 4)
                                           {
                                               return !world.LiftAtStop(f.mX1, f.mX2, f.mY1, f.mA != 0);
                                           }
                                       }
                                       return false;
                                   }),
                   in.mLines.end());
    in.mFeatures.erase(std::remove_if(in.mFeatures.begin(), in.mFeatures.end(), [](const NavFeature& f)
                                      { return f.mKind == FeatureKind::eDanger && f.mA == 1 && f.mSwitch == World::HazardSwitch(f.mId); }),
                       in.mFeatures.end());
    std::vector<FlierTarget> targets;
    const FartFlight::Point from{spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2};
    // What is shut as things are (gates, electric walls, trap doors), and which feature each is
    std::vector<s32> which;
    const std::vector<NavLine> shut = FartFlight::Gates(in, spawner.mHalf, &world, &which);
    const auto screen = [&in](s32 x, s32 y)
    {
        return std::make_pair(x / in.mCamW, y / in.mCamH);
    };
    for (const Entity& slig : world.mEntities)
    {
        // (or a mine: its grenades go off by one as well as by a Slig. Terminal 5: "Use his grenades to blow up all
        // of the mines on the next screens to the right".)
        const bool mine = slig.mKind == EntityKind::eMine;
        if ((slig.mKind != EntityKind::eSlig && !mine) || slig.mGone || (!mine && slig.mSwitch > 1) || slig.mHalf != spawner.mHalf || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        bool orb = mine;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && screen(e.mX1, e.mY1) == screen(slig.CentreX(), slig.mY1));
        }
        // The floor it stands on: the first under the top of where the map puts it
        s32 floorY = -1;
        s32 floorX1 = 0;
        s32 floorX2 = 0;
        for (const NavLine& line : in.mLines)
        {
            if (line.mType == (slig.mHalf ? 4 : 0) && std::min(line.mX1, line.mX2) <= slig.CentreX() && std::max(line.mX1, line.mX2) >= slig.CentreX() && line.mX1 != line.mX2)
            {
                const s32 y = line.mY1 + (line.mY2 - line.mY1) * (slig.CentreX() - line.mX1) / (line.mX2 - line.mX1);
                if (y >= slig.mY1 + 5 && (floorY < 0 || y < floorY))
                {
                    floorY = y;
                    floorX1 = std::min(line.mX1, line.mX2);
                    floorX2 = std::max(line.mX1, line.mX2);
                }
            }
        }
        // (and within a flight of the spawner: a way through the air is not looked for to the other end of the path)
        // (twice as far for Sligs: Zulag 11's flying Slig is let out at the top left and its Sligs are four screens
        // down)
        if (!orb || floorY < 0 || floorY - slig.mY1 > 60 || std::abs(slig.CentreX() - from.mX) + std::abs(floorY - from.mY) > (mine ? kFlierReach : 2 * kFlierReach))
        {
            continue;
        }
        FlierTarget target;
        target.mSlig = slig.mId;
        target.mX = slig.CentreX();
        target.mFloorY = floorY;
        target.mMine = mine;
        bool needsKnown = false;
        // (where there are crates on its screen, for the Sligs of the background: also from in front of one of them
        // for where it walks to along its floor, to be thrown when it is there. Zulag 11: none in front of a crate
        // for Slig#8002 where it stands at 1989, and waited for in the open at 1875 it was seen.)
        std::vector<FlierFlight::Shot> tries = FlierFlight::Shots(target.mX, floorY, floorX1, floorX2);
        {
            bool crates = false;
            for (const NavFeature& f : in.mFeatures)
            {
                crates = crates || (f.mKind == FeatureKind::eZCover && screen((f.mX1 + f.mX2) / 2, (f.mY1 + f.mY2) / 2) == screen(slig.CentreX(), slig.mY1));
            }
            const auto inCrate = [&in, &screen](s32 x, s32 y)
            {
                for (const NavFeature& f : in.mFeatures)
                {
                    if (f.mKind == FeatureKind::eZCover && f.mX1 <= x - 38 && x + 38 <= f.mX2 && f.mY1 <= y - 45 && y + 20 <= f.mY2 && screen(x - 40, y) == screen(x, y) && screen(x + 40, y) == screen(x, y))
                    {
                        return true;
                    }
                }
                return false;
            };
            for (s32 x = target.mX - 160; crates && x <= target.mX + 160; x += 20)
            {
                if (x == target.mX || x < floorX1 || x > floorX2 || screen(x, floorY - 5) != screen(slig.CentreX(), slig.mY1))
                {
                    continue;
                }
                for (const FlierFlight::Shot& other : FlierFlight::Shots(x, floorY, floorX1, floorX2))
                {
                    if (inCrate(other.mX, other.mY) && inCrate(other.mWaitX, other.mWaitY))
                    {
                        tries.push_back(other);
                    }
                }
            }
        }
        for (const FlierFlight::Shot& shot : tries)
        {
            // Nothing of the path in the grenade's way until it comes down, nor in the flying Slig's way there.
            // What is shut and a switch opens (a trap door the grenade would be thrown up under, an electric
            // wall on the way or right by the place: one that is on also gets a flying Slig that only comes
            // near it) is to be open first.
            bool can = world.mNoBomb.count(slig.mId) == 0;
            // (a mine sets off the ones by it: not from over another of its row, nor waited by one. Terminal 5:
            // the grenade for the mine at 1637 was thrown from 1745, and the row's last one at 1712 burst the
            // flying Slig 56 off it nine frames later.)
            for (const Entity& other : world.mEntities)
            {
                if (mine && other.mKind == EntityKind::eMine && !other.mGone && other.mId != slig.mId && other.mHalf == slig.mHalf && std::abs(other.mY2 - floorY) <= 120)
                {
                    can = can && std::abs(other.CentreX() - shot.mX) >= kMineBlast && std::abs(other.CentreX() - shot.mWaitX) >= kMineBlast;
                }
            }
            std::vector<u8> gateNeeded(shut.size(), 0);
            s32 px = shot.mX;
            s32 py = shot.mY - FlierFlight::kGrenadeUp;
            for (s32 frame = 1; can && frame < shot.mFrames; frame++)
            {
                s32 gx = 0;
                s32 gy = 0;
                FlierFlight::GrenadeAt(shot.mX, shot.mY, shot.mFaceLeft, frame, gx, gy);
                can = FartFlight::Open(in, slig.mHalf, FartFlight::Point{px, py}, FartFlight::Point{gx, gy});
                for (std::size_t g = 0; can && g < shut.size(); g++)
                {
                    const std::vector<NavLine> one{shut[g]};
                    gateNeeded[g] = gateNeeded[g] || !FartFlight::Open(in, slig.mHalf, FartFlight::Point{px, py}, FartFlight::Point{gx, gy}, &one);
                }
                px = gx;
                py = gy;
            }
            // (and on the Slig's screen: the game has only the screen the flying Slig is on, and a grenade from
            // the next one finds no Slig. Its box is drawn from 23 over its point.)
            can = can && screen(shot.mX, shot.mY - 25) == screen(slig.CentreX(), slig.mY1) && screen(shot.mWaitX, shot.mWaitY - 25) == screen(slig.CentreX(), slig.mY1);
            // (and from where it waits to where it throws nothing in its way, with its sides: under a floor that
            // goes on over the place it would wait at, it does not get up to throw)
            for (const s32 side : {-kFlierSide, 0, kFlierSide})
            {
                can = can && FartFlight::Open(in, slig.mHalf, FartFlight::Point{shot.mWaitX + side, shot.mWaitY}, FartFlight::Point{shot.mX + side, shot.mY - kFlierSide});
            }
            std::vector<std::pair<s32, s32>> corners;
            if (can && !FlierWay(in, slig.mHalf, from.mX, from.mY, shot.mWaitX, shot.mWaitY, &shut, corners, &world))
            {
                can = FlierWay(in, slig.mHalf, from.mX, from.mY, shot.mWaitX, shot.mWaitY, nullptr, corners, &world);
                std::vector<FartFlight::Point> way;
                for (const std::pair<s32, s32>& corner : corners)
                {
                    way.push_back({corner.first, corner.second});
                }
                for (std::size_t g = 0; can && g < shut.size(); g++)
                {
                    gateNeeded[g] = gateNeeded[g] || FartFlight::Through(from, way, shut[g]);
                }
            }
            std::vector<std::pair<s32, s32>> needs;
            for (std::size_t g = 0; can && g < shut.size(); g++)
            {
                const NavFeature& f = in.mFeatures[which[g]];
                const bool near = f.mKind == FeatureKind::eBarrier && std::abs(shut[g].mX1 - shot.mX) <= 45 && std::min(shot.mY, shot.mWaitY) <= shut[g].mY2 + 40 && std::max(shot.mY, shot.mWaitY) >= shut[g].mY1 - 20;
                if (near || gateNeeded[g])
                {
                    can = f.mSwitch > 1;
                    needs.push_back({f.mSwitch, f.mStartClosed ? 1 : 0});
                }
            }
            if (!can)
            {
                continue;
            }
            if (needs.empty())
            {
                target.mShots.push_back(shot);
            }
            else if (!needsKnown)
            {
                needsKnown = true;
                target.mNeeds = needs;
            }
        }
        if (!target.mShots.empty())
        {
            target.mNeeds.clear();
        }
        // With a Slig of the background awake on the screen, first the places to wait and throw from that are in
        // front of a crate: it shoots the flying Slig anywhere else on its screen once it faces it, and a Slig
        // that walks turns before a throw is done. Zulag 11: the throw from 1554,1440 for Slig#7000, in the
        // open, and the one at 1584,1420 turned and shot it. (Its box as measured there: up to 31 to each side,
        // 36 over its point and 13 under: it is drawn some 20 under where it is going. With some 15 to spare for how
        // it sways about where it is steered to: Zulag 11, at 1890 for Slig#8002, 15 in, it swayed out to 1872. And
        // not by the edge of a screen: the game's camera goes over to the next a little after it, and the Sligs of
        // the one it left still see it.)
        // (or crates there in front of which the Sligs of the background do not see: they are there for them, and
        // those of the next screen are not seen yet)
        bool zWatched = false;
        for (const SligAt& other : world.mSligs)
        {
            zWatched = zWatched || (!other.mPossessed && !other.mAsleep && other.mZShoot && screen(other.mX, other.mY - 5) == screen(slig.CentreX(), slig.mY1));
        }
        for (const NavFeature& f : in.mFeatures)
        {
            zWatched = zWatched || (f.mKind == FeatureKind::eZCover && screen((f.mX1 + f.mX2) / 2, (f.mY1 + f.mY2) / 2) == screen(slig.CentreX(), slig.mY1));
        }
        if (zWatched)
        {
            const auto covered = [&in, &screen](s32 x, s32 y)
            {
                for (const NavFeature& f : in.mFeatures)
                {
                    if (f.mKind == FeatureKind::eZCover && f.mX1 <= x - 38 && x + 38 <= f.mX2 && f.mY1 <= y - 45 && y + 20 <= f.mY2 && screen(x - 40, y) == screen(x, y) && screen(x + 40, y) == screen(x, y))
                    {
                        return true;
                    }
                }
                return false;
            };
            // (and of those in cover, the nearest where it comes from first: one further on is past more of the
            // Sligs of the background, and one of them on its beat between may never let it by. Zulag 11: the
            // throw from 1770 for Slig#7000 is past the one walking 1631..1688, the cover at 1587..1686 is over
            // Slig#7000 itself.)
            // (first of all, those that come down where it is: Zulag 11, from 1636 to come down at 1520 for Slig#7000,
            // which walks 1662..1812, seven times)
            const s32 at = target.mX;
            std::stable_sort(target.mShots.begin(), target.mShots.end(), [&covered, &from, at](const FlierFlight::Shot& a, const FlierFlight::Shot& b)
                             {
                                 const bool ca = covered(a.mX, a.mY) && covered(a.mWaitX, a.mWaitY);
                                 const bool cb = covered(b.mX, b.mY) && covered(b.mWaitX, b.mWaitY);
                                 if (ca != cb)
                                 {
                                     return ca;
                                 }
                                 // (and of those as near, the higher: a throw turns the Sligs of the floor on the
                                 // screen to it, and they shoot some 55 over their floor, while it is drawn some 20
                                 // under its point. Zulag 11: shot at 1440 over the floor at 1499.)
                                 if (!ca)
                                 {
                                     return false;
                                 }
                                 const s32 la = std::abs(a.mLandX - at) / 40;
                                 const s32 lb = std::abs(b.mLandX - at) / 40;
                                 if (la != lb)
                                 {
                                     return la < lb;
                                 }
                                 const s32 na = std::abs(a.mWaitX - from.mX) / 60;
                                 const s32 nb = std::abs(b.mWaitX - from.mX) / 60;
                                 return na != nb ? na < nb : a.mY < b.mY;
                             });
        }
        if (!target.mShots.empty() || needsKnown)
        {
            targets.push_back(target);
        }
    }
    return targets;
}



// A lift a mover brings to a stop while its switch is on, ridden off since with the switch still on: brought back with
// a wheel of that switch that sets it off again when turned long enough, turned that long and then for a moment
// (LiftMover: off, it goes back the other way; on, to the stop again). Zulag 14: "Blow up the Slig and bring Abe down
// here, using the wheel to call the lift", wheel 4004 of switch 40 by the lift at 1525..1600,460.
// AE, saving them all: a chant opens the portal for every Mudokon of its screen that can make for it, and those
// across a trap door that is open walk into it. So a rescue at a portal whose other Mudokons are chanted for from
// below (on floors he can't get to) wants what each of those wants first, the switches all their rescues need.
// Bonewerkz' Secret 23: #15004 and #15003 chanted for from 2712,1240 with the trap door of 113 open, and #15005,
// #15012, #15013 went down it ("a Mudokon died", three). The walkthrough: "Pull yourself up, pull the lever, then
// chant to save the Mudokons above".
void Domain::Builder::PortalScreenChants()
{
    if (!mSaves || !mNav.Input().mIsAe)
    {
        return;
    }
    const std::string via = " via BirdPortal#";
    const auto parse = [&via](const std::string& name, std::string& mud, std::string& portal)
    {
        const std::size_t at = name.find(via);
        if (name.rfind("Rescue Mudokon#", 0) != 0 || at == std::string::npos)
        {
            return false;
        }
        mud = name.substr(0, at);
        portal = name.substr(at + via.size());
        portal = portal.substr(0, portal.find(' '));
        return true;
    };
    const auto isSwitch = [](const Goap::Fact& f)
    {
        return f.mKey >= Key::Switch(0) && f.mKey < Key::Switch(256);
    };
    // portal -> Mudokon -> the switches all its rescues need; and the Mudokons chanted for
    std::map<std::string, std::map<std::string, std::vector<Goap::Fact>>> needs;
    std::set<std::pair<std::string, std::string>> chanted;
    for (const Goap::Action& a : mD.mActions)
    {
        std::string mud;
        std::string portal;
        if (!parse(a.mName, mud, portal))
        {
            continue;
        }
        if (a.mName.find(" by a chant from ") != std::string::npos)
        {
            chanted.insert({portal, mud});
        }
        std::vector<Goap::Fact> sw;
        for (const Goap::Fact& f : a.mPre)
        {
            if (isSwitch(f))
            {
                sw.push_back(f);
            }
        }
        auto& byMud = needs[portal];
        const auto it = byMud.find(mud);
        if (it == byMud.end())
        {
            byMud[mud] = sw;
            continue;
        }
        std::vector<Goap::Fact> common;
        for (const Goap::Fact& f : it->second)
        {
            if (std::find(sw.begin(), sw.end(), f) != sw.end())
            {
                common.push_back(f);
            }
        }
        it->second = common;
    }
    std::set<u32> trapSwitches;
    for (const NavFeature& f : mNav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eTrapDoor && f.mSwitch > 1 && f.mSwitch < 256)
        {
            trapSwitches.insert(Key::Switch(f.mSwitch));
        }
    }
    for (Goap::Action& a : mD.mActions)
    {
        std::string mud;
        std::string portal;
        if (!parse(a.mName, mud, portal) || chanted.count({portal, mud}) == 0)
        {
            continue;
        }
        for (const auto& other : needs[portal])
        {
            if (other.first == mud || chanted.count({portal, other.first}) == 0)
            {
                continue;
            }
            for (const Goap::Fact& f : other.second)
            {
                bool clash = false;
                for (const Goap::Fact& p : a.mPre)
                {
                    clash = clash || p.mKey == f.mKey;
                }
                // (only a trap door's switch that something other than a rescue sets as wanted, a lever: the chanted ones walk
                // to the portal over it. Any switch at all made every rescue of the Mines' path 7 wait on the others' rescue
                // switches, which open the trap doors they are dropped through, and the path was given up with its 12.)
                bool byOther = false;
                for (std::size_t k = 0; k < mD.mActions.size() && !byOther && trapSwitches.count(f.mKey) != 0; k++)
                {
                    const Goap::Action& o = mD.mActions[k];
                    byOther = o.mName.rfind("Rescue ", 0) != 0 && std::find(o.mEffects.begin(), o.mEffects.end(), f) != o.mEffects.end();
                }
                if (!clash && byOther)
                {
                    a.mPre.push_back(f);
                }
            }
        }
    }
}

void Domain::Builder::LiftCalls()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    for (s32 f = 0; f < static_cast<s32>(nav.Input().mFeatures.size()); f++)
    {
        const NavFeature& stop = nav.Input().mFeatures[f];
        bool isStop = false;
        s32 stopY = 0;
        for (const NavNode& n : nav.Nodes())
        {
            if (n.mLiftStop == f)
            {
                isStop = true;
                stopY = n.mY;
            }
        }
        if (!isStop || stop.mSwitch <= 1 || stop.mA || world.LiftAtStop(stop.mX1, stop.mX2, stopY, false))
        {
            continue;
        }
        // AE, and only as a last resort (World::mCallLifts): with the lever of its mover, pulled by Abe until the lift comes and
        // stays (LiftCallTask), whichever way its switch is. (The lever is otherwise only a switch to set: which way a mover
        // sends the lift for it is not the planner's. Zulag 10, the lift at 1962, sent back up by a rewind with switch 74 on.)
        for (const Entity& lever : nav.Input().mIsAe && world.mCallLifts ? world.mEntities : NoneOf<Entity>())
        {
            const s32 node = lever.mKind == EntityKind::eLever && lever.mSwitch == stop.mSwitch && !lever.mGone ? UseNode(nav, lever, nullptr) : -1;
            if (node < 0 || mD.mRegions[node] < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eLiftCall;
            step.mEntity = lever.mId;
            step.mEdge = f;
            add("Call the lift back to " + std::to_string(stop.mX1) + ".." + std::to_string(stop.mX2) + "," + std::to_string(stopY) + " with Lever#" + std::to_string(lever.mId), {regionFact(node), {Key::LiftAt(f), 0}}, {{Key::LiftAt(f), 1}}, 250, step);
        }
        if (world.Switch(stop.mSwitch) == 0)
        {
            continue;
        }
        for (const Entity& wheel : world.mEntities)
        {
            const s32 node = wheel.mKind == EntityKind::eWorkWheel && wheel.mSwitch == stop.mSwitch && wheel.mInputs[1] > 0 && !wheel.mHoldOnly ? UseNode(nav, wheel, nullptr) : -1;
            if (node < 0 || mD.mRegions[node] < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eLiftCall;
            step.mEntity = wheel.mId;
            step.mEdge = f;
            add("Bring the lift back to " + std::to_string(stop.mX1) + ".." + std::to_string(stop.mX2) + "," + std::to_string(stopY) + " with WorkWheel#" + std::to_string(wheel.mId), {regionFact(node), {Key::LiftAt(f), 0}}, {{Key::LiftAt(f), 1}}, 200, step);
        }
    }
}

} // namespace Bot
