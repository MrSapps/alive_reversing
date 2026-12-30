#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "WhoComes.hpp"
#include "ThrowFacts.hpp"
#include "../Moves/Line.hpp"
#include "../Moves/Ride.hpp"
#include "GameView.hpp"
#include "World.hpp"
#include "GameSide.hpp"
#include "../../Grid.hpp"
#include <algorithm>
#include <set>
#include <cstdlib>

namespace BotCore {

static Cell AbeCell(const Bot::AbeState& abe, const Bot::NavGraph& map) { return Ride::CellOf(map, abe); }

// For the plan he is also in the last cell of a floor when he stands still a step beyond it: at the edge of a screen, where the way in from another path
// may leave him, the map has no cell (what a line does begins from where he really is)
static Cell CellToPlanFrom(const Bot::AbeState& abe, const Bot::NavGraph& map)
{
    Cell cell = AbeCell(abe, map);
    for (const s32 side : {-1, 1})
    {
        if (cell < 0 && abe.mValid && abe.mMove == Bot::Move::eIdle)
        {
            cell = map.NodeAt(abe.mX + side * Bot::NavGraph::GridStep(abe.mHalfScale), abe.mY, abe.mHalfScale);
        }
    }
    return cell;
}

// Whether it is so (that it is NOT is answered by WorldView::Live alone: LiveFacts.cpp)
bool WorldView::ReadLive(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    switch (KindOf(fact))
    {
        case FactKind::eAt:
            return IsOfASlig(fact) ? LiveSlig(world, map, fact) : AbeCell(abe, map) == fact.mValue - 1 && abe.OnHisFeet();
        case FactKind::eOnFloorOf:
        case FactKind::eComesUpOn:
        case FactKind::eHangsBy:
        case FactKind::eThrough:
            return IsOfASlig(fact) && KindOf(fact) == FactKind::eThrough ? LiveMudokon(world, map, fact) : LiveFloor(world, abe, map, fact); // (Turned)
        case FactKind::eSwitch:
            return world.Switch(static_cast<s32>(IdOf(fact)), true) == fact.mValue;
        case FactKind::eCalm:
        case FactKind::eHolds:
        case FactKind::eTalk:
            return LiveSlig(world, map, fact);
        case FactKind::eBirdsAt:
        {
            const Bot::Entity* portal = EntityOf(world, Bot::EntityKind::eBirdPortal, IdOf(fact));
            return portal && BirdsThere(world, abe, *portal);
        }
        case FactKind::ePortalOpen:
        {
            const Bot::Entity* portal = EntityOf(world, Bot::EntityKind::eBirdPortal, IdOf(fact));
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
            const Bot::Entity* orb = EntityOf(world, Bot::EntityKind::eSecurityOrb, IdOf(fact));
            const Bot::Entity* ball = EntityOf(world, Bot::EntityKind::eRollingBall, IdOf(fact));
            const Bot::Entity* lock = EntityOf(world, Bot::EntityKind::eSpiritLock, IdOf(fact));
            return lock ? lock->mGone == (fact.mValue != 0) : ball ? BallLies(world, *ball) == (fact.mValue != 0) : orb && IsOrb(*orb) ? OrbGone(world, abe, *orb) : LiveSlig(world, map, fact);
        }
        case FactKind::eHunts:
            return fact.mValue >= kOnALift ? HunterOnALift(world, map, fact) : LiveHunter(world, fact);
        case FactKind::eChantOver:
            return fact.mKey == RunsAtHim(false, 0).mKey ? WhoComes::Within(abe.mX, abe.mY, abe.mHalfScale, fact.mValue % 2 != 0, fact.mValue / 2) : LiveOfHim(world, abe, map, fact);
        default:
            return KindOf(fact) == FactKind::eBeast ? LiveBeast(world, abe, map, fact) : KindOf(fact) == FactKind::eThrown && ThrowFacts::Now(static_cast<Throwing>(IdOf(fact))) == (fact.mValue != 0);
    }
}

// The WorldView is filled once: a key set twice with another value is a fact read two ways (the class of bug this names at the first start)
void WorldView::Put(u32 key, s32 value)
{
    const auto at = mPut.find(key);
    if (at != mPut.end() && at->second != value)
    {
        mConflict += " " + std::to_string(key) + ": " + std::to_string(at->second) + " then " + std::to_string(value) + ";";
    }
    mPut[key] = value;
    mState.Set(key, value);
}

WorldView::WorldView(const Bot::NavGraph& map) : mMap(map)
{
    Put(HoldsNobody().mKey, 1);
    Put(NobodyListens().mKey, 1);
}

void WorldView::NoteSwitches(const Bot::World& world)
{
    // (and the powers that are on him)
    Put(HasRing().mKey, world.mRing ? 1 : 0);
    Put(CanVanish().mKey, world.mInvisCharge ? 1 : 0);
    Put(Unseen().mKey, world.mInvisible ? 1 : 0);
    Put(HasBrew().mKey, world.mBrew ? 1 : 0);
    Put(Heals().mKey, world.mHeals ? 1 : 0);
    for (std::size_t sw = 2; sw < std::size(world.mSwitches); sw++)
    {
        const bool comes = std::find(world.mSpiritsUnderWay.begin(), world.mSpiritsUnderWay.end(), static_cast<s32>(sw)) != world.mSpiritsUnderWay.end();
        Put(SwitchIs(static_cast<s32>(sw), 0).mKey, comes ? 1 : world.Switch(static_cast<s32>(sw), true)); // (it sets it whatever he does)
    }
    // What hangs on a switch, whoever turns it (a lever, a Mudokon that is rescued, a zone he walks through): a thing that stopped him is another when it is turned
    for (const Bot::NavFeature& thing : mMap.Input().mFeatures)
    {
        if (thing.mSwitch > 1 && thing.mSwitch < static_cast<s32>(std::size(world.mSwitches)))
        {
            mHangSwitch[NumberOfGuid(thing.mGuid)] = thing.mSwitch;
        }
    }
    std::set<s32> several; // (a door of a hub opens once all of its switches are on: World::DoorSwitch)
    for (const Bot::NavFeature& way : mMap.Input().mFeatures)
    {
        if (way.mKind == Bot::FeatureKind::eDoor && way.mSwitch >= static_cast<s32>(std::size(world.mSwitches)) && several.insert(way.mSwitch).second)
        {
            Put(SwitchIs(way.mSwitch, 0).mKey, world.Switch(way.mSwitch, true));
        }
    }
}

static std::vector<Cell> HearsHimFrom(const Bot::NavGraph& map, const Bot::Entity& portal)
{
    std::vector<Cell> hears = ChantCells(map, portal, true);
    const std::vector<Cell> onItsFloor = ChantCells(map, portal, false); // (or beyond a gap at its height)
    hears.insert(hears.end(), onItsFloor.begin(), onItsFloor.end());
    return hears;
}

WorldView::WorldView(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map) : mMap(map), mRescued(world.mRescued), mKilled(world.mKilled), mPath(abe.mPath)
{
    Put(At(Who::Abe(), 0).mKey, abe.mValid && (abe.OnHisFeet() || abe.Hangs()) ? CellToPlanFrom(abe, map) + 1 : 0);
    mHangs = abe.mValid && abe.Hangs();
    mDucks = abe.mValid && abe.mMove == Bot::Move::eCrouch;
    NoteBeast(world, abe);
    NoteSwitches(world);
    for (std::size_t i = 0; i < world.mSligs.size(); i++)
    {
        const Bot::SligAt& slig = world.mSligs[i];
        mSligNumbers[slig.mId] = WorldView::SligNumber(slig, i);
        if (!slig.mKnowsOfAbe && !slig.mPossessed)
        {
            mCalmSligs.push_back(WorldView::SligNumber(slig, i));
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
            mPortals.push_back({e.mId, ChantCells(map, e, false), OffScreenCells(map, e), ChantCells(map, e, true), SpotOfPortal(map, e).mX, TakesFrom(map, e)});
            Put(BirdsAt(e.mId).mKey, BirdsThere(world, abe, e) ? 1 : 0);
        }
        else if (e.mKind == Bot::EntityKind::eBirdPortal)
        {
            mWayPortals.push_back({e.mId, {}, OffScreenCells(map, e), HearsHimFrom(map, e), SpotOfPortal(map, e).mX});
            Put(BirdsAt(e.mId).mKey, BirdsThere(world, abe, e) ? 1 : 0);
            Put(PortalOpen(e.mId).mKey, std::find(world.mOpenPortals.begin(), world.mOpenPortals.end(), e.mGuid) != world.mOpenPortals.end() ? 1 : 0);
        }
        else if (e.mKind == Bot::EntityKind::eRingMud && !e.mGone)
        {
            NoteSinger(world, map, e);
        }
        else if (e.mKind == Bot::EntityKind::eLever || e.mKind == Bot::EntityKind::eWorkWheel || e.mKind == Bot::EntityKind::ePullRing || e.mKind == Bot::EntityKind::eHandStone || e.mKind == Bot::EntityKind::eChimeLock || e.mKind == Bot::EntityKind::eSligLock || e.mKind == Bot::EntityKind::eSpiritLock || (e.mKind == Bot::EntityKind::eSentry && !e.mGone))
        {
            NoteLever(world, map, e);
        }
    }
    NoteOwnSwitches(world);
    Put(NobodyListens().mKey, std::none_of(world.mEntities.begin(), world.mEntities.end(), [](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eMudokon && e.mAlerted; }) ? 1 : 0);
    NoteWhoIsByAPortal(world);
    NoteWorks(world);
    NoteSteps(world);
    NoteSligs(world);
    NoteGlukkons(world);
    NoteHunters(world);
    NotePlates(world);
    NoteWhatIsGone(world);
    NoteThrowing(world, abe);
    NoteAir(world, abe);
    NoteLifts(world);
    NoteRopes();
    NoteRingTargets(world);
    KeepOffCellsWithAClearWay(world);
    NoteDrops();
    NotePlaces();
}

// The places there are now, each with whether Abe is in it
void WorldView::NotePlaces()
{
    const Cell here = CellOf(Who::Abe());
    auto note = [&](PlaceKind kind, u32 id) {
        const std::vector<Cell> cells = CellsOf({kind, id});
        mPlaces.push_back({kind, id});
        Put(In(Who::Abe(), {kind, id}).mKey, std::find(cells.begin(), cells.end(), here) != cells.end() ? 1 : 0);
        Put(In(Who::Slig(0), {kind, id}).mKey, mHeldCell >= 0 && std::find(cells.begin(), cells.end(), mHeldCell) != cells.end() ? 1 : 0);
    };
    const auto off = [&note](const Portal& portal) {
        const std::vector<Place> places = {{PlaceKind::eChantFar, portal.mId}, {PlaceKind::eOffScreen, OffScreenId(portal.mId, false)}, {PlaceKind::eOffScreen, OffScreenId(portal.mId, true)}};
        std::for_each(places.begin() + (portal.mFarChantCells.empty() ? 1 : 0), places.end(), [&note](const Place& place) { note(place.mKind, place.mId); });
    };
    std::for_each(mMuds.begin(), mMuds.end(), [&note](const Mudokon& mud) { note(PlaceKind::eHello, mud.mId); });
    for (const Portal& portal : mPortals)
    {
        note(PlaceKind::eChant, portal.mId);
        off(portal);
    }
    std::for_each(mWayPortals.begin(), mWayPortals.end(), off);
    for (const Lever& lever : mLevers)
    {
        note(PlaceKind::eLeverStand, lever.mId);
        if (lever.mKind == Lever::Kind::eLever)
        {
            note(PlaceKind::eBesideLever, lever.mId);
        }
    }
    std::for_each(mSteps.begin(), mSteps.end(), [&note](const Lever& step) { note(PlaceKind::eLeverStand, step.mId); });
    for (std::size_t i = 0; i < mMap.Exits().size(); i++)
    {
        note(PlaceKind::eExit, static_cast<u32>(i));
    }
    for (std::size_t i = 0; i < mRingTargets.size(); i++)
    {
        if (i == 0 || mRingTargets[i].mScreen != mRingTargets[i - 1].mScreen)
        {
            note(PlaceKind::eScreenOf, mRingTargets[i].mId);
        }
    }
    for (const Sligger& slig : mSligs) // (the places hold what does not change by itself: its screen and floor, not whether it is awake or standing now)
    {
        if (slig.mAlive)
        {
            note(PlaceKind::eSligScreen, slig.mId);
            note(PlaceKind::eShootFrom, slig.mId);
        }
    }
    std::for_each(mHunters.begin(), mHunters.end(), [&note](const Hunter& hunter) { note(PlaceKind::eShootFrom, hunter.mId), hunter.mCanBeTaken ? note(PlaceKind::eSligScreen, hunter.mId) : void(); });
    std::for_each(mGlukkons.mAll.begin(), mGlukkons.mAll.end(), [&note](const Glukkon& glukkon) { note(PlaceKind::eSligScreen, glukkon.mId); });
    std::for_each(mKennels.begin(), mKennels.end(), [&note](const Kennel& kennel) { note(PlaceKind::eShootFrom, kennel.mId); });
    std::for_each(mNaked.mAll.begin(), mNaked.mAll.end(), [&note](const NakedHere::One& naked) { note(PlaceKind::eSligScreen, naked.mId); });
    for (std::size_t i = 0; i < mDrops.size(); i++)
    {
        if (mDrops[i].mEdge >= 0)
        {
            note(PlaceKind::eBeyond, static_cast<u32>(i));
        }
    }
    NoteThrowPlaces();
    NoteAirPlaces();
}

bool WorldView::HunterIsOnHisFloor() const
{
    const Cell here = CellOf(Who::Abe());
    return here >= 0 && std::any_of(mHunters.begin(), mHunters.end(), [this, here](const Hunter& hunter) { return hunter.mCell >= 0 && ScreenOfCell(hunter.mCell) == ScreenOfCell(here) && FloorOf(hunter.mCell) == FloorOf(here); });
}

Cell WorldView::CellOf(Who who) const
{
    return mState.Get(At(who, 0).mKey) - 1;
}

bool WorldView::OnScreenOf(const Sligger& slig) const
{
    const Cell here = CellOf(Who::Abe());
    return here >= 0 && slig.mCamera == ScreenOfCell(here);
}

} // namespace BotCore
