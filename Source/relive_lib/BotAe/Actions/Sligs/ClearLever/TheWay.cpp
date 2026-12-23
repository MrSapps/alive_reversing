#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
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

// AO: in reach of the lever where it stands already (within its box, a cell from the end it faces): pulled from
// there, turned first.
std::optional<TaskStep> ClearSligTask::PullTheLeverFromWhereItAlreadyStands(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const Entity*& lever = stepping.mLever;
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;
    s32& kennelSide = stepping.mKennelSide;

    // (in reach of the lever where it stands already: within its rectangle and a cell of its side it faces, AO's
    // Slig::Brain_Possessed's action, which pulls it from there; the Scrabanian Temple's path 3, the lever of 4009 at
    // 409, the half-scale Slig at 424..427 walked to and fro for 414 and never stood within half a cell of it)
    // (not with Slog kennels either side of it: from the side that leaves their Slogs as far to run as can be, walked to, see
    // Domain::KennelsAround)
    s32 kennelsMid = 0;
    const bool kennelsAround = lever && !bot.IsAe() && Domain::KennelsAround(world, *lever, &kennelsMid);
    if (lever && !bot.IsAe() && me.mX >= lever->mX1 && me.mX <= lever->mX2 && me.mY >= lever->mY1 - 12 && me.mY <= lever->mY2 + 12 && (!kennelsAround || at == use))
    {
        const s32 grid = NavGraph::GridStep(me.mHalf);
        const bool fromLeft = me.mX - lever->mX1 < grid;
        const bool fromRight = lever->mX2 - me.mX < grid;
        if ((fromLeft || fromRight) && (kennelSide == 0 || (kennelSide < 0 ? fromRight : fromLeft)))
        {
            const bool face = !fromLeft;
            if (me.mFacingLeft != face)
            {
                return TaskStep::Do(!bot.IsAe() && me.mMotion != 0 ? Prim::Wait(1) : Prim::Wait(bot.IsAe() ? 4 : 2, face ? Btn::eLeft : Btn::eRight));
            }
            // (pressed afresh, let go between: see below)
            mLeverStepWait = !mLeverStepWait;
            return TaskStep::Do(Prim::Wait(4, mLeverStepWait ? Btn::eAction : 0));
        }
    }
    return std::nullopt;
}

// There already (within half a cell of the cell it walks to): turned to face the lever or the Slig, then the lever
// pulled (pressed afresh each time).
std::optional<TaskStep> ClearSligTask::TurnAndPullAtTheEndOfTheWay(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    const Entity*& lever = stepping.mLever;
    bool& faceLeft = stepping.mFaceLeft;
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;

    const NavNode& goal = nav.Nodes()[use];
    // (within half a cell: a Slig walks in steps of about that, Slig::Motion_2_Walking)
    stepping.mHalf = NavGraph::GridStep(me.mHalf) / 2;
    const s32& half = stepping.mHalf;
    if (at == use || (std::abs(me.mX - goal.mX) <= half && std::abs(me.mY - goal.mY) <= 12))
    {
        // (facing it: the turn first; then the lever pulled, or the Slig to shoot waited for to be level with it)
        // (AO: the turn pressed only while it stands, see TurnOrShoot: held on to the turn's end it was a step, and at the
        // lever of 113 in the Rupture Farms return's path 11 it went to and fro between 1439 and 1464 for 7000 frames)
        if (me.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(!bot.IsAe() && me.mMotion != 0 ? Prim::Wait(1) : Prim::Wait(bot.IsAe() ? 4 : 2, faceLeft ? Btn::eLeft : Btn::eRight));
        }
        // (pressed afresh, and let go between: a press held on from the walk in is never a new one, which the Slig's
        // lever pull wants (Input().IsAnyPressed). The Rupture Farms return's path 18: held at 8732 by the lever of 8718
        // for 4000 frames.)
        if (bot.IsAe())
        {
            return TaskStep::Do(Prim::Wait(4, lever ? Btn::eAction : 0));
        }
        mLeverStepWait = !mLeverStepWait;
        return TaskStep::Do(Prim::Wait(4, lever && mLeverStepWait ? Btn::eAction : 0));
    }
    return std::nullopt;
}

// The way from where it stands to the cell it walks to, by the floors, lifts and drops a Slig can use; with none, it
// waits.
std::optional<TaskStep> ClearSligTask::FindTheWayOn(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;

    std::vector<s32>& way = stepping.mWay;
    if (!nav.FindPath(at, use, Domain::SligWaysPastWalls(nav, world, true, 0), way) || way.empty())
    {
        return TaskStep::Do(Prim::Wait(4));
    }
    return std::nullopt;
}

// The first step of that way that is not done: a walk to a cell it is within half a cell of is done.
std::optional<TaskStep> ClearSligTask::FindTheFirstStepOfTheWayThatIsNotDone(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    const s32& half = stepping.mHalf;
    std::vector<s32>& way = stepping.mWay;

    // (a walk to a cell it is within half a cell of is done: on with what follows)
    stepping.mFirst = 0;
    std::size_t& first = stepping.mFirst;
    while (first + 1 < way.size() && nav.Edges()[way[first]].mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[nav.Edges()[way[first]].mTo].mX - me.mX) <= half &&
           std::abs(nav.Nodes()[nav.Edges()[way[first]].mTo].mY - me.mY) <= 12)
    {
        first++;
    }
    const NavEdge& e = nav.Edges()[way[first]];
    const NavNode& to = nav.Nodes()[e.mTo];
    return std::nullopt;
}

// Every 200 frames the log says where the Slig is and the step it takes.
std::optional<TaskStep> ClearSligTask::NowAndThenSayWhereTheSligIs(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    const NavNode& to = nav.Nodes()[e.mTo];

    if (mLeverFrames % 200 == 0)
    {
        bot.Log("the Slig at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": " + EdgeKindName(e.mKind) + " to " + std::to_string(to.mX) + "," + std::to_string(to.mY) + " on the way to the lever");
    }
    return std::nullopt;
}

// The step is a lift: stepped onto, to within half a cell of its middle, then up or down held till it is at the stop.
std::optional<TaskStep> ClearSligTask::StepOntoALiftAndHoldTheWay(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const NavGraph& nav = bot.Nav();
    const Entity*& lever = stepping.mLever;
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    const NavNode& to = nav.Nodes()[e.mTo];

    if (e.mKind == EdgeKind::eLift)
    {
        // (on the lift: within half a cell of its middle, where a press works it, Slig::OperateLift; up or down held then
        // till it is there. Short of that, a step at a time towards the middle.)
        const s32 stop = nav.Nodes()[e.mFrom].mLiftStop;
        const s32 middle = stop >= 0 ? (nav.Input().mFeatures[static_cast<std::size_t>(stop)].mX1 + nav.Input().mFeatures[static_cast<std::size_t>(stop)].mX2) / 2 : nav.Nodes()[e.mFrom].mX;
        if (std::abs(me.mX - middle) * 2 >= NavGraph::GridStep(me.mHalf) - 2 && me.mMotion != 47 && me.mMotion != 48)
        {
            mLeverStepWait = !mLeverStepWait;
            return TaskStep::Do(mLeverStepWait ? Prim::Wait(1, me.mX > middle ? Btn::eLeft : Btn::eRight) : Prim::Wait(10));
        }
        // (AO: the first lift it rides away from his level, to be brought back for him: above)
        if (!bot.IsAe() && !lever && !mLiftReturning && mLiftBack < 0 && std::abs(bot.Abe().mY - nav.Nodes()[e.mFrom].mY) <= 30)
        {
            mLiftBack = e.mFrom;
        }
        mLiftHold = to.mY > me.mY ? 1 : -1;
        mLiftTargetY = to.mY;
        mLiftHoldFrames = 0;
        return TaskStep::Do(Prim::Wait(2, to.mY < me.mY ? Btn::eUp : Btn::eDown));
    }
    return std::nullopt;
}

// Along the floor: how far the walk goes in the same direction.
std::optional<TaskStep> ClearSligTask::FindHowFarThisWalkGoes(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    const NavNode& to = nav.Nodes()[e.mTo];

    // (along, or off the end: the way it goes, at a walk; at the cell itself, a step)
    stepping.mXWhereTheWalkEnds = to.mX;
    s32& x = stepping.mXWhereTheWalkEnds;
    for (std::size_t k = first + 1; e.mKind == EdgeKind::eWalk && k < way.size() && nav.Edges()[way[k]].mKind == EdgeKind::eWalk && nav.Edges()[way[k]].mLeft == e.mLeft; k++)
    {
        x = nav.Nodes()[nav.Edges()[way[k]].mTo].mX;
    }
    return std::nullopt;
}

// The way it goes: AO, saving them: a hoist down at a ledge's end is walked off that end, held till it is down on the
// floor below.
std::optional<TaskStep> ClearSligTask::WorkOutWhichWayItGoes(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    s32& x = stepping.mXWhereTheWalkEnds;

    // (AO, saving them: a hoist down at a ledge's end is walked off that end, held till it is down on the floor below,
    // where the next edge begins: Domain::SligWays. The Stock Yards' path 2: off 5649,317 to the left, "fall off the ledge
    // to the right then again to the left")
    const bool hoistOff = !bot.IsAe() && nav.Input().mSaves && e.mKind == EdgeKind::eHoistDown;
    stepping.mLeft = hoistOff ? NavGraph::FloorEndsBy(nav, e.mFrom) < 0 : e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall ? e.mLeft : x < me.mX;
    if (hoistOff && mLeverShotAt != -200000 - nav.Nodes()[e.mFrom].mX)
    {
        mLeverShotAt = -200000 - nav.Nodes()[e.mFrom].mX;
        bot.Log("the Slig walks off the ledge's end at " + std::to_string(nav.Nodes()[e.mFrom].mX) + " where he would hoist down");
    }
    return std::nullopt;
}

// Within half a cell of where the walk ends: it waits.
std::optional<TaskStep> ClearSligTask::StopWhenTheWalkIsDone(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& half = stepping.mHalf;
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    s32& x = stepping.mXWhereTheWalkEnds;

    if (e.mKind == EdgeKind::eWalk && std::abs(x - me.mX) <= half)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// Onto a lift's platform and the last two cells a step at a time; AO, into the kennels' zone: a step at a time over
// the cells before a screen's edge.
std::optional<TaskStep> ClearSligTask::WorkOutHowTheLastStepsAreTaken(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];

    // (onto a lift's platform a step at a time: walked, it goes on off the far side of it; and the last two cells to where
    // it is going the same, a walk going past them)
    // (AO, into the kennels' zone: a step at a time over the last cells before a screen's edge it goes over into the cell it is to stand in: stepped
    // over, it stands on the first cell of the next screen, MapFollowMe in the same frame; walked on over and let go of after, it walks on 50 px more
    // to the worst cell of that floor. The Scrabanian Temple's path 1: the Slig stood on 615 by a single step, a walk would have it at 590.)
    bool crossing = false;
    for (std::size_t k = first; mZoneCell != 0 && use == mZoneCell - 1 && k < way.size(); k++)
    {
        crossing = crossing || std::abs(nav.Nodes()[nav.Edges()[way[k]].mTo].mX - nav.Nodes()[nav.Edges()[way[k]].mFrom].mX) > 3 * NavGraph::GridStep(me.mHalf);
    }
    stepping.mStepped = e.mKind == EdgeKind::eWalk && crossing && way.size() - first <= 5;
    const bool& stepped = stepping.mStepped;
    stepping.mLast = e.mKind == EdgeKind::eWalk && ((nav.Nodes()[use].mLine == nav.Nodes()[at].mLine && std::abs(nav.Nodes()[use].mX - me.mX) <= 2 * NavGraph::GridStep(me.mHalf)) || stepped);
    return std::nullopt;
}

} // namespace BotAe
