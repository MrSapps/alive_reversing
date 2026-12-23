#include "stdafx_ao.h"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/Function.hpp"
#include "Meat.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/Shadow.hpp"
#include "Engine.hpp"
#include "../relive_lib/GameObjects/ThrowableArray.hpp"
#include "Abe.hpp"
#include "Sfx.hpp"
#include "Math.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/GameObjects/PlatformBase.hpp"
#include "../relive_lib/Collisions.hpp"
#include "../relive_lib/GameObjects/BaseThrowable.hpp"
#include "../relive_lib/Engine.hpp"
#include "../relive_lib/GameObjects/Particle.hpp"
#include "../relive_lib/Grid.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "Path.hpp"
#include "Map.hpp"

namespace AO {

void Meat::VScreenChanged()
{
    if (mMap.PathChanged() || mMap.LevelChanged())
    {
        SetDead(true);
    }
}

Meat::~Meat()
{
    if (!mBaseThrowableDead)
    {
        if (gThrowableArray)
        {
            gThrowableArray->Remove(mBaseThrowableCount >= 1 ? mBaseThrowableCount : 1);
        }
    }
}

void Meat::VThrow(FP velX, FP velY)
{
    GetAnimation().SetRender(true);

    mVelX = velX;
    mVelY = velY;

    if (mBaseThrowableCount == 0)
    {
        mState = 2;
    }
    else
    {
        mState = 1;
    }
}

bool Meat::VCanThrow()
{
    return mState == 2;
}

bool Meat::VCanEatMe()
{
    return mState != 0;
}

bool Meat::VIsFalling()
{
    return mState == 5;
}

void Meat::VTimeToExplodeRandom()
{
    // Empty
}

Meat::StepResult Meat::StepInTheAir(ThrowBody& b, FP scale, ThrowMap& map)
{
    StepResult result;
    b.mPrevX = b.mX;
    b.mPrevY = b.mY;

    if (b.mVelY < FP_FromInteger(18))
    {
        b.mVelY += FP_FromInteger(kThrowableGravity);
    }

    b.mX += b.mVelX;
    b.mY += b.mVelY;

    u16 skipped = 0;
    b.mX = CamX_VoidSkipper(b.mX, b.mVelX, 8, &skipped);

    if (skipped)
    {
        b.mPrevX = b.mX - b.mVelX;
    }

    b.mY = CamY_VoidSkipper(b.mY, b.mVelY, 8, &skipped);

    if (skipped)
    {
        b.mPrevY = b.mY - b.mVelY;
    }

    const ThrowRayHit hit = map.Cast(b.mPrevX, b.mPrevY, b.mX, b.mY, ThrowRayKind::eFloorOrWalls);
    if (!hit.mHit)
    {
        return result;
    }

    switch (hit.mType)
    {
        case eLineTypes::eFloor_0:
        case eLineTypes::eBackgroundFloor_4:
        case eLineTypes::eDynamicCollision_32:
        case eLineTypes::eBackgroundDynamicCollision_36:
            if (b.mVelY > FP_FromInteger(0))
            {
                b.mX = FP_FromInteger(SnapToXGrid_AO(scale, FP_GetExponent(hit.mX)));
                b.mY = hit.mY;

                b.mVelY = FP_FromInteger(0);
                b.mVelX = FP_FromInteger(0);
                result.mLanded = true;
            }
            break;

        case eLineTypes::eWallLeft_1:
        case eLineTypes::eBackgroundWallLeft_5:
            result.mLeavesTheLine = true;
            if (b.mVelX >= FP_FromInteger(0))
            {
                break;
            }

            b.mVelX = (-b.mVelX / FP_FromInteger(2));
            result.mBounced = true;

            if (b.mVelY >= FP_FromInteger(0))
            {
                break;
            }

            b.mVelY = FP_FromInteger(0);
            break;

        case eLineTypes::eWallRight_2:
        case eLineTypes::eBackgroundWallRight_6:
            if (b.mVelX > FP_FromInteger(0))
            {
                b.mVelX = (-b.mVelX / FP_FromInteger(4));
                result.mBounced = true;

                if (b.mVelY < FP_FromInteger(0))
                {
                    b.mVelY = FP_FromInteger(0);
                }
            }

            result.mLeavesTheLine = true;
            break;

        default:
            break;
    }
    return result;
}

void Meat::InTheAir()
{
    ThrowBody b;
    b.mX = mXPos;
    b.mY = mYPos;
    b.mVelX = mVelX;
    b.mVelY = mVelY;
    GameThrowMap map(mPathLine, GetSpriteScale() == FP_FromInteger(1));
    const StepResult result = StepInTheAir(b, GetSpriteScale(), map);
    mPreviousXPos = b.mPrevX;
    mPreviousYPos = b.mPrevY;
    mXPos = b.mX;
    mYPos = b.mY;
    mVelX = b.mVelX;
    mVelY = b.mVelY;

    if (result.mLanded)
    {
        mState = 3;

        SFX_Play_Pitch(relive::SoundEffects::MeatBounce, 0, -650);
        EventBroadcast(Event::kEventNoise, this);
        EventBroadcast(Event::kEventSuspiciousNoise, this);
        AddToPlatform();
    }
    else if (result.mBounced)
    {
        SFX_Play_Pitch(relive::SoundEffects::MeatBounce, 0, -650);
        EventBroadcast(Event::kEventNoise, this);
        EventBroadcast(Event::kEventSuspiciousNoise, this);
    }

    if (result.mLeavesTheLine)
    {
        mPathLine = nullptr;
    }
}

void Meat::VPostRestore()
{
    // The line is looked for again where the object is
    if (mSavedPathLineType != -1)
    {
        // The line it was on, when it is still the kind of line it was
        PathLine* pSaved = mSavedPathLineIdx > 0 && mSavedPathLineIdx <= gCollisions->mMaxCount ? gCollisions->Get_Line_At_Idx(static_cast<s16>(mSavedPathLineIdx - 1)) : nullptr;
        if (pSaved && static_cast<s32>(pSaved->mLineType) == mSavedPathLineType)
        {
            mPathLine = pSaved;
        }
        else
        {
            FP hitX = {};
            FP hitY = {};
            gCollisions->Raycast(
                mXPos,
                mYPos - FP_FromInteger(10),
                mXPos,
                mYPos + FP_FromInteger(10),
                &mPathLine,
                &hitX,
                &hitY,
                CollisionMask(static_cast<eLineTypes>(mSavedPathLineType)));
        }
    }
    mSavedPathLineType = -1;
    mSavedPathLineIdx = -1;
}

void Meat::VUpdate()
{
    if (gNumCamSwappers == 0)
    {
        if (EventGet(Event::kEventDeathReset))
        {
            SetDead(true);
        }

        // TODO: states enum
        switch (mState)
        {
            case 1:
                InTheAir();
                break;

            case 2:
            {
                InTheAir();
                const PSX_RECT bRect = VGetBoundingRect();

                const PSX_Point xy = {bRect.x, static_cast<s16>(bRect.y + 5)};
                const PSX_Point wh = {bRect.w, static_cast<s16>(bRect.h + 5)};

                CheckPlatformCollision(xy, wh, *gBaseGameObjects);

                if (mYPos > FP_FromInteger(mMap.GetPath().VGetMapSize().y))
                {
                    SetDead(true);
                }
                break;
            }

            case 3:
                if (FP_Abs(mVelX) < FP_FromInteger(1))
                {
                    GetAnimation().SetLoop(false);
                }

                if (FP_Abs(mVelX) >= FP_FromDouble(0.5))
                {
                    if (mVelX <= FP_FromInteger(0))
                    {
                        mVelX += FP_FromDouble(0.01);
                    }
                    else
                    {
                        mVelX -= FP_FromDouble(0.01);
                    }

                    mPathLine = mPathLine->MoveOnLine(&mXPos, &mYPos, mVelX);
                    if (!mPathLine)
                    {
                        mState = 2;
                        GetAnimation().SetLoop(true);
                    }
                }
                else
                {
                    mVelX = FP_FromInteger(0);
                    mCollectionRect.x = mXPos - ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2);
                    mCollectionRect.y = mYPos - ScaleToGridSize(GetSpriteScale());
                    mCollectionRect.w = mXPos + ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2);
                    mCollectionRect.h = mYPos;

                    SetInteractive(true);
                    mState = 4;
                }
                break;

            case 4:
                if (mMap.Is_Point_In_Current_Camera(mCurrentLevel, mCurrentPath, mXPos, mYPos, 0))
                {
                    mDeadTimer = MakeTimer(600);
                }

                if (static_cast<s32>(sGnFrame) > mShimmerTimer)
                {
                    New_TintShiny_Particle(
                        mXPos + GetSpriteScale(),
                        mYPos + (GetSpriteScale() * FP_FromInteger(-7)),
                        FP_FromDouble(0.3),
                        Layer::eLayer_Foreground_36, mResMan, mMap);
                    mShimmerTimer = Math_NextRandom() % 16 + MakeTimer(60);
                }
                if (mDeadTimer < static_cast<s32>(sGnFrame))
                {
                    SetDead(true);
                }
                break;

            case 5:
                mVelY += FP_FromInteger(kThrowableGravity);
                mXPos += mVelX;
                mYPos += mVelY;

                if (!mMap.Is_Point_In_Current_Camera(
                        mCurrentLevel,
                        mCurrentPath,
                        mXPos,
                        mVelY + mYPos,
                        0))
                {
                    SetDead(true);
                }
                break;

            default:
                return;
        }
    }
}

bool Meat::OnCollision(BaseAnimatedWithPhysicsGameObject* pHit)
{
    if (!pHit->GetCanExplode())
    {
        return true;
    }

    if (pHit->Type() == ReliveTypes::eMine || pHit->Type() == ReliveTypes::eUXB || pHit->Type() == ReliveTypes::eTimedMine)
    {
        return true;
    }

    const PSX_RECT bRect = pHit->VGetBoundingRect();

    ThrowBody b;
    b.mX = mXPos;
    b.mY = mYPos;
    b.mPrevX = mPreviousXPos;
    b.mPrevY = mPreviousYPos;
    b.mVelX = mVelX;
    b.mVelY = mVelY;
    b.BounceBackFrom({bRect.x, bRect.y, bRect.w, bRect.h});
    mXPos = b.mX;
    mYPos = b.mY;
    mVelX = b.mVelX;
    mVelY = b.mVelY;

    pHit->VOnThrowableHit(this);
    SFX_Play_Pitch(relive::SoundEffects::MeatBounce, 0, -650);
    return false;
}

void Meat::AddToPlatform()
{
    BaseAddToPlatform();
}


s16 Meat::VGetCount()
{
    if (mState == 4 && mBaseThrowableCount == 0)
    {
        return 1;
    }

    return mBaseThrowableCount;
}

void Meat::VOnTrapDoorOpen()
{
    auto pPlatform = static_cast<PlatformBase*>(sObjectIds.Find_Impl(BaseAliveGameObject_PlatformId));
    if (pPlatform)
    {
        pPlatform->VRemove(this);
        BaseAliveGameObject_PlatformId = Guid{};
        if (mState == 3 || mState == 4)
        {
            mState = 1;
        }
    }
}

void Meat::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    MeatSaveState data = {};
    data.mState = mState;
    data.mPreviousXPos = mPreviousXPos;
    data.mPreviousYPos = mPreviousYPos;
    data.mShimmerTimer = mShimmerTimer;
    data.mDeadTimer = mDeadTimer;
    data.mBaseThrowableCount = mBaseThrowableCount;
    data.mBaseThrowableDead = mBaseThrowableDead;
    data.mPathLineType = mPathLine ? static_cast<s32>(mPathLine->mLineType) : -1;
    data.mPathLineIdx = mPathLine ? static_cast<s32>(mPathLine - gCollisions->mCollisionArray) + 1 : 0;
    pSaveBuffer.Write(data);
}

void Meat::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const MeatSaveState& state = *pData.ReadTmpPtr<MeatSaveState>();
    Meat* p = relive_new Meat(FP_FromInteger(0), FP_FromInteger(0), 0, resMan, map);
    if (!p)
    {
        return;
    }
    p->mState = state.mState;
    p->mPreviousXPos = state.mPreviousXPos;
    p->mPreviousYPos = state.mPreviousYPos;
    p->mShimmerTimer = state.mShimmerTimer;
    p->mDeadTimer = state.mDeadTimer;
    p->mBaseThrowableCount = state.mBaseThrowableCount;
    p->mBaseThrowableDead = state.mBaseThrowableDead;
    p->mSavedPathLineType = state.mPathLineType;
    p->mSavedPathLineIdx = state.mPathLineIdx;
}

} // namespace AO
