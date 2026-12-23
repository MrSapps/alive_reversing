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

// No moment and not enough time to spare (and no going anyway): a wait of two frames, with a word now and then; very
// long waits give the action up.
std::optional<TaskStep> ScrabWaryTask::WaitForABetterMoment(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const std::vector<char>& hot = waiting.mHot;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const s32& spare = waiting.mSpare;
    const bool& after = waiting.mAfter;
    bool& beatKnown = waiting.mBeatKnown;
    const s32& atBest = waiting.mAtBest;
    const bool& enough = waiting.mEnough;
    bool& bitten = waiting.mBitten;
    const bool& goAnyway = waiting.mGoAnyway;
    bool& moment = waiting.mMoment;
    bool& momentOnly = waiting.mMomentOnly;

    if (!moment && (momentOnly || ((bitten ? spare < kWaryLeast : (after || !enough)) && !goAnyway)))
    {
        if (!mSaid)
        {
            mSaid = true;
            bot.Log("waiting for the Scrab to be far enough off: " + std::to_string(stint.mFrames) + " frames on its floor, " + std::to_string(spare) + " to spare now");
        }
        if (++mWaits > 4500)
        {
            return TaskStep::Failed("the Scrab never was far enough off");
        }
        if (mWaits % 150 == 0)
        {
            // What it is waiting on, for whoever reads the log
            std::string note;
            Spare(bot, stint, hot, false, &note);
            std::string at;
            for (const std::pair<s32, s32>& pt : stint.mAt)
            {
                at += " " + std::to_string(pt.first) + "@" + std::to_string(pt.second);
            }
            bot.Log("still waiting: " + std::to_string(spare) + " to spare now, " + std::to_string(atBest) + " at best" + (beatKnown ? "" : " (its beat not seen from end to end yet)") + (after ? ", it is still after him" : "") + note + ", he would be at" + at);
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// He is off its floor: waits for the moment the Scrab leaves him time enough, then sets out (what the moment is: the
// pieces under it).
std::optional<TaskStep> ScrabWaryTask::WaitForTheScrabToBeFarEnoughOffAndSetOut(Waiting& waiting)
{
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;

    if (!hot[cur])
    {
        if (const std::optional<TaskStep> outcome = WorkOutHowMuchTimeTheWayLeavesToSpare(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = FaceTheWayOfTheFirstDropOrHop(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = GoDownPastTheScrabAsItTurnsAtTheEndOfItsBeat(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WorkOutWhetherAFleechIsAtHim(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WorkOutWhetherToGoAnywayWithNoMoment(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WhenItGoesAnywayWithNoMoment(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = HangFromTheLedgeToTeaseTheScrabOver(waiting))
        {
            return *outcome;
        }
        waiting.mMoment = false;
        waiting.mMomentOnly = false;
        waiting.mMomentNote = {};
        if (const std::optional<TaskStep> outcome = WorkOutWhetherTheScrabWalksAwayAtTheMomentOfTheGo(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = NoteTheMoment(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForABetterMoment(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = NoteThatTheScrabIsFarEnoughOff(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = PreferAFallToAHopThatLandsOnTheTakeOffOfARunningJump(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = KeepToTheWayAndJumpAtOnceOffTheRunUp(waiting))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
