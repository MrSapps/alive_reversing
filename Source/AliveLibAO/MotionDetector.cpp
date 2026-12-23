#include "stdafx_ao.h"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/Function.hpp"
#include "MotionDetector.hpp"
#include "../relive_lib/ObjectInit/FixedPositionInit.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Sfx.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/Engine.hpp"
#include "Abe.hpp"
#include "DDCheat.hpp"
#include "Engine.hpp"
#include "../relive_lib/GameObjects/Alarm.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../relive_lib/FatalError.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Path.hpp"
#include "Map.hpp"
#include "../relive_lib/SpriteDrawOffset.hpp"

namespace AO {

#undef min
#undef max

MotionDetector::MotionDetector(relive::Path_MotionDetector* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eMotionDetector);

    mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::MotionDetector_Flare));
    Animation_Init(GetAnimRes(AnimId::MotionDetector_Flare));

    GetAnimation().SetSwapXY(true);
    GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_1);
    GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_36);
    mYOffset = static_cast<s16>(SpriteDrawOffset::AoY(ReliveTypes::eMotionDetector));
    mRGB.SetRGB(64, 0, 0);
    mObjectInLaser = false;
    mDontComeBack = true;
    mTlvId = tlvId;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
    }

    mTopLeftX = FP_FromInteger(pTlv->mTopLeftX);
    mBottomRightX = FP_FromInteger(pTlv->mBottomRightX);

    mTopLeftY = FP_FromInteger(pTlv->mTopLeftY);
    mBottomRightY = FP_FromInteger(pTlv->mBottomRightY);

    // Where a motion detector's device is is MotionDetectorInit's
    const FixedSpot devicePosition = MotionDetectorInit::Position(*pTlv, Placement::Game::eAo);
    mXPos = FP_FromInteger(devicePosition.mX);
    mYPos = FP_FromInteger(devicePosition.mY);

    mSpeed = FP_FromRaw(pTlv->mSpeedx256 << 8);

    MotionDetectorLaser* pMotionDetectors = nullptr;
    if (pTlv->mInitialMoveDirection == relive::Path_MotionDetector::InitialMoveDirection::eRight)
    {
        mState = States::eMoveRight_0;
        pMotionDetectors = relive_new MotionDetectorLaser(resMan, map);
        if (pMotionDetectors)
        {
            pMotionDetectors->SetType(ReliveTypes::eRedLaser);
            
            pMotionDetectors->Animation_Init(pMotionDetectors->GetAnimRes(AnimId::MotionDetector_Laser));
            
            pMotionDetectors->GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_1);
            pMotionDetectors->GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_36);

            pMotionDetectors->mXPos = mTopLeftX;
            pMotionDetectors->mYPos = mBottomRightY;

            pMotionDetectors->SetSpriteScale(GetSpriteScale());
            pMotionDetectors->mYOffset = static_cast<s16>(SpriteDrawOffset::AoY(ReliveTypes::eMotionDetector));
            mLaserId = pMotionDetectors->mBaseGameObjectId;
        }
    }
    else if (pTlv->mInitialMoveDirection == relive::Path_MotionDetector::InitialMoveDirection::eLeft)
    {
        mState = States::eMoveLeft_2;
        pMotionDetectors = relive_new MotionDetectorLaser(resMan, map);
        if (pMotionDetectors)
        {
            pMotionDetectors->SetType(ReliveTypes::eRedLaser);
            
            pMotionDetectors->Animation_Init(pMotionDetectors->GetAnimRes(AnimId::MotionDetector_Laser));
            
            pMotionDetectors->GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_1);
            pMotionDetectors->GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_36);
            pMotionDetectors->mXPos = mBottomRightX;
            pMotionDetectors->mYPos = mBottomRightY;
            pMotionDetectors->SetSpriteScale(GetSpriteScale());
            pMotionDetectors->mYOffset = static_cast<s16>(SpriteDrawOffset::AoY(ReliveTypes::eMotionDetector));
            mLaserId = pMotionDetectors->mBaseGameObjectId;
        }
    }
    else
    {
        ALIVE_FATAL("couldn't find start move direction for motion detector");
    }

    mDisableSwitchId = pTlv->mDisableSwitchId;

    pMotionDetectors->GetAnimation().SetRender(SwitchStates_Get(mDisableSwitchId) == 0);

    GetAnimation().SetRender(pTlv->mDrawFlare);

    mAlarmDuration = pTlv->mAlarmDuration;

    mAlarmSwitchId = pTlv->mAlarmSwitchId;
}

void MotionDetector::SetDontComeBack(bool bDontComeBack)
{
    mDontComeBack = bDontComeBack;
}

MotionDetector::~MotionDetector()
{
    if (mDontComeBack)
    {
        mMap.TLV_Reset(mTlvId);
    }
    else
    {
        mMap.TLV_Delete(mTlvId);
    }

    BaseGameObject* pLaser = sObjectIds.Find_Impl(mLaserId);
    if (pLaser)
    {
        pLaser->SetDead(true);
    }
}

void MotionDetector::VScreenChanged()
{
    SetDead(true);
}

void MotionDetector::VUpdate()
{
    MotionDetectorLaser* pLaser = static_cast<MotionDetectorLaser*>(sObjectIds.Find_Impl(mLaserId));
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (!gNumCamSwappers)
    {
        if (SwitchStates_Get(mDisableSwitchId))
        {
            pLaser->GetAnimation().SetRender(false);
        }
        else
        {
            pLaser->GetAnimation().SetRender(true);

            const PSX_RECT bLaserRect = pLaser->VGetBoundingRect();

            mObjectInLaser = false;

            for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
            {
                ::BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
                if (!pObj)
                {
                    break;
                }

                if (pObj->Type() != ReliveTypes::eTimedMine)
                {
                    const PSX_RECT objRect = pObj->VGetBoundingRect();

                    if (bLaserRect.x <= (objRect.w - 8) 
                        && bLaserRect.w >= (objRect.x + 8) 
                        && bLaserRect.h >= objRect.y 
                        && bLaserRect.y <= objRect.h 
                        && pObj->GetSpriteScale() == GetSpriteScale())
                    {
                        if (pObj == gAbe)
                        {
                            if (sGnFrame % 2)
                            {
                                SfxPlayMono(relive::SoundEffects::Zap2, 45);
                            }
                        }

                        bool alarm = false;
                        if (pObj->Type() == ReliveTypes::eAbe)
                        {
                            const auto pAbe = static_cast<Abe*>(pObj);
                            if (pAbe->mCurrentMotion != eAbeMotions::Motion_0_Idle && pAbe->mCurrentMotion != eAbeMotions::Motion_19_CrouchIdle && pAbe->mCurrentMotion != eAbeMotions::Motion_66_LedgeHang && pAbe->mCurrentMotion != eAbeMotions::Motion_62_LoadedSaveSpawn && pAbe->mCurrentMotion != eAbeMotions::Motion_60_Dead && !gDDCheat_FlyingEnabled)
                            {
                                alarm = true;
                            }
                        }
                        else if (FP_GetExponent(pObj->mVelX) || FP_GetExponent(pObj->mVelY))
                        {
                            alarm = true;
                        }

                        if (alarm)
                        {
                            mObjectInLaser = true;

                            if (gAlarmInstanceCount == 0)
                            {
                                relive_new Alarm(
                                    mAlarmDuration,
                                    mAlarmSwitchId,
                                    0,
                                    Layer::eLayer_Above_FG1_39,
                                    mResMan, mMap);

                                if (pObj == gAbe)
                                {
                                    Mudokon_SFX(MudSounds::eOops_16, 0, 0, nullptr, mMap);
                                }
                            }
                        }
                    }
                }
            }


            switch (mState)
            {
                case States::eMoveRight_0:
                    if (pLaser->mXPos >= mBottomRightX)
                    {
                        mState = States::eWaitThenMoveLeft_1;
                        mPauseTimer = MakeTimer(15);
                        SfxPlayMono(relive::SoundEffects::MenuNavigation, 0);
                    }
                    else
                    {
                        pLaser->mXPos += mSpeed;
                    }
                    break;

                case States::eWaitThenMoveLeft_1:
                    if (static_cast<s32>(sGnFrame) > mPauseTimer)
                    {
                        mState = States::eMoveLeft_2;
                    }
                    break;

                case States::eMoveLeft_2:
                    if (pLaser->mXPos <= mTopLeftX)
                    {
                        mState = States::eWaitThenMoveRight_3;
                        mPauseTimer = MakeTimer(15);
                        SfxPlayMono(relive::SoundEffects::MenuNavigation, 0);
                    }
                    else
                    {
                        pLaser->mXPos -= mSpeed;
                    }
                    break;

                case States::eWaitThenMoveRight_3:
                    if (static_cast<s32>(sGnFrame) > mPauseTimer)
                    {
                        mState = States::eMoveRight_0;
                    }
                    break;

                default:
                    return;
            }
        }
    }
}

bool MotionDetector::BeamNow(PSX_RECT& laser, s32& minX, s32& maxX, s32& velX256, s32& pause) const
{
    MotionDetectorLaser* pLaser = static_cast<MotionDetectorLaser*>(sObjectIds.Find_Impl(mLaserId));
    if (!pLaser || SwitchStates_Get(mDisableSwitchId) != 0)
    {
        return false;
    }
    laser = pLaser->VGetBoundingRect();
    minX = FP_GetExponent(mTopLeftX);
    maxX = FP_GetExponent(mBottomRightX);
    const s32 speed = std::abs(mSpeed.fpValue) / 256;
    velX256 = mState == States::eMoveRight_0 || mState == States::eWaitThenMoveRight_3 ? speed : -speed;
    const bool waiting = mState == States::eWaitThenMoveLeft_1 || mState == States::eWaitThenMoveRight_3;
    pause = waiting ? std::max(0, mPauseTimer - static_cast<s32>(sGnFrame) + 1) : 0;
    return true;
}

std::vector<::BaseGameObject::NotStateMemory> MotionDetector::VNotStateMemory()
{
    // What it was last drawn with
    return {{&mPrim, sizeof(mPrim)}};
}

void MotionDetector::VRender(OrderingTable& ot)
{
    mXPos += FP_FromInteger(11);
    BaseAnimatedWithPhysicsGameObject::VRender(ot);
    mXPos -= FP_FromInteger(11);

    if (!SwitchStates_Get(mDisableSwitchId))
    {
        const s16 screen_top = FP_GetExponent(gScreenManager->mCamPos->y - FP_FromInteger(gScreenManager->mCamYOff));

        const s16 screen_left = FP_GetExponent(gScreenManager->mCamPos->x - FP_FromInteger(gScreenManager->mCamXOff));

        auto pLaser = static_cast<MotionDetectorLaser*>(sObjectIds.Find_Impl(mLaserId));
        const PSX_RECT bLaserRect = pLaser->VGetBoundingRect();

        const s16 x0 = static_cast<s16>(PsxToPCX(FP_GetExponent(mXPos) - screen_left, 11));
        const s16 y0 = FP_GetExponent(mYPos) - screen_top;
        const s16 y1 = FP_GetExponent(pLaser->mYPos) - screen_top;
        const s16 y2 = y1 + bLaserRect.y - bLaserRect.h;
        const s16 x1 = static_cast<s16>(PsxToPCX(FP_GetExponent(pLaser->mXPos) - screen_left, 11));

        Poly_G3* pPrim = &mPrim;

        pPrim->SetXY0(x0, y0);
        pPrim->SetXY1(x1, y1);
        pPrim->SetXY2(x1, y2);

        pPrim->SetRGB0(64, 0, 0);
        pPrim->SetRGB1(64, 0, 0);
        pPrim->SetRGB2(64, 0, 0);

        // Add triangle
        pPrim->SetSemiTransparent(true);
        // When detected transparency is off, gives the "solid red" triangle
        pPrim->SetBlendMode(mObjectInLaser != 0 ? relive::TBlendModes::eBlend_1 : relive::TBlendModes::eBlend_3);
        ot.Add(GetAnimation().GetRenderLayer(), pPrim);
    }
}

void MotionDetector::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    MotionDetectorSaveState data = {};
    data.mState = static_cast<s32>(mState);
    data.mPauseTimer = mPauseTimer;
    data.mDontComeBack = mDontComeBack;
    data.mTopLeftX = mTopLeftX;
    data.mTopLeftY = mTopLeftY;
    data.mBottomRightX = mBottomRightX;
    data.mBottomRightY = mBottomRightY;
    data.mLaserId = mLaserId;
    data.mSpeed = mSpeed;
    data.mObjectInLaser = mObjectInLaser;
    pSaveBuffer.Write(data);
}

void MotionDetector::RestoreFromSaveState(const MotionDetectorSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj)
    {
        return;
    }
    MotionDetector* p = static_cast<MotionDetector*>(pObj);
    p->mState = static_cast<States>(state.mState);
    p->mPauseTimer = state.mPauseTimer;
    p->mDontComeBack = state.mDontComeBack;
    p->mTopLeftX = state.mTopLeftX;
    p->mTopLeftY = state.mTopLeftY;
    p->mBottomRightX = state.mBottomRightX;
    p->mBottomRightY = state.mBottomRightY;
    p->mLaserId = state.mLaserId;
    p->mSpeed = state.mSpeed;
    p->mObjectInLaser = state.mObjectInLaser;
}

} // namespace AO
