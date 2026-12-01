#pragma once

#include "../PathInfoTypes.hpp"
#include "../ObjectTypes.hpp"

class ResourceManager;

// What Abe carries: the type goes with the count (which Abe owns), so he can still throw what he has after walking into a path whose throwable is another,
// can't pick up another type while he carries one, and takes the type of the first thing he picks up when he carries none.
// The path's throwable (path.json "throwable", BaseMap::mThrowable) is only what a sack, bone bag or boom machine gives, and what he throws when no type is known
// (infinite throwables, the automation's give_throwables, a save from before the type was kept).
struct ThrowableCarry final
{
    PathThrowable mType = PathThrowable::eNone;

    // What he throws now
    PathThrowable ThrowType(s32 count, PathThrowable pathType) const
    {
        return (count > 0 && mType != PathThrowable::eNone) ? mType : pathType;
    }

    // Whether he can pick up a throwable of that type: he carries none, or only that type (a carried count with no type known is the path's)
    bool CanPickUp(s32 count, PathThrowable itemType, PathThrowable pathType) const
    {
        return count <= 0 || ThrowType(count, pathType) == itemType;
    }

    // Call with the count before the item's count is added
    void OnPickedUp(s32 countBefore, PathThrowable itemType, PathThrowable pathType)
    {
        if (countBefore <= 0)
        {
            mType = itemType;
        }
        else if (mType == PathThrowable::eNone)
        {
            mType = pathType;
        }
    }

    // Abe says his angry word when he is refused (a throwable of another type than the one he carries is under him and he tries to take it), once for each attempt: the
    // attempt is the time the pickup button is held (or the one crouch that tries). Sound only (no Mudokon is told, no motion changes), see DATA_DRIVEN.md 15.9
    bool mRefusalSaid = false;
    // Call each time a refusal is found: true the first time of an attempt, when he says it
    bool ShouldSayRefusal()
    {
        if (mRefusalSaid)
        {
            return false;
        }
        mRefusalSaid = true;
        return true;
    }
    // Call every frame the pickup button is not held: the next refusal is a new attempt
    void OnPickupButtonReleased()
    {
        mRefusalSaid = false;
    }

    // The type of a throwable object, none for anything else
    static PathThrowable TypeOf(ReliveTypes objectType);

    // Loads what a throwable of that type needs (through the resource manager's pend, as a sack does)
    static void PendResources(ResourceManager& resMan, PathThrowable type);
};
