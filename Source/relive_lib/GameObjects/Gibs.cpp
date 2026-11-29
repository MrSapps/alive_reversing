#include "stdafx.h"
#include "Gibs.hpp"
#include "Math.hpp"
#include "ScreenManager.hpp"
#include "../AnimResources.hpp"
#include "../MapWrapper.hpp"
#include "../FixedPoint.hpp"
#include "../GameType.hpp"
#include "../../relive_lib/Engine.hpp"
#include "BaseMap.hpp"
#include "../SerializedObjectData.hpp"
#include "../WorldStatic.hpp"



// Set by the first gibs made, which are the only ones to roll with the other value
static WorldStatic<s16> sGibRandom("Gibs.sGibRandom", 13);

static FP GibRand(FP scale)
{
    return FP_FromRaw((static_cast<u32>(Math_NextRandom()) - 128) << sGibRandom) * scale;
}

void Gibs::LoadAnimations(AnimId head, AnimId arm, AnimId body)
{
    mLoadedAnims.push_back(mResMan.LoadAnimation(head));
    mLoadedAnims.push_back(mResMan.LoadAnimation(arm));
    mLoadedAnims.push_back(mResMan.LoadAnimation(body));
}

Gibs::Gibs(GibType gibType, FP xpos, FP ypos, FP xOff, FP yOff, FP scale, bool bMakeSmaller, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
    , mGibType(gibType)
    , mBaseScale(scale)
{
    AnimId headGib = AnimId::None;
    AnimId armGib = AnimId::None;
    AnimId bodyGib = AnimId::None;

    switch (gibType)
    {
        case GibType::eAbe:
            [[fallthrough]];

        case GibType::eMud:
            headGib = AnimId::Abe_Head_Gib;
            armGib = AnimId::Abe_Arm_Gib;
            bodyGib = AnimId::Abe_Body_Gib;
            break;

        case GibType::eSlig:
            headGib = AnimId::Slig_Head_Gib;
            armGib = AnimId::Slig_Arm_Gib;
            bodyGib = AnimId::Slig_Body_Gib;
            break;

        case GibType::eSlog:
            headGib = AnimId::Slog_Head_Gib;
            armGib = AnimId::Slog_Body_Gib; // No arms
            bodyGib = AnimId::Slog_Body_Gib;
            break;

        case GibType::eBlindMud:
            headGib = AnimId::BlindMud_Head_Gib;
            armGib = AnimId::BlindMud_Arm_Gib;
            bodyGib = AnimId::BlindMud_Body_Gib;
            break;

        case GibType::eMetal:
            // No body parts, all metal
            headGib = AnimId::Metal_Gib;
            armGib = AnimId::Metal_Gib;
            bodyGib = AnimId::Metal_Gib;
            break;

        case GibType::eGlukkon:
            headGib = AnimId::Glukkon_Head_Gib;
            armGib = AnimId::Glukkon_Arm_Gib;
            bodyGib = AnimId::Glukkon_Body_Gib;
            break;

        case GibType::eAslik:
            headGib = AnimId::Aslik_Head_Gib;
            armGib = AnimId::Aslik_Arm_Gib;
            bodyGib = AnimId::Aslik_Body_Gib;
            break;

        case GibType::eDripik:
            headGib = AnimId::Dripik_Head_Gib;
            armGib = AnimId::Dripik_Arm_Gib;
            bodyGib = AnimId::Dripik_Body_Gib;
            break;

        case GibType::ePhleg:
            headGib = AnimId::Phleg_Head_Gib;
            armGib = AnimId::Phleg_Arm_Gib;
            bodyGib = AnimId::Phleg_Body_Gib;
            break;

        case GibType::eFleech:
            headGib = AnimId::Fleech_Head_Gib;
            armGib = AnimId::Fleech_Body_Gib; // No arms
            bodyGib = AnimId::Fleech_Body_Gib;
            break;

        case GibType::eElum:
            headGib = AnimId::Elum_Head_Gib;
            armGib = AnimId::Elum_Arm_Gib;
            bodyGib = AnimId::Elum_Body_Gib;
            break;
    }

    const AnimRecord& headGibRec = PerGameAnimRec(headGib);

    // TODO: It is assumed all 3 gib parts use the same pal - might not be true for mods
    if (headGibRec.mPalOverride == PalId::BlindMudGib)
    {
        mLoadedPals.push_back(mResMan.LoadPal(PalId::BlindMudGib));
    }

    LoadAnimations(headGib, armGib, bodyGib);

    // The base class renders the head gib
    Animation_Init(GetAnimRes(headGib));

    SetSpriteScale(scale);
    mXPos = xpos;
    mYPos = ypos + FP_FromInteger(2);

    mAliveTimer = MakeTimer(91);

    if (scale == FP_FromInteger(1))
    {
        mZ = FP_FromInteger(0);
        GetAnimation().SetRenderLayer(Layer::eLayer_FG1_37);
        SetScale(Scale::Fg);
    }
    else if (scale == FP_FromDouble(0.5))
    {
        mZ = FP_FromInteger(100);
        GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_Half_17);
        SetScale(Scale::Bg);
    }
    else
    {
        // Not a valid scale
        SetDead(true);
    }

    mMakeSmaller = bMakeSmaller;
    mVelX = xOff + GibRand(scale);

    if (GetGameType() == GameType::eAe)
    {
        sGibRandom = 12;
        if (!mMakeSmaller)
        {
            mVelY = yOff + GibRand(scale);
            mDz = FP_Abs(GibRand(scale) / FP_FromInteger(2));
        }
        else
        {
            mVelY = (yOff + GibRand(scale)) / FP_FromInteger(2);
            mDz = FP_Abs(GibRand(scale) / FP_FromInteger(4));
        }
    }
    else
    {
        mVelY = yOff + GibRand(scale);
        if ((GibRand(scale) / FP_FromInteger(2)) >= FP_FromInteger(0))
        {
            mDz = -(GibRand(scale) / FP_FromInteger(2));
        }
        else
        {
            mDz = GibRand(scale) / FP_FromInteger(2);
        }
    }

    // The palette the level gives the gibs of the type (the Stock Yards' look different)
    PalId gibPal = PalId::Default;
    if (gibType == GibType::eAbe)
    {
        gibPal = LevelPalette("abe_gib");
    }
    else if (gibType == GibType::eMud)
    {
        gibPal = LevelPalette("mud_gib");
    }
    else if (gibType == GibType::eSlog)
    {
        gibPal = LevelPalette("slog_gib");
    }

    if (gibType == GibType::eAbe)
    {
        SetLevelTint("abe_gib");
    }
    else if (gibType == GibType::eMud)
    {
        SetLevelTint("mud_gib");
    }
    else if (gibType == GibType::eBlindMud)
    {
        mRGB.SetRGB(63, 63, 63);
    }

    mPartsUsedCount = GetGameType() == GameType::eAo ? 7 : 4;

    GibPart* pPart = &mGibParts[0];
    for (s16 i = 0; i < mPartsUsedCount; i++)
    {
        if (i < 2)
        {
            // 2 arm parts
            pPart->mAnimation.Init(GetAnimRes(armGib), this);
        }
        else
        {
            // 2 body parts
            pPart->mAnimation.Init(GetAnimRes(bodyGib), this);
        }

        pPart->mAnimation.SetRenderLayer(GetAnimation().GetRenderLayer());
        pPart->mAnimation.SetSpriteScale(scale);

        pPart->mAnimation.SetBlending(false);
        pPart->mAnimation.SetSemiTrans(false);

        pPart->mAnimation.SetRGB(mRGB.r, mRGB.g, mRGB.b);

        pPart->x = mXPos;
        pPart->y = mYPos;
        pPart->z = mZ;

        pPart->dx = xOff + GibRand(scale);

        if (GetGameType() == GameType::eAe)
        {
            if (mMakeSmaller)
            {
                pPart->dy = (yOff + GibRand(scale)) / FP_FromInteger(2);
                pPart->dz = FP_Abs(GibRand(scale) / FP_FromInteger(4));
            }
            else
            {
                pPart->dy = yOff + GibRand(scale);
                pPart->dz = FP_Abs(GibRand(scale) / FP_FromInteger(2));
            }
        }
        else
        {
            pPart->dy = yOff + GibRand(scale);
            if ((GibRand(scale) / FP_FromInteger(2)) >= FP_FromInteger(0))
            {
                pPart->dz = -(GibRand(scale) / FP_FromInteger(2));
            }
            else
            {
                pPart->dz = GibRand(scale) / FP_FromInteger(2);
            }
        }

        if (headGibRec.mPalOverride == PalId::BlindMudGib)
        {
            pPart->mAnimation.LoadPal(GetPalRes(PalId::BlindMudGib));
        }
        else if (gibPal != PalId::Default)
        {
            mLoadedPals.push_back(mResMan.LoadPal(gibPal));
            pPart->mAnimation.LoadPal(GetPalRes(gibPal));
        }

        pPart++;
    }
}

Gibs::~Gibs()
{
    for (s16 i = 0; i < mPartsUsedCount; i++)
    {
        mGibParts[i].mAnimation.VCleanUp();
    }
}

std::vector<BaseGameObject::NotStateMemory> Gibs::VNotStateMemory()
{
    // The parts it doesn't use were never given an animation, but each took a number from the resource counter
    const s32 unused = 7 - mPartsUsedCount;
    if (unused <= 0)
    {
        return {};
    }
    return {{&mGibParts[mPartsUsedCount], sizeof(GibPart) * static_cast<std::size_t>(unused)}};
}

void Gibs::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    GibsSaveState data = {};
    data.mGibType = static_cast<s32>(mGibType);
    data.mBaseScale = mBaseScale;
    data.mMakeSmaller = mMakeSmaller;
    data.mObject = GetAnimatedState();
    data.mZ = mZ;
    data.mDz = mDz;
    data.mAliveTimer = mAliveTimer;
    data.mPartsUsedCount = mPartsUsedCount;
    for (s32 i = 0; i < mPartsUsedCount; i++)
    {
        data.mParts[i].mX = mGibParts[i].x;
        data.mParts[i].mY = mGibParts[i].y;
        data.mParts[i].mZ = mGibParts[i].z;
        data.mParts[i].mDx = mGibParts[i].dx;
        data.mParts[i].mDy = mGibParts[i].dy;
        data.mParts[i].mDz = mGibParts[i].dz;
        data.mParts[i].mAnim = mGibParts[i].mAnimation.GetSaveState();
    }
    pSaveBuffer.Write(data);
}

void Gibs::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pData.ReadTmpPtr<GibsSaveState>();
    // Made as it was, then put where it was. What the constructor rolls is thrown away with the rest of the restore
    auto pGibs = relive_new Gibs(static_cast<GibType>(pState->mGibType), FP_FromInteger(0), FP_FromInteger(0), FP_FromInteger(0), FP_FromInteger(0), pState->mBaseScale, pState->mMakeSmaller, resMan, map);
    pGibs->SetAnimatedState(pState->mObject);
    pGibs->mZ = pState->mZ;
    pGibs->mDz = pState->mDz;
    pGibs->mAliveTimer = pState->mAliveTimer;
    pGibs->mPartsUsedCount = pState->mPartsUsedCount;
    for (s32 i = 0; i < pGibs->mPartsUsedCount; i++)
    {
        pGibs->mGibParts[i].x = pState->mParts[i].mX;
        pGibs->mGibParts[i].y = pState->mParts[i].mY;
        pGibs->mGibParts[i].z = pState->mParts[i].mZ;
        pGibs->mGibParts[i].dx = pState->mParts[i].mDx;
        pGibs->mGibParts[i].dy = pState->mParts[i].mDy;
        pGibs->mGibParts[i].dz = pState->mParts[i].mDz;
        pGibs->mGibParts[i].mAnimation.RestoreSaveState(pState->mParts[i].mAnim);
    }
}

void Gibs::VUpdate()
{
    mXPos += mVelX;
    mYPos += mVelY;
    mZ += mDz;

    mVelY += FP_FromDouble(0.25);

    if (mZ + FP_FromInteger(100) < FP_FromInteger(15))
    {
        mZ -= mDz;
        mDz = -mDz;
    }

    for (s32 i = 0; i < mPartsUsedCount; i++)
    {
        mGibParts[i].x += mGibParts[i].dx;
        mGibParts[i].y += mGibParts[i].dy;
        mGibParts[i].z += mGibParts[i].dz;

        mGibParts[i].dy += FP_FromDouble(0.25);

        if (mGibParts[i].z + FP_FromInteger(100) < FP_FromInteger(15))
        {
            mGibParts[i].z -= mGibParts[i].dz;
            mGibParts[i].dz = -mGibParts[i].dz;
        }
    }

    if (static_cast<s32>(sGnFrame) > mAliveTimer)
    {
        SetDead(true);
    }
}

void Gibs::VRender(OrderingTable& ot)
{
    if (gNumCamSwappers > 0)
    {
        // Don't do anything during screen change
        return;
    }

    SetSpriteScale(FP_FromInteger(100) / (mZ + FP_FromInteger(100)));
    if (mMakeSmaller)
    {
        SetSpriteScale(GetSpriteScale() / FP_FromInteger(2));
    }

    // Head part rendering
    BaseAnimatedWithPhysicsGameObject::VRender(ot);

    // AO consts
    const FP_Point* pCamPos = gScreenManager->mCamPos;
    const FP left = pCamPos->x - FP_FromInteger(gScreenManager->mCamXOff);
    const FP right = pCamPos->x + FP_FromInteger(gScreenManager->mCamXOff);

    const FP up = pCamPos->y - FP_FromInteger(gScreenManager->mCamYOff);
    const FP down = pCamPos->y + FP_FromInteger(gScreenManager->mCamYOff);

    // AE consts
    const FP camXPos = gScreenManager->CamXPos();
    const FP camYPos = gScreenManager->CamYPos();

    bool withinCameraX = false;
    bool withinCameraY = false;

    s32 renderX = 0;
    s32 renderY = 0;

    for (s32 i = 0; i < mPartsUsedCount; i++)
    {
        GibPart* pGib = &mGibParts[i];
        if (GetGameType() == GameType::eAo)
        {
            withinCameraX = pGib->x >= left && pGib->x <= right;
            withinCameraY = pGib->y >= up && pGib->y <= down;

            renderX = FP_GetExponent(pGib->x - left);
            renderY = FP_GetExponent(pGib->y - up);
        }
        else
        {
            withinCameraX = pGib->x >= camXPos && pGib->x <= camXPos + FP_FromInteger(640);
            withinCameraY = pGib->y >= camYPos && pGib->y <= camYPos + FP_FromInteger(240);

            renderX = FP_GetExponent(pGib->x - camXPos);
            renderY = FP_GetExponent(pGib->y - camYPos);
        }

        // Part is within camera X?
        if (withinCameraX)
        {
            // Part is within camera Y?
            if (withinCameraY)
            {
                pGib->mAnimation.SetSpriteScale(FP_FromInteger(100) / (pGib->z + FP_FromInteger(100)));

                if (mMakeSmaller)
                {
                    pGib->mAnimation.SetSpriteScale(pGib->mAnimation.GetSpriteScale() / FP_FromInteger(2));
                }

                if (pGib->mAnimation.GetSpriteScale() < FP_FromInteger(1))
                {
                    pGib->mAnimation.SetRenderLayer(Layer::eLayer_Foreground_Half_17);
                }
                else
                {
                    pGib->mAnimation.SetRenderLayer(Layer::eLayer_FG1_37);
                }

                pGib->mAnimation.VRender(renderX, renderY, ot, 0, 0);
            }
        }
    }
}
