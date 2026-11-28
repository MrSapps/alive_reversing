#include "stdafx.h"
#include "BaseAnimatedWithPhysicsGameObject.hpp"
#include "MapWrapper.hpp"
#include "Shadow.hpp"
#include "ScreenManager.hpp"
#include "Sfx.hpp"
#include "Particle.hpp"
#include "../Grid.hpp"
#include "GameType.hpp"
#include "ShadowZone.hpp"
#include "../AliveLibAE/Math.hpp"
#include "FixedPoint.hpp"
#include "BaseMap.hpp"
#include "BinaryPath.hpp"
#include "../Collisions.hpp"

DynamicArrayT<BaseGameObject>* gObjListDrawables;

AnimatedObjectSaveState BaseAnimatedWithPhysicsGameObject::GetAnimatedState()
{
    AnimatedObjectSaveState state = {};
    state.mAnim = mAnim.GetSaveState();
    state.mXPos = mXPos;
    state.mYPos = mYPos;
    state.mCurrentPath = mCurrentPath;
    state.mCurrentLevel = static_cast<s16>(mCurrentLevel);
    state.mVelX = mVelX;
    state.mVelY = mVelY;
    state.mRed = mRGB.r;
    state.mGreen = mRGB.g;
    state.mBlue = mRGB.b;
    state.mYOffset = mYOffset;
    state.mXOffset = mXOffset;
    state.mScale = static_cast<s16>(mScale);
    state.mSpriteScale = mSpriteScale;
    state.mApplyShadowZoneColour = mApplyShadowZoneColour;
    state.mDoPurpleLightEffect = mDoPurpleLightEffect;
    return state;
}

void BaseAnimatedWithPhysicsGameObject::SetAnimatedState(const AnimatedObjectSaveState& state)
{
    mXPos = state.mXPos;
    mYPos = state.mYPos;
    mCurrentPath = state.mCurrentPath;
    mCurrentLevel = static_cast<EReliveLevelIds>(state.mCurrentLevel);
    mVelX = state.mVelX;
    mVelY = state.mVelY;
    mRGB.r = state.mRed;
    mRGB.g = state.mGreen;
    mRGB.b = state.mBlue;
    mYOffset = state.mYOffset;
    mXOffset = state.mXOffset;
    mApplyShadowZoneColour = state.mApplyShadowZoneColour;
    mDoPurpleLightEffect = state.mDoPurpleLightEffect;
    mScale = static_cast<Scale>(state.mScale);
    mSpriteScale = state.mSpriteScale;
    // It may have gone on to another animation than the one the object starts with
    if (state.mAnim.mValid && static_cast<s32>(mAnim.mAnimRes.mId) != state.mAnim.mAnimId)
    {
        const AnimId id = static_cast<AnimId>(state.mAnim.mAnimId);
        bool loaded = false;
        for (AnimResource& res : mLoadedAnims)
        {
            if (res.mId == id)
            {
                mAnim.Set_Animation_Data(res);
                loaded = true;
                break;
            }
        }
        if (!loaded)
        {
            mLoadedAnims.push_back(mResMan.LoadAnimation(id));
            mAnim.Set_Animation_Data(mLoadedAnims.back());
        }
    }
    mAnim.RestoreSaveState(state.mAnim);
}

void BaseAnimatedWithPhysicsGameObject::CreateShadow()
{
    mShadow = relive_new Shadow(mResMan, mMap, this);
}

void BaseAnimatedWithPhysicsGameObject::MakeArray()
{
    gObjListDrawables = relive_new DynamicArrayT<BaseGameObject>(80);
}

void BaseAnimatedWithPhysicsGameObject::FreeArray()
{
    relive_delete gObjListDrawables;
    gObjListDrawables = nullptr;
}

BaseAnimatedWithPhysicsGameObject::BaseAnimatedWithPhysicsGameObject(s16 resourceArraySize, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, resourceArraySize, resMan, map)
{
    mDoPurpleLightEffect = false;
    mApplyShadowZoneColour = true;

    mCurrentPath = mMap.mCurrentPath;
    mCurrentLevel = mMap.mCurrentLevel;
	
    mVelX = FP_FromInteger(0);
    mVelY = FP_FromInteger(0);

    mXPos = FP_FromInteger(0);
    mYPos = FP_FromInteger(0);

    // TODO: This can be removed if everything uses the tint table or passes down the RGB
    if (GetGameType() == GameType::eAe)
    {
        mRGB.SetRGB(127, 127, 127);
    }
    else
    {
        mRGB.SetRGB(105, 105, 105);
    }
    
    SetInteractive(false);
    SetCanExplode(false);

    SetDrawable(true);
    SetIsBaseAnimatedWithPhysicsObj(true);

    SetSpriteScale(FP_FromInteger(1));

    SetScale(Scale::Fg);

    mXOffset = 0;

    // TODO: factor this out, not yet known why AO needs an offset of 5
    if (GetGameType() == GameType::eAe)
    {
        mYOffset = 0;
    }
    else
    {
        mYOffset = 5;
    }
    
    mShadow = nullptr;
}

BaseAnimatedWithPhysicsGameObject::~BaseAnimatedWithPhysicsGameObject()
{
    if (GetDrawable())
    {
        gObjListDrawables->Remove_Item(this);
        GetAnimation().VCleanUp();
    }

    delete GetShadow();
}

void BaseAnimatedWithPhysicsGameObject::VRender(OrderingTable& ot)
{
    if (GetAnimation().GetRender())
    {
        // Only render if in the active level, path and camera
        if (mMap.mCurrentPath == mCurrentPath
            && mMap.mCurrentLevel == mCurrentLevel
            && Is_In_Current_Camera() == CameraPos::eCamCurrent_0)
        {
            GetAnimation().SetSpriteScale(GetSpriteScale());

            s16 r = mRGB.r;
            s16 g = mRGB.g;
            s16 b = mRGB.b;

            const PSX_RECT boundingRect = VGetBoundingRect();

            if (mApplyShadowZoneColour)
            {
                ShadowZone::ShadowZones_Calculate_Colour(
                    FP_GetExponent(mXPos),         // Left side
                    (boundingRect.y + boundingRect.h) / 2, // Middle of Height
                    GetScale(),
                    &r,
                    &g,
                    &b);
            }

            GetAnimation().SetRGB(r, g, b);

            GetAnimation().VRender(
                FP_GetExponent((FP_FromInteger(mXOffset) + mXPos - gScreenManager->CamXPos())),
                FP_GetExponent((FP_FromInteger(mYOffset) + mYPos - gScreenManager->CamYPos())),
                ot,
                0,
                0);

            PSX_RECT frameRect = {};
            GetAnimation().Get_Frame_Rect(&frameRect);

            if (GetShadow())
            {
                GetShadow()->Calculate_Position(
                    mXPos,
                    mYPos,
                    &frameRect,
                    GetSpriteScale(),
                    GetScale(),
                    GetAnimation().GetRenderLayer());
                GetShadow()->Render(ot);
            }
        }
    }
}

void BaseAnimatedWithPhysicsGameObject::Animation_Init(const AnimResource& res)
{
    GetAnimation().Init(res, this);

    if (GetSpriteScale() == FP_FromInteger(1))
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_27);
    }
    else
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_8);
        SetScale(Scale::Bg);
    }

    gObjListDrawables->Push_Back(this);
    GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_0);
    GetAnimation().SetBlending(false);
    GetAnimation().SetSemiTrans(true);
}

CameraPos BaseAnimatedWithPhysicsGameObject::Is_In_Current_Camera()
{
    const PSX_RECT rect = VGetBoundingRect();
    return mMap.Rect_Location_Relative_To_Active_Camera(&rect);
}

void BaseAnimatedWithPhysicsGameObject::DeathSmokeEffect(bool bPlaySound)
{
    // note: mudokons used % 4
    if (!(sGnFrame % 5))
    {
        New_Smoke_Particles(
            mXPos + (FP_FromInteger(Math_RandomRange(-24, 24)) * GetSpriteScale()),
            mYPos - FP_FromInteger(6),
            GetSpriteScale() / FP_FromInteger(2),
            2,
            RGB16{128, 128, 128},
            mResMan, mMap);

        if (bPlaySound)
        {
            SFX_Play_Pitch(relive::SoundEffects::Vaporize, 25, FP_GetExponent(FP_FromInteger(2200) * GetSpriteScale()));
        }
    }
}

bool BaseAnimatedWithPhysicsGameObject::VIsObjNearby(FP radius, BaseAnimatedWithPhysicsGameObject* pOtherObj)
{
    FP distance = FP_Abs(pOtherObj->mXPos - mXPos);
    // TODO: Factor out
    if (GetGameType() == GameType::eAo)
    {
        if (distance > FP_FromInteger(400))
        {
            distance += ScaleToGridSize(GetSpriteScale()) - FP_FromInteger(656);
        }
    }
    return distance <= radius;
}

bool BaseAnimatedWithPhysicsGameObject::VIsObj_GettingNear_On_X(BaseAnimatedWithPhysicsGameObject* pOther)
{
    if (pOther->mXPos < mXPos && pOther->mVelX > mVelX)
    {
        // Its before our xpos but its velocity is moving towards our xpos!
        return true;
    }

    if (pOther->mXPos > mXPos && pOther->mVelX < mVelX)
    {
        // Its after our xpos but its velocity is moving towards our xpos!
        return true;
    }

    // Not heading our way
    return false;
}

// Muds use this to face "away" from Abe when stood on the same grid block. Also used to follow Abe in the correct direction etc.
bool BaseAnimatedWithPhysicsGameObject::VIsFacingMe(BaseAnimatedWithPhysicsGameObject* pOther)
{
    if (pOther->mXPos == mXPos
        && pOther->GetAnimation().GetFlipX() != GetAnimation().GetFlipX())
    {
        // They are in the same spot as us, so they can only be facing us if they are NOT facing the same way.
        // This seems strange but its what causes muds to keep changing direction if you turn while you are stood in the same grid as them.
        return true;
    }
    else if (pOther->mXPos > mXPos && !GetAnimation().GetFlipX())
    {
        // They are to the right of us and facing left
        return true;
    }
    else if (pOther->mXPos < mXPos && GetAnimation().GetFlipX())
    {
        // They are to the left of using and facing right
        return true;
    }

    return false;
}

// This is how Scrabs, Fleeches (and probably other stuff) know you are on the same "floor"
bool BaseAnimatedWithPhysicsGameObject::VOnSameYLevel(BaseAnimatedWithPhysicsGameObject* pOther)
{
    // Get bounding rects
    const PSX_RECT ourRect = VGetBoundingRect();
    const PSX_RECT theirRect = pOther->VGetBoundingRect();

    // Get mid Y of each
    const s32 theirMidY = (theirRect.h + theirRect.y) / 2;
    const s32 ourMidY = (ourRect.h + ourRect.y) / 2;

    if (theirMidY <= ourRect.h && theirMidY >= ourRect.y)
    {
        return true;
    }

    if (ourMidY <= theirRect.h && ourMidY >= theirRect.y)
    {
        return true;
    }

    return false;
}

void BaseAnimatedWithPhysicsGameObject::VStackOnObjectsOfType(ReliveTypes typeToFind)
{
    static const s16 offsets[6] = {
        0, 3, -3, 6, -6, 2};

    s32 array_idx = 0;
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj)
        {
            break;
        }

        if (pObj->Type() == typeToFind && pObj != this)
        {
            array_idx++;
            if (array_idx >= ALIVE_COUNTOF(offsets))
            {
                array_idx = 0;
            }
        }
    }

	// NOTE: AO ignored scale here
	if (GetGameType() == GameType::eAe)
	{
    	mXOffset = FP_GetExponent(FP_FromInteger(offsets[array_idx]) * GetSpriteScale());
	}
	else
	{
        mXOffset = offsets[array_idx];
	}
}

void BaseAnimatedWithPhysicsGameObject::VOnAbeInteraction()
{
    // Empty
}

void BaseAnimatedWithPhysicsGameObject::VOnThrowableHit(BaseGameObject* /*pFrom*/)
{
    // Empty
}

PSX_RECT BaseAnimatedWithPhysicsGameObject::VGetBoundingRect()
{
    const PerFrameInfo* pAnimFrameHeader = GetAnimation().Get_FrameHeader(-1);

    PSX_RECT rect = {};

    // TODO: don't narrow the types
    rect.x = static_cast<s16>(pAnimFrameHeader->mBoundMin.x);
    rect.y = static_cast<s16>(pAnimFrameHeader->mBoundMin.y);
    rect.w = static_cast<s16>(pAnimFrameHeader->mBoundMax.x);
    rect.h = static_cast<s16>(pAnimFrameHeader->mBoundMax.y);

    if (GetAnimation().GetFlipX())
    {
        std::swap(rect.x, rect.w);
        rect.x = -rect.x;
        rect.w = -rect.w;
    }

    if (GetAnimation().GetFlipY())
    {
        std::swap(rect.y, rect.h);
        rect.y = -rect.y;
        rect.h = -rect.h;
    }

    rect.x = FP_GetExponent((FP_FromInteger(rect.x) * GetSpriteScale()));
    rect.y = FP_GetExponent((FP_FromInteger(rect.y) * GetSpriteScale()));
    rect.w = FP_GetExponent((FP_FromInteger(rect.w) * GetSpriteScale()));
    rect.h = FP_GetExponent((FP_FromInteger(rect.h) * GetSpriteScale()));

    const s16 xpos = FP_GetExponent(mXPos);
    const s16 ypos = FP_GetExponent(mYPos);

    rect.x += xpos;
    rect.y += ypos;
    rect.w += xpos;
    rect.h += ypos;

    return rect;
}

void BaseAnimatedWithPhysicsGameObject::SetTint(const TintEntry* pTintArray, size_t count, EReliveLevelIds level_id)
{
    const TintEntry* pEntry = pTintArray;
    const TintEntry* pEnd = pTintArray + count;
    while (pEntry->field_0_level != level_id && pEntry->field_0_level != EReliveLevelIds::eNone)
    {
        if (pEntry + 1 == pEnd)
        {
            break;
        }
        pEntry++;
    }

    mRGB.SetRGB(pEntry->field_1_r, pEntry->field_2_g, pEntry->field_3_b);
}

void BaseAnimatedWithPhysicsGameObject::SetTintTerminated(const TintEntry* pTintArray, EReliveLevelIds level_id)
{
    while (pTintArray->field_0_level != level_id && pTintArray->field_0_level != EReliveLevelIds::eNone)
    {
        pTintArray++;
    }

    mRGB.SetRGB(pTintArray->field_1_r, pTintArray->field_2_g, pTintArray->field_3_b);
}

// AO only
BaseAnimatedWithPhysicsGameObject::BetweenCamPos BaseAnimatedWithPhysicsGameObject::BetweenCameras_418500()
{
    // TODO: Try to understand how the hell these calcs are supposed to work
    const s32 xPosMinusHalfCameraSpace = FP_GetExponent(mXPos - FP_FromInteger(512 / 2));
    if (xPosMinusHalfCameraSpace / 512 % 2)
    {
        return BetweenCamPos::Left_1;
    }
    // TODO :This seems wrong, won't it always be false ??
    else if (FP_FromInteger(xPosMinusHalfCameraSpace % 512) > FP_FromInteger(640))
    {
        return BetweenCamPos::Right_2;
    }
    else
    {
        return BetweenCamPos::None_0;
    }
}

bool BaseAnimatedWithPhysicsGameObject::SpawnAtPlacedPosition(const relive::Path_TLV& tlv, const CollisionMask& mask, PathLine** ppLine)
{
    mXPos = FP_FromInteger(tlv.MidPointX());
    mYPos = FP_FromInteger(tlv.mBottomRightY);

    // The line the placement found is at the whole number y it put the rectangle's bottom at, give or take the rounding to it (half a pixel). No further: with no
    // floor there the rectangle is where the thing falls from, and a line a pixel away is not the one it stands on.
    FP hitX = {};
    FP hitY = {};
    const FP reach = FP_FromDouble(0.75);
    if (!gCollisions->Raycast(mXPos, mYPos - reach, mXPos, mYPos + reach, ppLine, &hitX, &hitY, mask))
    {
        return false;
    }

    FP lineX = {};
    FP lineY = {};
    PathLine* pOnLine = nullptr;
    if (gCollisions->Raycast(mXPos, hitY - FP_FromInteger(1), mXPos, hitY + FP_FromInteger(1), &pOnLine, &lineX, &lineY, mask))
    {
        mYPos = lineY;
    }
    return true;
}
