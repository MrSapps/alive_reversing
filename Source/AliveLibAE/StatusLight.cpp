#include "stdafx.h"
#include "../relive_lib/ShadowZoneColour.hpp"
#include "StatusLight.hpp"
#include "../relive_lib/ObjectInit/StatusLightInit.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/Collisions.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "DDCheat.hpp"
#include "stdlib.hpp"
#include "../relive_lib/Grid.hpp"
#include "Path.hpp"
#include "../relive_lib/BaseMap.hpp"
#include "../relive_lib/FixedPoint.hpp"

void StatusLight::LoadAnimations()
{
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Status_Light_Green));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Status_Light_Red));
}

StatusLight::StatusLight(relive::Path_StatusLight* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    LoadAnimations();

    mTlvId = tlvId;
    mInputSwitchId = pTlv->mInputSwitchId;

    if (pTlv->mScale != relive::reliveScale::eFull)
    {
        if (pTlv->mScale == relive::reliveScale::eHalf)
        {
            SetSpriteScale(FP_FromDouble(0.5));
            GetAnimation().SetRenderLayer(Layer::eLayer_8);
            SetScale(Scale::Bg);
        }
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
        GetAnimation().SetRenderLayer(Layer::eLayer_27);
        SetScale(Scale::Fg);
    }

    mLinkedStatusLightSwitchId1 = pTlv->mLinkedStatusLightSwitchId1;
    mLinkedStatusLightSwitchId2 = pTlv->mLinkedStatusLightSwitchId2;
    mLinkedStatusLightSwitchId3 = pTlv->mLinkedStatusLightSwitchId3;
    mLinkedStatusLightSwitchId4 = pTlv->mLinkedStatusLightSwitchId4;
    mLinkedStatusLightSwitchId5 = pTlv->mLinkedStatusLightSwitchId5;
    mIgnoreGridSnapping = pTlv->mIgnoreGridSnapping;

    Animation_Init(GetAnimRes(AnimId::Status_Light_Red));

    SetApplyShadowZoneColour(ShadowZoneColour::ObjectApplies(ReliveTypes::eStatusLight, GetGameType() == GameType::eAe));
    GetAnimation().SetRender(false);

    // Where a status light is (x on the grid unless it ignores it, y that high above the floor under it) is StatusLightInit's
    const StatusLightInit::Result init = StatusLightInit::Run(*pTlv, Placement::Game::eAe, {}, gCollisions->Lines());
    mXPos = FP_FromInteger(init.mStanding.mX);
    mYPos = FP_FromRaw(init.mStanding.mYFixed);

    mUntweakedXPos = mXPos;
    mUntweakedYPos = mYPos;
}

bool StatusLight::isLinkedAndDisabled(s16 switchId)
{
    return !SwitchStates_Get(switchId) && switchId;
}

void StatusLight::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    StatusLightSaveState data = {};
    data.mUntweakedXPos = mUntweakedXPos;
    data.mUntweakedYPos = mUntweakedYPos;
    pSaveBuffer.Write(data);
}

void StatusLight::RestoreFromSaveState(const StatusLightSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj)
    {
        return;
    }
    // The floor it was put on depends on what was there when the camera made it, which differs from one load to the next
    StatusLight* p = static_cast<StatusLight*>(pObj);
    p->mUntweakedXPos = state.mUntweakedXPos;
    p->mUntweakedYPos = state.mUntweakedYPos;
}

void StatusLight::VUpdate()
{
    // TODO: Document how this works

    mXPos = mUntweakedXPos;
    mYPos = mUntweakedYPos;

    if (SwitchStates_Get(mInputSwitchId))
    {
        if (isLinkedAndDisabled(mLinkedStatusLightSwitchId1) ||
            isLinkedAndDisabled(mLinkedStatusLightSwitchId2) || 
            isLinkedAndDisabled(mLinkedStatusLightSwitchId3) || 
            isLinkedAndDisabled(mLinkedStatusLightSwitchId4) || 
            isLinkedAndDisabled(mLinkedStatusLightSwitchId5) ||
            (sGnFrame % 8) >= 4)
        {
            GetAnimation().SetRender(true);
        }
        else
        {
            GetAnimation().SetRender(false);
        }
        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Status_Light_Green));
    }
    else if (SwitchStates_Get(mLinkedStatusLightSwitchId1) ||
        SwitchStates_Get(mLinkedStatusLightSwitchId2) ||
        SwitchStates_Get(mLinkedStatusLightSwitchId3) ||
        SwitchStates_Get(mLinkedStatusLightSwitchId4) ||
        SwitchStates_Get(mLinkedStatusLightSwitchId5))
    {
        if ((sGnFrame % 8) >= 4)
        {
            GetAnimation().SetRender(true);
        }
        else
        {
            GetAnimation().SetRender(false);
        }
        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Status_Light_Red));
    }
    else
    {
        GetAnimation().SetRender(false);
        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Status_Light_Red));
    }
}

StatusLight::~StatusLight()
{
    mMap.TLV_Reset(mTlvId);
}

void StatusLight::VScreenChanged()
{
    SetDead(true);
}
