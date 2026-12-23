#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// The Mudokon is not in the world.
std::optional<TaskStep> RecruitTask::FailWhenThereIsNoSuchMudokon(Talking& talking)
{
    const Entity*& mud = talking.mMud;

    if (!mud)
    {
        return TaskStep::Failed("no such entity");
    }
    return std::nullopt;
}

// A UXB by the Mudokon is being turned off: its steps are given until it is done, then the talk goes on.
std::optional<TaskStep> RecruitTask::GoOnWithTurningTheUxbOff(Talking& talking)
{
    Bot& bot = talking.mBot;
    const std::string& lastFailed = talking.mLastFailed;

    if (mDisarm)
    {
        const TaskStep step = mDisarm->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("couldn't turn the UXB off: " + step.mWhy);
        }
        mDisarm.reset();
        return Next(bot, "");
    }
    return std::nullopt;
}

// The Mudokon is gone.
std::optional<TaskStep> RecruitTask::FailWhenTheMudokonIsGone(Talking& talking)
{
    const Entity*& mud = talking.mMud;

    if (mud->mGone)
    {
        return TaskStep::Failed("the Mudokon is gone");
    }
    return std::nullopt;
}

// AE, saving them: twenty presses in a row that came to nothing end the talk (not pressing on at what goes nowhere).
std::optional<TaskStep> RecruitTask::FailAfterTwentyPressesThatCameToNothing(Talking& talking)
{
    const std::string& lastFailed = talking.mLastFailed;
    Bot& bot = talking.mBot;

    // (AE, saving them: not pressing on at what goes nowhere. The Barracks' Bombing Range: the reflex for wired #6002 tagging
    // along pressed and failed with "no reaction" for 29,000 frames, to the end of the run.)
    if (bot.IsAe() && bot.SavesMudokons())
    {
        mPrimFails = lastFailed.empty() ? 0 : mPrimFails + 1;
        if (mPrimFails > 20)
        {
            return TaskStep::Failed("twenty presses in a row came to nothing");
        }
    }
    return std::nullopt;
}

// It follows him already (and is calm, where that was asked).
std::optional<TaskStep> RecruitTask::FinishWhenItFollowsHimAlready(Talking& talking)
{
    const Entity*& mud = talking.mMud;

    if (mud->mFollowing && (!mCalm || mud->mMood == MudMood::eNormal))
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

// AE, saving them: a wired Mudokon is slapped outside the zone of every sleeping Slig on his floor (it runs after
// him, and a run wakes one): walked back to the first cell outside it.
std::optional<TaskStep> RecruitTask::WalkBackFromASleepingSligBeforeTheSlap(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();

    // (AE, saving them: a wired Mudokon is slapped, and talked to, outside the zone of every sleeping Slig on his floor: it runs after him, and a run is a
    // noise that wakes one within its wake-up distance. Walked back to the first cell outside it before. The Mines' path 1: the slap at 4487 with the
    // follower at 4462, 150 from the Slig of 4312.)
    if (bot.IsAe() && bot.SavesMudokons() && mud->mMood == MudMood::eWired && mud->mLive && mBackSteps < 14)
    {
        const s32 back = BackFromSleeper(bot.GetWorld(), abe.mX, abe.mY, mud->mLiveX, mud->mHalf);
        if (back >= 0)
        {
            mBackSteps++;
            bot.Log("a wired Mudokon is too near a sleeping Slig for the slap: back to " + std::to_string(back));
            return TaskStep::Do(Prim::MoveTo(back, Gait::eSneak));
        }
    }
    return std::nullopt;
}

// Only the hello was asked for, and it listens.
std::optional<TaskStep> RecruitTask::FinishWhenTheHelloIsListenedToAlready(Talking& talking)
{
    const Entity*& mud = talking.mMud;

    if (mHelloOnly && mud->mLive && mud->mState / 100 == 4)
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

// Only the sorry was asked for, and it is not angry any more.
std::optional<TaskStep> RecruitTask::FinishWhenNoOneIsAngry(Talking& talking)
{
    const Entity*& mud = talking.mMud;

    if (mSorryOnly && !Domain::AngryWorker(*mud))
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

// Crouched by the Mudokon with nothing to crouch for (no drill by him, no cover to time, no low ceiling): up is
// pressed so that he can speak.
std::optional<TaskStep> RecruitTask::StandUpWhenHeIsCrouchedByTheMudokonForNoReason(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();

    // (by the Mudokon, that is: on his way to it he may be down for a drill he is to roll under. The brewery's
    // third Zulag: stood up again each time before its first four drills.)
    {
        bool drillBy = false;
        for (const SweepAt& sweep : bot.GetWorld().mSweeps)
        {
            drillBy = drillBy || (sweep.mHalf == abe.mHalfScale && std::abs((sweep.mX1 + sweep.mX2) / 2 - abe.mX) < 200 && std::abs(sweep.mY2 - abe.mY) < 200);
        }
        // (AE, saving them all: by it on its floor too, not under it on another. The Mudomo vault's path 15: under the angry
        // one at 1462,360, at 1287,719 on the floor below, stood up each time he crouched for the drill by him, and drilled)
        const bool byIt = std::abs((mud->mLive ? mud->mLiveX : mud->CentreX()) - abe.mX) < 250 &&
            (!bot.IsAe() || !bot.SavesMudokons() || std::abs((mud->mLive ? mud->mLiveY : mud->mY2) - abe.mY) < 100);
        // (AE, saving them: nor while the way to it has him down in a cover on purpose, timing the Sligs of the background,
        // GoToTask::ZDown. Bonewerkz' Secret 22: down at 637,360 for the walk to the Mudokon of 562 and stood up again here,
        // for 9,000 frames.)
        const bool zDown = bot.IsAe() && bot.SavesMudokons() && mGo && mGo->ZDown();
        // (AE, saving them, the Brewery: nor under a ceiling too low to stand under: up is pressed for nothing there, and he
        // rolls out to a cell to talk from, GoNearMud. Zulag 4's path 19: crouched in the tunnel at 812,640 by the lever,
        // twenty presses and the rescues of the three cured ones given up.)
        const s32 lowAt = bot.AbeNode();
        const bool low = bot.IsAe() && bot.SavesMudokons() && RecruitTask::CantSpeakAt(bot.Nav(), lowAt);
        if (StandsUpByMud(abe.mMove == Move::eCrouch, drillBy, byIt, zDown, low, mGo && mGo->Ducked()))
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
    }
    return std::nullopt;
}

} // namespace Bot
