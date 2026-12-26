#pragma once

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"

namespace relive
{
    struct Path_SlapLock;
}

enum class SlapLockStates : s16
{
    eShaking_0 = 0,
    eIdle_1 = 1,
    eSlapped_2 = 2,
    eBroken_3 = 3,
    eEmitInvisibilityPowerupRing_4 = 4,
    eFlickerHero_5 = 5,
    eGiveInvisibilityFromFlicker_6 = 6,
    eGiveInvisibility_7 = 7,
};

struct SlapLockSaveState final : public SaveStateBase
{
    SlapLockSaveState()
        : SaveStateBase(ReliveTypes::eSlapLock, sizeof(*this))
    { }
    s16 mAnimRender;
    Guid mTlvInfo;
    s8 mTlvState;
    s8 padding;
    SlapLockStates mState;
    s32 mTimer1;
    Guid mAbilityRingId;
    s32 mShinyParticleTimer;
    bool mHasGhost;
    Guid mPossessionFlickerId;
};

class SlapLock final : public BaseAliveGameObject
{
public:
    SlapLock(relive::Path_SlapLock* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~SlapLock();

    void LoadAnimations();

    virtual void VUpdate() override;
    
    virtual void VScreenChanged() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    virtual bool VTakeDamage(BaseGameObject* pFrom) override;

    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);

    // The power to be unseen is on its way to Abe (he gets it even if he leaves the screen now)
    bool GivesPower() const
    {
        return mState == SlapLockStates::eFlickerHero_5 || mState == SlapLockStates::eGiveInvisibilityFromFlicker_6 || mState == SlapLockStates::eGiveInvisibility_7;
    }

    // Not slapped yet
    bool Intact() const
    {
        return mState == SlapLockStates::eShaking_0 || mState == SlapLockStates::eIdle_1;
    }

private:
    void GiveInvisibility();
    void SetInvisibilityTarget();

private:
    TlvIterator mSlapLockTlv = TlvIterator::Invalid();
    Guid mTlvInfo;
    SlapLockStates mState = SlapLockStates::eShaking_0;
    s32 mTimer1 = 0;
    bool mHasGhost = false;
    Guid mAbilityRingId;
    Guid mPossessionFlickerId;
    s32 mShinyParticleTimer = 0;
};
