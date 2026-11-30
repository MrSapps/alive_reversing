#include "stdafx.h"
#include "../relive_lib/GameObjects/BaseThrowable.hpp"
#include "../relive_lib/ShadowZoneColour.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "MeatSack.hpp"
#include "Map.hpp"
#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "Path.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/GameObjects/ThrowableArray.hpp"
#include "Sfx.hpp"
#include "Math.hpp"
#include "Abe.hpp"
#include "../relive_lib/GameObjects/SackLook.hpp"
#include "Meat.hpp"


void MeatSack::LoadAnimations(const relive::Path_MeatSack* pTlv, const Guid& tlvId)
{
    mThemeHasHardHit = SackLook::Load(mResMan, mMap, pTlv->mTheme, PathThrowable::eMeat, tlvId, mLoadedAnims);
}

MeatSack::MeatSack(relive::Path_MeatSack* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAliveGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eMeatSack);

    LoadAnimations(pTlv, tlvId);

    Animation_Init(GetAnimRes(AnimId::Sack_Themed_Idle));
    SetLevelTint("meat_sack");

    SetApplyShadowZoneColour(ShadowZoneColour::ObjectApplies(ReliveTypes::eMeatSack, GetGameType() == GameType::eAe));
    mTlvId = tlvId;

    mHasBeenHit = false;

    mXPos = FP_FromInteger(pTlv->mTopLeftX);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);

    mTlvVelX = FP_FromRaw(pTlv->mVelX << 8);

    // Throw the meat up into the air as it falls from the sack
    mTlvVelY = -FP_FromRaw(pTlv->mVelY << 8);

    if (pTlv->mMeatFallDirection == relive::reliveXDirection::eLeft)
    {
        mTlvVelX = -mTlvVelX;
    }

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        GetAnimation().SetRenderLayer(Layer::eLayer_8);
        SetScale(Scale::Bg);
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
        GetAnimation().SetRenderLayer(Layer::eLayer_27);
        SetScale(Scale::Fg);
    }

    mMeatAmount = pTlv->mMeatAmount;

    CreateShadow();
}

MeatSack::~MeatSack()
{
    mMap.TLV_Reset(mTlvId);
}

void MeatSack::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (GetAnimation().GetCurrentFrame() == 2)
    {
        if (mPlayWobbleSound)
        {
            if (Math_NextRandom() < 40u)
            {
                mPlayWobbleSound = false;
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
        const PSX_RECT abeRect = gAbe->VGetBoundingRect();
        const PSX_RECT ourRect = VGetBoundingRect();

        if (ourRect.Overlaps(abeRect) && GetSpriteScale() == gAbe->GetSpriteScale())
        {
            if (gThrowableArray)
            {
                if (gThrowableArray->mCount > 0)
                {
                    GetAnimation().Set_Animation_Data(GetAnimRes(SackLook::HitAnim(false, mThemeHasHardHit)));
                    mHasBeenHit = true;
                    return;
                }
            }
            else
            {
                gThrowableArray = relive_new ThrowableArray(mResMan, mMap);
            }

            gThrowableArray->Add(mMeatAmount);

            // The path's throwable comes out of the sack (its own kind where the path has none)
            auto pMeat = Make_Throwable(SackThrowable(mMap, PathThrowable::eMeat), mXPos, mYPos - FP_FromInteger(30), mMeatAmount, mResMan, mMap);
            if (pMeat)
            {
                pMeat->VThrow(mTlvVelX, mTlvVelY);
                pMeat->SetSpriteScale(GetSpriteScale());
            }

            SfxPlayMono(relive::SoundEffects::SackHit, 0);
            Environment_SFX(EnvironmentSfx::eDeathNoise_7, 0, 0x7FFF, 0, mMap);

            GetAnimation().Set_Animation_Data(GetAnimRes(SackLook::HitAnim(false, mThemeHasHardHit)));
            mHasBeenHit = true;
        }
    }
}

void MeatSack::VScreenChanged()
{
    SetDead(true);
}

void MeatSack::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    MeatSackSaveState data = {};
    data.mHasBeenHit = mHasBeenHit;
    data.mMeatAmount = mMeatAmount;
    data.mPlayWobbleSound = mPlayWobbleSound;
    pSaveBuffer.Write(data);
}

void MeatSack::RestoreFromSaveState(const MeatSackSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj || pObj->Type() != ReliveTypes::eMeatSack)
    {
        return;
    }
    MeatSack* p = static_cast<MeatSack*>(pObj);
    p->mHasBeenHit = state.mHasBeenHit;
    p->mMeatAmount = state.mMeatAmount;
    p->mPlayWobbleSound = state.mPlayWobbleSound;
}
