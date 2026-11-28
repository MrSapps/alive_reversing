#include "stdafx.h"
#include "FG1.hpp"
#include "Primitives.hpp"
#include "../AliveLibAE/PsxRender.hpp"
#include "Layer.hpp"
#include "GameType.hpp"

extern DynamicArrayT<BaseGameObject>* gObjListDrawables;

FG1::~FG1()
{
    gObjListDrawables->Remove_Item(this);
}

FG1::FG1(Fg1Resource& pFg1Res, CamResource& camRes, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
    , mFG1Res(pFg1Res)
    , mCamRes(camRes)
{
    SetDrawable(true);
    SetSurviveDeathReset(true);
    SetUpdateDuringCamSwap(true);

    SetType(ReliveTypes::eFG1);

    gObjListDrawables->Push_Back(this);
}

void FG1::VScreenChanged()
{
    SetDead(true);
}

void FG1::VRender(OrderingTable& ot)
{
    // An AO well's picture is baked into the camera image and drawn back by the well layers; AO::Well drew it at RGB 128 (no tint at all), where the
    // layers of the other FG1 pictures are at 127, one level darker. So AO's well layers are drawn at 128 and the baked well is the same pixels as before
    // (AE's well layers stay at 127). See Source/Tools/editor/WELL_BAKE_NOTES.md.
    const u8 wellTint = GetGameType() == GameType::eAo ? 128 : 127;
    if (mFG1Res.Any())
    {
        if (mFG1Res.mBg.mImage.mPixels)
        {
            mPolys[0].mFg1 = &mFG1Res.mBg;
            mPolys[0].mCam = &mCamRes;
            mPolys[0].SetRGB0(127, 127, 127);
            mPolys[0].SetXYWH(0, 0, 640, 240);
            ot.Add(Layer::eLayer_FG1_Half_18, &mPolys[0]);
        }

        if (mFG1Res.mFg.mImage.mPixels)
        {
            mPolys[1].mFg1 = &mFG1Res.mFg;
            mPolys[1].mCam = &mCamRes;
            mPolys[1].SetRGB0(127, 127, 127);
            mPolys[1].SetXYWH(0, 0, 640, 240);
            ot.Add(Layer::eLayer_FG1_37, &mPolys[1]);
        }

        if (mFG1Res.mBgWell.mImage.mPixels)
        {
            mPolys[2].mFg1 = &mFG1Res.mBgWell;
            mPolys[2].mCam = &mCamRes;
            mPolys[2].SetRGB0(wellTint, wellTint, wellTint);
            mPolys[2].SetXYWH(0, 0, 640, 240);
            ot.Add(Layer::eLayer_Well_Half_4, &mPolys[2]);
        }

        if (mFG1Res.mFgWell.mImage.mPixels)
        {
            mPolys[3].mFg1 = &mFG1Res.mFgWell;
            mPolys[3].mCam = &mCamRes;
            mPolys[3].SetRGB0(wellTint, wellTint, wellTint);
            mPolys[3].SetXYWH(0, 0, 640, 240);
            ot.Add(Layer::eLayer_Well_23, &mPolys[3]);
        }
    }
}
