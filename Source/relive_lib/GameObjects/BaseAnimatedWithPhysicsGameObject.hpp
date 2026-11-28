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
class PathLine;
class CollisionMask;
namespace relive
{
class Path_TLV;
}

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
};

enum class CameraPos : s16;

struct TintEntry
{
    EReliveLevelIds field_0_level;
    u8 field_1_r;
    u8 field_2_g;
    u8 field_3_b;
};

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
    virtual bool VIsObjNearby(FP radius, BaseAnimatedWithPhysicsGameObject* pObj);
    virtual bool VIsObj_GettingNear_On_X(BaseAnimatedWithPhysicsGameObject* pObj);
    virtual bool VIsFacingMe(BaseAnimatedWithPhysicsGameObject* pOther);
    virtual bool VOnSameYLevel(BaseAnimatedWithPhysicsGameObject* pOther);
    virtual void VStackOnObjectsOfType(ReliveTypes typeToFind);
    virtual void VOnAbeInteraction();
    virtual void VOnThrowableHit(BaseGameObject* pFrom);

    // The tables end at the credits entry, not a terminator, so the size is what stops a level that
    // isn't in the table from reading past the end. It gets the last entry.
    template <size_t N>
    void SetTint(const TintEntry (&tintTable)[N], EReliveLevelIds levelId)
    {
        SetTint(tintTable, N, levelId);
    }
    void SetTint(const TintEntry* pTintArray, size_t count, EReliveLevelIds levelId);
    // For a table whose size isn't known here: it must end with an eNone entry, which a level that
    // isn't in the table gets
    void SetTintTerminated(const TintEntry* pTintArray, EReliveLevelIds levelId);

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
    // Spawns where the level says: the bottom centre of the TLV's rectangle (see data_conversion/Placement.hpp, where the floor was found when the level was
    // converted or edited), and looks up the line it stands on there: a ray across the floor near that y, then a short ray across the line it found, so that
    // it sits exactly on the line at its x (a whole number rectangle never shows as a gap on a slope). Returns whether there is a line; *ppLine is set
    // (null if not). The caller does what its type did when it found a floor (its stand motion and so on).
    bool SpawnAtPlacedPosition(const relive::Path_TLV& tlv, const CollisionMask& mask, PathLine** ppLine);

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
