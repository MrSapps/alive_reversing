#include "../Bot/World/GameSide.hpp"
#include "View.hpp"
#include "Line.hpp"
#include "PortalWay.hpp"
#include "../Collisions.hpp"
#include <algorithm>
#include <iterator>
#include <set>

// The map's ways from cell to cell as a line can take them: their order, never whether they are safe (the game says that).
namespace BotCore {

// The way over the kinds of edge a line can hold; an edge of another kind is a cost no way may reach
static const s32 kNoLine = 1000000; // search: a cost no way may reach through however many things (a tunnel of forty mines); what the map shuts costs as much (NavGraph::Shut)
// Over a thing that has to be gone first (NavEdge::mClear: a mine in the cell) while it is there, or an edge no start got past: after every way round it. Only the order: the game refuses
static const s32 kThroughAThing = 5000; // search: many times a walk
// Over a trap door that opens and shuts by itself: what its switch says now is no matter, it is another by the time he is there; a jump over it is better. Only the order
static const s32 kOpensByItself = 200; // search: more than a jump is dearer than a walk
// In among the doves of a portal: they are gone, and only a trip off the screen and back brings them again. Only the order, as above
static const s32 kScaresDoves = 400; // search: about the frames of that trip

// A roll where he can stand and walk between the same two cells is no way he needs: a roll is only for where he can not stand
// A wall stands between where he falls from and the cell the map has him land in: he comes down on this side of it
static bool FallsBeforeAWall(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const auto stands = [&](const Bot::NavLine& l) {
        const eLineTypes type = static_cast<eLineTypes>(l.mType);
        const bool wall = to.mHalf ? type == eLineTypes::eBackgroundWallLeft_5 || type == eLineTypes::eBackgroundWallRight_6 : type == eLineTypes::eWallLeft_1 || type == eLineTypes::eWallRight_2;
        return wall && std::min(from.mX, to.mX) < l.mX1 && l.mX1 < std::max(from.mX, to.mX) && std::min(l.mY1, l.mY2) < to.mY && to.mY <= std::max(l.mY1, l.mY2);
    };
    return edge.mKind == Bot::EdgeKind::eFall && std::any_of(map.Input().mLines.begin(), map.Input().mLines.end(), stands);
}

static const s32 kBeastComes = 9;    // search: the beast's walk to him when he calls it, for each cell
static const s32 kFramesOfACell = 6; // search: a runner's price of what he runs through, for each cell it covers: that of a walk edge
static const s32 kStop = 20;         // search: what a hop or a climb costs him more: he stops before it
static const s32 kPullsUp = 40;      // search: a running jump that ends with his hands on a ledge: he pulls himself up
static const s32 kOnFootIsDear = 4;  // search: what his own steps cost more in a way that keeps to the beast (Beast::Way::eRidesFar)
static const s32 kSpecialJump = 400; // search: the map's price of a jump that is only a way out of need (MapRunJumps.cpp): as it is. And what a jump at a run costs one who does not run

// By a run what he runs into and out of costs the ground it covers, and what he has to stop for costs the stop; the map's own prices are for one who stands
static s32 CostOf(const Bot::NavGraph& map, const Bot::NavEdge& edge, bool byRun)
{
    const s32 cells = std::abs(map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX - map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX) / Bot::NavGraph::GridStep(map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mHalf);
    // (who walks or sneaks does so to be there later, or not to be heard)
    const bool runs = !byRun && edge.mKind == Bot::EdgeKind::eRunJump && !map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide;
    if (!byRun || edge.mCost >= kSpecialJump)
    {
        return edge.mCost + (runs ? kSpecialJump : 0);
    }
    switch (edge.mKind)
    {
        case Bot::EdgeKind::eRunJump:
            return cells * kFramesOfACell + (edge.mFeature < 0 ? 0 : kPullsUp);
        case Bot::EdgeKind::eFall:
            return edge.mFeature < 0 ? cells * kFramesOfACell : edge.mCost;
        case Bot::EdgeKind::eHop:
        case Bot::EdgeKind::eHoistUp:
            return edge.mCost + kStop;
        default:
            return edge.mCost;
    }
}

enum Once : s32 // (NavGraph::Once: what is worked out once for an edge of the map)
{
    eWalksToo = 1,
    eFallsBeforeAWall = 2,
};

static bool WalksToo(const Bot::NavGraph& map, const Bot::NavEdge& roll)
{
    return map.Once(eWalksToo, static_cast<s32>(&roll - map.Edges().data()), [&]() {
        return std::any_of(map.Edges().begin(), map.Edges().end(), [&roll](const Bot::NavEdge& edge) { return edge.mKind == Bot::EdgeKind::eWalk && edge.mFrom == roll.mFrom && edge.mTo == roll.mTo; }) ? 1 : 0;
    }) != 0;
}

Bot::NavGraph::EdgeCost View::LineCost(bool byRun, bool overThings, Beast::Way beast) const
{
    const Bot::NavGraph& map = mMap;
    return [&map, gone = mGoneFeatures, doves = mDovesMind, dear = mDearEdges, byRun, overThings, beast, this](const Bot::NavEdge& edge) {
        // (on his own feet: nothing ridden but getting off)
        const bool ridden = edge.mKind == Bot::EdgeKind::eMount || (edge.mKind != Bot::EdgeKind::eDismount && map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide);
        // (a Slig walks, goes off a floor's end and rides a lift: Slig::Motion_39_OutToFall, Slig::OperateLift)
        const bool sligs = edge.mKind == Bot::EdgeKind::eWalk || edge.mKind == Bot::EdgeKind::eLift || (edge.mKind == Bot::EdgeKind::eFall && !edge.mHung);
        if ((ridden && beast == Beast::Way::eOnFoot) || (beast == Beast::Way::eSligs && !sligs))
        {
            return kNoLine;
        }
        const bool isDear = std::find(dear.begin(), dear.end(), static_cast<s32>(&edge - map.Edges().data())) != dear.end(); // (no start got past it)
        // (on to the beast where it can come to him by itself: on the stretch of floor it stands on)
        if (edge.mKind == Bot::EdgeKind::eMount)
        {
            const s32 cells = mBeast.mCell < 0 ? 0 : std::abs(map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX - map.Nodes()[static_cast<std::size_t>(mBeast.mCell)].mX) / Bot::NavGraph::GridStep(false);
            return beast == Beast::Way::eAnywhere || mBeast.ComesTo(map, edge.mFrom) ? edge.mCost + cells * kBeastComes + (isDear ? kThroughAThing : 0) : kNoLine;
        }
        const u32 portal = edge.mKind == Bot::EdgeKind::ePortal ? map.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mId : 0;
        if (portal != 0 && !PortalWay::Taken(map, edge, IsTrue(PortalOpen(portal))))
        {
            // (its doves mind him wherever he could hop in from: a way once it is open, and that is done from elsewhere)
            return PortalWay::Taken(map, edge, true) && !CellsOf({PlaceKind::eChantFar, portal}).empty() ? kThroughAThing : kNoLine;
        }
        if (edge.mKind == Bot::EdgeKind::ePortal && PortalWay::ThingBefore(map, edge, gone) >= 0)
        {
            return overThings ? kThroughAThing : kNoLine;
        }
        if (GoesElsewhereNow(edge) || LiftIsAway(edge) || DoorIsShut(edge) || GateIsShut(edge) || PortalIsNotThere(edge))
        {
            return overThings ? kThroughAThing : kNoLine;
        }
        if (edge.mKind == Bot::EdgeKind::eRoll && WalksToo(map, edge))
        {
            return kNoLine;
        }
        // (an electric wall that is on, a trap door that is not the way the edge needs it: the switch says it now)
        s32 switchId = 0;
        s32 value = 0;
        const s32 door = map.Nodes()[static_cast<std::size_t>(edge.mTo)].mTrapDoor;
        const bool cycles = edge.mKind == Bot::EdgeKind::eWalk && door >= 0 && map.Input().mFeatures[static_cast<std::size_t>(door)].mCycles;
        const bool shut = !cycles && edge.mClear < 0 && BarrierOf(edge, switchId, value) && !IsTrue(SwitchIs(switchId, value));
        const bool through = shut || (edge.mClear >= 0 && std::find(gone.begin(), gone.end(), edge.mClear) == gone.end()) || (edge.mKind == Bot::EdgeKind::eFall && !map.HasShown(static_cast<s32>(&edge - map.Edges().data())) && map.Once(eFallsBeforeAWall, static_cast<s32>(&edge - map.Edges().data()), [&]() { return FallsBeforeAWall(map, edge) ? 1 : 0; }) != 0) || isDear;
        const bool scares = !doves.empty() && doves[static_cast<std::size_t>(edge.mTo)] && !doves[static_cast<std::size_t>(edge.mFrom)];
        const s32 cost = CostOf(map, edge, byRun) + (through ? kThroughAThing : 0) + (scares ? kScaresDoves : 0) + (cycles ? kOpensByItself : 0);
        return EdgeInLines(edge) ? cost * (beast == Beast::Way::eRidesFar && !ridden ? kOnFootIsDear : 1) : kNoLine;
    };
}

// The solid barriers (a slam door: it kills nobody and stops who walks into it, so no try names it; the map does) that their switches keep shut on the
// map's way from a cell to the nearest of others: for each the switch fact that opens it
Facts View::ShutGatesOn(Cell from, const std::vector<Cell>& to) const
{
    Facts open;
    std::vector<s32> edges;
    const auto there = [&to](s32 node) { return std::find(to.begin(), to.end(), node) != to.end(); };
    // (the way of one that follows: it walks, falls off a floor's end and rides; it jumps nothing, so no jump over the gate is its way round it)
    const Bot::NavGraph::EdgeCost any = LineCost(false, true);
    const auto follows = [&any](const Bot::NavEdge& edge) {
        const bool goes = edge.mKind == Bot::EdgeKind::eWalk || edge.mKind == Bot::EdgeKind::eFall || edge.mKind == Bot::EdgeKind::eLift || (edge.mKind == Bot::EdgeKind::eRoll && !Bot::GameSide::Now().MudokonsStopAtLowCeilings());
        return goes ? any(edge) : kNoLine;
    };
    s32 total = 0;
    if (from < 0 || !mMap.FindPath(from, there, follows, edges, &total) || total >= kNoLine)
    {
        return open;
    }
    for (const s32 at : edges)
    {
        const Bot::NavEdge& edge = mMap.Edges()[static_cast<std::size_t>(at)];
        s32 switchId = 0;
        s32 value = 0;
        if (GateIsShut(edge) && BarrierOf(edge, switchId, value))
        {
            open.push_back(SwitchIs(switchId, value));
        }
    }
    return open;
}

bool View::GoesThroughAThing(s32 frames)
{
    return frames >= kThroughAThing;
}

std::vector<s32> View::ThingsBefore(Cell from, const std::vector<Cell>& to, bool trapDoors) const
{
    std::vector<s32> edges;
    std::vector<s32> things;
    const auto there = [&to](s32 node) { return std::find(to.begin(), to.end(), node) != to.end(); };
    if (from >= 0 && mMap.FindPath(from, there, LineCost(false, true), edges))
    {
        for (const s32 at : edges)
        {
            const Bot::NavEdge& edge = mMap.Edges()[static_cast<std::size_t>(at)];
            const s32 thing = PortalIsNotThere(edge) ? edge.mFeature : edge.mKind == Bot::EdgeKind::ePortal ? PortalWay::ThingBefore(mMap, edge, mGoneFeatures) : GoesElsewhereNow(edge) ? edge.mWell : edge.mKind == Bot::EdgeKind::eDoor && edge.mClear >= 0 && !IsGone(edge.mClear) ? edge.mClear : DoorIsShut(edge) || GateIsShut(edge, trapDoors) ? edge.mFeature : LiftIsAway(edge) ? (edge.mShaft >= 0 ? edge.mShaft : LiftStopOf(edge)) : -1;
            if (thing >= 0)
            {
                things.push_back(thing);
            }
        }
    }
    return things;
}

bool View::WayWantsTheBeast(Cell from, const std::vector<Cell>& to) const
{
    std::vector<s32> edges;
    s32 total = 0;
    const auto there = [&to](s32 node) { return std::find(to.begin(), to.end(), node) != to.end(); };
    const bool now = from >= 0 && mMap.FindPath(from, there, LineCost(), edges, &total) && total < kNoLine;
    return from >= 0 && !now && mMap.FindPath(from, there, LineCost(false, false, Beast::Way::eAnywhere), edges, &total) && total < kNoLine;
}

s32 View::WalkFrames(Cell from, Cell to) const
{
    s32 total = 0;
    std::vector<s32> edges;
    return mMap.FindPath(from, to, LineCost(), edges, &total) && total < kNoLine ? total : -1;
}

// (FindPath calls the goal as it comes to a cell for good, and the cost for the edges out of it next: what it has there is what is kept here)
std::vector<s32> View::FramesFrom(Cell from) const
{
    std::vector<s32> best(from < 0 ? 0 : mMap.Nodes().size(), kNoLine);
    const Bot::NavGraph::EdgeCost cost = LineCost();
    std::vector<s32> edges;
    mMap.FindPath(from, [&](s32 cell) { best[static_cast<std::size_t>(cell)] = cell == from ? 0 : best[static_cast<std::size_t>(cell)]; return false; }, [&](const Bot::NavEdge& edge) {
        const s32 one = cost(edge);
        s32& to = best[static_cast<std::size_t>(edge.mTo)];
        to = one < 0 ? to : std::min(to, best[static_cast<std::size_t>(edge.mFrom)] + one);
        return one; }, edges);
    std::replace_if(best.begin(), best.end(), [](s32 frames) { return frames >= kNoLine; }, -1);
    return best;
}

std::vector<s32> View::WayEdges(Cell from, Cell to, bool byRun, bool onFoot) const
{
    std::vector<s32> edges;
    s32 total = 0;
    if (!mMap.FindPath(from, to, LineCost(byRun, false, onFoot ? Beast::Way::eOnFoot : Beast::Way::eAsItIs), edges, &total) || total >= kNoLine)
    {
        edges.clear();
    }
    // Off the beast and then over a gap on his own feet: it would have carried him over, and it is left behind. The way that rides as far as it can instead
    bool off = false;
    bool jumps = false;
    for (const s32 at : edges)
    {
        const Bot::EdgeKind kind = mMap.Edges()[static_cast<std::size_t>(at)].mKind;
        off = off || kind == Bot::EdgeKind::eDismount;
        jumps = jumps || (off && (kind == Bot::EdgeKind::eRunJump || kind == Bot::EdgeKind::eHop));
    }
    std::vector<s32> ridden;
    return jumps && mMap.FindPath(from, to, LineCost(byRun, false, Beast::Way::eRidesFar), ridden, &total) && total < kNoLine ? ridden : edges;
}

std::vector<s32> View::SligsWay(Cell from, Cell to) const
{
    std::vector<s32> edges;
    s32 total = 0;
    return mMap.FindPath(from, to, LineCost(false, false, Beast::Way::eSligs), edges, &total) && total < kNoLine ? edges : std::vector<s32>();
}

bool View::WalksTo(const Sligger& slig, Place place) const
{
    const std::vector<Cell> cells = CellsOf(place);
    std::vector<s32> edges;
    s32 total = 0;
    const auto there = [&cells](s32 node) { return std::find(cells.begin(), cells.end(), node) != cells.end(); };
    return slig.mFloorCell >= 0 && mMap.FindPath(slig.mFloorCell, there, LineCost(false, false, Beast::Way::eSligs), edges, &total) && total < kNoLine;
}

// Those of the cells from which the way to the nearest of the others (as WayEdges takes it) passes no cell that spoils it: one search back from all of them
std::vector<Cell> View::WithAClearWay(const std::vector<Cell>& cells, const std::vector<Cell>& to, const std::function<bool(Cell)>& spoils) const
{
    const Bot::NavGraph::EdgeCost cost = LineCost();
    std::vector<std::vector<const Bot::NavEdge*>> into(mMap.Nodes().size());
    for (const Bot::NavEdge& edge : mMap.Edges())
    {
        into[static_cast<std::size_t>(edge.mTo)].push_back(&edge);
    }
    std::vector<s32> frames(mMap.Nodes().size(), kNoLine);
    std::vector<bool> clear(mMap.Nodes().size(), false);
    std::set<std::pair<s32, Cell>> open;
    for (const Cell cell : to)
    {
        frames[static_cast<std::size_t>(cell)] = 0;
        clear[static_cast<std::size_t>(cell)] = !spoils(cell);
        open.insert({0, cell});
    }
    while (!open.empty())
    {
        const auto [soFar, at] = *open.begin();
        open.erase(open.begin());
        for (const Bot::NavEdge* pEdge : into[static_cast<std::size_t>(at)])
        {
            const std::size_t from = static_cast<std::size_t>(pEdge->mFrom);
            const s32 total = soFar + cost(*pEdge);
            if (total < frames[from])
            {
                open.erase({frames[from], pEdge->mFrom});
                frames[from] = total;
                clear[from] = clear[static_cast<std::size_t>(at)] && !spoils(pEdge->mFrom);
                open.insert({total, pEdge->mFrom});
            }
        }
    }
    std::vector<Cell> found;
    std::copy_if(cells.begin(), cells.end(), std::back_inserter(found), [&clear](Cell cell) { return clear[static_cast<std::size_t>(cell)]; });
    return found;
}

bool View::BarrierOf(const Bot::NavEdge& edge, s32& switchId, s32& value) const
{
    return mMap.Condition(edge, &switchId, &value);
}

} // namespace BotCore
