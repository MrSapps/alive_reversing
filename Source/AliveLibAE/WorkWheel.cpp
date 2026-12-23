#include "stdafx.h"
#include "WorkWheel.hpp"
#include "../relive_lib/ObjectInit/WorkWheelInit.hpp"
#include "../relive_lib/Function.hpp"
#include "../relive_lib/Collisions.hpp"
#include "stdlib.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Sound/Midi.hpp"
#include "GameEnderController.hpp"
#include "Map.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "QuikSave.hpp"

void WorkWheel::LoadAnimations()
{
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Work_Wheel_Idle));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Work_Wheel_Turning));
}

WorkWheel::WorkWheel(relive::Path_WorkWheel* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eWorkWheel);

    LoadAnimations();

    mBaseGameObjectTlvInfo = tlvId;

    Animation_Init(GetAnimRes(AnimId::Work_Wheel_Idle));

    GetAnimation().SetSemiTrans(true);

    // Where a work wheel is, and the floor, ceiling or wall it is put on, is WorkWheelInit's
    const WorkWheelInit::Result init = WorkWheelInit::Run(*pTlv, Placement::Game::eAe, {}, gCollisions->Lines());
    mXPos = FP_FromInteger(init.mStanding.mX);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);

    if (pTlv->mScale != relive::reliveScale::eFull)
    {
        if (pTlv->mScale == relive::reliveScale::eHalf)
        {
            SetSpriteScale(FP_FromDouble(0.5));
            GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_Half_6);
            SetScale(Scale::Bg);
        }
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_25);
        SetScale(Scale::Fg);
    }

    mSwitchId = pTlv->mSwitchId;
    mActivationTime = pTlv->mActivationTime;
    mTurnOffTime = pTlv->mTurnOffTime;
    mTurningTime = 0;
    mTurnOffWhenStopped = pTlv->mTurnOffWhenStopped;

    mYPos = FP_FromRaw(init.mStanding.mYFixed);

    SetDoPurpleLightEffect(true);
    mState = WheelStates::eIdle_0;
    mTlvInfo = tlvId;
}

WorkWheel::~WorkWheel()
{
    mMap.TLV_Reset(mTlvInfo);
}

void WorkWheel::CreateFromSaveState(SerializedObjectData& pState, ResourceManager& resMan, BaseMap& map)
{
    const auto pData = pState.ReadTmpPtr<WorkWheelSaveState>();

    relive::Path_WorkWheel* pTlv = static_cast<relive::Path_WorkWheel*>(map.TLV_From_Offset_Lvl_Cam(pData->mTlvId).GetTlv());

    auto pWheel = relive_new WorkWheel(pTlv, pData->mTlvId, resMan, map);
    if (pWheel)
    {
        if (pData->mState == WheelStates::eTurning_1)
        {
            pWheel->VStartTurning();
        }

        pWheel->mTurningTime = pData->mTurningTime;
    }
}

void WorkWheel::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    WorkWheelSaveState data = {};

    data.mType = ReliveTypes::eWorkWheel;
    data.mTlvId = mTlvInfo;
    data.mTurningTime = mTurningTime;
    data.mState = mState;
    pSaveBuffer.Write(data);
}

void WorkWheel::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (mState == WheelStates::eTurning_1)
    {
        ++mTurningTime;

        if (!(mTurningTime % 10)
            && mMap.Is_Point_In_Current_Camera(
                mCurrentLevel,
                mCurrentPath,
                mXPos,
                mYPos,
                0))
        {
            const s16 randomVol = Math_RandomRange(-30, 0);
            SND_SEQ_Play(SeqId::WheelSqueak_19, 1, randomVol + 127, randomVol + 127);
        }
    }
    else if (mState == WheelStates::eIdle_0)
    {
        mTurningTime = 0;
    }

    if (mSwitchId)
    {
        if (mTurningTime > mActivationTime)
        {
            if (mMap.mCurrentLevel == EReliveLevelIds::eBrewery_Ender && mSwitchId == 100)
            {
                CreateGameEnderController(mResMan, mMap);
            }

            if (mTurnOffTime > 0 && mTurningTime > mTurnOffTime)
            {
                SwitchStates_Set(mSwitchId, 0);
            }
            else
            {
                SwitchStates_Set(mSwitchId, 1);
            }
        }
    }
}

void WorkWheel::VScreenChanged()
{
    if (mMap.LevelChanged() || mMap.PathChanged() || mState == WheelStates::eIdle_0)
    {
        SetDead(true);
    }
}

void WorkWheel::VStartTurning()
{
    if (mState == WheelStates::eIdle_0)
    {
        mState = WheelStates::eTurning_1;
        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Work_Wheel_Turning));
    }
}

void WorkWheel::VStopTurning(s16 bResetSwitch)
{
    if (mState == WheelStates::eTurning_1)
    {
        mState = WheelStates::eIdle_0;

        // Spin it.
        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Work_Wheel_Idle));

        if (mTurnOffWhenStopped)
        {
            if (bResetSwitch)
            {
                SwitchStates_Set(mSwitchId, 0);
            }
        }
    }
}
