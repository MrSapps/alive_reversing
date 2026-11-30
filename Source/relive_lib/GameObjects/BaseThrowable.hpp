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

// Makes a throwable of that type (null for a type the game has none of)
BaseThrowable* Make_Throwable(PathThrowable type, FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map);

// What a sack, a bone bag or a boom machine gives: the path's throwable (path.json), or its own kind where the path has none
PathThrowable SackThrowable(const BaseMap& map, PathThrowable ownKind);

extern bool gInfiniteThrowables; // AE
