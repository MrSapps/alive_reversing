#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/Mudokon.hpp"

// Exoddus' Mudokons, read into the same facts as Oddysee's: it waits for a word, it comes with him, it has answered. The tests are the game's own
// (Mudokon::ListensToAbe, WaitsForAWord, IsFollowingAbe), where its brain's states have their names.
// NOT DONE (plan section 4): the mood (sad, angry, wired, sick), what it works at, and that more than one may follow.
namespace Bot {

void AeSide::ReadTheMudokons(Reading& reading)
{
    World& world = reading.mWorld;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMudokon)
        {
            continue;
        }
        const ::Mudokon& game = static_cast<const ::Mudokon&>(*pObj);
        // (Exoddus' Mudokon keeps its TLV's id as its own: by that, wherever it has gone since)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eMudokon || e.mLive || pObj->mBaseGameObjectTlvInfo != static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                continue;
            }
            e.mLive = true;
            e.mLiveX = FP_GetExponent(pObj->mXPos);
            e.mLiveY = FP_GetExponent(pObj->mYPos);
            e.mLiveTop = pObj->VGetBoundingRect().y;
            e.mLiveFacingLeft = pObj->GetAnimation().GetFlipX();
            const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            e.mAct = pObj->mHealth > FP_FromInteger(0) ? GameSide::Now().MudAct(motion) : MudDoing::eDead;
            e.mAlerted = game.ListensToAbe();
            e.mWaitsForAWord = game.WaitsForAWord() && static_cast<::eMudMotions>(motion) == ::eMudMotions::Motion_0_Idle;
            e.mComesWithHim = game.IsFollowingAbe();
            e.mDucks = static_cast<::eMudMotions>(motion) == ::eMudMotions::Motion_53_Duck;
            e.mOnHisPlatform = ::gAbe && pObj->BaseAliveGameObject_PlatformId != Guid{} && pObj->BaseAliveGameObject_PlatformId == ::gAbe->BaseAliveGameObject_PlatformId;
            break;
        }
    }
}

} // namespace Bot
