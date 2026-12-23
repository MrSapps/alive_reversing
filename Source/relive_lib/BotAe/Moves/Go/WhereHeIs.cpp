#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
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


namespace BotAe {

// Finds the map cell he stands on (gives no step).
std::optional<TaskStep> GoToTask::FindWhereHeIs(Going& going)
{
    Bot& bot = going.mBot;

    going.mCur = bot.AbeNode();
    return std::nullopt;
}

// He got off a ridden lift on its platform: the way from there is worked on foot, and he gets on again where it
// stops.
std::optional<TaskStep> GoToTask::GetBackOnTheLiftHeLeft(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    // A ridden lift begun (RideLiftStep): got off on its platform, he is on foot there, and the way from that cell on foot
    // is not the lift with the beast on it. It is worked on foot and he gets on again where it stops, whatever else the way
    // from where he stands would be. Scrabania's path 2: off at 2388,798 for the ride down to the jump off 2388,1658, he
    // walked back to 2363 to get on, rode onto the lift and got off again, over and over ("too many steps").
    if (mRideLiftEdge >= 0 && !abe.mRiding && cur >= 0)
    {
        const NavEdge& e = nav.Edges()[mRideLiftEdge];
        if ((cur == nav.Nodes()[e.mFrom].mTwin || cur == nav.Nodes()[e.mTo].mTwin || (cur == mRideLiftOff && mRideLiftOff >= 0)) && mRideLiftSteps++ < 400)
        {
            const NavNode& to = nav.Nodes()[e.mTo];
            if (std::abs(abe.mY - to.mY) > 12)
            {
                return abe.Settled() ? TaskStep::Do(Prim::Lift(to.mY)) : TaskStep::Do(Prim::Wait(1));
            }
            // (not on the platform itself: up there works the lift, Abe's lift controls, and he never gets on. A cell off it
            // first, and on there, the beast called over. Scrabania's path 2, at the bottom stop of 2388,1658 up pressed
            // over and over, the lift going nowhere; the 12-03 run got on at 2413, a cell off, and jumped from there.)
            const s32 stop = nav.Nodes()[e.mTo].mTwin;
            if (mRideLiftOff < 0 && cur == stop && nav.Nodes()[stop].mLiftStop >= 0)
            {
                const NavNode& at = nav.Nodes()[stop];
                for (s32 k = at.mFirstEdge; k < at.mFirstEdge + at.mEdgeCount && mRideLiftOff < 0; k++)
                {
                    const NavEdge& w = nav.Edges()[k];
                    const NavNode& by = nav.Nodes()[w.mTo];
                    if (w.mKind == EdgeKind::eWalk && by.mTwin >= 0 && !by.mHazard && !by.mRide && std::abs(by.mX - at.mX) <= NavGraph::GridStep(at.mHalf) && !nav.AtScreenEdge(w.mTo))
                    {
                        mRideLiftOff = w.mTo;
                    }
                }
            }
            if (mRideLiftOff >= 0 && cur != mRideLiftOff)
            {
                return abe.Settled() ? TaskStep::Do(Prim::MoveTo(nav.Nodes()[mRideLiftOff].mX, Gait::eWalk)) : TaskStep::Do(Prim::Wait(1));
            }
            std::vector<s32> lift{mRideLiftEdge};
            const Way way{abe, nav, cur, lift, false, false, false, 0, false, 0, false, e, false};
            const TaskStep on = MountStep(bot, way);
            // (got on a cell off the stop: the lift edge is not judged by where that left him)
            if (mRideLiftOff >= 0)
            {
                mLastEdge = -1;
            }
            return on;
        }
        mRideLiftEdge = -1;
        mRideLiftOff = -1;
    }
    if (abe.mRiding)
    {
        mRideLiftEdge = -1;
        mRideLiftOff = -1;
        mRideLiftSteps = 0;
    }
    return std::nullopt;
}

// He stands on no cell of the map: stand up from a crouch, or step onto the next cell.
std::optional<TaskStep> GoToTask::GetOntoAKnownCell(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    const s32& cur = going.mCur;

    if (cur < 0)
    {
        if (abe.mMove == Move::eCrouch)
        {
            // (AE, saving them: said, for the Barracks' Block 1, up and down at 2212,460 for good with nothing else said)
            const std::string said = "crouched off the nav graph at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": up";
            if (bot.IsAe() && bot.SavesMudokons() && said != mZStanceSaid)
            {
                mZStanceSaid = said;
                bot.Log(said);
            }
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        // A cell off the grid, on its floor: onto the cell first. AO puts him a cell past the last one of a camera
        // as he comes into a path (Stock Yards' path 1 from path 6: at 5760, the cells end at 5735).
        s32 near = -1;
        for (const s32 side : {-1, 1})
        {
            if (near < 0 && abe.mOnGround && abe.mMove == Move::eIdle)
            {
                near = bot.Nav().NodeAt(abe.mX + side * NavGraph::GridStep(abe.mHalfScale), abe.mY, abe.mHalfScale, 8);
            }
        }
        if (near >= 0 && mOffGraph < 5)
        {
            mOffGraph++;
            return TaskStep::Do(Prim::MoveTo(bot.Nav().Nodes()[near].mX, Gait::eWalk));
        }
        if (++mOffGraph > 5)
        {
            return TaskStep::Failed("off the nav graph at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
        }
        return TaskStep::Do(Prim::Wait(10));
    }
    mOffGraph = 0;
    return std::nullopt;
}

// Let down beside a shadow on a Slig's floor: sneak into the shadow before anything else.
std::optional<TaskStep> GoToTask::SneakIntoTheShadowBesideTheLanding(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    // Let down beside a shadow on a Slig's floor (HoistDownStep): into it before anything else, sneaking. Stood
    // where he landed, hurt and waiting for his health, he was shot there: Zulag 9's sixth level.
    if (mShadeAfterDrop >= 0)
    {
        if (cur == mShadeFrom && mShadeSteps++ < 120)
        {
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mShadeAfterDrop].mX, Gait::eSneak));
        }
        if (cur != mShadeFrom && !(nav.Nodes()[cur].mY < nav.Nodes()[mShadeFrom].mY - 20 && mShadeSteps < 300))
        {
            // (in it, or somewhere else: done with it. Still up on the ledge: on with the way down.)
            // (AE, saving them, in the Brewery: in it straight from the landing, the sneak held from the hang: the hoist did
            // what it was for, and is not learnt as one down into the shadow. Learnt so, the way down after the well was
            // a hoist to 537 with nothing beside it to step into, a landing the Slig faced, and he waited 3,000 frames
            // and was shot, four times: Zulag 9's sixth level, s22/brew/z9_57.)
            if (cur == mShadeAfterDrop && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && mLastEdge >= 0 && nav.Edges()[mLastEdge].mKind == EdgeKind::eHoistDown &&
                nav.Edges()[mLastEdge].mTo == mShadeFrom)
            {
                mLastEdge = -1;
            }
            mShadeAfterDrop = -1;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
