#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace Bot {

// The Mudokon is gone from the world.
std::optional<bool> RescueTask::FailWhenItIsLost(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    const Entity& mud = leadingBlind.mMud;

    if (!mud.mLive)
    {
        step = TaskStep::Failed("lost the blind Mudokon");
        return false;
    }
    return std::nullopt;
}

// It stops when it walks off the screen with its back to Abe: so on ahead of it, up to three cells past where it is
// to stop, if it has far to go.
std::optional<bool> RescueTask::GoOnAheadOfItWhenItHasFarToGo(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const NavNode& stop = nav.Nodes()[mBlindStop];

    if (!mBlindAhead)
    {
        mBlindAhead = true;
        if (std::abs(stop.mX - bot.Abe().mX) > 150 && (stop.mX - bot.Abe().mX) * mBlindDir > 0)
        {
            s32 to = mBlindStop;
            for (s32 cells = 1; cells <= 3; cells++)
            {
                const s32 next = nav.NodeAt(nav.StepX(nav.Nodes()[to].mX, mBlindDir, stop.mHalf), stop.mY, stop.mHalf, 8);
                if (next < 0 || nav.Nodes()[next].mHazard || nav.Nodes()[next].mTrapDoor >= 0 || nav.Nodes()[next].mLine != stop.mLine)
                {
                    break;
                }
                to = next;
            }
            mGo = GoToNode(to);
        }
    }
    return std::nullopt;
}

// The walk ahead of it: its steps are given until it is done.
std::optional<bool> RescueTask::GoOnWithTheWalkAheadOfIt(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const std::string& lastFailed = leadingBlind.mLastFailed;

    if (mGo)
    {
        step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return false;
        }
        mGo.reset();
    }
    return std::nullopt;
}

// AE, saving them, FeeCo's path 5: another blind one in front of it on the floor where it is to stop is the one led
// from here on.
std::optional<bool> RescueTask::LeadTheOneInFrontOfItAtTheFeeCoDepot(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();

    // (AE, saving them, FeeCo's path 5: one in front of it on the floor where it is to stop, the other of two that follow,
    // is the one led from here on. The ledge pair #2006 #2007, called down to 1912,720 and led on to the portal's floor
    // at 1987,880: the one not talked to set off first, fell onto that floor and walked on off its end at 2005 into the
    // pit to 980, the wait said by the other at 1950, too late; a Mudokon died and #2007 was given up (c48 from ender
    // 14, seed 2, fe/d5))
    // (3.11 left gated: ungated it swaps the led one in Zulag 7, where the blind ones keep within a cell or two of each other)
    
    return std::nullopt;
}

// Waits while it follows and is still more than a cell and a half short of where it stops (half a cell, on a trap
// door).
std::optional<bool> RescueTask::KeepWalkingUntilItIsACellOrTwoFromTheStop(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    const Entity& mud = leadingBlind.mMud;
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cell = leadingBlind.mCell;
    const s32& mudX = leadingBlind.mMudX;
    const NavNode& stop = nav.Nodes()[mBlindStop];

    const s32 ahead = (stop.mX - mudX) * mBlindDir;
    // (AE, saving them: to stop on a trap door, wait is said half a cell short of its cell, not a cell and a half: it
    // takes about half a cell to stop, and the Mines' trap door of 3900..3951 was stopped short of)
    const s32 sayAt = cell + cell / 2;
    if (mud.mFollowing && ahead > sayAt && ++mBlindWaits < 900)
    {
        step = TaskStep::Do(Prim::Wait(1));
        return false;
    }
    return std::nullopt;
}

// Wait, said to it as it follows.
std::optional<bool> RescueTask::SayWaitToIt(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    TaskStep& step = leadingBlind.mStep;
    const Entity& mud = leadingBlind.mMud;
    const s32& mudX = leadingBlind.mMudX;

    if (mud.mFollowing)
    {
        bot.Log("wait, said to the blind Mudokon at " + std::to_string(mudX));
        step = TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        return false;
    }
    return std::nullopt;
}

} // namespace Bot
