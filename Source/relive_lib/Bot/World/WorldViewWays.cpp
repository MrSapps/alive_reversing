#include "GameSide.hpp"
#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "../Moves/Line.hpp"
#include "../Moves/PortalWay.hpp"
#include "../Planner/Prices.hpp"
#include "../../Collisions.hpp"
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

// A wall stands between where he falls from and the cell the map reckons he lands in: he comes down on this side of it. Not one under his own floor's end (a step's)
static bool FallsBeforeAWall(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const Bot::NavLine& floor = map.Input().mLines[static_cast<std::size_t>(std::max(from.mLine, 0))];
    const auto stands = [&](const Bot::NavLine& l) {
        const bool wall = l.mType == static_cast<s32>(to.mHalf ? eLineTypes::eBackgroundWallLeft_5 : eLineTypes::eWallLeft_1) || l.mType == static_cast<s32>(to.mHalf ? eLineTypes::eBackgroundWallRight_6 : eLineTypes::eWallRight_2);
        const bool under = std::min(l.mY1, l.mY2) >= from.mY && std::min(floor.mX1, floor.mX2) <= l.mX1 && l.mX1 <= std::max(floor.mX1, floor.mX2);
        return wall && !under && std::min(from.mX, to.mX) < l.mX1 && l.mX1 < std::max(from.mX, to.mX) && std::min(l.mY1, l.mY2) < to.mY && to.mY <= std::max(l.mY1, l.mY2);
    };
    return edge.mKind == Bot::EdgeKind::eFall && !edge.mMeasured && std::any_of(map.Input().mLines.begin(), map.Input().mLines.end(), stands);
}

static const s32 kBeastComes = 9;    // search: the beast's walk to him when he calls it, for each cell
static const s32 kOnFootIsDear = 4;  // search: what his own steps cost more in a way that keeps to the beast (Beast::Way::eRidesFar)

// A roll where he can stand and walk between the same two cells is no way he needs: a roll is only for where he can not stand
static bool WalksToo(const Bot::NavGraph& map, const Bot::NavEdge& roll)
{
    return map.Once(Bot::NavGraph::Known::eWalksToo, static_cast<s32>(&roll - map.Edges().data()), [&]() {
        return std::any_of(map.Edges().begin(), map.Edges().end(), [&roll](const Bot::NavEdge& edge) { return edge.mKind == Bot::EdgeKind::eWalk && edge.mFrom == roll.mFrom && edge.mTo == roll.mTo; }) ? 1 : 0;
    }) != 0;
}

Bot::NavGraph::EdgeCost WorldView::LineCost(bool byRun, bool overThings, Beast::Way beast) const
{
    const Bot::NavGraph& map = mMap;
    return [&map, gone = mGoneFeatures, doves = mDovesMind, dear = mDearEdges, byRun, overThings, beast, this](const Bot::NavEdge& edge) {
        // (on his own feet: nothing ridden but getting off)
        const bool ridden = edge.mKind == Bot::EdgeKind::eMount || (edge.mKind != Bot::EdgeKind::eDismount && map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide);
        // (a Slig walks, goes off a floor's end and rides a lift: Slig::Motion_39_OutToFall, Slig::OperateLift; a plate that anyone sets off teleports it too)
        const bool sligs = edge.mKind == Bot::EdgeKind::eWalk || edge.mKind == Bot::EdgeKind::eLift || edge.mByAnyone || (edge.mKind == Bot::EdgeKind::eFall && !edge.mHung);
        // (nor, where the jumps were measured, is a run of two his: he stops where the first comes down, and the second is an edge of its own: RunJumpOf)
        if ((ridden && beast == Beast::Way::eOnFoot) || (!ridden && edge.mX2 != 0 && map.Input().mMeasured) || (beast == Beast::Way::eSligs && !sligs))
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
        const bool shut = !cycles && BarrierOf(edge, switchId, value) && !IsTrue(SwitchIs(switchId, value));
        const bool through = shut || (edge.mClear >= 0 && std::find(gone.begin(), gone.end(), edge.mClear) == gone.end()) || (edge.mKind == Bot::EdgeKind::eFall && !map.HasShown(static_cast<s32>(&edge - map.Edges().data())) && map.Once(Bot::NavGraph::Known::eFallsBeforeAWall, static_cast<s32>(&edge - map.Edges().data()), [&]() { return FallsBeforeAWall(map, edge) ? 1 : 0; }) != 0) || isDear;
        const bool scares = !doves.empty() && doves[static_cast<std::size_t>(edge.mTo)] && !doves[static_cast<std::size_t>(edge.mFrom)];
        const s32 cost = Prices::Of(map, edge, byRun) + (edge.MinesBeside(gone) + (through ? 1 : 0)) * kThroughAThing + (scares ? kScaresDoves : 0) + (cycles ? kOpensByItself : 0);
        return EdgeInLines(edge) ? cost * (beast == Beast::Way::eRidesFar && !ridden ? kOnFootIsDear : 1) : kNoLine;
    };
}

// The solid barriers (a slam door: it kills nobody and stops who walks into it, so no try names it; the map does) that their switches keep shut on the
// map's way from a cell to the nearest of others: for each the switch fact that opens it
Facts WorldView::ShutGatesOn(Cell from, const std::vector<Cell>& to) const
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

bool WorldView::GoesThroughAThing(s32 frames)
{
    return frames >= kThroughAThing;
}

// NavGraph::FindPath, and the lifts he rides on that way leave it open. (An edge knows only where they stand now)
bool WorldView::FindWay(Cell from, const std::function<bool(s32)>& there, const Bot::NavGraph::EdgeCost& cost, std::vector<s32>& edges, s32& total) const
{
    std::vector<s32> shut;
    const auto open = [&](const Bot::NavEdge& edge) { return std::find(shut.begin(), shut.end(), static_cast<s32>(&edge - mMap.Edges().data())) != shut.end() ? -1 : cost(edge); };
    while (from >= 0 && mMap.FindPath(from, there, open, edges, &total))
    {
        const s32 falls = FallsWhereHeRodeTo(mMap, edges);
        if (falls < 0)
        {
            return true;
        }
        shut.push_back(falls);
    }
    return false;
}

std::vector<s32> WorldView::ThingsBefore(Cell from, const std::vector<Cell>& to, bool trapDoors) const
{
    std::vector<s32> edges;
    std::vector<s32> things;
    const auto there = [&to](s32 node) { return std::find(to.begin(), to.end(), node) != to.end(); };
    s32 total = 0;
    if (FindWay(from, there, LineCost(false, true), edges, total))
    {
        for (const s32 at : edges)
        {
            const Bot::NavEdge& edge = mMap.Edges()[static_cast<std::size_t>(at)];
            const s32 thing = PortalIsNotThere(edge) ? edge.mFeature : edge.mKind == Bot::EdgeKind::ePortal ? PortalWay::ThingBefore(mMap, edge, mGoneFeatures) : GoesElsewhereNow(edge) ? edge.mWell : edge.mKind == Bot::EdgeKind::eDoor && edge.mClear >= 0 && !IsGone(edge.mClear) ? edge.mClear : GateIsShut(edge, trapDoors) ? (trapDoors ? edge.GateOn() : edge.mFeature) : DoorIsShut(edge) ? edge.mFeature : LiftIsAway(edge) ? (edge.mShaft >= 0 ? edge.mShaft : LiftStopOf(edge)) : -1;
            if (thing >= 0)
            {
                things.push_back(thing);
            }
        }
    }
    return things;
}

// The first on the cheapest way, then the first on the cheapest way without that one, until no way is left that has another
std::vector<s32> WorldView::WallsOnEveryWay(Cell from, const std::vector<Cell>& to) const
{
    std::vector<s32> walls;
    const auto there = [&to](s32 node) { return std::find(to.begin(), to.end(), node) != to.end(); };
    const auto round = [&, cost = LineCost()](const Bot::NavEdge& edge) { return std::count(walls.begin(), walls.end(), WallThatIsOn(edge)) != 0 ? kNoLine : cost(edge); };
    for (std::size_t known = 1; from >= 0 && known != walls.size();)
    {
        known = walls.size();
        s32 total = 0;
        std::vector<s32> edges;
        const bool goes = mMap.FindPath(from, there, round, edges, &total) && total < kNoLine;
        for (std::size_t i = 0; goes && walls.size() == known && i < edges.size(); i++)
        {
            const s32 wall = WallThatIsOn(mMap.Edges()[static_cast<std::size_t>(edges[i])]);
            walls.insert(walls.end(), wall >= 0 ? 1 : 0, wall);
        }
    }
    return walls;
}

bool WorldView::WayWantsTheBeast(Cell from, const std::vector<Cell>& to) const
{
    std::vector<s32> edges;
    s32 total = 0;
    const auto there = [&to](s32 node) { return std::find(to.begin(), to.end(), node) != to.end(); };
    const bool now = from >= 0 && mMap.FindPath(from, there, LineCost(), edges, &total) && total < kNoLine;
    return from >= 0 && !now && mMap.FindPath(from, there, LineCost(false, false, Beast::Way::eAnywhere), edges, &total) && total < kNoLine;
}

s32 WorldView::WalkFrames(Cell from, Cell to) const
{
    s32 total = 0;
    std::vector<s32> edges;
    return mMap.FindPath(from, to, LineCost(), edges, &total) && total < kNoLine ? total : -1;
}

std::vector<s32> WorldView::FramesFrom(Cell from) const
{
    std::vector<s32> frames = from < 0 ? std::vector<s32>() : mMap.CostsFrom(from, LineCost());
    std::replace_if(frames.begin(), frames.end(), [](s32 cost) { return cost >= kNoLine; }, -1);
    return frames;
}

std::vector<s32> WorldView::WayEdges(Cell from, Cell to, bool byRun, bool onFoot, bool overThings) const
{
    std::vector<s32> edges;
    s32 total = 0;
    const auto there = [to](s32 node) { return node == to; };
    const bool goes = FindWay(from, there, LineCost(byRun, overThings, onFoot ? Beast::Way::eOnFoot : Beast::Way::eAsItIs), edges, total) && total < kNoLine;
    goes ? void() : edges.clear();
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
    return jumps && FindWay(from, there, LineCost(byRun, false, Beast::Way::eRidesFar), ridden, total) && total < kNoLine ? ridden : edges;
}

std::vector<s32> WorldView::SligsWay(Cell from, Cell to) const
{
    std::vector<s32> edges;
    s32 total = 0;
    return mMap.FindPath(from, to, LineCost(false, false, Beast::Way::eSligs), edges, &total) && total < kNoLine ? edges : std::vector<s32>();
}

bool WorldView::WalksTo(const Sligger& slig, Place place) const
{
    const std::vector<Cell> cells = CellsOf(place);
    std::vector<s32> edges;
    s32 total = 0;
    const auto there = [&cells](s32 node) { return std::find(cells.begin(), cells.end(), node) != cells.end(); };
    return slig.mFloorCell >= 0 && mMap.FindPath(slig.mFloorCell, there, LineCost(false, false, Beast::Way::eSligs), edges, &total) && total < kNoLine;
}

// Those of the cells from which the way to the nearest of the others (as WayEdges takes it) passes no cell that spoils it: one search back from all of them
std::vector<Cell> WorldView::WithAClearWay(const std::vector<Cell>& cells, const std::vector<Cell>& to, const std::function<bool(Cell)>& spoils) const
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

bool WorldView::BarrierOf(const Bot::NavEdge& edge, s32& switchId, s32& value) const
{
    const bool gone = edge.mFeature >= 0 && mMap.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mSolid && IsGone(edge.mFeature); // (a gate that went as it opened)
    return !gone && mMap.Condition(edge, &switchId, &value, false);
}

} // namespace BotCore
