#pragma once

#include "Types.hpp"
#include "ObjectTypes.hpp"

// How far down AO draws an animated object's picture from its y: BaseAnimatedWithPhysicsGameObject sets mYOffset to 5 in AO (0 in AE; the source says "not yet known why AO needs an offset of 5") and
// some classes set it back to 0. The game objects that do take their 0 from here and the editor draws AO sprites with the same value, so what is drawn where is one fact. Qt-free, no state.
class SpriteDrawOffset final
{
public:
    static constexpr s32 kAoDefaultY = 5;

    // AE draws pictures at their y (0) except the Slog, which sets mYOffset to 1 (full scale) or 2 (half scale)
    static s32 AeY(ReliveTypes type, bool halfScale);

    // The y offset of the object a type makes in AO (0 for the classes that reset it)
    static s32 AoY(ReliveTypes type);
};
