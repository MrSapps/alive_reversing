#include "stdafx.h"
#include "ThrowableCarry.hpp"
#include "../ResourceManager.hpp"
#include "../AnimResources.hpp"

PathThrowable ThrowableCarry::TypeOf(ReliveTypes objectType)
{
    switch (objectType)
    {
        case ReliveTypes::eRock:
            return PathThrowable::eRock;
        case ReliveTypes::eMeat:
            return PathThrowable::eMeat;
        case ReliveTypes::eBone:
            return PathThrowable::eBone;
        case ReliveTypes::eGrenade:
            return PathThrowable::eGrenade;
        default:
            return PathThrowable::eNone;
    }
}

void ThrowableCarry::PendResources(ResourceManager& resMan, PathThrowable type)
{
    // The items load their own picture when they are made (LoadAnimation), so this only makes it ready before the first throw
    switch (type)
    {
        case PathThrowable::eRock:
            resMan.PendAnimation(AnimId::Rock);
            break;
        case PathThrowable::eMeat:
            resMan.PendAnimation(AnimId::Meat);
            break;
        case PathThrowable::eBone:
            resMan.PendAnimation(AnimId::Bone);
            break;
        case PathThrowable::eGrenade:
            resMan.PendAnimation(AnimId::Grenade);
            break;
        default:
            break;
    }
}
