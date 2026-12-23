#pragma once

#include "../relive_lib/GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"

class SerializedObjectData;

namespace relive
{
    struct Path_MeatSaw;
}

namespace AO {

enum class MeatSawStates : s16
{
    eIdle_0 = 0,
    eGoingDown_1 = 1,
    eGoingUp_2 = 2
};

struct MeatSawSaveState final : public SaveStateBase
{
    MeatSawSaveState()
        : SaveStateBase(ReliveTypes::eMeatSaw, sizeof(*this))
    { }
    Guid mTlvId;
    MeatSawStates mState = MeatSawStates::eIdle_0;
    s16 mRenderYOffset = 0;
    s16 mCurrentSpeed = 0;
    bool mAutomaticMeatSawIsDown = false;
    s32 field_F0_switch_value = 0;
    s32 field_F2_switch_value = 0;
    s32 mIdleTimer = 0;
    s32 mSfxTimer = 0;
    s32 mFrameCountForSfx = 0;
    AnimationSaveState mMotorAnim = {};
};

class MeatSaw final : public BaseAnimatedWithPhysicsGameObject
{
public:
    // The id of the TLV it was made from (what the map knows it by; the bot names a stopper by it)
    const Guid& VTlvId() const override
    {
        return mTlvId;
    }
    MeatSaw(relive::Path_MeatSaw* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~MeatSaw();


    virtual void VScreenChanged() override;
    virtual void VUpdate() override;
    virtual void VRender(OrderingTable& ot) override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);

    // For the bot: where it grinds at the offset it is at now (GrindUpObjects' box), how far down of its travel it is,
    // its stroke (0 up and waiting, 1 going down, 2 going up), the speed of this stroke or the next, the frames before
    // the next starts, and the least it then waits up again (MeatSaw::VUpdate's idle choice)
    struct BotView final
    {
        PSX_RECT mRect = {};
        s32 mDown = 0;
        s32 mTravel = 0;
        s32 mPhase = 0;
        s32 mSpeed = 0;
        s32 mPauseLeft = 0;
        s32 mRest = 0;
        bool mWillStart = false;
        // On a stroke: how the strokes after it go, as its switch is now (each start takes the speed and rest of the
        // switch's way then, VUpdate's idle state)
        s32 mNextSpeed = 0;
        s32 mNextRest = 0;
        bool mNextWillStart = false;
        // The switch value it stands still at (an automatic one with no speed the other way), or -1
        s32 mStopValue = -1;
        // An automatic one whose switch picks between its two ways (switch speed and rest, or automatic speed and rest):
        // that switch, the value that gives the way it is not going now, and that way's rest (-1 switch: none)
        s32 mFlipSwitch = -1;
        s32 mFlipValue = 0;
        s32 mFlipRest = 0;
        Guid mTlvId;
    };
    BotView ForBot();

private:
    void LoadAnimations();
    void GrindUpObjects();

    MeatSawStates mState = MeatSawStates::eIdle_0;
    u16 mYTravelDistance = 0;
    s16 mCurrentSpeed = 0;
    s16 mSwitchSpeed = 0;
    s16 mAutomaticSpeed = 0;
    u16 mSwitchId = 0;
    s32 field_F0_switch_value = 0;
    s32 field_F2_switch_value = 0;
    s16 mRenderYOffset = 0;
    s16 mSwitchMinTimeOff = 0;
    s16 mSwitchMaxTimeOff = 0;
    s16 mAutomaticMinTimeOff = 0;
    s16 mAutomaticMaxTimeOff = 0;
    Guid mTlvId;
    s32 mIdleTimer = 0;
    s32 mSfxTimer = 0;
    s32 mFrameCountForSfx = 0;
    Animation mMotorAnim;
    bool mResetOffscreen = false;
    bool mUsesSwitchId = false;
    bool mAutomaticMeatSawIsDown = false;
};


} // namespace AO
