#include "stdafx_ao.h"
#include "../relive_lib/Function.hpp"
#include "RollingBall.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/Collisions.hpp"
#include "../relive_lib/GameObjects/RollingBallShaker.hpp"
#include "../relive_lib/Shadow.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/GameObjects/ParticleBurst.hpp"
#include "../relive_lib/GameObjects/Flash.hpp"
#include "../relive_lib/GameObjects/ScreenShake.hpp"
#include "../relive_lib/Events.hpp"
#include "Sfx.hpp"
#include "Abe.hpp"
#include "Midi.hpp"
#include "../relive_lib/Grid.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "Map.hpp"

namespace AO {

void RollingBall::LoadAnimations()
{
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Stone_Ball));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Stone_Ball_Rolling));
}

RollingBall::~RollingBall()
{
    if (mState != States::eInactive)
    {
        mMap.TLV_Delete(mTlvInfo);
    }
    else
    {
        mMap.TLV_Reset(mTlvInfo);
    }

    KillRollingBallShaker();
}

RollingBall::RollingBall(relive::Path_RollingBall* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : ::BaseAliveGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eRollingBall);
    
    LoadAnimations();

    Animation_Init(GetAnimRes(AnimId::Stone_Ball));

    GetAnimation().SetRenderLayer(Layer::eLayer_FallingItemDoorFlameRollingBallPortalClip_Half_31);

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        GetAnimation().SetRenderLayer(Layer::eLayer_DoorFlameRollingBallFallingItemPortalClip_Half_12);
        SetScale(Scale::Bg);
    }

    if (pTlv->mRollDirection == relive::reliveXDirection::eLeft)
    {
        GetAnimation().SetFlipX(true);
    }

    mReleaseSwitchId = pTlv->mReleaseSwitchId;
    mMaxSpeed = FP_FromRaw(pTlv->mMaxSpeed << 8);

    if (GetAnimation().GetFlipX())
    {
        mMaxSpeed = -FP_FromRaw(pTlv->mMaxSpeed << 8);
    }

    mAcceleration = FP_FromRaw(pTlv->mAcceleration << 8);

    mXPos = FP_FromInteger(pTlv->mTopLeftX);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);

    FP castX = {};
    FP castY = {};

    if (gCollisions->Raycast(
            mXPos,
            mYPos,
            mXPos,
            mYPos + FP_FromInteger(24),
            &BaseAliveGameObjectCollisionLine,
            &castX,
            &castY,
            // yeah this should be simplified, WTF!
            GetSpriteScale() - FP_FromDouble(0.5) != FP_FromInteger(0) ? kFgFloor : kBgFloor)
        == 1)
    {
        mYPos = castY;
    }

    MapFollowMe(true);
    mTlvInfo = tlvId;
    mState = States::eInactive;
    mRollingBallShakerId = {};

    CreateShadow();

    // (read before the return below: a ball made while its switch is still off ends as the crushed bees too when it falls, VUpdate)
    mEndsAsCrushedBees = pTlv->mEndsAsCrushedBees;
    mCrushedBeesX = pTlv->mCrushedBeesX;
    mCrushedBeesY = pTlv->mCrushedBeesY;

    if (!SwitchStates_Get(mReleaseSwitchId))
    {
        return;
    }

    if (mEndsAsCrushedBees)
    {
        GetAnimation().SetAnimate(false);
        mXPos = FP_FromInteger(mCrushedBeesX);
        mYPos = FP_FromInteger(mCrushedBeesY);
        GetAnimation().SetRenderLayer(Layer::eLayer_RollingBallBombMineCar_35);
        mState = States::eCrushedBees;
    }
}

void RollingBall::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    // An electrocuted one is saved too: the original left it out, as the electrocution holds a pointer to it
    RollingBallSaveState data = {};

    data.mXPos = mXPos;
    data.mYPos = mYPos;
    data.mVelX = mVelX;
    data.mVelY = mVelY;
    data.mCurrentPath = mCurrentPath;
    data.mCurrentLevel = mCurrentLevel;
    data.mSpriteScale = GetSpriteScale();
    data.mScale = GetScale();
    data.bFlipX = GetAnimation().GetFlipX();
    data.mLastLineYPos = static_cast<u16>(FP_GetExponent(BaseAliveGameObjectLastLineYPos));

    data.mCollisionLineType = eLineTypes::eNone_m1;
    if (BaseAliveGameObjectCollisionLine)
    {
        data.mCollisionLineType = BaseAliveGameObjectCollisionLine->mLineType;
    }

    data.mTlvInfo = mTlvInfo;
    data.mReleaseSwitchId = mReleaseSwitchId;
    data.mState = static_cast<s16>(mState);
    data.mMaxSpeed = mMaxSpeed;
    data.mAcceleration = mAcceleration;

    data.mRollingBallShakerId = Guid{};
    if (mRollingBallShakerId != Guid{})
    {
        BaseGameObject* pObj = sObjectIds.Find_Impl(mRollingBallShakerId);
        if (pObj)
        {
            data.mRollingBallShakerId = pObj->mBaseGameObjectTlvInfo;
        }
    }

    pSaveBuffer.Write(data);
}

void RollingBall::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<RollingBallSaveState>();
    auto tlvIterator = map.TLV_From_Offset_Lvl_Cam(pState->mTlvInfo);
    auto pTlv = tlvIterator.GetTlvChecked<relive::Path_RollingBall>(ReliveTypes::eRollingBall);

    auto pBall = relive_new RollingBall(pTlv, pState->mTlvInfo, resMan, map);
    if (pBall)
    {
        pBall->BaseAliveGameObjectPathTLV = TlvIterator::Invalid();
        pBall->BaseAliveGameObjectCollisionLine = nullptr;
        pBall->mXPos = pState->mXPos;
        pBall->mYPos = pState->mYPos;
        pBall->mVelX = pState->mVelX;
        pBall->mVelY = pState->mVelY;
        pBall->mCurrentPath = pState->mCurrentPath;
        pBall->mCurrentLevel = pState->mCurrentLevel;
        pBall->SetSpriteScale(pState->mSpriteScale);
        pBall->SetScale(pState->mScale);
        pBall->GetAnimation().SetFlipX(pState->bFlipX);
        pBall->BaseAliveGameObjectLastLineYPos = FP_FromInteger(pState->mLastLineYPos);
        pBall->BaseAliveGameObjectCollisionLineType = static_cast<s16>(pState->mCollisionLineType);

        pBall->mTlvInfo = pState->mTlvInfo;
        pBall->mReleaseSwitchId = pState->mReleaseSwitchId;
        pBall->mState = static_cast<States>(pState->mState);
        pBall->mMaxSpeed = pState->mMaxSpeed;
        pBall->mAcceleration = pState->mAcceleration;
        pBall->mRollingBallShakerId = pState->mRollingBallShakerId;

        if (pBall->mState == States::eStartRolling || pBall->mState == States::eRolling)
        {
            pBall->GetAnimation().Set_Animation_Data(pBall->GetAnimRes(AnimId::Stone_Ball_Rolling));
        }

        // mRollingBallShakerId above is still the saved tlv-info Guid at
        // this point, not a live runtime id - VUpdate() resolves it via
        // BaseGameObject::RefreshId() once every object has been recreated.
    }
}

void RollingBall::VPostRestore()
{
    if (BaseAliveGameObjectCollisionLineType != -1)
    {
        // Where it was saved is kept: the line is only looked for
        FP restoreHitX = {};
        FP restoreHitY = {};
        gCollisions->Raycast(
            mXPos,
            mYPos - FP_FromInteger(20),
            mXPos,
            mYPos + FP_FromInteger(20),
            &BaseAliveGameObjectCollisionLine,
            &restoreHitX,
            &restoreHitY,
            CollisionMask(static_cast<eLineTypes>(BaseAliveGameObjectCollisionLineType)));
    }

    BaseGameObject::ResolveLink(mRollingBallShakerId, this, "mRollingBallShakerId");


    // Only holds the line type between a save and its restore (it is 0 in a running game)
    BaseAliveGameObjectCollisionLineType = 0;
}

void RollingBall::VUpdate()
{
    switch (mState)
    {
        case States::eInactive:
            if (SwitchStates_Get(mReleaseSwitchId))
            {
                mVelY = FP_FromDouble(2.5);
                mState = States::eStartRolling;
                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Stone_Ball_Rolling));
                auto pRollingBallShaker = relive_new RollingBallShaker(mResMan, mMap);
                if (pRollingBallShaker)
                {
                    mRollingBallShakerId = pRollingBallShaker->mBaseGameObjectId;
                }
            }
            else if (!mMap.Is_Point_In_Current_Camera(
                         mCurrentLevel,
                         mCurrentPath,
                         mXPos,
                         mYPos,
                         0))
            {
                SetDead(true);
            }
            return;

        case States::eStartRolling:
        {
            if (!(GetAnimation().GetCurrentFrame() % 3))
            {
                SfxPlayMono(relive::RandomSfx(relive::SoundEffects::RollingBallNoise1, relive::SoundEffects::RollingBallNoise2), 0);
            }

            Accelerate();

            PathLine* pLine = nullptr;
            FP hitX = {};
            FP hitY = {};

            if (InAirCollision(&pLine, &hitX, &hitY, FP_FromInteger(0)))
            {
                if (pLine->mLineType != eLineTypes::eFloor_0 && pLine->mLineType != eLineTypes::eBackgroundFloor_4)
                {
                    return;
                }

                mVelY = FP_FromInteger(0);
                mXPos = hitX;
                mYPos = hitY;
                BaseAliveGameObjectCollisionLine = pLine;
                mState = States::eRolling;
            }
            return;
        }

        case States::eRolling:
        {
            if (!(GetAnimation().GetCurrentFrame() % 3))
            {
                SfxPlayMono(relive::RandomSfx(relive::SoundEffects::RollingBallNoise1, relive::SoundEffects::RollingBallNoise2), 0);
            }

            Accelerate();

            BaseAliveGameObjectCollisionLine = BaseAliveGameObjectCollisionLine->MoveOnLine(
                &mXPos,
                &mYPos,
                mVelX);

            u16 result = 0;
            CamX_VoidSkipper(mXPos, mVelX, 50, &result);
            if (result == 1 || result == 2)
            {
                MapFollowMe(0);
            }

            CrushThingsInTheWay();

            if (EventGet(Event::kEventDeathReset))
            {
                KillRollingBallShaker();
            }
            else if (!BaseAliveGameObjectCollisionLine)
            {
                mState = States::eFallingAndHittingWall;

                KillRollingBallShaker();

                mXPos += mVelX;
                BaseAliveGameObjectLastLineYPos = mYPos;
            }
            return;
        }

        case States::eFallingAndHittingWall:
        {
            if (WallHit(FP_FromInteger(30), mVelX))
            {
                relive_new ParticleBurst(
                    mXPos,
                    mYPos - FP_FromInteger(30),
                    150,
                    GetSpriteScale(),
                    BurstType::eRocks, mResMan, mMap);

                relive_new Flash(Layer::eLayer_Above_FG1_39, 255, 255, 255, mResMan, mMap, relive::TBlendModes::eBlend_1, 1);

                relive_new ScreenShake(false, false, mResMan, mMap);

                SetDead(true);

                const CameraPos direction = mMap.GetDirection(mCurrentLevel, mCurrentPath, mXPos, mYPos);
                SFX_Play_Camera(relive::SoundEffects::IngameTransition, 50, direction);

                switch (direction)
                {
                    case CameraPos::eCamCurrent_0:
                        SND_SEQ_Play(SeqId::eExplosion1_21, 1, 60, 60);
                        break;

                    case CameraPos::eCamTop_1:
                    case CameraPos::eCamBottom_2:
                        SND_SEQ_Play(SeqId::eExplosion1_21, 1, 40, 40);
                        break;

                    case CameraPos::eCamLeft_3:
                        SND_SEQ_Play(SeqId::eExplosion1_21, 1, 40, 13);
                        break;

                    case CameraPos::eCamRight_4:
                        SND_SEQ_Play(SeqId::eExplosion1_21, 1, 13, 40);
                        break;

                    default:
                        return;
                }
                return;
            }

            if (EventGet(Event::kEventDeathReset))
            {
                SetDead(true);
                CrushThingsInTheWay();
                return;
            }

            PathLine* pLine = nullptr;
            FP hitX = {};
            FP hitY = {};
            if (!InAirCollision(&pLine, &hitX, &hitY, FP_FromDouble(1.8)))
            {
                if (mYPos - BaseAliveGameObjectLastLineYPos > FP_FromInteger(240))
                {
                    if (mEndsAsCrushedBees
                        && !gAbe->mShrivel)
                    {
                        GetAnimation().SetAnimate(false);
                        mXPos = FP_FromInteger(mCrushedBeesX);
                        mYPos = FP_FromInteger(mCrushedBeesY);
                        GetAnimation().SetRenderLayer(Layer::eLayer_RollingBallBombMineCar_35);
                        mState = States::eCrushedBees;
                        CrushThingsInTheWay();
                        return;
                    }
                    SetDead(true);
                }
                CrushThingsInTheWay();
                return;
            }

            mYPos = hitY;
            BaseAliveGameObjectLastLineYPos = mYPos;
            mVelY = (-mVelY * FP_FromDouble(0.8));

            relive_new ScreenShake(false, false, mResMan, mMap);

            const CameraPos direction = mMap.GetDirection(mCurrentLevel, mCurrentPath, mXPos, mYPos);
            SFX_Play_Camera(relive::SoundEffects::IngameTransition, 50, direction);

            switch (direction)
            {
                case CameraPos::eCamCurrent_0:
                    SND_SEQ_Play(SeqId::eExplosion1_21, 1, 60, 60);
                    CrushThingsInTheWay();
                    break;

                case CameraPos::eCamTop_1:
                case CameraPos::eCamBottom_2:
                    SND_SEQ_Play(SeqId::eExplosion1_21, 1, 40, 40);
                    CrushThingsInTheWay();
                    break;

                case CameraPos::eCamLeft_3:
                    SND_SEQ_Play(SeqId::eExplosion1_21, 1, 40, 13);
                    CrushThingsInTheWay();
                    break;

                case CameraPos::eCamRight_4:
                    SND_SEQ_Play(SeqId::eExplosion1_21, 1, 13, 40);
                    CrushThingsInTheWay();
                    break;

                default:
                    CrushThingsInTheWay();
                    return;
            }
            return;
        }

        case States::eCrushedBees:
            if (mCurrentLevel != mMap.mCurrentLevel || mCurrentPath != mMap.mCurrentPath || EventGet(Event::kEventDeathReset))
            {
                SetDead(true);
            }
            return;

        default:
            return;
    }
}

void RollingBall::Accelerate()
{
    if (GetAnimation().GetFlipX())
    {
        if (mVelX > mMaxSpeed)
        {
            mVelX -= mAcceleration;
            mVelY = (-mVelX * FP_FromDouble(0.5));
        }
    }
    else
    {
        if (mVelX < mMaxSpeed)
        {
            mVelX += mAcceleration;
            mVelY = (mVelX * FP_FromDouble(0.5));
        }
    }
}

void RollingBall::CrushThingsInTheWay()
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
            const PSX_RECT bOurRect = VGetBoundingRect();

            auto pAliveObj = static_cast<BaseAliveGameObject*>(pObj);

            const PSX_RECT bObjRect = pAliveObj->VGetBoundingRect();

            if (bOurRect.x <= bObjRect.w
                && bOurRect.w >= bObjRect.x
                && bOurRect.h >= bObjRect.y
                && bOurRect.y <= bObjRect.h)
            {
                pAliveObj->VTakeDamage(this);
            }
        }
    }
}

void RollingBall::KillRollingBallShaker() 
{
    if (mRollingBallShakerId.IsValid())
    {
        auto pShaker = static_cast<RollingBallShaker*>(sObjectIds.Find_Impl(mRollingBallShakerId));
        // It may be gone already, when everything is destroyed at once
        if (pShaker)
        {
            pShaker->mStopShaking = true;
            pShaker->SetDead(true);
        }
        mRollingBallShakerId = {};
    }
}


} // namespace AO
