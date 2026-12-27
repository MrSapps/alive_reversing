#include "GamePort.hpp"
#include "SligBody.hpp"
#include "Ride.hpp"
#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/Checkpoint.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/NavGraph.hpp"
#include "../Bot/World.hpp"
#include "../Bot/Ask/AskDesk.hpp"
#include "../BaseMap.hpp"
#include "../GameObjects/IBirdPortal.hpp"
#include "../Events.hpp"
#include "../Bot/World/GameSide.hpp"
#include <algorithm>

namespace BotCore {

GamePort::GamePort(Bot::AskDesk& desk, const std::function<void(const std::string&)>& log, const Bot::World& world, const u64& turn, BaseMap& map, const Bot::NavGraph& nav) : mDesk(desk), mLog(log), mWorld(std::make_unique<Bot::World>(world)), mTurn(turn), mMap(&map), mNav(&nav) {}

GamePort::~GamePort() = default;

// The world is read once for each turn of the game's loop, however many facts are looked at in it
void GamePort::Read()
{
    if (mReadIn != mTurn || mReadFrame != sGnFrame)
    {
        Bot::GameView::ReadWorld(*mMap, *mWorld);
        mReadIn = mTurn;
        mReadFrame = sGnFrame;
    }
}

// As the world is: once for each turn
const Bot::AbeState& GamePort::Abe()
{
    if (!mAbe || mAbeReadIn != mTurn || mAbeReadFrame != sGnFrame)
    {
        mAbe = std::make_unique<Bot::AbeState>(Bot::GameView::ReadAbe(*mMap));
        mAbeReadIn = mTurn;
        mAbeReadFrame = sGnFrame;
    }
    return *mAbe;
}

void GamePort::Turn(BaseMap& map, const Bot::NavGraph& nav)
{
    mMap = &map;
    mNav = &nav;
}

u32 GamePort::Put(const Bot::Ask& ask)
{
    return mDesk.QueueAsk(ask);
}

const Bot::Answer* GamePort::Get(u32 ticket)
{
    return mDesk.AskAnswer(ticket);
}

bool GamePort::CanAsk() const
{
    return mDesk.MayAsk() && !mDesk.AskBusy() && Bot::Checkpoint::CanSave(*mMap) && Bot::Checkpoint::TheDeadAreGone();
}

// What an Until step and a goal read each turn of a try: the game as it is then, read afresh
std::function<bool()> GamePort::Live(const Fact& fact)
{
    if (ReadingOf(fact) == Reading::eNot && KindOf(fact) != FactKind::eLeft)
    {
        Log("[core] FAULT: nothing reads " + FactText(fact) + " from the game: a wait for it can not end");
    }
    return [this, fact]() {
        const Bot::AbeState& abe = Abe();
        if (KindOf(fact) == FactKind::eLeft)
        {
            const Bot::NavExit& exit = mNav->Exits()[IdOf(fact)];
            const Bot::NavFeature& way = mNav->Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
            const auto isIn = [&abe](s32 level, s32 path) { return abe.mPath == path && (level < 0 || static_cast<s32>(abe.mLevel) == level); };
            const bool left = abe.mValid && (isIn(way.mDestLevel, way.mDestPath) || isIn(way.mOnDestLevel, way.mOnDestPath)); // (a well leads elsewhere with its switch on)
            return left == (fact.mValue != 0);
        }
        Read();
        return View::Live(*mWorld, abe, *mNav, fact);
    };
}

std::function<s32()> GamePort::AbeCell()
{
    return [this]() {
        const Bot::AbeState& abe = Abe();
        return abe.mValid && (abe.OnHisFeet() || abe.Hangs()) ? static_cast<s32>(Ride::CellOf(*mNav, abe)) : -1;
    };
}

static bool RunsAbout(ReliveTypes type)
{
    return type == ReliveTypes::eScrab || type == ReliveTypes::eSlog || type == ReliveTypes::eParamite || type == ReliveTypes::eFleech || type == ReliveTypes::eFlyingSlig;
}

u32 GamePort::Frame() const { return sGnFrame; }

// Of a Scrab, a Slog, a Paramite or a flying Slig the state is also the screen it is on and whether it hunts: it runs about a whole floor, so that is what changes with it (0: none of these)
u64 GamePort::HunterKey(const Guid& id) const
{
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->mBaseGameObjectId == id && RunsAbout(pObj->Type()))
        {
            static const u64 kStates = 3; // packing
            const u64 state = pObj->Type() == ReliveTypes::eParamite ? static_cast<u64>(Bot::GameSide::Now().ParamiteHunger(*pObj)) : Bot::GameSide::Now().Hunts(*pObj) ? 1 : 0;
            return kStates * static_cast<u64>(mNav->CameraOf(FP_GetExponent(pObj->mXPos), FP_GetExponent(pObj->mYPos)) + 1) + state;
        }
    }
    return 0;
}

// Who shot or bombed what he flies, by the game's own mark (BaseAliveGameObject::mHurtBy); null: it is no creature, or gone itself
static const BaseAliveGameObject* WhoHitTheFlyer()
{
    for (s32 i = 0; sControlledCharacter && sControlledCharacter->mHurtBy.mSet && i < gBaseAliveGameObjects->Size(); i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->mBaseGameObjectId == sControlledCharacter->mHurtBy.mId)
        {
            return pObj;
        }
    }
    return nullptr;
}

// Who stands so near a portal that its birds fly off, by the game's own rule (BirdPortal::IsScaredAway); Abe only when nobody else does
static const BaseAliveGameObject* WhoScares(const PortalSpot& spot, bool half)
{
    const BaseAliveGameObject* abe = nullptr;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        const auto off = [](FP at, s32 of) { return FP_Abs(at - FP_FromInteger(of)); };
        if (pObj && !pObj->GetDead() && Bot::GameSide::Now().ScaresDoves(pObj->Type(), off(pObj->mXPos, spot.mX), off(pObj->mYPos, spot.mY), pObj->GetSpriteScale(), ScaleOf(half)))
        {
            if (pObj->Type() != ReliveTypes::eAbe)
            {
                return pObj;
            }
            abe = pObj;
        }
    }
    return abe;
}

// A portal's birds: whoever scares them off, nobody when that is Abe himself; else a chant with a Slig on the screen, or a shot, has scattered them (BirdPortal::VUpdate)
std::function<const BaseAliveGameObject*()> GamePort::WhoBreaks(const Fact& fact)
{
    // (a Slig that knows of him now is itself what ended it)
    if (KindOf(fact) == FactKind::eCalm)
    {
        return []() -> const BaseAliveGameObject* {
            for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
            {
                BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
                if (pObj && pObj->Type() == ReliveTypes::eSlig && !pObj->GetDead() && Bot::GameSide::Now().SligKnowsOfAbe(*pObj))
                {
                    return pObj;
                }
            }
            return nullptr;
        };
    }
    if (fact.mKey == FlyerWhole().mKey)
    {
        return WhoHitTheFlyer;
    }
    if (KindOf(fact) != FactKind::eBirdsAt)
    {
        return nullptr;
    }
    Read();
    const auto portal = std::find_if(mWorld->mEntities.begin(), mWorld->mEntities.end(), [&fact](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eBirdPortal && e.mId == IdOf(fact); });
    if (portal == mWorld->mEntities.end())
    {
        return nullptr;
    }
    return [spot = SpotOfPortal(*mNav, *portal), half = portal->mHalf]() -> const BaseAliveGameObject* {
        const BaseAliveGameObject* who = WhoScares(spot, half);
        return !who ? Bot::GameSide::Now().WhomAChantTakes() : who->Type() == ReliveTypes::eAbe ? nullptr : who;
    };
}

// Of a lift's stop (the map's: its TLV) the state is whether the lift stands at it (0: it is no stop of the map)
u64 GamePort::LiftKey(const Guid& stop)
{
    Read();
    for (const Bot::NavFeature& f : mNav->Input().mFeatures)
    {
        if (f.mKind == Bot::FeatureKind::eLiftStop && f.mGuid == stop)
        {
            return mWorld->LiftAtStop(f.mX1, f.mX2, f.mY1, f.mA != 0) ? 2 : 1;
        }
    }
    return 0;
}

u64 GamePort::StopperKey(ReliveTypes type, const Guid& id, const Guid& tlv)
{
    const u64 lift = type == ReliveTypes::eLiftPoint ? LiftKey(id) : 0;
    if (lift != 0)
    {
        return lift;
    }
    if (type == ReliveTypes::eHoney)
    {
        Read();
        const std::vector<Bot::Entity>& sweets = mWorld->mEntities;
        return std::any_of(sweets.begin(), sweets.end(), [&tlv](const Bot::Entity& e) { return e.mGuid == tlv && e.mGone; }) ? kGoneForGood : mWorld->mMount.mStung ? 3 : 2; // packing: whether the beast still goes to it (above kGoneForGood)
    }
    static const u64 kHunterFactor = 1009; // packing: more than three times the screens of any path
    const u64 object = Bot::AskDesk::StopperKey(type, id);
    const u64 key = object != 0 && RunsAbout(type) ? object * kHunterFactor + HunterKey(id) : object;
    // It is gone for good when its TLV says so (Entity::mGone: a mine blown up, a dead Slig), whether the game has an object of it or not: its screen may not
    // be loaded, a bomb turned off by hand is there still, and so is, for a while, the body of a Slig that was blown up
    Read();
    static const u64 kUnseen = 1ull << 63; // packing: above every key
    const std::vector<Bot::Entity>& things = mWorld->mEntities;
    return std::any_of(things.begin(), things.end(), [&tlv](const Bot::Entity& e) { return e.mGuid == tlv && e.mGone; }) ? kGoneForGood : mWorld->mInvisible ? key | kUnseen : key; // (unseen he is nobody to it)
}

s32 GamePort::PredictionDiffs() const
{
    return mDesk.PredictionDiffs();
}

s32 GamePort::RescuedCount()
{
    Read();
    return mWorld->mRescued;
}

std::function<s32()> GamePort::HeldCell()
{
    return [this]() {
        Read();
        for (const Bot::SligAt& slig : mWorld->mSligs)
        {
            if (slig.mPossessed && SligBody::DoingOf(static_cast<s16>(slig.mMotion)) != SligBody::Doing::eAir)
            {
                return static_cast<s32>(mNav->NodeAt(slig.mX, slig.mY, slig.mHalf));
            }
        }
        return -1;
    };
}

std::unique_ptr<View> GamePort::Look()
{
    Read();
    return std::make_unique<View>(*mWorld, Bot::GameView::ReadAbe(*mMap), *mNav);
}

void GamePort::Probe(Bot::GameNote& note)
{
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eBirdPortal)
        {
            const IBirdPortal* pPortal = static_cast<const IBirdPortal*>(pObj);
            note.Add(" portal @ state # doves ", {pObj->VTlvId().FirstPart(), static_cast<s32>(pPortal->mState)});
            note.Add(pPortal->DovesExist() ? "yes" : "no");
            note.AddIf(pObj->GetDead(), " dead");
            note.Add(" x # hit #", {FP_GetExponent(pPortal->mXPos), FP_GetExponent(pPortal->mHitY)});
        }
    }
    note.AddIf(note.Empty(), "no portal object");
    // (what the game does to the doves: shots, and who stands near the portal)
    note.AddIf(EventGet(Event::kEventShooting) != nullptr, " SHOOTING");
    Bot::GameSide::Now().Probe(note);
    note.Add(" | cam # camstate #", {mMap->mCurrentCamera, static_cast<s32>(mMap->mCamState)});
}

s32 GamePort::SwitchValue(s32 switchId)
{
    Read();
    return mWorld->Switch(switchId, true);
}

std::string GamePort::Costs() const
{
    return mDesk.Costs();
}

void GamePort::Log(const std::string& text)
{
    mLog(text);
}

} // namespace BotCore
