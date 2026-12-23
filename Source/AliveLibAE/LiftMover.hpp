#pragma once

#include "../relive_lib/GameObjects/BaseGameObject.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/SaveStateBase.hpp"

namespace relive
{
    struct Path_LiftMover;
}

class LiftPoint;

enum class LiftMoverStates : s16
{
    eInactive_0 = 0,
    eStartMovingDown_1 = 1,
    eMovingDown_2 = 2,
    eStartMovingUp_3 = 3,
    eMovingUp_4 = 4,
    eMovingDone_5 = 5,
};

struct LiftMoverSaveState final : public SaveStateBase
{
    LiftMoverSaveState()
        : SaveStateBase(ReliveTypes::eLiftMover, sizeof(*this))
    { }
    Guid mTlvId;
    LiftMoverStates mState;
    // False for a save from the original game's, which finds its lift again when it first updates
    bool mTargetSaved;
    bool mMoving;
    Guid mTargetLiftId;
    // Reversed when the lift turns round at the end of its track. False for a save without it (the original game's, an
    // older one of ours), which keeps the speed of its TLV
    bool mLiftSpeedSaved;
    FP mLiftSpeed;
};

class LiftMover final : public BaseGameObject
{
public:
    LiftMover(relive::Path_LiftMover* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~LiftMover();

    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);
    
    virtual void VUpdate() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;

private:
    LiftPoint* GetLiftPoint();

private:
    s16 mLiftMoverSwitchId = 0;
    s16 mTargetLiftPointId = 0;
    Guid mTlvId;
    Guid mTargetLiftId;
    FP mLiftSpeed = {};
    LiftMoverStates mState = LiftMoverStates::eInactive_0;
    bool mMoving = false;
};
