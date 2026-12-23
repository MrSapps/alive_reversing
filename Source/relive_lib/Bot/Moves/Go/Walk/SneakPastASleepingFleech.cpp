#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "Walking.hpp"

namespace Bot {

// HOW: a sleeping Fleech within earshot of where he is or is going: quietly.
std::optional<TaskStep> GoToTask::SneakPastASleepingFleech(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    bool& sneak = walk.mSneak;
    bool& slurgRun = walk.mSlurgRun;
    bool& slogSneak = walk.mSlogSneak;
    s32& slurgStop = walk.mSlurgStop;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;

    // A sleeping Fleech within earshot of where he is or is going (150, and a step's length more): quietly
    for (const RockAt& fleech : bot.GetWorld().mFleechesAsleep)
    {
        const s32 reach = (150 + 40) / (here.mHalf ? 2 : 1);
        bool hears = std::abs(fleech.mX - here.mX) <= reach;
        for (std::size_t i = 0; i <= last; i++)
        {
            hears = hears || std::abs(fleech.mX - nav.Nodes()[nav.Edges()[path[i]].mTo].mX) <= reach;
        }
        sneak = sneak || (hears && fleech.mHalf == here.mHalf && nav.CameraOf(fleech.mX, fleech.mY - 5) == nav.CameraOf(here.mX, here.mY - 5));
    }
    // A Slog asleep on the screen he is on or is going onto: quietly. It hears what is on its screen, on any
    // floor of it (Slog.cpp, Brain_1_Idle: a noise in range a frame adds to what wakes it), and comes down
    // to him. On a screen that is not loaded yet it is where the map has it. (Bonewerkz' first annex: "Walk
    // past there, sneaking to the next screen".)
    // (AO too, for the ones the map has asleep below: this was AE's only, and AO's were walked past and woke. The Rupture
    // Farms return's path 8: walked from 1289 past the Slog asleep at 1405, it woke at 1372 and had him, six times over;
    // sneaked past it and the one at 2428, both slept on.)
    {
        const auto onWay = [&](s32 x, s32 y)
        {
            const s32 cam = nav.CameraOf(x, y - 5);
            bool on = cam == nav.CameraOf(here.mX, here.mY - 5);
            for (std::size_t i = 0; i <= last; i++)
            {
                const NavNode& at = nav.Nodes()[nav.Edges()[path[i]].mTo];
                on = on || cam == nav.CameraOf(at.mX, at.mY - 5);
            }
            return on;
        };
        // (only one that wakes at the first noise, its TLV's wake-up anger: the others sleep through a
        // run past, and the Mines and the trials are run past them. Shown, it is the live one that says
        // whether it still sleeps.)
        for (const RockAt& at : bot.GetWorld().mSlogsAsleepAt)
        {
            if (!nav.Input().mIsAe || at.mMotion > kLightSleeper || at.mHalf != here.mHalf || !onWay(at.mX, at.mY))
            {
                continue;
            }
            const bool shown = nav.CameraOf(at.mX, at.mY - 5) == nav.CameraOf(here.mX, here.mY - 5);
            bool asleep = !shown;
            for (const SlogAt& slog : bot.GetWorld().mSlogs)
            {
                asleep = asleep || (shown && slog.mAsleep && std::abs(slog.mX - at.mX) <= 60 && std::abs(slog.mY - at.mY) <= 30);
            }
            sneak = sneak || asleep;
            slogSneak = slogSneak || asleep;
        }
        // (AO: any the map has asleep, each step he walks near one adds to what wakes it: Zulag 3's first path, "sneak to
        // your left so you don't wake the sleeping Slog", the one at 1555)
        for (const Entity& e : bot.GetWorld().mAoSlogsAsleep)
        {
            const s32 ex = e.CentreX();
            if (nav.Input().mIsAe || e.mHalf != here.mHalf || !onWay(ex, e.mY2))
            {
                continue;
            }
            const bool shown = nav.CameraOf(ex, e.mY2 - 5) == nav.CameraOf(here.mX, here.mY - 5);
            bool asleep = !shown;
            for (const SlogAt& slog : bot.GetWorld().mSlogs)
            {
                asleep = asleep || (shown && slog.mAsleep && std::abs(slog.mX - ex) <= 60 && std::abs(slog.mY - e.mY2) <= 30);
            }
            sneak = sneak || asleep;
            slogSneak = slogSneak || asleep;
        }
        // Slurgs on the way: trodden on they are heard however he goes, so the sneak is as far as the cell
        // short of the first, and from there it is a run ("Sneak as close to the Slurgs as you can get,
        // then start running").
        if (slogSneak)
        {
            const s32 way = first.mLeft ? -1 : 1;
            const s32 endX = nav.Nodes()[nav.Edges()[path[last]].mTo].mX;
            s32 nearest = 0;
            bool any = false;
            for (const SlurgAt& slurg : bot.GetWorld().mSlurgs)
            {
                if (slurg.mHalf == here.mHalf && std::abs(slurg.mY - here.mY) <= 14 && (slurg.mX - here.mX) * way > 0 && (endX - slurg.mX) * way > -34 && (!any || (slurg.mX - nearest) * way < 0))
                {
                    any = true;
                    nearest = slurg.mX;
                }
            }
            if (any)
            {
                // (the cell whose far edge is clear of it)
                const s32 stop = nearest - way * (34 + cell / 2 + cell);
                if ((stop - here.mX) * way <= cell / 2)
                {
                    slurgRun = true;
                }
                else
                {
                    slurgStop = stop;
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace Bot
