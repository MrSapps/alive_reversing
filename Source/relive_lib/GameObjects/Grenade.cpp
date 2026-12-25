#include "stdafx.h"
#include "Grenade.hpp"
#include "../Function.hpp"
#include "ThrowableArray.hpp"
#include "PlatformBase.hpp"
#include "Sfx.hpp"
#include "../ObjectIds.hpp"
#include "../Events.hpp"
#include "Gibs.hpp"
#include "AirExplosion.hpp"
#include "../Grid.hpp"
#include "../MapWrapper.hpp"
#include "../Collisions.hpp"
#include "../FixedPoint.hpp"
#include "../../AliveLibAE/QuikSave.hpp"
#include "../GameType.hpp"
#include "BaseMap.hpp"

Grenade::Grenade(FP xpos, FP ypos, s16 numGrenades, bool bBlowUpOnCollision, BaseGameObject* pOwner, ResourceManager& resMan, BaseMap& map)
    : BaseThrowable(resMan, map)
{
    mBaseThrowableDead = 0;

    Init(xpos, ypos);

    mBaseThrowableCount = numGrenades;
    mBlowUpOnCollision = bBlowUpOnCollision;

    if (bBlowUpOnCollision)
    {
        mState = GrenadeStates::eDoesNothing_8;
        mBaseThrowableDead = 1;
    }
    else if (numGrenades > 0)
    {
        mState = GrenadeStates::eFallingToBeCollected_0;
    }
    else
    {
        mState = GrenadeStates::eCountingDown_3;
        mExplodeCountdown = kExplodeCountdown;
    }

    mGrenadeOwner = pOwner;
}

void Grenade::Init(FP xpos, FP ypos)
{
    SetType(ReliveTypes::eGrenade);

    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Grenade));
    Animation_Init(GetAnimRes(AnimId::Grenade));

    SetInteractive(false);

    GetAnimation().SetRender(false);
    GetAnimation().SetSemiTrans(false);

    GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_0);

    mXPos = xpos;
    mYPos = ypos;

    mPreviousXPos = xpos;
    mPreviousYPos = ypos;

    mVelX = FP_FromInteger(0);
    mVelY = FP_FromInteger(0);
}

void Grenade::AddToPlatform()
{
    BaseAddToPlatform();
}

void Grenade::VTimeToExplodeRandom()
{
    mExplodeCountdown -= Math_NextRandom() % 16;
}

void Grenade::VThrow(FP velX, FP velY)
{
    GetAnimation().SetRender(true);

    mVelX = velX;
    mVelY = velY;

    if (!mBlowUpOnCollision)
    {
        if (mBaseThrowableCount == 0)
        {
            mState = GrenadeStates::eFalling_4;
        }
    }
    else
    {
        mState = GrenadeStates::eFallingBlowUpOnGround_9;
    }
}

void Grenade::VScreenChanged()
{
    if (mMap.LevelChanged() || mMap.PathChanged())
    {
        SetDead(true);
    }
    mExplosionId = Guid{};
}

void Grenade::VPostRestore()
{
    if (BaseAliveGameObjectCollisionLineType == -1)
    {
        BaseAliveGameObjectCollisionLine = nullptr;
    }
    else
    {
        // Where it was saved is kept: the line is only looked for
        FP restoreHitX = {};
        FP restoreHitY = {};
        gCollisions->Raycast(
            mXPos,
            mYPos - FP_FromInteger(10),
            mXPos,
            mYPos + FP_FromInteger(10),
            &BaseAliveGameObjectCollisionLine,
            &restoreHitX,
            &restoreHitY,
            CollisionMask(static_cast<eLineTypes>(BaseAliveGameObjectCollisionLineType)));
    }

    // Only holds the line type between a save and its restore (it is 0 in a running game)
    BaseAliveGameObjectCollisionLineType = 0;

    mGrenadeOwner = sObjectIds.Find_Impl(mGrenadeOwnerRestoreId);
    mGrenadeOwnerRestoreId = Guid{};
}

void Grenade::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    switch (mState)
    {
        case GrenadeStates::eFallingToBeCollected_0:
            if (!InTheAir(false))
            {
                mCollectionRect.x = mXPos - (ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2));
                mCollectionRect.y = mYPos - ScaleToGridSize(GetSpriteScale());
                mCollectionRect.w = mXPos + (ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2));
                mCollectionRect.h = mYPos;

	            SetInteractive(true);
                mState = GrenadeStates::eWaitToBeCollected_1;
            }
            break;

        case GrenadeStates::eWaitToBeCollected_1:
            // for some reason this is needed in AO to prevent the
            // grenade from moving to the left after a grenade machine dropped it
            if (GetGameType() == GameType::eAo)
            {
                if (mVelX < FP_FromInteger(0))
                {
                    mVelX = FP_FromInteger(0);
                }
            }

            if (FP_Abs(mVelX) >= FP_FromInteger(1))
            {
                if (mVelX <= FP_FromInteger(0))
                {
                    mVelX += FP_FromDouble(0.01);
                }
                else
                {
                    mVelX -= FP_FromDouble(0.01);
                }

                const auto oldLine = BaseAliveGameObjectCollisionLine;
                BaseAliveGameObjectCollisionLine = BaseAliveGameObjectCollisionLine->MoveOnLine(&mXPos, &mYPos, mVelX);
                if (BaseAliveGameObject_PlatformId != Guid{} && BaseAliveGameObjectCollisionLine != oldLine)
                {
                    VOnTrapDoorOpen();
                }

                if (!BaseAliveGameObjectCollisionLine)
                {
                    GetAnimation().SetLoop(true);
                    mState = GrenadeStates::eFallingToBeCollected_0;
                }
            }
            else if (abs(SnapToXGrid(GetSpriteScale(), FP_GetExponent(mXPos), GetGameType() == GameType::eAo) - FP_GetExponent(mXPos)) > 1)
            {
                const auto oldLine = BaseAliveGameObjectCollisionLine;
                BaseAliveGameObjectCollisionLine = BaseAliveGameObjectCollisionLine->MoveOnLine(&mXPos, &mYPos, mVelX);
                if (BaseAliveGameObject_PlatformId != Guid{} && BaseAliveGameObjectCollisionLine != oldLine)
                {
                    VOnTrapDoorOpen();
                }

                if (!BaseAliveGameObjectCollisionLine)
                {
                    GetAnimation().SetLoop(true);
                    mState = GrenadeStates::eFalling_4;
                }
            }
            else
            {
                mVelX = FP_FromInteger(0);

                mCollectionRect.x = mXPos - (ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2));
                mCollectionRect.y = mYPos - ScaleToGridSize(GetSpriteScale());
                mCollectionRect.w = mXPos + (ScaleToGridSize(GetSpriteScale()) / FP_FromInteger(2));
                mCollectionRect.h = mYPos;

                SetInteractive(true);
                mState = GrenadeStates::eDoesNothing_2;
            }
            break;

        case GrenadeStates::eDoesNothing_2:
            break;

        case GrenadeStates::eCountingDown_3:
            TimeToBlowUp();
            break;

        case GrenadeStates::eFalling_4:
            if (InTheAir(false))
            {
                if (!TimeToBlowUp())
                {
                    const PSX_RECT bRect = VGetBoundingRect();

                    const PSX_Point xy = {bRect.x, static_cast<s16>(bRect.y + 5)};
                    const PSX_Point wh = {bRect.w, static_cast<s16>(bRect.h + 5)};
                    mDoBounceOff = true;
                    CheckPlatformCollision(xy, wh, *gBaseGameObjects);
                }
            }
            else
            {
                mState = GrenadeStates::eHitGround_5;
            }
            break;

        case GrenadeStates::eHitGround_5:
        {
            mVelX = FP_FromRaw(mVelX.fpValue / 2);

            BaseAliveGameObjectCollisionLine = BaseAliveGameObjectCollisionLine->MoveOnLine(&mXPos, &mYPos, mVelX);
            if (!BaseAliveGameObjectCollisionLine)
            {
                GetAnimation().SetLoop(true);
                mState = GrenadeStates::eFalling_4;
            }

            TimeToBlowUp();
            break;
        }

        case GrenadeStates::eWaitForExplodeEnd_6:
        {
            auto pExplosion = sObjectIds.Find_Impl(mExplosionId);
            if (!pExplosion || pExplosion->GetDead())
            {
                mState = GrenadeStates::eExploded_7;
                mExplosionId = Guid{};
            }
            break;
        }

        case GrenadeStates::eExploded_7:
            SetDead(true);
            break;

        case GrenadeStates::eDoesNothing_8:
            break;

        case GrenadeStates::eFallingBlowUpOnGround_9:
        {
            InTheAir(true);

            const PSX_RECT bRect = VGetBoundingRect();

            const PSX_Point xy = {bRect.x, static_cast<s16>(bRect.y + 5)};
            const PSX_Point wh = {bRect.w, static_cast<s16>(bRect.h + 5)};
            mDoBounceOff = false;
            CheckPlatformCollision(xy, wh, *gBaseGameObjects);

            if (mExplodeNow)
            {
                BlowUp(true);
            }
        }
        break;

        default:
            return;
    }
}

Grenade::StepResult Grenade::StepInTheAir(ThrowBody& b, bool ao, bool blowUpOnFloorTouch, ThrowMap& map)
{
    StepResult result;
    b.mPrevX = b.mX;
    b.mPrevY = b.mY;

    b.mVelY += FP_FromInteger(kThrowableGravity);

    b.mX += b.mVelX;
    b.mY += b.mVelY;

    if (ao)
    {
        u16 skipped = 0;
        b.mX = CamX_VoidSkipper(b.mX, b.mVelX, 8, &skipped);
        b.mY = CamY_VoidSkipper(b.mY, b.mVelY, 8, &skipped);
    }

    // Kill the nade if it hits a death drop
    if (map.IsDeadly(b.mX, b.mY))
    {
        result.mDied = true;
        return result;
    }

    const ThrowRayHit floor = map.Cast(b.mPrevX, b.mPrevY, b.mX, b.mY, ThrowRayKind::eFloor);
    if (floor.mHit)
    {
        if (b.mVelY <= FP_FromInteger(0))
        {
            // In AO you can throw grenades through ceilings/floors from below
            if (!ao)
            {
                b.mX = floor.mX;
                b.mY = floor.mY;
                b.mVelY = (-b.mVelY / FP_FromInteger(2));
                result.mBouncedUp = true;
            }
        }
        else
        {
            if (b.mVelY < FP_FromInteger(1))
            {
                result.mRests = true;
                return result;
            }

            b.mX = floor.mX;
            b.mY = floor.mY;
            b.mVelY = (-b.mVelY / FP_FromInteger(2));
            b.mVelX = (b.mVelX / FP_FromInteger(2));

            if (blowUpOnFloorTouch)
            {
                result.mExplodeNow = true;
                return result;
            }

            result.mBouncedOffFloor = true;
        }
    }

    const ThrowRayHit wall = map.Cast(b.mPrevX, b.mPrevY, b.mX, b.mY, ThrowRayKind::eWalls);
    if (wall.mHit)
    {
        switch (wall.mType)
        {
            case eLineTypes::eWallLeft_1:
            case eLineTypes::eBackgroundWallLeft_5:
                if (b.mVelX < FP_FromInteger(0))
                {
                    b.mY = wall.mY;
                    b.mX = wall.mX;
                    b.mVelX = (-b.mVelX / FP_FromInteger(2));
                    result.mBouncedOffWall = true;
                }
                break;

            case eLineTypes::eWallRight_2:
            case eLineTypes::eBackgroundWallRight_6:
                if (b.mVelX > FP_FromInteger(0))
                {
                    b.mX = wall.mX;
                    b.mY = wall.mY;
                    b.mVelX = (-b.mVelX / FP_FromInteger(2));
                    result.mBouncedOffWall = true;
                }
                break;

            default:
                break;
        }
    }

    return result;
}

void Grenade::BounceOff(ThrowBody& b, const ThrowBox& box)
{
    if (b.mPrevX < FP_FromInteger(box.mX1 + 12) || b.mPrevX > FP_FromInteger(box.mX2 - 12))
    {
        b.mX = b.mPrevX;
        b.mVelX = (-b.mVelX / FP_FromInteger(2));
    }
    else
    {
        b.mY = b.mPrevY;
        b.mVelY = (-b.mVelY / FP_FromInteger(2));
    }
}

// Whether the grenade is still in the air (false: it has come to rest on a floor)
bool Grenade::InTheAir(bool blowUpOnFloorTouch)
{
    ThrowBody b;
    b.mX = mXPos;
    b.mY = mYPos;
    b.mVelX = mVelX;
    b.mVelY = mVelY;

    class GrenadeMap final : public GameThrowMap
    {
    public:
        GrenadeMap(Grenade& grenade, bool foreground)
            : GameThrowMap(grenade.BaseAliveGameObjectCollisionLine, foreground)
            , mGrenade(grenade)
        { }

        bool IsDeadly(FP x, FP y) override
        {
            mGrenade.BaseAliveGameObjectPathTLV = mGrenade.mMap.TLV_Get_At(TlvIterator::Invalid(), x, y, x, y);
            while (mGrenade.BaseAliveGameObjectPathTLV.GetTlv())
            {
                if (mGrenade.BaseAliveGameObjectPathTLV.GetTlv()->mTlvType == ReliveTypes::eDeathDrop)
                {
                    return true;
                }

                mGrenade.BaseAliveGameObjectPathTLV = mGrenade.mMap.TLV_Get_At(mGrenade.BaseAliveGameObjectPathTLV, x, y, x, y);
            }
            return false;
        }

    private:
        Grenade& mGrenade;
    };
    GrenadeMap map(*this, PerGameScale() == Scale::Fg);

    const StepResult result = StepInTheAir(b, GetGameType() == GameType::eAo, blowUpOnFloorTouch, map);
    mPreviousXPos = b.mPrevX;
    mPreviousYPos = b.mPrevY;
    mXPos = b.mX;
    mYPos = b.mY;
    mVelX = b.mVelX;
    mVelY = b.mVelY;

    if (result.mDied)
    {
        SetDead(true);
        return true;
    }

    if (result.mRests)
    {
        if (BaseAliveGameObject_PlatformId == Guid{})
        {
            AddToPlatform();
        }
        return false;
    }

    if (result.mBouncedUp)
    {
        s16 vol = 75 - 20 * mBounceCount;
        if (vol < 40)
        {
            vol = 40;
        }
        SfxPlayMono(relive::SoundEffects::GrenadeBounce, vol);
        EventBroadcast(Event::kEventNoise, this);
        EventBroadcast(Event::kEventSuspiciousNoise, this);
        EventBroadcast(Event::kEventSpeaking, this);
    }

    if (result.mExplodeNow)
    {
        mExplodeNow = true;
        return true;
    }

    if (result.mBouncedOffFloor && mBounceCount <= 4)
    {
        s16 vol = 75 - 20 * mBounceCount;
        if (vol < 40)
        {
            vol = 40;
        }

        SfxPlayMono(relive::SoundEffects::GrenadeBounce, vol);
        mBounceCount++;

        EventBroadcast(Event::kEventNoise, this);
        EventBroadcast(Event::kEventSuspiciousNoise, this);
        EventBroadcast(Event::kEventSpeaking, this);
    }

    if (result.mBouncedOffWall)
    {
        s16 vol = 75 - 20 * mBounceCount;
        if (vol < 40)
        {
            vol = 40;
        }
        SfxPlayMono(relive::SoundEffects::GrenadeBounce, vol);
        EventBroadcast(Event::kEventNoise, this);
        EventBroadcast(Event::kEventSuspiciousNoise, this);
        EventBroadcast(Event::kEventSpeaking, this);
    }

    return true;
}

bool Grenade::OnCollision_BounceOff(BaseGameObject* pHit)
{
    if (!pHit->GetCanExplode())
    {
        return true;
    }

    auto pHit2 = static_cast<BaseAliveGameObject*>(pHit);
    if (pHit2->GetSpriteScale() != GetSpriteScale())
    {
        return true;
    }

    const PSX_RECT bRect = pHit2->VGetBoundingRect();

    ThrowBody b;
    b.mX = mXPos;
    b.mY = mYPos;
    b.mPrevX = mPreviousXPos;
    b.mPrevY = mPreviousYPos;
    b.mVelX = mVelX;
    b.mVelY = mVelY;
    BounceOff(b, {bRect.x, bRect.y, bRect.w, bRect.h});
    mXPos = b.mX;
    mYPos = b.mY;
    mVelX = b.mVelX;
    mVelY = b.mVelY;

    pHit2->VOnThrowableHit(this);

    SfxPlayMono(relive::SoundEffects::RockBounceOnMine, 0);
    return false;
}

bool Grenade::TimeToBlowUp()
{
    mExplodeCountdown--;
    const s16 timer = mExplodeCountdown;
    if (!(timer % 16))
    {
        SfxPlayMono(relive::SoundEffects::GreenTick, 0);
    }

    if (timer == 0)
    {
        BlowUp(false);
        return true;
    }

    return false;
}

// Who threw it, where that is a creature of the game and still there (a flying Slig): who is hurt by the blast is hurt by that one
// (BaseAliveGameObject::HurtGuard). One the player threw stays the blast's own. The owner is a plain pointer: it is used only if it is still a live object
const BaseGameObject* Grenade::Thrower() const
{
    for (s32 i = 0; mGrenadeOwner && mGrenadeOwner != sControlledCharacter && i < gBaseAliveGameObjects->Size(); i++)
    {
        if (gBaseAliveGameObjects->ItemAt(i) == mGrenadeOwner)
        {
            return mGrenadeOwner;
        }
    }
    return nullptr;
}

void Grenade::BlowUp(bool bSmallExplosion)
{
    auto pExplosion = relive_new AirExplosion(
        mXPos,
        mYPos - (GetSpriteScale() * FP_FromInteger(5)),
        GetSpriteScale(),
        bSmallExplosion,
        mResMan, mMap, Thrower());
    if (pExplosion)
    {
        mExplosionId = pExplosion->mBaseGameObjectId;
        GetAnimation().SetRender(false);
        mState = GrenadeStates::eWaitForExplodeEnd_6;
    }

    relive_new Gibs(GibType::eMetal, mXPos, mYPos, FP_FromInteger(0), FP_FromInteger(5), GetSpriteScale(), bSmallExplosion, mResMan, mMap);
}

bool Grenade::VCanThrow()
{
    return false;
}

bool Grenade::VIsFalling()
{
    return false;
}

void Grenade::VOnTrapDoorOpen()
{
    auto pPlatform = static_cast<PlatformBase*>(sObjectIds.Find_Impl(BaseAliveGameObject_PlatformId));
    if (pPlatform)
    {
        pPlatform->VRemove(this);
        BaseAliveGameObject_PlatformId = Guid{};

        if (mState == GrenadeStates::eWaitToBeCollected_1 || mState == GrenadeStates::eDoesNothing_2)
        {
            mState = GrenadeStates::eFallingToBeCollected_0;
        }
        else if (mState != GrenadeStates::eWaitForExplodeEnd_6)
        {
            mState = GrenadeStates::eFalling_4;
        }
    }
}

Grenade::~Grenade()
{
    if (!gInfiniteThrowables && !mBaseThrowableDead)
    {
        if (gThrowableArray)
        {
            gThrowableArray->Remove(mBaseThrowableCount >= 1 ? mBaseThrowableCount : 1);
        }
    }
}

bool Grenade::OnCollision_InstantExplode(BaseGameObject* pHit)
{
    if (pHit == mGrenadeOwner)
    {
        // Don't do anything if hit the person who threw it
        return true;
    }

    if (pHit->GetCanExplode() && static_cast<BaseAliveGameObject*>(pHit)->GetSpriteScale() == GetSpriteScale())
    {
        mExplodeNow = true;
        return false;
    }

    return true;
}

void Grenade::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<GrenadeSaveState>();
    auto pGrenade = relive_new Grenade(pState->mXPos, pState->mYPos, pState->mThrowableCount, 0, nullptr, resMan, map);

    pGrenade->mBaseGameObjectTlvInfo = pState->mTlvInfo;

    pGrenade->mXPos = pState->mXPos;
    pGrenade->mYPos = pState->mYPos;

    pGrenade->mCollectionRect.x = pGrenade->mXPos - (ScaleToGridSize(pGrenade->GetSpriteScale()) / FP_FromInteger(2));
    pGrenade->mCollectionRect.w = pGrenade->mXPos + (ScaleToGridSize(pGrenade->GetSpriteScale()) / FP_FromInteger(2));
    pGrenade->mCollectionRect.h = pGrenade->mYPos;
    pGrenade->mCollectionRect.y = pGrenade->mYPos - ScaleToGridSize(pGrenade->GetSpriteScale());

    pGrenade->mVelX = pState->mVelX;
    pGrenade->mVelY = pState->mVelY;
    pGrenade->mCurrentPath = pState->mCurrentPath;
    pGrenade->mCurrentLevel = pState->mCurrentLevel;
    pGrenade->SetSpriteScale(pState->mSpriteScale);

    pGrenade->GetAnimation().SetLoop(pState->mLoop);
    pGrenade->GetAnimation().SetRender(pState->mRender);

    pGrenade->SetDrawable(pState->mDrawable);
    pGrenade->SetInteractive(pState->mInteractive);

    pGrenade->BaseAliveGameObjectCollisionLineType = pState->mCollisionLineType;
    pGrenade->mBaseThrowableCount = pState->mThrowableCount;
    pGrenade->mState = pState->mState;
    pGrenade->mBounceCount = pState->mBounceCount;
    pGrenade->mPreviousXPos = pState->mPreviousXPos;
    pGrenade->mPreviousYPos = pState->mPreviousYPos;

    pGrenade->mExplodeNow = pState->mExplodeNow;
    pGrenade->mBlowUpOnCollision = pState->mBlowUpOnCollision;

    pGrenade->mExplodeCountdown = pState->mExplodeCountdown;
    pGrenade->mBaseThrowableDead = pState->mBaseThrowableDead;
    pGrenade->mExplosionId = pState->mExplosionId;
    pGrenade->mGrenadeOwnerRestoreId = pState->mGrenadeOwnerId;
}

void Grenade::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    GrenadeSaveState data = {};

    data.mType = ReliveTypes::eGrenade;

    data.mTlvInfo = mBaseGameObjectTlvInfo;

    data.mXPos = mXPos;
    data.mYPos = mYPos;
    data.mVelX = mVelX;
    data.mVelY = mVelY;

    data.mCurrentPath = mCurrentPath;
    data.mCurrentLevel = mCurrentLevel;
    data.mSpriteScale = GetSpriteScale();

    data.mLoop = GetAnimation().GetLoop();
    data.mDrawable = GetDrawable();
    data.mRender = GetAnimation().GetRender();
    data.mInteractive = GetInteractive();

    if (BaseAliveGameObjectCollisionLine)
    {
        data.mCollisionLineType = BaseAliveGameObjectCollisionLine->mLineType;
    }
    else
    {
        data.mCollisionLineType = eLineTypes::eNone_m1;
    }

    data.mPlatformId = BaseAliveGameObject_PlatformId;
    data.mThrowableCount = mBaseThrowableCount;
    data.mState = mState;
    data.mBounceCount = mBounceCount;
    data.mPreviousXPos = mPreviousXPos;
    data.mPreviousYPos = mPreviousYPos;

    data.mExplodeNow = mExplodeNow;
    data.mBlowUpOnCollision = mBlowUpOnCollision;

    data.mExplodeCountdown = mExplodeCountdown;
    data.mBaseThrowableDead = mBaseThrowableDead;
    data.mExplosionId = mExplosionId;
    data.mGrenadeOwnerId = mGrenadeOwner ? mGrenadeOwner->mBaseGameObjectId : Guid{};

    pSaveBuffer.Write(data);
}