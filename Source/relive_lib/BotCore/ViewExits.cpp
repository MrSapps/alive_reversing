#include "PortalWay.hpp"
#include "ViewPlaces.hpp"
#include <algorithm>

// Where a way out of the path is taken from, and the doors, gates and wells inside it that their switches keep shut
namespace BotCore {

// Where he stands to leave: at a door its own cell. An exit that is walked through takes him while he is still walking to a cell inside it, so nobody ever
// stands there: it is the nearest cell on each side of it, on its floor (its own cell if the floor has no other)
static std::vector<Cell> ExitCells(const Bot::NavGraph& map, std::size_t index)
{
    const Bot::NavExit& exit = map.Exits()[index];
    const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
    const auto& nodes = map.Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(exit.mNode)];
    if (way.mKind == Bot::FeatureKind::ePortal)
    {
        return PortalWay::CellsToLeaveFrom(map, static_cast<s32>(index));
    }
    if (way.mKind != Bot::FeatureKind::ePathExit)
    {
        return {exit.mNode};
    }
    Cell before = -1;
    Cell after = -1;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Bot::NavNode& node = nodes[i];
        if (node.mLine != at.mLine || node.mHalf != at.mHalf || node.mRide != at.mRide || static_cast<Cell>(i) == exit.mNode)
        {
            continue;
        }
        if (node.mX < std::min(way.mX1, at.mX) && (before < 0 || node.mX > nodes[static_cast<std::size_t>(before)].mX))
        {
            before = static_cast<Cell>(i);
        }
        if (node.mX > std::max(way.mX2, at.mX) && (after < 0 || node.mX < nodes[static_cast<std::size_t>(after)].mX))
        {
            after = static_cast<Cell>(i);
        }
    }
    std::vector<Cell> cells;
    for (const Cell cell : {before, after})
    {
        if (cell >= 0)
        {
            cells.push_back(cell);
        }
    }
    return cells.empty() ? std::vector<Cell>{exit.mNode} : cells;
}

// An exit that is walked through is ridden through too (the map has it again for the riding cells): its place is both, and the beast comes along
std::vector<Cell> CellsOfAnExit(const Bot::NavGraph& map, std::size_t index)
{
    const Bot::NavExit& exit = map.Exits()[index];
    std::vector<Cell> cells = ExitCells(map, index);
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const Bot::NavExit& other = map.Exits()[i];
        if (other.mFeature == exit.mFeature && other.mNode >= 0 && other.mNode != exit.mNode && map.Nodes()[static_cast<std::size_t>(other.mNode)].mRide)
        {
            const std::vector<Cell> ridden = ExitCells(map, i);
            cells.insert(cells.end(), ridden.begin(), ridden.end());
        }
    }
    return cells;
}

// A well that leads there only with its switch the other way
bool View::GoesElsewhereNow(const Bot::NavEdge& edge) const
{
    s32 switchId = 0;
    s32 value = 0;
    return edge.mWell >= 0 && edge.mWhen >= 0 && BarrierOf(edge, switchId, value) && switchId > 1 && !IsTrue(SwitchIs(switchId, value));
}

// A door inside the path that its switch keeps shut: it kills nobody, so no try names it; the map does. (A mine in its cell is what bars that way, not the door: ThingsBefore)
bool View::DoorIsShut(const Bot::NavEdge& edge) const
{
    s32 switchId = 0;
    s32 value = 0;
    return edge.mKind == Bot::EdgeKind::eDoor && edge.mClear < 0 && BarrierOf(edge, switchId, value) && !IsTrue(SwitchIs(switchId, value));
}

// A bird portal that a switch makes (a hand stone's: Path_BirdPortal::mCreatePortalSwitchId) and has not made yet: no chant opens it, so no try names it
bool View::PortalIsNotThere(const Bot::NavEdge& edge) const
{
    s32 switchId = 0;
    s32 value = 0;
    return edge.mKind == Bot::EdgeKind::ePortal && edge.mFeature >= 0 && BarrierOf(edge, switchId, value) && !IsTrue(SwitchIs(switchId, value));
}

// On the floor he goes along, or in the way of the jump: it stands from the floor up, so nobody jumps over it
s32 View::WallThatIsOn(const Bot::NavEdge& edge) const
{
    const Bot::NavNode& from = mMap.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& to = mMap.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const bool along = edge.mKind == Bot::EdgeKind::eWalk || edge.mKind == Bot::EdgeKind::eRoll || edge.mKind == Bot::EdgeKind::eHop || edge.mKind == Bot::EdgeKind::eRunJump;
    for (const s32 at : along ? mMap.BarriersBetween(from.mX, to.mX, to.mY, to.mHalf) : std::vector<s32>())
    {
        const Bot::NavFeature& wall = mMap.Input().mFeatures[static_cast<std::size_t>(at)];
        if (wall.mBeam && wall.mSwitch > 1 && !IsTrue(SwitchIs(wall.mSwitch, wall.mStartClosed ? 1 : 0)))
        {
            return at;
        }
    }
    // (through a trap door while its switch keeps it shut: he stands on it, and no try can say what holds him)
    s32 switchId = 0;
    s32 value = 0;
    const bool trap = edge.mKind == Bot::EdgeKind::eFall && edge.mFeature >= 0 && mMap.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mKind == Bot::FeatureKind::eTrapDoor;
    return trap && !mMap.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mCycles && BarrierOf(edge, switchId, value) && switchId > 1 && !IsTrue(SwitchIs(switchId, value)) ? edge.mFeature : -1;
}

// A door on the map's way there, from where he is, takes away what he has to throw (the game: Abe's Motion_114_DoorEnter)
bool View::LosesThrowables(Place place) const
{
    const std::vector<Bot::NavFeature>& things = mMap.Input().mFeatures;
    const auto takes = [](const Bot::NavFeature& door) { return door.mTakesThrowables; };
    const Cell here = CellOf(Who::Abe());
    if (here < 0 || std::none_of(things.begin(), things.end(), takes)) // (one search of the map for each place is dear)
    {
        return false;
    }
    const std::vector<Cell> cells = CellsOf(place);
    const std::vector<s32> way = cells.empty() ? std::vector<s32>() : WayEdges(here, cells[0]);
    return std::any_of(way.begin(), way.end(), [&](s32 at) {
        const Bot::NavEdge& edge = mMap.Edges()[static_cast<std::size_t>(at)];
        return edge.mKind == Bot::EdgeKind::eDoor && edge.mFeature >= 0 && takes(things[static_cast<std::size_t>(edge.mFeature)]);
    });
}

// A solid barrier (a slam door) that its switch keeps shut: like the door it kills nobody, he only walks into it, so no try names it; the map does
// (trapDoors: a trap door that is not as the way needs it, open or shut, too)
bool View::GateIsShut(const Bot::NavEdge& edge, bool trapDoors) const
{
    s32 switchId = 0;
    s32 value = 0;
    const Bot::NavFeature* thing = edge.mClear < 0 && edge.mFeature >= 0 ? &mMap.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)] : nullptr;
    const bool solid = thing && (thing->mSolid || (trapDoors && thing->mKind == Bot::FeatureKind::eTrapDoor));
    return solid && BarrierOf(edge, switchId, value) && switchId > 1 && !IsTrue(SwitchIs(switchId, value));
}

} // namespace BotCore
