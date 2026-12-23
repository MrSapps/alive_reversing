#pragma once

#include "../../../Domain.hpp"
#include <array>

namespace Bot {
// Whether two flying Sligs' tracks (the four ends of a track) meet within 10
bool SameTrack(const std::array<s32, 4>& a, const std::array<s32, 4>& b);

} // namespace Bot
