#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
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

#include "Going.hpp"

namespace Bot {

// It was his and is gone, burst or shot: waits for him to settle, then says how it ended.
std::optional<TaskStep> SligLockTask::GiveUpWhenTheSligHeHadIsGone(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const bool& open = going.mOpen;

    if (mPhase >= 2)
    {
        // It was his and is gone: burst, or shot
        if (!bot.Abe().Settled() && mWaits++ < 200)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        return LostResult(world, open);
    }
    return std::nullopt;
}

// The lock is open and the Slig is gone: how that ended.
std::optional<TaskStep> SligLockTask::SayTheSligIsGoneWhenTheLockIsOpen(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const bool& open = going.mOpen;

    if (open)
    {
        return LostResult(world, true);
    }
    return std::nullopt;
}

// The lever that calls a Slig is being pulled: the next step of that.
std::optional<TaskStep> SligLockTask::ContinuePullingTheLeverThatCallsTheSlig(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    if (mPull)
    {
        const TaskStep step = mPull->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mPull.reset();
        mPhase = 1;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// The climb of the swap is being walked: the next step of that.
std::optional<TaskStep> SligLockTask::ClimbToTheLedgeWhileTheSligComesDown(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    if (mSwapGo && mSwapState == 3)
    {
        const TaskStep step = mSwapGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mSwapGo.reset();
        bot.Log("swapped: up, the Slig below");
    }
    return std::nullopt;
}

// With a security orb on the lever's screen: he goes to where the Slig is taken over from, at a run along its floor
// so that it comes after him.
std::optional<TaskStep> SligLockTask::RunAlongItsFloorSoThatTheSligComesAfterHim(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lock = going.mLock;
    const Entity*& slig = going.mSlig;

    // With an orb on the lever's screen: off to where it is taken over from, at a run along its floor so
    // that it comes after him
    if (mPhase == 1 && !mLured && SpawnerSwitchOn(world, slig->mSwitch))
    {
        bool orb = false;
        orb = orb || world.OrbOnScreen(nav, nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5));
        const s32 perch = orb ? Domain::SligLockPerch(nav, world, *lock, *slig) : -1;
        mLured = true;
        if (perch >= 0)
        {
            bot.Log("an orb on this screen: to " + std::to_string(nav.Nodes()[perch].mX) + "," + std::to_string(nav.Nodes()[perch].mY) + " along the Slig's floor, to take it over from there when it has come after him");
            mPerch = perch;
            // (a ledge on another screen: it only comes after him there if it has seen him go. On its floor at
            // the edge of its screen nearest the ledge first, till it faces him, then off at a run: a Slig that
            // has spotted him and lost him off its screen runs after him (Slig::Brain_7_SpottedEnemy, ToChase).
            // Zulag 14: snuck by, the Slig at 1687..1787 kept to its beat and never came.)
            const s32 start = Domain::SligNode(nav, *slig);
            const s32 cam = nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
            if (start >= 0 && nav.CameraOf(nav.Nodes()[perch].mX, nav.Nodes()[perch].mY - 5) != cam)
            {
                const NavNode& floor = nav.Nodes()[start];
                for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
                {
                    const NavNode& at = nav.Nodes()[n];
                    if (at.mLine == floor.mLine && at.mHalf == floor.mHalf && !at.mHazard && nav.CameraOf(at.mX, at.mY - 5) == cam &&
                        (mShow < 0 || std::abs(at.mX - nav.Nodes()[perch].mX) < std::abs(nav.Nodes()[mShow].mX - nav.Nodes()[perch].mX)))
                    {
                        mShow = n;
                    }
                }
            }
            if (mShow < 0)
            {
                mLure = std::make_unique<GoToTask>("to where the Slig is taken over from", [perch](s32 n)
                                                   { return n == perch; });
                mLure->SetHurry(true);
                mWaits = -900;
            }
            else
            {
                bot.Log("first to " + std::to_string(nav.Nodes()[mShow].mX) + "," + std::to_string(nav.Nodes()[mShow].mY) + " on its floor, to be seen there");
                mShowFirst = mShow;
            }
        }
    }
    return std::nullopt;
}

// The Slig comes after him: he runs on along its floor, over a gap at a running jump, to the ledge it is taken over
// from.
std::optional<TaskStep> SligLockTask::RunOnAheadOfTheSligThatComesAfterHim(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();

    if (mFleeCam >= 0)
    {
        // (and over a gap ahead on the way at a running jump from the run: the way to the ledge stopped short of
        // it to take a run up, and the Slig, after him, shot him. Zulag 14: the gap at 2000..2100.)
        const s32 at = bot.AbeNode();
        const NavEdge* jump = nullptr;
        for (const NavEdge& e : nav.Edges())
        {
            const s32 ahead = (e.mX - bot.Abe().mX) * (mFleeRight ? 1 : -1);
            if (!mFleeJumped && at >= 0 && e.mKind == EdgeKind::eRunJump && e.mLeft != mFleeRight && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[at].mLine && ahead >= 0 && ahead <= 250 && (!jump || ahead < (jump->mX - bot.Abe().mX) * (mFleeRight ? 1 : -1)))
            {
                jump = &e;
            }
        }
        if (jump)
        {
            mFleeJumped = true;
            mFleeCam = -1;
            return TaskStep::Do(Prim::RunJump(jump->mX, jump->mLeft));
        }
        if (nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == mFleeCam && mFleeFrames++ < 60)
        {
            return TaskStep::Do(Prim::Wait(1, static_cast<u32>(mFleeRight ? Btn::eRight : Btn::eLeft) | Btn::eRun));
        }
        mFleeCam = -1;
    }
    return std::nullopt;
}

// The walk along the Slig's floor to where it sees him is going on: the next step of that.
std::optional<TaskStep> SligLockTask::ContinueTheWalkToWhereTheSligSeesHim(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    if (mLure)
    {
        const TaskStep step = mLure->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mLure.reset();
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// Whether a Slig that can be taken over (and, in the Barracks, can walk to the lock) is on his screen.
std::optional<TaskStep> SligLockTask::FindIfASligIsOnHisScreen(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lock = going.mLock;
    const Entity*& slig = going.mSlig;
    const Entity*& lever = going.mLever;

    // (the chant takes one on his screen)
    // (AE, saving them, one a lever calls for a Slig lock: not one that has no way on foot to the lock, walled in where
    // it is. The Barracks' Block 3: at 337,99 for Suite A's Mudokons, the chant for Suite B's lock took Suite A's
    // patrolling Slig, and "the Slig has no way to the lock" for ever; the lever was never pulled. Path 7's, taken on its
    // own screen and walked two screens to its lock, is one with a way. The Barracks' only: a lock is answered from
    // another floor too, out of SligWay's reach. Zulag 4's path 19: Slig#2008 on the floor of 720 answers SligLock#1003
    // from 637,719; taken for walled in, it was never chanted for, "the Slig wouldn't be taken over", STUCK, nec/smg28.)
    const bool lockReach = lever && lock && lock->mKind == EntityKind::eSligLock && bot.IsAe() && bot.SavesMudokons() && world.mBarracks;
    going.mAbout = false;
    bool& about = going.mAbout;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed || s.mHalf != slig->mHalf || nav.CameraOf(s.mX, s.mY - 5) != nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5))
        {
            continue;
        }
        const s32 at = lockReach ? nav.NodeAt(s.mX, s.mY, s.mHalf, 20) : -1;
        const bool walledIn = at >= 0 && Domain::SligWay(nav, at, [&nav, lock](s32 n)
                                                         { return Domain::AtSligLock(nav, *lock, n); }, nullptr, &world)
                                             .empty();
        about = about || !walledIn;
    }
    return std::nullopt;
}

// A Slig the map puts there, no lever: goes to the place on its screen it is taken over from first.
std::optional<TaskStep> SligLockTask::GoToWhereTheMapSaysTheSligIsTakenOverFrom(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const Entity*& lever = going.mLever;

    // (one the map puts there: to the place on its screen it is taken over from, first)
    if (!lever && mPhase == 0)
    {
        if (!mToStand)
        {
            const s32 stand = mStand;
            mToStand = std::make_unique<GoToTask>("to where the Slig is taken over from", [stand](s32 n)
                                                  { return n == stand; });
        }
        const TaskStep step = mToStand->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mToStand.reset();
        mPhase = 1;
        bot.Log("at " + std::to_string(bot.Abe().mX) + "," + std::to_string(bot.Abe().mY) + ": the chant for Slig#" + std::to_string(mSlig));
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// A Slig is on his screen: he chants for it until it is his, or gives up after 900 frames.
std::optional<TaskStep> SligLockTask::ChantUntilTheSligIsHis(Going& going)
{
    Bot& bot = going.mBot;

    mPhase = 1;
    mGone = 0;
    if (!bot.Abe().Settled() && mFrames == 0)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (two frames at a time: the chant held on after the Slig is his is the chant that bursts it)
    mFrames += 2;
    if (mFrames > 900)
    {
        return TaskStep::Failed("the Slig wouldn't be taken over");
    }
    return TaskStep::Do(Prim::Wait(2, Btn::eChant));
}

} // namespace Bot
