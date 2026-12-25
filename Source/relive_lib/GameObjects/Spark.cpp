#include "stdafx.h"
#include "../Events.hpp"
#include "../Function.hpp"
#include "Spark.hpp"
#include "Math.hpp"
#include "../MapWrapper.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../Animation.hpp"
#include "Particle.hpp"
#include "ScreenManager.hpp"
#include "../PsxDisplay.hpp"
#include "../Primitives.hpp"
#include "../GameType.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAE/Abe.hpp"
#include "../../relive_lib/Engine.hpp"
#include "BaseMap.hpp"
#include "../SerializedObjectData.hpp"

Spark::Spark(FP xpos, FP ypos, FP scale, s32 count, s32 minAngle, s32 maxAngle, SparkType type, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    SetDrawable(true);

    SetType(ReliveTypes::eNone);

    gObjListDrawables->Push_Back(this);

    mSparkType = type;
    mXPos = xpos;
    mYPos = ypos;
    mSpriteScale = scale;
    mSparkCount = count;

    if (scale == FP_FromDouble(0.5))
    {
        mLayer = Layer::eLayer_Foreground_Half_17;
    }
    else
    {
        mLayer = Layer::eLayer_Foreground_36;
    }

    mBlue = 127;
    mRed = 31;
    mGreen = 31;

    mSparkAllocCount = mSparkCount;
    mSparkRes = relive_new SparkRes[mSparkCount]();
    if (mSparkRes)
    {
        for (s32 idx = 0; idx < mSparkCount; idx++)
        {
            SparkRes* pSparkIter = &mSparkRes[idx];
            s32 randAng = 0;
            if (minAngle >= 0)
            {
                randAng = Math_RandomRange(static_cast<s16>(minAngle), static_cast<s16>(maxAngle));
            }
            else
            {
                randAng = minAngle + Math_RandomRange(0, static_cast<s16>(maxAngle - minAngle));
            }
            pSparkIter->mAng = static_cast<u8>(randAng);
            pSparkIter->mRadius = FP_FromInteger(0);
            pSparkIter->mLen = FP_FromInteger(Math_RandomRange(2, 4));
        }

        mTimer = MakeTimer(3);

        if (mSparkType == SparkType::eBigChantParticle_1)
        {
            New_TintChant_Particle(mXPos, mYPos - FP_FromInteger(4), scale, Layer::eLayer_0, mResMan, mMap);
        }
        else
        {
            // Normal drill type sparks
            AnimResource ppRes = mResMan.LoadAnimation(AnimId::ChantOrb_Particle_Small);

            // subtract 4 in AO for some reason
            const FP particleYPos = GetGameType() == GameType::eAo ? mYPos - FP_FromInteger(4) : mYPos;
            auto pParticle = relive_new Particle(
                mXPos,
                particleYPos,
                ppRes,
                mResMan, mMap);
            if (pParticle)
            {
                pParticle->GetAnimation().SetSemiTrans(true);
                pParticle->GetAnimation().SetBlending(true);

                pParticle->GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_1);

                pParticle->GetAnimation().SetRGB(128, 128, 128);

                if (scale == FP_FromInteger(1))
                {
                    pParticle->GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_36);
                }
                else
                {
                    pParticle->GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_Half_17);
                }

                pParticle->SetSpriteScale(scale);
            }
        }
    }
    else
    {
        SetDead(true);
    }
}

Spark::Spark(RestoreTag, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    SetDrawable(true);
    SetType(ReliveTypes::eNone);
    gObjListDrawables->Push_Back(this);
}

void Spark::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    SparkSaveState data = {};
    data.mXPos = mXPos;
    data.mYPos = mYPos;
    data.mSpriteScale = mSpriteScale;
    data.mRed = mRed;
    data.mGreen = mGreen;
    data.mBlue = mBlue;
    data.mLayer = static_cast<s32>(mLayer);
    data.mSparkCount = mSparkCount;
    data.mSparkAllocCount = mSparkAllocCount;
    data.mTimer = mTimer;
    data.mSparkType = static_cast<s32>(mSparkType);
    for (s32 i = 0; i < mSparkAllocCount && i < ALIVE_COUNTOF(data.mSparks); i++)
    {
        data.mSparks[i].mX0 = mSparkRes[i].mX0;
        data.mSparks[i].mY0 = mSparkRes[i].mY0;
        data.mSparks[i].mX1 = mSparkRes[i].mX1;
        data.mSparks[i].mY1 = mSparkRes[i].mY1;
        data.mSparks[i].mAng = mSparkRes[i].mAng;
        data.mSparks[i].mRadius = mSparkRes[i].mRadius;
        data.mSparks[i].mLen = mSparkRes[i].mLen;
    }
    pSaveBuffer.Write(data);
}

void Spark::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pData.ReadTmpPtr<SparkSaveState>();
    auto pSpark = relive_new Spark(RestoreTag{}, resMan, map);
    pSpark->mXPos = pState->mXPos;
    pSpark->mYPos = pState->mYPos;
    pSpark->mSpriteScale = pState->mSpriteScale;
    pSpark->mRed = pState->mRed;
    pSpark->mGreen = pState->mGreen;
    pSpark->mBlue = pState->mBlue;
    pSpark->mLayer = static_cast<Layer>(pState->mLayer);
    pSpark->mSparkCount = pState->mSparkCount;
    pSpark->mSparkAllocCount = pState->mSparkAllocCount;
    pSpark->mTimer = pState->mTimer;
    pSpark->mSparkType = static_cast<SparkType>(pState->mSparkType);
    pSpark->mSparkRes = relive_new SparkRes[pSpark->mSparkAllocCount]();
    for (s32 i = 0; i < pSpark->mSparkAllocCount && i < ALIVE_COUNTOF(pState->mSparks); i++)
    {
        pSpark->mSparkRes[i].mX0 = pState->mSparks[i].mX0;
        pSpark->mSparkRes[i].mY0 = pState->mSparks[i].mY0;
        pSpark->mSparkRes[i].mX1 = pState->mSparks[i].mX1;
        pSpark->mSparkRes[i].mY1 = pState->mSparks[i].mY1;
        pSpark->mSparkRes[i].mAng = pState->mSparks[i].mAng;
        pSpark->mSparkRes[i].mRadius = pState->mSparks[i].mRadius;
        pSpark->mSparkRes[i].mLen = pState->mSparks[i].mLen;
    }
}

void Spark::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (gNumCamSwappers == 0)
    {
        if (static_cast<s32>(sGnFrame) < mTimer)
        {
            if (static_cast<s32>(sGnFrame) == mTimer - 1)
            {
                // Reduce spark count as time passes
                mSparkCount /= 3;
            }

            for (s32 idx = 0; idx < mSparkCount; idx++)
            {
                SparkRes* pSpark = &mSparkRes[idx];
                pSpark->mX0 = pSpark->mRadius * Math_Sine(pSpark->mAng);
                pSpark->mY0 = pSpark->mRadius * Math_Cosine(pSpark->mAng);
                pSpark->mX1 = (pSpark->mRadius + pSpark->mLen) * Math_Sine(pSpark->mAng);
                pSpark->mY1 = (pSpark->mRadius + pSpark->mLen) * Math_Cosine(pSpark->mAng);
                pSpark->mRadius = pSpark->mLen + FP_FromInteger(Math_RandomRange(2, 5));
                pSpark->mLen = pSpark->mLen + FP_FromInteger(2);
            }
        }
        else
        {
            SetDead(true);
        }
    }
}

void Spark::VRender(OrderingTable& ot)
{
    // TODO: remove this when abe is common
    EReliveLevelIds abeLevel;
    s16 abePath;
    if (GetGameType() == GameType::eAe)
    {
        abeLevel = ::gAbe->mCurrentLevel;
        abePath = ::gAbe->mCurrentPath;
    }
    else
    {
        abeLevel = AO::gAbe->mCurrentLevel;
        abePath = AO::gAbe->mCurrentPath;
    }

    if (mMap.Is_Point_In_Current_Camera(
            abeLevel,
            abePath,
            mXPos,
            mYPos,
            0))
    {
        const s16 xOrg = FP_GetExponent(mXPos) - FP_GetExponent(gScreenManager->CamXPos());
        const s16 yOrg = FP_GetExponent(mYPos) - FP_GetExponent(gScreenManager->CamYPos());

        for (s32 i = 0; i < mSparkCount; i++)
        {
            SparkRes* pSpark = &mSparkRes[i];

            Line_G2* pPrim = &pSpark->mLineG2;

            const s32 y0 = yOrg + FP_GetExponent(pSpark->mY0 * mSpriteScale);
            const s32 y1 = yOrg + FP_GetExponent(pSpark->mY1 * mSpriteScale);

            const s32 addToX = GetGameType() == GameType::eAo ? 11 : 0;

            const s32 x0 = PsxToPCX(xOrg + FP_GetExponent(pSpark->mX0 * mSpriteScale), addToX);
            const s32 x1 = PsxToPCX(xOrg + FP_GetExponent(pSpark->mX1 * mSpriteScale), addToX);

            pPrim->SetXY0(static_cast<s16>(x0), static_cast<s16>(y0));
            pPrim->SetXY1(static_cast<s16>(x1), static_cast<s16>(y1));

            pPrim->SetRGB0(
                    static_cast<u8>(mRed / 2),
                    static_cast<u8>(mGreen / 2),
                    static_cast<u8>(mBlue / 2));

            pPrim->SetRGB1(
                    static_cast<u8>(mRed),
                    static_cast<u8>(mGreen),
                    static_cast<u8>(mBlue));

            pPrim->SetSemiTransparent(true);
            pPrim->SetBlendMode(relive::TBlendModes::eBlend_1);

            ot.Add(mLayer, pPrim);
        }
    }
}

void Spark::VScreenChanged()
{
    SetDead(true);
}

Spark::~Spark()
{
    if (GetDrawable())
    {
        gObjListDrawables->Remove_Item(this);
    }

    relive_delete[] mSparkRes;
}
