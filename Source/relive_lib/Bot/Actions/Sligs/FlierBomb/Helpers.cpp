#include "Helpers.hpp"
#include <algorithm>

namespace Bot {
bool SameTrack(const std::array<s32, 4>& a, const std::array<s32, 4>& b)
{
    return a[0] <= b[2] + 10 && b[0] <= a[2] + 10 && a[1] <= b[3] + 10 && b[1] <= a[3] + 10;
}

} // namespace Bot
