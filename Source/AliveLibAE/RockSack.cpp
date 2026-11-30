#include "stdafx.h"
#include "../relive_lib/GameObjects/BaseThrowable.hpp"
#include "../relive_lib/ShadowZoneColour.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "RockSack.hpp"
#include "../relive_lib/BaseMap.hpp"
#include "Rock.hpp"
#include "../relive_lib/Function.hpp"
#include "../relive_lib/GameObjects/ThrowableArray.hpp"
#include "stdlib.hpp"
#include "../relive_lib/Shadow.hpp"
#include "Sfx.hpp"
#include "../relive_lib/Events.hpp"
#include "Abe.hpp"
#include "../relive_lib/GameObjects/SackLook.hpp"
#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "Path.hpp"
#include "Math.hpp"

void RockSack::LoadAnimations(const relive::Path_RockSack* pTlv, const Guid& tlvId)
{
    mThemeHasHardHit = SackLook::Load(mResMan, mMap, pTlv->mTheme, PathThrowable::eRock, tlvId, mLoadedAnims);
}

RockSack::RockSack(relive::Path_RockSack* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAliveGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eRockSack);

    LoadAnimations(pTlv, tlvId);
    Animation_Init(GetAnimRes(AnimId::Sack_Themed_Idle));

    GetAnimation().SetSemiTrans(false);

    SetApplyShadowZoneColour(ShadowZoneColour::ObjectApplies(ReliveTypes::eRockSack, GetGameType() == GameType::eAe));

    mTlvId = tlvId;
    mHasBeenHit = false;
    mXPos = FP_FromInteger((pTlv->mTopLeftX + pTlv->mBottomRightX) / 2);
    mYPos = FP_FromInteger(pTlv->mBottomRightY);
    mTlvVelX = FP_FromRaw(pTlv->mVelX << 8);
    mTlvVelY = FP_FromRaw(-256 * pTlv->mVelY);

    if (pTlv->mRockFallDirection == relive::reliveXDirection::eLeft)
    {
        mTlvVelX = -mTlvVelX;
    }

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        SetScale(Scale::Bg);
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
        SetScale(Scale::Fg);
    }

    mRockAmount = pTlv->mRockAmount;
    mPlayWobbleSound = true;
    mForceWobbleSound = true;

    CreateShadow();

    SetDoPurpleLightEffect(true);
}

RockSack::~RockSack()
{
    mMap.TLV_Reset(mTlvId);
}

void RockSack::VScreenChanged()
{
    SetDead(true);
}

void RockSack::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (GetAnimation().GetCurrentFrame() == 2)
    {
        if (mPlayWobbleSound)
        {
            if (Math_NextRandom() < 40u || mForceWobbleSound)
            {
                mPlayWobbleSound = false;
                mForceWobbleSound = false;
                SFX_Play_Pitch(relive::SoundEffects::SackWobble, 24, Math_RandomRange(-2400, -2200));
            }
        }
    }
    else
    {
        mPlayWobbleSound = true;
    }

    if (mHasBeenHit)
    {
        if (GetAnimation().GetIsLastFrame())
        {
            GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Sack_Themed_Idle));
            mHasBeenHit = false;
        }
    }
    else
    {
        if (GetAnimation().GetFrameChangeCounter() == 0)
        {
            GetAnimation().SetFrameChangeCounter(Math_RandomRange(2, 10));
        }

        const PSX_RECT bPlayerRect = gAbe->VGetBoundingRect();
        const PSX_RECT bRect = VGetBoundingRect();

        if (bRect.x <= bPlayerRect.w 
            && bRect.w >= bPlayerRect.x 
            && bRect.h >= bPlayerRect.y 
            && bRect.y <= bPlayerRect.h 
            && GetSpriteScale() == gAbe->GetSpriteScale())
        {
            if (gThrowableArray)
            {
                if (gThrowableArray->mCount)
                {
                    if (gAbe->mCurrentMotion == eAbeMotions::Motion_31_RunJumpMid_452C10)
                    {
                        GetAnimation().Set_Animation_Data(GetAnimRes(SackLook::HitAnim(true, mThemeHasHardHit)));
                    }
                    else
                    {
                        GetAnimation().Set_Animation_Data(GetAnimRes(SackLook::HitAnim(false, mThemeHasHardHit)));
                    }
                    mHasBeenHit = true;
                    return;
                }
            }
            else
            {
                gThrowableArray = relive_new ThrowableArray(mResMan, mMap);
            }

            gThrowableArray->Add(mRockAmount);

            // The path's throwable comes out of the sack (its own kind where the path has none)
            auto pRock = Make_Throwable(SackThrowable(mMap, PathThrowable::eRock), mXPos, mYPos - FP_FromInteger(30), mRockAmount, mResMan, mMap);
            if (pRock)
            {
                pRock->VThrow(mTlvVelX, mTlvVelY);
            }

            SfxPlayMono(relive::SoundEffects::SackHit, 0);
            Environment_SFX(EnvironmentSfx::eDeathNoise_7, 0, 0x7FFF, 0, mMap);

            if (gAbe->mCurrentMotion == eAbeMotions::Motion_31_RunJumpMid_452C10)
            {
                GetAnimation().Set_Animation_Data(GetAnimRes(SackLook::HitAnim(true, mThemeHasHardHit)));
            }
            else
            {
                GetAnimation().Set_Animation_Data(GetAnimRes(SackLook::HitAnim(false, mThemeHasHardHit)));
            }

            mHasBeenHit = true;
        }
    }
}

void RockSack::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    RockSackSaveState data = {};
    data.mHasBeenHit = mHasBeenHit;
    data.mRockAmount = mRockAmount;
    data.mPlayWobbleSound = mPlayWobbleSound;
    data.mForceWobbleSound = mForceWobbleSound;
    pSaveBuffer.Write(data);
}

void RockSack::RestoreFromSaveState(const RockSackSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj || pObj->Type() != ReliveTypes::eRockSack)
    {
        return;
    }
    RockSack* p = static_cast<RockSack*>(pObj);
    p->mHasBeenHit = state.mHasBeenHit;
    p->mRockAmount = state.mRockAmount;
    p->mPlayWobbleSound = state.mPlayWobbleSound;
    p->mForceWobbleSound = state.mForceWobbleSound;
}
