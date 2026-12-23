#pragma once

#include "BaseAliveGameObject.hpp"
#include "../PathInfoTypes.hpp"

// NOTE: This base type must exist but seems to have been decimated by the compiler, so this contains pure virtuals for
// non common virtuals, and virtuals for common virtuals.
class BaseThrowable : public BaseAliveGameObject
{
public:
    BaseThrowable(ResourceManager& resMan, BaseMap& map);

    // New virtuals for throwables
    virtual void VThrow(FP velX, FP velY) = 0;
    virtual bool VCanThrow() = 0;
    virtual bool VIsFalling() = 0;
    virtual void VTimeToExplodeRandom() = 0;

    virtual s16 VGetCount();
    virtual void VToDead();
    virtual void VOnAbeInteraction() override;

    void BaseAddToPlatform();

protected:
    s16 mBaseThrowableCount = 0;
    s16 mBaseThrowableDead = 0;
};

// The speed Abe's throw gives a throwable out of his hand, per direction (his mThrowDirection: 0 and 2 to 5 by the keys held, standing or crouched; AE has nine
// entries, AO six). Both games' Abe read this one table (AE's Animation_OnFrame_Abe, AO's Abe_OnFrame), and so does the bot's ThrowArc.
struct ThrowVelocity final
{
    s32 mX;
    s32 mY;
};
inline constexpr ThrowVelocity kThrowVelocities[9] = {
    {3, -14},
    {10, -10},
    {15, -8},
    {10, 3},
    {10, -4},
    {4, -3},
    {0, 0},
    {0, 0},
    {0, 0}};
// What is added to a throwable's speed down each frame it is in the air: 1 for them all but AE's rock
inline constexpr s32 kThrowableGravity = 1;
inline constexpr f64 kRockGravityAe = 1.01;

// Makes a throwable of that type (null for a type the game has none of)
BaseThrowable* Make_Throwable(PathThrowable type, FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map);

// What a sack, a bone bag or a boom machine gives: the path's throwable (path.json), or its own kind where the path has none
PathThrowable SackThrowable(const BaseMap& map, PathThrowable ownKind);

extern bool gInfiniteThrowables; // AE
