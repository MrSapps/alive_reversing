#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/Fleech.hpp"
#include "../../../../AliveLibAE/Paramite.hpp"
#include "../../../../AliveLibAE/Scrab.hpp"

// Exoddus' Scrabs, Paramites and Fleeches: where each is and whether it is after somebody, by its own brain. A dead one is gone from the map.
namespace Bot {

static Entity* EntityOf(World& world, EntityKind kind, const Guid& tlv)
{
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        if (world.mEntities[k].mKind == kind && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == tlv)
        {
            return &world.mEntities[k];
        }
    }
    return nullptr;
}

static void ReadAScrab(World& world, const Entity* e, ::Scrab& game)
{
    ScrabAt scrab;
    scrab.mId = e ? e->mId : 0;
    scrab.mX = FP_GetExponent(game.mXPos);
    scrab.mY = FP_GetExponent(game.mYPos);
    scrab.mHalf = game.GetSpriteScale() != FP_FromInteger(1);
    scrab.mPossessed = game.GetPossessed();
    scrab.mFacesLeft = game.GetAnimation().GetFlipX();
    scrab.mFighting = game.BrainIs(&::Scrab::Brain_2_Fighting);
    scrab.mChasing = GameSide::Now().Hunts(game);
    world.mScrabs.push_back(scrab);
}

static void ReadAParamite(World& world, const Entity* e, ::Paramite& game)
{
    ParamiteAt paramite;
    paramite.mId = e ? e->mId : 0;
    paramite.mX = FP_GetExponent(game.mXPos);
    paramite.mY = FP_GetExponent(game.mYPos);
    paramite.mHalf = game.GetSpriteScale() != FP_FromInteger(1);
    paramite.mPossessed = game.GetPossessed();
    paramite.mFacesLeft = game.GetAnimation().GetFlipX();
    paramite.mChasing = GameSide::Now().ParamiteHunger(game) == 1;
    paramite.mAfterMeat = GameSide::Now().ParamiteHunger(game) == 2;
    paramite.mEating = paramite.mAfterMeat && game.VGetMotion(eMotionType::eCurrentMotion) == static_cast<s16>(::eParamiteMotions::Motion_40_Eating);
    paramite.mMeal = paramite.mEating ? game.MeatId() : Guid{};
    world.mParamites.push_back(paramite);
}

// It takes a key: it stands on a floor or hangs still in a web
bool AeSide::BeastTakesAKey(BaseAliveGameObject& beast)
{
    if (beast.Type() != ReliveTypes::eParamite && beast.Type() != ReliveTypes::eScrab)
    {
        return false;
    }
    const s16 motion = beast.VGetMotion(eMotionType::eCurrentMotion);
    const bool web = beast.Type() == ReliveTypes::eParamite && motion == static_cast<s16>(::eParamiteMotions::Motion_35_WebIdle);
    return web || motion == (beast.Type() == ReliveTypes::eParamite ? static_cast<s16>(::eParamiteMotions::Motion_0_Idle) : static_cast<s16>(::eScrabMotions::Motion_0_Stand));
}

void AeSide::ReadTheBeasts(Reading& reading)
{
    World& world = reading.mWorld;
    world.mHeldBeast = World::HeldBeast();
    world.mBeastsAreTaken = true;
    world.mScrabs.clear();
    world.mParamites.clear();
    for (Entity& e : world.mEntities)
    {
        e.mLive = e.mLive && e.mKind != EntityKind::eScrab && e.mKind != EntityKind::eParamite && e.mKind != EntityKind::eFleech;
    }
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        const ReliveTypes type = pObj ? pObj->Type() : ReliveTypes::eNone;
        if (type != ReliveTypes::eScrab && type != ReliveTypes::eParamite && type != ReliveTypes::eFleech)
        {
            continue;
        }
        Entity* e = EntityOf(world, type == ReliveTypes::eScrab ? EntityKind::eScrab : type == ReliveTypes::eParamite ? EntityKind::eParamite : EntityKind::eFleech, pObj->mBaseGameObjectTlvInfo);
        const bool dead = pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0);
        if (e)
        {
            e->mGone = e->mGone || dead;
            e->mLive = !dead;
            e->mLiveX = FP_GetExponent(pObj->mXPos);
            e->mLiveY = FP_GetExponent(pObj->mYPos);
        }
        if (dead)
        {
            continue;
        }
        if (e && type != ReliveTypes::eFleech && sControlledCharacter == pObj)
        {
            world.mHeldBeast = {e->mId, FP_GetExponent(pObj->mXPos), FP_GetExponent(pObj->mYPos), BeastTakesAKey(*pObj), type == ReliveTypes::eScrab && static_cast<::Scrab&>(*pObj).IsCharged()};
        }
        if (type == ReliveTypes::eScrab)
        {
            ReadAScrab(world, e, static_cast<::Scrab&>(*pObj));
        }
        else if (type == ReliveTypes::eParamite)
        {
            ReadAParamite(world, e, static_cast<::Paramite&>(*pObj));
        }
        else if (e)
        {
            const ::eFleechMotions motion = static_cast<::eFleechMotions>(pObj->VGetMotion(eMotionType::eCurrentMotion));
            e->mAsleep = motion == ::eFleechMotions::Motion_0_Sleeping || motion == ::eFleechMotions::Motion_17_SleepingWithTongue;
            e->mAfterHim = Now().Hunts(*pObj);
        }
    }
}

} // namespace Bot
