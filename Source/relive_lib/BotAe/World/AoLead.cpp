#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Mudokons/Recruit.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../FollowBelow.hpp"
#include "../ZCrossing.hpp"
#include "../../GameType.hpp"
#include <map>
#include <set>
#include <tuple>
#include "../Actions/TaskHelpers.hpp"
#include "../Planner/DomainHelpers.hpp"

namespace BotAe {

bool Domain::AoMudOnItsPortalsFloor(const NavGraph& nav, const World& world, s32 mudX, s32 mudY, bool half)
{
    for (const Entity& portal : nav.Input().mIsAe ? NoneOf<Entity>() : world.mEntities)
    {
        if (portal.mKind == EntityKind::eBirdPortal && portal.mHalf == half && portal.mRescuePortal && AoRunsToPortalAlone(mudX, mudY, portal.CentreX(), AoPortalFloorY(nav, portal.CentreX(), portal.mY2, portal.mHalf)))
        {
            return true;
        }
    }
    return false;
}

// AO: whether a hello can be said to a Mudokon at cell `mud` from a cell of its floor out of the reach of a bird portal's doves (portalX1, portalY2): the
// cells RecruitTask::AoHelloCell tries, 1.5 to 2.5 cells either side of it on its own line, none of them nearer another Mudokon. Not where the portal is by it on a ledge with no room beyond.
bool Domain::AoHelloFree(const NavGraph& nav, const World& world, u32 mudId, s32 mud, bool half, s32 portalX1, s32 portalY2)
{
    const NavNode& m = nav.Nodes()[static_cast<std::size_t>(mud)];
    for (const s32 side : {-1, 1})
    {
        for (const s32 halfCells : {4, 3, 5})
        {
            const s32 n = nav.NodeAt(m.mX + side * halfCells * NavGraph::GridStep(half) / 2, m.mY, half, 8);
            if (n >= 0 && nav.Nodes()[static_cast<std::size_t>(n)].mLine == m.mLine && !nav.Nodes()[static_cast<std::size_t>(n)].mHazard && !nav.Nodes()[static_cast<std::size_t>(n)].mLow &&
                !AoDovesScared(nav.Nodes()[static_cast<std::size_t>(n)].mX, nav.Nodes()[static_cast<std::size_t>(n)].mY, portalX1, portalY2, half) &&
                RecruitTask::AoHelloBlocker(world, nav.Nodes()[static_cast<std::size_t>(n)].mX, nav.Nodes()[static_cast<std::size_t>(n)].mY, mudId) == 0)
            {
                return true;
            }
        }
    }
    return false;
}

bool Domain::AoGapCell(const NavGraph& nav, s32 node)
{
    if (nav.Input().mIsAe || node < 0)
    {
        return false;
    }
    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(node)];
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mTo == node && e.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX - n.mX) > 3 * NavGraph::GridStep(n.mHalf))
        {
            return true;
        }
    }
    return false;
}

// The cells of a bird portal's screen that don't scare its doves (AO BirdPortal::IsScaredAway), nearest the portal first
std::vector<s32> Domain::AoChantCells(const NavGraph& nav, s32 portalX1, s32 portalCentreX, s32 portalY2, bool half)
{
    std::vector<std::pair<s32, s32>> found;
    const s32 cam = nav.CameraOf(portalCentreX, portalY2 - 5);
    for (std::size_t k = 0; k < nav.Nodes().size(); k++)
    {
        const NavNode& c = nav.Nodes()[k];
        if (c.mHalf == half && !c.mRide && !c.mLow && !c.mHazard && c.mTrapDoor < 0 && nav.CameraOf(c.mX, c.mY - 5) == cam && !AoDovesScared(c.mX, c.mY, portalX1, portalY2, half))
        {
            found.push_back({std::abs(c.mX - portalCentreX) + std::abs(c.mY - portalY2), static_cast<s32>(k)});
        }
    }
    std::stable_sort(found.begin(), found.end());
    std::vector<s32> cells;
    for (const auto& f : found)
    {
        cells.push_back(f.second);
    }
    return cells;
}

s32 Domain::AoFollowerStop(const NavGraph& nav, s32 mudNode, s32 abeX)
{
    s32 at = mudNode;
    for (s32 guard = 0; guard < 400 && at >= 0; guard++)
    {
        const NavNode& here = nav.Nodes()[static_cast<std::size_t>(at)];
        const s32 cell = NavGraph::GridStep(here.mHalf);
        if (std::abs(here.mX - abeX) <= 2 * cell)
        {
            break;
        }
        const s32 dir = abeX < here.mX ? -1 : 1;
        s32 next = -1;
        for (s32 k = 0; k < here.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(here.mFirstEdge + k)];
            const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
            if (e.mKind == EdgeKind::eWalk && (to.mX - here.mX) * dir > 0 && !to.mRide && to.mTrapDoor < 0 && (next < 0 || std::abs(to.mX - here.mX) < std::abs(nav.Nodes()[static_cast<std::size_t>(next)].mX - here.mX)))
            {
                next = e.mTo;
            }
        }
        if (next < 0)
        {
            break;
        }
        at = next;
    }
    return at;
}

s32 Domain::AoPortalFloorY(const NavGraph& nav, s32 portalCentreX, s32 portalY2, bool half)
{
    const s32 on = nav.NodeAt(portalCentreX, portalY2, half, 30);
    return on >= 0 ? nav.Nodes()[static_cast<std::size_t>(on)].mY : portalY2;
}

s32 Domain::AoLeadByX(const NavGraph& nav, s32 mudNode, s32 portalX1, s32 portalCentreX, s32 portalY2, bool half, const std::function<bool(s32)>& abeWay)
{
    const s32 cam = nav.CameraOf(portalCentreX, portalY2 - 5);
    const std::vector<s32> cells = AoChantCells(nav, portalX1, portalCentreX, portalY2, half);
    for (const s32 c : cells)
    {
        // (the plain lead will do: a cell of the portal's own floor is clear, and he can get to it. Not one he has no way to:
        // the Paramonian Temple's path 2, Secret A, the portal's ledge as far out of his reach as the Mudokons' own)
        const NavNode& at = nav.Nodes()[static_cast<std::size_t>(c)];
        const s32 on = nav.NodeAt(portalCentreX, portalY2, half, 30);
        if (on >= 0 && at.mLine == nav.Nodes()[static_cast<std::size_t>(on)].mLine && (!abeWay || abeWay(c)))
        {
            return -1;
        }
    }
    const s32 mudLine = nav.Nodes()[static_cast<std::size_t>(mudNode)].mLine;
    // (the chant is long: from a cell out of every flying mine's reach over its whole lap, if the screen has one. The Scrabanian
    // Temple's path 6: chanted from 390,317 under the mines' lap, and hit.)
    const std::vector<BombCycle::Track> mines = nav.Input().mIsAe ? std::vector<BombCycle::Track>{} : BombCycle::Tracks(nav.Input());
    s32 first = -1;
    for (const bool level : {true, false})
    {
        for (const s32 c : cells)
        {
            const NavNode& at = nav.Nodes()[static_cast<std::size_t>(c)];
            if ((std::abs(at.mY - portalY2) < 30) != level || at.mLine == mudLine)
            {
                continue;
            }
            const s32 stop = AoFollowerStop(nav, mudNode, at.mX);
            const NavNode& s = nav.Nodes()[static_cast<std::size_t>(stop)];
            if (nav.CameraOf(s.mX, s.mY - 5) == cam && AoRunsToPortalAlone(s.mX, s.mY, portalCentreX, AoPortalFloorY(nav, portalCentreX, portalY2, half)) && (!abeWay || abeWay(c)))
            {
                if (mines.empty() || !BombCycle::TrackReaches(mines, at.mHalf, at.mX, at.mY, 14))
                {
                    return c;
                }
                first = first < 0 ? c : first;
            }
        }
    }
    return first;
}

// The way a follower steps off the end of its floor by the edge: -1 left, 1 right, 0 when the edge is none it steps off by
static s32 AoStepOffDir(const NavGraph& nav, const NavEdge& edge)
{
    if (edge.mKind != EdgeKind::eFall && edge.mKind != EdgeKind::eHoistDown)
    {
        return 0;
    }
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const s32 drop = (to.mY - from.mY) * (from.mHalf ? 2 : 1);
    // (one longer than 240 it lives through too, with the game's 240 forgiven: RuptureFarms' path 16, 795 down to 1174 a screen
    // down, "have your friend follow you down", AoScreenDropEdge)
    if (from.mHalf != to.mHalf || from.mRide || from.mTrapDoor >= 0 || to.mHazard || drop < 40 || !Domain::AoMudLivesDrop(to.mY - from.mY, from.mHalf) || edge.mHung || edge.mOnTrap >= 0)
    {
        return 0;
    }
    // (the last cell of its floor on a side: no cell of the floor a step on that way)
    const s32 cell = NavGraph::GridStep(from.mHalf);
    const auto last = [&nav, &from, cell](s32 dir)
    {
        const s32 next = nav.NodeAt(from.mX + dir * cell, from.mY, from.mHalf, 8);
        return next < 0 || nav.Nodes()[static_cast<std::size_t>(next)].mLine != from.mLine;
    };
    if (edge.mKind == EdgeKind::eFall)
    {
        const s32 dir = edge.mLeft ? -1 : 1;
        return last(dir) ? dir : 0;
    }
    return last(-1) == last(1) ? 0 : last(-1) ? -1 : 1;
}

bool Domain::AoFollowerStepsOff(const NavGraph& nav, const NavEdge& edge)
{
    return AoStepOffDir(nav, edge) != 0;
}

s32 Domain::AoCallDownCell(const NavGraph& nav, const NavEdge& edge)
{
    const s32 dir = AoStepOffDir(nav, edge);
    if (dir == 0)
    {
        return -1;
    }
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const s32 cell = NavGraph::GridStep(from.mHalf);
    // (it lands a step out from the end of its floor)
    const s32 landX = from.mX + dir * cell;
    // (and walked to from where it lands: not past a wall. RuptureFarms path 15's Secret B, the floor of 1172 that ends at
    // 5647 over 1275, walled at 5723: called from 5735, which he never got to, the follower stood at its end for good)
    const s32 land = nav.NodeAt(landX, to.mY, to.mHalf, cell / 2 + 1);
    std::vector<s32> walk;
    const auto walks = [](const NavEdge& e) -> s32
    { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; };
    for (const s32 k : {3, 2, 4})
    {
        const s32 n = nav.NodeAt(landX + dir * k * cell, to.mY, to.mHalf, 8);
        if (n >= 0 && nav.Nodes()[static_cast<std::size_t>(n)].mLine == to.mLine && !nav.Nodes()[static_cast<std::size_t>(n)].mHazard && !nav.Nodes()[static_cast<std::size_t>(n)].mLow &&
            (land < 0 || land == n || nav.FindPath(land, n, walks, walk)))
        {
            return n;
        }
    }
    // (none on the floor it lands on: one of the floor walked onto from there, over a shut trap door or a seam between two lines.
    // RuptureFarms' path 15, Secret A: #15016 at the end of the ledge of 1151..1476,1174 over the floor of 1127..1501,1278, whose
    // trap door of 1501..1525 is shut; the cells past it were on the floor of 1525..1899, and he waited there at 1614 for it to
    // come down by itself till it was back at its work, "the Mudokon keeps wandering off".)
    for (const s32 k : {3, 2, 4})
    {
        const s32 n = nav.NodeAt(landX + dir * k * cell, to.mY, to.mHalf, 8);
        if (land >= 0 && n >= 0 && n != land && nav.Nodes()[static_cast<std::size_t>(n)].mLine != to.mLine && !nav.Nodes()[static_cast<std::size_t>(n)].mHazard && !nav.Nodes()[static_cast<std::size_t>(n)].mLow &&
            nav.Nodes()[static_cast<std::size_t>(n)].mTrapDoor < 0 && !nav.Nodes()[static_cast<std::size_t>(n)].mRide && nav.FindPath(land, n, walks, walk) && static_cast<s32>(walk.size()) <= k + 1)
        {
            return n;
        }
    }
    return -1;
}

// Whether the cell at walks onto a cell of the line landLine (it is one, or a few walks along, over a shut trap door or a seam)
static bool AoWalksOntoLine(const NavGraph& nav, s32 at, s32 landLine)
{
    if (nav.Nodes()[static_cast<std::size_t>(at)].mLine == landLine)
    {
        return true;
    }
    std::vector<s32> way;
    return nav.FindPath(at, [&nav, landLine](s32 n)
                        { return nav.Nodes()[static_cast<std::size_t>(n)].mLine == landLine; },
                        [](const NavEdge& e) -> s32
                        { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; },
                        way) &&
           way.size() <= 4;
}

bool Domain::AoMudLivesDrop(s32 drop, bool half)
{
    const s32 counted = drop > 240 ? drop - 240 : drop;
    return counted < (half ? 90 : 180);
}

s32 Domain::AoWayDetour(const NavGraph& nav, const std::vector<s32>& way, s32 fromX, s32 toX)
{
    s32 travel = 0;
    for (const s32 k : way)
    {
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(k)];
        travel += std::abs(nav.Nodes()[static_cast<std::size_t>(e.mTo)].mX - nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX);
    }
    const s32 over = travel - std::abs(toX - fromX);
    return over > kWayDetourSlack ? over : 0;
}

s32 Domain::AoFollowerLandX(const NavGraph& nav, const NavEdge& edge)
{
    const s32 dir = AoStepOffDir(nav, edge);
    if (dir == 0)
    {
        return kNoLanding;
    }
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(edge.mTo)];
    // (off the end of its line, half a cell past its last cell, at its walk, a grid step in 9 frames, and on at that while it falls
    // with the game's 1.8 a frame more down each frame, both by its scale: AO Mudokon's Motion_1_WalkLoop, Motion_51_Fall)
    const double scale = from.mHalf ? 0.5 : 1.0;
    const double drop = static_cast<double>(to.mY - from.mY);
    s32 frames = 0;
    for (double fallen = 0.0, vy = 0.0; fallen < drop && frames < 200; frames++)
    {
        vy += 1.8 * scale;
        fallen += vy;
    }
    const double drift = NavGraph::GridStep(from.mHalf) / 9.0 * frames;
    return from.mX + dir * (NavGraph::GridStep(from.mHalf) / 2 + static_cast<s32>(drift + 0.5));
}

bool Domain::AoFollowerLandsOnBomb(const NavGraph& nav, const World& world, const NavEdge& edge)
{
    const s32 landX = AoFollowerLandX(nav, edge);
    if (landX == kNoLanding)
    {
        return false;
    }
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const s32 reach = to.mHalf ? kLandOnBomb / 2 : kLandOnBomb;
    for (const Entity& b : world.mEntities)
    {
        // (gone: a UXB that is off, or one blown; a mine's switch on: blown)
        if ((b.mKind != EntityKind::eMine && b.mKind != EntityKind::eUxb) || b.mGone || (b.mSwitch > 1 && world.Switch(b.mSwitch)) || b.mHalf != to.mHalf ||
            std::abs(b.mY2 - to.mY) > 30 || std::abs(b.CentreX() - landX) > reach)
        {
            continue;
        }
        return true;
    }
    return false;
}

s32 Domain::AoScreenDropEdge(const NavGraph& nav, s32 mudNode, s32 portalNode, const World* world)
{
    if (mudNode < 0 || portalNode < 0 || mudNode == portalNode)
    {
        return -1;
    }
    std::vector<s32> way;
    const auto walks = [&nav, world](const NavEdge& e) -> s32
    {
        if (nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mRide || nav.Nodes()[static_cast<std::size_t>(e.mTo)].mRide)
        {
            return -1;
        }
        // (off the end of its floor onto a mine where it lands, further out than his own fall: another end of that floor first. The
        // Stock Yards' path 2, #10007 off the east end of the ledge of 4649..5523,315 onto Mine#8014, dead three times, where #9006
        // goes off its west end)
        if ((e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown) && AoFollowerStepsOff(nav, e))
        {
            return e.mCost + (world && AoFollowerLandsOnBomb(nav, *world, e) ? kLandOnBombCost : 0);
        }
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eLift ? e.mCost : -1;
    };
    if (!nav.FindPath(mudNode, portalNode, walks, way))
    {
        return -1;
    }
    s32 line = nav.Nodes()[static_cast<std::size_t>(mudNode)].mLine;
    for (const s32 k : way)
    {
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(k)];
        const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
        const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
        // (walked on along the floors it walks, from one onto the next at the same height: the end it drops off is that of the
        // floor it has come to. The Rupture Farms return's path 16, #6002 from 5435,313 over onto the floor of 6304..6622 and
        // off its end into the hole down to 693: "Have him follow you to the trap door until he is next to the other Mudokon")
        if (e.mKind == EdgeKind::eWalk && (to.mLine == line || std::abs(to.mY - from.mY) * (from.mHalf ? 2 : 1) <= 10))
        {
            line = to.mLine;
            continue;
        }
        if ((e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown) && from.mLine == line && nav.CameraOf(from.mX, from.mY - 5) != nav.CameraOf(to.mX, to.mY - 5))
        {
            return k;
        }
        return -1;
    }
    return -1;
}

std::vector<bool> Domain::AoMudReach(const NavGraph& nav, s32 node)
{
    std::vector<bool> seen(nav.Nodes().size(), false);
    if (node < 0)
    {
        return seen;
    }
    std::vector<s32> open{node};
    seen[static_cast<std::size_t>(node)] = true;
    while (!open.empty())
    {
        const s32 at = open.back();
        open.pop_back();
        const NavNode& from = nav.Nodes()[static_cast<std::size_t>(at)];
        for (s32 k = 0; k < from.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(from.mFirstEdge + k)];
            if ((e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall) && !seen[static_cast<std::size_t>(e.mTo)])
            {
                seen[static_cast<std::size_t>(e.mTo)] = true;
                open.push_back(e.mTo);
            }
        }
    }
    return seen;
}

bool Domain::AoFarOnto(const NavGraph& nav, s32 from, s32 to)
{
    if (from < 0 || to < 0)
    {
        return false;
    }
    std::vector<s32> way;
    return !nav.FindPath(from, to, [](const NavEdge& e) -> s32
                         { return e.mCost; }, way) ||
           !NearWay(nav, way);
}

s32 Domain::AoScreenDropCallCell(const NavGraph& nav, const NavEdge& edge, const std::function<bool(s32)>& abeWay)
{
    const s32 dir = AoStepOffDir(nav, edge);
    if (dir == 0)
    {
        return -1;
    }
    const NavNode& end = nav.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const s32 cam = nav.CameraOf(end.mX, end.mY - 5);
    const s32 cell = NavGraph::GridStep(end.mHalf);
    std::vector<std::pair<s32, s32>> cells;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // (a cell or more on past the end: it walks to the end after his x, and stands there facing him; within a screen's height)
        if (n.mRide || n.mHalf != end.mHalf || n.mLine == end.mLine || n.mHazard || n.mLow || n.mTrapDoor >= 0 || (n.mX - end.mX) * dir < cell ||
            nav.CameraOf(n.mX, n.mY - 5) != cam || std::abs(n.mY - end.mY) > 240)
        {
            continue;
        }
        cells.push_back({std::abs(n.mX - end.mX) + 2 * std::abs(n.mY - end.mY), static_cast<s32>(i)});
    }
    std::sort(cells.begin(), cells.end());
    for (const auto& c : cells)
    {
        if (!abeWay || abeWay(c.second))
        {
            return c.second;
        }
    }
    // (none: the end itself, faced back at it, as when he hangs off the ledge and climbs back up ("hang from the ledge, climb
    // back up and say follow me"): it comes up to him, and a step a "Follow me" takes it to his x and on, off the end. At his
    // x it faces him while he faces the other way, BaseAnimatedWithPhysicsGameObject::VIsFacingMe.)
    if (!end.mHazard && !end.mLow && (!abeWay || abeWay(edge.mFrom)))
    {
        return edge.mFrom;
    }
    return -1;
}

s32 Domain::AoStepOffEdge(const NavGraph& nav, s32 x, s32 y, bool half, s32 landLine)
{
    const s32 at = nav.NodeAt(x, y, half, 30);
    if (at < 0)
    {
        return -1;
    }
    const s32 line = nav.Nodes()[static_cast<std::size_t>(at)].mLine;
    s32 best = -1;
    for (std::size_t k = 0; k < nav.Edges().size(); k++)
    {
        const NavEdge& e = nav.Edges()[k];
        if (nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mLine != line || !AoFollowerStepsOff(nav, e) || !AoWalksOntoLine(nav, e.mTo, landLine) || AoCallDownCell(nav, e) < 0)
        {
            continue;
        }
        // (a fall before a hoist down from the same cell: its way is known)
        if (best < 0 || (e.mKind == EdgeKind::eFall && nav.Edges()[static_cast<std::size_t>(best)].mKind != EdgeKind::eFall) ||
            (e.mKind == nav.Edges()[static_cast<std::size_t>(best)].mKind && std::abs(nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX - x) < std::abs(nav.Nodes()[static_cast<std::size_t>(nav.Edges()[static_cast<std::size_t>(best)].mFrom)].mX - x)))
        {
            best = static_cast<s32>(k);
        }
    }
    return best;
}

// The Slogs the map has asleep on the floor under a ledge at x,y, on its screen: a floor 40 to 200 below, within 200 of x
// AO: the Slogs asleep on the screen of a cell, within 640 pixels of it and within 250 of its height (up on a ledge or level), of its scale: a
// word to the Mudokon there wakes them (the word is heard on the screen: measured, awake 3 frames into a chant at 264 away).
std::vector<u32> Domain::AoSleepersNear(const World& world, s32 x, s32 y, bool half, s32 camW)
{
    std::vector<u32> out;
    const s32 scale = half ? 2 : 1;
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (!slog.mGone && slog.mHalf == half && std::abs(slog.mY2 - y) * scale <= 250 && std::abs(slog.CentreX() - x) * scale <= 640 && (camW <= 0 || slog.CentreX() / camW == x / camW))
        {
            out.push_back(slog.mId);
        }
    }
    return out;
}

std::vector<u32> Domain::AoSleepersUnder(const World& world, s32 x, s32 y, bool half, s32 camW)
{
    std::vector<u32> out;
    const s32 scale = half ? 2 : 1;
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        const s32 drop = (slog.mY2 - y) * scale;
        if (!slog.mGone && slog.mHalf == half && drop >= 40 && drop <= 200 && std::abs(slog.CentreX() - x) * scale <= 200 && (camW <= 0 || slog.CentreX() / camW == x / camW))
        {
            out.push_back(slog.mId);
        }
    }
    return out;
}

bool Domain::AoWayNeedsLift(const NavGraph& nav, s32 x, s32 y, bool half, s32 to)
{
    const s32 from = nav.NodeAt(x, y, half, 30);
    if (from < 0 || to < 0)
    {
        return false;
    }
    std::vector<s32> way;
    const NavGraph::EdgeCost noLift = [](const NavEdge& e)
    {
        return e.mKind == EdgeKind::eLift ? -1 : e.mCost;
    };
    if (nav.FindPath(from, to, noLift, way))
    {
        return false;
    }
    const NavGraph::EdgeCost any = [](const NavEdge& e)
    {
        return e.mCost;
    };
    return nav.FindPath(from, to, any, way);
}

bool Domain::AoMudBetween(const World& world, const Entity& a, const Entity& b)
{
    const s32 ax = a.mLive ? a.mLiveX : a.CentreX();
    const s32 bx = b.mLive ? b.mLiveX : b.CentreX();
    const s32 ay = a.mLive ? a.mLiveY : a.mY2;
    const s32 by = b.mLive ? b.mLiveY : b.mY2;
    for (const Entity& mud : world.mEntities)
    {
        const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
        const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
        if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mHalf == a.mHalf && std::abs(my - ay) <= 45 && std::abs(my - by) <= 45 && mx > std::min(ax, bx) && mx < std::max(ax, bx))
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
