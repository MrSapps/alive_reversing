#include "stdafx.h"
#include "../relive_lib/GameObjects/BaseThrowable.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "BoneBag.hpp"
#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "Map.hpp"
#include "Path.hpp"
#include "../relive_lib/Events.hpp"
#include "Math.hpp"
#include "Sfx.hpp"
#include "../relive_lib/GameObjects/ThrowableArray.hpp"
#include "Abe.hpp"
#include "../relive_lib/GameObjects/SackLook.hpp"
#include "Bone.hpp"


void BoneBag::LoadAnimations(const relive::Path_BoneBag* pTlv, const Guid& tlvId)
{
    mThemeHasHardHit = SackLook::Load(mResMan, mMap, pTlv->mTheme, PathThrowable::eBone, tlvId, mLoadedAnims);
}

BoneBag::BoneBag(relive::Path_BoneBag* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAliveGameObject(0, resMan, map),
    mTlvInfo(tlvId),
    mTlvVelX(FP_FromRaw(pTlv->mVelX << 8)),
    mTlvVelY(FP_FromRaw(-256 * pTlv->mVelY)), // TODO: << 8 negated ??
    mBoneAmount(pTlv->mBoneAmount)
{
    SetType(ReliveTypes::eBoneBag);

    LoadAnimations(pTlv, tlvId);
    Animation_Init(GetAnimRes(AnimId::Sack_Themed_Idle));
    GetAnimation().SetSemiTrans(false);
    SetLevelTint("bone_bag");

    mXPos = FP_FromInteger((pTlv->mTopLeftX + pTlv->mBottomRightX) / 2);
    mYPos = FP_FromInteger(pTlv->mBottomRightY);

    SetApplyShadowZoneColour(false);

    mTlvVelX = FP_FromRaw(pTlv->mVelX << 8);
    mTlvVelY = FP_FromRaw(-256 * pTlv->mVelY); 

    if (pTlv->mBoneFallDirection == relive::reliveXDirection::eLeft)
    {
        mTlvVelX = -mTlvVelX;
    }

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        SetScale(Scale::Bg);
    }
    else if (pTlv->mScale == relive::reliveScale::eFull)
    {
        SetSpriteScale(FP_FromInteger(1));
        SetScale(Scale::Fg);
    }

    CreateShadow();
}

void BoneBag::VScreenChanged()
{
    SetDead(true);
}

BoneBag::~BoneBag()
{
    mMap.TLV_Reset(mTlvInfo);
}

void BoneBag::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (GetAnimation().GetCurrentFrame() == 2)
    {
        if (mPlayWobbleSound)
        {
            if (Math_NextRandom() < 40 || mForcePlayWobbleSound)
            {
                mPlayWobbleSound = false;
                mForcePlayWobbleSound = false;
                SFX_Play_Pitch(relive::SoundEffects::SackWobble, 24, Math_RandomRange(-2400, -2200));
            }
        }
    }
    else
    {
        mPlayWobbleSound = false;
    }

    if (mHasBeenHit)
    {
        if (mHasBeenHit != 1)
        {
            return;
        }

        if (!GetAnimation().GetIsLastFrame())
        {
            return;
        }

        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Sack_Themed_Idle));
        mHasBeenHit = false;
        return;
    }

    if (GetAnimation().GetFrameChangeCounter() == 0)
    {
        GetAnimation().SetFrameChangeCounter(Math_RandomRange(2, 10));
    }

    const PSX_RECT bPlayerRect = gAbe->VGetBoundingRect();
    const PSX_RECT bRect = VGetBoundingRect();

    if (bRect.x <= bPlayerRect.w && bRect.w >= bPlayerRect.x && bRect.h >= bPlayerRect.y && bRect.y <= bPlayerRect.h && GetSpriteScale() == gAbe->GetSpriteScale())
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

        gThrowableArray->Add(mBoneAmount);

        // The path's throwable comes out of the bag (its own kind where the path has none)
        auto pBone = Make_Throwable(SackThrowable(mMap, PathThrowable::eBone), mXPos, mYPos - FP_FromInteger(30), mBoneAmount, mResMan, mMap);
        if (pBone)
        {
            pBone->SetSpriteScale(GetSpriteScale());
            pBone->SetScale(GetScale());

            pBone->VThrow(mTlvVelX, mTlvVelY);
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

void BoneBag::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    BoneBagSaveState data = {};
    data.mHasBeenHit = mHasBeenHit;
    data.mPlayWobbleSound = mPlayWobbleSound;
    data.mForcePlayWobbleSound = mForcePlayWobbleSound;
    data.mBoneAmount = mBoneAmount;
    pSaveBuffer.Write(data);
}

void BoneBag::RestoreFromSaveState(const BoneBagSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj || pObj->Type() != ReliveTypes::eBoneBag)
    {
        return;
    }
    BoneBag* p = static_cast<BoneBag*>(pObj);
    p->mHasBeenHit = state.mHasBeenHit;
    p->mPlayWobbleSound = state.mPlayWobbleSound;
    p->mForcePlayWobbleSound = state.mForcePlayWobbleSound;
    p->mBoneAmount = state.mBoneAmount;
}
