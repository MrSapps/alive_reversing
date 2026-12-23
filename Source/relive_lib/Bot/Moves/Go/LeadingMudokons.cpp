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

#include "Helpers.hpp"

namespace Bot {

// AO: a follower above him can step off its ledge: stop waiting, it is called down instead.
std::optional<TaskStep> GoToTask::StopWaitingWhenAFollowerAboveCanStepOff(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    // (AO, saving them: not on from the ledge and waited for there: one that follows does not drop down after him by itself, it is
    // called down, below. The Rupture Farms return's path 2, #1003 on the ledge of 340..415,692: he waited at 565,796 for 120 frames,
    // it stood at 415 until it was back at its work, three times, "the Mudokon keeps wandering off".)
    if (mAwayNode >= 0 && mLeading && bot.SavesMudokons() && abe.mOnGround)
    {
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && e.mFollowing && e.mHalf == abe.mHalfScale && e.mLiveY <= abe.mY - 40 &&
                nav.CameraOf(e.mLiveX, e.mLiveY - 5) == nav.CameraOf(abe.mX, abe.mY - 5) && Domain::AoStepOffEdge(nav, e.mLiveX, e.mLiveY, e.mHalf, nav.Nodes()[cur].mLine) >= 0)
            {
                mAwayNode = -1;
                mLeadWaits = 0;
                break;
            }
        }
    }
    return std::nullopt;
}

// Leading: move on from under the drop and wait for the followers to come down and catch up.
std::optional<TaskStep> GoToTask::WaitBelowTheDropForFollowers(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    if (mAwayNode >= 0)
    {
        if (cur != mAwayNode && ++mAwayTries <= 3)
        {
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mAwayNode].mX, Gait::eWalk));
        }
        // Until they have dropped down and caught up
        const s32 step = NavGraph::GridStep(abe.mHalfScale);
        bool behind = false;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && (std::abs(e.mLiveY - abe.mY) > 10 || std::abs(e.mLiveX - abe.mX) > 3 * step) && !ShutAwayFromHim(bot, nav, e, cur))
            {
                behind = true;
            }
        }
        if (behind && mLeadWaits < 45)
        {
            mLeadWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(10));
        }
        mAwayNode = -1;
        mLeadWaits = 0;
    }
    return std::nullopt;
}

// Leading: finds the way the followers can go by (fills the path, whether he is at the goal, whether he leads).
std::optional<TaskStep> GoToTask::FindTheWayTheFollowersCanTake(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    std::vector<s32>& path = going.mPath;
    going.mAtGoal = mIsGoal(cur);
    const bool& atGoal = going.mAtGoal;
    going.mLed = false;
    bool& led = going.mLed;
    if (!atGoal && mLeading)
    {
        const NavGraph::EdgeCost all = bot.EdgeCostFn();
        // (AE, saving them all: a roll that is one only for a drill over it that is stopped for good is walked by them. The
        // Mudomo vault's path 15: its floor of 719 under the drills that sorry to the angry worker stops, to the portal)
        const World& world = bot.GetWorld();
        const auto standable = [&nav, &world](s32 n)
        {
            const NavNode& node = nav.Nodes()[n];
            return !nav.CeilingOver(node.mX, node.mY, node.mHalf) && world.SweepOver(node.mX, node.mY, node.mHalf) == nullptr;
        };
        // (AE, saving them all, the Brewery: a drop onto a trap door that is open now goes on down through it, for them as
        // for him: the way on from the door's cells is the fall through it, which needs it open. Zulag 9's path 17: off the
        // floor of 600..725,880 onto the Glukkon's door 194 at 550..600,980, open, down to 1140: "bring the two Mudokons
        // down through the series of gaps in the floors"; refused as a drop onto a shut door, #1005 and #2011 were never
        // led on from 880, s22/brew/z9b73.)
        const auto openBelow = [&nav, &world](const NavEdge& e)
        {
            {
                return false;
            }
            const NavFeature& trap = nav.Input().mFeatures[e.mOnTrap];
            return world.Switch(trap.mSwitch) == (trap.mStartClosed ? 1 : 0);
        };
        // (AO, saving them: not off a lift's stop by a fall, where a way without that will do: AoLeadFallOffLift)
        const bool aoLift = bot.SavesMudokons();
        for (s32 pass = aoLift ? 0 : 1; pass < 2 && !led; pass++)
        {
            // (AO, saving them: and not off a floor's end where the follower, falling on at its walk, lands on a live mine or UXB,
            // where another end will do: Domain::AoFollowerLandsOnBomb. The Stock Yards' path 2, #10007 off 5510,315 onto
            // Mine#8014, three times dead.)
            led = nav.FindPath(cur, mIsGoal, [&all, &standable, &openBelow, &nav, &world, aoLift, pass](const NavEdge& e) -> s32
                               {
                                   if (pass == 0 && AoLeadFallOffLift(nav, e))
                                   {
                                       return -1;
                                   }
                                   if (openBelow(e))
                                   {
                                       return kLeadThroughOpenCost;
                                   }
                                   if (!(e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift))
                                   {
                                       return -1;
                                   }
                                   const s32 c = all(e);
                                   return c >= 0 && aoLift && Domain::AoFollowerLandsOnBomb(nav, world, e) ? c + Domain::kLandOnBombCost : c;
                               },
                               path) &&
                  !path.empty();
        }
    }
    return std::nullopt;
}

// AE: two or more following with a fast drill ahead: split them up before the drill.
std::optional<TaskStep> GoToTask::SplitUpFollowersBeforeAFastDrill(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    bool& led = going.mLed;
    return std::nullopt;
}

// AE: a slam door keeps a follower from him: press the foot switch that works it, come back, call the follower.
std::optional<TaskStep> GoToTask::PressTheFootSwitchForAFollowerShutAway(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();

    // (AE, saving them, the Brewery: one of them a slam door keeps from him, the foot switch that works that door on his
    // side of it, on his floor: he steps on it, back to where he was, and follow me. Zulag 13 (path 20): the doors of 2362
    // and 2462 on the floor of 1260, each with a plate a cell or two on past it that anyone stepping on works, so that the
    // first of them over it shuts the door on the ones behind. "Be patient, moving ahead one section at a time".)
    if (mPlateStage > 0 && abe.Settled() && abe.mMove == Move::eIdle)
    {
        // (steps: walk to x; hop from x; -1: on the plate, the trip there done)
        if (mPlateStep >= static_cast<s32>(mPlateTrip.size()) || ++mPlateStage > 40)
        {
            if (mPlateStage > 40)
            {
                bot.Log("the trip to the foot switch went wrong: follow me from here");
            }
            mPlateStage = 0;
            mPlateTrip.clear();
            return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        }
        const std::array<s32, 3> step = mPlateTrip[mPlateStep];
        if (step[1] == 2)
        {
            mPlateStep++;
            return TaskStep::Do(Prim::Wait(2));
        }
        if (step[1] == 0)
        {
            mPlateStep++;
            return TaskStep::Do(Prim::MoveTo(step[0], Gait::eWalk));
        }
        if (abe.mX != step[0])
        {
            return TaskStep::Do(Prim::MoveTo(step[0], Gait::eWalk));
        }
        if (abe.mFacingLeft != (step[2] != 0))
        {
            return TaskStep::Do(Prim::Face(step[2] != 0));
        }
        mPlateStep++;
        return TaskStep::Do(Prim::Press(Btn::eHop));
    }
    return std::nullopt;
}

// AE: keep the foot switch of a slam door pressed while the followers come through.
std::optional<TaskStep> GoToTask::KeepTheSlamDoorOpenForTheFollowers(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    return std::nullopt;
}

} // namespace Bot
