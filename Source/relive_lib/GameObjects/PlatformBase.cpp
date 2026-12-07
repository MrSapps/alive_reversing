#include "stdafx.h"
#include "../SpriteDrawOffset.hpp"
#include "PlatformBase.hpp"
#include "../ObjectInit/FixedPositionInit.hpp"
#include "../MapWrapper.hpp"
#include "../Collisions.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../FixedPoint.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../GameType.hpp"
#include "FatalError.hpp"
#include "BaseMap.hpp"

DynamicArrayT<BaseGameObject>* PlatformBase::sPlatformsArray = nullptr;

void PlatformBase::MakeArray()
{
    FreeArray();
    sPlatformsArray = relive_new DynamicArrayT<BaseGameObject>(20); // For trap doors/dynamic platforms
}

void PlatformBase::FreeArray()
{
    relive_delete sPlatformsArray;
    sPlatformsArray = nullptr;
}

DynamicArrayT<BaseGameObject>& PlatformBase::Platforms()
{
    if (!sPlatformsArray)
    {
        ALIVE_FATAL("sPlatformsArray is null");
    }
    return *sPlatformsArray;
}

PlatformBase::PlatformBase(ResourceManager& resMan, BaseMap& map)
    : BaseAliveGameObject(0, resMan, map)
{
}

static bool sRestoring = false;

void PlatformBase::SetRestoring(bool restoring)
{
    sRestoring = restoring;
}

bool PlatformBase::IsRestoring()
{
    return sRestoring;
}

void PlatformBase::SyncLinesAfterRestore()
{
    for (s32 i = 0; i < Platforms().Size(); i++)
    {
        PlatformBase* pPlatform = static_cast<PlatformBase*>(Platforms().ItemAt(i));
        if (pPlatform && pPlatform->mPlatformBaseCount > 0 && pPlatform->mPlatformBaseCollisionLine)
        {
            pPlatform->SyncCollisionLinePosition();
        }
    }
}

void PlatformBase::VAdd(BaseAliveGameObject* /*pObj*/)
{
    if (!sRestoring)
    {
        mPlatformBaseCount++;
    }

    if (mPlatformBaseCollisionLine)
    {
        SyncCollisionLinePosition();
    }
}

void PlatformBase::VRemove(BaseAliveGameObject* /*pObj*/)
{
    if (!sRestoring)
    {
        mPlatformBaseCount--;
    }
}

void PlatformBase::AddDynamicCollision(AnimId animId, relive::Path_TLV* pTlv, const Guid& tlvId)
{
    mXPos = FP_FromInteger(pTlv->mTopLeftX);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);

    mPlatformBaseTlvInfo = tlvId;

    mVelX = FP_FromInteger(0);
    mVelY = FP_FromInteger(0);

    if (GetGameType() == GameType::eAo)
    {
        mYOffset = static_cast<s16>(SpriteDrawOffset::AoY(ReliveTypes::eTrapDoor));
    }

    mPlatformBaseCount = 0;

    Animation_Init(GetAnimRes(animId));

    if (GetSpriteScale() == FP_FromInteger(1))
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_25);
        SetScale(Scale::Fg);
    }
    else
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_Half_6);
        SetScale(Scale::Bg);
    }

    const PerFrameInfo* pFrameHeader = GetAnimation().Get_FrameHeader(0);
    // TODO: Check field_8_data.points[1].y
    // Where a platform is (x the middle, y the top and the first frame's bound dropped) is PlatformInit's: the editor's display of trap doors and lifts calls the same
    const FixedSpotRaw platformPosition = PlatformInit::Position({pTlv->mTopLeftX, pTlv->mTopLeftY, pTlv->mBottomRightX - pTlv->mTopLeftX, pTlv->mBottomRightY - pTlv->mTopLeftY}, GetSpriteScale() != FP_FromInteger(1), -pFrameHeader->mBoundMin.y);
    mYPos = FP_FromRaw(platformPosition.mYRaw) + (mYPos - FP_FromInteger(pTlv->mTopLeftY));
    mXPos = FP_FromRaw(platformPosition.mXRaw);

    mPlatformBaseCollisionLine = gCollisions->Add_Dynamic_Collision_Line(
        pTlv->mTopLeftX,
        pTlv->mTopLeftY,
        pTlv->mBottomRightX,
        pTlv->mTopLeftY,
        eLineTypes::eDynamicCollision_32);

    mPlatformBaseXOffset = FP_GetExponent(FP_FromInteger(pTlv->mTopLeftX) - mXPos);
    mPlatformBaseWidthOffset = FP_GetExponent(FP_FromInteger(pTlv->mBottomRightX) - mXPos);
    mPlatformBaseYOffset = FP_GetExponent(FP_FromInteger(pTlv->mTopLeftY) - mYPos);
    mPlatformBaseHeightOffset = FP_GetExponent(FP_FromInteger(pTlv->mTopLeftY) - mYPos);

    PlatformBase::Platforms().Push_Back(this);
}

PlatformBase::~PlatformBase()
{
    PlatformBase::Platforms().Remove_Item(this);

    if (mPlatformBaseCollisionLine)
    {
        if (mMap.mCurrentLevel == mCurrentLevel && mMap.mCurrentPath == mCurrentPath)
        {
            Rect_Clear(&mPlatformBaseCollisionLine->mRect);
        }
    }
}

void PlatformBase::SyncCollisionLinePosition()
{
    mPlatformBaseCollisionLine->mRect.x = FP_GetExponent(mXPos + FP_FromInteger(mPlatformBaseXOffset));
    mPlatformBaseCollisionLine->mRect.w = FP_GetExponent(mXPos + FP_FromInteger(mPlatformBaseWidthOffset));
    mPlatformBaseCollisionLine->mRect.y = FP_GetExponent(mYPos + FP_FromInteger(mPlatformBaseYOffset));
    mPlatformBaseCollisionLine->mRect.h = FP_GetExponent(mYPos + FP_FromInteger(mPlatformBaseHeightOffset));
}
