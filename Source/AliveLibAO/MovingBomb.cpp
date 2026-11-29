#include "stdafx_ao.h"
#include "../relive_lib/SpriteDrawOffset.hpp"
#include "../relive_lib/WorldStatic.hpp"
#include "../relive_lib/Function.hpp"
#include "MovingBomb.hpp"
#include "../relive_lib/ObjectInit/TrackLineInit.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "Map.hpp"
#include "Engine.hpp"
#include "../relive_lib/Shadow.hpp"
#include "../relive_lib/Collisions.hpp"
#include "../relive_lib/GameObjects/PlatformBase.hpp"
#include "Midi.hpp"
#include "../relive_lib/GameObjects/Gibs.hpp"
#include "../relive_lib/GameObjects/AirExplosion.hpp"
#include "Sfx.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Events.hpp"
#include "Abe.hpp"
#include "Math.hpp"
#include "../relive_lib/Grid.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/FixedPoint.hpp"

namespace AO {

static const TintEntry kMovingBombTints[4] = {
    {EReliveLevelIds::eStockYards, 30u, 30u, 55u},
    {EReliveLevelIds::eStockYardsReturn, 30u, 30u, 55u},
    {EReliveLevelIds::eNone, 127u, 127u, 127u}};

static WorldStatic<Guid> sMovingBombId("AO.MovingBomb.sMovingBombId", Guid{});

MovingBomb::MovingBomb(relive::Path_MovingBomb* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : ::BaseAliveGameObject(0, resMan, map)
{
    SetCanExplode(true);
    SetType(ReliveTypes::eTimedMine);

    mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::MovingBomb));
    Animation_Init(GetAnimRes(AnimId::MovingBomb));

    GetAnimation().SetSemiTrans(true);
    GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_0);
    mState = States::eTriggeredBySwitch_1;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        SetScale(Scale::Bg);
        GetAnimation().SetRenderLayer(Layer::eLayer_RollingBallBombMineCar_Half_16);
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
        SetScale(Scale::Fg);
        GetAnimation().SetRenderLayer(Layer::eLayer_RollingBallBombMineCar_35);
    }

    mXPos = FP_FromInteger(pTlv->mTopLeftX);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);

    mSpeed = FP_FromRaw(pTlv->mSpeed << 8);
    mVelX = FP_FromRaw(pTlv->mStartSpeed << 8);
    mStartMovingSwitchId = pTlv->mStartMovingSwitchId;
    mTimer = sGnFrame;
    mYOffset = static_cast<s16>(SpriteDrawOffset::AoY(ReliveTypes::eMovingBomb));
    mTlvId = tlvId;
    mPersistOffscreen = pTlv->mPersistOffscreen;

    if (pTlv->mTriggeredByAlarm)
    {
        mState = States::eTriggeredByAlarm_0;
        GetAnimation().SetRender(false);
    }

    SetTint(kMovingBombTints, mMap.mCurrentLevel);

    // Where a moving bomb is put on its track line is MovingBombInit's
    const TrackPoint init = MovingBombInit::Run(*pTlv, gCollisions->Lines());
    BaseAliveGameObjectCollisionLine = init.mFound ? &gCollisions->mCollisionArray[init.mLineIndex] : nullptr;
    if (init.mFound)
    {
        mYPos = FP_FromRaw(init.mYRaw);
        mXPos = FP_FromRaw(init.mXRaw);
    }

    CreateShadow();
}

MovingBomb::~MovingBomb()
{
    auto pPlatform = static_cast<PlatformBase*>(sObjectIds.Find_Impl(BaseAliveGameObject_PlatformId));
    if (pPlatform)
    {
        pPlatform->VRemove(this);
        BaseAliveGameObject_PlatformId = Guid{};
    }

    if (mState == States::eBlowingUp_6 || mState == States::eKillMovingBomb_7)
    {
        mMap.TLV_Delete(mTlvId);
    }
    else
    {
        mMap.TLV_Reset(mTlvId);
    }

    if (sMovingBombId.Get() == mBaseGameObjectId)
    {
        if (mChannelMask)
        {
            SND_Stop_Channels_Mask(mChannelMask);
            mChannelMask = 0;
        }
        sMovingBombId = Guid{};
    }
}


void MovingBomb::VScreenChanged()
{
    if (!mPersistOffscreen || mMap.LevelChanged() || mMap.PathChanged())
    {
        SetDead(true);
    }
}

bool MovingBomb::VTakeDamage(BaseGameObject* pFrom)
{
    if (GetDead() || mHealth <= FP_FromInteger(0))
    {
        return true;
    }



    if (pFrom->Type() != ReliveTypes::eAbilityRing && pFrom->Type() != ReliveTypes::eAirExplosion && pFrom->Type() != ReliveTypes::eShrykull)
    {
        return false;
    }

    mHealth = FP_FromInteger(0);

    relive_new AirExplosion(
        mXPos,
        mYPos,
        GetSpriteScale(),
        false, mResMan, mMap);

    relive_new Gibs(
        GibType::eMetal,
        mXPos,
        mYPos,
        FP_FromInteger(0),
        FP_FromInteger(5),
        GetSpriteScale(),
        false, mResMan, mMap);

    mState = States::eKillMovingBomb_7;
    GetAnimation().SetRender(false);
    mTimer = MakeTimer(4);
    return false;
}

void MovingBomb::VRender(OrderingTable& ot)
{
    if (GetAnimation().GetRender())
    {
        BaseAnimatedWithPhysicsGameObject::VRender(ot);
    }
}

void MovingBomb::VOnThrowableHit(BaseGameObject* /*pFrom*/)
{
    SetCanExplode(false);
    mState = States::eBlowingUp_6;
    mVelY = FP_FromInteger(0);
    mTimer = MakeTimer(1);
    SfxPlayMono(relive::SoundEffects::GreenTick, 100);
}

s16 MovingBomb::HitObject()
{
    const PSX_RECT ourRect = VGetBoundingRect();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        ::BaseAliveGameObject* pObjIter = gBaseAliveGameObjects->ItemAt(i);
        if (!pObjIter)
        {
            break;
        }

        if (pObjIter != this)
        {
            if (pObjIter->GetCanSetOffExplosives())
            {
                if (pObjIter->mHealth > FP_FromInteger(0))
                {
                    const PSX_RECT objRect = pObjIter->VGetBoundingRect();
                    if (ourRect.Overlaps(objRect) && pObjIter->GetSpriteScale() == GetSpriteScale())
                    {
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

void MovingBomb::FollowLine()
{
    if (BaseAliveGameObjectCollisionLine)
    {
        const FP oldX = mXPos;
        const FP oldY = mYPos;

        BaseAliveGameObjectCollisionLine = BaseAliveGameObjectCollisionLine->MoveOnLine(&mXPos, &mYPos, mVelX);
        if (BaseAliveGameObjectCollisionLine)
        {
            u16 a4 = 0;
            const FP screen_x = CamX_VoidSkipper(oldX, mXPos - oldX, 12, &a4);
            if (a4)
            {
                FP hitX = {};
                FP hitY = {};
                mXPos = screen_x;
                if (gCollisions->Raycast(
                        mXPos,
                        mYPos - FP_FromInteger(20),
                        mXPos,
                        mYPos + FP_FromInteger(20),
                        &BaseAliveGameObjectCollisionLine,
                        &hitX,
                        &hitY,
                        CollisionMask(eTrackLine_8)))
                {
                    mYPos = hitY;
                }
            }

            // OG bug? Why y = oldx, surely y-oldy ?
            const FP screen_y = CamY_VoidSkipper(oldY, mYPos - oldX, 12, &a4);
            if (a4)
            {
                FP hitX = {};
                FP hitY = {};
                mYPos = screen_y;
                if (gCollisions->Raycast(
                        mXPos - FP_FromInteger(20),
                        mYPos,
                        mXPos + FP_FromInteger(20),
                        mYPos,
                        &BaseAliveGameObjectCollisionLine,
                        &hitX,
                        &hitY,
                        CollisionMask(eTrackLine_8)))
                {
                    mXPos = hitX;
                }
            }
        }
    }
}

void MovingBomb::VPostRestore()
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


    // Only holds the line type between a save and its restore (it is 0 in a running game)
    BaseAliveGameObjectCollisionLineType = 0;
}

void MovingBomb::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (mState == States::eTriggeredByAlarm_0 || mState == States::eTriggeredBySwitch_1 || mState == States::eMoving_2 || mState == States::eStopMoving_3 || mState == States::eWaitABit_4 || mState == States::eToMoving_5)
    {
        if (HitObject())
        {
            SetCanExplode(false);
            mState = States::eBlowingUp_6;
            mVelY = FP_FromInteger(0);
            mTimer = MakeTimer(1);
            SfxPlayMono(relive::SoundEffects::GreenTick, 100);
        }
    }

    if (!sMovingBombId.Get().IsValid() || sMovingBombId.Get() == mBaseGameObjectId)
    {
        if (GetAnimation().GetCurrentFrame() != 0 && GetAnimation().GetCurrentFrame() != 7)
        {
            sMovingBombId = mBaseGameObjectId;
        }
        else
        {
            if (mChannelMask)
            {
                SND_Stop_Channels_Mask(mChannelMask);
            }

            if (VIsObjNearby(FP_FromInteger(700), gAbe))
            {
                if (FP_Abs(gAbe->mYPos - mYPos) <= FP_FromInteger(700))
                {
                    if (mState == States::eWaitABit_4)
                    {
                        mChannelMask = SfxPlayMono(relive::SoundEffects::SecurityOrb, 55);
                    }
                    else
                    {
                        mChannelMask = SfxPlayMono(relive::SoundEffects::SecurityOrb, 80);
                    }
                }
            }
            else
            {
                if (mState == States::eWaitABit_4)
                {
                    mChannelMask = 0;
                    sMovingBombId = mBaseGameObjectId;
                }
                else
                {
                    mChannelMask = SfxPlayMono(relive::SoundEffects::SecurityOrb, 12);
                    sMovingBombId = mBaseGameObjectId;
                }
            }
        }
    }

    switch (mState)
    {
        case States::eTriggeredByAlarm_0:
            if (EventGet(Event::kEventAlarm))
            {
                GetAnimation().SetRender(true);
                mState = States::eMoving_2;
            }
            break;

        case States::eTriggeredBySwitch_1:
            if (SwitchStates_Get(mStartMovingSwitchId))
            {
                mState = States::eMoving_2;
            }
            break;

        case States::eMoving_2:
            if (mVelX < mSpeed)
            {
                mVelX += (GetSpriteScale() * FP_FromDouble(0.5));
            }

            FollowLine();

            BaseAliveGameObjectPathTLV = mMap.VTLV_Get_At_Of_Type(
                FP_GetExponent(mXPos),
                FP_GetExponent(mYPos),
                FP_GetExponent(mXPos),
                FP_GetExponent(mYPos),
                ReliveTypes::eMovingBombStopper);

            if (BaseAliveGameObjectPathTLV.GetTlv())
            {
                auto pStopper = BaseAliveGameObjectPathTLV.GetTlv<relive::Path_MovingBombStopper>();
                mMinStopTime = pStopper->mMinStopTime;
                mMaxStopTime = pStopper->mMaxStopTime;
                mState = States::eStopMoving_3;
            }
            break;

        case States::eStopMoving_3:
            mVelX -= (GetSpriteScale() * FP_FromDouble(0.5));
            if (mVelX < FP_FromInteger(0))
            {
                mState = States::eWaitABit_4;
                mTimer = MakeTimer(Math_RandomRange(mMinStopTime, mMaxStopTime));
            }

            FollowLine();
            break;

        case States::eWaitABit_4:
            if (mTimer <= static_cast<s32>(sGnFrame))
            {
                mState = States::eToMoving_5;
            }
            break;

        case States::eToMoving_5:
            if (mVelX < mSpeed)
            {
                mVelX += (GetSpriteScale() * FP_FromDouble(0.5));
            }

            FollowLine();

            BaseAliveGameObjectPathTLV = mMap.VTLV_Get_At_Of_Type(
                FP_GetExponent(mXPos),
                FP_GetExponent(mYPos),
                FP_GetExponent(mXPos),
                FP_GetExponent(mYPos),
                ReliveTypes::eMovingBombStopper);
            if (!BaseAliveGameObjectPathTLV.GetTlv())
            {
                mState = States::eMoving_2;
            }
            break;

        case States::eBlowingUp_6:
            if (mTimer <= static_cast<s32>(sGnFrame))
            {
                SfxPlayMono(relive::SoundEffects::GreenTick, 100);

                mHealth = FP_FromInteger(0);

                relive_new AirExplosion(
                    mXPos,
                    mYPos,
                    GetSpriteScale(),
                    false, mResMan, mMap);

                relive_new Gibs(
                    GibType::eMetal,
                    mXPos,
                    mYPos,
                    FP_FromInteger(0),
                    FP_FromInteger(5),
                    GetSpriteScale(),
                    false, mResMan, mMap);

                mState = States::eKillMovingBomb_7;
                GetAnimation().SetRender(false);
                mTimer = MakeTimer(4);
            }
            break;

        case States::eKillMovingBomb_7:
            if (mTimer <= static_cast<s32>(sGnFrame))
            {
                SetDead(true);
            }
            break;

        default:
            break;
    }
}

std::vector<BaseGameObject::NotStateMemory> MovingBomb::VNotStateMemory()
{
    // The channels its sound plays on
    return {{&mChannelMask, sizeof(mChannelMask)}};
}

void MovingBomb::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    // An electrocuted one is saved too: the original left it out, as the electrocution holds a pointer to it
    MovingBombSaveState data = {};

    data.mXPos = mXPos;
    data.mYPos = mYPos;
    data.mVelX = mVelX;
    data.mVelY = mVelY;
    data.mCurrentPath = mCurrentPath;
    data.mCurrentLevel = mCurrentLevel;
    data.mSpriteScale = GetSpriteScale();
    data.mScale = GetScale();
    data.bFlipX = GetAnimation().GetFlipX();
    data.mRender = GetAnimation().GetRender();
    data.mLastLineYPos = static_cast<u16>(FP_GetExponent(BaseAliveGameObjectLastLineYPos));

    data.mCollisionLineType = eLineTypes::eNone_m1;
    if (BaseAliveGameObjectCollisionLine)
    {
        data.mCollisionLineType = BaseAliveGameObjectCollisionLine->mLineType;
    }

    data.mState = static_cast<s16>(mState);
    data.mTlvId = mTlvId;
    data.mTimer = mTimer;
    data.mSpeed = mSpeed;
    data.mStartMovingSwitchId = mStartMovingSwitchId;
    data.mMinStopTime = mMinStopTime;
    data.mMaxStopTime = mMaxStopTime;
    data.mChannelMask = 0; // the sound system's channels, not state: the sound is made again
    data.mPersistOffscreen = mPersistOffscreen;

    pSaveBuffer.Write(data);
}

void MovingBomb::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<MovingBombSaveState>();
    auto tlvIterator = map.TLV_From_Offset_Lvl_Cam(pState->mTlvId);
    auto pTlv = tlvIterator.GetTlvChecked<relive::Path_MovingBomb>(ReliveTypes::eMovingBomb);

    auto pBomb = relive_new MovingBomb(pTlv, pState->mTlvId, resMan, map);
    if (pBomb)
    {
        pBomb->BaseAliveGameObjectPathTLV = TlvIterator::Invalid();
        pBomb->BaseAliveGameObjectCollisionLine = nullptr;
        pBomb->mXPos = pState->mXPos;
        pBomb->mYPos = pState->mYPos;
        pBomb->mVelX = pState->mVelX;
        pBomb->mVelY = pState->mVelY;
        pBomb->mCurrentPath = pState->mCurrentPath;
        pBomb->mCurrentLevel = pState->mCurrentLevel;
        pBomb->SetSpriteScale(pState->mSpriteScale);
        pBomb->SetScale(pState->mScale);
        pBomb->GetAnimation().SetFlipX(pState->bFlipX);
        pBomb->GetAnimation().SetRender(pState->mRender);
        pBomb->BaseAliveGameObjectLastLineYPos = FP_FromInteger(pState->mLastLineYPos);
        pBomb->BaseAliveGameObjectCollisionLineType = static_cast<s16>(pState->mCollisionLineType);

        pBomb->mState = static_cast<States>(pState->mState);
        pBomb->mTlvId = pState->mTlvId;
        pBomb->mTimer = pState->mTimer;
        pBomb->mSpeed = pState->mSpeed;
        pBomb->mStartMovingSwitchId = pState->mStartMovingSwitchId;
        pBomb->mMinStopTime = pState->mMinStopTime;
        pBomb->mMaxStopTime = pState->mMaxStopTime;
        pBomb->mChannelMask = pState->mChannelMask;
        pBomb->mPersistOffscreen = pState->mPersistOffscreen;

        // Arms the VUpdate() block above that re-raycasts the collision
        // line - see BaseAliveGameObjectCollisionLineType above.
    }
}

} // namespace AO
