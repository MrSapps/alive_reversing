#include "GamePort.hpp"
#include "ThrowFacts.hpp"
#include "SligBody.hpp"
#include "Ride.hpp"
#include "View.hpp"
#include "../Bot/Checkpoint.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/NavGraph.hpp"
#include "../Bot/World.hpp"
#include "../Bot/Ask/AskDesk.hpp"
#include "../BaseMap.hpp"
#include "../GameObjects/IBirdPortal.hpp"
#include "../Events.hpp"
#include "../../AliveLibAO/MeatSaw.hpp"
#include "../../AliveLibAO/Slig.hpp"
#include "../../AliveLibAO/Slog.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/Paramite.hpp"
#include "../../AliveLibAO/Scrab.hpp"
#include "../../AliveLibAO/Mudokon.hpp"
#include <algorithm>

namespace BotCore {

GamePort::GamePort(Bot::AskDesk& desk, const std::function<void(const std::string&)>& log, const Bot::World& world, const u64& turn) : mDesk(desk), mLog(log), mWorld(std::make_unique<Bot::World>(world)), mTurn(turn) {}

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
    const Bot::Answer* answer = mDesk.AskAnswer(ticket);
    for (std::size_t i = 0; answer && i < answer->mStops.size(); i++)
    {
        if (answer->mStops[i].mBy != ReliveTypes::eNone)
        {
            mTlvOf[answer->mStops[i].mById] = answer->mStops[i].mByTlv;
        }
    }
    return answer;
}

bool GamePort::CanAsk() const
{
    return mDesk.MayAsk() && !mDesk.AskBusy() && Bot::Checkpoint::CanSave(*mMap);
}

// What an Until step and a goal read each turn of a try: the game as it is then, read afresh
std::function<bool()> GamePort::Live(const Fact& fact)
{
    return [this, fact]() {
        const Bot::AbeState abe = Bot::GameView::ReadAbe(*mMap);
        if (KindOf(fact) == FactKind::eLeft)
        {
            const Bot::NavExit& exit = mNav->Exits()[IdOf(fact)];
            const Bot::NavFeature& way = mNav->Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
            const auto isIn = [&abe](s32 level, s32 path) { return abe.mPath == path && (level < 0 || static_cast<s32>(abe.mLevel) == level); };
            return abe.mValid && (isIn(way.mDestLevel, way.mDestPath) || isIn(way.mOnDestLevel, way.mOnDestPath)); // (a well leads elsewhere with its switch on)
        }
        Read();
        return View::Live(*mWorld, abe, *mNav, fact);
    };
}

std::function<s32()> GamePort::AbeCell()
{
    return [this]() {
        const Bot::AbeState abe = Bot::GameView::ReadAbe(*mMap);
        return abe.mValid && (abe.OnHisFeet() || abe.Hangs()) ? static_cast<s32>(Ride::CellOf(*mNav, abe)) : -1;
    };
}

// A Scrab or a Slog that is after him, by its own brain
static bool Hunting(BaseAliveGameObject& creature)
{
    return creature.Type() == ReliveTypes::eScrab ? static_cast<AO::Scrab&>(creature).Chasing() : creature.Type() == ReliveTypes::eSlog && static_cast<AO::Slog&>(creature).ChasingAbe();
}

// A Paramite: after him, after meat, or neither
static u64 HungerOf(BaseAliveGameObject& creature)
{
    AO::Paramite& paramite = static_cast<AO::Paramite&>(creature);
    return paramite.BrainIs(&AO::Paramite::Brain_5_SpottedMeat) ? 2 : paramite.BrainIs(&AO::Paramite::Brain_4_ChasingAbe) ? 1 : 0; // packing
}

static bool RunsAbout(ReliveTypes type)
{
    return type == ReliveTypes::eScrab || type == ReliveTypes::eSlog || type == ReliveTypes::eParamite;
}

// Of a Scrab, a Slog or a Paramite the state is also the screen it is on and whether it hunts: it runs about a whole floor, so that is what changes with it (0: none of these)
u64 GamePort::HunterKey(const Guid& id) const
{
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->mBaseGameObjectId == id && RunsAbout(pObj->Type()))
        {
            static const u64 kStates = 3; // packing
            const u64 state = pObj->Type() == ReliveTypes::eParamite ? HungerOf(*pObj) : Hunting(*pObj) ? 1 : 0;
            return kStates * static_cast<u64>(mNav->CameraOf(FP_GetExponent(pObj->mXPos), FP_GetExponent(pObj->mYPos)) + 1) + state;
        }
    }
    return 0;
}

// A chant with a Slig on the screen scatters a portal's birds (AO::BirdPortal::VUpdate)
std::function<const BaseAliveGameObject*()> GamePort::WhoBreaks(const Fact& fact)
{
    // (a Slig that knows of him now is itself what ended it)
    if (KindOf(fact) == FactKind::eCalm)
    {
        return []() -> const BaseAliveGameObject* {
            for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
            {
                BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
                if (pObj && pObj->Type() == ReliveTypes::eSlig && !pObj->GetDead() && static_cast<AO::Slig*>(pObj)->KnowsOfAbe())
                {
                    return pObj;
                }
            }
            return nullptr;
        };
    }
    if (KindOf(fact) != FactKind::eBirdsAt)
    {
        return nullptr;
    }
    return []() -> const BaseAliveGameObject* { return AO::Abe::FindObjectToPossess(); };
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

u64 GamePort::StopperKey(ReliveTypes type, const Guid& id)
{
    const u64 lift = type == ReliveTypes::eLiftPoint && mNav ? LiftKey(id) : 0;
    if (lift != 0)
    {
        return lift;
    }
    static const u64 kHunterFactor = 1009; // packing: more than three times the screens of any path
    const u64 object = Bot::AskDesk::StopperKey(type, id);
    const u64 key = object != 0 && RunsAbout(type) ? object * kHunterFactor + HunterKey(id) : object;
    const auto tlv = mTlvOf.find(id);
    // (a bomb turned off by hand is there still)
    if ((key != 0 && type != ReliveTypes::eUXB) || tlv == mTlvOf.end() || !mMap)
    {
        return key;
    }
    // The game has no object of it: its screen is not loaded, or it is gone for good, which its TLV says (Entity::mGone: a mine blown up, a dead Slig)
    static const u64 kGoneForGood = 1; // packing: no key of an object is that small
    Read();
    const std::vector<Bot::Entity>& things = mWorld->mEntities;
    return std::any_of(things.begin(), things.end(), [&tlv](const Bot::Entity& e) { return e.mGuid == tlv->second && e.mGone; }) ? kGoneForGood : key;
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

std::string GamePort::Probe()
{
    std::string out;
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eBirdPortal)
        {
            const IBirdPortal* pPortal = static_cast<const IBirdPortal*>(pObj);
            out += " portal " + pObj->VTlvId().ToString().substr(0, 8) + " state " + std::to_string(static_cast<s32>(pPortal->mState)) + " doves " + (pPortal->DovesExist() ? "yes" : "no") + (pObj->GetDead() ? " dead" : "") + " x " + std::to_string(FP_GetExponent(pPortal->mXPos)) + " hit " + std::to_string(FP_GetExponent(pPortal->mHitY)); // packing: the first characters of an id, for the trace
        }
    }
    out = out.empty() ? "no portal object" : out;
    // (what the game does to the doves: shots, and who stands near the portal)
    out += EventGet(Event::kEventShooting) ? " SHOOTING" : "";
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eSlig)
        {
            const AO::Slig* pSlig = static_cast<const AO::Slig*>(pObj);
            out += " slig " + std::to_string(FP_GetExponent(pSlig->mXPos)) + "," + std::to_string(FP_GetExponent(pSlig->mYPos)) + " motion " + std::to_string(static_cast<s32>(pSlig->mCurrentMotion)) + " sub " + std::to_string(pSlig->mBrainSubState) + (pSlig->GetDead() ? " dead" : "");
        }
        if (pObj && (pObj->Type() == ReliveTypes::eScrab || pObj->Type() == ReliveTypes::eSlog))
        {
            out += std::string(pObj->Type() == ReliveTypes::eScrab ? " scrab " : " slog ") + std::to_string(FP_GetExponent(pObj->mXPos)) + "," + std::to_string(FP_GetExponent(pObj->mYPos)) + (Hunting(*pObj) ? " hunts" : "") + (pObj->GetAnimation().GetFlipX() ? " left" : " right");
        }
    }
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eMudokon && !pObj->GetDead())
        {
            const AO::Mudokon* pMud = static_cast<const AO::Mudokon*>(pObj);
            out += " mud " + pMud->VTlvId().ToString().substr(0, 8) + " " + std::to_string(FP_GetExponent(pMud->mXPos)) + " brain " + std::to_string(pMud->field_1B8_brain_state) + "/" + std::to_string(pMud->field_1BA_brain_sub_state) + " motion " + std::to_string(static_cast<s32>(pMud->mCurrentMotion)) + (pMud->mAlerted ? " alerted" : "") + (pMud->mDeaf ? " deaf" : ""); // packing: the first characters of an id, for the trace
        }
    }
    out += ThrowFacts::Food();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eMeatSaw)
        {
            const AO::MeatSaw::BotView saw = static_cast<AO::MeatSaw*>(pObj)->ForBot();
            out += " saw " + std::to_string((saw.mRect.x + saw.mRect.w) / 2) + " down " + std::to_string(saw.mDown) + " by " + std::to_string(saw.mSpeed);
        }
    }
    return out + " | cam " + std::to_string(mMap->mCurrentCamera) + " camstate " + std::to_string(static_cast<s32>(mMap->mCamState));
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
