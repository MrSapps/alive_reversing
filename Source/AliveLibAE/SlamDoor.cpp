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
        MakeWalls();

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

    RemoveWalls();
}

// The walls at the door's two edges. A door that is shut when it is made has a right wall at its left edge and a left wall at its right edge; one that
// shuts later has them the other way round. That is the original game's, and thrown things bounce off the two at different places.
void SlamDoor::MakeWalls()
{
    const bool fullScale = GetSpriteScale() == FP_FromInteger(1);
    const eLineTypes wallLeft = fullScale ? eLineTypes::eWallLeft_1 : eLineTypes::eBackgroundWallLeft_5;
    const eLineTypes wallRight = fullScale ? eLineTypes::eWallRight_2 : eLineTypes::eBackgroundWallRight_6;
    const s16 top = FP_GetExponent(FP_FromInteger(mCollisionY) - (FP_FromInteger(80) * GetSpriteScale()));
    const s16 rightX = FP_GetExponent(FP_FromInteger(mCollisionX) + ScaleToGridSize(GetSpriteScale()));

    mCollisionLine1 = gCollisions->Add_Dynamic_Collision_Line(mCollisionX, top, mCollisionX, mCollisionY, mShutInPlay ? wallLeft : wallRight);
    mCollisionLine2 = gCollisions->Add_Dynamic_Collision_Line(rightX, top, rightX, mCollisionY, mShutInPlay ? wallRight : wallLeft);
}

void SlamDoor::RemoveWalls()
{
    if (mCollisionLine1)
    {
        Rect_Clear(&mCollisionLine1->mRect);
        mCollisionLine1 = nullptr;
    }

    if (mCollisionLine2)
    {
        Rect_Clear(&mCollisionLine2->mRect);
        mCollisionLine2 = nullptr;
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

            mShutInPlay = true;
            MakeWalls();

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
            RemoveWalls();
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
    if (pSaveState->mStateSaved)
    {
        // The constructor went by the switch as it is now: the door may not have followed it yet when it was saved
        pSlamDoor->RemoveWalls();
        pSlamDoor->mClosed = pSaveState->mClosed;
        pSlamDoor->mLastFrame = pSaveState->mLastFrame;
        pSlamDoor->mShutInPlay = pSaveState->mShutInPlay;
        if (pSlamDoor->mClosed)
        {
            pSlamDoor->MakeWalls();
        }
    }
    pSlamDoor->GetAnimation().RestoreSaveState(pSaveState->mAnim);
}
