#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "GameView.hpp"
#include "World.hpp"
#include <algorithm>

// Where the lifts stand now, as the game has them: the platform of a lift is a floor only at the stop the lift is at. And what hangs on a switch.
namespace BotCore {

void WorldView::NoteLifts(const Bot::World& world)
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

// The rope of each lift that stands where he can get on: a ride on foot to each stop it is away from brings it there.
// And a lever that sends a lift to a stop takes it back when its switch is turned again (the game's LiftMover): the shaft's other stops hang on it too
void WorldView::NoteRopes()
{
    const auto away = [this](s32 stop) { return std::find(mLiftsAway.begin(), mLiftsAway.end(), stop) != mLiftsAway.end(); };
    for (Lever& lever : mLevers)
    {
        for (std::size_t i = 0; lever.mKind == Lever::Kind::eLever && i < mMap.Nodes().size(); i++)
        {
            const s32 from = mMap.Nodes()[i].mLiftStop;
            const u32 stop = from < 0 ? 0 : NumberOfGuid(mMap.Input().mFeatures[static_cast<std::size_t>(from)].mGuid);
            if (from >= 0 && SendsTheLiftOf(lever, static_cast<Cell>(i)) >= 0 && std::find(lever.mHangs.begin(), lever.mHangs.end(), stop) == lever.mHangs.end())
            {
                lever.mHangs.push_back(stop);
            }
        }
    }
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
            // (the stops beyond hang on it too, as on a lever: the ride to the next stop is the first of the rides to them. Each once: a stop can have a ride to
            // every other of its shaft, and they lead round)
            std::vector<Cell> reached = {ride.mTo};
            for (std::size_t k = 0; k < reached.size(); k++)
            {
                for (const Bot::NavEdge& on : mMap.Edges())
                {
                    const s32 beyond = on.mKind == Bot::EdgeKind::eLift && on.mFrom == reached[k] ? mMap.Nodes()[static_cast<std::size_t>(on.mTo)].mLiftStop : -1;
                    const u32 stop = beyond < 0 ? 0 : NumberOfGuid(mMap.Input().mFeatures[static_cast<std::size_t>(beyond)].mGuid);
                    if (beyond >= 0 && away(beyond) && std::find(rope.mHangs.begin(), rope.mHangs.end(), stop) == rope.mHangs.end())
                    {
                        rope.mHangs.push_back(stop);
                        reached.push_back(on.mTo);
                    }
                }
            }
            mLevers.push_back(rope);
        }
    }
}

static const s32 kSlideCells = 2; // the game: a running jump comes down in a slide of 50 (the map's measure, MapRunJumps.cpp)

// The lift stop an edge needs its lift at (-1: none): the one it leads on to, or the one the slide after a running jump ends on
s32 WorldView::LiftStopOf(const Bot::NavEdge& edge) const
{
    const Bot::NavNode& to = mMap.Nodes()[static_cast<std::size_t>(edge.mTo)];
    if (to.mLiftStop >= 0 || edge.mKind != Bot::EdgeKind::eRunJump)
    {
        return to.mLiftStop;
    }
    const Cell slide = mMap.NodeAt(to.mX + (edge.mLeft ? -kSlideCells : kSlideCells) * Bot::NavGraph::GridStep(to.mHalf), to.mY, to.mHalf);
    return slide < 0 ? -1 : mMap.Nodes()[static_cast<std::size_t>(slide)].mLiftStop;
}

// (from a cell of the same platform he is on it, and a ride ends on it. Down a shaft or over it is the other way round: only while the lift is away from the stop)
bool WorldView::LiftIsAway(const Bot::NavEdge& edge) const
{
    if (edge.mShaft >= 0 && std::find(mLiftsAway.begin(), mLiftsAway.end(), edge.mShaft) == mLiftsAway.end())
    {
        return true;
    }
    const s32 stop = LiftStopOf(edge);
    const bool onto = stop >= 0 && edge.mKind != Bot::EdgeKind::eLift && mMap.Nodes()[static_cast<std::size_t>(edge.mFrom)].mLiftStop != stop;
    return onto && std::find(mLiftsAway.begin(), mLiftsAway.end(), stop) != mLiftsAway.end();
}

// The first edge of the way that goes down a lift's shaft past the very stop he has ridden the lift to before: the platform is there, and he walks on over it (-1: none)
s32 FallsWhereHeRodeTo(const Bot::NavGraph& map, const std::vector<s32>& edges)
{
    s32 at = -1;
    for (const s32 way : edges)
    {
        const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(way)];
        at = edge.mKind == Bot::EdgeKind::eLift ? map.Nodes()[static_cast<std::size_t>(edge.mTo)].mLiftStop : at;
        if (at >= 0 && edge.mShaft == at)
        {
            return way;
        }
    }
    return -1;
}

// Two levers can move one thing: one turns its own switch, the other one that a timer hands on to it (the Rupture Farms' path 15: 14, and 12 by the timer). It is
// told by its own then, which both change; by the other's he would not see what the first one did. (A door of two levers has a switch no lever turns: not this)
void WorldView::NoteOwnSwitches(const Bot::World& world)
{
    const auto note = [this](const Guid& thing, s32 own) {
        if (own > 1 && std::any_of(mLevers.begin(), mLevers.end(), [own](const Lever& lever) { return lever.mSwitch == own; }))
        {
            mHangSwitch[NumberOfGuid(thing)] = own;
        }
    };
    for (const Bot::NavFeature& thing : mMap.Input().mFeatures)
    {
        note(thing.mGuid, thing.mSwitch);
    }
    for (const Bot::Entity& thing : world.mEntities)
    {
        note(thing.mGuid, thing.mKind == Bot::EntityKind::eDrill ? thing.mSwitch : 0);
    }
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
        if (e.mKind == Bot::EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] == switchId && e.mSwitch > 1)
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
        // (and a moving bomb that stands until the switch sets it going: MovingBomb::VUpdate, its mStartMovingSwitchId)
        const bool setGoing = e.mKind == Bot::EntityKind::eMovingBomb && on(e.mInputs[0]);
        if ((on(e.mSwitch) || setGoing) && e.mKind != Bot::EntityKind::eLever && e.mKind != Bot::EntityKind::eMudokon)
        {
            hangs.push_back(NumberOfGuid(e.mGuid));
        }
    }
    // (and what hangs on a switch that is set once this one and its fellows are on: a door two levers open between them. One step, no further)
    for (const Bot::Entity& all : world.mEntities)
    {
        const bool feeds = std::find(std::begin(all.mInputs), std::end(all.mInputs), switchId) != std::end(all.mInputs);
        if (all.mKind == Bot::EntityKind::eSwitchLogic && !all.mHoldOnly && feeds && all.mSwitch > 1)
        {
            for (const Bot::NavFeature& f : map.Input().mFeatures)
            {
                if (f.mSwitch == all.mSwitch)
                {
                    hangs.push_back(NumberOfGuid(f.mGuid));
                }
            }
        }
    }
    return hangs;
}

// Where the Slog kennel is that the lever's switch, or one that follows it, sets going (-1: none)
static s32 KennelOf(const Bot::World& world, const Lever& lever)
{
    for (const auto& kennel : world.mSlogSpawners) // (its x, the floor's y, its switch, how many it has)
    {
        if (kennel[2] > 1 && (kennel[2] == lever.mSwitch || std::find(lever.mFollow.begin(), lever.mFollow.end(), SwitchIs(kennel[2], 1)) != lever.mFollow.end()))
        {
            return kennel[0];
        }
    }
    return -1;
}

// The Slig he holds pulls a lever that opens a Slog kennel facing the kennel, where there is a cell for that: to turn round first takes longer than the first Slog.
// He himself has nothing to fire: he pulls it from either side, and which of them he gets away from the game says
void KeepToTheSideOfItsKennel(const Bot::World& world, const Bot::NavGraph& map, Lever& lever)
{
    lever.mKennelX = KennelOf(world, lever);
    const auto turned = [&](const Lever::Stand& stand) { return lever.mKennelX >= 0 && stand.mFaceLeft != (lever.mKennelX < map.Nodes()[static_cast<std::size_t>(stand.mCell)].mX); };
    const bool held = std::any_of(world.mSligs.begin(), world.mSligs.end(), [](const Bot::SligAt& slig) { return slig.mPossessed; });
    if (held && !std::all_of(lever.mStands.begin(), lever.mStands.end(), turned))
    {
        lever.mStands.erase(std::remove_if(lever.mStands.begin(), lever.mStands.end(), turned), lever.mStands.end());
    }
}

bool WorldView::SetsALiftGoing(const Lever& lever) const
{
    return std::any_of(mLiftsAway.begin(), mLiftsAway.end(), [this, &lever](s32 stop) {
        const u32 number = NumberOfGuid(mMap.Input().mFeatures[static_cast<std::size_t>(stop)].mGuid);
        return std::find(lever.mHangs.begin(), lever.mHangs.end(), number) != lever.mHangs.end();
    });
}

s32 WorldView::SendsTheLiftOf(const Lever& lever, Cell cell) const
{
    const std::vector<Bot::NavFeature>& things = mMap.Input().mFeatures;
    const s32 on = cell < 0 ? -1 : mMap.Nodes()[static_cast<std::size_t>(cell)].mLiftStop;
    const auto to = std::find_if(things.begin(), things.end(), [&](const Bot::NavFeature& stop) {
        const bool follows = std::any_of(lever.mFollow.begin(), lever.mFollow.end(), [&stop](const Fact& f) { return f == SwitchIs(stop.mSwitch, f.mValue); });
        const Bot::NavFeature& at = things[static_cast<std::size_t>(std::max(on, 0))];
        return on >= 0 && stop.mKind == Bot::FeatureKind::eLiftStop && stop.mSwitch > 1 && (stop.mSwitch == lever.mSwitch || follows) && Bot::World::SameLiftStop({stop.mX1, stop.mX2, at.mY1}, at.mX1, at.mX2, at.mY1);
    });
    return to == things.end() ? -1 : static_cast<s32>(to - things.begin());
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
bool WorldView::LiveOfHim(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    if (fact.mKey == HasRing().mKey)
    {
        return world.mRing == (fact.mValue != 0);
    }
    if (fact.mKey == NoBees().mKey)
    {
        return world.mBeesAfterHim == (fact.mValue == 0);
    }
    if (fact.mKey == CanVanish().mKey || fact.mKey == Unseen().mKey)
    {
        return (fact.mKey == Unseen().mKey ? world.mInvisible : world.mInvisCharge) == (fact.mValue != 0);
    }
    if (fact.mKey == HasBrew().mKey || fact.mKey == Heals().mKey)
    {
        return (fact.mKey == HasBrew().mKey ? world.mBrew : world.mHeals) == (fact.mValue != 0);
    }
    if (fact.mKey == FliesNothing().mKey)
    {
        return fact.mValue == (world.mFlown.mLive ? Flies(world.mFlown.mFart ? kHisFart : world.mFlown.mId).mValue : 0);
    }
    if (fact.mKey == Reached(0).mKey)
    {
        return !world.mFlown.mFart && world.mFlown.mId != 0 && fact.mValue == Reached(world.mFlown.mId).mValue;
    }
    if (fact.mKey == FlyerWhole().mKey)
    {
        return world.mFlown.mHurt != (fact.mValue != 0);
    }
    if (fact.mKey == InWell().mKey)
    {
        return (abe.mThrough == Bot::Through::eWell) == (fact.mValue != 0);
    }
    if (fact.mKey == LiftsRest().mKey)
    {
        return LiftsRest(world, map) == (fact.mValue != 0);
    }
    if (fact.mKey == KennelsSpent().mKey)
    {
        bool comes = std::any_of(world.mSlogs.begin(), world.mSlogs.end(), [](const Bot::SlogAt& slog) { return !slog.mAsleep; });
        for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
        {
            comes = comes || (world.Switch(world.mSlogSpawners[i][2], true) != 0 && !world.mSlogSpawnersSpent[i]);
        }
        return comes != (fact.mValue != 0);
    }
    return !abe.mChanting || world.mFlown.mLive || world.mHeldBeast.mId != 0 || !LiveSlig(world, map, HoldsNobody());
}

} // namespace BotCore
