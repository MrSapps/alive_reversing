#pragma once

#include "BaseThrowable.hpp"
#include "ThrowStep.hpp"
#include "../SaveStateBase.hpp"

enum class GrenadeStates : s16
{
    eFallingToBeCollected_0 = 0,
    eWaitToBeCollected_1 = 1,
    eDoesNothing_2 = 2,
    eCountingDown_3 = 3,
    eFalling_4 = 4,
    eHitGround_5 = 5,
    eWaitForExplodeEnd_6 = 6,
    eExploded_7 = 7,
    eDoesNothing_8 = 8,
    eFallingBlowUpOnGround_9 = 9,
};

enum eLineTypes : s16;

struct GrenadeSaveState final : public SaveStateBase
{
    GrenadeSaveState()
        : SaveStateBase(ReliveTypes::eGrenade, sizeof(*this))
    { }
    Guid mTlvInfo;
    FP mXPos;
    FP mYPos;
    FP mVelX;
    FP mVelY;
    FP mSpriteScale;
    s16 mCurrentPath;
    EReliveLevelIds mCurrentLevel;
    bool mRender;
    bool mDrawable;
    bool mLoop;
    bool mInteractive;
    bool mExplodeNow;
    bool mBlowUpOnCollision;
    Guid mPlatformId;
    eLineTypes mCollisionLineType;
    s16 mThrowableCount;
    GrenadeStates mState;
    s16 mBounceCount;
    s16 mExplodeCountdown;
    FP mPreviousXPos;
    FP mPreviousYPos;
    s16 mBaseThrowableDead;
    Guid mGrenadeOwnerId;
    Guid mExplosionId;
};

class Grenade final : public BaseThrowable
{
public:
    // The frames a grenade counts down from before it goes off (from the start of its throw: Abe holds it first)
    static constexpr s32 kExplodeCountdown = 90;
    Grenade(FP xpos, FP ypos, s16 numGrenades, bool bBlowUpOnCollision, BaseGameObject* pOwner, ResourceManager& resMan, BaseMap& map);
    ~Grenade();

    virtual void VScreenChanged() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    virtual void VUpdate() override;
    virtual void VPostRestore() override;
    virtual void VOnTrapDoorOpen() override;
    virtual void VThrow(FP velX, FP velY) override;
    virtual bool VCanThrow() override;
    virtual bool VIsFalling() override;
    virtual void VTimeToExplodeRandom() override;

    // It is thrown and goes off by itself, or does so now
    bool WillGoOff() const
    {
        return mState == GrenadeStates::eCountingDown_3 || mState == GrenadeStates::eFalling_4 || mState == GrenadeStates::eHitGround_5 || mState == GrenadeStates::eWaitForExplodeEnd_6 || mState == GrenadeStates::eFallingBlowUpOnGround_9;
    }

    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);

    virtual bool VOnPlatformIntersection(BaseAnimatedWithPhysicsGameObject* pPlatform) override
    {
        if (mDoBounceOff)
        {
            return OnCollision_BounceOff(pPlatform);
        }
        else
        {
            return OnCollision_InstantExplode(pPlatform);
        }
    }

    // What one frame of a grenade in the air does, with the map's raycasts handed in: the game's InTheAir runs it, and so does
    // the bot's Throws::Fly over the map it has read
    struct StepResult final
    {
        // It is over a death drop
        bool mDied = false;
        // It came down on a floor too slowly to bounce: it comes to rest (it is not put on the floor: the slide does that)
        bool mRests = false;
        // (AE) it came up under a floor and was sent back down
        bool mBouncedUp = false;
        // Off a floor at half the speed both ways
        bool mBouncedOffFloor = false;
        // A grenade that goes off when it touches a floor (the one a mine's blast sends) did
        bool mExplodeNow = false;
        // Off a wall at half the speed
        bool mBouncedOffWall = false;
    };
    // ao: AO's grenade goes over the gap between screens and flies up through floors; AE's comes back off them
    static StepResult StepInTheAir(ThrowBody& body, bool ao, bool blowUpOnFloorTouch, ThrowMap& map);
    // What it does to a thing it hits (OnCollision_BounceOff): put back where it was and sent back along at half the speed if
    // within 12 of a side of the thing, else put back and sent back up or down at half the speed
    static void BounceOff(ThrowBody& body, const ThrowBox& box);

private:
    bool InTheAir(bool blowUpOnFloorTouch);
    void Init(FP xpos, FP ypos);
    void BlowUp(bool bSmallExplosion);
    bool TimeToBlowUp();
    void AddToPlatform();
    bool OnCollision_BounceOff(BaseGameObject* pHit);
    bool OnCollision_InstantExplode(BaseGameObject* pHit);


private:
    Guid mExplosionId;
    GrenadeStates mState = GrenadeStates::eFallingToBeCollected_0;
    s16 mExplodeCountdown = 0;
    s16 mBounceCount = 0;
    FP mPreviousXPos = {};
    FP mPreviousYPos = {};
    bool mBlowUpOnCollision = false;
    bool mExplodeNow = false;
    // Who threw it: by its id, as it may be gone while the grenade still falls
    Guid mGrenadeOwnerId;
    const BaseGameObject* Thrower() const;
    bool mDoBounceOff = false;
};
