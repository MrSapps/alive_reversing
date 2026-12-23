#include "../BeatWay.hpp"
#include "BeatWayFrames.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include <algorithm>
#include <cstdlib>
#include <set>
#include "../Moves/GoTo.hpp"

namespace Bot {

static void OnScreenFrames(const NavGraph& nav, const SligAt& s, s32 cam, s32& on, s32& cycle)
{
    on = 0;
    cycle = 0;
    if (s.mBeatMax <= s.mBeatMin)
    {
        return;
    }
    const s32 y = s.mY - 5;
    s32 inside = 0;
    for (s32 x = s.mBeatMin; x < s.mBeatMax; x++)
    {
        inside += nav.CameraOf(x, y) == cam ? 1 : 0;
    }
    const s32 pl = std::max(0, s.mPauseLeft) + kStopFrames + kTurnFrames;
    const s32 pr = std::max(0, s.mPauseRight) + kStopFrames + kTurnFrames;
    cycle = 2 * (s.mBeatMax - s.mBeatMin) * 100 / kSligStep + pl + pr;
    on = 2 * inside * 100 / kSligStep + (nav.CameraOf(s.mBeatMin, y) == cam ? pl : 0) + (nav.CameraOf(s.mBeatMax, y) == cam ? pr : 0);
}

s32 BeatWayTask::GuaranteedOverlap(const NavGraph& nav, const SligAt& target, const SligAt& level, s32 cam)
{
    s32 onT = 0;
    s32 cycT = 0;
    s32 onL = 0;
    s32 cycL = 0;
    OnScreenFrames(nav, target, cam, onT, cycT);
    OnScreenFrames(nav, level, cam, onL, cycL);
    if (cycT <= 0 || cycL <= 0)
    {
        return 0;
    }
    // (two cycles of those lengths, in any phase: the least the target's time on the screen and the other's time off it overlap by)
    return std::max(0, onT + (cycL - onL) - std::max(cycT, cycL));
}

// The frames of one cycle of its beat a Slig is on the screen cam (the stretch of its beat on it walked both ways, and a pause at an
// end of the beat that lies on it), and the cycle's length

} // namespace Bot
