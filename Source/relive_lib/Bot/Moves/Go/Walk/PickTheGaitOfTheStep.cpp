#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "Walking.hpp"

namespace Bot {

// HOW: run, sneak, walk or roll by what the flags say; and if the way goes on under something low, from the run into
// the roll.
std::optional<TaskStep> GoToTask::PickTheGaitOfTheStep(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const bool sweepWalk = way.mSweepWalk;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    bool& sneak = walk.mSneak;
    bool& slurgRun = walk.mSlurgRun;
    bool& outrun = walk.mOutrun;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    bool& dash = walk.mDash;
    const NavNode& to = *walk.mTo;
    Gait& gait = walk.mGait;
    bool& flier = walk.mFlier;
    bool& fleech = walk.mFleech;

    if (outrun || mHurry || fleech || (flier && !sneak) || (dash && !sneak))
    {
        gait = Gait::eRun;
        // And if the way goes on under something low, from the run straight into the roll: stopping to
        // crouch there is where he was shot (the Mines' path 2, at 3287,1240)
        std::size_t rollEnd = last;
        while (rollEnd + 1 < path.size() && nav.Edges()[path[rollEnd + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[rollEnd + 1]].mLeft == first.mLeft)
        {
            rollEnd++;
        }
        const s32 dir = first.mLeft ? -1 : 1;
        if (rollEnd > last && (to.mX - here.mX) * dir >= 5 * cell && nav.Condition(nav.Edges()[path[rollEnd]], nullptr, nullptr) == false)
        {
            // (AO, in a hurry, a roll that ends at the edge of a drop the way goes on down: on off it rolling and run on as
            // he lands, no stop crouched at the edge. "Begin rolling on the next screen and falling to the floor": the
            // Scrabs' nest's camera 10, whose Scrab's lead over him decides the hoist of camera 11.)
            if (mHurry && (!bot.IsAe() || mRollOff) && rollEnd + 1 < path.size())
            {
                const NavEdge& off = nav.Edges()[path[rollEnd + 1]];
                // (on after it the same way along the floor, or the way ends with the landing: on from there)
                const bool on = rollEnd + 2 >= path.size() || (nav.Edges()[path[rollEnd + 2]].mLeft == first.mLeft &&
                    (nav.Edges()[path[rollEnd + 2]].mKind == EdgeKind::eWalk || nav.Edges()[path[rollEnd + 2]].mKind == EdgeKind::eRoll || nav.Edges()[path[rollEnd + 2]].mKind == EdgeKind::eRunJump));
                if (off.mKind == EdgeKind::eFall && off.mLeft == first.mLeft && on)
                {
                    Prim roll = Prim::RunRoll(to.mX - dir * cell, nav.Nodes()[off.mTo].mX);
                    roll.mAfter = static_cast<u32>(first.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
                    mLastEdge = path[rollEnd + 1];
                    bot.Log("in a hurry: rolled on off the edge at " + std::to_string(nav.Nodes()[off.mFrom].mX));
                    return TaskStep::Do(roll);
                }
            }
            return TaskStep::Do(Prim::RunRoll(to.mX - dir * cell, nav.Nodes()[nav.Edges()[path[rollEnd]].mTo].mX));
        }
        // Too short a run for that, with Fleeches led a way that is timed against them: crouched at once
        // and rolled the whole of it (a roll is as quick as a run; walked and then crouched, the 100 px
        // over the Mudanchee vault's path 2 lock took 72 frames)
        if (rollEnd > last && fleech && bot.KeepsTo() && nav.Condition(nav.Edges()[path[rollEnd]], nullptr, nullptr) == false)
        {
            // (with three cells to run in, from the run into the roll all the same: no stop to crouch)
            if ((to.mX - here.mX) * dir >= 3 * cell)
            {
                return TaskStep::Do(Prim::RunRoll(to.mX - dir * cell, nav.Nodes()[nav.Edges()[path[rollEnd]].mTo].mX));
            }
            // (not from over a hoist: down there is the way down it. A cell on first.)
            bool overHoist = false;
            for (s32 i = here.mFirstEdge; i < here.mFirstEdge + here.mEdgeCount; i++)
            {
                overHoist = overHoist || nav.Edges()[i].mKind == EdgeKind::eHoistDown;
            }
            if (overHoist)
            {
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[first.mTo].mX, Gait::eWalk));
            }
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[rollEnd]].mTo].mX, Gait::eRoll));
        }
    }
    else if (sneak)
    {
        gait = slurgRun ? Gait::eRun : Gait::eSneak;
    }
    else if (sweepWalk)
    {
        // (the pace the timing was worked out for)
        gait = Gait::eWalk;
    }
    return std::nullopt;
}

} // namespace Bot
