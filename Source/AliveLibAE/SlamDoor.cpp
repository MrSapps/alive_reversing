#include "stdafx.h"
#include "SlamDoor.hpp"
#include "../relive_lib/ObjectInit/SlamDoorInit.hpp"
#include "../relive_lib/Function.hpp"
#include "stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Events.hpp"
#include "Sfx.hpp"
#include "../relive_lib/Grid.hpp"
#include "Map.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/Collisions.hpp"
#include "QuikSave.hpp"

struct SlamDoor_Data final
{
    s32 field_0_frameTableOffset;
    s32 field_4_ppRes;
    s32 field_8_frameTableOffset;
    s16 field_C_maxH;
    s16 field_E_maxW;
};



void SlamDoor::LoadAnimations(const relive::Path_SlamDoor* pTlv, const Guid& tlvId)
{
    const std::string& theme = mResMan.ResolveTheme(ThemedType::eSlamDoor, pTlv->mTheme, "Slam door", tlvId).mImages;
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::SlamDoor_Themed_Closing, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::SlamDoor_Themed_Closed, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::SlamDoor_Themed_Opening, theme));
}

SlamDoor::SlamDoor(relive::Path_SlamDoor* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseAliveGameObject(0, resMan, map)
{
    LoadAnimations(pTlv, tlvId);

    mBaseGameObjectTlvInfo = tlvId; // todo: check this
    SetCanExplode(true);

    mSwitchId = pTlv->mSwitchId;

    mOpen = !pTlv->mStartClosed;
    mSlamDoorFlipY = pTlv->mFlipY;
    mDelete = pTlv->mDelete;


    Animation_Init(GetAnimRes(AnimId::SlamDoor_Themed_Opening));

    SetType(ReliveTypes::eSlamDoor);

    // Where a slam door is and the floor it is on is SlamDoorInit's
    const SlamDoorInit::Result init = SlamDoorInit::Run(*pTlv, Placement::Game::eAe, {}, gCollisions->Lines());
    mXPos = FP_FromInteger(init.mStanding.mX);
    mYPos = FP_FromInteger(pTlv->mTopLeftY);
    mTlvInfo = tlvId;

    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_Half_6);
        SetScale(Scale::Bg);
    }
    else
    {
        SetSpriteScale(FP_FromDouble(1.0));
        GetAnimation().SetRenderLayer(Layer::eLayer_BeforeShadow_25);
        SetScale(Scale::Fg);
    }

    if (mSlamDoorFlipY)
    {
        GetAnimation().SetFlipY(true);
        mYOffset = FP_GetExponent(GetSpriteScale() * FP_FromDouble(-68.0));
    }

    s32 switchState = SwitchStates_Get(mSwitchId);
    s32 bitIsOpen = static_cast<s32>(mOpen);

    if (switchState == bitIsOpen)
    {
        mClosed = true;
    }
    else
    {
        mClosed = false;
    }

    SetLevelTint("slam_door");

    BaseAliveGameObjectCollisionLine = init.mStanding.mFound ? &gCollisions->mCollisionArray[init.mStanding.mLineIndex] : nullptr;
    if (init.mStanding.mFound)
    {
        mYPos = FP_FromRaw(init.mStanding.mYFixed);
    }

    if (GetAnimation().GetFlipX())
    {
        mCollisionX = FP_GetExponent((ScaleToGridSize(GetSpriteScale()) / FP_FromDouble(2.0)) + FP_FromInteger(FP_GetExponent(mXPos)));
    }
    else
    {
        mCollisionX = FP_GetExponent(FP_FromInteger(FP_GetExponent(mXPos)) - (ScaleToGridSize(GetSpriteScale()) / FP_FromDouble(2.0)));
    }

    mCollisionY = FP_GetExponent(mYPos);

    if (mClosed)
    {
        MakeWalls(false);

        GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::SlamDoor_Themed_Closed));
    }
    else
    {
        GetAnimation().SetRender(false);
        mCollisionLine1 = 0;
        mCollisionLine2 = 0;
    }

    mLastFrame = true;
    SetDoPurpleLightEffect(true);
}

SlamDoor::~SlamDoor()
{
    if (!mDelete || mClosed)
    {
        mMap.TLV_Reset(mTlvInfo);
    }

    TakeWallsAway();
}

void SlamDoor::MakeWalls(bool inPlay)
{
    const bool full = GetSpriteScale() == FP_FromInteger(1);
    const eLineTypes left = full ? eLineTypes::eWallLeft_1 : eLineTypes::eBackgroundWallLeft_5;
    const eLineTypes right = full ? eLineTypes::eWallRight_2 : eLineTypes::eBackgroundWallRight_6;
    const s32 top = FP_GetExponent(FP_FromInteger(mCollisionY) - (FP_FromInteger(80) * GetSpriteScale()));
    const s32 farX = FP_GetExponent(ScaleToGridSize(GetSpriteScale()) + FP_FromInteger(mCollisionX));
    mCollisionLine1 = gCollisions->Add_Dynamic_Collision_Line(mCollisionX, top, mCollisionX, mCollisionY, inPlay ? left : right);
    mCollisionLine2 = gCollisions->Add_Dynamic_Collision_Line(farX, top, farX, mCollisionY, inPlay ? right : left);
    mShutInPlay = inPlay;
}

void SlamDoor::TakeWallsAway()
{
    for (PathLine** pLine : {&mCollisionLine1, &mCollisionLine2})
    {
        if (*pLine)
        {
            Rect_Clear(&(*pLine)->mRect);
            *pLine = nullptr;
        }
    }
}

void SlamDoor::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    const bool stateUnchanged = SwitchStates_Get(mSwitchId) == static_cast<s32>(mOpen);
    if (!mClosed)
    {
        if (GetAnimation().GetIsLastFrame())
        {
            if (GetAnimation().GetRender())
            {
                GetAnimation().SetRender(false);

                if (mDelete)
                {
                    SetDead(true);
                }
                SFX_Play_Pitch(relive::SoundEffects::DoorEffect, 100, 900);
                SFX_Play_Pitch(relive::SoundEffects::DoorEffect, 100, -100);
                mLastFrame = true;
            }
        }
    }

    if (mClosed)
    {
        if (GetAnimation().GetIsLastFrame())
        {
            if (!mLastFrame)
            {
                mLastFrame = true;
                SFX_Play_Pitch(relive::SoundEffects::DoorEffect, 100, 900);
                SFX_Play_Pitch(relive::SoundEffects::DoorEffect, 100, -100);
            }
        }
    }

    if (stateUnchanged != mClosed)
    {
        mLastFrame = false;
        mClosed = !mClosed;

        if (stateUnchanged)
        {
            GetAnimation().SetRender(true);

            GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::SlamDoor_Themed_Opening));

            MakeWalls(true);

            PSX_RECT bRect = VGetBoundingRect();

            if (mSlamDoorFlipY)
            {
                bRect.y += FP_GetExponent(FP_FromInteger(-110) * GetSpriteScale());
                bRect.h += FP_GetExponent(FP_FromInteger(-110) * GetSpriteScale());
            }

            for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
            {
                auto pObj = gBaseAliveGameObjects->ItemAt(i);
                if (!pObj)
                {
                    break;
                }
                if (pObj->GetAnimation().GetRender())
                {
                    if (pObj->Type() != ReliveTypes::eSlamDoor)
                    {
                        PSX_RECT bObjRect = pObj->VGetBoundingRect();

                        // Some hack that prevents Abe getting knocked back when rolling or falling near a closing slam door
                        bObjRect.x += 3;

                        if (bRect.Overlaps(bObjRect) && pObj->GetSpriteScale() == GetSpriteScale())
                        {
                            ClearInsideSlamDoor(pObj, bRect.x, bRect.w);
                        }
                    }
                }
            }
        }
        else
        {
            GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::SlamDoor_Themed_Closing));
            TakeWallsAway();
        }
    }

    if (mClosed)
    {
        PSX_RECT bRect = VGetBoundingRect();

        if (mSlamDoorFlipY)
        {
            bRect.y += FP_GetExponent(FP_FromInteger(-110) * GetSpriteScale());
            bRect.h += FP_GetExponent(FP_FromInteger(-110) * GetSpriteScale()) - FP_GetExponent(FP_FromInteger(20) * GetSpriteScale());
        }

        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            auto pObj = gBaseAliveGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }

            if (pObj->GetAnimation().GetRender())
            {
                if (pObj->Type() != ReliveTypes::eSlamDoor && pObj->Type() != ReliveTypes::eGrenade)
                {
                    const PSX_RECT bObjRect = pObj->VGetBoundingRect();

                    if (FP_GetExponent(pObj->mXPos) > bRect.x && FP_GetExponent(pObj->mXPos) < bRect.w && bRect.Overlaps(bObjRect))
                    {
                        if (pObj->GetSpriteScale() == GetSpriteScale() || (pObj->Type() == ReliveTypes::eSlog && GetSpriteScale() == FP_FromInteger(1)))
                        {
                            ClearInsideSlamDoor(pObj, bRect.x, bRect.w);
                        }
                    }
                }
            }
        }
    }

    SetCanExplode(GetAnimation().GetRender()); // wot?
}

void SlamDoor::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    SlamDoorSaveState data = {};

    data.mType = ReliveTypes::eSlamDoor;
    data.mTlvInfo = mTlvInfo;
    data.mAnim = GetAnimation().GetSaveState();
    data.mStateSaved = true;
    data.mClosed = mClosed;
    data.mLastFrame = mLastFrame;
    data.mShutInPlay = mShutInPlay;

    pSaveBuffer.Write(data);
}

void SlamDoor::ClearInsideSlamDoor(BaseAliveGameObject* pObj, s16 xPosition, s16 width)
{
    if (FP_GetExponent(pObj->mXPos) - xPosition >= width - FP_GetExponent(pObj->mXPos))
    {
        pObj->mXPos = (ScaleToGridSize(GetSpriteScale()) * FP_FromDouble(0.5)) + FP_FromDouble(1.0) + pObj->mXPos;
    }
    else
    {
        pObj->mXPos = pObj->mXPos - (ScaleToGridSize(GetSpriteScale()) * FP_FromDouble(0.5));
    }

    if (pObj->Type() == ReliveTypes::eRingOrLiftMud || pObj->Type() == ReliveTypes::eMudokon || pObj->Type() == ReliveTypes::eAbe)
    {
        pObj->VTakeDamage(this);
    }

    if (pObj->Type() == ReliveTypes::eBone)
    {
        pObj->mVelY = FP_FromInteger(-7);
        pObj->mVelX = -pObj->mVelX;
    }
}

void SlamDoor::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const auto pSaveState = pData.ReadTmpPtr<SlamDoorSaveState>();

    auto pSlamDoor = relive_new SlamDoor(static_cast<relive::Path_SlamDoor*>(map.TLV_From_Offset_Lvl_Cam(pSaveState->mTlvInfo).GetTlv()), pSaveState->mTlvInfo, resMan, map);
    pSlamDoor->GetAnimation().RestoreSaveState(pSaveState->mAnim);
    if (pSaveState->mStateSaved)
    {
        // (its switch may have turned since its last update: it is still to shut or to open)
        pSlamDoor->TakeWallsAway();
        pSlamDoor->mClosed = pSaveState->mClosed;
        pSlamDoor->mLastFrame = pSaveState->mLastFrame;
        pSlamDoor->mShutInPlay = pSaveState->mShutInPlay;
        if (pSaveState->mClosed)
        {
            pSlamDoor->MakeWalls(pSaveState->mShutInPlay);
        }
    }
}
