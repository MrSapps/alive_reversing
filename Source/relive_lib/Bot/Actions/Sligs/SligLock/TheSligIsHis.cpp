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

// The first time: writes down that the Slig is his, and the cells and edges of the map to walk by.
std::optional<TaskStep> SligLockTask::NoteTheSligIsHis(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = going.mMe;

    if (mPhase < 2)
    {
        bot.Log("the Slig is his, at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
        mWaits = 0;
    }
    mPhase = 2;
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    return std::nullopt;
}

// It is on a lift that was called: keep the button held until it has moved.
std::optional<TaskStep> SligLockTask::KeepTheButtonHeldWhileTheLiftRides(Going& going)
{
    Bot& bot = going.mBot;
    const SligAt*& me = going.mMe;

    if (mRide != 0)
    {
        if (std::abs(me->mY - mRideY) > 3 && mRideFrames < 600)
        {
            mRideFrames += 2;
            return TaskStep::Do(Prim::Wait(2, mRide));
        }
        mRide = 0;
    }
    return std::nullopt;
}

// It has just pulled a lever: wait for what that does.
std::optional<TaskStep> SligLockTask::WaitAfterThePullOfTheLever(Going& going)
{
    if (mPullWait > 0)
    {
        mPullWait -= 2;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// The cell it stands on (between cells: wait), and the count of frames it has been stuck on one cell.
std::optional<TaskStep> SligLockTask::FindTheCellItStandsOn(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = going.mMe;

    going.mNode = nav.NodeAt(me->mX, me->mY, me->mHalf, 20);
    const s32& node = going.mNode;
    if (node < 0)
    {
        // In the air, or between cells
        return TaskStep::Do(Prim::Wait(2));
    }
    if (node != mLastNode)
    {
        mLastNode = node;
        mStuck = 0;
    }
    else if (++mStuck > 1500)
    {
        return TaskStep::Failed("the Slig got no further than " + std::to_string(me->mX) + "," + std::to_string(me->mY));
    }
    return std::nullopt;
}

// The goal of a way: the cell a lever is pulled from, or the cell a lock is spoken to from.
std::optional<TaskStep> SligLockTask::MakeTheGoalOfAWayToALockOrALever(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const bool& pulls = going.mPulls;
    const s32& pullAt = going.mPullAt;

    going.mGoalOf = [&nav, pulls, pullAt](const Entity& which)
    {
        return [&nav, &which, pulls, pullAt](s32 n)
        {
            return pulls ? n == pullAt : Domain::AtSligLock(nav, which, n);
        };
    };
    return std::nullopt;
}

// The lock open: the first of the Sligs it is to kill that it can get to, and its floor and screen.
std::optional<TaskStep> SligLockTask::ChooseTheSligToKillFirst(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const bool& open = going.mOpen;
    const s32& node = going.mNode;

    // The lock open: the Sligs it is to kill after (mKill), one at a time, the first it can get to, before anything
    // else. Its way goes to that one's floor, and on that floor the Sligs are shot as below.
    going.mHunt = nullptr;
    const Entity*& hunt = going.mHunt;
    going.mHuntLine = -1;
    s32& huntLine = going.mHuntLine;
    going.mHuntCam = -1;
    s32& huntCam = going.mHuntCam;
    for (u32 id : open ? mKill : std::vector<u32>{})
    {
        const Entity* e = world.Find(id);
        if (!e || e->mGone || world.mFleechKilled.count(id) != 0 || (e->mLive && (e->mLiveY - e->mY2) * (e->mHalf ? 2 : 1) > 60) || mKillSkip.count(id) != 0)
        {
            continue;
        }
        const s32 at = e->mLive ? nav.NodeAt(e->mLiveX, e->mLiveY, e->mHalf, 45) : Domain::SligNode(nav, *e);
        if (at < 0)
        {
            continue;
        }
        const s32 line = nav.Nodes()[at].mLine;
        const s32 cam = nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5);
        if (nav.Nodes()[node].mLine != line && Domain::SligWay(nav, node, [&](s32 n)
                                                               { return nav.Nodes()[n].mLine == line; }, nullptr, &world).empty())
        {
            // (not at once: the lift the lock sends for may be on its way. Zulag 14's at 1525 comes up as 40 opens.)
            if ((mNoWayFrames += 2) < 600)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            bot.Log("the Slig has no way to Slig#" + std::to_string(id) + ": left");
            mKillSkip.insert(id);
            mNoWayFrames = 0;
            continue;
        }
        hunt = e;
        huntLine = line;
        huntCam = cam;
        break;
    }
    return std::nullopt;
}

// Writes down which Slig it goes after (gives no step).
std::optional<TaskStep> SligLockTask::NoteWhichSligItGoesAfter(Going& going)
{
    Bot& bot = going.mBot;
    const Entity*& hunt = going.mHunt;

    if (hunt && hunt->mId != mHunted)
    {
        mHunted = hunt->mId;
        mStuck = 0;
        bot.Log("the Slig goes after Slig#" + std::to_string(hunt->mId));
    }
    return std::nullopt;
}

// AO: the lock open, and a spawner on its screen: waits for the Slig it lets out and shoots it as it comes onto this
// floor.
std::optional<TaskStep> SligLockTask::WaitForTheSligTheLockLetsOut(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lock = going.mLock;
    const SligAt*& me = going.mMe;
    const bool& open = going.mOpen;
    const Entity*& hunt = going.mHunt;

    // (AO: open, and a spawner on its screen that the lock sets going: its Slig waited for and shot as it comes onto
    // this floor, before it is burst. Zulag 2's start: "The electricity is shut down and a Slig drops down. When he
    // falls off the ledge shoot him then kill yourself"; burst at once, that Slig shot Abe at 340,694.)
    if (open && !hunt && !bot.IsAe() && mSpawnWait < 900)
    {
        const s32 cam = nav.CameraOf(me->mX, me->mY - 5);
        bool spawner = false;
        s32 spawnX = 0;
        for (const Entity& e : world.mEntities)
        {
            // (gone or not: one that has let its Slig out is marked gone)
            if (e.mKind == EntityKind::eSlig && e.mSwitch == lock->mSwitch && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam)
            {
                spawner = true;
                spawnX = e.CentreX();
            }
        }
        if (spawner)
        {
            if (mSpawnWait == 0)
            {
                bot.Log("the Slig waits for the one the lock lets out, to shoot it");
            }
            mSpawnWait += 2;
            mStuck = 0;
            for (const SligAt& s : world.mSligs)
            {
                if (!s.mPossessed && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == cam)
                {
                    const bool left = s.mX < me->mX;
                    return TaskStep::Do(Prim::Wait(2, me->mFacingLeft != left ? (left ? Btn::eLeft : Btn::eRight) : Btn::eThrow));
                }
            }
            // (one about and not yet down: waited for, facing where it comes from; gone: on)
            bool about = false;
            for (const SligAt& s : world.mSligs)
            {
                about = about || (!s.mPossessed && nav.CameraOf(s.mX, s.mY - 5) == cam);
            }
            if (about || mSpawnWait < 300)
            {
                const bool left = spawnX < me->mX;
                return TaskStep::Do(me->mFacingLeft != left && me->mMotion == 0 ? Prim::Wait(2, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(2));
            }
            mSpawnWait = 900;
        }
    }
    return std::nullopt;
}

// The lock open and none to kill: the Slig is kept for another lock or for what the plan does next, or it is burst
// (chanted until it bursts).
std::optional<TaskStep> SligLockTask::BurstTheSligOrKeepItForTheNextLock(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const bool& open = going.mOpen;
    const s32& node = going.mNode;
    const std::function<std::function<bool(s32)>(const Entity&)>& goalOf = going.mGoalOf;
    const Entity*& hunt = going.mHunt;

    if (open && !hunt)
    {
        // Another lock it can get to from here with what is open now: left to the step that opens that one
        for (const Entity& other : world.mEntities)
        {
            if (other.mKind == EntityKind::eSligLock && other.mId != mLock && other.mSwitch > 1 && world.Switch(other.mSwitch) == 0 && world.mLockCodes.count(other.mId) != 0 &&
                !Domain::SligWay(nav, node, goalOf(other), nullptr, &world).empty())
            {
                bot.Log("the Slig is kept for SligLock#" + std::to_string(other.mId));
                return TaskStep::Done();
            }
        }
        // (and so is one that a later step of the plan has go on to a lever or a lock: called anew, the next one
        // would find the lift it rode down left there. Zulag 10: levers 72, 74 and 62 one after another.)
        // (AE, saving them, the Brewery's Zulag 10: not one that has gone on to kill after its lever: it is where that took it,
        // the top floor, with no way back to the levers. Burst, and a new one called for the next.)
        const bool killedAfter = !mKill.empty() && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 10;
        if (!killedAfter && bot.PlanLater("with Slig#" + std::to_string(mSlig)) && mBurst == 0)
        {
            bot.Log("the Slig is kept for what the plan has it do next");
            return TaskStep::Done();
        }
        mBurst += 20;
        if (mBurst > 600)
        {
            return TaskStep::Failed("the Slig wouldn't burst");
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    return std::nullopt;
}

// At the lever: faces it and pulls it.
std::optional<TaskStep> SligLockTask::PullTheLever(Going& going)
{
    Bot& bot = going.mBot;
    const bool& pulls = going.mPulls;
    bool& pullLeft = going.mPullLeft;
    const s32& pullAt = going.mPullAt;
    const SligAt*& me = going.mMe;
    const s32& node = going.mNode;
    const Entity*& hunt = going.mHunt;

    // At the lever: faced, and pulled (Slig::PullLever: the lever a grid ahead of it)
    if (!hunt && pulls && node == pullAt)
    {
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (me->mFacingLeft != pullLeft)
        {
            return TaskStep::Do(Prim::Wait(2, pullLeft ? Btn::eLeft : Btn::eRight));
        }
        if (++mPullTries > 4)
        {
            return TaskStep::Failed("the Slig's pull of Lever#" + std::to_string(mLock) + " did nothing");
        }
        mPullWait = 40;
        bot.Log("the Slig pulls Lever#" + std::to_string(mLock));
        return TaskStep::Do(Prim::Wait(3, Btn::eAction));
    }
    return std::nullopt;
}

// At the lock: says "Hi" and then the code the lock wants, a word at a time.
std::optional<TaskStep> SligLockTask::SpeakToTheLock(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const Entity*& lock = going.mLock;
    const std::map<u32, std::vector<s32>>::const_iterator& code = going.mCode;
    const bool& pulls = going.mPulls;
    const SligAt*& me = going.mMe;
    const s32& node = going.mNode;
    const Entity*& hunt = going.mHunt;

    if (!hunt && !pulls && Domain::AtSligLock(nav, *lock, node))
    {
        if (lock->mState == 5 && mLastState != 5 && ++mTries > 4)
        {
            return TaskStep::Failed("the lock said no five times");
        }
        if (lock->mState != mLastState)
        {
            bot.Log("SligLock#" + std::to_string(mLock) + ": " + (lock->mState == 1 ? "it says Hi" : lock->mState == 2 ? "it says its code" : lock->mState == 3 ? "it listens" : lock->mState == 4 ? "it opens" : lock->mState == 5 ? "it says no" : "it is quiet"));
        }
        mLastState = lock->mState;
        if (mLetGo)
        {
            mLetGo = false;
            return TaskStep::Do(Prim::Wait(2));
        }
        const u32 say = Say(lock->mState, code->second, me->mMotion == 0, mHi, mSaid);
        mLetGo = say != 0 && !bot.IsAe();
        // (AO: held through the Slig's speaking stance, which says the word only if its shoulder button is still held
        // at the stance's last frame, AO's Slig::Motion_18_GameSpeak; let go after 2, it said nothing. Zulag 2's lock.)
        return TaskStep::Do(Prim::Wait(say != 0 && !bot.IsAe() ? 12 : 2, say));
    }
    return std::nullopt;
}

// Works out the way: to the Slig it is to kill, or to the lock or lever.
std::optional<TaskStep> SligLockTask::FindTheWayToWhatItIsGoingTo(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lock = going.mLock;
    const s32& node = going.mNode;
    const std::function<std::function<bool(s32)>(const Entity&)>& goalOf = going.mGoalOf;
    const Entity*& hunt = going.mHunt;
    s32& huntLine = going.mHuntLine;
    s32& huntCam = going.mHuntCam;

    // (after one to kill: onto its floor, on its screen)
    going.mHuntGoal = [&nav, huntLine, huntCam](s32 n)
    {
        return nav.Nodes()[n].mLine == huntLine && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == huntCam;
    };
    const std::function<bool(s32)>& huntGoal = going.mHuntGoal;
    going.mWay = hunt ? Domain::SligWay(nav, node, huntGoal, nullptr, &world) : Domain::SligWay(nav, node, goalOf(*lock), nullptr, &world);
    return std::nullopt;
}

// At the floor of the Slig it is to kill, and that one is not in sight: waits for it.
std::optional<TaskStep> SligLockTask::WaitForTheSligToComeInSight(Going& going)
{
    Bot& bot = going.mBot;
    const Entity*& hunt = going.mHunt;
    std::vector<s32>& way = going.mWay;

    if (hunt && way.empty())
    {
        // (there, and it isn't in sight to be shot: waited for, as long as the hold above)
        if (mHuntWaits++ > 600)
        {
            bot.Log("Slig#" + std::to_string(hunt->mId) + " never came in sight: left");
            mKillSkip.insert(hunt->mId);
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: no way to the lock it was taken over for and another shut lock it can get to: on to that one instead.
std::optional<TaskStep> SligLockTask::GoOnToAnotherLockWhenThereIsNoWay(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32& node = going.mNode;
    const Entity*& hunt = going.mHunt;
    std::vector<s32>& way = going.mWay;

    // (AO: none to what it was taken over for, and a shut lock it can get to: on to that instead, it is his and spent
    // either way. Zulag 2's path 2: come after him down off the lift's ledge, the Slig could not get back up to the lever
    // of 2427,231; "have him go to the left to the voice print machine".)
    for (const Entity& other : way.empty() && !hunt && !bot.IsAe() ? world.mEntities : NoneOf<Entity>())
    {
        if (other.mKind == EntityKind::eSligLock && other.mId != mLock && other.mSwitch > 1 && world.Switch(other.mSwitch) == 0 && world.mLockCodes.count(other.mId) != 0 &&
            !Domain::SligWay(nav, node, [&nav, &other](s32 n)
                                                                                                      { return Domain::AtSligLock(nav, other, n); }, nullptr, &world).empty())
        {
            bot.Log("the Slig can't get to #" + std::to_string(mLock) + ": on to SligLock#" + std::to_string(other.mId) + " instead");
            mLock = other.mId;
            mHi = false;
            mSaid = 0;
            mLastState = 0;
            mStuck = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

// No way to the lock or the lever: the step failed.
std::optional<TaskStep> SligLockTask::GiveUpWhenThereIsNoWay(Going& going)
{
    Bot& bot = going.mBot;
    const bool& pulls = going.mPulls;
    const SligAt*& me = going.mMe;
    std::vector<s32>& way = going.mWay;

    if (way.empty())
    {
        return TaskStep::Failed(std::string(pulls ? "the Slig has no way to the lever from " : "the Slig has no way to the lock from ") + std::to_string(me->mX) + "," + std::to_string(me->mY));
    }
    return std::nullopt;
}

// The first edge of the way, and the two cells it goes between.
std::optional<TaskStep> SligLockTask::TakeTheFirstEdgeOfTheWay(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    const s32& node = going.mNode;
    std::vector<s32>& way = going.mWay;

    going.mEdge = &edges[way[0]];
    const NavEdge& e = *going.mEdge;
    going.mFrom = &nodes[node];
    going.mTo = &nodes[e.mTo];
    return std::nullopt;
}

// The edge is a lift: stands at it and rides it.
std::optional<TaskStep> SligLockTask::StandAtTheLiftAndRideIt(Going& going)
{
    Bot& bot = going.mBot;
    const SligAt*& me = going.mMe;
    const NavEdge& e = *going.mEdge;
    const NavNode& from = *going.mFrom;
    const NavNode& to = *going.mTo;

    if (e.mKind == EdgeKind::eLift)
    {
        if (std::abs(me->mX - from.mX) > 3)
        {
            return StepTo(*me, from.mX);
        }
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mRide = to.mY > from.mY ? Btn::eDown : Btn::eUp;
        mRideY = to.mY;
        mRideFrames = 0;
        bot.Log("the Slig rides the lift at " + std::to_string(from.mX) + " to " + std::to_string(to.mY));
        return TaskStep::Do(Prim::Wait(2, mRide));
    }
    return std::nullopt;
}

// The edge is a teleporter: stands at it, pulls its lever when it has one and goes through.
std::optional<TaskStep> SligLockTask::StandAtTheTeleporterAndUseIt(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = going.mMe;
    const NavEdge& e = *going.mEdge;
    const NavNode& from = *going.mFrom;

    if (e.mKind == EdgeKind::eTeleport)
    {
        if (std::abs(me->mX - from.mX) > 3)
        {
            return StepTo(*me, from.mX);
        }
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (mPullTries >= 6)
        {
            return TaskStep::Failed("the teleporter at " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " didn't take the Slig");
        }
        // Its lever is a cell in front of the Slig, on one side or the other
        const s32 switchId = e.mFeature >= 0 ? nav.Input().mFeatures[e.mFeature].mSwitch : 0;
        bool faceLeft = me->mFacingLeft;
        for (const Entity& l : world.mEntities)
        {
            if (l.mKind == EntityKind::eLever && l.mSwitch == switchId && l.mHalf == me->mHalf && std::abs(l.mY2 - me->mY) <= 30)
            {
                faceLeft = l.CentreX() < me->mX;
            }
        }
        if (mPullTries % 2 == 1)
        {
            faceLeft = !faceLeft;
        }
        if (me->mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Wait(2, faceLeft ? Btn::eLeft : Btn::eRight));
        }
        mPullTries++;
        mPullWait = 60;
        bot.Log("the Slig pulls the lever of the teleporter at " + std::to_string(from.mX) + "," + std::to_string(from.mY));
        return TaskStep::Do(Prim::Wait(3, Btn::eAction));
    }
    return std::nullopt;
}

// Not at a lever or a teleporter: the tries of the pull start again.
std::optional<TaskStep> SligLockTask::ForgetTheTriesOfThePull(Going& going)
{
    mPullTries = 0;
    return std::nullopt;
}

// The edge is a drop off a floor's end: steps off when none of the Sligs below faces where it lands.
std::optional<TaskStep> SligLockTask::StepDownWhenNoSligFacesWhereItLands(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = going.mMe;
    const NavEdge& e = *going.mEdge;
    const NavNode& to = *going.mTo;

    if (e.mKind == EdgeKind::eFall)
    {
        // Down onto a floor with Sligs on it: when none of them faces where it lands (the walkthrough: "shoot the
        // walking Sligs before they shoot you (wait until their backs are turned)")
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (!DropClear(nav, world, to.mX, to.mY, to.mHalf, to.mX < me->mX, bot.IsAe() && bot.SavesMudokons() && mDropWaits < 900, bot.IsAe() && bot.SavesMudokons() && world.mBrewery) && mDropWaits < 2400)
        {
            mStuck = 0;
            if (mDropWaits++ == 0)
            {
                bot.Log("the Slig waits at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " until no Slig below faces it");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        if (mDropWaits > 0 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery)
        {
            bot.Log("the Slig drops off " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " after " + std::to_string(mDropWaits) + " waits");
        }
        return TaskStep::Do(Prim::Wait(2, to.mX < me->mX ? Btn::eLeft : Btn::eRight));
    }
    return std::nullopt;
}

// A walk: on through the cells that follow the same way, and where it has to stop at the end of them.
std::optional<TaskStep> SligLockTask::WorkOutHowFarItWalksOnTheSameWay(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    std::vector<s32>& way = going.mWay;
    const NavNode& from = *going.mFrom;
    const NavNode& to = *going.mTo;

    // A walk: on through the cells that follow the same way. Where it has to stand at the end of them (a lift, a
    // teleporter), the last of it is single steps.
    going.mLeft = to.mX < from.mX;
    const bool& left = going.mLeft;
    going.mStopX = to.mX;
    s32& stopX = going.mStopX;
    // (and at the end of the way: the cell a lever is pulled from is the one cell)
    going.mMustStop = false;
    bool& mustStop = going.mMustStop;
    going.mI = 1;
    std::size_t& i = going.mI;
    for (; i < way.size(); i++)
    {
        const NavEdge& next = edges[way[i]];
        // (and before it walks off a floor's end: it may have to wait there)
        if (next.mKind == EdgeKind::eLift || next.mKind == EdgeKind::eTeleport || next.mKind == EdgeKind::eFall)
        {
            mustStop = true;
            break;
        }
        if ((next.mKind != EdgeKind::eWalk && next.mKind != EdgeKind::eRoll) || (nodes[next.mTo].mX < nodes[next.mFrom].mX) != left)
        {
            break;
        }
        stopX = nodes[next.mTo].mX;
    }
    return std::nullopt;
}

// At the end of the walk it has to stop at (a lift, a teleporter, the lever cell, a beam ahead): single steps to the
// cell.
std::optional<TaskStep> SligLockTask::StopAtTheEndOfTheWalk(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const bool& pulls = going.mPulls;
    const SligAt*& me = going.mMe;
    std::vector<s32>& way = going.mWay;
    const bool& left = going.mLeft;
    s32& stopX = going.mStopX;
    bool& mustStop = going.mMustStop;
    std::size_t& i = going.mI;

    // (and short of an electric wall it would walk on into, let go at the end: the stop's cell or two. Zulag 3's path 9, the
    // lock of 2375..2476 by the wall of 2478: walked to 2413 it stopped at 2438 and its turn back touched the beam.)
    if (mustStop || (pulls && i == way.size()) || (i == way.size() && BeamAhead(nav, stopX, me->mY, me->mHalf, left)))
    {
        return StepTo(*me, stopX);
    }
    return std::nullopt;
}

// Walks on a step in the direction of the way.
std::optional<TaskStep> SligLockTask::WalkOnTowardsTheEndOfTheWalk(Going& going)
{
    Bot& bot = going.mBot;
    const bool& left = going.mLeft;

    return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
}

} // namespace Bot
