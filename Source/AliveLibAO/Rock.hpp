#pragma once

#include "../relive_lib/GameObjects/BaseThrowable.hpp"
#include "../relive_lib/SaveStateBase.hpp"

namespace AO {

struct RockSaveState final : public SaveStateBase
{
    RockSaveState()
        : SaveStateBase(ReliveTypes::eRock, sizeof(*this))
    { }
    s32 mState;
    s16 mBounceCount;
    FP mPreviousXPos;
    FP mPreviousYPos;
    s32 mShimmerTimer;
    s16 mBaseThrowableCount;
    s16 mBaseThrowableDead;
    s32 mPathLineType;
    // Which line it is, for one that has rolled on past its line's end and still goes by it (VUpdate keeps the line
    // as MoveOnLine leaves it): no line is there to find where it is
    s32 mPathLineIdx;
};

class Rock final : public ::BaseThrowable
{
public:
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

    Rock(FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map);
    ~Rock();

    virtual void VPostRestore() override;
    virtual void VUpdate() override;
    virtual void VScreenChanged() override;
    virtual void VThrow(FP velX, FP velY) override;
    virtual bool VCanThrow() override;
    virtual bool VIsFalling() override;
    virtual void VTimeToExplodeRandom() override;

    void InTheAir();
    bool OnCollision(BaseAnimatedWithPhysicsGameObject* pObj);
    void BounceHorizontally( FP hitX, FP hitY );

    virtual bool VOnPlatformIntersection(BaseAnimatedWithPhysicsGameObject* pPlatform) override
    {
        return OnCollision(pPlatform);
    }

    enum class RockStates : s16
    {
        eNone_0 = 0,
        eFallingOutOfRockSack_1 = 1,
        eRolling_2 = 2,
        eOnGround_3 = 3,
        eBouncing_4 = 4,
        eFallingOutOfWorld_5 = 5,
    };
    RockStates mState = RockStates::eNone_0;
    // Only between a restore and VPostRestore: the type of line it was on
    s32 mSavedPathLineType = -1;
    s32 mSavedPathLineIdx = -1;
    PathLine* mPathLine = nullptr;
    s16 mBounceCount = 0;
    FP mPreviousXPos = {};
    FP mPreviousYPos = {};
    s32 mShimmerTimer = 0;
};


} // namespace AO
