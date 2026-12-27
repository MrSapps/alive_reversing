#include "stdafx.h"
#include "Map.hpp"
#include "../relive_lib/BinaryPath.hpp"
#include <assert.h>
#include "Path.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Factory.hpp"
#include "MapWrapper.hpp"

Path::Path(Map& map, relive::Factory& factory) : BasePath(map, factory)
{
    mPathData = nullptr;
    mBinaryPath = nullptr;
    mMap.mCamsOnY = 0;
    mMap.mCamsOnX = 0;
    mCameraId = 0;
    mPathId = 0;
    mLevelId = EReliveLevelIds::eMenu;
}

void Path::Free()
{
    mPathData = nullptr;
    BasePath::Free();
}

void Path::Init(const relive::PathData* pPathData, EReliveLevelIds level, s16 path, s16 cameraId, BinaryPath* ppPathRes)
{
    mBinaryPath = ppPathRes;

    mCameraId = cameraId;
    mLevelId = level;
    mPathId = path;

    mPathData = pPathData;
    mMap.mCamsOnX = (mPathData->mTop - mPathData->mLeft) / mPathData->mGridWidth;
    mMap.mCamsOnY = (mPathData->mBottom - mPathData->mRight) / mPathData->mGridHeight;
}

TlvIterator Path::VTLV_Get_At_Of_Type(s16 xpos, s16 ypos, s16 width, s16 height, ReliveTypes objectType)
{
    // TODO: Can be refactored to use min/max
    s16 right = 0;
    s16 left = 0;

    if (xpos >= width)
    {
        right = width;
        left = xpos;
    }
    else
    {
        right = xpos;
        left = width;
    }

    s16 top = 0;
    s16 bottom = 0;

    if (ypos >= height)
    {
        top = height;
        bottom = ypos;
    }
    else
    {
        top = ypos;
        bottom = height;
    }

    const s32 grid_cell_y = (top + bottom) / (2 * mPathData->mGridHeight);
    const s32 grid_cell_x = (right + left) / (2 * mPathData->mGridWidth);

    // Get the offset to where the TLV list starts for this camera cell
    BinaryPath* pBinPath = mMap.GetPathResourceBlockPtr(mMap.mCurrentPath);
    TlvIterator tlvIterator = pBinPath->TlvsForCamera(grid_cell_x, grid_cell_y);
    while(tlvIterator.GetTlv())
    {
        auto pTlv = tlvIterator.GetTlv();
        if (pTlv->mTlvType == objectType
            && right <= pTlv->mBottomRightX
            && left >= pTlv->mTopLeftX
            && bottom >= pTlv->mTopLeftY
            && top <= pTlv->mBottomRightY)
        {
            return tlvIterator;
        }
        tlvIterator = tlvIterator.Next_TLV();
    }
    return TlvIterator::Invalid();
}

TlvIterator Path::TLV_Get_At(TlvIterator tlvIterator, FP xpos, FP ypos, FP width, FP height)
{
    const s32 xpos_converted = FP_GetExponent(xpos);
    const s32 ypos_converted = FP_GetExponent(ypos);
    s32 width_converted = FP_GetExponent(width);
    s32 height_converted = FP_GetExponent(height);

    s32 xyPosValid = 1;
    if (xpos_converted < 0 || ypos_converted < 0)
    {
        xyPosValid = 0;
    }

    if (width_converted < 0 || height_converted < 0)
    {
        width_converted = xpos_converted;
        height_converted = ypos_converted;
    }

    if (!tlvIterator.IsValid())
    {
        const relive::PathData* pPathData = mPathData;
        // Left of the map or above it there is nothing (a position of -1 means "whatever comes next" only to go on from a TLV)
        if (!xyPosValid)
        {
            return TlvIterator::Invalid();
        }

        const s32 camX = (xpos_converted + width_converted) / (2 * pPathData->mGridWidth);
        const s32 camY = (ypos_converted + height_converted) / (2 * pPathData->mGridHeight);

        if (camX >= mMap.mCamsOnX || camY >= mMap.mCamsOnY)
        {
            return TlvIterator::Invalid();
        }

        if (camX < 0 || camY < 0)
        {
            return TlvIterator::Invalid();
        }

        BinaryPath* pBinPath = mMap.GetPathResourceBlockPtr(mMap.mCurrentPath);
        tlvIterator =  pBinPath->TlvsForCamera(camX, camY);
        if (!tlvIterator.GetTlv())
        {
            return TlvIterator::Invalid();
        }

        if (!xyPosValid || (xpos_converted <= tlvIterator.GetTlv()->mBottomRightX && width_converted >= tlvIterator.GetTlv()->mTopLeftX && height_converted >= tlvIterator.GetTlv()->mTopLeftY && ypos_converted <= tlvIterator.GetTlv()->mBottomRightY))
        {
            return tlvIterator;
        }
    }

    if (tlvIterator.GetTlv()->mTlvFlags.Get(relive::TlvFlags::eBit3_End_TLV_List))
    {
        return TlvIterator::Invalid();
    }

    while (1)
    {
        tlvIterator = tlvIterator.Next_TLV();
        if (!xyPosValid || (xpos_converted <= tlvIterator.GetTlv()->mBottomRightX && width_converted >= tlvIterator.GetTlv()->mTopLeftX && height_converted >= tlvIterator.GetTlv()->mTopLeftY && ypos_converted <= tlvIterator.GetTlv()->mBottomRightY))
        {
            break;
        }

        if (tlvIterator.GetTlv()->mTlvFlags.Get(relive::TlvFlags::eBit3_End_TLV_List))
        {
            return TlvIterator::Invalid();
        }
    }

    return tlvIterator;
}

void Path::Loader(s16 xpos, s16 ypos, relive::Factory::LoadMode loadMode, ReliveTypes typeToLoad)
{
    TlvIterator tlvIterator = mBinaryPath->TlvsForCamera(xpos, ypos);
    while(tlvIterator.GetTlv())
    {
        auto pPathTLV = tlvIterator.GetTlv();
        if (typeToLoad == ReliveTypes::eNone || typeToLoad == pPathTLV->mTlvType)
        {
            // Or already made by the restore, from the object it saved (its flags may say it is to be made again)
            const bool stayGone = mMap.mLoadingFromSave
                && (pPathTLV->mTlvFlags.Get(relive::TlvFlags::eBit4_ResetThisVisit) || sObjectIds.Find_Impl(Guid::FromTlvId(pPathTLV->mId)));
            if (loadMode != relive::Factory::LoadMode::ConstructObject_0 || !(pPathTLV->mTlvFlags.Get(relive::TlvFlags::eBit1_Created) || pPathTLV->mTlvFlags.Get(relive::TlvFlags::eBit2_Destroyed) || stayGone))
            {
                if (loadMode == relive::Factory::LoadMode::ConstructObject_0)
                {
                    pPathTLV->mTlvFlags.Set(relive::TlvFlags::eBit1_Created);
                    pPathTLV->mTlvFlags.Set(relive::TlvFlags::eBit2_Destroyed);
                }

                // Call the factory to construct the item
                mFactory.ConstructTLVObject(pPathTLV, pPathTLV->mId, loadMode, mMap.GetResourceManager(), mMap);
            }
        }

        // End of TLV list for current camera
        if (pPathTLV->mTlvFlags.Get(relive::TlvFlags::eBit3_End_TLV_List))
        {
            break;
        }
        tlvIterator = tlvIterator.Next_TLV();
    }
}

void Path::Reset_TLVs(u16 pathId)
{
    BinaryPath* pPath = mMap.GetPathResourceBlockPtr(pathId);
    if (pPath)
    {
        pPath->ClearSpawnedFlags();
    }
}

PSX_Point Path::VGetMapSize() const
{
    return {mPathData->mTop, mPathData->mBottom};
}

PSX_Point Path::VGetGridSize() const
{
    return {mPathData->mGridWidth, mPathData->mGridHeight};
}

