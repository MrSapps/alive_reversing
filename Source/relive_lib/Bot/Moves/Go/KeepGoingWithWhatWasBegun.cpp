#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Moves/Table.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"

#include "Helpers.hpp"

namespace Bot {

// He began a climb down off a ledge and its floor in one go: keep the down button held until he is on the floor
// below.
std::optional<TaskStep> GoToTask::KeepClimbingDown(Going& going)
{
    Bot& bot = going.mBot;

    // (AO: up two hoists in one go, begun hung from the lower ledge with the mines clear for all of it (ChainClear): up held on every frame until
    // he hangs from the upper one, with no gate, replan or other goal in between)
    // (AO: down from a ledge by a hoist-down to the floor under it and off its end, begun with the mines clear for all of it (DescentGap): down held
    // while he climbs over and hangs and lets go, then the way off the end held from the landing, until he is under the floor)
    if (mDescend > 0)
    {
        const AbeState& abeNow = bot.Abe();
        if (abeNow.mMove == Move::eDead || ++mDescend > 220 || abeNow.mY > mDescendFloor + 40)
        {
            mDescend = 0;
        }
        else
        {
            mSteps--;
            const bool landed = abeNow.mMove != Move::eHang && abeNow.mOnGround && abeNow.mY >= mDescendFloor - 5;
            return TaskStep::Do(Prim::Wait(1, landed ? (mDescendLeft ? Btn::eLeft : Btn::eRight) : Btn::eDown));
        }
    }
    return std::nullopt;
}

// He began a climb up two ledges in one go: keep the up button held until he hangs from the upper ledge.
std::optional<TaskStep> GoToTask::KeepClimbingUp(Going& going)
{
    Bot& bot = going.mBot;

    if (mChain > 0)
    {
        const AbeState& abeNow = bot.Abe();
        const NavNode& upper = bot.Nav().Nodes()[static_cast<std::size_t>(mChainTo)];
        if ((abeNow.mMove == Move::eHang && abeNow.mY <= upper.mY + 4) || ++mChain > 150 || abeNow.mMove == Move::eDead)
        {
            mChain = 0;
        }
        else
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1, Btn::eUp));
        }
    }
    return std::nullopt;
}

// AO: the walk ran on into the jump through the portal, so this step is over: the portal is the next step.
std::optional<TaskStep> GoToTask::FinishAfterRunningOnToThePortal(Going& going)
{
    if (mRanOnThrough)
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

// AO: the doves of a bird portal on the way are gone: walk off its screen and back before going on.
std::optional<TaskStep> GoToTask::LeaveTheBirdPortalScreenFirst(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    // (AO, saving them: off the screen of a bird portal whose doves are gone first, DovesOffStep; then on as before)
    if (mDovesOff)
    {
        const TaskStep off = mDovesOff->Next(bot, lastFailed);
        if (off.mKind == TaskStep::Kind::ePrim)
        {
            return off;
        }
        mDovesOff.reset();
        if (off.mKind == TaskStep::Kind::eFailed)
        {
            return off;
        }
    }
    return std::nullopt;
}

// AO: let out of a bird portal onto Paramites that team up: throw a piece of meat down for them before going on.
std::optional<TaskStep> GoToTask::ThrowMeatForTheParamites(Going& going)
{
    Bot& bot = going.mBot;

    if (mArrivalFeed > 0)
    {
        TaskStep fed;
        if (ArrivalFeedStep(bot, fed))
        {
            return fed;
        }
    }
    return std::nullopt;
}

// AE: stay on the lift's rope, short of a drill across the shaft, until the drill has passed.
std::optional<TaskStep> GoToTask::HoldTheLiftBeforeTheDrill(Going& going)
{
    Bot& bot = going.mBot;

    // (AE, saving them, the Brewery: a lift ride held short of a drill across its shaft, ShaftHoldStep)
    if (mShaftHold > 0)
    {
        TaskStep held;
        if (ShaftHoldStep(bot, held))
        {
            return held;
        }
    }
    return std::nullopt;
}

// AE: he has run off the floor a teleporter let him out on: that step is over, he does not go back to the landing.
std::optional<TaskStep> GoToTask::FinishWhenTheRunOffTheTeleporterIsDone(Going& going)
{
    Bot& bot = going.mBot;
    return std::nullopt;
}

// AE: let out of a teleporter where the way on is off its screen: run off the end of that floor as he lands.
std::optional<TaskStep> GoToTask::RunOffTheTeleporterFloorAtOnce(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    return std::nullopt;
}

// AO: landed from a jump on the beast with more screen to ride: carry on at a run, do not slide to a stop.
std::optional<TaskStep> GoToTask::KeepRunningAfterTheRiddenJump(Going& going)
{
    Bot& bot = going.mBot;

    // (AO: landed at a run from a ridden jump over a screen of a Slig in the background, with more of that screen to ride:
    // on at a run from the landing, not let go to slide to a stop there. Scrabania's path 6, in from path 4: over the gap
    // of 1414 at a run, down at 1539, slid to 1611 under the Slig of 1321 and shot, six times.)
    if (mRunOnTo != 0)
    {
        const AbeState& abe = bot.Abe();
        const s32 to = mRunOnTo;
        if (abe.mRiding && abe.mOnGround && abe.mMove == Move::eRun && to != abe.mX)
        {
            mRunOnTo = 0;
            bot.Log("on at a run from the landing to " + std::to_string(to));
            return TaskStep::Do(Prim::MoveTo(to, Gait::eRun));
        }
        mRunOnTo = abe.mMove == Move::eAir ? mRunOnTo : 0;
    }
    return std::nullopt;
}

// AE: remember since when the Slig that can hear him has faced the way it faces (gives no step).
std::optional<TaskStep> GoToTask::NoteWhichWayTheListeningSligFaces(Going& going)
{
    Bot& bot = going.mBot;

    {
        mHushFacing = -1;
        mHushKnown = false;
    }
    return std::nullopt;
}

// A Slig was sent to a flying mine: its next step.
std::optional<TaskStep> GoToTask::ContinueTakingTheSligToTheFlyingMine(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    if (mBombSlig)
    {
        const TaskStep step = mBombSlig->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("the Slig did not get to the flying mine: " + step.mWhy);
        }
        mBombSlig.reset();
        return Next(bot, "");
    }
    return std::nullopt;
}

// A mine on the floor (UXB) is being turned off: the next step of that.
std::optional<TaskStep> GoToTask::ContinueTurningTheMineOff(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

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

// He is on his way back into the shadow: the next step of that.
std::optional<TaskStep> GoToTask::ContinueBackIntoTheShadow(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    if (mBack)
    {
        const TaskStep step = mBack->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("not back in the shadow: " + step.mWhy);
        }
        mBack.reset();
        mLedgeToward = false;
        mLedgeAway = false;
        return Next(bot, "");
    }
    return std::nullopt;
}

// Standing in a shadow: remember that cell as a safe one to go back to (gives no step).
std::optional<TaskStep> GoToTask::RememberTheShadowAsSafe(Going& going)
{
    Bot& bot = going.mBot;

    {
        const s32 at = bot.AbeNode();
        if (at >= 0 && bot.Nav().Nodes()[at].mHidden)
        {
            mSafeNode = at;
        }
    }
    return std::nullopt;
}

// A lift is being called: the next step of that.
std::optional<TaskStep> GoToTask::ContinueCallingTheLift(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    if (mLiftCall)
    {
        const TaskStep step = mLiftCall->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("couldn't call the lift: " + step.mWhy);
        }
        mLiftCall.reset();
        return Next(bot, "");
    }
    return std::nullopt;
}

// The lever that stops the drill in the way is being pulled: the next step of that.
std::optional<TaskStep> GoToTask::ContinuePullingTheLeverThatStopsTheDrill(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;

    if (mStop)
    {
        const TaskStep step = mStop->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (mFallerLead > 0)
        {
            bot.Log("(faller lead " + std::to_string(mFallerLead) + ": " + mStop->Name() + (step.mKind == TaskStep::Kind::eDone ? " done)" : " failed: " + step.mWhy + ")"));
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log(mStop->Name() + " didn't work: " + step.mWhy);
        }
        mStop.reset();
        return Next(bot, "");
    }
    return std::nullopt;
}

} // namespace Bot
