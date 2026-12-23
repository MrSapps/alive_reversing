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
#include "../../../MapWrapper.hpp"

namespace BotAe {

// Looks for a way without the leaps out of a cover that got him shot, if it is not much longer (fills the way).
std::optional<TaskStep> GoToTask::AvoidLeapsThatGotHimShot(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;

    going.mZOther = false;
    bool& zOther = going.mZOther;
    if (!atGoal && !led && (!mZAvoid.empty() || mZSettle) && mZCoverCur >= 0)
    {
        // Without the leaps out of this cover that get him shot (ZLeap), if that is not much further round: a
        // way back the way he came is no other way
        const NavGraph::EdgeCost all = bot.EdgeCostFn(false, true);
        const std::set<s32>& avoid = mZAvoid;
        const auto without = [&](const NavEdge& e) -> s32
        {
            return avoid.count(static_cast<s32>(&e - nav.Edges().data())) ? -1 : all(e);
        };
        std::vector<s32> straight;
        s32 straightCost = 0;
        s32 otherCost = 0;
        zOther = nav.FindPath(cur, mIsGoal, without, path, &otherCost) && !path.empty() && nav.FindPath(cur, mIsGoal, all, straight, &straightCost) && otherCost <= straightCost + 150;
        if (!zOther && !mZSettle)
        {
            // None: the one of them with the least shot at him
            mZAvoid.erase(mZBest);
            mZSettle = true;
            zOther = nav.FindPath(cur, mIsGoal, without, path) && !path.empty();
        }
        if (!zOther)
        {
            path.clear();
        }
    }
    return std::nullopt;
}

// The way down lands in front of a Slig that faces it: wait where he is until the Slig has turned or gone.
std::optional<TaskStep> GoToTask::WaitForASligToTurnAwayFromTheLanding(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;
    bool& zOther = going.mZOther;

    // The way there is a drop down in front of a Slig that faces the landing now, and without it there is none,
    // or only one far longer: waited for where he is until the Slig has turned or gone. The Barracks' path 9:
    // out of the tunnel at 712,340 down to the Mudokons, "when the patrolling Slig below has left"; sent round
    // the other way he rolled back up the tunnel, which the Slig heard each time, and it never walked its beat.
    // (and with the way down timed by whoever runs this walk, the way is the one that goes down there, faced or not)
    // (AO too: Scrabania's path 1, out of the well at 3512,238 onto the Slig's floor at 3462,317, by the bell)
    if (!atGoal && !led && !zOther && !mDropTimed && mFacingWaits < 800 && !bot.GetWorld().mSligs.empty() && !bot.GetWorld().mInvisible)
    {
        std::vector<s32> now;
        std::vector<s32> later;
        s32 costNow = 0;
        s32 costLater = 0;
        const bool anyNow = nav.FindPath(cur, mIsGoal, bot.EdgeCostFn(false, true), now, &costNow) && !now.empty();
        if (nav.FindPath(cur, mIsGoal, bot.EdgeCostFn(false, true, true), later, &costLater) && !later.empty() && (!anyNow || (later[0] != now[0] && costNow > costLater + 300)))
        {
            // (AO, saving them: a Slig that has not turned in 1,200 frames never will, on a beat that has no turn in it. The Rupture Farms
            // return's path 16: the Slig of 6509 facing the landing of 6659 the whole 4,000 frames. That way down is then with it dead,
            // Domain's LandsBySlig, and this one is given up.)
            if (!bot.IsAe() && bot.SavesMudokons() && mFacingWaits >= 400)
            {
                std::vector<u32> facing;
                // (the ways down off this floor near where he waits: the one wanted has no path now, as the Slig faces it)
                for (const NavEdge& e : nav.Edges())
                {
                    const NavNode& from = nav.Nodes()[e.mFrom];
                    if (std::abs(from.mX - nav.Nodes()[cur].mX) <= 150 && std::abs(from.mY - nav.Nodes()[cur].mY) <= 10 && from.mHalf == nav.Nodes()[cur].mHalf)
                    {
                        Domain::LandsBySlig(nav, bot.GetWorld(), e, &facing, true);
                    }
                }
                std::string ids;
                for (const u32 id : facing)
                {
                    bot.SligNeverTurns(id);
                    ids += " #" + std::to_string(id);
                }
                bot.Log("Sligs that never turn:" + ids);
                const std::string waited = std::to_string(mFacingWaits * 3);
                mFacingWaits = 800;
                return TaskStep::Failed("a Slig that faces where the way down lands has not turned in " + waited + " frames: that way down is with it dead");
            }
            if (mFacingWaits++ == 0)
            {
                bot.Log("a Slig faces where the way down lands: waiting at " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " for it to turn or go");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(3));
        }
    }
    return std::nullopt;
}

// AO: a fall onto a floor where a Slog is awake is not made now: wait, up to a limit.
std::optional<TaskStep> GoToTask::WaitForASlogAtTheLanding(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;

    // AO: a fall onto a floor where a Slog is awake (after him, or waking) within reach of the landing (Bot::DangerAtLanding, the one fact for
    // portals and falls) is not made now: waited for, up to a bound (Scrabanian Temple 3: the fall 362,1152->388,1206 onto the Slog of 430,1205)
    if (!atGoal && !path.empty() && !nav.Input().mIsAe && nav.Edges()[path[0]].mKind == EdgeKind::eFall && nav.Edges()[path[0]].mFrom == cur &&
        Bot::DangerAtLanding(nav, bot.GetWorld().mSlogs, nav.Edges()[path[0]].mTo) && mLandingWait < kLandingWaitMax)
    {
        if (mLandingWait++ == 0)
        {
            bot.Log("an awake Slog on the floor the fall lands on: not now");
        }
        mSteps--;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AE: the way keeps changing as he walks it: from the fourth turn back on, the way on does not walk back.
std::optional<TaskStep> GoToTask::StopWalkingBackAndForthAlongAFloor(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;
    bool& zOther = going.mZOther;
    const NavGraph::EdgeCost& goCost = going.mGoCost;

    // AE, saving them, the Barracks: not back and forth along a floor for ever, a way that changes as he walks it. From
    // the fourth turn back on, the way on from where he is now does not walk back. The Barracks' path 5, after the
    // Shrykull's zap, on the floor of 687..812,620 for the way down to 2112,1380: at 737 (the flying mines' screen)
    // the way was the fall at 812, at 812 (the screen beside) the running jump from 737, for 33,000 frames.
    if (!atGoal && !led && !zOther && !path.empty() && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBarracks)
    {
        const NavEdge& first = nav.Edges()[path[0]];
        if (first.mKind == EdgeKind::eWalk && first.mFrom == cur)
        {
            const s32 dir = nav.Nodes()[first.mTo].mX < nav.Nodes()[cur].mX ? -1 : 1;
            if (mFlipDir != 0 && dir != mFlipDir && cur != mFlipCur && ++mFlips >= 4)
            {
                std::vector<s32> on;
                const NavGraph::EdgeCost onward = [&nav, &goCost, cur, dir](const NavEdge& e) -> s32
                {
                    return e.mFrom == cur && e.mKind == EdgeKind::eWalk && (nav.Nodes()[e.mTo].mX - nav.Nodes()[cur].mX) * dir > 0 ? -1 : goCost(e);
                };
                if (nav.FindPath(cur, mIsGoal, onward, on) && !on.empty())
                {
                    if (mFlips == 4)
                    {
                        bot.Log("back and forth along the floor at " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " " + std::to_string(mFlips) + " times: on without turning back, " + EdgeKindName(nav.Edges()[on[0]].mKind) + " to " + std::to_string(nav.Nodes()[nav.Edges()[on[0]].mTo].mX) + "," + std::to_string(nav.Nodes()[nav.Edges()[on[0]].mTo].mY));
                    }
                    path = on;
                }
            }
            const NavEdge& taken = nav.Edges()[path[0]];
            if (taken.mKind == EdgeKind::eWalk && taken.mFrom == cur)
            {
                mFlipDir = nav.Nodes()[taken.mTo].mX < nav.Nodes()[cur].mX ? -1 : 1;
                mFlipCur = cur;
            }
        }
    }
    return std::nullopt;
}

// Leading and a mine (UXB) to hop: the followers cannot hop, so turn it off first.
std::optional<TaskStep> GoToTask::TurnOffAMineTheFollowersCannotHop(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;

    // With Mudokons in tow and a UXB to hop: they can't hop, so it is turned off first
    if (mLeading && !led && !atGoal && mDisarms < 4)
    {
        bool followed = false;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            followed = followed || (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing);
        }
        if (const UxbAt* uxb = followed ? DisarmTask::OnWay(bot.GetWorld(), nav, path) : nullptr)
        {
            mDisarms++;
            bot.Log("a UXB at " + std::to_string(uxb->mX) + " is in the way of the Mudokons: turning it off");
            mDisarm = std::make_unique<DisarmTask>(uxb->mX, uxb->mY, uxb->mHalf);
            return Next(bot, "");
        }
    }
    return std::nullopt;
}

// Leading: wait for the followers behind him before the next step.
std::optional<TaskStep> GoToTask::WaitForTheFollowersToCatchUp(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    bool& led = going.mLed;

    if (led)
    {
        // Let them catch up before going on: one left behind on another screen goes back to its work
        const s32 step = NavGraph::GridStep(abe.mHalfScale);
        bool behind = false;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && std::abs(e.mLiveY - abe.mY) <= 10 && std::abs(e.mLiveX - abe.mX) > 3 * step && !ShutAwayFromHim(bot, nav, e, cur))
            {
                behind = true;
            }
        }
        // (AE, saving them: not while one of them is under, or about to come under, a thing that falls over and over:
        // waited for, it stops under it by him. Bonewerkz' path 3, Annex 7: #12015 told to follow from 1597,149 stopped
        // at 1610 under the crates of 1618..1642 with him stood there, and was crushed.)
        bool fallerBehind = false;
        for (const Entity& e : behind && bot.IsAe() && bot.SavesMudokons() ? bot.GetWorld().mEntities : NoneOf<Entity>())
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && std::abs(e.mLiveY - abe.mY) <= 10)
            {
                fallerBehind = fallerBehind || FallerBetween(bot.GetWorld(), e.mLiveX, abe.mX, e.mLiveY, e.mHalf) != nullptr;
            }
        }
        // (AE, saving them, the Brewery's path 9, Zulag 11: not stood waiting for them out in the open under a Slig in the
        // background: on to the next cover, and waited for there. Seeds 1 and 3 with the path 2 work: down off the cover at
        // 1262,1440 with the six, he stood at 1412,1500 under the Slig of 1365..1417 for 60 frames as they caught up, it
        // turned and shot him and the one behind him, -5 and -6.) (Nor stood up in a cover he crouches in: 1412,1500 is one,
        // and stood there 70 frames for them, the Slig of 1417 turned and shot him, then the one behind him as he rolled on,
        // seed 1 with the path 2 work and the fixes here, -6. Down in it, he waits for them there.)
        const bool openUnderZ = bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && abe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && abe.mPath == 9 &&
                                (!nav.Nodes()[cur].mZCover || abe.mMove != Move::eCrouch) && ZShooterAbout(nav, bot.GetWorld(), abe.mX, abe.mY);
        if (behind && mLeadWaits < 60 && !fallerBehind && !openUnderZ)
        {
            mLeadWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(10));
        }
        mLeadWaits = 0;
    }
    return std::nullopt;
}

// AE: do not drop onto a floor beside a Greeter: wait up there until it is off the landing.
std::optional<TaskStep> GoToTask::WaitForAGreeterToLeaveTheLanding(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;

    // (AE, saving them: not down onto a floor by a Greeter: it zaps whatever is within 60 of it once it is after him
    // (Greeter::VUpdate, Brain_4_Chase), and its beam sets it after him. Waited for, from up there, until it is well off
    // the landing or going away from it. FeeCo's path 10, the 3rd time: the drop 1337,340 -> 1362,460 onto the beat of the
    // Greeter of 1350..1374, zapped as he landed, 18 times; the run from it got no further to Terminal 5's #2008, #2009.)
    if (!atGoal && bot.IsAe() && bot.SavesMudokons() && !path.empty() && mGreeterLandWaits < 1500 && abe.Settled())
    {
        const NavEdge& leap = nav.Edges()[path[0]];
        const NavNode& land = nav.Nodes()[leap.mTo];
        if ((leap.mKind == EdgeKind::eFall || leap.mKind == EdgeKind::eHoistDown || leap.mKind == EdgeKind::eHop || leap.mKind == EdgeKind::eRunJump) &&
            std::abs(land.mY - nav.Nodes()[cur].mY) > 20)
        {
            for (const Entity& g : bot.GetWorld().mEntities)
            {
                if (g.mKind != EntityKind::eGreeter || g.mGone || !g.mLive || g.mHalf != land.mHalf || std::abs(g.mLiveY - land.mY) > 20)
                {
                    continue;
                }
                const s32 dx = land.mX - g.mLiveX;
                const bool toward = (dx < 0) == g.mLiveFacingLeft;
                const bool chasing = g.mState == 3 || g.mState == 4 || g.mState == 6;
                if (chasing || std::abs(dx) < 100 || (toward && std::abs(dx) < 160))
                {
                    if (mGreeterLandWaits == 0)
                    {
                        bot.Log("Greeter#" + std::to_string(g.mId) + " at " + std::to_string(g.mLiveX) + " by where the " + EdgeKindName(leap.mKind) + " lands at " +
                                std::to_string(land.mX) + "," + std::to_string(land.mY) + ": waiting for it to go off");
                    }
                    mGreeterLandWaits++;
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
        }
    }
    return std::nullopt;
}

// AE, leading: a run leg once begun is run to its end; a used-up go-ahead is cleared.
std::optional<TaskStep> GoToTask::FinishTheRunLegWithFollowers(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();

    // AE, saving them, the Barracks: leading Mudokons, not out of a cover into the open while a Slig in the background on
    // their side of him will face him there. Its burst is aimed at him, 16 short of him a bullet (Bullet's eZBullet_3),
    // and finds the one that follows a step behind him: one hit kills it. Block 1's #6027, led from the lift's cover at
    // 612,480 up the lift (in the open between the covers of 412 and 352) and off its top to the cover of 687..765: the
    // ride and the walk only when the Slig of 511..563 or 550..654 on the Mudokon's side has its back to him (raw sweeps,
    // bk/runs/b6: 3 starts of 50 lived, each with its back turned).
    // (and the Brewery's Zulag 11, up the lift of 2162 with the ones he leads under the Slig of 2050..2128,1439: "Go up the
    // lift when the Slig faces left")
    // (AE, the Barracks, leading: a run leg begun is run to the end, then he is at rest on the stop: nothing asks again before)
    if (mLeadRunUntil >= 0)
    {
        if (static_cast<s32>(abe.mFrame) < mLeadRunUntil && static_cast<s32>(abe.mFrame) >= mLeadRunFrom)
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1, static_cast<s32>(abe.mFrame) - mLeadRunFrom < mLeadRunHeldNow ? mLeadRunBits : 0u));
        }
        mLeadRunUntil = -1;
    }
    if (mLeadGoUntil >= 0 && abe.Settled() && abe.mMove == Move::eIdle && static_cast<s32>(abe.mFrame) - mLeadGoFrom > 12)
    {
        mLeadGoUntil = -1;
    }
    return std::nullopt;
}

// A hold in cover goes on while he is not settled (a bullet hurt him there).
std::optional<TaskStep> GoToTask::StayInCoverWhileTheHoldLasts(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;

    going.mWindowOwnsCrossing = bot.GetWorld().mBarracks;
    const bool& windowOwnsCrossing = going.mWindowOwnsCrossing;
    // (a hold in progress goes on while he is not settled (a bullet that hurt him in the cover: motion 7): the rest of Next would walk him on)
    if (!atGoal && !path.empty() && LeadHoldKeeps(windowOwnsCrossing, mLeadZSince, abe.Settled()))
    {
        mSteps--;
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// Finds whether the next step stays inside one cover: a walk inside a cover is free (gives no step).
std::optional<TaskStep> GoToTask::FindIfTheStepStaysInOneCover(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const bool& windowOwnsCrossing = going.mWindowOwnsCrossing;

    // (a step to a place whose whole box is in the same cover is no crossing: the legs are from cover to cover, the walk inside one cover is free;
    // the leg to the next cover begins at the last such place)
    going.mStepInCover = windowOwnsCrossing && !path.empty() && nav.Edges()[path[0]].mKind == EdgeKind::eWalk &&
                             StepStaysInCover(nav, nav.Nodes()[nav.Edges()[path[0]].mTo].mX, nav.Nodes()[nav.Edges()[path[0]].mTo].mY, abe.mX, abe.mY);
    return std::nullopt;
}

// Out of cover under Sligs in the background: the crossing is timed so that none sees him.
std::optional<TaskStep> GoToTask::CrossOpenGroundWatchedByBackgroundSligs(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;

    if (!atGoal && !(mLeadGoUntil >= 0 && static_cast<s32>(abe.mFrame) < mLeadGoUntil))
    {
        TaskStep zStep = TaskStep::Done();
        if (ZWatched(bot, nav, path, cur, zStep))
        {
            return zStep;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
