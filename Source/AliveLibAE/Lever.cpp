#include "stdafx.h"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "Lever.hpp"
#include "../relive_lib/Collisions.hpp"
#include "stdlib.hpp"
#include "../relive_lib/Events.hpp"
#include "Sfx.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Grid.hpp"
#include "Map.hpp"
#include "Path.hpp"

static const TintEntry kLeverTints[16] = {
    {EReliveLevelIds::eMenu, 127u, 127u, 127u},
    {EReliveLevelIds::eMines, 127u, 127u, 127u},
    {EReliveLevelIds::eNecrum, 127u, 127u, 127u},
    {EReliveLevelIds::eMudomoVault, 127u, 127u, 127u},
    {EReliveLevelIds::eMudancheeVault, 127u, 127u, 127u},
    {EReliveLevelIds::eFeeCoDepot, 127u, 127u, 127u},
    {EReliveLevelIds::eBarracks, 127u, 127u, 127u},
    {EReliveLevelIds::eMudancheeVault_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBonewerkz, 127u, 127u, 127u},
    {EReliveLevelIds::eBrewery, 127u, 127u, 127u},
    {EReliveLevelIds::eBrewery_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eMudomoVault_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBarracks_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBonewerkz_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eCredits, 127u, 127u, 127u}};

void Lever::LoadAnimations(const relive::Path_Lever* pTlv, const Guid& tlvId)
{
    const std::string& theme = mResMan.ResolveTheme(ThemedType::eLever, pTlv->mTheme, "Lever", tlvId).mImages;
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Lever_Themed_Pull_Release_Left, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Lever_Themed_Pull_Release_Right, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Lever_Themed_Idle, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Lever_Themed_Pull_Left, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Lever_Themed_Pull_Right, theme));
}

Lever::Lever(relive::Path_Lever* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eLever);

    LoadAnimations(pTlv, tlvId);
    Animation_Init(GetAnimRes(AnimId::Lever_Themed_Idle));

    GetAnimation().SetSemiTrans(true);
    mSwitchId = pTlv->mSwitchId;
    mAction = pTlv->mAction;
    mPersistOffscreen = pTlv->mPersistOffscreen;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_Half_6);
        SetScale(Scale::Bg);
    }
    else if (pTlv->mScale == relive::reliveScale::eFull)
    {
        SetSpriteScale(FP_FromInteger(1));
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_25);
        SetScale(Scale::Fg);
    }

    SetTint(kLeverTints, mMap.mCurrentLevel);
    mXPos = FP_FromInteger((pTlv->mTopLeftX + pTlv->mBottomRightX) / 2);
    mXPos = FP_FromInteger(SnapToXGrid_AE(GetSpriteScale(), FP_GetExponent(mXPos)));
    mYPos = FP_FromInteger(pTlv->mTopLeftY);

    PathLine* pPathLine = nullptr;
    FP hitX = {};
    FP hitY = {};
    if (gCollisions->Raycast(
            mXPos,
            mYPos,
            mXPos,
            mYPos + FP_FromInteger(24),
            &pPathLine,
            &hitX,
            &hitY,
            GetScale() == Scale::Fg ? kFgFloor : kBgFloor))
    {
        mYPos = hitY;
    }

    mOnSound = pTlv->mOnSound;
    mOffSound = pTlv->mOffSound;
    mTlvId = tlvId;
    mSoundDirection = pTlv->mSoundDirection;

    mState = LeverState::eWaiting_0;
    SetDoPurpleLightEffect(true);
}

Lever::~Lever()
{
    mMap.TLV_Reset(mTlvId);
}

void Lever::VScreenChanged()
{
    if (!mPersistOffscreen || mMap.LevelChanged() || mMap.PathChanged())
    {
        SetDead(true);
    }
}

void Lever::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (mState == LeverState::ePulled_1)
    {
        if (GetAnimation().GetCurrentFrame() == 3)
        {
            SfxPlayMono(relive::SoundEffects::LeverPull, 0);
        }

        if (GetAnimation().GetIsLastFrame())
        {
            if (mMap.mCurrentLevel == EReliveLevelIds::eMines
                || mMap.mCurrentLevel == EReliveLevelIds::eBonewerkz
                || mMap.mCurrentLevel == EReliveLevelIds::eBonewerkz_Ender
                || mMap.mCurrentLevel == EReliveLevelIds::eFeeCoDepot
                || mMap.mCurrentLevel == EReliveLevelIds::eFeeCoDepot_Ender
                || mMap.mCurrentLevel == EReliveLevelIds::eBarracks
                || mMap.mCurrentLevel == EReliveLevelIds::eBarracks_Ender
                || mMap.mCurrentLevel == EReliveLevelIds::eBrewery
                || mMap.mCurrentLevel == EReliveLevelIds::eBrewery_Ender)
            {
                SFX_Play_Pitch(relive::SoundEffects::IndustrialTrigger, 30, 400);
            }

            mState = LeverState::eFinished_2;

            if (mPulledFromLeft)
            {
                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Lever_Themed_Pull_Release_Left));
            }
            else
            {
                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Lever_Themed_Pull_Release_Right));
            }

            const s32 switch_state = SwitchStates_Get(mSwitchId);
            SwitchStates_Do_Operation(mSwitchId, mAction);
            const s32 switch_state_after_op = SwitchStates_Get(mSwitchId);
            if (switch_state != switch_state_after_op)
            {
                s32 volLeft = 0;
                s32 volRight = 0;

                if (mSoundDirection == relive::Path_Lever::LeverSoundDirection::eLeft)
                {
                    volLeft = 1;
                    volRight = 0;
                }
                else if (mSoundDirection == relive::Path_Lever::LeverSoundDirection::eRight)
                {
                    volLeft = 0;
                    volRight = 1;
                }
                else
                {
                    volLeft = 1;
                    volRight = 1;
                }

                if (switch_state_after_op)
                {
                    switch (mOnSound)
                    {
                        case relive::Path_Lever::LeverSoundType::eWell:
                            SFX_Play_Stereo(relive::SoundEffects::WellExit, 80 * volLeft + 25, 80 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eSwitchBellHammer:
                            SFX_Play_Stereo(relive::SoundEffects::SwitchUnknownTrigger, 100 * volLeft + 25, 100 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eDoor:
                            SFX_Play_Stereo(relive::SoundEffects::DoorEffect, 75 * volLeft + 15, 75 * volRight + 15);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eElectricWall:
                            SFX_Play_Stereo(relive::SoundEffects::Zap1, 35 * volLeft + 25, 35 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eSecurityOrb:
                            SFX_Play_Stereo(relive::SoundEffects::SecurityOrb, 35 * volLeft + 25, 35 * volRight + 25);
                            return;

                        case relive::Path_Lever::LeverSoundType::eLift:
                            SFX_Play_Stereo(relive::SoundEffects::LiftStop, 35 * volLeft + 25, 35 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        default:
                            return;
                    }
                }
                else
                {
                    switch (mOffSound)
                    {
                        case relive::Path_Lever::LeverSoundType::eWell:
                            SFX_Play_Stereo(relive::SoundEffects::WellExit, 80 * volLeft + 25, 80 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eSwitchBellHammer:
                            SFX_Play_Stereo(relive::SoundEffects::SwitchUnknownTrigger, 110 * volLeft + 25, 110 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eDoor:
                            SFX_Play_Stereo(relive::SoundEffects::DoorEffect, 75 * volLeft + 15, 75 * volRight + 15);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eElectricWall:
                            SFX_Play_Stereo(relive::SoundEffects::Zap1, 80 * volLeft + 25, 80 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        case relive::Path_Lever::LeverSoundType::eSecurityOrb:
                            SFX_Play_Stereo(relive::SoundEffects::SecurityOrb, 35 * volLeft + 75, 35 * volRight + 75);
                            break;

                        case relive::Path_Lever::LeverSoundType::eLift:
                            SFX_Play_Stereo(relive::SoundEffects::LiftStop, 35 * volLeft + 25, 35 * volRight + 25);
                            EventBroadcast(Event::kEventNoise, this);
                            EventBroadcast(Event::kEventSuspiciousNoise, this);
                            break;

                        default:
                            return;
                    }
                }
            }
        }
    }
    else if (mState == LeverState::eFinished_2)
    {
        if (GetAnimation().GetForwardLoopCompleted())
        {
            mState = LeverState::eWaiting_0;
            GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Lever_Themed_Idle));
        }
    }
}

s16 Lever::VPull(s16 bLeftDirection)
{
    if (mState != LeverState::eWaiting_0)
    {
        return 0;
    }

    mState = LeverState::ePulled_1;

    if (bLeftDirection)
    {
        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Lever_Themed_Pull_Left));
        mPulledFromLeft = true;
    }
    else
    {
        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Lever_Themed_Pull_Right));
        mPulledFromLeft = false;
    }

    return 1;
}

void Lever::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    LeverSaveState data = {};
    data.mState = static_cast<s32>(mState);
    data.mPulledFromLeft = mPulledFromLeft;
    pSaveBuffer.Write(data);
}

void Lever::RestoreFromSaveState(const LeverSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj || pObj->Type() != ReliveTypes::eLever)
    {
        return;
    }
    Lever* p = static_cast<Lever*>(pObj);
    p->mState = static_cast<LeverState>(state.mState);
    p->mPulledFromLeft = state.mPulledFromLeft;
}
