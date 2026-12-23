#include "Flying.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../FartFlight.hpp"
#include "../../TaskBase.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotAe {

// Whether a grenade thrown from (x, y), facing left or not, flies for frames frames to where it is (gx, gy) with no sight blocked on the way
bool FlierBombTask::ClearTo(Flying& fly, s32 x, s32 y, bool left, s32 frames, s32& gx, s32& gy)
{
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    s32 lastX = x;
    s32 lastY = y - 5;
    for (s32 t = 1; t <= frames; t++)
    {
        FlierFlight::GrenadeAt(x, y, left, t, gx, gy);
        if (Domain::SightBlocked(nav.Input(), flown.mHalf, lastX, lastY, gx, gy, true))
        {
            return false;
        }
        lastX = gx;
        lastY = gy;
    }
    return true;
}

} // namespace BotAe
