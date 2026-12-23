#include "Helpers.hpp"
#include <algorithm>

namespace BotAe {

// Whether the stretch from (x1, y1) to (x2, y2), widened by a flying Slig's half width (20) sideways, meets the upright
// wall at wx from wy1 down to wy2
bool FlierWallAhead(s32 x1, s32 y1, s32 x2, s32 y2, s32 wx, s32 wy1, s32 wy2)
{
    if (std::max(y1, y2) < wy1 || std::min(y1, y2) > wy2)
    {
        return false;
    }
    return std::min(x1, x2) - 20 <= wx && std::max(x1, x2) + 20 >= wx;
}

bool SameTrack(const std::array<s32, 4>& a, const std::array<s32, 4>& b)
{
    return a[0] <= b[2] + 10 && b[0] <= a[2] + 10 && a[1] <= b[3] + 10 && b[1] <= a[3] + 10;
}

} // namespace BotAe
