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

const Entity* Domain::DrillAt(const NavGraph& nav, const World& world, s32 node, bool high)
{
    const s32 feature = high ? nav.Nodes()[node].mSweepHigh : nav.Nodes()[node].mSweep;
    const Entity* drill = feature >= 0 ? world.Find(nav.Input().mFeatures[feature].mId) : nullptr;
    return drill && drill->mKind == EntityKind::eDrill ? drill : nullptr;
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

u32 Domain::FlashLever(const NavGraph& nav, const World& world, s32 sw)
{
    if (!nav.Input().mIsAe || sw <= 1)
    {
        return 0;
    }
    for (const Entity& lever : world.mEntities)
    {
        const s32 at = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == sw ? UseNode(nav, lever, nullptr) : -1;
        if (at < 0)
        {
            continue;
        }
        const NavNode& n = nav.Nodes()[at];
        for (const NavFeature& z : nav.Input().mFeatures)
        {
            if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == sw && z.mA == 1 && z.mB <= 15 && z.Contains(n.mX, n.mY - 10))
            {
                return lever.mId;
            }
        }
    }
    return 0;
}

bool Domain::AoTimedTrapFall(const NavGraph& nav, const NavEdge& e)
{
    // (from the door's own cells, or from the cell before it, through it: NavGraph's trap falls)
    if (nav.Input().mIsAe || e.mKind != EdgeKind::eFall || e.mFeature < 0 || e.mFeature >= static_cast<s32>(nav.Input().mFeatures.size()))
    {
        return false;
    }
    const NavFeature& f = nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)];
    return f.mKind == FeatureKind::eTrapDoor && f.mSwitch > 1 && f.mB > 0;
}

s32 Domain::AoTrapDropDepth(const NavGraph& nav, s32 door)
{
    const NavFeature& f = nav.Input().mFeatures[static_cast<std::size_t>(door)];
    s32 floorY = 0;
    s32 fall = 0;
    if (nav.FloorBelow((f.mX1 + f.mX2) / 2, f.mY2 + 1, f.mHalf, &floorY, &fall) < 0)
    {
        return 100000;
    }
    // (a death drop over that floor's way down is no floor: Paramonia's pits)
    for (const NavFeature& pit : nav.Input().mFeatures)
    {
        if (pit.mKind == FeatureKind::eDeathDrop && pit.mHalf == f.mHalf && (f.mX1 + f.mX2) / 2 >= pit.mX1 && (f.mX1 + f.mX2) / 2 <= pit.mX2 && pit.mY1 > f.mY2 && pit.mY1 < floorY)
        {
            return 100000;
        }
    }
    return std::max(floorY - f.mY1, fall);
}

std::vector<u32> Domain::AoLeverDropsAlive(const NavGraph& nav, const World& world, const Entity& lever, s32 use, s32* door)
{
    std::vector<u32> out;
    if (nav.Input().mIsAe || !nav.Input().mSaves || use < 0 || lever.mSwitch <= 1)
    {
        return out;
    }
    const NavNode& at = nav.Nodes()[static_cast<std::size_t>(use)];
    for (std::size_t fi = 0; fi < nav.Input().mFeatures.size(); fi++)
    {
        const NavFeature& f = nav.Input().mFeatures[fi];
        // (a door that shuts again by itself: pulled again for the next one; down onto the floor it is pulled from, and alive)
        if (f.mKind != FeatureKind::eTrapDoor || f.mSwitch != lever.mSwitch || f.mB <= 0 || f.mHalf != at.mHalf)
        {
            continue;
        }
        s32 floorY = 0;
        const s32 dx = (f.mX1 + f.mX2) / 2;
        const s32 below = nav.FloorBelow(dx, f.mY2 + 1, f.mHalf, &floorY);
        if (below < 0 || std::abs(floorY - at.mY) > 12 || AoTrapDropDepth(nav, static_cast<s32>(fi)) > 180 ||
            nav.CameraOf(dx, floorY - 5) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || world.mFleechKilled.count(slig.mId) != 0 || slig.mHalf != f.mHalf ||
                std::abs(slig.mY2 - f.mY1) > 40 || std::abs(slig.CentreX() - dx) > 250 || slig.mBeatMax <= slig.mBeatMin || !AoBeatReaches(slig, f.mX1, f.mX2))
            {
                continue;
            }
            out.push_back(slig.mId);
            if (door)
            {
                *door = static_cast<s32>(fi);
            }
        }
        if (!out.empty())
        {
            break;
        }
    }
    return out;
}

bool Domain::TrapDropSplit(const std::vector<Goap::Fact>& pre, s32 sw, s32 open, s32 wall, std::vector<Goap::Fact>& lead)
{
    const Goap::Fact opened{Key::Switch(sw), open};
    const Goap::Fact past{Key::Switch(sw), wall};
    if (wall == open || std::find(pre.begin(), pre.end(), opened) == pre.end())
    {
        return false;
    }
    lead.clear();
    for (const Goap::Fact& f : pre)
    {
        if (!(f == opened))
        {
            lead.push_back(f);
        }
    }
    if (std::find(lead.begin(), lead.end(), past) == lead.end())
    {
        lead.push_back(past);
    }
    return true;
}

std::vector<s32> Domain::PortalRunUpMines(const NavGraph& nav, const World& world, const NavEdge& e)
{
    std::vector<s32> out;
    if (nav.Input().mIsAe || e.mKind != EdgeKind::ePortal || e.mFeature < 0 || e.mFeature >= static_cast<s32>(nav.Input().mFeatures.size()))
    {
        return out;
    }
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)];
    const s32 px = (portal.mX1 + portal.mX2) / 2;
    const s32 lo = std::min(from.mX, px);
    const s32 hi = std::max(from.mX, px);
    for (const NavNode& n : nav.Nodes())
    {
        if (n.mLine != from.mLine || n.mX <= lo || n.mX >= hi || !n.mHazard || n.mClear < 0 || n.mClear >= static_cast<s32>(nav.Input().mFeatures.size()))
        {
            continue;
        }
        const s32 sw = nav.Input().mFeatures[static_cast<std::size_t>(n.mClear)].mSwitch;
        if (sw > 1 && !world.Switch(sw) && std::find(out.begin(), out.end(), sw) == out.end())
        {
            out.push_back(sw);
        }
    }
    return out;
}

std::vector<u32> Domain::PortalScarers(const NavGraph& nav, const World& world, const NavEdge& e)
{
    std::vector<u32> out;
    if (nav.Input().mIsAe || e.mKind != EdgeKind::ePortal || e.mFeature < 0 || e.mFeature >= static_cast<s32>(nav.Input().mFeatures.size()))
    {
        return out;
    }
    const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)];
    if (portal.mKind != FeatureKind::ePortal)
    {
        return out;
    }
    const s32 cam = nav.CameraOf(portal.mX1, portal.mY2 - 5);
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != portal.mHalf)
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        if (std::abs(sy - portal.mY2) >= 30 || nav.CameraOf(sx, sy - 5) != cam || WallBetween(nav, sx, portal.mX1, portal.mY2, portal.mHalf))
        {
            continue;
        }
        s32 nearX = sx;
        if (slig.mBeatMax > slig.mBeatMin)
        {
            nearX = std::clamp(portal.mX1, slig.mBeatMin, slig.mBeatMax);
        }
        else if (slig.mInputs[6] == 0)
        {
            nearX = portal.mX1;
        }
        if (AoDovesScared(nearX, sy, portal.mX1, portal.mY2, portal.mHalf))
        {
            out.push_back(slig.mId);
        }
    }
    return out;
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

bool Domain::ZoneCycled(const NavGraph& nav, s32 sw, s32 x, s32 y)
{
    return ZoneCycled(nav.Input(), sw, x, y);
}

bool Domain::ZoneCycled(const NavInput& in, s32 sw, s32 x, s32 y)
{
    if (sw <= 1 || !in.mIsAe)
    {
        return false;
    }
    for (const NavFeature& zone : in.mFeatures)
    {
        if (zone.mKind != FeatureKind::eSwitchZone || zone.mA != 2 || zone.mSwitch != sw || x < zone.mX1 || x > zone.mX2 || y < zone.mY1 || y > zone.mY2 + 20)
        {
            continue;
        }
        for (const NavFeature& door : in.mFeatures)
        {
            const bool wall = door.mKind == FeatureKind::eBarrier && door.mBeam && in.mSaves && in.mZulag2;
            if ((door.mKind == FeatureKind::eTrapDoor || wall) && door.mSwitch == sw && door.mX2 >= zone.mX1 && door.mX1 <= zone.mX2 && door.mY1 >= zone.mY1 && door.mY1 <= zone.mY2)
            {
                return true;
            }
        }
    }
    return false;
}

static bool InSwitchZone(const NavFeature& f, const NavNode& node)
{
    return (f.mAnyScale || f.mHalf == node.mHalf) && node.mX >= f.mX1 && node.mX <= f.mX2 && node.mY - 5 >= f.mY1 && node.mY - 5 <= f.mY2;
}

std::vector<s32> Domain::ShuttingZones(const NavGraph& nav, const World& world)
{
    std::set<s32> shuts;
    for (const NavEdge& e : nav.Edges())
    {
        s32 sw = 0;
        s32 value = 0;
        if (nav.Condition(e, &sw, &value) && value == 0 && sw > 1)
        {
            shuts.insert(sw);
        }
    }
    std::vector<s32> out;
    for (s32 i = 0; i < static_cast<s32>(nav.Input().mFeatures.size()); i++)
    {
        const NavFeature& f = nav.Input().mFeatures[static_cast<std::size_t>(i)];
        if (f.mKind == FeatureKind::eSwitchZone && f.mA == 0 && f.mSwitch > 1 && world.Switch(f.mSwitch) == 0 && shuts.count(f.mSwitch) != 0)
        {
            out.push_back(i);
        }
    }
    return out;
}

s32 Domain::IntoShuttingZone(const NavGraph& nav, const std::vector<s32>& zones, const NavEdge& e)
{
    for (const s32 i : zones)
    {
        const NavFeature& f = nav.Input().mFeatures[static_cast<std::size_t>(i)];
        if (InSwitchZone(f, nav.Nodes()[e.mTo]) && !InSwitchZone(f, nav.Nodes()[e.mFrom]))
        {
            return f.mSwitch;
        }
    }
    return 0;
}

// AO: in over a screen's edge in front of a Slig across a gap (LandsBySlig's overEdge), where his floor there ends in a drop
// out of its sight soon enough: at a run from a cell before the edge, over it, along and off the end without a stop,
// quicker than its wait to shoot at what it sees (in its sight from the cell after the edge to a cell past the end, as
// long as the floor from the edge's cell to its end at a run's 6.24 a frame). Where its screen has a claw whose alarm lets out Sligs (its shots set
// it off) on at a run off that screen too, before they are down. Measured, the Rupture Farms return's path 4: from
// 1614,675 at a run, in at 2313 at frame 14 in front of the Slig of 2651 (its wait 30; 2288..2463 at a run is 28), seen at
// 16, off the end at 2475 at 41, its shot at 47 past him as he fell, the alarm's Sligs down at 80 and he on the next screen at 3337,774 at 78. Stopped at 2538,774, they
// got him.
// AO: in over a screen's edge in front of a Slig that waits before it shoots at what it sees, and a door just in along
// that floor that goes off its level: at a run to it, a stop and in, all inside that wait. A door being gone into hides
// him from it (Slig::IsAbeEnteringDoor), and on the far side he is not at its level. The guide's way back west past the
// Slig of RuptureFarms' path 15 placed facing the screen's edge at 4376 (its wait 60), the door three cells in at 4674:
// "Enter the door and reappear way back there on the ledge ... time all of this with the Slig".
s32 Domain::RunPastDoor(const NavGraph& nav, const World& world, const NavEdge& e, const Entity& slig)
{
    const std::vector<NavEdge>& edges = nav.Edges();
    const std::vector<NavNode>& nodes = nav.Nodes();
    const NavNode& from = nodes[e.mFrom];
    const NavNode& to = nodes[e.mTo];
    if (nav.Input().mIsAe || e.mKind != EdgeKind::eWalk)
    {
        return -1;
    }
    const s32 dir = to.mX > from.mX ? 1 : -1;
    s32 delay = slig.mInputs[3];
    for (const SligAt& s : world.mSligs)
    {
        delay = s.mId == slig.mId && s.mSightDelay > 0 ? s.mSightDelay : delay;
    }
    const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
    const s32 cell = NavGraph::GridStep(to.mHalf);
    s32 at = e.mTo;
    for (s32 k = 0; k <= 3 && at >= 0; k++)
    {
        // (at a run's 6.24 a frame to it, then the stop and the way in)
        if (std::abs(nodes[at].mX - to.mX) * 100 / 624 + kDoorStopFrames > delay)
        {
            return -1;
        }
        for (s32 j = 0; j < nodes[at].mEdgeCount; j++)
        {
            const s32 di = nodes[at].mFirstEdge + j;
            const NavNode& out = nodes[edges[di].mTo];
            if (edges[di].mKind == EdgeKind::eDoor && (out.mHalf != slig.mHalf || std::abs(out.mY - sy) > 45))
            {
                return di;
            }
        }
        s32 next = -1;
        for (s32 j = 0; j < nodes[at].mEdgeCount && next < 0; j++)
        {
            const NavEdge& w = edges[nodes[at].mFirstEdge + j];
            if (w.mKind == EdgeKind::eWalk && nodes[w.mTo].mLine == nodes[at].mLine && (nodes[w.mTo].mX - nodes[at].mX) * dir > 0 && std::abs(nodes[w.mTo].mX - nodes[at].mX) <= cell)
            {
                next = w.mTo;
            }
        }
        at = next;
    }
    return -1;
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

// The live mines and UXBs on the floor of an open-to-be worker portal (a ground explosion's reach: 30 up or down of the floor) that lie on the way of a
// Mudokon that runs to it when it opens: every Mudokon on that floor within a screen's width of it (Mudokon::FindBirdPortal, AoRunsToPortalAlone) with a
// mine between it and the portal, and for one standing at the portal (within a cell) the mines within three cells of it on its enter side, where it
// first runs and slides round (Brain_12_Escape, sub-state 4).
std::vector<u32> Domain::MinesOnPortalsWay(const NavGraph& nav, const World& world, const Entity& portal)
{
    std::vector<u32> out;
    if (nav.Input().mIsAe || portal.mKind != EntityKind::eBirdPortal || !portal.mRescuePortal)
    {
        return out;
    }
    const s32 floorY = AoPortalFloorY(nav, portal.CentreX(), portal.mY2, portal.mHalf);
    const s32 scale = portal.mHalf ? 2 : 1;
    const s32 px = portal.CentreX();
    for (const Entity& mine : world.mEntities)
    {
        if ((mine.mKind != EntityKind::eMine && mine.mKind != EntityKind::eUxb) || mine.mGone || world.Switch(mine.mSwitch) != 0 || mine.mHalf != portal.mHalf ||
            std::abs(mine.mY2 - floorY) > 30 || mine.mSwitch <= 1)
        {
            continue;
        }
        const s32 mx = mine.CentreX();
        bool onTheWay = false;
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || mud.mGone || mud.mHalf != portal.mHalf)
            {
                continue;
            }
            const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
            const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
            if (!AoRunsToPortalAlone(x, y, px, floorY))
            {
                continue;
            }
            if (std::abs(x - px) <= 25 / scale)
            {
                // (enter side: mInputs[2], 0 left and 1 right)
                const s32 side = portal.mInputs[2] != 0 ? 1 : -1;
                onTheWay = onTheWay || ((mx - px) * side > 0 && std::abs(mx - px) <= 75 / scale);
            }
            else
            {
                onTheWay = onTheWay || (mx >= std::min(x, px) && mx <= std::max(x, px));
            }
        }
        if (onTheWay)
        {
            out.push_back(mine.mId);
        }
    }
    return out;
}

// Live mines or UXBs that would take him or the Mudokon when a chant by its portal sets the ring's power off: within a ground
// explosion's reach (116 along, 53 up and down, GroundExplosion) of the Mudokon, of the portal, or of the cells between and the
// three to either side of the portal, where the chant is made from and the Mudokon is brought to
bool Domain::BombsByTheChant(const World& world, s32 mudX, s32 mudY, bool half, s32 portalX)
{
    const s32 scale = half ? 2 : 1;
    const s32 lo = std::min(mudX, portalX - 75 / scale) - 116 / scale;
    const s32 hi = std::max(mudX, portalX + 75 / scale) + 116 / scale;
    for (const Entity& e : world.mEntities)
    {
        if ((e.mKind == EntityKind::eMine || e.mKind == EntityKind::eUxb) && !e.mGone && world.Switch(e.mSwitch) == 0 && e.mHalf == half && std::abs(e.mY2 - mudY) <= 53 / scale &&
            e.CentreX() >= lo && e.CentreX() <= hi)
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
