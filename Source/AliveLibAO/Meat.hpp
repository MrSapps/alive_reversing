#pragma once

#include "../relive_lib/GameObjects/BaseThrowable.hpp"
#include "../relive_lib/GameObjects/ThrowStep.hpp"
#include "../relive_lib/SaveStateBase.hpp"

namespace AO {

struct MeatSaveState final : public SaveStateBase
{
    MeatSaveState()
        : SaveStateBase(ReliveTypes::eMeat, sizeof(*this))
    { }
    s16 mState;
    FP mPreviousXPos;
    FP mPreviousYPos;
    s32 mShimmerTimer;
    s32 mDeadTimer;
    s16 mBaseThrowableCount;
    s16 mBaseThrowableDead;
    s32 mPathLineType;
    // Its place among the lines plus 1 (0: not known, as in an older save), which a raycast from where it lies may miss or answer with another line
    s32 mPathLineIdx;
};

class Meat final : public ::BaseThrowable
{
public:
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

    Meat(FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map);
    ~Meat();

    virtual void VScreenChanged() override;
    virtual void VThrow(FP velX, FP velY) override;
    virtual bool VCanThrow() override;
    virtual bool VCanEatMe();
    virtual bool VIsFalling() override;
    virtual void VTimeToExplodeRandom() override;
    virtual void VPostRestore() override;
    virtual void VUpdate() override;
    virtual void VOnTrapDoorOpen() override;
    virtual s16 VGetCount() override;

    bool VOnPlatformIntersection(BaseAnimatedWithPhysicsGameObject* pPlatform) override
    {
        return OnCollision(pPlatform);
    }

public:
    // What one frame of meat in the air does, with the map's raycasts handed in (the game's InTheAir runs it, and so does the
    // bot's Throws::Fly)
    struct StepResult final
    {
        // It came down on a floor and stays
        bool mLanded = false;
        // It came off a wall (a sound is made)
        bool mBounced = false;
        // It met a wall: the line it hit is let go
        bool mLeavesTheLine = false;
    };
    static StepResult StepInTheAir(ThrowBody& body, FP scale, ThrowMap& map);

private:
    void InTheAir();
    void AddToPlatform();
    bool OnCollision(BaseAnimatedWithPhysicsGameObject* pObj);

private:
    s16 mState = 0; // TODO: enum - we can probably use the AE enum
    FP mPreviousXPos = {};
    FP mPreviousYPos = {};
    s32 mShimmerTimer = 0;
    s32 mDeadTimer = 0;

public:
    // Only between a restore and VPostRestore: the type of line it was on
    s32 mSavedPathLineType = -1;
    s32 mSavedPathLineIdx = -1;
    PathLine* mPathLine = nullptr;
};


} // namespace AO
