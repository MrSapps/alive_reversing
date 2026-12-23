#pragma once

#include "../../Types.hpp"

namespace Bot {

// A Slig's walk, in hundredths of a pixel a frame (the hub's Sligs: 1364 to 1269 in 35 frames)
constexpr s32 kSligStep = 275;
// At an end of its beat: the stop, then its pause there, then the turn, its face going round half way through it
constexpr s32 kStopFrames = 8;
constexpr s32 kTurnFrames = 12;

} // namespace Bot
