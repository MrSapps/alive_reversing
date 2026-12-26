#pragma once

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"

namespace relive
{
    struct Path_FallingItem;
}

struct FallingItemSaveState final : public SaveStateBase
{
    FallingItemSaveState()
        : SaveStateBase(ReliveTypes::eFallingItem, sizeof(*this))
    { }
    AnimatedObjectSaveState mObject;
    FP mHealth;
    s32 mState;
    s16 mSwitchId;
    s16 mFallInterval;
    s16 mMaxFallingItems;
    s16 mRemainingFallingItems;
    bool mResetSwitchIdAfterUse;
    FP mTlvXPos;
    FP mTlvYPos;
    FP mStartYPos;
    s32 mFallIntervalTimer;
    bool mDoAirStreamSound;
    bool mHitDrillOrMineCar;
    s32 mAirStreamSndChannels;
    s32 mCreatedGnFrame;
    // One that falls out of an explosion set, not out of the map: no camera makes it again, so it is made from this (its theme too)
    bool mFromAnExplosionSet = false;
    char mTheme[48] = {};
};

class FallingItem final : public BaseAliveGameObject
{
public:
    // The id of the TLV it was made from (what the map knows it by; the bot names a stopper by it)
    const Guid& VTlvId() const override
    {
        return mTlvId;
    }
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void RestoreFromSaveState(const FallingItemSaveState& state);
    static void CreateFromSaveState(const FallingItemSaveState& state, ResourceManager& resMan, BaseMap& map);

    FallingItem(relive::Path_FallingItem* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    FallingItem(s32 xpos, s32 ypos, s32 scale, s32 id, s32 fallInterval, s32 numItems, s32 bResetIdAfterUse, const std::string& theme, ResourceManager& resMan, BaseMap& map);
    ~FallingItem();

    void LoadAnimations(const std::string& themeName, const Guid& tlvId);
    virtual std::vector<NotStateMemory> VNotStateMemory() override;
    virtual void VUpdate() override;
    virtual void VScreenChanged() override;
    virtual void VOnThrowableHit(BaseGameObject*) override
    {
        // FallingItem__vnullsub_75
    }

private:
    void SetFromSaveState(const FallingItemSaveState& state);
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
    s16 mSwitchId = 0;
    s16 mFallInterval = 0;
    s16 mMaxFallingItems = 0;
    s16 mRemainingFallingItems = 0;
    bool mResetSwitchIdAfterUse = false;
    FP mTlvXPos = {};
    FP mTlvYPos = {};
    FP mStartYPos = {};
    s32 mFallIntervalTimer = 0;
    bool mDoAirStreamSound = true;
    bool mHitDrillOrMineCar = false; // AE
    std::string mTheme; // of one an explosion set made
    bool mSmashDebris = false; // the theme says it breaks into sticks and an explosion
    s32 mAirStreamSndChannels = 0;
    s32 mCreatedGnFrame = 0;
};
