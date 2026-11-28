#include "stdafx.h"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/WorldStatic.hpp"
#include "MovingBomb.hpp"
#include "../relive_lib/ObjectInit/TrackLineInit.hpp"
#include "../relive_lib/Function.hpp"
#include "Engine.hpp"
#include "Map.hpp"
#include "../relive_lib/Shadow.hpp"
#include "stdlib.hpp"
#include "../relive_lib/Sound/Midi.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/GameObjects/PlatformBase.hpp"
#include "Sfx.hpp"
#include "Abe.hpp"
#include "../relive_lib/GameObjects/AirExplosion.hpp"
#include "../relive_lib/GameObjects/Gibs.hpp"
#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Path.hpp"
#include "../relive_lib/Collisions.hpp"
#include "../relive_lib/FixedPoint.hpp"

static const TintEntry kMovingBombTints[16] = {
    {EReliveLevelIds::eMenu, 127u, 127u, 127u},
    {EReliveLevelIds::eMines, 127u, 127u, 127u},
    {EReliveLevelIds::eNecrum, 127u, 127u, 127u},
    {EReliveLevelIds::eMudomoVault, 127u, 127u, 127u},
    {EReliveLevelIds::eMudancheeVault, 127u, 127u, 127u},
    {EReliveLevelIds::eFeeCoDepot, 127u, 127u, 127u},
    {EReliveLevelIds::eBarracks, 97u, 97u, 97u},
    {EReliveLevelIds::eMudancheeVault_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBonewerkz, 127u, 127u, 127u},
    {EReliveLevelIds::eBrewery, 127u, 127u, 127u},
    {EReliveLevelIds::eBrewery_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eMudomoVault_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBarracks_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBonewerkz_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eCredits, 127u, 127u, 127u}};

// The one that plays the sound
static WorldStatic<Guid> sMovingBombId("AE.MovingBomb.sMovingBombId", Guid{});

MovingBomb::MovingBomb(relive::Path_MovingBomb* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAliveGameObject(0, resMan, map)
{
    SetCanExplode(true);

    SetType(ReliveTypes::eTimedMine_or_MovingBomb);

    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::MovingBomb));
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

void MovingBomb::BlowUp()
{
    SetCanExplode(false);
    mState = States::eBlowingUp_6;
    mVelY = FP_FromInteger(0);
    mTimer = MakeTimer(1);
    SfxPlayMono(relive::SoundEffects::GreenTick, 100, GetSpriteScale());
}


void MovingBomb::VScreenChanged()
{
    BaseGameObject::VScreenChanged();

    if (!mPersistOffscreen)
    {
        SetDead(true);
        return;
    }

    const FP xDelta = FP_Abs(sControlledCharacter->mXPos - mXPos);
    if (xDelta > FP_FromInteger(750))
    {
        SetDead(true);
        return;
    }

    const FP yDelta = FP_Abs(sControlledCharacter->mYPos - mYPos);
    if (yDelta > FP_FromInteger(520))
    {
        SetDead(true);
        return;
    }
}


bool MovingBomb::VTakeDamage(BaseGameObject* pFrom)
{
    if (GetDead() || mHealth <= FP_FromInteger(0))
    {
        return true;
    }

    switch (pFrom->Type())
    {
        case ReliveTypes::eAbilityRing:
        case ReliveTypes::eAirExplosion:
        case ReliveTypes::eShrykull:
        {
            mHealth = FP_FromInteger(0);
            relive_new AirExplosion(mXPos, mYPos, GetSpriteScale(), 0, mResMan, mMap);

            relive_new Gibs(GibType::eMetal, mXPos, mYPos, FP_FromInteger(0), FP_FromInteger(5), GetSpriteScale(), 0, mResMan, mMap);

            mState = States::eKillMovingBomb_7;

            GetAnimation().SetRender(false);
            mTimer = MakeTimer(4);
        }
            return false;

        case ReliveTypes::eElectrocute:
            mState = States::eKillMovingBomb_7;
            return false;

        default:
            return true;
    }
}

void MovingBomb::VRender(OrderingTable& ot)
{
    if (GetAnimation().GetRender())
    {
        BaseAnimatedWithPhysicsGameObject::VRender(ot);
    }
}

void MovingBomb::VOnThrowableHit(BaseGameObject* /*pObj*/)
{
    if (!GetElectrocuted())
    {
        BlowUp();
    }
}

s16 MovingBomb::HitObject()
{
    const PSX_RECT bRect = VGetBoundingRect();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObjIter = gBaseAliveGameObjects->ItemAt(i);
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
                    if (bRect.x <= objRect.w && bRect.w >= objRect.x && bRect.h >= objRect.y && bRect.y <= objRect.h && pObjIter->GetSpriteScale() == GetSpriteScale() && pObjIter->mCurrentPath == mCurrentPath)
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
        BaseAliveGameObjectCollisionLine = BaseAliveGameObjectCollisionLine->MoveOnLine(&mXPos, &mYPos, mVelX);
    }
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
            if (!GetElectrocuted())
            {
                BlowUp();
            }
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
                        mChannelMask = SfxPlayMono(relive::SoundEffects::SecurityOrb, 55, GetSpriteScale());
                    }
                    else
                    {
                        mChannelMask = SfxPlayMono(relive::SoundEffects::SecurityOrb, 80, GetSpriteScale());
                    }
                    sMovingBombId = mBaseGameObjectId;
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
                        mChannelMask = SfxPlayMono(relive::SoundEffects::SecurityOrb, 12, GetSpriteScale());
                        sMovingBombId = mBaseGameObjectId;
                    }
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
                SfxPlayMono(relive::SoundEffects::GreenTick, 100, GetSpriteScale());

                mHealth = FP_FromInteger(0);

                relive_new AirExplosion(
                    mXPos,
                    mYPos,
                    GetSpriteScale(),
                    0, mResMan, mMap);

                relive_new Gibs(
                    GibType::eMetal,
                    mXPos,
                    mYPos,
                    FP_FromInteger(0),
                    FP_FromInteger(5),
                    GetSpriteScale(),
                    0, mResMan, mMap);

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
            return;
    }
}

std::vector<BaseGameObject::NotStateMemory> MovingBomb::VNotStateMemory()
{
    // The channels its sound plays on
    return {{&mChannelMask, sizeof(mChannelMask)}};
}

void MovingBomb::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    MovingBombSaveState data = {};
    data.mState = static_cast<s32>(mState);
    data.mTimer = mTimer;
    data.mSpeed = mSpeed;
    data.mChannelMask = 0; // the sound system's channels, not state: the sound is made again
    data.mPersistOffscreen = mPersistOffscreen;
    pSaveBuffer.Write(data);
}

void MovingBomb::RestoreFromSaveState(const MovingBombSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj || pObj->Type() != ReliveTypes::eTimedMine_or_MovingBomb)
    {
        return;
    }
    MovingBomb* p = static_cast<MovingBomb*>(pObj);
    p->mState = static_cast<States>(state.mState);
    p->mTimer = state.mTimer;
    p->mSpeed = state.mSpeed;
    p->mChannelMask = state.mChannelMask;
    p->mPersistOffscreen = state.mPersistOffscreen;
}
