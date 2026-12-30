#include "WorldView.hpp"
#include "TalkFacts.hpp"
#include "../Moves/SligBody.hpp"
#include "../Moves/Ride.hpp"
#include "WorldViewPlaces.hpp"
#include "World.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include "../../ObjectInit/SligInit.hpp"
#include <algorithm>
#include "../../data_conversion/relive_tlvs.hpp"
#include "GameSide.hpp"

namespace BotCore {

// The Slig of the map that is about now, if any
static const Bot::SligAt* SligNow(const Bot::World& world, u32 id)
{
    for (const Bot::SligAt& s : world.mSligs)
    {
        if (s.mId == id)
        {
            return &s;
        }
    }
    return nullptr;
}

// Dead for good: the world says so, and the pad is not its (a Slig taken over has no health for about 70 frames, and the world takes it for dead then)
static bool DeadForGood(const Bot::Entity& e)
{
    if (!e.mGone)
    {
        return false;
    }
    const Guid object = SligBody::ObjectOf(e.mGuid);
    return object == Guid{} || !SligBody::Controlled(object);
}

static bool Standing(const Bot::SligAt& slig)
{
    return SligBody::DoingOf(static_cast<s16>(slig.mMotion)) == SligBody::Doing::eStanding;
}

// The screen a Slig is on now; of one that is not made yet, the screen its data has it on
static s32 ScreenOf(const Bot::NavGraph& map, const Bot::Entity& e, const Bot::SligAt* now)
{
    return now ? map.CameraOf(now->mX, now->mY) : (e.mKind == Bot::EntityKind::eFlier || e.mKind == Bot::EntityKind::eGlukkon) && e.mLive ? map.CameraOf(e.mLiveX, e.mLiveY) : map.CameraOf((e.mX1 + e.mX2) / 2, (e.mY1 + e.mY2) / 2);
}

// In(Abe, the screen of a Slig, or of a beast he can take over) as it is this turn: he stands in a cell of the screen it is on now
bool WorldView::OnTheSligsScreen(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    Who who;
    Place place;
    const Cell cell = abe.OnHisFeet() ? Ride::CellOf(map, abe) : -1;
    if (cell < 0 || !AsIn(fact, who, place) || place.mKind != PlaceKind::eSligScreen || who.mKind != Who::Kind::eAbe)
    {
        return false;
    }
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(cell)];
    return !at.mRide && std::any_of(world.mEntities.begin(), world.mEntities.end(), [&](const Bot::Entity& e) {
        const bool taken = e.mKind == Bot::EntityKind::eSlig || e.mKind == Bot::EntityKind::eFlier || e.mKind == Bot::EntityKind::eGlukkon || (world.mBeastsAreTaken && (e.mKind == Bot::EntityKind::eScrab || e.mKind == Bot::EntityKind::eParamite)); // (what a chant takes over)
        return taken && e.mId == place.mId && ScreenOf(map, e, SligNow(world, e.mId)) == map.CameraOf(at.mX, at.mY);
    });
}

// On which floor Abe stands: that of a cell (OnFloorOf; ComesUpOn: he may still be pulling himself up), or one under a lever's trap door (Through: a run carries him on to a ledge beside the floor right below it)
bool WorldView::LiveFloor(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    if (KindOf(fact) == FactKind::eOnFloorOf && IdOf(fact) != 0)
    {
        const Bot::SligAt* slig = SligNow(world, IdOf(fact));
        if (fact == SligFalls(IdOf(fact)))
        {
            return slig && SligBody::DoingOf(static_cast<s16>(slig->mMotion)) == SligBody::Doing::eAir;
        }
        const Cell at = slig ? map.NodeAt(slig->mX, slig->mY, slig->mHalf) : HunterAt(world, map, IdOf(fact)); // (a Scrab or a Fleech too)
        return (!slig || Standing(*slig)) && at >= 0 && Drops::Joined(map, at, fact.mValue - 1);
    }
    const bool there = KindOf(fact) == FactKind::eHangsBy ? abe.Hangs() : abe.OnHisFeet() || (KindOf(fact) == FactKind::eComesUpOn && abe.mPullsUp);
    if (KindOf(fact) == FactKind::eHangsBy && fact.mValue == 0)
    {
        return there; // (HangsBy(-1): from any ledge)
    }
    const Cell here = there ? Ride::CellOf(map, abe) : -1;
    if (KindOf(fact) == FactKind::eOnFloorOf || KindOf(fact) == FactKind::eComesUpOn || KindOf(fact) == FactKind::eHangsBy)
    {
        return Drops::Joined(map, here, fact.mValue - 1);
    }
    const auto pulls = std::find_if(world.mEntities.begin(), world.mEntities.end(), [&fact](const Bot::Entity& e) { return (e.mKind == Bot::EntityKind::eLever || e.mKind == Bot::EntityKind::ePullRing) && e.mId == IdOf(fact); });
    const Cell door = pulls == world.mEntities.end() ? -1 : Drops::DoorOf(map, pulls->mSwitch);
    return here >= 0 && door >= 0 && Drops::IsUnder(map, here, door);
}

// The facts of a Slig, read from the world as it is (an Until step calls this each turn): the pad is its (Holds), it is gone (Dead), it stands in a cell
bool WorldView::LiveSlig(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact)
{
    switch (KindOf(fact))
    {
        case FactKind::eTalk:
        {
            const auto by = std::find_if(world.mEntities.begin(), world.mEntities.end(), [&fact](const Bot::Entity& e) { return (e.mKind == Bot::EntityKind::eSentry || e.mKind == Bot::EntityKind::eSligLock || e.mKind == Bot::EntityKind::eVoiceLock || e.mKind == Bot::EntityKind::eRingMud) && e.mId == IdOf(fact); });
            return by != world.mEntities.end() && static_cast<s32>(TalkFacts::Now(by->mGuid)) == fact.mValue;
        }
        case FactKind::eHolds:
        {
            if (fact.mKey == InBells().mKey)
            {
                return std::any_of(world.mChimes.begin(), world.mChimes.end(), [](const Bot::World::ChimeAt& bells) { return bells.mPossessed; }) == (fact.mValue != 0);
            }
            // (the pad is the Slig's once it is up to it: the world lists a Slig only while it is alive, and Brain_Possessed gives it its health when it is)
            if (IdOf(fact) == IdOf(HoldsNobody()))
            {
                const bool nobody = std::none_of(world.mSligs.begin(), world.mSligs.end(), [](const Bot::SligAt& s) { return s.mPossessed; }) && !GlukkonsHere::HoldsOne(world);
                return nobody == (fact.mValue != 0);
            }
            const Bot::SligAt* slig = SligNow(world, IdOf(fact));
            return (slig && slig->mPossessed) == (fact.mValue != 0);
        }
        case FactKind::eCalm:
            // (a Slig the game has no object of is no Slig that knows of him: dead, or its screen is not loaded)
            for (std::size_t i = 0; i < world.mSligs.size(); i++)
            {
                if (WorldView::SligNumber(world.mSligs[i], i) == IdOf(fact))
                {
                    return world.mSligs[i].mKnowsOfAbe == (fact.mValue == 0);
                }
            }
            return fact.mValue != 0;
        case FactKind::eDead:
            for (const Bot::Entity& e : world.mEntities)
            {
                if (e.mId == IdOf(fact) && (e.mKind == Bot::EntityKind::eSlig || e.mKind == Bot::EntityKind::eSlog || e.mKind == Bot::EntityKind::eScrab || e.mKind == Bot::EntityKind::eParamite || e.mKind == Bot::EntityKind::eFleech || e.mKind == Bot::EntityKind::eFlier || e.mKind == Bot::EntityKind::eHoneySack || CanBeBlownUp(e)))
                {
                    return (e.mKind == Bot::EntityKind::eSlig ? DeadForGood(e) : e.mGone) == (fact.mValue != 0);
                }
            }
            return fact.mValue == 0;
        case FactKind::eAt:
        {
            const Bot::SligAt* slig = SligNow(world, IdOf(fact));
            return slig && Standing(*slig) && map.NodeAt(slig->mX, slig->mY, slig->mHalf) == fact.mValue - 1;
        }
        default:
            return false;
    }
}

// The number a Slig has in facts: its place in the path's data (the same in every run), else (a Slig a spawner made) its place in the list the game
// keeps in order. Never a number made from the live object's Guid: that is drawn anew in every process and would decide ties between equal plans.
static const u32 kSpawnedSligs = 0x2000000; // packing: the numbers of Sligs of no TLV start here (inside the 26 bits of an id)
u32 WorldView::SligNumber(const Bot::SligAt& slig, std::size_t index)
{
    return slig.mId != 0 ? slig.mId : kSpawnedSligs + static_cast<u32>(index);
}

u32 WorldView::SligNumberOf(u32 sligId) const
{
    const auto found = mSligNumbers.find(sligId);
    return found == mSligNumbers.end() ? 0 : found->second;
}

u32 Sligger::StopperKey() const
{
    return NumberOfGuid(mGuid);
}

Guid WorldView::SligObject(u32 id) const
{
    for (const Sligger& s : mSligs)
    {
        if (s.mId == id)
        {
            return SligBody::ObjectOf(s.mGuid);
        }
    }
    return Guid{};
}

// Which Sligs come first on their screens in the game's list, and which the game's chant would take
void WorldView::NoteTakeOverOrder()
{
    // (the game's own order: Abe::FindObjectToPossess takes the first of the object list that can be taken over, a Slig only on his screen and alive;
    // on any one screen that is the first of its Sligs in the list. The list is read now, as it is.)
    std::vector<u32> order;
    const s32 objects = gBaseAliveGameObjects ? gBaseAliveGameObjects->Size() : 0; // (a table world has no game)
    for (s32 i = 0; i < objects; i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eSlig && pObj->GetCanBePossessed() && pObj->mHealth > FP_FromInteger(0))
        {
            const Guid& tlv = pObj->VTlvId();
            for (const Sligger& sl : mSligs)
            {
                if (sl.mGuid == tlv && sl.mAlive)
                {
                    order.push_back(sl.mId);
                }
            }
        }
    }
    for (const Sligger& sl : mSligs)
    {
        if (sl.mAlive && std::find(order.begin(), order.end(), sl.mId) == order.end())
        {
            order.push_back(sl.mId); // (not made yet: after the ones that are)
        }
    }
    auto sligOf = [&](u32 id) -> Sligger& {
        return *std::find_if(mSligs.begin(), mSligs.end(), [id](const Sligger& sl) { return sl.mId == id; });
    };
    for (std::size_t i = 0; i < order.size(); i++)
    {
        Sligger& sl = sligOf(order[i]);
        bool first = true;
        for (std::size_t j = 0; j < i; j++)
        {
            if (sligOf(order[j]).mCamera == sl.mCamera)
            {
                first = false;
                sligOf(order[j]).mBehind.push_back(sl.mId);
            }
        }
        Put(First(sl.mId).mKey, first ? 1 : 0);
    }
}

// The cell a Slig that is not made yet will stand in: the game's own rule, a ray down from the top left of its rectangle
static Cell StartsOn(const Bot::NavGraph& map, const Bot::Entity& slig)
{
    const s32 half = SligInit::Rule().mRayLength / 2;
    const Cell cell = map.NodeAt(slig.mX1, slig.mY1 + half, slig.mHalf, half);
    const Cell near = CellNear(map, slig.mX1, slig.mY2, slig.mHalf); // (a spawner beyond the last cell of its floor: it comes on to it)
    return cell >= 0 ? cell : near >= 0 ? near : FirstFloorUnder(map, slig.CentreX(), slig.mY1, slig.mHalf);
}

void WorldView::NoteSligs(const Bot::World& world)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind != Bot::EntityKind::eSlig)
        {
            continue;
        }
        Sligger slig;
        slig.mId = e.mId;
        slig.mGuid = e.mGuid;
        slig.mAlive = !DeadForGood(e), slig.mComesAgain = e.mSpawner;
        const Bot::SligAt* now = SligNow(world, e.mId);
        slig.mAwake = !now || !now->mAsleep;
        slig.mChases = e.mInputs[1] != 0;
        slig.mFloorCell = now ? mMap.NodeAt(now->mX, now->mY, now->mHalf) : StartsOn(mMap, e);
        slig.mCamera = ScreenOf(mMap, e, now);
        slig.mMadeBy = !now && e.mSwitch > 1 && world.Switch(e.mSwitch) == 0 ? e.mSwitch : 0;
        mSligs.push_back(slig);
        Put(Dead(e.mId).mKey, DeadForGood(e) ? 1 : 0);
        Put(Holds(e.mId).mKey, now && now->mPossessed ? 1 : 0);
        if (now)
        {
            const Cell cell = mSligs.back().mFloorCell;
            mSligs.back().mCell = Standing(*now) ? cell : -1;
            mSligs.back().mHeld = now->mPossessed;
            Put(At(Who::Slig(e.mId), 0).mKey, Standing(*now) && cell >= 0 ? cell + 1 : 0);
            if (now->mPossessed)
            {
                mHeldCell = cell;
            }
        }
    }

    NoteTakeOverOrder();
    Put(HoldsNobody().mKey, std::any_of(mSligs.begin(), mSligs.end(), [](const Sligger& sl) { return sl.mHeld; }) || GlukkonsHere::HoldsOne(world) ? 0 : 1);
    for (Sligger& s : mSligs)
    {
        s.mDrivable = s.mHeld || (s.mAlive && s.mAwake);
    }
}

// The things of the path that are gone (a mine that went off: the world gives each as a switch of its own, NavFeature::mSwitch; a door that shut behind him for good)
void WorldView::NoteWhatIsGone(const Bot::World& world)
{
    const std::vector<Bot::NavFeature>& things = mMap.Input().mFeatures;
    for (const Bot::NavEdge& edge : mMap.Edges())
    {
        if (edge.mClear >= 0 && world.Switch(things[static_cast<std::size_t>(edge.mClear)].mSwitch) != 0)
        {
            mGoneFeatures.push_back(edge.mClear);
        }
    }
    for (std::size_t i = 0; i < things.size(); i++)
    {
        const auto isIn = [&things, i](const std::vector<Guid>& these) { return std::find(these.begin(), these.end(), things[i].mGuid) != these.end(); };
        if (isIn(world.mShutForGood) || isIn(world.mGatesGone) || (things[i].mKind == Bot::FeatureKind::eHazard && things[i].mSwitch > 0 && world.Switch(things[i].mSwitch) != 0))
        {
            mGoneFeatures.push_back(static_cast<s32>(i));
        }
    }
}

} // namespace BotCore
