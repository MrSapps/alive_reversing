#pragma once

#include "../relive_lib/GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "../relive_lib/SaveStateBase.hpp"
#include "../relive_lib/DrillMotion.hpp"

enum class DrillStates : s16
{
    eRestartCycle_0 = 0,
    eGoingDown_1 = 1,
    eGoingUp_2 = 2,
};

struct DrillSaveState final : public SaveStateBase
{
    DrillSaveState()
        : SaveStateBase(ReliveTypes::eDrill, sizeof(*this))
    { }
    Guid mDrillTlvId;
    s32 mOffTimer;
    DrillStates mState;
    FP mXYOff;
    // Made from the switch the moment it was loaded; false for a save without it
    bool mToggleStartStateSaved = false;
    bool mToggleStartState_StartOn = false;
    // The stroke it is in; false for a save without it, which goes on at the on speed
    bool mStrokeSaved = false;
    bool mStrokeOnOffSpeed = false;
    s32 mStrokeSpeedRaw = 0;
};

class Drill final : public ::BaseAnimatedWithPhysicsGameObject
{
public:
    Drill(relive::Path_Drill* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~Drill();

    void LoadAnimations();
    virtual void VUpdate() override;
    virtual void VRender(OrderingTable& ot) override;
    virtual std::vector<NotStateMemory> VNotStateMemory() override;
    virtual void VScreenChanged() override;
    virtual void VStopAudio() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;

    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

    // Where it is in its stroke, for the bot. Parked it hurts nothing; out and back it kills what its rectangle
    // (KillRect) touches.
    enum class Stroke
    {
        eParked,
        eOut,  // the offset shrinks to 0
        eBack, // the offset grows to Travel(), then it parks
    };
    Stroke GetStroke() const;
    // Whether it starts another stroke once its pause is over, as the switch is now
    bool WillStart() const;
    // The speed of the stroke it is in, or of the next one when parked
    FP StrokeSpeed() const;
    FP Offset() const
    {
        FP offset = {};
        offset.fpValue = mMotion.OffsetRaw();
        return offset;
    }
    s32 Travel() const
    {
        return mMotion.Distance();
    }
    // Frames until a parked one may start
    s32 PauseLeft() const;
    // The frames it stays parked at least after each stroke from now on, as the switch is now
    s32 RestAfter() const;
    relive::Path_Drill::DrillDirection Direction() const
    {
        return static_cast<relive::Path_Drill::DrillDirection>(mMotion.GetDirection());
    }
    PSX_RECT KillRect();
    const Guid& TlvId() const
    {
        return mTlvInfo;
    }
    const Guid& VTlvId() const override
    {
        return mTlvInfo;
    }

private:
    static DrillMotion MakeMotion(const relive::Path_Drill& tlv);
    void EmitSparks();
    s16 DamageTouchingObjects();

private:
    // Where the drill is along its stroke and when the strokes start, turn and end: DrillMotion (the editor previews the same one). The object does what touches the world.
    DrillMotion mMotion;
    s16 mDrillSwitchId = 0;
    Guid mTlvInfo;
    s32 mAudioChannelsMask = 0;
};
