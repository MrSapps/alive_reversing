#pragma once

#include "FixedPoint.hpp"
#include "Types.hpp"

// How a walking Slig moves along its beat, as pure functions on the values handed in. Both games' Sligs call them, and so does the bot on its own
// picture of the world, so that there is one copy of each.
class SligWalk final
{
public:
    // How far a walking Slig moves each frame: a ninth of a cell of its scale (running is a quarter)
    static FP StepPerFrame(FP gridCell);

    // Whether a Slig at x going left (or right) is two cells short of the end of the zone it patrols, and so stops to pause there. The zone's ends
    // are the path's own whole numbers.
    static bool IsAtTheEndOfItsBeat(FP x, FP gridCell, bool goingLeft, s32 zoneLeft, s32 zoneRight);

    // The pause at the end of its beat, by the side it faces: `least` frames, and what the game's draw adds, up to the most. The game draws only
    // where there is a range to draw from.
    static bool PauseHasARange(s32 least, s32 most);
    static s32 FramesOfPause(s32 least, s32 most, s32 draw);

    // The frame of the walk cycle at which it takes up a stop it was told of (the last of the cycle's twelve)
    static constexpr s32 kWalkFrameItMayStopAt = 11;
};
