#include "stdafx.h"
#include "TrapDoor.hpp"
#include "../Function.hpp"
#include "../Collisions.hpp"
#include "../Events.hpp"
#include "../SwitchStates.hpp"
#include "Sfx.hpp"
#include "../ObjectIds.hpp"
#include "../MapWrapper.hpp"
#include "../../AliveLibAE/QuikSave.hpp"
#include "../GameType.hpp"
#include "../../AliveLibAE/Path.hpp"
#include "BaseMap.hpp"

static const TintEntry sTrapDoorTints[16] = {
    {EReliveLevelIds::eMenu, 127u, 127u, 127u},
    {EReliveLevelIds::eMines, 127u, 127u, 127u},
    {EReliveLevelIds::eNecrum, 127u, 127u, 127u},
    {EReliveLevelIds::eMudomoVault, 127u, 127u, 127u},
    {EReliveLevelIds::eMudancheeVault, 127u, 127u, 127u},
    {EReliveLevelIds::eFeeCoDepot, 127u, 127u, 127u},
    {EReliveLevelIds::eBarracks, 127u, 127u, 127u},
    {EReliveLevelIds::eMudancheeVault_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBonewerkz, 127u, 127u, 127u},
    {EReliveLevelIds::eBrewery, 127u, 127u, 127u},
    {EReliveLevelIds::eBrewery_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eMudomoVault_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBarracks_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eBonewerkz_Ender, 127u, 127u, 127u},
    {EReliveLevelIds::eCredits, 127u, 127u, 127u}};

void TrapDoor::LoadAnimations(const relive::Path_TrapDoor* pTlv, const Guid& tlvId)
{
    const std::string& theme = mResMan.ResolveTheme(ThemedType::eTrapDoor, pTlv->mTheme, "Trap door", tlvId).mImages;
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::TrapDoor_Themed_Open, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::TrapDoor_Themed_Closed, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::TrapDoor_Themed_Opening, theme));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::TrapDoor_Themed_Closing, theme));
}

TrapDoor_Data TrapDoor::GetTrapDoorData() const
{
    return {AnimId::TrapDoor_Themed_Open, AnimId::TrapDoor_Themed_Closed, AnimId::TrapDoor_Themed_Opening, AnimId::TrapDoor_Themed_Closing};
}

TrapDoor::TrapDoor(relive::Path_TrapDoor* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : PlatformBase(resMan, map)
{
    SetType(ReliveTypes::eTrapDoor);
    mBaseGameObjectTlvInfo = tlvId;

    LoadAnimations(pTlv, tlvId);

    mSwitchId = pTlv->mSwitchId;
    mStartState = pTlv->mStartState;

    // TODO: Set AO mStayOpenTime to 20 during conversion and remove this
    if (GetGameType() == GameType::eAo)
    {
        mStayOpenTime = 20;
    }
    else
    {
        mStayOpenTime = pTlv->mStayOpenTime;
    }

    AnimId animId = AnimId::None;
    if (mStartState == SwitchStates_Get(pTlv->mSwitchId))
    {
        mState = TrapDoorState::eOpen;
        animId = GetTrapDoorData().mOpen;
    }
    else
    {
        mState = TrapDoorState::eClosed;
        animId = GetTrapDoorData().mClosed;
    }

    mSelfClosing = pTlv->mSelfClosing;
    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        SetSpriteScale(FP_FromDouble(0.5));
        SetScale(Scale::Bg);
    }
    else
    {
        SetSpriteScale(FP_FromInteger(1));
        SetScale(Scale::Fg);
    }

    AddDynamicCollision(
        GetTrapDoorData().mClosed,
        pTlv,
        tlvId);

    if (GetSpriteScale() == FP_FromInteger(1))
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_Shadow_26);
    }
    else
    {
        GetAnimation().SetRenderLayer(Layer::eLayer_Shadow_Half_7);
        mPlatformBaseCollisionLine->mLineType = eLineTypes::eBackgroundDynamicCollision_36;
    }

    mTrapDoorX = FP_FromInteger(pTlv->mTopLeftX);
    mTrapDoorY = FP_FromInteger(pTlv->mTopLeftY);

    GetAnimation().Set_Animation_Data(GetAnimRes(animId));

    if (pTlv->mDirection == relive::reliveXDirection::eRight)
    {
        GetAnimation().SetFlipX(true);
    }

    mPlatformBaseXOffset = FP_GetExponent(FP_FromInteger(pTlv->mTopLeftX) - mXPos);
    mPlatformBaseWidthOffset = FP_GetExponent(FP_FromInteger(pTlv->mBottomRightX) - mXPos);
    mTrapDoorXOffset = pTlv->mXOff;

    if (mState == TrapDoorState::eOpen)
    {
        Open();
    }

    mBoundingRect.x = pTlv->mTopLeftX;
    mBoundingRect.y = pTlv->mTopLeftY;

    mBoundingRect.w = pTlv->mBottomRightX;
    mBoundingRect.h = pTlv->mBottomRightY;

    if (GetGameType() == GameType::eAe)
    {
        SetTint(sTrapDoorTints, mMap.mCurrentLevel);
        SetDoPurpleLightEffect(true);
    }
}

void TrapDoor::VRender(OrderingTable& ot)
{
    mXPos += FP_FromInteger(mTrapDoorXOffset);
    BaseAnimatedWithPhysicsGameObject::VRender(ot);
    mXPos -= FP_FromInteger(mTrapDoorXOffset);
}

void TrapDoor::VRemove(BaseAliveGameObject* pObj)
{
    PlatformBase::VRemove(pObj);
}

void TrapDoor::VAdd(BaseAliveGameObject* pObj)
{
    PlatformBase::VAdd(pObj);
}

void TrapDoor::VScreenChanged()
{
    if (mMap.LevelChanged() || mMap.PathChanged())
    {
        SetDead(true);
        if (mSelfClosing)
        {
            SwitchStates_Set(mSwitchId, mStartState == 0);
        }
    }
}

PSX_RECT TrapDoor::VGetBoundingRect()
{
    return mBoundingRect;
}

TrapDoor::~TrapDoor()
{
    mMap.TLV_Reset(mPlatformBaseTlvInfo);
}

void TrapDoor::Open()
{
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj)
        {
            break;
        }

        // Find alive objects.
        if (pObj->GetIsBaseAliveGameObject())
        {
            // That are on this trap door.
            auto pAliveObj = static_cast<BaseAliveGameObject*>(pObj);
            if (sObjectIds.Find_Impl(pAliveObj->BaseAliveGameObject_PlatformId) == this)
            {
                pAliveObj->VOnTrapDoorOpen();

                // Clear their collision line if they are on this trap door that has opened.
                if (mPlatformBaseCollisionLine == pAliveObj->BaseAliveGameObjectCollisionLine)
                {
                    pAliveObj->BaseAliveGameObjectCollisionLine = nullptr;
                }
            }
        }
    }

    Remove_From_Collisions_Array();
}

void TrapDoor::Remove_From_Collisions_Array()
{
    Rect_Clear(&mPlatformBaseCollisionLine->mRect);
    mPlatformBaseCollisionLine = nullptr;
    PlatformBase::Platforms().Remove_Item(this);
}

bool TrapDoor::InIndustrialLevel()
{
    return mMap.mCurrentLevel == EReliveLevelIds::eMines ||
           mMap.mCurrentLevel == EReliveLevelIds::eBonewerkz ||
           mMap.mCurrentLevel == EReliveLevelIds::eBonewerkz_Ender ||
           mMap.mCurrentLevel == EReliveLevelIds::eFeeCoDepot ||
           mMap.mCurrentLevel == EReliveLevelIds::eFeeCoDepot_Ender ||
           mMap.mCurrentLevel == EReliveLevelIds::eBarracks ||
           mMap.mCurrentLevel == EReliveLevelIds::eBarracks_Ender ||
           mMap.mCurrentLevel == EReliveLevelIds::eBrewery ||
           mMap.mCurrentLevel == EReliveLevelIds::eBrewery_Ender ||
           mMap.mCurrentLevel == EReliveLevelIds::eRuptureFarms ||
           mMap.mCurrentLevel == EReliveLevelIds::eBoardRoom ||
           mMap.mCurrentLevel == EReliveLevelIds::eRuptureFarmsReturn;
}

void TrapDoor::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    const CameraPos direction = mMap.GetDirection(mCurrentLevel, mCurrentPath, mTrapDoorX, mTrapDoorY);

    switch (mState)
    {
    case TrapDoorState::eClosed:
        if (SwitchStates_Get(mSwitchId) == mStartState)
        {
            Open();
            mState = TrapDoorState::eOpening;
            GetAnimation().Set_Animation_Data(GetAnimRes(GetTrapDoorData().mOpening));

            if (GetGameType() == GameType::eAo)
            {
                SFX_Play_Camera(relive::SoundEffects::Trapdoor, 70, direction);
            }

            if (InIndustrialLevel())
            {
                SFX_Play_Camera(relive::SoundEffects::IndustrialTrigger, 45, direction);
                SFX_Play_Camera(relive::SoundEffects::IndustrialNoise1, 90, direction);
            }
        }
        break;

    case TrapDoorState::eOpening:
        if (GetAnimation().GetIsLastFrame())
        {
            if (GetGameType() == GameType::eAe)
            {
                SFX_Play_Camera(relive::SoundEffects::TrapdoorOpen, 70, direction);
            }
            mState = TrapDoorState::eOpen;
            mStayOpenTimeTimer = mStayOpenTime;
        }
        break;

    case TrapDoorState::eOpen:
        mStayOpenTimeTimer--;
        if ((mSelfClosing && mStayOpenTimeTimer <= 0) || SwitchStates_Get(mSwitchId) != mStartState)
        {
            GetAnimation().Set_Animation_Data(GetAnimRes(GetTrapDoorData().mClosing));

            mState = TrapDoorState::eClosing;

            if (GetGameType() == GameType::eAo)
            {
                SFX_Play_Camera(relive::SoundEffects::Trapdoor, 70, direction);
            }

            if (InIndustrialLevel())
            {
                SFX_Play_Camera(relive::SoundEffects::IndustrialNoise3, 60, direction);
                SFX_Play_Camera(relive::SoundEffects::IndustrialNoise2, 90, direction);
            }
        }
        break;

    case TrapDoorState::eClosing:
        if (GetAnimation().GetIsLastFrame())
        {
            if (GetGameType() == GameType::eAe)
            {
                SFX_Play_Camera(relive::SoundEffects::TrapdoorClose, 70, direction);
            }
            Add_To_Collisions_Array();
            mState = TrapDoorState::eClosed;
            SwitchStates_Set(mSwitchId, mStartState == 0);
        }
        break;

    default:
        return;
    }
}

void TrapDoor::Add_To_Collisions_Array()
{
    mPlatformBaseCollisionLine = gCollisions->Add_Dynamic_Collision_Line(
        mBoundingRect.x,
        mBoundingRect.y,
        mBoundingRect.w,
        mBoundingRect.y,
        eLineTypes::eDynamicCollision_32);

    if (GetSpriteScale() != FP_FromInteger(1))
    {
        mPlatformBaseCollisionLine->mLineType = eLineTypes::eBackgroundDynamicCollision_36;
    }

    PlatformBase::Platforms().Push_Back(this);
}

void TrapDoor::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pData.ReadTmpPtr<TrapDoorSaveState>();
    auto pTlv = map.TLV_From_Offset_Lvl_Cam(pState->mTlvId).GetTlv<relive::Path_TrapDoor>();

    auto pTrapDoor = relive_new TrapDoor(pTlv, pState->mTlvId, resMan, map);
    if (pTrapDoor)
    {
        pTrapDoor->mStayOpenTimeTimer = pState->mOpenTime;
        pTrapDoor->mState = pState->mState;

        // The line to stand on is there when it is closed, whatever the switches made the new one
        if (pState->mState == TrapDoorState::eClosed)
        {
            if (!pTrapDoor->mPlatformBaseCollisionLine)
            {
                pTrapDoor->Add_To_Collisions_Array();
            }
        }
        else if (pTrapDoor->mPlatformBaseCollisionLine)
        {
            if (pState->mState == TrapDoorState::eClosing || pState->mState == TrapDoorState::eOpening)
            {
                pTrapDoor->Open();
            }
            else
            {
                pTrapDoor->Remove_From_Collisions_Array();
            }
        }

        if (pState->mPlatformBaseSaved)
        {
            pTrapDoor->mPlatformBaseCount = pState->mPlatformBaseCount;
            pTrapDoor->mPlatformBaseXOffset = pState->mPlatformBaseXOffset;
            pTrapDoor->mPlatformBaseWidthOffset = pState->mPlatformBaseWidthOffset;
            pTrapDoor->mPlatformBaseYOffset = pState->mPlatformBaseYOffset;
            pTrapDoor->mPlatformBaseHeightOffset = pState->mPlatformBaseHeightOffset;
        }
    }
}

void TrapDoor::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    TrapDoorSaveState data = {};

    data.mType = ReliveTypes::eTrapDoor;
    data.mOpenTime = mStayOpenTimeTimer;
    data.mState = mState;
    data.mTlvId = mPlatformBaseTlvInfo;
    data.mPlatformBaseSaved = true;
    data.mPlatformBaseCount = mPlatformBaseCount;
    data.mPlatformBaseXOffset = mPlatformBaseXOffset;
    data.mPlatformBaseWidthOffset = mPlatformBaseWidthOffset;
    data.mPlatformBaseYOffset = mPlatformBaseYOffset;
    data.mPlatformBaseHeightOffset = mPlatformBaseHeightOffset;
    pSaveBuffer.Write(data);
}
