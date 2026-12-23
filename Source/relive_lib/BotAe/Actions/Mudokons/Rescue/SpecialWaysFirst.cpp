#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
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

#include "Rescuing.hpp"

namespace BotAe {

// AO: off the portal's screen and back by a hoist up over the screens' edge, played out first.
std::optional<TaskStep> RescueTask::FinishTheTripOverTheScreensEdgeByAHoist(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;

    // (AO, saving them: off the portal's screen and back by a hoist up over the screens' edge: HangTripFoot)
    if (mHangStage > 0)
    {
        TaskStep hang;
        if (HangTripStep(bot, lastFailed, hang))
        {
            return hang;
        }
    }
    return std::nullopt;
}

// AE, killing them: one whose rescue sets a switch goes through the portal, and the log says so.
std::optional<TaskStep> RescueTask::SayWhyAKilledMudokonIsLedToThePortal(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;

    // AE, killing them: had as for a rescue, and once it follows him on his floor near him, slapped dead there (Domain has the
    // rescue give it dead: KillsLed). Not one whose rescue sets a switch: that one goes through the portal.
    if (bot.KillsLed() && mud->mSwitch > 1 && !mKillWhyLogged)
    {
        mKillWhyLogged = true;
        bot.Log("Mudokon#" + std::to_string(mMud) + ": its rescue sets switch " + std::to_string(mud->mSwitch) + ", led on to the portal, not killed");
    }
    return std::nullopt;
}

// AE, killing them: once it follows him on his floor near him, it is slapped dead there.
std::optional<TaskStep> RescueTask::SlapTheMudokonDeadWhereItFollowsHim(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;

    if (bot.KillsLed() && mud->mSwitch <= 1)
    {
        if (!mKillLed && mud->mLive && mud->mFollowing && std::abs(mud->mLiveY - abe.mY) <= 30 && std::abs(mud->mLiveX - abe.mX) <= 150 && abe.Settled())
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " follows him at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ": killed here instead of led on");
            mKillLed = std::make_unique<KillTask>(mMud);
        }
        // (a blind one does not follow: slapped dead where it stands rather than chanted for; no way to it, chanted for)
        if (!mKillLed && RescueTask::KillBeforeChant(bot.KillsLed(), mud->mSwitch, mud->mBlind, mud->mLive, mKillBlindTried))
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " is blind: killed where it stands instead of chanted for");
            mKillBlind = true;
            mKillLed = std::make_unique<KillTask>(mMud);
        }
        if (!mKillLed && !mKillWhyLogged && mud->mLive && mud->mFollowing)
        {
            mKillWhyLogged = true;
            bot.Log("Mudokon#" + std::to_string(mMud) + " follows him, not killed yet: dx " + std::to_string(std::abs(mud->mLiveX - abe.mX)) + " dy " +
                    std::to_string(std::abs(mud->mLiveY - abe.mY)) + (abe.Settled() ? " settled" : " not settled") + " blind " + std::to_string(mud->mBlind));
        }
        if (mKillLed)
        {
            const TaskStep kill = mKillLed->Next(bot, lastFailed);
            if (kill.mKind == TaskStep::Kind::eFailed && mKillBlind)
            {
                bot.Log("no way to kill blind Mudokon#" + std::to_string(mMud) + " (" + kill.mWhy + "): chanted for");
                mKillLed.reset();
                mKillBlind = false;
                mKillBlindTried = true;
            }
            else if (kill.mKind == TaskStep::Kind::eFailed)
            {
                return TaskStep::Failed("killing it once it followed: " + kill.mWhy, kill);
            }
            else
            return kill.mKind == TaskStep::Kind::eDone ? TaskStep::Done() : kill;
        }
    }
    return std::nullopt;
}

// AE: a ride on a drill, when the way to the portal is by one.
std::optional<TaskStep> RescueTask::RideTheDrillWithTheMudokon(Rescuing& r)
{
    Bot& bot = r.mBot;

    if (bot.IsAe() && bot.SavesMudokons())
    {
        TaskStep ride;
        if (DrillRide(bot, ride))
        {
            return ride;
        }
    }
    return std::nullopt;
}

// Led only out from under a drill: done once it stands clear of it.
std::optional<TaskStep> RescueTask::LeadTheMudokonOutFromUnderADrill(Rescuing& r)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;

    // Led only out from under a drill: done once it stands clear of it, between two stretches
    if (mOffDrill)
    {
        const Entity* drill = world.Find(mOffDrill);
        const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
        if (!drill || (mBlindPhase == 0 && !mRecruit && OffDone(*drill, *mud, mx, my, bot.IsAe() && bot.SavesMudokons())))
        {
            return TaskStep::Done();
        }
    }
    return std::nullopt;
}

// A saw between a blind Mudokon and its portal is being stopped: the Mudokon is told to wait.
std::optional<TaskStep> RescueTask::WaitWhileASawIsTurned(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;

    // A drill at work between a blind Mudokon and its portal, on the floor it runs along once that opens: stopped
    // first (the Mines' path 4: one between the drills at 1575, 1650 and 1725, its portal at 1812, their levers
    // on the ledge over them)
    if (mSawFlip && mSawFlipWait)
    {
        // ("Wait" to the one following him, which would walk on after him under the saw to its lever and be ground)
        mSawFlipWait = false;
        if (mud->mFollowing && abe.Settled())
        {
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
    }
    return std::nullopt;
}

// Plays out the task that turns the saw.
std::optional<TaskStep> RescueTask::TurnTheSawThatNeverRests(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;

    if (mSawFlip)
    {
        const TaskStep step = mSawFlip->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mSawFlip.reset();
        bot.Log("(the saw's lever: " + (step.mKind == TaskStep::Kind::eFailed ? step.mWhy : std::string("pulled")) + ")");
        mGo.reset();
        mPhase = RescuePhase::eLeadItToThePortal;
        mWaits = 0;
        mRecruits = 0;
    }
    return std::nullopt;
}

// AO: a saw that never rests over its way: led past the near one onto the cells between the two, told to wait, then
// the switch is turned.
std::optional<TaskStep> RescueTask::LeadPastASawThatNeverRestsByTheCellsBetween(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    // (AO, saving them: a saw over its way that never rests as its switch is, behind another of that switch that rests now and
    // would not once it is turned: the Mudokon led past the near one first, onto the cells between the two, and told to wait
    // there; then the switch turned (SawFlipLever) and on as ever. RuptureFarms' path 15, Secret A: #15005 of 1614 to the floor's
    // end at 1439, saw 15012 of 1537 slow and 15011 of 1461 with no rest as sw14 is off: "Lead the remaining Mudokon through the
    // grinder when it is on SLOW then have him wait, pull the lever and run through just like last time.")
    if (!bot.IsAe() && bot.SavesMudokons() && !mud->mBlind && mud->mLive && mPocketStage >= 0 && mPocketStage < 11 && (mSawFlips < 2 || mPocketStage >= 6))
    {
        TaskStep pocket;
        if (PocketStep(bot, *mud, *portal, lastFailed, pocket))
        {
            return pocket;
        }
    }
    return std::nullopt;
}

// Plays out the task that stops a drill in the way.
std::optional<TaskStep> RescueTask::StopTheDrillBeforeLeadingOn(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;

    if (mDrillStop)
    {
        const TaskStep step = mDrillStop->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mDrillStop.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Failed("couldn't stop the drill between the Mudokon and its portal: " + step.mWhy, step);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
