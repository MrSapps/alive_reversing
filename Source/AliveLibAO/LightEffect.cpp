#include "stdafx_ao.h"
#include "../relive_lib/ShadowZoneColour.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "LightEffect.hpp"
#include "Math.hpp"
#include "Engine.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "Path.hpp"
#include "Map.hpp"

namespace AO {

LightEffect::LightEffect(relive::Path_LightEffect* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eNone);
    mTlvId = tlvId;

    mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::Star));
    Animation_Init(GetAnimRes(AnimId::Star));

    mRnd1 = MakeTimer(Math_RandomRange(2, 8));
    mRnd2 = mRnd1 + Math_RandomRange(4, 8);
    mRnd3 = Math_RandomRange(96, 128);
    mRnd4 = Math_RandomRange(190, 255);

    SetApplyShadowZoneColour(ShadowZoneColour::ObjectApplies(ReliveTypes::eLightEffect, GetGameType() == GameType::eAe));

    GetAnimation().SetIgnorePosOffset(true);
    GetAnimation().SetSemiTrans(true);
    GetAnimation().SetBlending(true);

    GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_Half_17);
    GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_0);
    GetAnimation().SetFrame(1);

    SetSpriteScale(FP_FromDouble(0.4));
    mXPos = FP_FromInteger(pTlv->mTopLeftX);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);
}

LightEffect::~LightEffect()
{
    mMap.TLV_Reset(mTlvId);
}

void LightEffect::VRender(OrderingTable& /*ot*/)
{
    // Pretty much the same as door effect render - commented out because OG is empty which means the "stock yard stars" are missing.
    // However rendering as-is produces over bright ugly looking stars and is probably why DD turned it off
    /*
    if (gNumCamSwappers == 0)
    {
        const FP xpos = FP_FromInteger(gScreenManager->mCamXOff) + mXPos - gScreenManager->mCamPos->x;
        const FP ypos = FP_FromInteger(gScreenManager->mCamYOff) + mYPos - gScreenManager->mCamPos->y;

        mAnim.mRed = static_cast<u8>(mRGB.r/4);
        mAnim.mGreen = static_cast<u8>(mRGB.g/4);
        mAnim.mBlue = static_cast<u8>(mRGB.b/4);

        mAnim.vRender(
            FP_GetExponent(FP_FromInteger((FP_GetExponent(xpos)))),
            FP_GetExponent(FP_FromInteger((FP_GetExponent(ypos)))),
            ppOt,
            0,
            0);

        PSX_RECT rect = {};
        mAnim.Get_Frame_Rect(&rect);
        gScreenManager->InvalidateRect_406E40(
            rect.x,
            rect.y,
            rect.w,
            rect.h,
            gScreenManager->mIdx);
    }
    */
}

void LightEffect::VScreenChanged()
{
    SetDead(true);
}


void LightEffect::VUpdate()
{
    if (static_cast<s32>(sGnFrame) >= mRnd1)
    {
        const s32 v6 = mRnd2 - mRnd1;
        if (static_cast<s32>(sGnFrame) == v6 / 2)
        {
            mRnd3 = Math_RandomRange(96, 128);
        }

        const FP v9 = (FP_FromInteger(128) * FP_FromInteger(sGnFrame - mRnd1) / FP_FromInteger(v6));
        const FP v11 = -Math_Cosine(FP_GetExponent(v9) & 0xFF);

        s32 tmp = mRnd3 + FP_GetExponent(FP_FromInteger(mRnd4) * v11);

        u8 rgb = 0;
        if (tmp <= 255)
        {
            rgb = tmp & 0xFF;
        }
        else
        {
            rgb = 255;
        }

        mRGB.SetRGB(rgb, rgb, rgb);
    }
    else if (static_cast<s32>(sGnFrame) > mRnd2)
    {
        mRnd1 = MakeTimer(Math_RandomRange(2, 8));
        mRnd2 = mRnd1 + Math_RandomRange(4, 8);
        mRnd4 = Math_RandomRange(150, 180);
        u8 rgb = 96;

        mRGB.SetRGB(rgb, rgb, rgb);
    }
}

void LightEffect::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    LightEffectSaveState data = {};
    data.mRnd1 = mRnd1;
    data.mRnd2 = mRnd2;
    data.mRnd3 = mRnd3;
    data.mRnd4 = mRnd4;
    pSaveBuffer.Write(data);
}

void LightEffect::RestoreFromSaveState(const LightEffectSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj)
    {
        return;
    }
    LightEffect* p = static_cast<LightEffect*>(pObj);
    p->mRnd1 = state.mRnd1;
    p->mRnd2 = state.mRnd2;
    p->mRnd3 = state.mRnd3;
    p->mRnd4 = state.mRnd4;
}

} // namespace AO
