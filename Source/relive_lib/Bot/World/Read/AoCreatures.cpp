#include "../GameViewHelpers.hpp"

namespace Bot {

// AO: where each Scrab is, which of the path's it is, and whether it is fighting or chasing.
void GameView::ReadAoScrabs(Reading& reading)
{
    World& world = reading.mWorld;

    // AO's Scrabs: where they are and which of the path's, as AE's above. mMotion is in AE's numbers for what is
    // asked of it (0 stands, 26 howls; AO's are 1 and 20), anything else 100 on from AO's own.
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->Type() != ReliveTypes::eScrab)
        {
            continue;
        }
        ScrabAt scrab;
        // (AO's Scrab keeps the TLV it came from in a field of its own)
        const Guid& tlvId = static_cast<const AO::Scrab*>(pObj)->field_134_tlvInfo;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eScrab && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == tlvId)
            {
                scrab.mId = world.mEntities[k].mId;
            }
        }
        if (scrab.mId != 0 && pObj->mHealth <= FP_FromInteger(0))
        {
        }
        if (pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        scrab.mX = FP_GetExponent(pObj->mXPos);
        scrab.mY = FP_GetExponent(pObj->mYPos);
        scrab.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        scrab.mPossessed = pObj->GetPossessed();
        const s32 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        scrab.mMotion = motion == static_cast<s32>(AO::eScrabMotions::Motion_1_Stand) ? 0 : motion == static_cast<s32>(AO::eScrabMotions::Motion_20_HowlBegin) ? 26 : 100 + motion;
        scrab.mFacesLeft = pObj->GetAnimation().GetFlipX();
        scrab.mFighting = static_cast<const AO::Scrab*>(pObj)->Fighting();
        scrab.mChasing = static_cast<const AO::Scrab*>(pObj)->Chasing();
        world.mScrabs.push_back(scrab);
    }
}

// AO: where each Paramite is and what its brain is doing; a dead one is gone from the map.
void GameView::ReadAoParamites(Reading& reading)
{
    World& world = reading.mWorld;

    // AO's Paramites, as AE's above. AO's brains are put in AE's numbers (AO's 0 patrol, 1 up its web, 2 stung by
    // bees, 3 dead, 4 after him, 5 after meat): 0, 3, 1, 1, 2, 5. Its sub states and motions are AO's own.
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (one dead is gone, while it still lies there dying: its TLV is only marked when the object goes, a while after,
        // and till then it was taken for where the map puts it, at its floor's corner (World::ParamiteCornerSwitch).
        // paramonia_temple path 5: the Paramite of 465 crushed at 2477 by the rock of foot switch 8, and the plan was for
        // leading it off again.)
        if (pObj && pObj->Type() == ReliveTypes::eParamite && !pObj->GetDead() && pObj->mHealth <= FP_FromInteger(0))
        {
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == static_cast<const AO::Paramite*>(pObj)->field_12C_tlvInfo)
                {
                    world.mEntities[k].mGone = true;
                }
            }
        }
        if (!pObj || pObj->Type() != ReliveTypes::eParamite || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        const AO::Paramite* game = static_cast<const AO::Paramite*>(pObj);
        ParamiteAt paramite;
        // (AO's Paramite keeps the TLV it came from in a field of its own)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == game->field_12C_tlvInfo)
            {
                paramite.mId = world.mEntities[k].mId;
            }
        }
        paramite.mX = FP_GetExponent(pObj->mXPos);
        paramite.mY = FP_GetExponent(pObj->mYPos);
        paramite.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        paramite.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        paramite.mFacesLeft = pObj->GetAnimation().GetFlipX();
        paramite.mBrain = game->mBrainState == &AO::Paramite::Brain_1_SurpriseWeb ? 3 : game->mBrainState == &AO::Paramite::Brain_2_Struggling || game->mBrainState == &AO::Paramite::Brain_3_Death ? 1 : game->mBrainState == &AO::Paramite::Brain_4_ChasingAbe ? 2 : game->mBrainState == &AO::Paramite::Brain_5_SpottedMeat ? 5 : 0;
        paramite.mChasing = game->mBrainState == &AO::Paramite::Brain_4_ChasingAbe;
        paramite.mAfterMeat = game->mBrainState == &AO::Paramite::Brain_5_SpottedMeat;
        paramite.mEating = paramite.mAfterMeat && game->mCurrentMotion == AO::eParamiteMotions::Motion_23_Eating;
        paramite.mMeal = paramite.mEating ? game->mMeat : Guid{};
        world.mParamites.push_back(paramite);
    }
}

} // namespace Bot
