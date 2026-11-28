#include "stdafx.h"
#include "Drill.hpp"
#include "../relive_lib/Function.hpp"
#include "stdlib.hpp"
#include "../relive_lib/Shadow.hpp"
#include "Sfx.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Sound/Midi.hpp"
#include "Abe.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/GameObjects/Spark.hpp"
#include "../relive_lib/GameObjects/Blood.hpp"
#include "Map.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "Math.hpp"
#include "QuikSave.hpp"

static const TintEntry kDrillTints[16] = {
    {EReliveLevelIds::eMenu, 127u, 127u, 127u},
    {EReliveLevelIds::eMines, 127u, 127u, 127u},
    {EReliveLevelIds::eNecrum, 137u, 137u, 137u},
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


void Drill::LoadAnimations()
{
    const AnimId drillAnimIds[] =
    {
        AnimId::Drill_Horizontal_Off,
        AnimId::Drill_Horizontal_On,
        AnimId::Drill_Vertical_Off,
        AnimId::Drill_Vertical_On
    };

    for (auto& animId : drillAnimIds)
    {
        mLoadedAnims.push_back(mResMan.LoadAnimation(animId));
    }
}

DrillMotion Drill::MakeMotion(const relive::Path_Drill& tlv)
{
    DrillMotion::Params params;
    static_assert(static_cast<s32>(relive::Path_Drill::DrillDirection::eDown) == static_cast<s32>(DrillMotion::Direction::eDown)
                      && static_cast<s32>(relive::Path_Drill::DrillDirection::eRight) == static_cast<s32>(DrillMotion::Direction::eRight)
                      && static_cast<s32>(relive::Path_Drill::DrillDirection::eLeft) == static_cast<s32>(DrillMotion::Direction::eLeft),
                  "DrillMotion::Direction is Path_Drill::DrillDirection");
    static_assert(static_cast<s32>(DrillStates::eRestartCycle_0) == static_cast<s32>(DrillMotion::State::eRestartCycle)
                      && static_cast<s32>(DrillStates::eGoingDown_1) == static_cast<s32>(DrillMotion::State::eGoingDown)
                      && static_cast<s32>(DrillStates::eGoingUp_2) == static_cast<s32>(DrillMotion::State::eGoingUp),
                  "DrillMotion::State is DrillStates");
    params.mDirection = static_cast<DrillMotion::Direction>(tlv.mDrillDirection);
    params.mLeft = tlv.mTopLeftX;
    params.mRight = tlv.mBottomRightX;
    params.mBottom = tlv.mBottomRightY;
    // The distance is a s16 in the game: the vertical one, or the horizontal
    params.mDistance = static_cast<s16>(tlv.mDrillDirection == relive::Path_Drill::DrillDirection::eDown ? tlv.mBottomRightY - tlv.mTopLeftY : tlv.mBottomRightX - tlv.mTopLeftX);
    params.mStartPositionBottom = tlv.mStartPositionBottom;
    params.mOnSpeed = tlv.mOnSpeed;
    params.mOffSpeed = tlv.mOffSpeed;
    params.mOnMinPause = tlv.mOnMinPauseTime;
    params.mOnMaxPause = tlv.mOnMaxPauseTime;
    params.mOffMinPause = tlv.mOffMinPauseTime;
    params.mOffMaxPause = tlv.mOffMaxPauseTime;
    params.mUseSwitch = tlv.mDrillBehavior == relive::Path_Drill::DrillBehavior::eToggle || tlv.mDrillBehavior == relive::Path_Drill::DrillBehavior::eUse;
    params.mToggle = tlv.mDrillBehavior == relive::Path_Drill::DrillBehavior::eUse;
    params.mStartOff = !tlv.mStartStateOn;
    return DrillMotion(params, SwitchStates_Get(tlv.mSwitchId) != 0);
}

Drill::Drill(relive::Path_Drill* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map),
    mMotion(MakeMotion(*pTlv)),
    mTlvInfo(tlvId)
{
    SetType(ReliveTypes::eDrill);

    LoadAnimations();
    Animation_Init(GetAnimRes(AnimId::Drill_Vertical_Off));

    GetAnimation().SetSemiTrans(true);
    GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_0);

    SetTint(kDrillTints, mMap.mCurrentLevel);
    relive::Path_Drill tlvData = *pTlv;

    mDrillSwitchId = tlvData.mSwitchId;

    if (tlvData.mScale == relive::reliveScale::eFull)
    {
        SetSpriteScale(FP_FromInteger(1));
        GetAnimation().SetRenderLayer(Layer::eLayer_RopeWebDrillMeatSaw_24);
        SetScale(Scale::Fg);
    }
    else
    {
        SetSpriteScale(FP_FromDouble(0.5));
        GetAnimation().SetRenderLayer(Layer::eLayer_RopeWebDrillMeatSaw_Half_5);
        SetScale(Scale::Bg);
    }

    if (mMotion.ToggleStartOn())
    {
        const CameraPos direction = mMap.GetDirection(
            mCurrentLevel,
            mCurrentPath,
            mXPos,
            mYPos);
        mAudioChannelsMask = SFX_Play_Camera(relive::SoundEffects::DrillMovement, 25, direction);
    }

    // The position comes from the motion (its offset is the distance, or 0 when it starts at the bottom)
    mXPos.fpValue = mMotion.PosXRaw();
    mYPos.fpValue = mMotion.PosYRaw();
    if (tlvData.mDrillDirection == relive::Path_Drill::DrillDirection::eLeft)
    {
        GetAnimation().SetFlipX(true);
    }

    // Which picture: the one that moves when the drill starts on
    switch (tlvData.mDrillDirection)
    {
        case relive::Path_Drill::DrillDirection::eDown:
            GetAnimation().Set_Animation_Data(GetAnimRes(mMotion.ToggleStartOn() ? AnimId::Drill_Vertical_On : AnimId::Drill_Vertical_Off));
            break;
        case relive::Path_Drill::DrillDirection::eRight:
        case relive::Path_Drill::DrillDirection::eLeft:
            GetAnimation().Set_Animation_Data(GetAnimRes(mMotion.ToggleStartOn() ? AnimId::Drill_Horizontal_On : AnimId::Drill_Horizontal_Off));
            break;
    }

    CreateShadow();
}

void Drill::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pData.ReadTmpPtr<DrillSaveState>();
    auto pTlv = static_cast<relive::Path_Drill*>(map.TLV_From_Offset_Lvl_Cam(pState->mDrillTlvId).GetTlv());
    auto pDrill = relive_new Drill(pTlv, pState->mDrillTlvId, resMan, map);
    // A save made without the start state keeps what the switch made it when it was loaded (DrillMotion's)

    if (pState->mState != DrillStates::eRestartCycle_0)
    {
        switch (pTlv->mDrillDirection)
        {
            case relive::Path_Drill::DrillDirection::eDown:
            {
                pDrill->GetAnimation().Set_Animation_Data(pDrill->GetAnimRes(AnimId::Drill_Vertical_On));
                break;
            }
            case relive::Path_Drill::DrillDirection::eRight:
            case relive::Path_Drill::DrillDirection::eLeft:
            {
                pDrill->GetAnimation().Set_Animation_Data(pDrill->GetAnimRes(AnimId::Drill_Horizontal_On));
                break;
            }
        }
    }

    pDrill->mMotion.Restore(static_cast<DrillMotion::State>(pState->mState), pState->mOffTimer, pState->mXYOff.fpValue);
    // The saved start state: a save with it keeps what it was; the rest were made from the switch the moment it was loaded
    if (pState->mToggleStartStateSaved)
    {
        pDrill->mMotion.SetToggleStartOn(pState->mToggleStartState_StartOn);
    }
}

void Drill::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    const CameraPos soundDirection = mMap.GetDirection(mCurrentLevel, mCurrentPath, mXPos, mYPos);
    const bool switchOn = SwitchStates_Get(mDrillSwitchId) != 0;
    const auto direction = mMotion.GetDirection();
    const DrillMotion::State stateBefore = mMotion.GetState();

    if (stateBefore != DrillMotion::State::eRestartCycle)
    {
        // Out or back: the sound if it has none, and what the drill touches
        if (!mAudioChannelsMask)
        {
            mAudioChannelsMask = SFX_Play_Camera(relive::SoundEffects::DrillMovement, 25, soundDirection);
        }

        DamageTouchingObjects();
    }

    const DrillMotion::Events events = mMotion.Step(static_cast<s32>(sGnFrame), switchOn);

    if (events.mStartedStroke)
    {
        GetAnimation().Set_Animation_Data(GetAnimRes(direction == DrillMotion::Direction::eDown ? AnimId::Drill_Vertical_On : AnimId::Drill_Horizontal_On));
        if (events.mStartedOnOffSpeed && direction == DrillMotion::Direction::eLeft)
        {
            GetAnimation().SetFlipX(true);
        }
        mAudioChannelsMask = SFX_Play_Camera(relive::SoundEffects::DrillMovement, 25, soundDirection);
        return;
    }

    if (events.mTurned)
    {
        SFX_Play_Camera(relive::SoundEffects::DrillCollision, 50, soundDirection, FP_FromInteger(1));
    }

    if (events.mParked)
    {
        if (mAudioChannelsMask)
        {
            SND_Stop_Channels_Mask(mAudioChannelsMask);
            mAudioChannelsMask = 0;
        }

        SFX_Play_Camera(relive::SoundEffects::DrillCollision, 50, soundDirection);

        // The pause is rolled here, after the sound: the order the random numbers were always used in
        mMotion.SetOffTimer(MakeTimer(Math_RandomRange(events.mPauseMin, events.mPauseMax)));

        GetAnimation().Set_Animation_Data(GetAnimRes(direction == DrillMotion::Direction::eDown ? AnimId::Drill_Vertical_Off : AnimId::Drill_Horizontal_Off));

        if (events.mSetSwitch)
        {
            SwitchStates_Set(mDrillSwitchId, events.mSwitchValue);
        }
    }

    if (stateBefore != DrillMotion::State::eRestartCycle)
    {
        EmitSparks();
    }
}

Drill::~Drill()
{
    if (mAudioChannelsMask)
    {
        SND_Stop_Channels_Mask(mAudioChannelsMask);
        mAudioChannelsMask = 0;
    }

    if (mMotion.UsesSwitch() && !!SwitchStates_Get(mDrillSwitchId) != mMotion.StartsOff())
    {
        mMap.TLV_Reset(mTlvInfo, 1);
    }
    else
    {
        mMap.TLV_Reset(mTlvInfo, 0);
    }
}

void Drill::VScreenChanged()
{
    mMotion.ResetOffsetIfMoving();

    // Stop that sound
    if (mAudioChannelsMask)
    {
        SND_Stop_Channels_Mask(mAudioChannelsMask);
        mAudioChannelsMask = 0;
    }

    // Seems the real function does this, but then always kill object at the end!
    // So it appears drills where supposed to survive for up to 1 screen away.

    /*
    // Map changed
    if (gMap_5C3030.sCurrentLevelId_5C3030 != gMap_5C3030.field_A_5C303A_levelId || gMap_5C3030.sCurrentPathId_5C3032 != gMap_5C3030.field_C_5C303C_pathId)
    {
        field_6_flags.Set(BaseGameObject::eDead);
        return;
    }

    // More than 1 screen away on X?
    if (FP_Abs(sControlledCharacter->mXPos - mXPos) > FP_FromInteger(375))
    {
        field_6_flags.Set(BaseGameObject::eDead);
        return;
    }

    // More than 1 screen away on Y?
    if (FP_Abs(sControlledCharacter->mYPos - mYPos) > FP_FromInteger(260))
    {
        field_6_flags.Set(BaseGameObject::eDead);
        return;
    }
    */

    SetDead(true);
}

void Drill::VRender(OrderingTable& ot)
{
    if (mMap.Is_Point_In_Current_Camera(
            mCurrentLevel,
            mCurrentPath,
            mXPos,
            mYPos,
            0))
    {
        // The position follows the motion's offset (the drawn one; the object's x and y are what the world sees)
        if (mMotion.GetDirection() == DrillMotion::Direction::eDown)
        {
            mYPos.fpValue = mMotion.PosYRaw();
        }
        else
        {
            mXPos.fpValue = mMotion.PosXRaw();
        }
        BaseAnimatedWithPhysicsGameObject::VRender(ot);
    }
}

void Drill::VStopAudio()
{
    if (mAudioChannelsMask)
    {
        SND_Stop_Channels_Mask(mAudioChannelsMask);
        mAudioChannelsMask = 0;
    }
}

std::vector<BaseGameObject::NotStateMemory> Drill::VNotStateMemory()
{
    // Which sound channels it is playing on is the sound output's
    return {{&mAudioChannelsMask, sizeof(mAudioChannelsMask)}};
}

void Drill::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    DrillSaveState data = {};
    data.mType = ReliveTypes::eDrill;
    data.mDrillTlvId = mTlvInfo;
    data.mOffTimer = mMotion.OffTimer();
    data.mState = static_cast<DrillStates>(mMotion.GetState());
    data.mXYOff.fpValue = mMotion.OffsetRaw();
    data.mToggleStartStateSaved = true;
    data.mToggleStartState_StartOn = mMotion.ToggleStartOn();
    pSaveBuffer.Write(data);
}

void Drill::EmitSparks()
{
    if (mMap.Is_Point_In_Current_Camera(mCurrentLevel, mCurrentPath, mXPos, mYPos, 0))
    {
        s32 speed = 0;
        FP currentSpeed = {};
        currentSpeed.fpValue = mMotion.StrokeSpeedRaw(false);
        if (mMotion.GetState() == DrillMotion::State::eGoingDown)
        {
            speed = -FP_GetExponent(currentSpeed - FP_FromInteger(2));
        }
        else if (mMotion.GetState() == DrillMotion::State::eGoingUp)
        {
            speed = FP_GetExponent(currentSpeed);
        }

        // 1 in 6 chance of sparks
        if (Math_RandomRange(0, 6) == 0)
        {
            if (mMotion.GetDirection() == DrillMotion::Direction::eRight)
            {
                relive_new Spark(mXPos - (GetSpriteScale() * FP_FromInteger(17)) + FP_FromInteger(speed),
                                             mYPos - (GetSpriteScale() * FP_FromInteger(12)),
                                             GetSpriteScale(),
                                             6u,
                                             50,
                                             205,
                                             SparkType::eSmallChantParticle_0, mResMan, mMap);

                relive_new Spark(mXPos + (GetSpriteScale() * FP_FromInteger(17)) + FP_FromInteger(speed),
                                             mYPos - (GetSpriteScale() * FP_FromInteger(12)),
                                             GetSpriteScale(),
                                             6u,
                                             50,
                                             205,
                                             SparkType::eSmallChantParticle_0, mResMan, mMap);
            }
            else if (mMotion.GetDirection() == DrillMotion::Direction::eLeft)
            {
                relive_new Spark(mXPos + (GetSpriteScale() * FP_FromInteger(17)) - FP_FromInteger(speed),
                                             mYPos - (GetSpriteScale() * FP_FromInteger(12)),
                                             GetSpriteScale(),
                                             6u,
                                             50,
                                             205,
                                             SparkType::eSmallChantParticle_0, mResMan, mMap);

                relive_new Spark(mXPos - (GetSpriteScale() * FP_FromInteger(17)) - FP_FromInteger(speed),
                                             mYPos - (GetSpriteScale() * FP_FromInteger(12)),
                                             GetSpriteScale(),
                                             6u,
                                             50,
                                             205,
                                             SparkType::eSmallChantParticle_0, mResMan, mMap);
            }
            else if (mMotion.GetDirection() == DrillMotion::Direction::eDown)
            {
                relive_new Spark(mXPos,
                                             mYPos - (GetSpriteScale() * FP_FromInteger(22)) - FP_FromInteger(speed),
                                             GetSpriteScale(),
                                             6u,
                                             50,
                                             205,
                                             SparkType::eSmallChantParticle_0, mResMan, mMap);

                relive_new Spark(mXPos,
                                             mYPos + (GetSpriteScale() * FP_FromInteger(4)) - FP_FromInteger(speed),
                                             GetSpriteScale(),
                                             6u,
                                             50,
                                             205,
                                             SparkType::eSmallChantParticle_0, mResMan, mMap);
            }
        }
    }
}

Drill::Stroke Drill::GetStroke() const
{
    switch (mMotion.GetState())
    {
        case DrillMotion::State::eGoingDown:
            return Stroke::eOut;
        case DrillMotion::State::eGoingUp:
            return Stroke::eBack;
        default:
            return Stroke::eParked;
    }
}

bool Drill::WillStart() const
{
    return mMotion.WillStart(SwitchStates_Get(mDrillSwitchId) != 0);
}

FP Drill::StrokeSpeed() const
{
    FP speed = {};
    speed.fpValue = mMotion.StrokeSpeedRaw(SwitchStates_Get(mDrillSwitchId) != 0);
    return speed;
}

s32 Drill::PauseLeft() const
{
    return mMotion.PauseLeft(static_cast<s32>(sGnFrame));
}

PSX_RECT Drill::KillRect()
{
    PSX_RECT drillRect = VGetBoundingRect();

    if (mMotion.GetDirection() == DrillMotion::Direction::eDown)
    {
        drillRect.y += 16;
    }
    return drillRect;
}

s16 Drill::DamageTouchingObjects()
{
    const PSX_RECT drillRect = KillRect();

    BaseAliveGameObject* pFound = nullptr;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj)
        {
            return 0;
        }

        if (pObj->GetIsBaseAliveGameObject() || pObj->Type() == ReliveTypes::eRockSpawner)
        {
            if (pObj->GetDrawable())
            {
                if (pObj->Type() != ReliveTypes::eMeat && pObj->Type() != ReliveTypes::eEvilFart && (pObj->Type() != ReliveTypes::eAbe || static_cast<Abe*>(pObj)->mCurrentMotion != eAbeMotions::Motion_68_ToOffScreenHoist_454B80))
                {
                    const PSX_RECT objRect = pObj->VGetBoundingRect();

                    if (drillRect.Overlaps(objRect) && pObj->GetScale() == GetScale() && pObj->mHealth > FP_FromInteger(0))
                    {
                        if (pObj->mXPos + FP_FromInteger(3) >= FP_FromInteger(drillRect.x) && pObj->mXPos - FP_FromInteger(3) <= FP_FromInteger(drillRect.w))
                        {
                            pFound = pObj;
                            break;
                        }
                    }
                }
            }
        }

        pObj = nullptr;
    }

    if (!pFound)
    {
        return 0;
    }

    if (!pFound->VTakeDamage(this))
    {
        return 1;
    }

    relive_new Blood(pFound->mXPos,
                                FP_FromInteger(drillRect.h - 10),
                                FP_FromInteger(-5),
                                FP_FromInteger(5),
                                GetSpriteScale(),
                                50, mResMan, mMap);


    relive_new Blood(pFound->mXPos,
                                 FP_FromInteger(drillRect.h - 10),
                                 FP_FromInteger(0),
                                 FP_FromInteger(5),
                                 GetSpriteScale(),
                                 50, mResMan, mMap);

    relive_new Blood(pFound->mXPos,
                                 FP_FromInteger(drillRect.h - 10),
                                 FP_FromInteger(5),
                                 FP_FromInteger(5),
                                 GetSpriteScale(),
                                 50, mResMan, mMap);

    SFX_Play_Pitch(relive::SoundEffects::DrillCollision, 127, -500);
    SfxPlayMono(relive::SoundEffects::KillEffect, 127);
    SFX_Play_Pitch(relive::SoundEffects::KillEffect, 127, -700);

    return 1;
}
