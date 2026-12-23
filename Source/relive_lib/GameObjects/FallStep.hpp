#pragma once

#include "../FixedPoint.hpp"

// The fall a thing in the air goes at each frame (BaseAliveGameObject::InAirCollision's first step), pure so that the game and the bot run the same code:
// the speed down grows by the gravity (by the sprite scale) each frame, and is at most kFallVelYMax a frame (by the sprite scale).
inline constexpr int kFallVelYMax = 20;

inline FP FallVelY(FP velY, FP scale, FP gravity)
{
    velY += scale * gravity;
    if (velY > (scale * FP_FromInteger(kFallVelYMax)))
    {
        velY = scale * FP_FromInteger(kFallVelYMax);
    }
    return velY;
}
