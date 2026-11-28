#include "stdafx_ao.h"
#include "../relive_lib/WorldStatic.hpp"
#include "../relive_lib/Function.hpp"
#include "DoorFlame.hpp"
#include "../relive_lib/ObjectInit/FixedPositionInit.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Midi.hpp"
#include "Math.hpp"
#include "Map.hpp"
#include "Sfx.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "CameraSwapper.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../relive_lib/AnimationUnknown.hpp"
#include "Path.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/Engine.hpp"
#include "../relive_lib/SerializedObjectData.hpp"

namespace AO {

static WorldStatic<Guid> sFlameControllingTheSoundId("AO.DoorFlame.sFlameControllingTheSoundId", Guid{});

class FireBackgroundGlow final : public BaseAnimatedWithPhysicsGameObject
{
public:
    FireBackgroundGlow(FP xpos, FP ypos, FP scale, ResourceManager& resMan, BaseMap& map)
        : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
    {
        SetType(ReliveTypes::eNone);

        mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::Door_FireBackgroundGlow));
        Animation_Init(GetAnimRes(AnimId::Door_FireBackgroundGlow));

        SetApplyShadowZoneColour(true);

        GetAnimation().SetBlending(false);
        GetAnimation().SetSemiTrans(true);
        GetAnimation().SetIgnorePosOffset(true);

        mXPos = xpos;
        mYPos = ypos + FP_FromInteger(4);

        GetAnimation().SetRenderLayer(Layer::eLayer_DoorFlameRollingBallFallingItemPortalClip_Half_12);
        GetAnimation().SetBlendMode(relive::TBlendModes::eBlend_3);

        GetAnimation().SetRGB(100, 100, 63);

        SetSpriteScale(scale);

        Calc_Rect();
    }

    virtual void VUpdate() override
    {
        // Empty
    }

    void Calc_Rect()
    {
        PSX_Point xy = {};

        s16 frameW = 0;
        s16 frameH = 0;

        GetAnimation().Get_Frame_Width_Height(&frameW, &frameH);
        GetAnimation().Get_Frame_Offset(&xy.x, &xy.y);

        const auto& pCamPos = gScreenManager->mCamPos;
        const FP screenX = FP_FromInteger(gScreenManager->mCamXOff) + mXPos - pCamPos->x;
        const FP screenY = FP_FromInteger(gScreenManager->mCamYOff) + mYPos - pCamPos->y;

        const FP frameWScaled = (FP_FromInteger(frameW) * GetSpriteScale());
        const FP frameHScaled = (FP_FromInteger(frameH) * GetSpriteScale());

        const s32 offXScaled = FP_GetExponent(FP_FromInteger(xy.x) * GetSpriteScale());
        const s32 offYScaled = FP_GetExponent(FP_FromInteger(xy.y) * GetSpriteScale());

        // TODO: Refactor PSX <> PC width conversion
        const FP frameWScaled_converted = ((frameWScaled * FP_FromInteger(23)) + FP_FromInteger(20)) / FP_FromInteger(40);
        // Why isn't this converted ??
        //const s16 offXScaled_converted = FP_GetExponent(((FP_FromInteger(offXScaled) * FP_FromInteger(23)) + FP_FromInteger(20)) / FP_FromInteger(40));

        field_E4_xPos = screenX + FP_FromInteger(offXScaled) + FP_FromInteger(Math_NextRandom() % 3);
        field_E8_yPos = screenY + FP_FromInteger(offYScaled) + FP_FromInteger((Math_NextRandom() % 3));
        field_EC_xOff = screenX + FP_FromInteger(offXScaled) + frameWScaled_converted + FP_FromInteger(Math_NextRandom() % 3);
        field_F0_yOff = screenY + FP_FromInteger(offYScaled) + frameHScaled + FP_FromInteger(Math_NextRandom() % 3);
    }

    virtual void VRender(OrderingTable& ot) override
    {
        if (Is_In_Current_Camera() == CameraPos::eCamCurrent_0)
        {
            GetAnimation().SetRGB(mRGB.r, mRGB.g, mRGB.b);

            GetAnimation().VRender(
                FP_GetExponent(field_E4_xPos),
                FP_GetExponent(field_E8_yPos),
                ot,
                FP_GetExponent(field_EC_xOff - field_E4_xPos) + 1,
                FP_GetExponent(field_F0_yOff - field_E8_yPos) + 1);
        }
    }

    FP field_E4_xPos;
    FP field_E8_yPos;
    FP field_EC_xOff;
    FP field_F0_yOff;
};

struct FlameSpark final
{
    FP x;
    FP y;
    FP field_8_off_x;
    FP field_C_off_y;
    s16 field_10_random64;
    s16 field_12_bVisible;
    AnimationUnknown field_14;
};
ALIVE_ASSERT_SIZEOF(FlameSpark, 0x84);

// These flame sparks are extremely subtle and are easily missed!
class FlameSparks final : public BaseAnimatedWithPhysicsGameObject
{
public:
    FlameSparks(FP xpos, FP ypos, ResourceManager& resMan, BaseMap& map)
        : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
    {
        SetType(ReliveTypes::eNone);

        mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::ChantOrb_Particle_Small));
        Animation_Init(GetAnimRes(AnimId::ChantOrb_Particle_Small));

        GetAnimation().SetSemiTrans(true);

        SetApplyShadowZoneColour(true);
        GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_Half_17);

        mXPos = xpos;
        mYPos = ypos;
        mStartXPos = xpos;
        mStartYPos = ypos;

        SetSpriteScale(FP_FromDouble(0.3));

        for (auto& anim : mSparks)
        {
            anim.field_14.mAnimPtr = &GetAnimation();

            anim.field_14.SetRender(true);
            anim.field_14.SetBlending(true);

            // TODO: clean this up
            const s32 rndLayer = static_cast<s32>(GetAnimation().GetRenderLayer()) + Math_RandomRange(-1, 1);
            anim.field_14.SetRenderLayer(static_cast<Layer>(rndLayer));
            anim.field_14.mSpriteScale = GetSpriteScale();

            anim.x = mXPos;
            anim.y = mYPos;

            anim.field_8_off_x = FP_FromInteger(0);
            anim.field_C_off_y = FP_FromInteger(0);

            anim.field_10_random64 = Math_RandomRange(0, 64);
            anim.field_12_bVisible = 0;
        }

        mRender = 0;
    }

private:
    virtual std::vector<NotStateMemory> VNotStateMemory() override
    {
        // The animations of the sparks hold the number of the resource they were made with
        std::vector<NotStateMemory> result;
        for (auto& spark : mSparks)
        {
            result.push_back({&spark.field_14.mAnimRes, sizeof(spark.field_14.mAnimRes)});
        }
        return result;
    }

    virtual void VUpdate() override
    {

        PSX_RECT rect = {};
        mMap.Get_Camera_World_Rect(CameraPos::eCamCurrent_0, &rect);
        mXPos = FP_FromInteger(rect.w + 16);
        mYPos = FP_FromInteger(rect.y - 16);
        if (mRender)
        {
            for (auto& anim : mSparks)
            {
                anim.field_10_random64--;
                if (anim.field_12_bVisible == 0)
                {
                    if (anim.field_10_random64 <= 0)
                    {
                        anim.field_12_bVisible = 1;
                        anim.field_10_random64 = Math_RandomRange(7, 9);

                        anim.x = mStartXPos;
                        anim.y = mStartYPos;

                        anim.field_8_off_x = FP_FromInteger(Math_NextRandom() - 127) / FP_FromInteger(96);
                        anim.field_C_off_y = FP_FromInteger(-Math_NextRandom()) / FP_FromInteger(96);
                    }
                }
                else if (anim.field_10_random64 > 0)
                {
                    anim.x += anim.field_8_off_x;
                    anim.y += anim.field_C_off_y;

                    if (!(anim.field_10_random64 % 3))
                    {
                        anim.field_8_off_x += FP_FromInteger(Math_NextRandom() - 127) / FP_FromInteger(64);
                        anim.field_C_off_y += FP_FromInteger(Math_NextRandom() - 127) / FP_FromInteger(64);
                    }
                }
                else
                {
                    anim.field_12_bVisible = 0;
                    anim.field_10_random64 = Math_RandomRange(90, 240);
                }
            }
        }
    }

    virtual void VRender(OrderingTable& ot) override
    {
        if (gNumCamSwappers == 0)
        {
            if (mRender)
            {
                GetAnimation().SetRGB(240, 32, 32);

                const FP_Point* pCamPos = gScreenManager->mCamPos;

                const FP screen_left = pCamPos->x - FP_FromInteger(gScreenManager->mCamXOff);
                const FP screen_right = pCamPos->x + FP_FromInteger(gScreenManager->mCamXOff);
                const FP screen_top = pCamPos->y - FP_FromInteger(gScreenManager->mCamYOff);
                const FP screen_bottom = pCamPos->y + FP_FromInteger(gScreenManager->mCamYOff);

                GetAnimation().VRender(
                    FP_GetExponent(PsxToPCX(mXPos - screen_left)),
                    FP_GetExponent(mYPos - screen_top),
                    ot,
                    0,
                    0);

                for (auto& anim : mSparks)
                {
                    if (anim.field_12_bVisible)
                    {
                        if (anim.x >= screen_left && anim.x <= screen_right)
                        {
                            if (anim.y >= screen_top && anim.y <= screen_bottom)
                            {
                                anim.field_14.VRender(
                                    FP_GetExponent(PsxToPCX(anim.x - screen_left)),
                                    FP_GetExponent(anim.y - screen_top),
                                    ot, 0, 0);
                            }
                        }
                    }
                }
            }
        }
    }

public:
    bool mRender;
    FlameSpark mSparks[6];
    FP mStartXPos;
    FP mStartYPos;
};

DoorFlame::DoorFlame(relive::Path_DoorFlame* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eNone);
    mTlvInfo = tlvId;

    mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::Fire));
    Animation_Init(GetAnimRes(AnimId::Fire));

    GetAnimation().SetSemiTrans(true);
    SetApplyShadowZoneColour(true);
    GetAnimation().SetRenderLayer(Layer::eLayer_Foreground_Half_17);
    mFrameCount = GetAnimation().Get_Frame_Count();
    mSwitchId = pTlv->mSwitchId;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        mXPos = FP_FromRaw(DoorFlameInit::Position(Placement::Game::eAo, {pTlv->mTopLeftX, pTlv->mTopLeftY, 0, 0}, true).mXRaw);
        mYPos = FP_FromRaw(DoorFlameInit::Position(Placement::Game::eAo, {pTlv->mTopLeftX, pTlv->mTopLeftY, 0, 0}, true).mYRaw);
    }
    else if (pTlv->mScale == relive::reliveScale::eFull)
    {
        SetSpriteScale(FP_FromInteger(1));
        mXPos = FP_FromRaw(DoorFlameInit::Position(Placement::Game::eAo, {pTlv->mTopLeftX, pTlv->mTopLeftY, 0, 0}, false).mXRaw);
        mYPos = FP_FromRaw(DoorFlameInit::Position(Placement::Game::eAo, {pTlv->mTopLeftX, pTlv->mTopLeftY, 0, 0}, false).mYRaw);
    }

    switch (pTlv->mColour)
    {
        case relive::Path_DoorFlame::Colour::eRed:
            mRGB.r = 127;
            break;
        case relive::Path_DoorFlame::Colour::eGreen:
            mRGB.g = 127;
            break;
        case relive::Path_DoorFlame::Colour::eBlue:
            mRGB.b = 127;
            break;
        
        case relive::Path_DoorFlame::Colour::eDefault:
        default:
            break;
    }

    if (SwitchStates_Get(pTlv->mSwitchId))
    {
        GetAnimation().SetRender(true);
        mState = States::eEnabled_1;
    }
    else
    {
        GetAnimation().SetRender(false);
        mState = States::eDisabled_0;
    }

    GetAnimation().SetAnimate(true);
    mRandom = Math_NextRandom() & 1;

    auto pFlameSparks = relive_new FlameSparks(mXPos, mYPos, mResMan, mMap);
    if (pFlameSparks)
    {
        mFlameSparksId = pFlameSparks->mBaseGameObjectId;
    }
}

DoorFlame::~DoorFlame()
{
    auto pFireBackgroundGlow = sObjectIds.Find_Impl(mFireBackgroundGlowId);
    if (pFireBackgroundGlow)
    {
        pFireBackgroundGlow->SetDead(true);
        mFireBackgroundGlowId = Guid{};
    }

    auto pFlameSparks = sObjectIds.Find_Impl(mFlameSparksId);
    if (pFlameSparks)
    {
        pFlameSparks->SetDead(true);
        mFlameSparksId = Guid{};
    }

    VStopAudio();

    mMap.TLV_Reset(mTlvInfo);
}

void DoorFlame::VStopAudio()
{
    if (sFlameControllingTheSoundId.Get() == mBaseGameObjectId)
    {
        sFlameControllingTheSoundId = Guid{};
        SND_Stop_Channels_Mask(mSoundsMask);
    }
}
void DoorFlame::VUpdate()
{
    switch (mState)
    {
        case States::eDisabled_0:
        {
            GetAnimation().SetRender(false);

            auto pFlameSparks = static_cast<FlameSparks*>(sObjectIds.Find_Impl(mFlameSparksId));
            if (pFlameSparks)
            {
                pFlameSparks->mRender = false;
            }

            if (SwitchStates_Get(mSwitchId))
            {
                mState = States::eEnabled_1;
            }

            auto pFireBackgroundGlow = sObjectIds.Find_Impl(mFireBackgroundGlowId);
            if (pFireBackgroundGlow)
            {
                pFireBackgroundGlow->SetDead(true);
                mFireBackgroundGlowId = Guid{};
            }
            break;
        }

        case States::eEnabled_1:
        {
            if (!sFlameControllingTheSoundId.Get().IsValid())
            {
                sFlameControllingTheSoundId = mBaseGameObjectId;
                mSoundsMask = SfxPlayMono(relive::SoundEffects::Fire, 40);
            }

            auto pFireBackgroundGlow = static_cast<FireBackgroundGlow*>(sObjectIds.Find_Impl(mFireBackgroundGlowId));
            if (--mRandom <= 0)
            {
                mRandom = 2;
                if (pFireBackgroundGlow)
                {
                    pFireBackgroundGlow->Calc_Rect();
                }
            }

            GetAnimation().SetRender(true);
            auto pFlameSparks = static_cast<FlameSparks*>(sObjectIds.Find_Impl(mFlameSparksId));
            if (pFlameSparks)
            {
                pFlameSparks->mRender = true;
            }

            if (!SwitchStates_Get(mSwitchId))
            {
                mState = States::eDisabled_0;
            }

            if (!pFireBackgroundGlow)
            {
                pFireBackgroundGlow = relive_new FireBackgroundGlow(mXPos,
                    mYPos + FP_FromInteger(4),
                    FP_FromDouble(0.5),
                    mResMan, mMap);
                if (pFireBackgroundGlow)
                {
                    mFireBackgroundGlowId = pFireBackgroundGlow->mBaseGameObjectId;
                    pFireBackgroundGlow->mRGB = mRGB;
                }
            }
            break;
        }

        default:
            break;
    }

    if (!mMap.Is_Point_In_Current_Camera(
            mCurrentLevel,
            mCurrentPath,
            mXPos,
            mYPos,
            0))
    {
        SetDead(true);
    }
}

void DoorFlame::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    DoorFlameSaveState data = {};
    data.mState = static_cast<s32>(mState);
    data.mRandom = mRandom;
    data.mFireBackgroundGlowId = mFireBackgroundGlowId;
    data.mFlameSparksId = mFlameSparksId;
    if (const FlameSparks* pSparks = static_cast<FlameSparks*>(sObjectIds.Find_Impl(mFlameSparksId)))
    {
        data.mSparksRender = pSparks->mRender;
        data.mSparksStartXPos = pSparks->mStartXPos;
        data.mSparksStartYPos = pSparks->mStartYPos;
        for (s32 i = 0; i < ALIVE_COUNTOF(pSparks->mSparks); i++)
        {
            data.mSparks[i].mX = pSparks->mSparks[i].x;
            data.mSparks[i].mY = pSparks->mSparks[i].y;
            data.mSparks[i].mOffX = pSparks->mSparks[i].field_8_off_x;
            data.mSparks[i].mOffY = pSparks->mSparks[i].field_C_off_y;
            data.mSparks[i].mRandom64 = pSparks->mSparks[i].field_10_random64;
            data.mSparks[i].mVisible = pSparks->mSparks[i].field_12_bVisible;
            data.mSparks[i].mSpriteScale = pSparks->mSparks[i].field_14.mSpriteScale;
            data.mSparks[i].mAnim = pSparks->mSparks[i].field_14.GetSaveState();
        }
    }
    if (const FireBackgroundGlow* pGlow = static_cast<FireBackgroundGlow*>(sObjectIds.Find_Impl(mFireBackgroundGlowId)))
    {
        data.mHasGlow = true;
        data.mGlowXPos = pGlow->field_E4_xPos;
        data.mGlowYPos = pGlow->field_E8_yPos;
        data.mGlowXOff = pGlow->field_EC_xOff;
        data.mGlowYOff = pGlow->field_F0_yOff;
    }
    pSaveBuffer.Write(data);
}

void DoorFlame::RestoreFromSaveState(const DoorFlameSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj)
    {
        return;
    }
    DoorFlame* p = static_cast<DoorFlame*>(pObj);
    p->mState = static_cast<States>(state.mState);
    p->mRandom = state.mRandom;
    p->mFlameSparksId = state.mFlameSparksId;

    if (FlameSparks* pSparks = static_cast<FlameSparks*>(sObjectIds.Find_Impl(p->mFlameSparksId)))
    {
        pSparks->mRender = state.mSparksRender;
        pSparks->mStartXPos = state.mSparksStartXPos;
        pSparks->mStartYPos = state.mSparksStartYPos;
        for (s32 i = 0; i < ALIVE_COUNTOF(pSparks->mSparks); i++)
        {
            pSparks->mSparks[i].x = state.mSparks[i].mX;
            pSparks->mSparks[i].y = state.mSparks[i].mY;
            pSparks->mSparks[i].field_8_off_x = state.mSparks[i].mOffX;
            pSparks->mSparks[i].field_C_off_y = state.mSparks[i].mOffY;
            pSparks->mSparks[i].field_10_random64 = state.mSparks[i].mRandom64;
            pSparks->mSparks[i].field_12_bVisible = state.mSparks[i].mVisible;
            pSparks->mSparks[i].field_14.mSpriteScale = state.mSparks[i].mSpriteScale;
            pSparks->mSparks[i].field_14.RestoreSaveState(state.mSparks[i].mAnim);
        }
    }

    if (state.mHasGlow)
    {
        // Made by the update, with the id it had
        Guid::CreationScope idScope(state.mFireBackgroundGlowId);
        FireBackgroundGlow* pGlow = relive_new FireBackgroundGlow(p->mXPos, p->mYPos + FP_FromInteger(4), FP_FromDouble(0.5), p->mResMan, p->mMap);
        if (pGlow)
        {
            p->mFireBackgroundGlowId = pGlow->mBaseGameObjectId;
            pGlow->field_E4_xPos = state.mGlowXPos;
            pGlow->field_E8_yPos = state.mGlowYPos;
            pGlow->field_EC_xOff = state.mGlowXOff;
            pGlow->field_F0_yOff = state.mGlowYOff;
        }
    }
    else
    {
        p->mFireBackgroundGlowId = Guid{};
    }
}

} // namespace AO
