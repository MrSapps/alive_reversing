#include "stdafx_ao.h"
#include "../relive_lib/WorldStatic.hpp"
#include "../relive_lib/Function.hpp"
#include "Well.hpp"
#include "Math.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/GameObjects/Leaf.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "DDCheat.hpp"
#include "Path.hpp"
#include "Map.hpp"
#include "../relive_lib/Camera.hpp"
#include "../relive_lib/Layer.hpp"

namespace AO {

static WorldStatic<u8> sWellRndSeed("AO.Well.sWellRndSeed", 4);

static s16 Well_NextRandom()
{
    return gRandomBytes[sWellRndSeed++];
}

Well::Well(relive::Path_WellBase* pTlv, FP xpos, FP ypos, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    mTlvInfo = tlvId;
    SetType(ReliveTypes::eWell);

    mRGB.SetRGB(128, 128, 128);

    mYPos = ypos;
    mXPos = xpos;

    if (pTlv->mTlvType == ReliveTypes::eWellLocal)
    {
        WellLocal_Init(static_cast<relive::Path_WellLocal*>(pTlv), xpos, ypos);
    }
    else
    {
        WellExpress_Init(static_cast<relive::Path_WellExpress*>(pTlv), xpos, ypos);
    }
}

Well::~Well()
{
    if (mTlvInfo.IsValid())
    {
        mMap.TLV_Reset(mTlvInfo);
    }
}

void Well::InitBgAnim(s16 bgAnimId)
{
    if (bgAnimId != 0)
    {
        const AnimRecord& anim = AO::BgAnimRec(bgAnimId);

        Animation_Init(mResMan.LoadAnimation(anim.mId));

        GetAnimation().SetSemiTrans(false);
        SetApplyShadowZoneColour(false);
    }
    else
    {
        // NOTE: Prevents the game from crashing when a rock is thrown
        // in a camera with an invisible well (D1P04C02).
        // This isn't needed in AE because the Well doesn't inherit from BaseAnimatedWithPhysicsGameObject
        // and the hacky animation support has been removed.
        SetDrawable(false);
        GetAnimation().SetRender(false);
    }
}

void Well::WellExpress_Init(relive::Path_WellExpress* pTlv, FP /*xpos*/, FP ypos)
{
    InitBgAnim(pTlv->mAnimId);
    if (pTlv->mAnimId == 0)
    {
        InitBakedLayer(pTlv->mScale == relive::reliveScale::eHalf);
    }

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_Well_Half_4);
        mLeafScale = FP_FromDouble(0.5);
    }
    else
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_Well_23);
        mLeafScale = FP_FromInteger(1);
    }

    mSwitchId = pTlv->mSwitchId;
    mLeafVelX = FP_FromInteger(pTlv->mExitX) / FP_FromInteger(100);
    mLeafVelY = FP_FromInteger(pTlv->mExitY) / FP_FromInteger(100);

    mEmitLeaves = pTlv->mEmitLeaves;

    if (mEmitLeaves)
    {
        mLeafX = FP_FromInteger(pTlv->mLeafX);
        if (!FP_GetExponent(mLeafX))
        {
            mLeafX = FP_FromInteger(pTlv->mTopLeftX
                                    + (PsxToPCX(pTlv->mBottomRightX - pTlv->mTopLeftX, +11)
                                       / 2));
        }

        mLeafY = FP_FromInteger(pTlv->mLeafY);
        if (!FP_GetExponent(mLeafY))
        {
            mLeafY = ypos;
        }
    }
}

void Well::WellLocal_Init(relive::Path_WellLocal* pTlv, FP /*xpos*/, FP ypos)
{
    InitBgAnim(pTlv->mAnimId);
    if (pTlv->mAnimId == 0)
    {
        InitBakedLayer(pTlv->mScale == relive::reliveScale::eHalf);
    }

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_Well_Half_4);
        mLeafScale = FP_FromDouble(0.5);
        SetScale(Scale::Bg);
    }
    else
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_Well_23);
        mLeafScale = FP_FromInteger(1);
        SetScale(Scale::Fg);
    }

    mSwitchId = pTlv->mSwitchId;
    mLeafVelX = FP_FromInteger(pTlv->mExitX) / FP_FromInteger(100);
    mLeafVelY = FP_FromInteger(pTlv->mExitY) / FP_FromInteger(100);

    mEmitLeaves = pTlv->mEmitLeaves;

    if (mEmitLeaves)
    {
        mLeafX = FP_FromInteger(pTlv->mLeafX);
        if (!FP_GetExponent(mLeafX))
        {
            mLeafX = FP_FromInteger(pTlv->mTopLeftX + (PsxToPCX(pTlv->mBottomRightX - pTlv->mTopLeftX, 11) / 2));
        }

        mLeafY = FP_FromInteger(pTlv->mLeafY);
        if (!FP_GetExponent(mLeafY))
        {
            mLeafY = ypos;
        }
    }
}

void Well::VScreenChanged()
{
    SetDead(true);
}

void Well::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
        mMap.TLV_Reset(mTlvInfo);
    }

    if (mEmitLeaves)
    {
        // Always on or has been enabled?
        if (!mSwitchId || SwitchStates_Get(mSwitchId))
        {
            // Random chance of leaves emitting
            if (Well_NextRandom() < 10)
            {
                auto pLeaf = relive_new Leaf(
                    mLeafX,
                    mLeafY,
                    mLeafVelX,
                    mLeafVelY,
                    mLeafScale, mResMan, mMap);

                if (mLeafVelY > FP_FromInteger(0))
                {
                    if (pLeaf)
                    {
                        if (mLeafScale == FP_FromDouble(0.5))
                        {
                            pLeaf->GetAnimation().SetRenderLayer(Layer::eLayer_BeforeWell_Half_3);
                        }
                        else
                        {
                            pLeaf->GetAnimation().SetRenderLayer(Layer::eLayer_BeforeWell_22);
                        }
                    }
                }
            }
        }
    }
}

void Well::VRender(OrderingTable& ot)
{
    if (mpBakedLayer)
    {
        // The picture is the camera's own pixels, redrawn where its layer says: what AO's FG1 layers do (FG1.cpp), at RGB 128 where the well's animation was
        mBakedPoly.mFg1 = mpBakedLayer;
        mBakedPoly.mCam = mpCamRes;
        mBakedPoly.SetRGB0(128, 128, 128);
        mBakedPoly.SetXYWH(0, 0, 640, 240);
        ot.Add(mBakedLayerId, &mBakedPoly);
        return;
    }
    BaseAnimatedWithPhysicsGameObject::VRender(ot);
}

void Well::InitBakedLayer(bool halfScale)
{
    // A well with no picture of its own in a camera that has the well layer of its scale (the converter's bake of AO's well pictures: bake_ao_wells.py) draws that layer
    if (mMap.mCurrentCameras[0])
    {
        mFg1Res = mResMan.LoadFg1(mMap.mCurrentLevel, static_cast<u32>(mMap.mCurrentPath), static_cast<u32>(mMap.mCurrentCamera));
        Fg1Layer& layer = halfScale ? mFg1Res.mBgWell : mFg1Res.mFgWell;
        if (layer.mImage.mPixels)
        {
            mpBakedLayer = &layer;
            mpCamRes = &mMap.mCurrentCameras[0]->mCamRes;
            mBakedLayerId = halfScale ? Layer::eLayer_Well_Half_4 : Layer::eLayer_Well_23;
            // It is drawn, though its animation is not
            SetDrawable(true);
        }
    }
}

} // namespace AO
