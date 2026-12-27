#pragma once

#include "BaseGameObject.hpp"
#include "../FixedPoint.hpp"
#include "../Animation.hpp"
#include "BaseGameObject.hpp"
#include "../MapWrapper.hpp"
#include "../Animation.hpp"
#include "../RGB16.hpp"
#include "../SaveStateBase.hpp"

namespace relive {
    class Path_TLV;
}

class Shadow;

// What every animated object made while the game runs (a particle, gibs...) keeps of the part of it that is this
// base class: where it is, how it moves, how it is drawn and where its animation is. Part of the save of the object.
struct AnimatedObjectSaveState final
{
    AnimationSaveState mAnim;
    FP mXPos;
    FP mYPos;
    s16 mCurrentPath;
    s16 mCurrentLevel;
    FP mVelX;
    FP mVelY;
    s16 mRed;
    s16 mGreen;
    s16 mBlue;
    s16 mYOffset;
    s16 mXOffset;
    s16 mScale;
    FP mSpriteScale;
    bool mApplyShadowZoneColour;
    bool mDoPurpleLightEffect;
};

// What every object has in common that its own save doesn't need to carry (and one with no save, e.g. a lever that
// is made again with the camera, can't): how long until it next updates and, for an animated one, what its base class
// holds: where it is, how it moves, how it is drawn and where its animation is. The object is the one with
// SaveStateBase::mObjectId.
struct AnimationStateSaveState final : public SaveStateBase
{
    AnimationStateSaveState()
        : SaveStateBase(ReliveTypes::eAnimationState, sizeof(*this))
    { }
    s32 mUpdateDelay;
    // The flags of BaseGameObject that change while it lives
    bool mUpdatable;
    bool mDrawable;
    bool mCanExplode;
    bool mInteractive;
    bool mSurviveDeathReset;
    bool mUpdateDuringCamSwap;
    bool mCantKill;
    // How many bees are after it
    u32 mChaseCounter;
    AnimatedObjectSaveState mObject;
    bool mDead; // (see BaseGameObject::IsSaved: in Exoddus nothing is after another in that way, so never)
};

enum class CameraPos : s16;
enum class PalId;

enum class Scale : s16
{
    Bg = 0,
    Fg = 1,
};

class BaseAnimatedWithPhysicsGameObject : public BaseGameObject
{
public:
    static void MakeArray();
    static void FreeArray();

    explicit BaseAnimatedWithPhysicsGameObject(s16 resourceArraySize, ResourceManager& resMan, BaseMap& map);
    ~BaseAnimatedWithPhysicsGameObject();

    virtual void VRender(OrderingTable& ot) override;

    virtual PSX_RECT VGetBoundingRect();
    // The box of an object that shows that frame of an animation at that place
    static PSX_RECT BoundingRectAt(const struct PerFrameInfo& frame, FP x, FP y, FP spriteScale, bool flipX = false, bool flipY = false);
    virtual bool VIsObjNearby(FP radius, BaseAnimatedWithPhysicsGameObject* pObj);
    virtual bool VIsObj_GettingNear_On_X(BaseAnimatedWithPhysicsGameObject* pObj);
    virtual bool VIsFacingMe(BaseAnimatedWithPhysicsGameObject* pOther);
    virtual bool VOnSameYLevel(BaseAnimatedWithPhysicsGameObject* pOther);
    virtual void VStackOnObjectsOfType(ReliveTypes typeToFind);
    virtual void VOnAbeInteraction();
    virtual void VOnThrowableHit(BaseGameObject* pFrom);

    // The colour the level gives objects of a class (LevelColours.hpp: "tints" of its level_info.json): set if the level says one, else the object keeps what it was made with.
    // tintClass is a lower case name ("abe", "lift_point"...). SetTintOfLevel takes another level's, for what is made for the level Abe is going into.
    void SetLevelTint(const char* tintClass);
    void SetLevelTintOfLevel(const char* tintClass, EReliveLevelIds level);
    // The palette the level gives objects of a class ("palettes"): PalId::Default if it says none
    PalId LevelPalette(const char* tintClass);

    // Note inlined in AO everywhere
    CameraPos Is_In_Current_Camera();

    void Animation_Init(const AnimResource& res);

    AnimatedObjectSaveState GetAnimatedState();
    // The animation may be another than the one the object starts with, see AnimationSaveState::mAnimId
    void SetAnimatedState(const AnimatedObjectSaveState& state);

protected:
    void DeathSmokeEffect(bool bPlaySound);

    enum class BetweenCamPos : s16
    {
        None_0 = 0,
        Left_1 = 1,
        Right_2 = 2,
    };

    BetweenCamPos BetweenCameras_418500();

public:
    FP mXPos = {};
    FP mYPos = {};
    s16 mCurrentPath = 0;
    EReliveLevelIds mCurrentLevel = EReliveLevelIds::eNone;
    FP mVelX = {};
    FP mVelY = {};

    RGB16 mRGB;
    s16 mYOffset = 0;
    s16 mXOffset = 0;

    bool GetApplyShadowZoneColour() const
    {
        return mApplyShadowZoneColour;
    }

    void SetApplyShadowZoneColour(bool val)
    {
        mApplyShadowZoneColour = val;
    }

    bool GetDoPurpleLightEffect() const
    {
        return mDoPurpleLightEffect;
    }

    void SetDoPurpleLightEffect(bool val)
    {
        mDoPurpleLightEffect = val;
    }

    const Shadow* GetShadow() const
    {
        return mShadow;
    }

    Shadow* GetShadow()
    {
        return mShadow;
    }

    const Scale& GetScale() const
    {
        return mScale;
    }

    void SetScale(Scale val)
    {
        mScale = val;
    }

    const FP& GetSpriteScale() const
    {
        return mSpriteScale;
    }

    void SetSpriteScale(FP val)
    {
        mSpriteScale = val;
    }

    Animation& GetAnimation()
    {
        return mAnim;
    }

    void CreateShadow();

private:
    Animation mAnim = {};
    Scale mScale = Scale::Fg;
    FP mSpriteScale = {};
    bool mApplyShadowZoneColour = false;
    bool mDoPurpleLightEffect = false;
protected:
    Shadow* mShadow = nullptr;
};

extern DynamicArrayT<BaseGameObject>* gObjListDrawables;
