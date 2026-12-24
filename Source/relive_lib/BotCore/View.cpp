#include "View.hpp"
#include "ViewPlaces.hpp"
#include "ThrowFacts.hpp"
#include "Line.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/World.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/BirdPortal.hpp"
#include "../../AliveLibAO/Math.hpp"
#include "../../AliveLibAO/MudokonListens.hpp"
#include "../Grid.hpp"
#include <algorithm>
#include <set>
#include <cstdlib>

namespace BotCore {

static const Bot::Entity* Find(const Bot::World& world, Bot::EntityKind kind, u32 id)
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

static Cell AbeCell(const Bot::AbeState& abe, const Bot::NavGraph& map) { return abe.mValid ? map.NodeAt(abe.mX, abe.mY, abe.mHalfScale) : -1; }

static const s32 kBesideALever = 50; // search: two cells: one that follows him stops a cell or so before him

// The Mudokon is on its feet beside that lever, on its floor
static bool StandsByLever(const Bot::World& world, const Bot::Entity& mud, u32 leverId)
{
    const Bot::Entity* lever = Find(world, Bot::EntityKind::eLever, leverId);
    const s32 reach = mud.mHalf ? kBesideALever / 2 : kBesideALever;
    return lever && lever->mHalf == mud.mHalf && std::abs(mud.mLiveX - lever->CentreX()) <= reach && std::abs(mud.mLiveY - lever->mY2) <= reach;
}

static bool LiveMudokon(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact)
{
    if (fact.mKey == NobodyListens().mKey)
    {
        return std::none_of(world.mEntities.begin(), world.mEntities.end(), [](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eMudokon && e.mAlerted; }) == (fact.mValue != 0);
    }
    const Bot::Entity* mud = Find(world, Bot::EntityKind::eMudokon, IdOf(fact));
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
            const Bot::Entity* portal = Find(world, Bot::EntityKind::eBirdPortal, static_cast<u32>(fact.mValue));
            return portal && StandsByPortal(map, *mud, *portal);
        }
    }
}

bool View::Live(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    switch (KindOf(fact))
    {
        case FactKind::eAt:
        {
            Who who;
            Cell cell = -1;
            AsAt(fact, who, cell);
            if (who.mKind == Who::Kind::eSlig)
            {
                return LiveSlig(world, map, fact);
            }
            return AbeCell(abe, map) == cell && abe.OnHisFeet();
        }
        case FactKind::eOnFloorOf:
        case FactKind::eComesUpOn:
        case FactKind::eThrough:
            return LiveFloor(world, abe, map, fact);
        case FactKind::eSwitch:
            return world.Switch(static_cast<s32>(IdOf(fact)), true) == fact.mValue;
        case FactKind::eCalm:
            // (a Slig the game has no object of is no Slig that knows of him: dead, or its screen is not loaded)
            for (std::size_t i = 0; i < world.mSligs.size(); i++)
            {
                if (View::SligNumber(world.mSligs[i], i) == IdOf(fact))
                {
                    return !world.mSligs[i].mKnowsOfAbe;
                }
            }
            return true;
        case FactKind::eBirdsAt:
        {
            const Bot::Entity* portal = Find(world, Bot::EntityKind::eBirdPortal, IdOf(fact));
            return portal && BirdsThere(world, abe, *portal);
        }
        case FactKind::ePortalOpen:
        {
            const Bot::Entity* portal = Find(world, Bot::EntityKind::eBirdPortal, IdOf(fact));
            return portal && std::find(world.mOpenPortals.begin(), world.mOpenPortals.end(), portal->mGuid) != world.mOpenPortals.end();
        }
        case FactKind::eAnswered:
        case FactKind::eWaitsForAWord:
        case FactKind::eRidesWith:
        case FactKind::eStandsOn:
        case FactKind::eWaitsAt:
        case FactKind::eComesBy:
        case FactKind::eWaitsBy:
        case FactKind::eDucks:
        case FactKind::eFollowing:
        case FactKind::eRescued:
        case FactKind::eStandsBy:
            return LiveMudokon(world, map, fact);
        case FactKind::eIn:
            return OnTheSligsScreen(world, abe, map, fact);
        case FactKind::eDead:
        {
            const Bot::Entity* orb = Find(world, Bot::EntityKind::eSecurityOrb, IdOf(fact));
            return orb && IsOrb(*orb) ? OrbGone(world, abe, *orb) : LiveSlig(world, map, fact);
        }
        case FactKind::eHolds:
            return LiveSlig(world, map, fact);
        default:
            return KindOf(fact) == FactKind::eThrown && ThrowFacts::Now(static_cast<Throwing>(IdOf(fact))) == (fact.mValue != 0);
    }
}

// The View is filled once: a key set twice with another value is a fact read two ways (the class of bug this names at the first start)
void View::Put(u32 key, s32 value)
{
    const auto at = mPut.find(key);
    if (at != mPut.end() && at->second != value)
    {
        mConflict += " " + std::to_string(key) + ": " + std::to_string(at->second) + " then " + std::to_string(value) + ";";
    }
    mPut[key] = value;
    mState.Set(key, value);
}

View::View(const Bot::NavGraph& map) : mMap(map)
{
    Put(HoldsNobody().mKey, 1);
    Put(NobodyListens().mKey, 1);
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

static const s32 kUnderARing = 10;     // the game's: he jumps up inside the ring's own width (Abe::GetPullRope)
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

View::View(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map) : mMap(map), mRescued(world.mRescued), mKilled(world.mKilled), mPath(abe.mPath)
{
    Put(At(Who::Abe(), 0).mKey, abe.mValid && abe.OnHisFeet() ? AbeCell(abe, map) + 1 : 0);
    for (std::size_t sw = 2; sw < std::size(world.mSwitches); sw++)
    {
        Put(SwitchIs(static_cast<s32>(sw), 0).mKey, world.Switch(static_cast<s32>(sw), true));
    }
    for (std::size_t i = 0; i < world.mSligs.size(); i++)
    {
        const Bot::SligAt& slig = world.mSligs[i];
        mSligNumbers[slig.mId] = View::SligNumber(slig, i);
        if (!slig.mKnowsOfAbe && !slig.mPossessed)
        {
            mCalmSligs.push_back(View::SligNumber(slig, i));
            Put(Calm(mCalmSligs.back()).mKey, 1);
        }
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eMudokon)
        {
            NoteMudokon(world, map, e);
        }
        else if (e.mKind == Bot::EntityKind::eBirdPortal && e.mRescuePortal)
        {
            mPortals.push_back({e.mId, ChantCells(map, e, false), OffScreenCells(map, e), ChantCells(map, e, true), SpotOfPortal(map, e).mX});
            Put(BirdsAt(e.mId).mKey, BirdsThere(world, abe, e) ? 1 : 0);
        }
        else if (e.mKind == Bot::EntityKind::eLever || e.mKind == Bot::EntityKind::ePullRing)
        {
            NoteLever(world, map, e);
        }
    }
    Put(NobodyListens().mKey, std::none_of(world.mEntities.begin(), world.mEntities.end(), [](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eMudokon && e.mAlerted; }) ? 1 : 0);
    for (Mudokon& mud : mMuds)
    {
        for (const Portal& portal : mPortals)
        {
            if (WorksByPortal(map, *Find(world, Bot::EntityKind::eMudokon, mud.mId), *Find(world, Bot::EntityKind::eBirdPortal, portal.mId)))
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
            const Bot::Entity* p = Find(world, Bot::EntityKind::eBirdPortal, portal.mId);
            const Bot::Entity* m = Find(world, Bot::EntityKind::eMudokon, mud.mId);
            by = by != 0 ? by : (p && m && StandsByPortal(map, *m, *p) ? static_cast<s32>(portal.mId) : 0);
        }
        Put(StandsBy(mud.mId, 0).mKey, by);
    }
    NoteSligs(world);
    NoteThrowing(world, abe);
    NoteWhatIsGone(world);
    KeepOffCellsWithAClearWay(world);
    NoteDrops();
    NotePlaces();
}

// The places there are now, each with whether Abe is in it
void View::NotePlaces()
{
    const Cell here = CellOf(Who::Abe());
    auto note = [&](PlaceKind kind, u32 id) {
        const std::vector<Cell> cells = CellsOf({kind, id});
        mPlaces.push_back({kind, id});
        Put(In(Who::Abe(), {kind, id}).mKey, std::find(cells.begin(), cells.end(), here) != cells.end() ? 1 : 0);
        Put(In(Who::Slig(0), {kind, id}).mKey, mHeldCell >= 0 && std::find(cells.begin(), cells.end(), mHeldCell) != cells.end() ? 1 : 0);
    };
    for (const Mudokon& mud : mMuds)
    {
        note(PlaceKind::eHello, mud.mId);
    }
    for (const Portal& portal : mPortals)
    {
        note(PlaceKind::eChant, portal.mId);
        if (!portal.mFarChantCells.empty())
        {
            note(PlaceKind::eChantFar, portal.mId);
        }
        note(PlaceKind::eOffScreen, OffScreenId(portal.mId, false));
        note(PlaceKind::eOffScreen, OffScreenId(portal.mId, true));
    }
    for (const Lever& lever : mLevers)
    {
        note(PlaceKind::eLeverStand, lever.mId);
        if (!lever.mRing)
        {
            note(PlaceKind::eBesideLever, lever.mId);
        }
    }
    for (std::size_t i = 0; i < mMap.Exits().size(); i++)
    {
        note(PlaceKind::eExit, static_cast<u32>(i));
    }
    for (const Sligger& slig : mSligs)
    {
        // (the places hold what does not change by itself: its screen and floor, not whether it is awake or standing now)
        if (slig.mAlive)
        {
            note(PlaceKind::eSligScreen, slig.mId);
            note(PlaceKind::eShootFrom, slig.mId);
        }
    }
    for (std::size_t i = 0; i < mDrops.size(); i++)
    {
        if (mDrops[i].mEdge >= 0)
        {
            note(PlaceKind::eBeyond, static_cast<u32>(i));
        }
    }
    NoteThrowPlaces();
}

Cell View::CellOf(Who who) const
{
    return mState.Get(At(who, 0).mKey) - 1;
}

} // namespace BotCore
