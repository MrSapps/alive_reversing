#include "stdafx_ao.h"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "Rock.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/GameObjects/Grenade.hpp"
#include "../relive_lib/GameObjects/ThrowableArray.hpp"
#include "Math.hpp"
#include "../relive_lib/Events.hpp"
#include "Sfx.hpp"
#include "../relive_lib/Collisions.hpp"
#include "Engine.hpp"
#include "../relive_lib/GameObjects/Particle.hpp"
#include "../relive_lib/Grid.hpp"
#include "Map.hpp"
#include "../relive_lib/FixedPoint.hpp"

namespace AO {

Rock::Rock(FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map)
    : BaseThrowable(resMan, map)
{
    SetType(ReliveTypes::eRock);

    mBaseThrowableDead = 0;

    mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::Rock));
    Animation_Init(GetAnimRes(AnimId::Rock));

    SetInteractive(false);
    GetAnimation().SetRender(false);
    GetAnimation().SetSemiTrans(false);

    mXPos = xpos;
    mYPos = ypos;

    mPreviousXPos = xpos;
    mPreviousYPos = ypos;

    mVelX = FP_FromInteger(0);
    mVelY = FP_FromInteger(0);

    mBaseThrowableCount = count;
    mState = RockStates::eNone_0;

    mLoadedPals.push_back(resMan.LoadPal(PalId::BlueRock));

    // The palette the level gives rocks (the Stock Yards' are blue)
    const PalId rockPal = LevelPalette("rock");
    if (rockPal != PalId::Default)
    {
        if (rockPal != PalId::BlueRock)
        {
            // (the blue one is loaded above)
            mLoadedPals.push_back(resMan.LoadPal(rockPal));
        }
        GetAnimation().LoadPal(GetPalRes(rockPal));
    }
    else
    {
        GetAnimation().ReloadPal();
    }

    mBounceCount = 0;

    CreateShadow();
}

Rock::~Rock()
{
    if (!gInfiniteThrowables && !mBaseThrowableDead)
    {
        if (gThrowableArray)
        {
            gThrowableArray->Remove(mBaseThrowableCount >= 1 ? mBaseThrowableCount : 1);
        }
    }
}

void Rock::VPostRestore()
{
    // The line is looked for again where the object is
    if (mSavedPathLineType != -1)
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
        if (!mPathLine && mSavedPathLineIdx >= 0)
        {
            mPathLine = gCollisions->Get_Line_At_Idx(static_cast<s16>(mSavedPathLineIdx));
        }
    }
    mSavedPathLineType = -1;
    mSavedPathLineIdx = -1;
}

void Rock::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    switch (mState)
    {
        case RockStates::eFallingOutOfRockSack_1:
            InTheAir();
            return;

        case RockStates::eRolling_2:
            if (FP_Abs(mVelX) >= FP_FromInteger(1))
            {
                if (mVelX < FP_FromInteger(0))
                {
                    mVelX += FP_FromDouble(0.01);
                }
                else
                {
                    mVelX -= FP_FromDouble(0.01);
                }

                mPathLine->MoveOnLine(
                    &mXPos,
                    &mYPos,
                    mVelX);

                if (!mPathLine)
                {
                    mState = RockStates::eBouncing_4;
                    GetAnimation().SetLoop(true);
                }
            }
            else
            {
                const s16 x_exp = FP_GetExponent(mXPos);
                const s32 xSnapped = (x_exp & 0xFC00) + SnapToXGrid_AO(GetSpriteScale(), x_exp & 0x3FF);
                if (abs(xSnapped - x_exp) > 1)
                {
                    mPathLine = mPathLine->MoveOnLine(
                        &mXPos,
                        &mYPos,
                        mVelX);
                    if (!mPathLine)
                    {
                        mState = RockStates::eBouncing_4;
                        GetAnimation().SetLoop(true);
                    }
                }
                else
                {
                    mVelX = FP_FromInteger(0);
                    mCollectionRect.x = mXPos - (ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2));
                    mCollectionRect.w = mXPos + (ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2));

                    SetInteractive(true);

                    GetAnimation().SetLoop(false);
                    mCollectionRect.y = mYPos - ScaleToGridSize(GetSpriteScale());
                    mCollectionRect.h = mYPos;
                    mState = RockStates::eOnGround_3;
                    mShimmerTimer = sGnFrame;
                }
            }
            return;

        case RockStates::eOnGround_3:
            if (static_cast<s32>(sGnFrame) > mShimmerTimer)
            {
                New_TintShiny_Particle(
                    (GetSpriteScale() * FP_FromInteger(1)) + mXPos,
                    (GetSpriteScale() * FP_FromInteger(-7)) + mYPos,
                    FP_FromDouble(0.3),
                    Layer::eLayer_Foreground_36, mResMan, mMap);
                mShimmerTimer = (Math_NextRandom() % 16) + MakeTimer(60);
            }
            return;

        case RockStates::eBouncing_4:
        {
            InTheAir();
            const PSX_RECT bRect = VGetBoundingRect();
            const PSX_Point xy = {bRect.x, static_cast<s16>(bRect.y + 5)};
            const PSX_Point wh = {bRect.w, static_cast<s16>(bRect.h + 5)};
            CheckPlatformCollision(xy, wh, *gBaseGameObjects);

            if (mVelY > FP_FromInteger(30))
            {
                mState = RockStates::eFallingOutOfWorld_5;
            }
        }
            return;

        case RockStates::eFallingOutOfWorld_5:
            mVelY += FP_FromInteger(kThrowableGravity);
            mXPos += mVelX;
            mYPos += mVelY;
            if (!mMap.Is_Point_In_Current_Camera(
                    mCurrentLevel,
                    mCurrentPath,
                    mXPos,
                    mYPos,
                    0))
            {
                SetDead(true);
            }
            return;
        default:
            return;
    }
}

//TODO Identical to AE - merge
void Rock::VScreenChanged()
{
    if (mMap.PathChanged()
        || mMap.LevelChanged())
    {
        SetDead(true);
    }
}

bool Rock::VIsFalling()
{
    // Same as meat falling func - compiler seems to have made them both
    // use the same func, or should it go in the base ??
    return mState == RockStates::eFallingOutOfWorld_5;
}

bool Rock::VCanThrow()
{
    return mState == RockStates::eBouncing_4;
}

//TODO Identical to AE - merge
void Rock::VThrow(FP velX, FP velY)
{
    mVelX = velX;
    mVelY = velY;

    GetAnimation().SetRender(true);

    if (mBaseThrowableCount == 0)
    {
        mState = RockStates::eBouncing_4;
    }
    else
    {
        mState = RockStates::eFallingOutOfRockSack_1;
    }
}

Rock::StepResult Rock::StepInTheAir(ThrowBody& b, bool fallingOutOfRockSack, ThrowMap& map)
{
    StepResult result;
    b.mPrevX = b.mX;
    b.mPrevY = b.mY;

    if (b.mVelY > FP_FromInteger(30))
    {
        result.mDead = true;
    }

    b.mVelY += FP_FromInteger(kThrowableGravity);

    b.mX += b.mVelX;
    b.mY += b.mVelY;

    u16 skipped = 0;
    b.mX = CamX_VoidSkipper(b.mX, b.mVelX, 8, &skipped);
    b.mY = CamY_VoidSkipper(b.mY, b.mVelY, 8, &skipped);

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
                if (fallingOutOfRockSack || b.mVelY >= FP_FromInteger(5))
                {
                    if (!fallingOutOfRockSack || b.mVelY >= FP_FromInteger(1))
                    {
                        b.mY = hit.mY;
                        b.mVelY = (-b.mVelY / FP_FromInteger(2));
                        b.mVelX = (b.mVelX / FP_FromInteger(2));
                        result.mFloor = Floor::eBounced;
                    }
                    else
                    {
                        result.mFloor = Floor::eRolls;
                        if (b.mVelX >= FP_FromInteger(0) && b.mVelX < FP_FromInteger(1))
                        {
                            b.mVelX = FP_FromInteger(1);
                        }

                        if (b.mVelX < FP_FromInteger(0) && b.mVelX > FP_FromInteger(-1))
                        {
                            b.mVelX = FP_FromInteger(-1);
                        }
                    }
                }
                else
                {
                    result.mFloor = Floor::eFallsOut;
                }
            }
            break;

        case eLineTypes::eWallLeft_1:
        case eLineTypes::eBackgroundWallLeft_5:
            if (b.mVelX < FP_FromInteger(0))
            {
                BounceHorizontally(b, hit.mX, hit.mY);
                result.mWallBounced = true;
            }
            break;

        case eLineTypes::eWallRight_2:
        case eLineTypes::eBackgroundWallRight_6:
            if (b.mVelX > FP_FromInteger(0))
            {
                BounceHorizontally(b, hit.mX, hit.mY);
                result.mWallBounced = true;
            }
            break;

        default:
            break;
    }
    return result;
}

void Rock::InTheAir()
{
    ThrowBody b;
    b.mX = mXPos;
    b.mY = mYPos;
    b.mVelX = mVelX;
    b.mVelY = mVelY;
    GameThrowMap map(mPathLine, GetSpriteScale() == FP_FromInteger(1));
    const StepResult result = StepInTheAir(b, mState == RockStates::eFallingOutOfRockSack_1, map);
    mPreviousXPos = b.mPrevX;
    mPreviousYPos = b.mPrevY;
    mXPos = b.mX;
    mYPos = b.mY;
    mVelX = b.mVelX;
    mVelY = b.mVelY;

    if (result.mDead)
    {
        SetDead(true);
    }

    switch (result.mFloor)
    {
        case Floor::eBounced:
        {
            s32 vol = 20 * (4 - mBounceCount);
            if (vol < 40)
            {
                vol = 40;
            }
            SfxPlayMono(relive::SoundEffects::RockBounce, vol);
            EventBroadcast(Event::kEventNoise, this);
            EventBroadcast(Event::kEventSuspiciousNoise, this);
            mBounceCount++;
            break;
        }

        case Floor::eRolls:
            mState = RockStates::eRolling_2;
            break;

        case Floor::eFallsOut:
            mState = RockStates::eFallingOutOfWorld_5;
            break;

        case Floor::eNone:
            break;
    }

    if (result.mWallBounced)
    {
        s32 vol = 20 * (4 - mBounceCount);
        if (vol < 40)
        {
            vol = 40;
        }

        SfxPlayMono(relive::SoundEffects::RockBounce, vol);
        EventBroadcast(Event::kEventNoise, this);
        EventBroadcast(Event::kEventSuspiciousNoise, this);
    }
}

void Rock::BounceHorizontally(ThrowBody& b, FP hitX, FP hitY)
{
    b.mVelX = (-b.mVelX / FP_FromInteger(2));
    b.mX = hitX;
    b.mY = hitY;
}

//TODO Identical to AE - merge
bool Rock::OnCollision(BaseAnimatedWithPhysicsGameObject* pObj)
{
    if (!pObj->GetCanExplode())
    {
        return true;
    }

    const PSX_RECT bRect = pObj->VGetBoundingRect();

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

    pObj->VOnThrowableHit(this);

    SfxPlayMono(relive::SoundEffects::RockBounceOnMine, 80);
    return false;
}



void Rock::VTimeToExplodeRandom()
{
    // Empty ?
}

void Rock::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    RockSaveState data = {};
    data.mState = static_cast<s32>(mState);
    data.mBounceCount = mBounceCount;
    data.mPreviousXPos = mPreviousXPos;
    data.mPreviousYPos = mPreviousYPos;
    data.mShimmerTimer = mShimmerTimer;
    data.mBaseThrowableCount = mBaseThrowableCount;
    data.mBaseThrowableDead = mBaseThrowableDead;
    data.mPathLineType = mPathLine ? static_cast<s32>(mPathLine->mLineType) : -1;
    data.mPathLineIdx = mPathLine ? static_cast<s32>(mPathLine - gCollisions->mCollisionArray) : -1;
    pSaveBuffer.Write(data);
}

void Rock::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const RockSaveState& state = *pData.ReadTmpPtr<RockSaveState>();
    Rock* p = relive_new Rock(FP_FromInteger(0), FP_FromInteger(0), 0, resMan, map);
    if (!p)
    {
        return;
    }
    p->mState = static_cast<RockStates>(state.mState);
    p->mBounceCount = state.mBounceCount;
    p->mPreviousXPos = state.mPreviousXPos;
    p->mPreviousYPos = state.mPreviousYPos;
    p->mShimmerTimer = state.mShimmerTimer;
    p->mBaseThrowableCount = state.mBaseThrowableCount;
    p->mBaseThrowableDead = state.mBaseThrowableDead;
    p->mSavedPathLineType = state.mPathLineType;
    p->mSavedPathLineIdx = state.mPathLineIdx;
}

} // namespace AO
