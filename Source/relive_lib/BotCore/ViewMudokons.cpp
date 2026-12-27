#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/World.hpp"
#include "../Bot/World/GameSide.hpp"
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
            return fact.mValue < 0 ? mud->mLive && !mud->mGone && fact == BidesOn(mud->mId, map.CameraOf(mud->mLiveX, mud->mLiveY)) : mud->mWaitsForAWord && (fact.mValue <= 1 || map.CameraOf(mud->mLiveX, mud->mLiveY) == fact.mValue - 2);
        case FactKind::eDucks:
            return IsOfASlig(fact) ? (mud->mMood == Bot::MudMood::eNormal) == (fact.mValue != 0) : mud->mDucks; // (the other body's bit: AtEase)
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
    mud.mAlive = !e.mGone && !(e.mLive && e.mAct == Bot::MudDoing::eDead); // (its body lies there a while: it is in nobody's way, ducks for nobody and is led nowhere)
    mud.mRescuedNow = e.mGone;
    mud.mTalkCells = HelloCells(map, world, e);
    mud.mCell = map.NodeAt(e.mLive ? e.mLiveX : e.CentreX(), e.mLive ? e.mLiveY : e.mY2, e.mHalf);
    mud.mRescueSwitch = e.mSwitch > 1 ? e.mSwitch : 0;
    mud.mHangs = HangingOn(world, map, mud.mRescueSwitch);
    mud.mSetsOffRocks = mud.mRescueSwitch != 0 && std::any_of(world.mEntities.begin(), world.mEntities.end(), [&mud](const Bot::Entity& thing) { return thing.mKind == Bot::EntityKind::eDropper && thing.mSwitch == mud.mRescueSwitch; });
    mud.mTakesOrders = e.mMood == Bot::MudMood::eNormal;
    mud.mHomeScreen = map.CameraOf(e.CentreX(), e.mY2);
    mud.mWalksOn = e.mBlind;
    mMuds.push_back(mud);
    Put(Answered(e.mId).mKey, e.mAlerted ? 1 : 0);
    Put(WaitsForAWord(e.mId).mKey, BidesOn(e.mId, e.mLive ? map.CameraOf(e.mLiveX, e.mLiveY) : mud.mHomeScreen).mValue);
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

static std::vector<Lever::Stand> StandsWhere(const Bot::NavGraph& map, const std::function<bool(const Bot::NavNode&)>& fits)
{
    std::vector<Lever::Stand> stands;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && fits(n))
        {
            stands.push_back({static_cast<Cell>(i), false});
        }
    }
    return stands;
}

static std::vector<Lever::Stand> RingStands(const Bot::NavGraph& map, const Bot::Entity& ring)
{
    return StandsWhere(map, [&ring](const Bot::NavNode& n) { return n.mHalf == ring.mHalf && std::abs(n.mX - ring.CentreX()) <= kUnderARing && n.mY > ring.mY1 && n.mY - ring.mY1 <= kReachOfHisJump; });
}

std::vector<Lever::Stand> OnTheScreenOf(const Bot::NavGraph& map, const Bot::Entity& thing)
{
    const s32 camera = map.CameraOf(thing.CentreX(), thing.mY1);
    return StandsWhere(map, [&](const Bot::NavNode& n) { return map.CameraOf(n.mX, n.mY - 5) == camera; }); // packing: on the floor, not under it
}

// The bells of a lock hear his chant from anywhere on their screen (Abe::FindObjectToPossess); without the song (its stone's switch) they count no note (ChimeLock::DoNote)
static void NoteBells(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& bells, Lever& lever)
{
    const s32 camera = map.CameraOf(bells.CentreX(), bells.mY1);
    lever.mKind = Lever::Kind::eBells;
    lever.mStands = OnTheScreenOf(map, bells);
    lever.mNeeds = {SwitchIs(bells.mInputs[0], 1)};
    for (const Bot::World::ChimeAt& there : world.mChimes)
    {
        if (map.CameraOf(there.mX, there.mY) == camera)
        {
            lever.mNotes = there.mRing;
        }
    }
}

// Where what falls from a thing comes down first
static Cell FirstFloorUnder(const Bot::NavGraph& map, const Bot::Entity& e)
{
    const std::vector<Bot::NavNode>& nodes = map.Nodes();
    Cell first = -1;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const bool under = !nodes[i].mRide && nodes[i].mHalf == e.mHalf && std::abs(nodes[i].mX - e.CentreX()) <= Bot::NavGraph::GridStep(e.mHalf) / 2 && nodes[i].mY > e.mY2;
        first = under && (first < 0 || nodes[i].mY < nodes[static_cast<std::size_t>(first)].mY) ? static_cast<Cell>(i) : first;
    }
    return first;
}

// What it is to him, and from which cells he uses it
static void NoteKindAndStands(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e, Lever& lever)
{
    switch (e.mKind)
    {
        case Bot::EntityKind::ePullRing:
            lever.mKind = Lever::Kind::eRing;
            lever.mStands = RingStands(map, e);
            break;
        case Bot::EntityKind::eHandStone:
            lever.mKind = Lever::Kind::eStone;
            lever.mStands = StandsWhere(map, [&](const Bot::NavNode& n) { return Inside(e, n); });
            break;
        case Bot::EntityKind::eWorkWheel:
            lever.mKind = Lever::Kind::eWheel;
            lever.mStands = StandsWhere(map, [&](const Bot::NavNode& n) { return Inside(e, n) && n.mHalf == e.mHalf; });
            break;
        case Bot::EntityKind::eSpiritLock:
            lever.mKind = Lever::Kind::eSpirit;
            lever.mHidesHim = e.mInputs[1] != 0;
            lever.mBroken = e.mGone;
            lever.mStands = e.mGone ? OnTheScreenOf(map, e) : SpiritLockStands(map, e);
            lever.mValueAfterPull = e.mHoldOnly ? 1 - world.Switch(e.mSwitch, true) : 1;
            break;
        case Bot::EntityKind::eChimeLock:
            NoteBells(world, map, e, lever);
            break;
        case Bot::EntityKind::eSentry:
            lever.mKind = Lever::Kind::eSentry;
            lever.mSwitch = 0; // (none of the game's: it is gone, that is all)
            lever.mStands = OnTheScreenOf(map, e);
            lever.mNotes = e.mSay;
            break;
        case Bot::EntityKind::eSligLock:
            lever.mKind = Lever::Kind::eLock;
            lever.mStands = StandsWhere(map, [&](const Bot::NavNode& n) { return Inside(e, n); });
            lever.mNotes = e.mSay;
            break;
        default:
            lever.mStands = LeverStands(map, e);
            break;
    }
}

void View::NoteLever(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
{
    Lever lever;
    lever.mId = e.mId;
    lever.mSwitch = e.mSwitch;
    lever.mX = e.CentreX(), lever.mY = e.mY1;
    lever.mValueAfterPull = e.mOp == 0 ? 1 : e.mOp == 1 ? 0 : 1 - world.Switch(e.mSwitch, true);
    NoteKindAndStands(world, map, e, lever);
    lever.mHangs = lever.mKind == Lever::Kind::eSentry ? std::vector<u32>{NumberOfGuid(e.mGuid)} : HangingOn(world, map, e.mSwitch);
    lever.mBees = std::any_of(world.mEntities.begin(), world.mEntities.end(), [&e](const Bot::Entity& nest) { return nest.mKind == Bot::EntityKind::eBeeNest && nest.mSwitch == e.mSwitch; });
    lever.mBell = std::any_of(world.mEntities.begin(), world.mEntities.end(), [&e](const Bot::Entity& bell) { return bell.mKind == Bot::EntityKind::eMountBell && bell.mSwitch == e.mSwitch; });
    for (const Bot::Entity& saw : world.mSwitchSaws)
    {
        const Cell under = saw.mSwitch == e.mSwitch && e.mSwitch > 1 ? map.NodeAt(saw.CentreX(), saw.mY1, saw.mHalf) : -1;
        if (under >= 0)
        {
            lever.mSaws.push_back(under);
        }
    }
    for (const Bot::Entity& rock : world.mEntities)
    {
        const Cell under = rock.mKind == Bot::EntityKind::eDropper && rock.mSwitch == e.mSwitch && e.mSwitch > 1 ? FirstFloorUnder(map, rock) : -1;
        lever.mSaws.insert(lever.mSaws.end(), under >= 0 ? 1 : 0, under);
    }
    for (const u32 thing : lever.mHangs)
    {
        mHangSwitch[thing] = e.mSwitch;
    }
    lever.mFollow = FollowsBy(world, e.mSwitch);
    AddWhatItTurnsToo(world, map, lever.mKind == Lever::Kind::eSpirit ? e.mInputs[0] : 0, lever);
    e.mKind == Bot::EntityKind::eSpiritLock ? Put(Dead(e.mId).mKey, e.mGone ? 1 : 0) : void();
    KeepToTheSideOfItsKennel(world, map, lever);
    mLevers.push_back(lever);
}

// (the fact has the Mudokon in its key and the portal as its value: a Mudokon by two portals at once is by the first of them here, which it can not say)
void View::NoteWhoIsByAPortal(const Bot::World& world)
{
    for (const Mudokon& mud : mMuds)
    {
        const auto by = std::find_if(mPortals.begin(), mPortals.end(), [&](const Portal& portal) {
            return StandsByPortal(mMap, *EntityOf(world, Bot::EntityKind::eMudokon, mud.mId), *EntityOf(world, Bot::EntityKind::eBirdPortal, portal.mId));
        });
        Put(StandsBy(mud.mId, 0).mKey, by == mPortals.end() ? 0 : static_cast<s32>(by->mId));
    }
}

// What sets a switch once all of its inputs are on
void View::NoteWorks(const Bot::World& world)
{
    for (const Bot::Entity& logic : world.mEntities)
    {
        Works works;
        works.mSwitch = logic.mSwitch;
        s32 inputs = 0;
        for (const s32 input : logic.mInputs)
        {
            inputs += input > 1 ? 1 : 0;
            const auto wheel = std::find_if(mLevers.begin(), mLevers.end(), [input](const Lever& lever) { return lever.mKind == Lever::Kind::eWheel && lever.mSwitch == input; });
            if (input > 1 && wheel != mLevers.end())
            {
                works.mWheels.push_back(wheel->mId);
                works.mAtOnce = works.mAtOnce || EntityOf(world, Bot::EntityKind::eWorkWheel, wheel->mId)->mHoldOnly;
            }
            works.mInputs.insert(works.mInputs.end(), input > 1 ? 1 : 0, input);
        }
        if (logic.mKind == Bot::EntityKind::eSwitchLogic && !logic.mHoldOnly && inputs > 0)
        {
            works.mHangs = HangingOn(world, mMap, works.mSwitch);
            mWorks.push_back(works);
        }
    }
}

std::vector<std::vector<u32>> View::Crews() const
{
    std::map<s32, std::vector<u32>> byScreen;
    for (const Mudokon& mud : mMuds)
    {
        if (mud.mAlive && !mud.mRescuedNow && mud.mTakesOrders)
        {
            byScreen[mud.mHomeScreen].push_back(mud.mId);
        }
    }
    std::vector<std::vector<u32>> crews;
    for (const auto& [screen, crew] : byScreen)
    {
        if (crew.size() > 1 && crew.size() <= static_cast<std::size_t>(Bot::GameSide::Now().FollowAtOnce()))
        {
            crews.push_back(crew);
        }
    }
    return crews;
}

} // namespace BotCore
