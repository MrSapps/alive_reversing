#include "stdafx_ao.h"
#include "../relive_lib/SerializedObjectData.hpp"
#include "FootSwitch.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "Sfx.hpp"
#include "Abe.hpp"
#include "Path.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Map.hpp"

namespace AO {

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

    mSwitchId = pTlv->mSwitchId;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        SetScale(Scale::Bg);
    }

    mState = States::eWaitForStepOnMe_0;
    mAction = pTlv->mAction;
    mTriggeredBy = pTlv->mTriggeredBy;

    mXPos = FP_FromInteger(pTlv->mTopLeftX + 12);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);

    if (!map.IsRestoring())
    {
        SwitchStates_Set(mSwitchId, 0);
    }

    mTlvId = tlvId;
}

FootSwitch::~FootSwitch()
{
    mMap.TLV_Reset(mTlvId);
}

void FootSwitch::VUpdate()
{
    auto pLastStoodOnMe = static_cast<::BaseAliveGameObject*>(sObjectIds.Find_Impl(mStoodOnMeId));

    switch (mState)
    {
        case States::eWaitForStepOnMe_0:
            pLastStoodOnMe = WhoIsStoodOnMe();
            if (pLastStoodOnMe)
            {
                mStoodOnMeId = pLastStoodOnMe->mBaseGameObjectId;
                SwitchStates_Do_Operation(mSwitchId, mAction);
                mState = States::eWaitForGetOffMe_1;
                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::FootSwitch_Themed_Pressed));
                SfxPlayMono(relive::SoundEffects::FootSwitchPress, 0);
            }
            break;

        case States::eWaitForGetOffMe_1:
        {
            const PSX_RECT bRect = VGetBoundingRect();

            // Have they left the switch or died?
            if (!pLastStoodOnMe || pLastStoodOnMe->mXPos < FP_FromInteger(bRect.x) || pLastStoodOnMe->mXPos > FP_FromInteger(bRect.w) || pLastStoodOnMe->GetDead())
            {
                mState = States::eWaitForStepOnMe_0;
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

::BaseAliveGameObject* FootSwitch::WhoIsStoodOnMe()
{
    const PSX_RECT bRectSwitch = VGetBoundingRect();
    // NOTE: AE  y -= 3 not done in AO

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
                auto pAliveObj = static_cast<::BaseAliveGameObject*>(pObj);

                const PSX_RECT theirRect = pAliveObj->VGetBoundingRect();

                const s32 xpos = FP_GetExponent(pAliveObj->mXPos);

                if (xpos > bRectSwitch.x && xpos < bRectSwitch.w && bRectSwitch.x <= theirRect.w && bRectSwitch.w >= theirRect.x && bRectSwitch.h >= theirRect.y && bRectSwitch.y <= theirRect.h && pAliveObj->GetSpriteScale() == GetSpriteScale())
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

        if (xpos > bRectSwitch.x && xpos < bRectSwitch.w && bRectSwitch.x <= bRect.w && bRectSwitch.w >= bRect.x && bRectSwitch.h >= bRect.y && bRectSwitch.y <= bRect.h && gAbe->GetSpriteScale() == GetSpriteScale())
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
    pSaveBuffer.Write(data);
}

void FootSwitch::RestoreFromSaveState(const FootSwitchSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj)
    {
        return;
    }
    FootSwitch* p = static_cast<FootSwitch*>(pObj);
    p->mState = static_cast<States>(state.mState);
    p->mStoodOnMeId = state.mStoodOnMeId;
}

} // namespace AO
