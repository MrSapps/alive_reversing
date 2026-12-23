#pragma once

#include "PlatformBase.hpp"
#include "../SaveStateBase.hpp"

namespace relive
{
    struct Path_TrapDoor;
}

struct TrapDoor_Data final
{
    AnimId mOpen;
    AnimId mClosed;
    AnimId mOpening;
    AnimId mClosing;
};

enum class TrapDoorState
{
    eClosed,
    eOpening,
    eOpen,
    eClosing
};

struct TrapDoorSaveState final : public SaveStateBase
{
    TrapDoorSaveState()
        : SaveStateBase(ReliveTypes::eTrapDoor, sizeof(*this))
    { }
    TrapDoorState mState;
    s32 mOpenTime;
    Guid mTlvId;
    // False for a save from the original game's, which has none of the platform's variables
    bool mPlatformBaseSaved;
    s32 mPlatformBaseCount;
    s16 mPlatformBaseXOffset;
    s16 mPlatformBaseWidthOffset;
    s16 mPlatformBaseYOffset;
    s16 mPlatformBaseHeightOffset;
};

namespace relive
{
    struct Path_TrapDoor;
}

class TrapDoor final : public PlatformBase
{
public:
    TrapDoor(relive::Path_TrapDoor* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~TrapDoor();

    void LoadAnimations(const relive::Path_TrapDoor* pTlv, const Guid& tlvId);

    TrapDoor_Data GetTrapDoorData() const;

    virtual PSX_RECT VGetBoundingRect() override;
    virtual void VScreenChanged() override;
    virtual void VAdd(BaseAliveGameObject* pObj) override;
    virtual void VRemove(BaseAliveGameObject* pObj) override;
    virtual void VRender(OrderingTable& ot) override;
    virtual void VUpdate() override;

    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

    // For the bot: its state, the frames it is held open still, the frames left of the animation it opens or shuts
    // with, its switch and the value it opens at, whether it shuts itself, and its rectangle
    struct BotView final
    {
        TrapDoorState mState = TrapDoorState::eClosed;
        s32 mOpenLeft = 0;
        s32 mAnimLeft = 0;
        s32 mSwitchId = 0;
        s32 mOpensAt = 0;
        bool mSelfClosing = false;
        PSX_RECT mRect = {};
        Guid mTlvId;
    };
    BotView ForBot();

private:
    void Add_To_Collisions_Array();
    void Remove_From_Collisions_Array();
    void Open();
    bool InIndustrialLevel();

private:
    s32 mStayOpenTimeTimer = 0;
    s16 mSwitchId = 0;
    TrapDoorState mState = TrapDoorState::eClosed;
    s16 mStartState = 0;
    s16 mTrapDoorXOffset = 0;
    s16 mStayOpenTime = 0;
    bool mSelfClosing = false;
    FP mTrapDoorX = {};
    FP mTrapDoorY = {};
    PSX_RECT mBoundingRect = {};
};
