#pragma once

#include "../../../Domain.hpp"
#include <array>

namespace BotAe {

// Whether the stretch from (x1, y1) to (x2, y2), widened by a flying Slig's half width (20) sideways, meets the upright
// wall at wx from wy1 down to wy2
bool FlierWallAhead(s32 x1, s32 y1, s32 x2, s32 y2, s32 wx, s32 wy1, s32 wy2);

// Whether two flying Sligs' tracks (the four ends of a track) meet within 10
bool SameTrack(const std::array<s32, 4>& a, const std::array<s32, 4>& b);

} // namespace BotAe
