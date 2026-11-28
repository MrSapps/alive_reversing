#pragma once

#include "Collisions.hpp"

// The line intersection maths of Collisions::Raycast, on its own so that the level conversion code and the editor's placement run
// the very same code as the game (they cannot link the Collisions object, which is the game's own state).
class CollisionRaycast final
{
public:
    // The nearest line of the types in modeMask that the segment (X1, Y1)-(X2, Y2) crosses, as its index in pLines, with the point; -1 if none.
    static s32 Cast(const PathLine* pLines, s32 lineCount, FP X1, FP Y1, FP X2, FP Y2, FP* hitX, FP* hitY, const CollisionMask& modeMask);
};
