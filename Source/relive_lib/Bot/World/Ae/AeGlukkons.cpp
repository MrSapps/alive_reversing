#include "AeSide.hpp"
#include "../../../BaseMap.hpp"
#include "../../../BinaryPath.hpp"
#include "../../../Collisions.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../ObjectInit/GlukkonInit.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../../AliveLibAE/Glukkon.hpp"
#include "../../../../AliveLibAE/GlukkonSwitch.hpp"

// Exoddus' Glukkons: where each is or will come in, whether it is there, whether the pad is its; and the locks that listen to one, with what they wait to hear.
namespace Bot {

static GlukkonAt::State StateOf(const ::Glukkon& game)
{
    switch (game.WhetherThere())
    {
        case ::Glukkon::Presence::eWaits: return GlukkonAt::State::eWaits;
        case ::Glukkon::Presence::eComes: return GlukkonAt::State::eComes;
        case ::Glukkon::Presence::eDies: return GlukkonAt::State::eDies;
        default: return GlukkonAt::State::eThere;
    }
}

static bool IsABoss(const relive::Path_Glukkon& tlv)
{
    using T = relive::Path_Glukkon::GlukkonTypes;
    return tlv.mGlukkonType == T::eStoryAslik || tlv.mGlukkonType == T::eStoryDripik || tlv.mGlukkonType == T::eStoryPhleg;
}

// As the path's data has it, with the game's own placing: so it is while its screen is not loaded
static GlukkonAt OfTheData(const World& world, const Entity& e, const relive::Path_Glukkon& tlv)
{
    GlukkonAt at;
    at.mId = e.mId;
    at.mHalf = e.mHalf;
    const s32 calledBy = static_cast<s32>(tlv.mSpawnSwitchId);
    at.mCalledBy = calledBy > 1 ? calledBy : 0; // (Glukkon::ToDead: 0 is none, 1 is always on)
    at.mComesBack = calledBy == 1;
    at.mHelp = static_cast<s32>(tlv.mHelpSwitchId) > 1 ? static_cast<s32>(tlv.mHelpSwitchId) : 0;
    at.mFilm = IsABoss(tlv) ? static_cast<s32>(tlv.mPlayMovieSwitchId) : 0;
    at.mState = e.mGone ? GlukkonAt::State::eGone : at.mCalledBy == 0 ? GlukkonAt::State::eThere : world.Switch(at.mCalledBy, true) == 0 ? GlukkonAt::State::eWaits : GlukkonAt::State::eComes;
    const GlukkonInit::Result init = GlukkonInit::Run(tlv, Placement::Game::eAe, {}, gCollisions->Lines());
    at.mX = init.mStanding.mX;
    at.mY = init.mStanding.mFound ? FP_GetExponent(FP_FromRaw(init.mStanding.mYFixed)) : e.mY2;
    return at;
}

static void ReadOne(BaseAliveGameObject& object, GlukkonAt& at)
{
    const HeldBody held = GameSide::Now().Held();
    at.mGuid = object.mBaseGameObjectId;
    at.mState = StateOf(static_cast<const ::Glukkon&>(object));
    at.mX = FP_GetExponent(object.mXPos);
    at.mY = FP_GetExponent(object.mYPos);
    at.mHalf = object.GetSpriteScale() != FP_FromInteger(1);
    at.mDriven = sControlledCharacter == &object;
    at.mTakesKeys = at.mDriven && held.mBody == BotCore::Who::Kind::eGlukkon && held.mDoing != BodyDoing::eOther;
}

// Where the teleporter that goes by the lock's switch puts who stands in the lock's box (Teleporter::VUpdate: the middle of the other one)
static void ReadWhereItPutsHim(const Reading& reading, Entity& lock)
{
    std::vector<const relive::Path_Teleporter*> all;
    for (const auto& cam : reading.mPath->GetCameras())
    {
        for (std::size_t i = 0; cam && i < cam->mTlvs.mTlvs.size(); i++)
        {
            const relive::Path_TLV& tlv = *cam->mTlvs.mTlvs[i];
            tlv.mTlvType == ReliveTypes::eTeleporter ? all.push_back(static_cast<const relive::Path_Teleporter*>(&tlv)) : void();
        }
    }
    lock.mInputs[0] = 0;
    lock.mInputs[1] = 0;
    for (const relive::Path_Teleporter* from : all)
    {
        const bool its = static_cast<s32>(from->mSwitchId) == lock.mSwitch && from->mDestPath == reading.mMap.mCurrentPath && from->mTopLeftX <= lock.mX2 && from->mBottomRightX >= lock.mX1 && from->mTopLeftY <= lock.mY2 && from->mBottomRightY >= lock.mY1;
        for (const relive::Path_Teleporter* to : all)
        {
            if (its && to != from && to->mTeleporterId == from->mOtherTeleporterId)
            {
                lock.mInputs[0] = (to->mTopLeftX + to->mBottomRightX) / 2;
                lock.mInputs[1] = to->mBottomRightY;
            }
        }
    }
}

void AeSide::ReadTheGlukkons(Reading& reading)
{
    World& world = reading.mWorld;
    world.mGlukkons.clear();
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        Entity& e = world.mEntities[k];
        if (e.mKind == EntityKind::eVoiceLock)
        {
            ReadWhereItPutsHim(reading, e);
        }
        if (e.mKind != EntityKind::eGlukkon)
        {
            continue;
        }
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
        GlukkonAt at = OfTheData(world, e, *static_cast<const relive::Path_Glukkon*>(pTlv));
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            // (one that waits for its switch has no type, so its TLV's id is what tells it: only a Glukkon is made from that)
            BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            if (pObj && !pObj->GetDead() && pObj->VTlvId() == e.mGuid)
            {
                ReadOne(*pObj, at);
            }
        }
        e.mLive = at.mState == GlukkonAt::State::eThere && at.mGuid.IsValid();
        e.mLiveX = at.mX;
        e.mLiveY = at.mY;
        world.mGlukkons.push_back(at);
    }
}

Talk AeSide::VoiceLockTalk(const Guid& tlvGuid)
{
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eHelpPhone && pObj->VTlvId() == tlvGuid)
        {
            const ::GlukkonSwitch* lock = static_cast<const ::GlukkonSwitch*>(pObj);
            return lock->WantsHey() ? Talk::eWantsHello : lock->WantsDoIt() ? Talk::eWantsCode : Talk::eNot;
        }
    }
    return Talk::eGone;
}

s32 AeSide::GlukkonJump() const
{
    return ::Glukkon::JumpLength();
}

} // namespace Bot
