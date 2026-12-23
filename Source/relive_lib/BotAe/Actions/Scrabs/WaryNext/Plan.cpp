#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
#include "../../Use/Use.hpp"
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

namespace BotAe {

// The way over its floor, planned from the take-off of a hop's run-up when he is not yet out, else from where he
// stands.
std::optional<TaskStep> ScrabWaryTask::PlanTheWayOverTheScrabsFloor(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;
    const Entity*& entity = waiting.mEntity;

    // (on the run-up of a hop: planned from its take-off cell, where the stint begins)
    waiting.mPlanCur = mWentAt == 0 ? RunUpBase(nav, cur, hot) : cur;
    s32& planCur = waiting.mPlanCur;
    waiting.mPlanned = PlanFor(bot, planCur, mGoal, entity, hot, false);
    Stint& planned = waiting.mPlanned;
    if (planCur != cur && planned.mRunUp < 0)
    {
        // (no run-up came of it: planned from where he stands. The edges kept for the way are the plan's, and one that began at the take-off cell
        // had no walk from his own to it: "no route" at the very moment to go. The Scrabanian Temple's path 7, off the ledge at 4636,694)
        planCur = cur;
        planned = PlanFor(bot, cur, mGoal, entity, hot, false);
    }
    return std::nullopt;
}

// No way that leaves time: on to the end of it when he is still on its floor where the way was to end; AO, after a
// long wait, anyway; else a short wait or the task fails.
std::optional<TaskStep> ScrabWaryTask::WhenNoWayOverItsFloorIsFound(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cur = waiting.mCur;
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    if (!stint.mFound)
    {
        if (mWentAt != 0 && !entity && cur != mGoal)
        {
            // Set out and still on its floor where the stint was to end (a gate that was shut when it was planned
            // has opened as he ran over its plate): stopping here is what it leaves no time for, so on to the end
            bot.Log("still on the Scrab's floor where the stint ended: on to the end of it");
            std::vector<s32> on;
            bot.KeepTo({});
            mKept = nullptr;
            if (nav.FindPath(cur, mGoal, bot.EdgeCostFn(true), on))
            {
                bot.KeepTo(std::set<s32>(on.begin(), on.end()));
                mKept = &bot;
            }
            mGo = GoToNode(mGoal);
            return StartWhatComesNextInTheSameFrame(waiting);
        }
        // (none just now, where there was one a moment ago: the Scrab off its screen for a while, where it can't be
        // looked at. Waited for, a while. The Scrabanian Temple's door 8, the one on the floor under the lift of 28
        // walking off to the right and back.)
        // (AO, after 300 frames of it: anyway, as goAnyway below)
        if (!bot.IsAe() && mFoundAt >= 0 && static_cast<s32>(bot.Abe().mFrame) - mFoundAt >= GoAnywayAfter(bot) && mWentAt == 0)
        {
            bot.Log("no moment the Scrab leaves for a while: going for it anyway");
            std::vector<s32> on;
            if (nav.FindPath(cur, mGoal, bot.EdgeCostFn(true), on))
            {
                bot.KeepTo(std::set<s32>(on.begin(), on.end()));
                mKept = &bot;
            }
            mWentAt = bot.Abe().mFrame;
            mGo = GoToNode(mGoal);
            mGo->SetHurry(true);
            return StartWhatComesNextInTheSameFrame(waiting);
        }
        if (mFoundAt >= 0 && static_cast<s32>(bot.Abe().mFrame) - mFoundAt < GoAnywayAfter(bot) && mWentAt == 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        return TaskStep::Failed("no way there that the Scrab leaves time for");
    }
    return std::nullopt;
}

} // namespace BotAe
