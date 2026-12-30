#include "../Moves/PortalWay.hpp"
#include "WorldViewPlaces.hpp"
#include <algorithm>
#include <iterator>

// Where a way out of the path is taken from, and the doors, gates and wells inside it that their switches keep shut
namespace BotCore {

// Where he stands to leave: at a door its own cell. An exit that is walked through takes him while he is still walking to a cell inside it, so nobody ever
// stands there: it is the nearest cell on each side of it, on its floor (its own cell if the floor has no other)
// (one that is ridden through too the map has again for the riding cells: each is a way out of its own, Owner::FirstOf)
std::vector<Cell> CellsOfAnExit(const Bot::NavGraph& map, std::size_t index)
{
    const Bot::NavExit& exit = map.Exits()[index];
    const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
    const auto& nodes = map.Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(exit.mNode)];
    if (way.mKind == Bot::FeatureKind::ePortal)
    {
        return PortalWay::CellsToHopOutFrom(map, static_cast<s32>(index));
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

// A well that leads there only with its switch the other way
bool WorldView::GoesElsewhereNow(const Bot::NavEdge& edge) const
{
    s32 switchId = 0;
    s32 value = 0;
    return edge.mWell >= 0 && edge.mWhen >= 0 && BarrierOf(edge, switchId, value) && switchId > 1 && !IsTrue(SwitchIs(switchId, value));
}

// A door inside the path that its switch keeps shut: it kills nobody, so no try names it; the map does. (A mine in its cell is what bars that way, not the door: ThingsBefore)
bool WorldView::DoorIsShut(const Bot::NavEdge& edge) const
{
    s32 switchId = 0;
    s32 value = 0;
    return edge.mKind == Bot::EdgeKind::eDoor && (edge.mClear < 0 || IsGone(edge.mClear)) && BarrierOf(edge, switchId, value) && !IsTrue(SwitchIs(switchId, value));
}

// A bird portal that a switch makes (a hand stone's: Path_BirdPortal::mCreatePortalSwitchId) and has not made yet: no chant opens it, so no try names it
bool WorldView::PortalIsNotThere(const Bot::NavEdge& edge) const
{
    // (its own switch: what else the edge waits for, a mine in the cell it lets him out at, says nothing of the portal. Oddysee's have none)
    const s32 makes = edge.mKind == Bot::EdgeKind::ePortal && edge.mFeature >= 0 ? mMap.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mSwitch : 0;
    return makes > 1 && !IsTrue(SwitchIs(makes, 1));
}

// On the floor he goes along, or in the way of the jump: it stands from the floor up, so nobody jumps over it
s32 WorldView::WallThatIsOn(const Bot::NavEdge& edge) const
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
bool WorldView::LosesThrowables(Place place) const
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
// (a gate that went as it opened is none.) What the map says of a gate behind plates that turn its switch the other way each time is for who comes over all of them.
// Those he stands on already, or that lie behind him, he steps on no more
bool WorldView::BarrierOf(const Bot::NavEdge& edge, s32& switchId, s32& value) const
{
    const bool gone = edge.mFeature >= 0 && mMap.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mSolid && IsGone(edge.mFeature);
    if (gone || !mMap.Condition(edge, &switchId, &value, false))
    {
        return false;
    }
    const Cell here = mMap.TurnsBefore(edge, nullptr) > 0 ? CellOf(Who::Abe()) : -1;
    if (here >= 0 && FloorOf(here) == FloorOf(edge.mFrom))
    {
        const s32 trodden = mMap.TurnsBefore(edge, nullptr) - mMap.TurnsBefore(edge, &mMap.Nodes()[static_cast<std::size_t>(here)]);
        value = trodden % 2 == 1 ? 1 - value : value;
    }
    return true;
}

bool WorldView::GateIsShut(const Bot::NavEdge& edge, bool trapDoors) const
{
    s32 switchId = 0;
    s32 value = 0;
    const s32 gate = trapDoors ? edge.GateOn() : edge.mFeature;
    const Bot::NavFeature* thing = gate >= 0 ? &mMap.Input().mFeatures[static_cast<std::size_t>(gate)] : nullptr;
    const bool solid = thing && (thing->mSolid || (trapDoors && thing->mKind == Bot::FeatureKind::eTrapDoor));
    return solid && BarrierOf(edge, switchId, value) && switchId > 1 && !IsTrue(SwitchIs(switchId, value));
}

// Who is at the one cell is on the others' floor and not among them: the gate keeps them apart, and stays shut while he stands there (on a plate of its switch, or between that and the gate, he has stepped on the plate)
bool WorldView::ShutOffFrom(Cell here, Cell theirs) const
{
    const std::vector<Bot::NavFeature>& features = mMap.Input().mFeatures;
    const Bot::NavNode& his = mMap.Nodes()[static_cast<std::size_t>(here)];
    const Bot::NavNode& them = mMap.Nodes()[static_cast<std::size_t>(theirs)];
    const std::vector<s32> gates = his.mLine == them.mLine ? mMap.BarriersBetween(his.mX, them.mX, them.mY, them.mHalf) : std::vector<s32>();
    return std::any_of(gates.begin(), gates.end(), [&](s32 at) {
        const Bot::NavFeature& gate = features[static_cast<std::size_t>(at)];
        const s32 gx = (gate.mX1 + gate.mX2) / 2;
        const bool stepped = std::any_of(features.begin(), features.end(), [&](const Bot::NavFeature& plate) {
            const s32 px = (plate.mX1 + plate.mX2) / 2;
            return plate.mKind == Bot::FeatureKind::ePlate && plate.mSwitch == gate.mSwitch && mMap.OnPlate(plate, px, his) && (mMap.OnPlate(plate, his.mX, his) || (std::min(px, gx) <= his.mX && his.mX <= std::max(px, gx)));
        });
        return gate.mSolid && gate.mSwitch > 1 && !stepped && !IsTrue(SwitchIs(gate.mSwitch, gate.mStartClosed ? 1 : 0));
    });
}

// The cells from which each lever or plate that turns a gate is used (its things: Lever::mHangs)
static std::vector<std::vector<Cell>> StandsThatTurn(const WorldView& view, const Bot::NavFeature& gate)
{
    std::vector<std::vector<Cell>> all;
    const u32 number = NumberOfGuid(gate.mGuid);
    for (const std::vector<Lever>* some : {&view.Levers(), &view.Steps()})
    {
        for (const Lever& lever : *some)
        {
            if (std::find(lever.mHangs.begin(), lever.mHangs.end(), number) != lever.mHangs.end())
            {
                all.emplace_back();
                std::transform(lever.mStands.begin(), lever.mStands.end(), std::back_inserter(all.back()), [](const Lever::Stand& stand) { return stand.mCell; });
            }
        }
    }
    return all;
}

// The things that bar the map's cheapest way from a cell to the nearest of others. A shut gate on it is no way where what opens it is the very place he goes to, or is
// reached only through that gate: the cheapest way round the gates of its switch is looked at then, and that way's things are the ones (no way round: the first way's). So too a lift
// that stands elsewhere, and who would bring it is beyond it (FeeCo Depot, path 3: the lever of the lift is up where it goes)
std::vector<s32> WorldView::ThingsBefore(Cell from, const std::vector<Cell>& to, bool trapDoors) const
{
    const std::vector<Bot::NavFeature>& features = mMap.Input().mFeatures;
    std::vector<s32> first;
    std::vector<s32> round;
    std::vector<s32> lifts; // the same of lifts, by the stop
    const auto among = [](const std::vector<Cell>& cells) { return [&cells](s32 node) { return std::find(cells.begin(), cells.end(), node) != cells.end(); }; };
    const auto cost = [&, over = LineCost(false, true)](const Bot::NavEdge& edge) {
        const bool gate = edge.mFeature >= 0 && features[static_cast<std::size_t>(edge.mFeature)].mKind == Bot::FeatureKind::eBarrier;
        const s32 lift = lifts.empty() || !LiftIsAway(edge) ? -1 : edge.mShaft >= 0 ? edge.mShaft : LiftStopOf(edge);
        return lift >= 0 && std::count(lifts.begin(), lifts.end(), lift) != 0 ? -1 : gate && std::count(round.begin(), round.end(), features[static_cast<std::size_t>(edge.mFeature)].mSwitch) != 0 ? -1 : over(edge);
    };
    const auto noWay = [&](s32 thing) {
        const Bot::NavFeature& gate = features[static_cast<std::size_t>(thing)];
        const bool lift = gate.mKind == Bot::FeatureKind::eLiftStop;
        const std::vector<std::vector<Cell>> turn = lift || (gate.mKind == Bot::FeatureKind::eBarrier && gate.mSwitch > 1) ? StandsThatTurn(*this, gate) : std::vector<std::vector<Cell>>();
        lift ? lifts.push_back(thing) : round.push_back(gate.mSwitch);
        const bool fromHere = std::any_of(turn.begin(), turn.end(), [&](const std::vector<Cell>& stands) {
            std::vector<s32> edges;
            s32 total = 0;
            return std::none_of(stands.begin(), stands.end(), among(to)) && FindWay(from, among(stands), cost, edges, total);
        });
        lift ? lifts.pop_back() : round.pop_back();
        return (lift || !turn.empty()) && !fromHere;
    };
    for (std::size_t ways = 0; ways <= round.size() + lifts.size(); ways++)
    {
        std::vector<s32> edges;
        std::vector<s32> things;
        s32 total = 0;
        if (!FindWay(from, among(to), cost, edges, total))
        {
            return first;
        }
        for (const s32 at : edges)
        {
            const Bot::NavEdge& edge = mMap.Edges()[static_cast<std::size_t>(at)];
            const s32 thing = PortalIsNotThere(edge) ? edge.mFeature : edge.mKind == Bot::EdgeKind::ePortal ? PortalWay::ThingBefore(mMap, edge, mGoneFeatures) : GoesElsewhereNow(edge) ? edge.mWell : edge.mKind == Bot::EdgeKind::eDoor && edge.mClear >= 0 && !IsGone(edge.mClear) ? edge.mClear : GateIsShut(edge, trapDoors) ? (trapDoors ? edge.GateOn() : edge.mFeature) : DoorIsShut(edge) ? edge.mFeature : LiftIsAway(edge) ? (edge.mShaft >= 0 ? edge.mShaft : LiftStopOf(edge)) : -1;
            things.insert(things.end(), thing >= 0 ? 1 : 0, thing);
            // (a door that its switch keeps shut behind what stands where it lets him out: both bar the way, and who opens the door is asked for only if it is named)
            s32 switchId = 0;
            s32 value = 0;
            const bool doorToo = thing >= 0 && thing == edge.mClear && edge.mKind == Bot::EdgeKind::eDoor && edge.mFeature >= 0 && edge.mFeature != thing && BarrierOf(edge, switchId, value) && !IsTrue(SwitchIs(switchId, value));
            things.insert(things.end(), doorToo ? 1 : 0, edge.mFeature);
        }
        first = ways == 0 ? things : first;
        const auto gate = std::find_if(things.begin(), things.end(), noWay);
        if (gate == things.end())
        {
            return things;
        }
        features[static_cast<std::size_t>(*gate)].mKind == Bot::FeatureKind::eLiftStop ? lifts.push_back(*gate) : round.push_back(features[static_cast<std::size_t>(*gate)].mSwitch);
    }
    return first;
}

} // namespace BotCore
