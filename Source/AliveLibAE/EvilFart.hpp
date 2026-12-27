#pragma once

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"

enum class EReliveLevelIds : s16;

enum class FartStates : s16
{
    eIdle_0 = 0,
    eFlying_1 = 1,
    eDechanting_2 = 2
};

struct EvilFartSaveState final : public SaveStateBase
{
    EvilFartSaveState()
        : SaveStateBase(ReliveTypes::eEvilFart, sizeof(*this))
    { }
    s16 mRed;
    s16 mGreen;
    s16 mBlue;
    s16 mCurrentPath;
    EReliveLevelIds mCurrentLevel;
    FP mXPos;
    FP mYPos;
    FP mVelX;
    FP mVelY;
    FP mSpriteScale;
    s16 mCurrentFrame;
    s16 mFrameChangeCounter;
    s8 mAnimRender;
    s8 mDrawable;
    EReliveLevelIds mAbeLevel;
    s16 mAbePath;
    s16 mAbeCamera;
    bool mControlled;
    bool mFartExploded;
    s16 mPossessedAliveTimer;
    FartStates mState;
    s16 field_32_padding;
    s32 mUnpossessionTimer;
    s32 mBackToAbeTimer;
    bool mPossessed;
};

class EvilFart final : public BaseAliveGameObject
{
public:
    EvilFart(ResourceManager& resMan, BaseMap& map);

    virtual void VUpdate() override;
    virtual bool VTakeDamage(BaseGameObject* pFrom) override;
    virtual void VPossessed() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;

    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);

    // Read only, for the bot: the frames until it goes off by itself, and whether it has gone off
    s32 FramesLeft() const
    {
        return mPossessedAliveTimer;
    }
    bool Exploded() const
    {
        return mFartExploded;
    }
    // The height its tests for walls and floors go from (VUpdate): it is drawn under that point
    FP HitY() const
    {
        return mYPos - (GetSpriteScale() * FP_FromInteger(54));
    }

private:
    void InputControlFart();
    void ResetFartColour();
    void CalculateFartColour();
    void BlowUp();

private:
    bool mFartExploded = false;
    bool mPossessed = false;
    s16 mPossessedAliveTimer = 0;
    s16 mAbePath = 0;
    EReliveLevelIds mAbeLevel = EReliveLevelIds::eNone;
    s16 mAbeCamera = 0;

public:
    FartStates mState = FartStates::eIdle_0;

private:
    s32 mUnpossessionTimer = 0;
    s32 mBackToAbeTimer = 0;
    s32 mSoundChannels = 0;
};
