#include "stdafx.h"
#include "BaseThrowable.hpp"
#include "../Function.hpp"
#include "../../AliveLibAO/Rock.hpp"
#include "../../AliveLibAO/Meat.hpp"
#include "../../AliveLibAE/Bone.hpp"
#include "Grenade.hpp"
#include "../../AliveLibAE/Rock.hpp"
#include "../../AliveLibAE/Meat.hpp"
#include "../Collisions.hpp"
#include "PlatformBase.hpp"
#include "../MapWrapper.hpp"
#include "../GameType.hpp"
#include "BaseMap.hpp"

bool gInfiniteThrowables = false;

static BaseThrowable* Make_Throwable_AO(PathThrowable type, FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map)
{
    switch (type)
    {
        case PathThrowable::eGrenade:
            return relive_new Grenade(xpos, ypos, count, false, nullptr, resMan, map);
        case PathThrowable::eMeat:
            return relive_new AO::Meat(xpos, ypos, count, resMan, map);
        case PathThrowable::eRock:
            return relive_new AO::Rock(xpos, ypos, count, resMan, map);
        default:
            return nullptr;
    }
}

static BaseThrowable* Make_Throwable_AE(PathThrowable type, FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map)
{
    switch (type)
    {
        case PathThrowable::eBone:
            return relive_new Bone(xpos, ypos, count, resMan, map);
        case PathThrowable::eGrenade:
            return relive_new Grenade(xpos, ypos, count, false, nullptr, resMan, map);
        case PathThrowable::eMeat:
            return relive_new Meat(xpos, ypos, count, resMan, map);
        case PathThrowable::eRock:
            return relive_new Rock(xpos, ypos, count, resMan, map);
        default:
            return nullptr;
    }
}

BaseThrowable* Make_Throwable(PathThrowable type, FP xpos, FP ypos, s16 count, ResourceManager& resMan, BaseMap& map)
{
    if (GetGameType() == GameType::eAo)
    {
        return Make_Throwable_AO(type, xpos, ypos, count, resMan, map);
    }
    else
    {
        return Make_Throwable_AE(type, xpos, ypos, count, resMan, map);
    }
}

PathThrowable SackThrowable(const BaseMap& map, PathThrowable ownKind)
{
    return map.mThrowable != PathThrowable::eNone ? map.mThrowable : ownKind;
}

BaseThrowable::BaseThrowable(ResourceManager& resMan, BaseMap& map)
    : BaseAliveGameObject(0, resMan, map)
{
}

void BaseThrowable::BaseAddToPlatform()
{
    FP hitX = {};
    FP hitY = {};
    PathLine* pLine = nullptr;

    CollisionMask fgMask;
    CollisionMask bgMask;
    if (GetGameType() == GameType::eAo)
    {
        fgMask = kFgWallsOrFloor;
        bgMask = kBgWallsOrFloor;
    }
    else
    {
        // todo: mouze check me 0x10F changed to 0x0F
        fgMask = kFgFloorCeilingOrWalls;
        bgMask = kBgFloorCeilingOrWalls;
    }
    if (gCollisions->Raycast(
            mXPos,
            mYPos - FP_FromInteger(20),
            mXPos,
            mYPos + FP_FromInteger(20),
            &pLine,
            &hitX,
            &hitY,
            PerGameScale() == Scale::Fg ? fgMask : bgMask))
    {
        if (pLine->mLineType == eLineTypes::eDynamicCollision_32 || pLine->mLineType == eLineTypes::eBackgroundDynamicCollision_36)
        {
            for (s32 idx = 0; idx < PlatformBase::Platforms().Size(); idx++)
            {
                BaseGameObject* pObjIter = PlatformBase::Platforms().ItemAt(idx);
                if (!pObjIter)
                {
                    break;
                }

                // NOTE: meat in AE didn't check the trap door for some reason
                if (pObjIter->Type() == ReliveTypes::eLiftPoint || pObjIter->Type() == ReliveTypes::eTrapDoor)
                {
                    PlatformBase* pPlatformBase = static_cast<PlatformBase*>(pObjIter);

                    const PSX_RECT bRect = pPlatformBase->VGetBoundingRect();

                    if (FP_GetExponent(mXPos) > bRect.x && FP_GetExponent(mXPos) < bRect.w && FP_GetExponent(mYPos) < bRect.h)
                    {
                        pPlatformBase->VAdd(this);
                        BaseAliveGameObject_PlatformId = pPlatformBase->mBaseGameObjectId;
                        return;
                    }
                }
            }
        }
    }
}

void BaseThrowable::VToDead()
{
    SetDead(true);
    mBaseThrowableDead = true;
}

void BaseThrowable::VOnAbeInteraction()
{
    VToDead();
}

s16 BaseThrowable::VGetCount()
{
    return mBaseThrowableCount;
}
