#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Flying.hpp"

namespace Bot {

// Behind it or coming at it: on past, or kept under.
std::optional<TaskStep> FlierBombTask::FlyBehindTheOtherAndThrowWhereTheGrenadeComesDownOnIt(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const FlierAt*& foe = fly.mFoe;
    const bool& cagePatrolFoe = fly.mCagePatrolFoe;

    // (AE, saving them, Zulag 2: the one by #13000, to be got before the cage by #2005's kept on from there, is gone round
    // to from the side it is on, whichever way it faces: facing it at 2466,370 from 2540,316 it was waited for to turn for
    // 3000 frames and never did, nor shot, and it got this one as it flew past to #2002, z2/runs/f54_s1)
    const bool east = cagePatrolFoe ? bx > foe->mX : foe->mFacingLeft;
    fly.mBehind = cagePatrolFoe || (bx > foe->mX) == east;
    const bool& behind = fly.mBehind;
    fly.mTowards = foe->mX < bx ? Btn::eLeft : Btn::eRight;
    const u32& towards = fly.mTowards;
    if (behind)
    {
        // (as near behind it as a grenade thrown from there comes down on it, and above it if need be: from
        // 100 behind at its height the grenade had fallen past it. Zulag 11's by the lever, never thrown at.)
        s32 px = foe->mX + (east ? 100 : -100);
        s32 py = foe->mY;
        bool found = false;
        // (no nearer than 100: its blast reaches it, Zulag 11's thrown at from 60, and the blast of the other
        // as it goes up, from 78: the grenade gets it at the near side of its box, 31 on from it. From 110, so
        // that got to as near as it is gone to it is not under 100 still.)
        for (s32 dx = 110; dx <= 180 && !found; dx += 10)
        {
            for (s32 dy = 0; dy >= -70 && !found; dy -= 10)
            {
                const s32 cx = foe->mX + (east ? dx : -dx);
                const s32 cy = foe->mY + dy;
                for (s32 t = 3; t <= 18 && !found; t++)
                {
                    s32 gx = 0;
                    s32 gy = 0;
                    FlierFlight::GrenadeAt(cx, cy, east, t, gx, gy);
                    if (std::abs(gx - foe->mX) <= 12 && gy >= foe->mY - 18 && gy <= foe->mY + 4)
                    {
                        found = true;
                        px = cx;
                        py = cy;
                    }
                }
            }
        }
        std::vector<std::pair<s32, s32>> corners;
        const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
        if (std::abs(px - bx) + std::abs(py - by) > 12 && Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, px, py, &gatesNow, corners, &bot.GetWorld()))
        {
            if (mFoeSaid != 1)
            {
                mFoeSaid = 1;
                bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + ": behind it, to " + std::to_string(px) + "," + std::to_string(py));
            }
            return corners.empty() ? SteerTo(fly, px, py) : SteerTo(fly, corners[0].first, corners[0].second);
        }
        // (there: held there, facing it, for the throw above as it comes right. Let go to wait at its height,
        // it was gone back to that place and back again, and never thrown.)
        if (found && std::abs(px - bx) + std::abs(py - by) <= 12)
        {
            if (still && flown.mMotion == 0 && flown.mFacingLeft != (foe->mX < bx))
            {
                return TaskStep::Do(Prim::Wait(1, towards));
            }
            return SteerTo(fly, px, py);
        }
    }
    return std::nullopt;
}

} // namespace Bot
