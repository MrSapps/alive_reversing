#include "stdafx.h"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/Function.hpp"
#include "FootSwitch.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "stdlib.hpp"
#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "Sfx.hpp"
#include "Abe.hpp"
#include "../relive_lib/GameObjects/Spark.hpp"
#include "../relive_lib/GameObjects/ParticleBurst.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Map.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"



void FootSwitch::LoadAnimations(const relive::Path_FootSwitch* pTlv, const Guid& tlvId)
{
    const std::string& theme = mResMan.ResolveTheme(ThemedType::eFootSwitch, pTlv->mTheme, "Foot switch", tlvId).mImages;
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::FootSwitch_Themed_Idle, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::FootSwitch_Themed_Pressed, theme));
}

FootSwitch::FootSwitch(relive::Path_FootSwitch* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eFootSwitch);

    LoadAnimations(pTlv, tlvId);

    Animation_Init(GetAnimRes(AnimId::FootSwitch_Themed_Idle));

    GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_25);

    SetLevelTint("foot_switch");

    mSwitchId = pTlv->mSwitchId;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        SetScale(Scale::Bg);
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_Half_6);
    }

    mState = States::eWaitForStepOnMe;
    mAction = pTlv->mAction;
    mTriggeredBy = pTlv->mTriggeredBy;

    const FP_Point place = PlaceOf(*pTlv);
    mXPos = place.x;
    mYPos = place.y;

    SetDoPurpleLightEffect(true);
    mCreateSparks = false;
    mTlvId = tlvId;
    mFindStander = true;
}

FootSwitch::~FootSwitch()
{
    mMap.TLV_Reset(mTlvId);
}

void FootSwitch::VUpdate()
{
    BaseAliveGameObject* pLastStoodOnMe = nullptr;
    if (mFindStander)
    {
        // TODO: Seems redundant
        mFindStander = false;
        pLastStoodOnMe = WhoIsStoodOnMe();
        if (pLastStoodOnMe)
        {
            mStoodOnMeId = pLastStoodOnMe->mBaseGameObjectId;
            GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::FootSwitch_Themed_Pressed));
            mState = States::eWaitForGetOffMe;
        }
    }
    else
    {
        pLastStoodOnMe = static_cast<BaseAliveGameObject*>(sObjectIds.Find_Impl(mStoodOnMeId));
    }

    switch (mState)
    {
        case States::eWaitForStepOnMe:
        {
            auto pStoodOnMeNow = WhoIsStoodOnMe();
            if (pStoodOnMeNow)
            {
                mStoodOnMeId = pStoodOnMeNow->mBaseGameObjectId;

                SwitchStates_Do_Operation(mSwitchId, mAction);
                mState = States::eWaitForGetOffMe;

                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::FootSwitch_Themed_Pressed));

                relive_new ParticleBurst(mXPos,
                                                            mYPos + FP_FromInteger(10),
                                                            3,
                                                            GetSpriteScale(),
                                                            BurstType::eBigRedSparks, mResMan, mMap,
                                                            9, true);

                if (mMap.GetLevelInfo().mSound.mIndustrialSteps)
                {
                    SFX_Play_Pitch(relive::SoundEffects::IndustrialTrigger, 30, 400);
                    SFX_Play_Pitch(relive::SoundEffects::IndustrialNoise1, 60, 800);
                }
                else
                {
                    SfxPlayMono(relive::SoundEffects::FootSwitchPress, 0);
                }
            }

            if (GetAnimation().GetCurrentFrame() == 0)
            {
                mCreateSparks = true;
                return;
            }

            if (mCreateSparks)
            {
                relive_new Spark(mXPos,
                                            mYPos + (GetSpriteScale() * FP_FromInteger(6)),
                                            GetSpriteScale(),
                                            10,
                                            100,
                                            255,
                                            SparkType::eSmallChantParticle_0, mResMan, mMap);

                relive_new ParticleBurst(mXPos,
                                                            mYPos + (GetSpriteScale() * FP_FromInteger(10)),
                                                            1,
                                                            GetSpriteScale(),
                                                            BurstType::eBigRedSparks, mResMan, mMap,
                                                            9, true);

                mCreateSparks = false;
            }

            if (GetAnimation().GetCurrentFrame() == 0)
            {
                mCreateSparks = true;
            }
            break;
        }

        case States::eWaitForGetOffMe:
        {
            const PSX_RECT bRect = VGetBoundingRect();

            // Have they left the switch or died?
            if (!pLastStoodOnMe || pLastStoodOnMe->mXPos < FP_FromInteger(bRect.x) || pLastStoodOnMe->mXPos > FP_FromInteger(bRect.w) || pLastStoodOnMe->GetDead())
            {
                mState = States::eWaitForStepOnMe;
                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::FootSwitch_Themed_Idle));
                mStoodOnMeId = Guid{};
            }
            break;
        }

        default:
            break;
    }
}

void FootSwitch::VScreenChanged()
{
    SetDead(true);
}

FP_Point FootSwitch::PlaceOf(const relive::Path_FootSwitch& tlv)
{
    return {FP_FromInteger((tlv.mTopLeftX + tlv.mBottomRightX) / 2), FP_FromInteger(tlv.mBottomRightY)};
}

PSX_RECT FootSwitch::StoodOnIn(PSX_RECT box)
{
    box.y -= 3;
    return box;
}

PSX_RECT FootSwitch::PlateOf(const relive::Path_FootSwitch& tlv, ResourceManager& resMan)
{
    const std::string& theme = resMan.ResolveTheme(ThemedType::eFootSwitch, tlv.mTheme, "Foot switch", tlv.mId).mImages;
    resMan.PendAnimation(AnimId::FootSwitch_Themed_Idle, theme);
    const AnimResource idle = resMan.LoadAnimation(AnimId::FootSwitch_Themed_Idle, theme);
    const FP_Point place = PlaceOf(tlv);
    return StoodOnIn(BoundingRectAt(idle.mJsonPtr->mFrames[0], place.x, place.y, FP_FromDouble(tlv.mScale == relive::reliveScale::eHalf ? 0.5 : 1.0)));
}

bool FootSwitch::IsOn(const PSX_RECT& plate, s32 x, const PSX_RECT& his)
{
    return x > plate.x && x < plate.w && plate.x <= his.w && plate.w >= his.x && plate.h >= his.y && plate.y <= his.h;
}

BaseAliveGameObject* FootSwitch::WhoIsStoodOnMe()
{
    const PSX_RECT bRectSwitch = StoodOnIn(VGetBoundingRect());

    if (mTriggeredBy == relive::Path_FootSwitch::FootSwitchTriggerBy::eAnyone)
    {
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }

            if (pObj->GetIsBaseAliveGameObject())
            {
                auto pAliveObj = static_cast<BaseAliveGameObject*>(pObj);

                const PSX_RECT theirRect = pAliveObj->VGetBoundingRect();

                const s32 xpos = FP_GetExponent(pAliveObj->mXPos);

                if (IsOn(bRectSwitch, xpos, theirRect) && pAliveObj->GetScale() == GetScale())
                {
                    return pAliveObj;
                }
            }
        }
    }
    else if (mTriggeredBy == relive::Path_FootSwitch::FootSwitchTriggerBy::eAbe)
    {
        const PSX_RECT bRect = gAbe->VGetBoundingRect();

        const s32 xpos = FP_GetExponent(gAbe->mXPos);

        if (IsOn(bRectSwitch, xpos, bRect) && gAbe->GetScale() == GetScale())
        {
            return gAbe;
        }
    }

    return nullptr;
}

void FootSwitch::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    FootSwitchSaveState data = {};
    data.mState = static_cast<s32>(mState);
    data.mStoodOnMeId = mStoodOnMeId;
    data.mCreateSparks = mCreateSparks;
    data.mFindStander = mFindStander;
    pSaveBuffer.Write(data);
}

void FootSwitch::RestoreFromSaveState(const FootSwitchSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj || pObj->Type() != ReliveTypes::eFootSwitch)
    {
        return;
    }
    FootSwitch* p = static_cast<FootSwitch*>(pObj);
    p->mState = static_cast<States>(state.mState);
    p->mStoodOnMeId = state.mStoodOnMeId;
    p->mCreateSparks = state.mCreateSparks;
    p->mFindStander = state.mFindStander;
}
