#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/World.hpp"
#include <algorithm>
#include <cstdlib>

// The Mudokons and the levers as the world has them.
namespace BotCore {

const Bot::Entity* EntityOf(const Bot::World& world, Bot::EntityKind kind, u32 id)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == kind && e.mId == id)
        {
            return &e;
        }
    }
    return nullptr;
}

static const s32 kBesideALever = 50; // search: two cells: one that follows him stops a cell or so before him

// The Mudokon is on its feet beside that lever, on its floor
static bool StandsByLever(const Bot::World& world, const Bot::Entity& mud, u32 leverId)
{
    const Bot::Entity* lever = EntityOf(world, Bot::EntityKind::eLever, leverId);
    const s32 reach = mud.mHalf ? kBesideALever / 2 : kBesideALever;
    return lever && lever->mHalf == mud.mHalf && std::abs(mud.mLiveX - lever->CentreX()) <= reach && std::abs(mud.mLiveY - lever->mY2) <= reach;
}

bool View::LiveMudokon(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact)
{
    if (fact.mKey == NobodyListens().mKey)
    {
        return std::none_of(world.mEntities.begin(), world.mEntities.end(), [](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eMudokon && e.mAlerted; }) == (fact.mValue != 0);
    }
    const Bot::Entity* mud = EntityOf(world, Bot::EntityKind::eMudokon, IdOf(fact));
    if (!mud)
    {
        return false;
    }
    switch (KindOf(fact))
    {
        case FactKind::eAnswered:
            return mud->mAlerted;
        case FactKind::eWaitsForAWord:
            return mud->mWaitsForAWord;
        case FactKind::eDucks:
            return mud->mDucks;
        case FactKind::eRidesWith:
            return mud->mOnHisPlatform;
        case FactKind::eStandsOn:
            return mud->mLive && !mud->mGone && Drops::StretchOf(map, map.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf)) == fact.mValue;
        case FactKind::eWaitsAt:
            return mud->mWaitsForAWord && map.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf) == fact.mValue - 1;
        case FactKind::eComesBy:
            return mud->mWaitsForAWord && StandsByLever(world, *mud, static_cast<u32>(fact.mValue));
        case FactKind::eWaitsBy:
            return mud->mLive && !Follows(*mud) && !mud->mAlerted && StandsByLever(world, *mud, static_cast<u32>(fact.mValue));
        case FactKind::eFollowing:
            // (while the game changes its screen a Mudokon with no object is being made again: not there is not gone)
            return mud->mLive ? Follows(*mud) : world.mScreenChanges && !mud->mGone;
        case FactKind::eRescued:
            return mud->mGone;
        default:
        {
            const Bot::Entity* portal = EntityOf(world, Bot::EntityKind::eBirdPortal, static_cast<u32>(fact.mValue));
            return portal && StandsByPortal(map, *mud, *portal);
        }
    }
}

void View::NoteMudokon(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
{
    Mudokon mud;
    mud.mId = e.mId;
    mud.mAlive = !e.mGone;
    mud.mRescuedNow = e.mGone;
    mud.mTalkCells = HelloCells(map, world, e);
    mud.mCell = map.NodeAt(e.mLive ? e.mLiveX : e.CentreX(), e.mLive ? e.mLiveY : e.mY2, e.mHalf);
    mMuds.push_back(mud);
    Put(Answered(e.mId).mKey, e.mAlerted ? 1 : 0);
    Put(WaitsForAWord(e.mId).mKey, e.mWaitsForAWord ? 1 : 0);
    Put(Following(e.mId).mKey, Follows(e) ? 1 : 0);
    Put(Rescued(e.mId).mKey, e.mGone ? 1 : 0);
    for (const Bot::Entity& lever : world.mEntities)
    {
        if (lever.mKind == Bot::EntityKind::eLever && LiveMudokon(world, map, WaitsBy(e.mId, lever.mId)))
        {
            Put(WaitsBy(e.mId, lever.mId).mKey, static_cast<s32>(lever.mId));
            break;
        }
    }
}

static const s32 kUnderARing = 10;      // search: the cell under it: the game has him inside the ring's own width (Abe::GetPullRope)
static const s32 kReachOfHisJump = 220; // search: from floors further below he does not reach it; from which he does the game says

static std::vector<Lever::Stand> RingStands(const Bot::NavGraph& map, const Bot::Entity& ring)
{
    std::vector<Lever::Stand> stands;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && n.mHalf == ring.mHalf && std::abs(n.mX - ring.CentreX()) <= kUnderARing && n.mY > ring.mY1 && n.mY - ring.mY1 <= kReachOfHisJump)
        {
            stands.push_back({static_cast<Cell>(i), false});
        }
    }
    return stands;
}

// What hangs on a switch: the path's things whose TLV names it (a saw, a barrier, a trap door, a drill, a spawner), other than a lever
std::vector<u32> HangingOn(const Bot::World& world, const Bot::NavGraph& map, s32 switchId)
{
    std::vector<u32> hangs;
    if (switchId < 2)
    {
        return hangs;
    }
    for (const Bot::NavFeature& f : map.Input().mFeatures)
    {
        if (f.mSwitch == switchId)
        {
            hangs.push_back(NumberOfGuid(f.mGuid));
        }
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mSwitch == switchId && e.mKind != Bot::EntityKind::eLever && e.mKind != Bot::EntityKind::eMudokon)
        {
            hangs.push_back(NumberOfGuid(e.mGuid));
        }
    }
    return hangs;
}

void View::NoteLever(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
{
    Lever lever;
    lever.mId = e.mId;
    lever.mSwitch = e.mSwitch;
    lever.mX = e.CentreX();
    lever.mValueAfterPull = e.mOp == 0 ? 1 : e.mOp == 1 ? 0 : 1 - world.Switch(e.mSwitch, true);
    lever.mRing = e.mKind == Bot::EntityKind::ePullRing;
    lever.mStands = lever.mRing ? RingStands(map, e) : LeverStands(map, e);
    lever.mHangs = HangingOn(world, map, e.mSwitch);
    for (const u32 thing : lever.mHangs)
    {
        mHangSwitch[thing] = e.mSwitch;
    }
    mLevers.push_back(lever);
}

// Who works by a portal, and who stands by one now
void View::NoteWhoIsByAPortal(const Bot::World& world)
{
    for (Mudokon& mud : mMuds)
    {
        for (const Portal& portal : mPortals)
        {
            if (WorksByPortal(mMap, *EntityOf(world, Bot::EntityKind::eMudokon, mud.mId), *EntityOf(world, Bot::EntityKind::eBirdPortal, portal.mId)))
            {
                mud.mWorksBy.push_back(portal.mId);
            }
        }
    }
    // (the fact has the Mudokon in its key and the portal as its value: a Mudokon by two portals at once is the first of them here, which it can not say)
    for (const Mudokon& mud : mMuds)
    {
        s32 by = 0;
        for (const Portal& portal : mPortals)
        {
            const Bot::Entity* p = EntityOf(world, Bot::EntityKind::eBirdPortal, portal.mId);
            const Bot::Entity* m = EntityOf(world, Bot::EntityKind::eMudokon, mud.mId);
            by = by != 0 ? by : (p && m && StandsByPortal(mMap, *m, *p) ? static_cast<s32>(portal.mId) : 0);
        }
        Put(StandsBy(mud.mId, 0).mKey, by);
    }
}

} // namespace BotCore
