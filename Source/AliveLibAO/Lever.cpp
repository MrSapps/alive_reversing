#include "stdafx_ao.h"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/Function.hpp"
#include "Lever.hpp"
#include "../relive_lib/ObjectInit/LeverInit.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Events.hpp"
#include "Sfx.hpp"
#include "Map.hpp"
#include "Path.hpp"

namespace AO {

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

    // Where a lever is is LeverInit's
    const LeverInit::Result init = LeverInit::Run(*pTlv, Placement::Game::eAo, {}, gCollisions->Lines());
    mXPos = FP_FromInteger(init.mStanding.mX);
    mSwitchId = pTlv->mSwitchId;
    mYPos = FP_FromRaw(init.mStanding.mYFixed);
    mAction = pTlv->mAction;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_Half_6);
        SetScale(Scale::Bg);
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_25);
        SetScale(Scale::Fg);
    }

    mOnSound = pTlv->mOnSound;
    mOffSound = pTlv->mOffSound;
    mTlvId = tlvId;
    mSoundDirection = pTlv->mSoundDirection;

    mState = LeverState::eWaiting_0;
}

Lever::~Lever()
{
    mMap.TLV_Reset(mTlvId);
}

void Lever::VScreenChanged()
{
    SetDead(true);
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
            EventBroadcast(Event::kEventNoise, this);
            EventBroadcast(Event::kEventSuspiciousNoise, this);
            if (mMap.mCurrentLevel == EReliveLevelIds::eRuptureFarms
                || mMap.mCurrentLevel == EReliveLevelIds::eBoardRoom
                || mMap.mCurrentLevel == EReliveLevelIds::eRuptureFarmsReturn)
            {
                SfxPlayMono(relive::SoundEffects::IndustrialTrigger, 60);
            }
            mState = LeverState::eFinished_2;

            AnimId animId = AnimId::None;
            if (mPulledFromLeft)
            {
                animId = AnimId::Lever_Themed_Pull_Release_Left;
            }
            else
            {
                animId = AnimId::Lever_Themed_Pull_Release_Right;
            }

            GetAnimation().Set_Animation_Data(GetAnimRes(animId));

            const auto oldSwitchState = SwitchStates_Get(mSwitchId);
            SwitchStates_Do_Operation(mSwitchId, mAction);
            const auto newSwitchState = SwitchStates_Get(mSwitchId);

            if (oldSwitchState != newSwitchState)
            {
                s32 leftVol = 0;
                s32 rightVol = 0;

                if (mSoundDirection == relive::Path_Lever::LeverSoundDirection::eLeft)
                {
                    leftVol = 1;
                    rightVol = 0;
                }
                else if (mSoundDirection == relive::Path_Lever::LeverSoundDirection::eRight)
                {
                    leftVol = 0;
                    rightVol = 1;
                }
                else
                {
                    leftVol = 1;
                    rightVol = 1;
                }

                if (SwitchStates_Get(mSwitchId))
                {
                    switch (mOnSound)
                    {
                        case relive::Path_Lever::LeverSoundType::eWell:
                            SFX_Play_Stereo(relive::SoundEffects::WellExit, 50 * leftVol + 10, 50 * rightVol + 10);
                            break;
                        case relive::Path_Lever::LeverSoundType::eSwitchBellHammer:
                            SFX_Play_Stereo(relive::SoundEffects::SwitchBellHammer, 100 * leftVol + 25, 100 * rightVol + 25);
                            return;
                        case relive::Path_Lever::LeverSoundType::eDoor:
                            SFX_Play_Stereo(relive::SoundEffects::DoorEffect, 75 * leftVol + 15, 75 * rightVol + 15);
                            break;
                        case relive::Path_Lever::LeverSoundType::eElectricWall:
                            SFX_Play_Stereo(relive::SoundEffects::Zap1, 35 * leftVol + 25, 35 * rightVol + 25);
                            break;
                        case relive::Path_Lever::LeverSoundType::eSecurityOrb:
                            SFX_Play_Stereo(relive::SoundEffects::SecurityOrb, 35 * leftVol + 25, 35 * rightVol + 25);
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
                            SFX_Play_Stereo(relive::SoundEffects::WellExit, 50 * leftVol + 10, 50 * rightVol + 10);
                            break;
                        case relive::Path_Lever::LeverSoundType::eSwitchBellHammer:
                            SFX_Play_Stereo(relive::SoundEffects::SwitchBellHammer, 110 * leftVol + 25, 110 * rightVol + 25);
                            break;
                        case relive::Path_Lever::LeverSoundType::eDoor:
                            SFX_Play_Stereo(relive::SoundEffects::DoorEffect, 75 * leftVol + 15, 75 * rightVol + 15);
                            break;
                        case relive::Path_Lever::LeverSoundType::eElectricWall:
                            SFX_Play_Stereo(relive::SoundEffects::Zap1, 80 * leftVol + 25, 80 * rightVol + 25);
                            break;
                        case relive::Path_Lever::LeverSoundType::eSecurityOrb:
                            SFX_Play_Stereo(relive::SoundEffects::SecurityOrb, 35 * leftVol + 75, 35 * rightVol + 75);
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
            GetAnimation().Set_Animation_Data(
                GetAnimRes(AnimId::Lever_Themed_Idle));
        }
    }
}




s32 Lever::VPull(s16 bLeftDirection)
{
    if (mState == LeverState::eWaiting_0)
    {
        mState = LeverState::ePulled_1;
        if (bLeftDirection)
        {
            GetAnimation().Set_Animation_Data(
                GetAnimRes(AnimId::Lever_Themed_Pull_Left));
            mPulledFromLeft = true;
        }
        else
        {
            GetAnimation().Set_Animation_Data(
                GetAnimRes(AnimId::Lever_Themed_Pull_Right));
            mPulledFromLeft = false;
        }
    }
    return SwitchStates_Get(mSwitchId);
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
    if (!pObj)
    {
        return;
    }
    Lever* p = static_cast<Lever*>(pObj);
    p->mState = static_cast<LeverState>(state.mState);
    p->mPulledFromLeft = state.mPulledFromLeft;
}

} // namespace AO
