#include "stdafx.h"
#include "../WorldStatic.hpp"
#include "Dove.hpp"
#include "../Sound/Midi.hpp"
#include "Math.hpp"
#include "../Events.hpp"
#include "Sfx.hpp"
#include "../Grid.hpp"
#include "../MapWrapper.hpp"
#include "../FixedPoint.hpp"
#include "../ObjectInit/BirdPortalInit.hpp"
#include "../../AliveLibAO/Midi.hpp"
#include "../GameType.hpp"
#include "ScreenManager.hpp"
#include "BaseAliveGameObject.hpp"
#include "BaseMap.hpp"
#include "../SerializedObjectData.hpp"
#include <algorithm>
#include <vector>

static bool bTheOneControllingTheMusic = false;
static DynamicArrayT<Dove> gDovesArray{10};
static WorldStatic<s32> sAbePortalTimer("Dove.sAbePortalTimer", 0);
static WorldStatic<s16> sAbePortalWidth("Dove.sAbePortalWidth", 0);
static WorldStatic<s16> sAbePortalDirection("Dove.sAbePortalDirection", 0);

void Dove::LoadAnimations()
{
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Dove_Flying));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::Dove_Idle));
}

static inline void PlayAmbientSeq()
{
    if (GetGameType() == GameType::eAo)
    {
        SND_SEQ_PlaySeq(AO::SeqId::Unknown_24, 0, 1);
    }
    else
    {
        SND_SEQ_PlaySeq(::SeqId::NecrumAmbient2_17, 0, 1);
    }
}

static inline void StopAmbientSeq()
{
    if (GetGameType() == GameType::eAo)
    {
        SND_SEQ_Stop(AO::SeqId::Unknown_24);
    }
    else
    {
        SND_SEQ_Stop(SeqId::NecrumAmbient2_17);
    }
}

Dove::Dove(AnimId animId, const Guid& tlvId, FP scale, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map),
    mDoveState(State::eOnGround_0),
    mKeepInGlobalArray(false),
    mTlvInfo(tlvId)
{
    SetType(ReliveTypes::eDove);

    LoadAnimations();
    Animation_Init(GetAnimRes(animId));

    GetAnimation().SetSemiTrans(false);

    gDovesArray.Push_Back(this);

    GetAnimation().SetSpriteScale(scale);
    SetSpriteScale(scale);
    if (scale == FP_FromInteger(1))
    {
        SetScale(Scale::Fg);
        GetAnimation().SetRenderLayer(Layer::eLayer_27);
    }
    else
    {
        SetScale(Scale::Bg);
        GetAnimation().SetRenderLayer(Layer::eLayer_8);
    }

    mVelX = FP_FromInteger(Math_NextRandom() / 12 - 11);
    GetAnimation().SetFlipX(mVelX < FP_FromInteger(0));

    mVelY = FP_FromInteger(-4 - (Math_NextRandom() % 4));
    GetAnimation().SetFrame(Math_NextRandom() % 8);

    SetLevelTint("dove");

    if (bTheOneControllingTheMusic)
    {
        return;
    }

    PlayAmbientSeq();
    bTheOneControllingTheMusic = true;
}

Dove::Dove(AnimId animId, FP xpos, FP ypos, FP scale, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map),
    mDoveState(State::eFlyAway_1),
    mKeepInGlobalArray(true),
    mTlvInfo({})
{
    SetType(ReliveTypes::eDove);

    mLoadedAnims.push_back(mResMan.LoadAnimation(animId));
    Animation_Init(GetAnimRes(animId));

    GetAnimation().SetSemiTrans(false);
    GetAnimation().SetSpriteScale(scale);
    SetSpriteScale(scale);

    if (scale == FP_FromInteger(1))
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_27);
    }
    else
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_8);
    }

    mVelX = FP_FromInteger(Math_NextRandom() / 12 - 11);
    GetAnimation().SetFlipX(mVelX < FP_FromInteger(0));

    mVelY = FP_FromInteger(-4 - (Math_NextRandom() % 4));

    mXPos = xpos;
    mYPos = ypos;

    // TODO: factor out
    s32 rndVal = GetGameType() == GameType::eAo ? 8 : 7;

    GetAnimation().SetFrame(Math_NextRandom() % rndVal);

    SetLevelTint("dove");

    if (bTheOneControllingTheMusic)
    {
        return;
    }
    PlayAmbientSeq();
    bTheOneControllingTheMusic = true;
}

Dove::~Dove()
{
    if (!mKeepInGlobalArray)
    {
        gDovesArray.Remove_Item(this);
        if (mTlvInfo.IsValid())
        {
            mMap.TLV_Reset(mTlvInfo);
        }
    }

    if (bTheOneControllingTheMusic)
    {
        StopAmbientSeq();
        bTheOneControllingTheMusic = false;
    }
}

void Dove::AsAlmostACircle(FP xpos, FP ypos, u8 angle)
{
    AsACircle(xpos, ypos, angle);
    mDoveState = State::eAlmostACircle_4;
}

void Dove::AsACircle(FP xpos, FP ypos, u8 angle)
{
    mJoinX = xpos;
    mJoinY = ypos;
    mAngle = angle;
    mDoveState = State::eCircle_3;
}

void Dove::AsJoin(FP xpos, FP ypos)
{
    mJoinX = xpos;
    mJoinY = ypos;
    mDoveState = State::eJoin_2;
    mJoinDeadTimer = MakeTimer(47);
}

void Dove::FlyAway(bool spookedInstantly)
{
    if (mDoveState != State::eFlyAway_1)
    {
        mDoveState = State::eFlyAway_1;
        if (spookedInstantly)
        {
            mFlyAwayCounter = -1;
        }
        else
        {
            // extra delay before flying away
            mFlyAwayCounter = -10 - Math_NextRandom() % 10;
        }
    }
}

static WorldStatic<bool> sExtraSeqStarted("Dove.sExtraSeqStarted", false);

void Dove::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (!bTheOneControllingTheMusic)
    {
        PlayAmbientSeq();
        bTheOneControllingTheMusic = true;
    }

    switch (mDoveState)
    {
        case State::eOnGround_0:
            if (EventGet(Event::kEventSpeaking))
            {
                Dove::All_FlyAway(false); // something is speaking, leg it
            }

            if (EventGet(Event::kEventNoise))
            {
                if (GetGameType() == GameType::eAo)
                {
                    if (FP_GetExponent(FP_Abs(mXPos - sControlledCharacter->mXPos)) < 100)
                    {
                        Dove::All_FlyAway(false);
                    }
                }
                else
                {
                    // player getting near
                    if (VIsObjNearby(ScaleToGridSize(GetSpriteScale()) * FP_FromInteger(2), sControlledCharacter))
                    {
                        Dove::All_FlyAway(true);
                    }
                    if (VIsObjNearby(ScaleToGridSize(GetSpriteScale()) * FP_FromInteger(4), sControlledCharacter))
                    {
                        // noise is too near, leg it
                        Dove::All_FlyAway(false);
                    }
                }
            }
            break;

        case State::eFlyAway_1:
            mFlyAwayCounter++;
            if (mFlyAwayCounter == 0)
            {
                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::Dove_Flying));
                if (!sExtraSeqStarted)
                {
                    sExtraSeqStarted = true;
                    SfxPlayMono(relive::SoundEffects::Dove, 0);
                }
            }

            if (mFlyAwayCounter > 0)
            {
                mXPos += mVelX;
                mYPos += mVelY;
            }

            mVelY = (mVelY * FP_FromDouble(1.03));
            mVelX = (mVelX * FP_FromDouble(1.03));

            if (mFlyAwayCounter >= (25 - (Math_NextRandom() % 8)))
            {
                mFlyAwayCounter += (Math_NextRandom() % 8) - 25;
                mVelX = -mVelX;
            }

            GetAnimation().SetFlipX(mVelX < FP_FromInteger(0));
            break;

        case State::eJoin_2:
        {
            if (static_cast<s32>(sGnFrame) > mJoinDeadTimer)
            {
                SetDead(true);
            }

            const FP xOff = GetAnimation().GetFlipX() ? FP_FromInteger(4) : FP_FromInteger(-4);
            mVelX = (xOff + mJoinX - mXPos) / FP_FromInteger(8);
            mVelY = (mJoinY - mYPos) / FP_FromInteger(8);
            mXPos += mVelX;
            mYPos += mVelY;
        }
            return;

        case State::eCircle_3:
            mAngle += 4;

            // Spin around this point
            {
                const FixedSpotRaw ring = BirdPortalInit::RingPosition(mJoinX.fpValue, mJoinY.fpValue, GetSpriteScale().fpValue, mAngle, BirdPortalInit::kRingWidth);
                mXPos = FP_FromRaw(ring.mXRaw);
                mYPos = FP_FromRaw(ring.mYRaw);
            }
            return;

        case State::eAlmostACircle_4:
            if (sAbePortalTimer != static_cast<s32>(sGnFrame))
            {
                // increase or decrease the width of the Abe portal
                sAbePortalTimer = sGnFrame;
                sAbePortalWidth += sAbePortalDirection;

                if (sAbePortalWidth == 0)
                {
                    // expanding
                    sAbePortalDirection = 1;
                }
                else if (sAbePortalWidth == 30)
                {
                    // contracting
                    sAbePortalDirection = -1;
                }
            }
            mAngle += 4;
            {
                const FixedSpotRaw ring = BirdPortalInit::RingPosition(mJoinX.fpValue, mJoinY.fpValue, GetSpriteScale().fpValue, mAngle, static_cast<s32>(sAbePortalWidth));
                mXPos = FP_FromRaw(ring.mXRaw);
                mYPos = FP_FromRaw(ring.mYRaw);
            }
            return;

        default:
            break;
    }

    if (GetGameType() == GameType::eAo)
    {
        const s32 doveScreenYPos = FP_GetExponent(FP_Abs(mYPos - gScreenManager->mCamPos->y));
        if (doveScreenYPos > gScreenManager->mCamYOff)
        {
            SetDead(true);
        }

        const s32 doveScreenXPos = FP_GetExponent(FP_Abs(mXPos - gScreenManager->mCamPos->x));
        if (doveScreenXPos > gScreenManager->mCamXOff)
        {
            SetDead(true);
        }
    }
    else
    {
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
}

void Dove::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    DoveSaveState data = {};

    data.mBaseTlvId = mBaseGameObjectTlvInfo;
    data.mTlvInfo = mTlvInfo;
    data.mXPos = mXPos;
    data.mYPos = mYPos;
    data.mVelX = mVelX;
    data.mVelY = mVelY;
    data.mSpriteScale = GetSpriteScale();
    data.mJoinX = mJoinX;
    data.mJoinY = mJoinY;
    data.mCurrentPath = mCurrentPath;
    data.mCurrentLevel = mCurrentLevel;
    data.mAnimId = static_cast<s32>(GetAnimation().mAnimRes.mId);
    data.mAnim = GetAnimation().GetSaveState();
    data.mKeepInGlobalArray = mKeepInGlobalArray;
    data.mFlyAwayCounter = mFlyAwayCounter;
    data.mDoveState = static_cast<s16>(mDoveState);
    data.mJoinDeadTimer = mJoinDeadTimer;
    data.mAngle = mAngle;
    data.mAbePortalTimer = sAbePortalTimer;
    data.mAbePortalWidth = sAbePortalWidth;
    data.mAbePortalDirection = sAbePortalDirection;
    data.mListIndex = -1;
    for (s32 i = 0; i < gDovesArray.Size(); i++)
    {
        if (gDovesArray.ItemAt(i) == this)
        {
            data.mListIndex = static_cast<s16>(i);
        }
    }

    pSaveBuffer.Write(data);
}

void Dove::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pData.ReadTmpPtr<DoveSaveState>();

    // The constructors roll random numbers for the dove, all overwritten below. (The generator is put
    // back once every object is made.)
    Dove* pDove = nullptr;
    if (pState->mKeepInGlobalArray)
    {
        pDove = relive_new Dove(static_cast<AnimId>(pState->mAnimId), pState->mXPos, pState->mYPos, pState->mSpriteScale, resMan, map);
    }
    else
    {
        // Made as idle on the ground, then given the animation it had
        pDove = relive_new Dove(AnimId::Dove_Idle, pState->mTlvInfo, pState->mSpriteScale, resMan, map);
        if (static_cast<AnimId>(pState->mAnimId) != AnimId::Dove_Idle)
        {
            pDove->GetAnimation().Set_Animation_Data(pDove->GetAnimRes(static_cast<AnimId>(pState->mAnimId)));
        }
    }

    pDove->mBaseGameObjectTlvInfo = pState->mBaseTlvId;
    pDove->mTlvInfo = pState->mTlvInfo;

    pDove->mXPos = pState->mXPos;
    pDove->mYPos = pState->mYPos;
    pDove->mVelX = pState->mVelX;
    pDove->mVelY = pState->mVelY;
    pDove->mCurrentPath = pState->mCurrentPath;
    pDove->mCurrentLevel = pState->mCurrentLevel;

    pDove->GetAnimation().RestoreSaveState(pState->mAnim);

    pDove->mFlyAwayCounter = pState->mFlyAwayCounter;
    pDove->mDoveState = static_cast<State>(pState->mDoveState);
    pDove->mJoinX = pState->mJoinX;
    pDove->mJoinY = pState->mJoinY;
    pDove->mJoinDeadTimer = pState->mJoinDeadTimer;
    pDove->mAngle = pState->mAngle;
    sAbePortalTimer = pState->mAbePortalTimer;
    sAbePortalWidth = pState->mAbePortalWidth;
    sAbePortalDirection = pState->mAbePortalDirection;
    pDove->mRestoredListIndex = pState->mListIndex;
}

void Dove::ReorderList()
{
    std::vector<Dove*> doves;
    for (s32 i = 0; i < gDovesArray.Size(); i++)
    {
        doves.push_back(gDovesArray.ItemAt(i));
    }
    // (the ones that no index is known of stay behind the others, in the order they were made)
    std::stable_sort(doves.begin(), doves.end(), [](const Dove* pLeft, const Dove* pRight) { return static_cast<u16>(pLeft->mRestoredListIndex) < static_cast<u16>(pRight->mRestoredListIndex); });
    for (s32 i = 0; i < gDovesArray.Size(); i++)
    {
        gDovesArray.SetAt(i, doves[static_cast<std::size_t>(i)]);
        doves[static_cast<std::size_t>(i)]->mRestoredListIndex = -1;
    }
}

void Dove::All_FlyAway(bool spookedInstantly)
{
    for (s32 i = 0; i < gDovesArray.Size(); i++)
    {
        Dove* pDove = gDovesArray.ItemAt(i);
        if (!pDove)
        {
            break;
        }

        pDove->FlyAway(spookedInstantly);
    }

    sExtraSeqStarted = false;
    if (bTheOneControllingTheMusic)
    {
        StopAmbientSeq();
        bTheOneControllingTheMusic = false;
    }
}
