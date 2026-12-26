#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/World.hpp"
#include <algorithm>

// Where the lifts stand now, as the game has them: the platform of a lift is a floor only at the stop the lift is at.
namespace BotCore {

void View::NoteLifts(const Bot::World& world)
{
    const std::vector<Bot::NavFeature>& things = mMap.Input().mFeatures;
    for (std::size_t i = 0; i < things.size(); i++)
    {
        const Bot::NavFeature& stop = things[i];
        if (stop.mKind == Bot::FeatureKind::eLiftStop && !world.LiftAtStop(stop.mX1, stop.mX2, stop.mY1, stop.mA != 0))
        {
            mLiftsAway.push_back(static_cast<s32>(i));
        }
    }
}

static const u32 kRopeIds = 0x200000; // packing: the ropes' ids begin above every thing's of the path's data (inside the 22 bits of a place's id)

// The rope of each lift that stands where he can get on: a ride on foot to each stop it is away from brings it there
void View::NoteRopes()
{
    const auto away = [this](s32 stop) { return std::find(mLiftsAway.begin(), mLiftsAway.end(), stop) != mLiftsAway.end(); };
    for (std::size_t i = 0; i < mMap.Edges().size(); i++)
    {
        const Bot::NavEdge& ride = mMap.Edges()[i];
        const Bot::NavNode& from = mMap.Nodes()[static_cast<std::size_t>(ride.mFrom)];
        const s32 to = mMap.Nodes()[static_cast<std::size_t>(ride.mTo)].mLiftStop;
        if (ride.mKind == Bot::EdgeKind::eLift && !from.mRide && from.mLiftStop >= 0 && to >= 0 && !away(from.mLiftStop) && away(to))
        {
            Lever rope;
            rope.mId = kRopeIds + static_cast<u32>(to);
            rope.mKind = Lever::Kind::eRope;
            rope.mX = from.mX;
            rope.mStands = {{ride.mFrom, false}};
            rope.mHangs = {NumberOfGuid(mMap.Input().mFeatures[static_cast<std::size_t>(to)].mGuid)};
            rope.mRide = static_cast<s32>(i);
            mLevers.push_back(rope);
        }
    }
}

// (from a cell of the same platform he is on it, and a ride ends on it)
bool View::LiftIsAway(const Bot::NavEdge& edge) const
{
    const s32 stop = mMap.Nodes()[static_cast<std::size_t>(edge.mTo)].mLiftStop;
    const bool onto = stop >= 0 && edge.mKind != Bot::EdgeKind::eLift && mMap.Nodes()[static_cast<std::size_t>(edge.mFrom)].mLiftStop != stop;
    return onto && std::find(mLiftsAway.begin(), mLiftsAway.end(), stop) != mLiftsAway.end();
}

// What hangs on a switch: the path's things whose TLV names it (a saw, a barrier, a trap door, a drill, a spawner), other than a lever
std::vector<u32> HangingOn(const Bot::World& world, const Bot::NavGraph& map, s32 switchId)
{
    std::vector<u32> hangs;
    if (switchId < 2)
    {
        return hangs;
    }
    // (with the switches that follow it by a timer: what hangs on those hangs on it)
    std::vector<s32> switches = {switchId};
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] == switchId)
        {
            switches.push_back(e.mSwitch);
        }
    }
    const auto on = [&switches](s32 id) { return std::find(switches.begin(), switches.end(), id) != switches.end(); };
    for (const Bot::NavFeature& f : map.Input().mFeatures)
    {
        if (on(f.mSwitch))
        {
            hangs.push_back(NumberOfGuid(f.mGuid));
        }
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (on(e.mSwitch) && e.mKind != Bot::EntityKind::eLever && e.mKind != Bot::EntityKind::eMudokon)
        {
            hangs.push_back(NumberOfGuid(e.mGuid));
        }
    }
    return hangs;
}

bool View::SetsALiftGoing(const Lever& lever) const
{
    return std::any_of(mLiftsAway.begin(), mLiftsAway.end(), [this, &lever](s32 stop) {
        const u32 number = NumberOfGuid(mMap.Input().mFeatures[static_cast<std::size_t>(stop)].mGuid);
        return std::find(lever.mHangs.begin(), lever.mHangs.end(), number) != lever.mHangs.end();
    });
}

// Every lift that is about stands at a stop of the map
static bool LiftsRest(const Bot::World& world, const Bot::NavGraph& map)
{
    return std::all_of(world.mLifts.begin(), world.mLifts.end(), [&map](const Bot::LiftAt& lift) {
        const std::vector<Bot::NavFeature>& things = map.Input().mFeatures;
        return std::any_of(things.begin(), things.end(), [&lift](const Bot::NavFeature& f) {
            return f.mKind == Bot::FeatureKind::eLiftStop && Bot::World::SameLiftStop(lift, f.mX1, f.mX2, f.mY1);
        });
    });
}

// The facts of Abe himself (His), read from the game now
bool View::LiveOfHim(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    if (fact.mKey == HasRing().mKey)
    {
        return world.mRing == (fact.mValue != 0);
    }
    if (fact.mKey == InWell().mKey)
    {
        return (abe.mThrough == Bot::Through::eWell) == (fact.mValue != 0);
    }
    if (fact.mKey == LiftsRest().mKey)
    {
        return LiftsRest(world, map) == (fact.mValue != 0);
    }
    return !abe.mChanting || !LiveSlig(world, map, HoldsNobody());
}

} // namespace BotCore
