#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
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

namespace BotAe {

// On the way to the place out of the Slig's sight: there, he chants; with no way there, the task goes on as before,
// by stealth alone.
std::optional<TaskStep> ClearSligTask::WalkToTheSpotToChantFrom(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;

    if (mPhase == Phase::eToTheSpot)
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            // Nowhere to chant from: as before, by stealth alone
            bot.Log("no place to chant from: " + step.mWhy);
            mGaveUp = true;
            mPhase = Phase::eTheTaskItself;
            mInner = mMake();
            return mInner->Next(bot, "");
        }
        mPhase = Phase::eChanting;
        mFrames = 0;
    }
    return std::nullopt;
}

// Crouched: he stands up first.
std::optional<TaskStep> ClearSligTask::StandUpFromACrouch(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const AbeState& abe = bot.Abe();

    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    return std::nullopt;
}

// The chant took a Glukkon instead of the Slig: no more of it.
std::optional<TaskStep> ClearSligTask::GiveUpWhenTheChantTookAGlukkon(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();

    // (what the chant took was a Glukkon, not the Slig: no more of it)
    for (const GlukkonAt& g : world.mGlukkons)
    {
        if (g.mPossessed)
        {
            mGaveUp = true;
            mPhase = Phase::eTheTaskItself;
            return TaskStep::Failed("the chant took a Glukkon, not the Slig");
        }
    }
    return std::nullopt;
}

// The Slig to take over is off his screen (it runs from the chant, and comes back): the chant is let go of or kept up
// till it is back, and that wait is not counted against the chant.
std::optional<TaskStep> ClearSligTask::WaitForTheSligToComeBackOntoTheScreen(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();

    // (AE, with Mudokons to save, the Slig the plan takes over awake and off his screen: the chant is let go of till it is back, and that wait is not
    // counted against the chant. It runs from a chant, and comes back. The Mines' path 10, the Slig of 938 that wakes as he
    // goes by it to the ledge of 1055,560: "possess the Slig in the background with you. If he runs off-screen, just wait for
    // him to come back and try again as soon as he shows himself.")
    // (AO: one that comes to him, ComesTo: the Rupture Farms return's path 7, Slig#9008 off the lift and along the floor of 1274 to
    // the screen of the ledge of 1464,1173 he waits on)
    if (((bot.IsAe() && bot.SavesMudokons()) || (!bot.IsAe() && (mComesTo || bot.SavesMudokons()) && mBackWait < 1200)) && mAmbush && mTaking != 0 && mBackWait < 3000)
    {
        bool targetHere = false;
        bool targetAbout = false;
        for (const SligAt& s : world.mSligs)
        {
            if (s.mId == mTaking && !s.mPossessed)
            {
                targetAbout = true;
                targetHere = nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5);
            }
        }
        const Entity* taking = world.Find(mTaking);
        if (!targetHere && taking && !taking->mGone && (targetAbout || taking->mLive || mBackWait > 0))
        {
            if (mBackWait == 0)
            {
                bot.Log("the Slig to take over is off the screen: waiting for it to come back");
            }
            mBackWait += 6;
            // (AO, saving them: the chant is kept up while it is off the screen. Abe::Motion_150_Chant picks the Slig 70 frames after the last frame
            // with none on his screen, and holds it 30 more on it, so it has to be on the screen for those 100 frames from where it comes on:
            // chanting from before it does, a beat that has it on for 108 frames takes it, begun as it comes on it is let go of 30 frames short.
            // The Stock Yards' path 1, Slig#8006 off 5378 to 5585 and back: let go of every pass, 2000 frames.)
            return TaskStep::Do(ChantWhileOff(bot.IsAe()) ? Prim::Wait(6, Btn::eChant) : Prim::Wait(6));
        }
    }
    return std::nullopt;
}

// Counts the frames of the chant while a Slig is on his screen (longer in the Brewery's Zulag 10); when it has gone
// on too long the task fails, or goes on as before by stealth alone.
std::optional<TaskStep> ClearSligTask::CountTheChantAndGiveUpWhenItTakesTooLong(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();

    // Chant while it is on this screen: it takes a couple of seconds of it being there
    const bool zulag10 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 10 && !mAmbush;
    // (the Brewery's Zulag 10 (path 10): the time the Slig is off his screen counted as it goes by. The Slig of the top
    // floor walks 2187..2850 over three screens, and from 2262,460 it was given up 1150 frames in, "never came", and he
    // went up onto its floor and was shot, three times each for #7001 and #8001. It runs from the chant and back, and is
    // taken on some of its passes only: 7200 of them, about 2.5 times as long. Seed 1 had it on its first pass by, seed 2
    // not in 2580 frames.)
    {
        bool hereNow = false;
        for (const SligAt& s : world.mSligs)
        {
            hereNow = hereNow || (!(s.mAsleep && mMine == 0 && (mTaking == 0 || s.mId != mTaking)) && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
        }
        mFrames += ChantWaitUnits(hereNow, zulag10);
    }
    // (AO, one the plan takes over: a second go at it. The Rupture Farms return's path 18 from the Stock Yards: the first
    // chant at Slig#11006 from 2313,215 ran 240 frames and ended with no Slig his, and the second was given up 137 frames in.)
    // (AE, saving them, the Barracks: as long. Block 1, the half-scale Sligs of 860..1061 under the cover of 912..1014: they
    // walk on and off the screen, and Slig#5009's chant from 1087,420 was given up at 400 with the Slig his 60 frames
    // later. "Possess the Sligs and kill them".)
    // (and the Brewery's path 15, Secret 27: the Slig of 1462..1770 taken over from the floor of 340 is on his screen only
    // for the right end of its beat and runs from the chant; at 400 it was given up twice and the trip with it, s27 build 11)
    const bool secret27 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 15;
    const s32 chantFor = secret27 ? 2000 : (!bot.IsAe() && mTaking != 0) || (bot.IsAe() && bot.SavesMudokons() && world.mBarracks) ? 800 : 400;
    if (mAmbush && mFrames > chantFor)
    {
        // (AO: and the chant let go of and seen out first. Once Abe::Motion_150_Chant has picked the Slig it takes it with
        // the chant let go of, 30 frames on: given up on then, the Slig was his as the plan went on without it, every walk
        // of the next step walked the Slig, and he stood at 2313,215 in his trance for good, "walk from 2313,215 stuck".
        // Taken, it is the Slig's run after all, above.)
        if (!bot.IsAe() && abe.mMotion == 150 && mFrames <= chantFor + 400)
        {
            if (mFrames <= chantFor + 20)
            {
                bot.Log("the Slig was not taken over: the chant let go of and seen out");
            }
            return TaskStep::Do(Prim::Wait(10));
        }
        return TaskStep::Failed("the Slig was not taken over");
    }
    if (mFrames > (zulag10 ? 7200 : 2400))
    {
        mGaveUp = true;
        mPhase = Phase::eTheTaskItself;
        mInner = mMake();
        bot.Log("the Slig never came to be taken over");
        return mInner->Next(bot, "");
    }
    return std::nullopt;
}

// Whether a Slig is on his screen to take over (one asleep too, where one is wanted).
std::optional<TaskStep> ClearSligTask::LookForASligOnHisScreenToTakeOver(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();

    clearing.mHere = false;
    bool& here = clearing.mHere;
    const s32 abeCam = nav.CameraOf(abe.mX, abe.mY - 5);
    for (const SligAt& s : world.mSligs)
    {
        // (one asleep is taken over as well as one awake: only looked for where it is wanted)
        // (and one asleep that the plan takes over: Scrabania's path 8, the Slig asleep at 1528 chanted at from the background)
        if ((s.mAsleep && mMine == 0 && (mTaking == 0 || s.mId != mTaking)) || nav.CameraOf(s.mX, s.mY - 5) != abeCam)
        {
            continue;
        }
        here = true;
    }
    return std::nullopt;
}

// No Slig on his screen: after a moment the take-over is done, or it fails if what it was for is not done yet.
std::optional<TaskStep> ClearSligTask::FinishWhenNoSligIsOnHisScreen(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    bool& here = clearing.mHere;

    if (mAmbush && !here)
    {
        // (it isn't listed for a moment as it is taken: not given up on at once)
        // (and with no Slig on his screen to take over, what the take-over was for not done yet is a failure, not done: the
        // Slig to shoot is shot only when the game has it dead, not when it has walked off the screen. RuptureFarms' path 16:
        // Slig#7012 burst, "Take over Slig#7012 ... and shoot Slig#6005 with it" was done as #6005 walked off the screen, and
        // he walked into #6005 on the next crossing four times.)
        if (++mFloorFrames > 25)
        {
            const std::string undone = Undone(world, !bot.IsAe() && bot.SavesMudokons());
            if (!undone.empty())
            {
                return TaskStep::Failed("no Slig on his screen to take over, and none has " + undone);
            }
            // (AO, saving them: nor is the Slig the plan takes over, still about, done with: it was never his. RuptureFarms
            // return's path 16: "Take over Slig#2001 and burst it from 2538,213" with #2001 off his screen was done every 150
            // frames, and the plan that had it dead was made again to the frame cap, x5a.)
            const Entity* taken = !bot.IsAe() && bot.SavesMudokons() && mTaking != 0 ? world.Find(mTaking) : nullptr;
            if (taken && !taken->mGone && world.mFleechKilled.count(taken->mId) == 0)
            {
                return TaskStep::Failed("no Slig on his screen to take over: Slig#" + std::to_string(taken->mId) + " was never his");
            }
            return TaskStep::Done();
        }
        return TaskStep::Do(Prim::Wait(6));
    }
    return std::nullopt;
}

// AO, from a shadow on its own floor: the chant is begun only with the Slig's back to him, so it waits while the Slig
// faces him.
std::optional<TaskStep> ClearSligTask::WaitForTheBackOfASligOfHisFloorToBeTurned(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    bool& here = clearing.mHere;

    // (AO, from a shadow on its own floor: begun only with its back to him. Walking towards him it shoots at the first Ohm,
    // shadow or not: Slig::Brain_Walking, "VIsFacingMe && kEventAbeOhm -> ToShoot". Once begun it is kept up: it is in its
    // panic by then.)
    if (mOwnFloor && here && abe.mMotion != 150)
    {
        for (const SligAt& s : world.mSligs)
        {
            const bool facesHim = s.mFacingLeft == (abe.mX < s.mX);
            // (or with its back turned, how long for not known: its next turn away is waited for. The pen's half is 47
            // frames, the take-over 100: begun 30 frames before its turn, he was shot at 5346,213, six times, a11.)
            if (s.mId == mTaking && !s.mPossessed && !s.mAsleep && std::abs(s.mY - abe.mY) <= 40 && (facesHim || !mSawItFace))
            {
                mSawItFace = mSawItFace || facesHim;
                if (mBackWaits++ == 0)
                {
                    bot.Log("the Slig of his floor faces him: the chant waits for its back");
                }
                if (mBackWaits > 600)
                {
                    return TaskStep::Failed("the Slig's back was never turned");
                }
                // (the wait counts for the frames it is, not the 20 of a chant's)
                mFrames = std::max(0, mFrames - 19);
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    return std::nullopt;
}

// The first call after that wait is short, so the chant begins within the frames the Slig's back is turned.
TaskStep ClearSligTask::BeginTheChantAtOnceAfterTheWait(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const AbeState& abe = bot.Abe();
    bool& here = clearing.mHere;

    // (the first call after the wait is short, so the chant begins within the frames its back is turned)
    if (mOwnFloor && here && mBackWaits > 0 && abe.mMotion != 150)
    {
        mFrames = std::max(0, mFrames - 18);
        return TaskStep::Do(Prim::Wait(2, Btn::eChant));
    }
    return TaskStep::Do(here ? Prim::Wait(20, Btn::eChant) : Prim::Wait(6));
}

} // namespace BotAe
