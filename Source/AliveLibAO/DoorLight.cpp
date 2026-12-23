#include "stdafx_ao.h"
#include "../relive_lib/ShadowZoneColour.hpp"
#include "../relive_lib/WorldStatic.hpp"
#include "../relive_lib/Function.hpp"
#include "DoorLight.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Math.hpp"
#include "Engine.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "MusicTrigger.hpp"
#include "Abe.hpp"
#include "Midi.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "../relive_lib/Engine.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "Map.hpp"
#include "../relive_lib/LightLayout.hpp"

namespace AO {

static WorldStatic<s32> sNextDoorLightUpdate("AO.DoorLight.sNextDoorLightUpdate", -1);
static WorldStatic<s32> sDoorLightUpdateTimer("AO.DoorLight.sDoorLightUpdateTimer", 0);

DoorLight::DoorLight(relive::Path_LightEffect* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    mTlvId = tlvId;
    mWidth = pTlv->mSize;
    mHeight = pTlv->mSize;

    SetType(ReliveTypes::eNone);
    mHasSwitchId = false;
    mSwitchId = pTlv->mSwitchId;
    mSwitchState = SwitchStates_Get(pTlv->mSwitchId);

    // Which light, which animation, where and how big: LightLayout, which the editor draws the light from too
    static_assert(static_cast<s32>(relive::Path_LightEffect::Type::Star) == LightLayout::eStar && static_cast<s32>(relive::Path_LightEffect::Type::GoldGlow) == LightLayout::eGoldGlow
                      && static_cast<s32>(relive::Path_LightEffect::Type::GreenGlow) == LightLayout::eGreenGlow && static_cast<s32>(relive::Path_LightEffect::Type::FlintGlow) == LightLayout::eFlintGlow
                      && static_cast<s32>(relive::Path_LightEffect::Type::Switchable_RedGreenDoorLights) == LightLayout::eSwitchableRedGreenDoorLights
                      && static_cast<s32>(relive::Path_LightEffect::Type::Switchable_RedGreenHubLight) == LightLayout::eSwitchableRedGreenHubLight,
                  "LightLayout::Type is Path_LightEffect::Type");
    const LightLayout::Light light = LightLayout::For(static_cast<s32>(pTlv->mType), SwitchStates_Get(pTlv->mSwitchId) != 0, pTlv->mDirection == relive::reliveXDirection::eLeft, pTlv->mTopLeftX, pTlv->mTopLeftY, pTlv->mSize);
    switch (pTlv->mType)
    {
        case relive::Path_LightEffect::Type::GoldGlow:
        case relive::Path_LightEffect::Type::GreenGlow:
        case relive::Path_LightEffect::Type::FlintGlow:
        case relive::Path_LightEffect::Type::Switchable_RedGreenDoorLights:
        case relive::Path_LightEffect::Type::Switchable_RedGreenHubLight:
            mWidth = light.mWidth;
            mHeight = light.mHeight;
            mHasSwitchId = light.mTintBySwitch;
            mLoadedAnims.push_back(resMan.LoadAnimation(light.mAnim));
            Animation_Init(GetAnimRes(light.mAnim));
            break;

        default:
            break;
    }

    GetAnimation().SetFlipX(light.mFlipX);

    if (sNextDoorLightUpdate < 0)
    {
        sNextDoorLightUpdate = sGnFrame;
        sDoorLightUpdateTimer = sNextDoorLightUpdate + Math_RandomRange(30, 45);
    }

    GetAnimation().SetIgnorePosOffset(light.mIgnorePosOffset);

    SetApplyShadowZoneColour(ShadowZoneColour::ObjectApplies(ReliveTypes::eLightEffect, GetGameType() == GameType::eAe));
    GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_Half_17);
    GetAnimation().SetBlendMode(static_cast<relive::TBlendModes>(light.mBlendMode));

    GetAnimation().SetBlending(false);
    GetAnimation().SetSemiTrans(light.mSemiTrans);

    mXPos = FP_FromInteger(light.mX);

    SetSpriteScale(FP_FromInteger(1));
    mYPos = FP_FromInteger(light.mY);
}

DoorLight::~DoorLight()
{
    mMap.TLV_Reset(mTlvId);
}

void DoorLight::VScreenChanged()
{
    SetDead(true);
    sNextDoorLightUpdate = -1;
}

void DoorLight::VUpdate()
{
    if (static_cast<s32>(sGnFrame) > sDoorLightUpdateTimer)
    {
        sNextDoorLightUpdate = MakeTimer(Math_RandomRange(6, 20));
        sDoorLightUpdateTimer = sNextDoorLightUpdate + Math_RandomRange(30, 45);
        mRGB.SetRGB(32, 32, 32);
    }
    else if (static_cast<s32>(sGnFrame) >= sNextDoorLightUpdate)
    {
        const FP lightAngle = (FP_FromInteger(128) * FP_FromInteger(sGnFrame - sNextDoorLightUpdate) / FP_FromInteger(sDoorLightUpdateTimer - sNextDoorLightUpdate));

        const FP lightAngleCosine = -Math_Cosine(FP_GetExponent(lightAngle) & 0xFF);
        const s32 rgbVal = FP_GetExponent(FP_FromInteger(255) * lightAngleCosine) + 32;

        u8 rgb = 0;
        if (rgbVal <= 255)
        {
            rgb = rgbVal & 0xFF;
        }
        else
        {
            rgb = 255;
        }

        if (mHasSwitchId)
        {
            if (SwitchStates_Get(mSwitchId))
            {
                if (mSwitchState == 0)
                {
                    mSwitchState = 1;

                    if (sControlledCharacter == gAbe)
                    {
                        relive_new MusicTrigger(relive::Path_MusicTrigger::MusicTriggerMusicType::eSecretAreaShort, relive::Path_MusicTrigger::TriggeredBy::eTouching, 0, 15, mResMan, mMap);
                    }
                    else
                    {
                        SND_SEQ_Play(SeqId::eSaveTriggerMusic_45, 1, 127, 127);
                    }
                }
                mRGB.SetRGB(32, rgb, 32);
            }
            else
            {
                mRGB.SetRGB(rgb, 32, 32);
            }
        }
        else
        {
            mRGB.SetRGB(rgb, rgb, rgb);
        }
    }
}

void DoorLight::VRender(OrderingTable& ot)
{
    if (gNumCamSwappers == 0)
    {
        const FP xpos = FP_FromInteger(gScreenManager->mCamXOff) + mXPos - gScreenManager->mCamPos->x;
        const FP ypos = FP_FromInteger(gScreenManager->mCamYOff) + mYPos - gScreenManager->mCamPos->y;

        GetAnimation().SetRGB(mRGB.r, mRGB.g, mRGB.b);

        GetAnimation().VRender(
            FP_GetExponent(FP_FromInteger((FP_GetExponent(xpos) - mWidth / 2))),
            FP_GetExponent(FP_FromInteger((FP_GetExponent(ypos) - mHeight / 2))),
            ot,
            mWidth,
            mHeight);
    }
}

void DoorLight::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    DoorLightSaveState data = {};

    data.mTlvId = mTlvId;
    data.mSwitchState = mSwitchState;
    data.mRed = mRGB.r;
    data.mGreen = mRGB.g;
    data.mBlue = mRGB.b;

    pSaveBuffer.Write(data);
}

void DoorLight::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<DoorLightSaveState>();
    auto tlvIterator = map.TLV_From_Offset_Lvl_Cam(pState->mTlvId);
    auto pTlv = tlvIterator.GetTlvChecked<relive::Path_LightEffect>(ReliveTypes::eLightEffect);

    auto pLight = relive_new DoorLight(pTlv, pState->mTlvId, resMan, map);
    if (pLight)
    {
        pLight->mSwitchState = pState->mSwitchState;
        pLight->mRGB.SetRGB(pState->mRed, pState->mGreen, pState->mBlue);
    }
}

} // namespace AO
