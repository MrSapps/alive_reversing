#pragma once

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/AnimResources.hpp"
#include "../relive_lib/SaveStateBase.hpp"

class SerializedObjectData;

namespace relive {
struct Path_FallingItem;
}

namespace AO {

struct FallingItem_Data final
{
    AnimId mFallingAnimId;
    AnimId mWaitingAnimId;
};

struct FallingItemSaveState final : public SaveStateBase
{
    FallingItemSaveState()
        : SaveStateBase(ReliveTypes::eRockSpawner, sizeof(*this))
    { }
    FP mXPos = {};
    FP mYPos = {};
    FP mVelX = {};
    FP mVelY = {};
    s16 mCurrentPath = 0;
    EReliveLevelIds mCurrentLevel = EReliveLevelIds::eNone;
    FP mSpriteScale = {};
    Scale mScale = Scale::Fg;
    Guid mTlvId;
    s16 mState = 0;
    u16 mSwitchId = 0;
    s16 mFallInterval = 0;
    s16 mMaxFallingItems = 0;
    s16 mRemainingFallingItems = 0;
    bool mResetSwitchIdAfterUse = false;
    FP mTlvXPos = {};
    FP mTlvYPos = {};
    FP mStartYPos = {};
    s32 mFallIntervalTimer = 0;
    bool mDoAirStreamSound = false;
    s32 mAirStreamSndChannels = 0;
    s32 mCreatedGnFrame = 0;
};

class FallingItem final : public ::BaseAliveGameObject
{
public:
    // The id of the TLV it was made from (what the map knows it by; the bot names a stopper by it)
    const Guid& VTlvId() const override
    {
        return mTlvId;
    }
    virtual std::vector<NotStateMemory> VNotStateMemory() override;
    FallingItem(relive::Path_FallingItem* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~FallingItem();

    void LoadAnimations(const relive::Path_FallingItem* pTlv, const Guid& tlvId);
    virtual void VUpdate() override;
    virtual void VScreenChanged() override;
    virtual void VOnThrowableHit(BaseGameObject* pFrom) override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);

    void DamageHitItems();

private:
    enum class State : s16
    {
        eWaitForIdEnable_0 = 0,
        eGoWaitForDelay_1 = 1,
        eWaitForFallDelay_2 = 2,
        eFalling_3 = 3,
        eSmashed_4 = 4
    };

public:
    Guid mTlvId;
    State mState = State::eWaitForIdEnable_0;
    u16 mSwitchId = 0;
    s16 mFallInterval = 0;
    s16 mMaxFallingItems = 0;
    s16 mRemainingFallingItems = 0;
    bool mResetSwitchIdAfterUse = false;
    FP mTlvXPos = {};
    FP mTlvYPos = {};
    FP mStartYPos = {};
    s32 mFallIntervalTimer = 0;
    bool mDoAirStreamSound = false;
    s32 mAirStreamSndChannels = 0;
    s32 mCreatedGnFrame = 0;
};

} // namespace AO
