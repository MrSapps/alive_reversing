#pragma once

#include "FixedPoint.hpp"
#include "Types.hpp"

// How near one thing is to another, as the games' objects ask it (BaseAnimatedWithPhysicsGameObject::VIsObjNearby and
// VIsObj_GettingNear_On_X call these, and so does the bot on its own picture of the world).
class Nearness final
{
public:
    // Whether a distance across is within the radius. In Oddysee (oddysee: true) a distance of more than kOddyseeFarDistance counts as shorter
    // by kOddyseeFarOffset less one cell: a far one reads as near. That is how the original's code decides, and it is kept as it is.
    static constexpr s32 kOddyseeFarDistance = 400;
    static constexpr s32 kOddyseeFarOffset = 656;
    static bool IsWithin(bool oddysee, FP distance, FP radius, FP gridCell);
    // Whether the other one is on the near side of this one and moves towards it faster than this one moves
    static bool IsGettingNearOnX(FP selfX, FP selfSpeedX, FP otherX, FP otherSpeedX);
};
