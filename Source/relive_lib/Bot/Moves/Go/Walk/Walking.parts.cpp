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

// HOW (AO): a running jump whose run-up starts on the first cell of a screen: no stop there, at a run and off at its
// takeoff.
std::optional<TaskStep> GoToTask::RunStraightFromTheFirstCellOfAScreenIntoARunningJump(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;

    // (AO: a running jump whose run-up starts on the first cell of a screen, at the end of the walk onto it from the other
    // screen, or back at it, he being past it already: no stop there, at a run from where he is and off at its takeoff. That
    // cell can't be stood on: come onto it from the other screen he is a cell or two past it before he stands, and a walk
    // back onto it takes him over the edge again. The Rupture Farms return's path 3, Zulag 2's door 1, the jump over the
    // mines of 1477..1526 from 1264: from 1314 back to 1264, out at 615 and in again at 1289, for ever. Measured by hand
    // (rfr/h3k*.txt, h3j*.txt): at a run from 615 over the edge, or from a stand at 1314, off at 1439 or 1464 he is over them
    // onto 1589..1614.)
    if (!bot.IsAe() && abe.mOnGround)
    {
        for (std::size_t k = 0; k < path.size() && k < 6; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            if (e.mKind == EdgeKind::eRunJump)
            {
                const NavNode& start = nav.Nodes()[e.mFrom];
                const s32 dir = e.mLeft ? -1 : 1;
                const bool ahead = (e.mX - abe.mX) * dir > 0;
                // (the screen's first cell, and he on the other screen by its edge or on this one past it)
                const bool across = nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(start.mX, start.mY - 5);
                if (nav.AtScreenEdge(e.mFrom) && ahead && start.mHalf == abe.mHalfScale && ((across && k <= 2) || (abe.mX - start.mX) * dir > 0))
                {
                    mLastEdge = path[k];
                    Prim jump = Prim::RunJump(e.mX, e.mLeft);
                    jump.mX2 = e.mX2;
                    jump.mX3 = e.mX3;
                    return TaskStep::Do(jump);
                }
                break;
            }
            if (e.mKind != EdgeKind::eWalk)
            {
                break;
            }
        }
    }
    return std::nullopt;
}

// HOW (AO): in a hurry, a walk along plain floor the way of a running jump that comes next, its takeoff three cells
// or more ahead.
std::optional<TaskStep> GoToTask::RunOnTowardsARunningJumpInAHurry(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const bool led = way.mLed;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;

    // (AO: a walk along plain floor the way of a running jump that comes next, its takeoff three cells or more ahead: the
    // walk and the jump in one, at a run, as the Slog's chase takes it. Run to the cell its run-up starts from, the stop
    // slid him two to three cells past it, under the ledge and out of the run-up. The Rupture Farms return's path 10: run
    // from 315 for the jump at 1389 up to the ledge of 1464,216, he stood at 1464,316, the Slig of 1539 turned to him, and
    // the way off its floor was back three cells for the run-up: shot at 1375. The way the Slog chased him, the same jump
    // from the run caught the ledge every time.)
    // (AO: in a hurry, with his own bird portal open at the end of the walk: a running jump asked for with it three cells ahead is taken into it
    // (Abe::CheckForPortalAndRunJump), and that is the way in with a Scrab after him, no walk back to a cell to stand in it. The Scrabanian
    // Temple's path 8, the last way back: landed at 1514 past the portal's cell of 1489, and caught on the walk back.)
    if (!bot.IsAe() && mHurry && abe.mOnGround && !led)
    {
        const bool left = first.mLeft;
        for (std::size_t k = 0; k < path.size() && k < 8; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            if (e.mKind == EdgeKind::ePortal && e.mFeature >= 0)
            {
                s32 takeoff = 0;
                if (PortalJump(bot.GetWorld(), nav, e, abe.mX, left, abe.mHalfScale, &takeoff))
                {
                    bot.Log("a running jump into his open bird portal from " + std::to_string(takeoff) + ": taken in at a run");
                    mLastEdge = path[k];
                    return TaskStep::Do(Prim::RunJump(takeoff, left));
                }
                break;
            }
            if (e.mKind != EdgeKind::eWalk || e.mLeft != left)
            {
                break;
            }
        }
    }
    return std::nullopt;
}

// HOW (AO): the walk's run into a running jump (RunIntoJump), not past a Slig seen on the floor, not into an open
// bird portal.
std::optional<TaskStep> GoToTask::RunIntoARunningJumpFromTheWalk(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const bool led = way.mLed;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;

    if (!bot.IsAe() && abe.mOnGround && !led && !bot.GetBombCycle().Any())
    {
        s32 k = RunIntoJump(nav, path, abe.mX, abe.mHalfScale);
        // (not past a Slig seen on that floor: the walk's own way by it, sneaked or waited for, is the way)
        for (const SligAt& slig : k >= 0 ? bot.GetWorld().mSligs : NoneOf<SligAt>())
        {
            const s32 takeoff = nav.Nodes()[nav.Edges()[path[static_cast<std::size_t>(k)]].mFrom].mX;
            if (!slig.mPossessed && slig.mHalf == abe.mHalfScale && std::abs(slig.mY - abe.mY) <= 45 && slig.mX >= std::min(abe.mX, takeoff) - 200 && slig.mX <= std::max(abe.mX, takeoff) + 200)
            {
                k = -1;
            }
        }
        // (AO: not a jump that takes off facing an open bird portal three cells on: he jumps into it instead. Rupture Farms'
        // path 15, the pit of the portal of 8761: chanted open for the way back, the run into the jump at 8682 up the hoist
        // of 8732 took him through it to 8582,316, and the rock sack's ledge was out of reach.)
        if (k >= 0)
        {
            const NavEdge& e = nav.Edges()[path[static_cast<std::size_t>(k)]];
            const s32 takeoff = e.mKind == EdgeKind::eHoistUp ? nav.Nodes()[e.mFrom].mX - (first.mLeft ? -1 : 1) * 2 * NavGraph::GridStep(abe.mHalfScale) : e.mX;
            if (JumpIntoOpenPortal(bot.GetWorld(), nav, takeoff, nav.Nodes()[e.mFrom].mY, first.mLeft, abe.mHalfScale))
            {
                if (mRunIntoJumpTold != -2 - path[static_cast<std::size_t>(k)])
                {
                    mRunIntoJumpTold = -2 - path[static_cast<std::size_t>(k)];
                    bot.Log("no running jump at " + std::to_string(takeoff) + ": an open bird portal ahead would take him in; walked instead");
                }
                k = -1;
            }
        }
        if (k >= 0)
        {
            const NavEdge& e = nav.Edges()[path[static_cast<std::size_t>(k)]];
            const bool hoist = e.mKind == EdgeKind::eHoistUp;
            const bool left = first.mLeft;
            const s32 takeoff = hoist ? nav.Nodes()[e.mFrom].mX - (left ? -1 : 1) * 2 * NavGraph::GridStep(abe.mHalfScale) : e.mX;
            if (mRunIntoJumpTold != path[static_cast<std::size_t>(k)])
            {
                mRunIntoJumpTold = path[static_cast<std::size_t>(k)];
                bot.Log("on at a run into the running jump at " + std::to_string(takeoff) + " to " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + (hoist ? " up the hoist" : "") + ", no stop before it");
            }
            mLastEdge = path[static_cast<std::size_t>(k)];
            Prim jump = Prim::RunJump(takeoff, left);
            if (!hoist)
            {
                jump.mX2 = e.mX2;
                jump.mX3 = e.mX3;
            }
            return TaskStep::Do(jump);
        }
    }
    return std::nullopt;
}

// HOW (AO): back a cell for a run up to a running jump: the walk to its takeoff and the jump in one, at a run.
std::optional<TaskStep> GoToTask::WalkBackACellForARunUp(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;

    // (AO: back a cell for a run up to a running jump (RunJumpStep): the walk to its takeoff and the jump in one, at a run)
    if (mJumpBackedUp && !bot.IsAe() && path.size() >= 2 && nav.Edges()[path[1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[1]].mLeft == first.mLeft)
    {
        mJumpBackedUp = false;
        const NavEdge& jumpEdge = nav.Edges()[path[1]];
        mLastEdge = path[1];
        Prim jump = Prim::RunJump(jumpEdge.mX, jumpEdge.mLeft);
        jump.mX2 = jumpEdge.mX2;
        jump.mX3 = jumpEdge.mX3;
        return TaskStep::Do(jump);
    }
    return std::nullopt;
}

// WHERE: as far as the walk goes the same way, and not on through an electric wall others can turn on.
std::optional<TaskStep> GoToTask::FindHowFarTheWalkGoesTheSameWay(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;

    // As far as the walk goes the same way
    // (and not on through an electric wall that others can turn on while he walks to it: he stops before it and
    // looks again. Zulag 13: the Mudokons under him go over the plates of its walls' switches behind him.)
    const auto othersSet = [&](s32 edge)
    {
        const s32 feature = nav.Edges()[edge].mFeature;
        if (feature < 0 || nav.Input().mFeatures[feature].mKind != FeatureKind::eBarrier || !nav.Input().mFeatures[feature].mBeam)
        {
            return false;
        }
        for (const Entity& plate : bot.GetWorld().mEntities)
        {
            if (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mInputs[0] == 1 && plate.mSwitch == nav.Input().mFeatures[feature].mSwitch)
            {
                return true;
            }
        }
        return false;
    };
    walk.mRun = 0;
    std::size_t& run = walk.mRun;
    while (run + 1 < path.size() && nav.Edges()[path[run + 1]].mKind == EdgeKind::eWalk && nav.Edges()[path[run + 1]].mLeft == first.mLeft)
    {
        run++;
    }
    walk.mWall = 0;
    std::size_t& wall = walk.mWall;
    while (wall <= run && !othersSet(path[wall]))
    {
        wall++;
    }
    return std::nullopt;
}

// WHEN: stopped two cells short of an electric wall, looked at again, waited for up to 150 frames.
std::optional<TaskStep> GoToTask::StopShortOfAnElectricWallOthersTurnOn(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& run = walk.mRun;
    std::size_t& wall = walk.mWall;

    // (one of those he stops two cells short of, and goes from there through the whole of it and a cell on in one
    // go: the cell next to it is in its reach, and a cell in it one to die in. Zulag 13: at 1362 by the wall at
    // 1375, and at 2012 in the one at 2000, as the Mudokons under him turned them on.)
    // Not while a Mudokon that follows him is near a plate that works it, about to go over it.
    if (wall <= run && wall <= 1 && mWallWaits < 150)
    {
        const s32 sw = nav.Input().mFeatures[nav.Edges()[path[wall]].mFeature].mSwitch;
        bool near = false;
        for (const Entity& mud : bot.GetWorld().mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || mud.mGone || !mud.mLive || !mud.mFollowing)
            {
                continue;
            }
            for (const Entity& plate : bot.GetWorld().mEntities)
            {
                near = near || (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mInputs[0] == 1 && plate.mSwitch == sw && std::abs(mud.mLiveY - plate.mY2) <= 30 && std::abs(mud.mLiveX - plate.CentreX()) < 75);
            }
        }
        if (near)
        {
            if (mWallWaits++ == 0)
            {
                bot.Log("a Mudokon following him is by a plate that works the electric wall ahead: waits");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

// WHERE: on through the whole of the wall and a cell on in one go, or the stop before it.
std::optional<TaskStep> GoToTask::GoThroughAnElectricWallInOneGo(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& run = walk.mRun;
    std::size_t& wall = walk.mWall;

    mWallWaits = 0;
    walk.mLast = run;
    std::size_t& last = walk.mLast;
    if (wall <= run && wall <= 1)
    {
        last = wall;
        while (last + 1 <= run && nav.Edges()[path[last + 1]].mFeature == nav.Edges()[path[wall]].mFeature)
        {
            last++;
        }
        last = std::min(run, last + 1);
    }
    else if (wall <= run)
    {
        last = wall - 2;
    }
    return std::nullopt;
}

// WHERE: with followers no further than three cells; short of the drills the sweep found; or the roll through them.
std::optional<TaskStep> GoToTask::LimitTheWalkToWhatIsLedAndTheDrills(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const bool led = way.mLed;
    const std::size_t sweepStop = way.mSweepStop;
    const std::size_t sweepRoll = way.mSweepRoll;
    std::size_t& last = walk.mLast;

    if (led)
    {
        last = std::min<std::size_t>(last, 3);
    }
    if (sweepStop <= last)
    {
        last = sweepStop - 1;
    }
    if (sweepRoll > 0)
    {
        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[std::min(last, sweepRoll - 1)]].mTo].mX, Gait::eRoll));
    }
    return std::nullopt;
}

// WHERE (AO): a step from one screen's floor to the next's that leaves fewer than four cells to where this ends is no
// place for a run.
std::optional<TaskStep> GoToTask::StopShortOfAnEdgeThatLeavesNoRoomToStop(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    std::size_t& last = walk.mLast;

    // AO: a step from one screen's floor to the next's (the game puts him across what lies between) that
    // leaves fewer than four cells to where this ends is no place for a run: he comes out of it at
    // speed with no room to stop, and off a ledge's end. Up to it as ever, and over it at a walk.
    // (not where he is not to stop at all, chased on into a running jump after it: the Paramonian Temple's escape, cams 6
    // and 9, over 4336 -> 3687 into the jump over the gap at 3612, over 1264 -> 615 into the jump up to the ledge at 440.
    // Walked over, he stopped past the edge, and the Paramites after him or below had him.)
    walk.mRunOnInto = mChased && last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[last + 1]].mLeft == first.mLeft;
    return std::nullopt;
}

// WHERE (AO): the walk's end is moved back so that a stop is not made less than four cells after a screen crossing.
std::optional<TaskStep> GoToTask::LeaveRoomToStopAfterAScreenCrossing(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const bool& runOnInto = walk.mRunOnInto;

    if (!bot.IsAe() && !runOnInto)
    {
        const s32 step = NavGraph::GridStep(nav.Nodes()[cur].mHalf);
        for (std::size_t k = 0; k <= last; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            if (std::abs(nav.Nodes()[e.mTo].mX - nav.Nodes()[e.mFrom].mX) > 3 * step && last - k < 4)
            {
                if (k == 0)
                {
                    return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[last]].mTo].mX, Gait::eWalk));
                }
                // (and where the cell before the step over is in the screen's void past its edge, where the pilot takes a walk
                // to it as done as soon as he is by it (Pilot's MoveTo): on over the edge at a walk. The Rupture Farms return's
                // path 11: told to walk to 2288,316, 240 into its screen, he stood at 2338 with the walk done every frame for
                // 400 frames, three times, and the path was given up.)
                const s32 beforeX = nav.Nodes()[e.mFrom].mX;
                const s32 camX = (beforeX >= 0 ? beforeX / 1024 : (beforeX - 1023) / 1024) * 1024;
                // (as far as over it, that is, and no further, with what follows still to say how and when: the Sligs, the
                // shadows. Gone on at once, he walked from 2463 to 615 by the Stock Yards' path 3 Slig of 1314, out of the
                // shadow at 1614 and into its sight.)
                if (beforeX - camX < 256 || beforeX - camX > 624)
                {
                    last = k;
                    break;
                }
                last = k - 1;
                break;
            }
        }
    }
    return std::nullopt;
}

// HOW (AE): a Slig that stands guard between him and a hoist three cells on: up it by a running jump.
std::optional<TaskStep> GoToTask::RunUpAHoistPastAGuardSligInAE(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    // AE: a Slig that stands guard between him and a hoist three cells on: up it by a running jump
    if (last + 1 < path.size() && nav.Edges()[path[last]].mTo == nav.Edges()[path[last + 1]].mFrom)
    {
        const s32 takeoff = JumpUpPastGuard(nav, bot.GetWorld(), cur, nav.Edges()[path[last + 1]], mHurry);
        if (takeoff != 0)
        {
            bot.Log("past the Slig that stands guard at a running jump from " + std::to_string(takeoff) + " that catches the hoist behind it");
            mLastEdge = path[last + 1];
            // (past one that waits for a noise: it hears the run and turns to him, and one hit is certain. 11 frames to the hang and the
            // pull up after, about 35 in all; no failed try. A second hit is.)
            const SligAt* heard = Sentry(bot.GetWorld(), nav.Nodes()[cur].mX, nav.Nodes()[cur].mY, nav.Nodes()[cur].mHalf);
            if (heard && heard->mWaitsForNoise)
            {
                bot.ExpectAHit(kHitExpectedFrames);
            }
            return TaskStep::Do(Prim::RunJump(takeoff, first.mLeft));
        }
    }
    return std::nullopt;
}

// HOW (AE): a Slig that stands guard on this floor between him and a well, its back to him: through it at a run and
// into the well.
std::optional<TaskStep> GoToTask::RunPastAGuardSligIntoAWellInAE(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    // AE: a Slig that stands guard on this floor between him and a well, its back to him: through it at a
    // run and into the well without stopping. The run is heard, and it turns to it, which is nine frames it
    // sees nothing in; by then he is past it and sliding into the well, where nothing hurts him. Measured
    // in the Barracks' first path, up the hoist at 1987,1400 behind the guard at 1962 with the well at
    // 1912: in the well 12 frames after the run began, not hit. (Hopped, he lands on the well and stands
    // there: dead. Walked or sneaked he is in front of it for a second.)
    if (bot.IsAe() && last + 1 < path.size())
    {
        const NavEdge& into = nav.Edges()[path[last + 1]];
        const NavNode& from = nav.Nodes()[cur];
        const NavNode& end = nav.Nodes()[nav.Edges()[path[last]].mTo];
        const s32 way = first.mLeft ? -1 : 1;
        const SligAt* guard = Sentry(bot.GetWorld(), from.mX, from.mY, from.mHalf);
        if (into.mKind == EdgeKind::eWell && into.mWell >= 0 && guard && (guard->mX - from.mX) * way > 0 && (end.mX - guard->mX) * way > 0 && (end.mX - from.mX) * way >= 3 * NavGraph::GridStep(from.mHalf) &&
            guard->mFacingLeft == first.mLeft)
        {
            const NavFeature& well = nav.Input().mFeatures[into.mWell];
            bot.Log("past the Slig that stands at " + std::to_string(guard->mX) + " at a run and into the well at " + std::to_string(end.mX) + " without stopping");
            mLastEdge = path[last + 1];
            return TaskStep::Do(Prim::RunWell(way > 0 ? well.mX1 : well.mX2, way < 0));
        }
    }
    return std::nullopt;
}

// HOW: the flags of the walk: sneak, run, hold, the cell he is on.
std::optional<TaskStep> GoToTask::StartTheGaitFlags(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;

    // Sligs on this floor: quietly near a sleeping one, and past one that is awake only where he can't see
    walk.mSneak = false;
    walk.mSlurgRun = false;
    walk.mSlogSneak = false;
    walk.mSlurgStop = -1;
    walk.mOverhead = false;
    walk.mZRun = false;
    walk.mZHold = false;
    walk.mTrailX = 0;
    walk.mOutrun = false;
    walk.mHere = &nav.Nodes()[cur];
    const NavNode& here = *walk.mHere;
    walk.mCell = NavGraph::GridStep(here.mHalf);
    walk.mDash = false;
    walk.mPastItAny = false;
    walk.mNearsItAny = false;
    return std::nullopt;
}

// HOW (AO): a Slog awake that an invisible switch ahead sets on him: at a run from here, over the switch and on.
std::optional<TaskStep> GoToTask::RunOverAnAngerSwitchAheadOfAnAwakeSlog(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    bool& outrun = walk.mOutrun;

    // (AO: a Slog awake that an invisible switch on the way ahead sets on him, its anger switch: at a run from here,
    // over the switch and on. Snuck up to it, he was caught as he got going. Zulag 2's path 10, the Slog on the ledge
    // over the door and the switch of 453..578: "Run to the right and jump to a hidden ledge above the Employee
    // Status Screen".)
    for (const Entity& slog : nav.Input().mIsAe ? NoneOf<Entity>() : bot.GetWorld().mEntities)
    {
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[5] <= 1 || bot.GetWorld().Switch(slog.mInputs[5]) != 0)
        {
            continue;
        }
        for (std::size_t i = 0; i < path.size() && i < 20 && !outrun; i++)
        {
            const NavNode& at = nav.Nodes()[nav.Edges()[path[i]].mTo];
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind == FeatureKind::eSwitchZone && f.mSwitch == slog.mInputs[5] && f.mA == 0 && at.mX >= f.mX1 && at.mX <= f.mX2 && at.mY >= f.mY1 - 10 && at.mY <= f.mY2 + 10)
                {
                    outrun = true;
                }
            }
        }
    }
    return std::nullopt;
}

// WHEN: no further than the cell before a Slurg; waited for up to 80 frames (mSlurgWaits).
std::optional<TaskStep> GoToTask::StopTheCellBeforeASlurg(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    mHiding = 0;
    // No further than the cell before a Slurg
    for (std::size_t i = 1; i <= last && mSlurgWaits < 80 && !bot.GetWorld().mFleechesAsleep.empty() && !mFleechAwakeHere && !bot.GetWorld().mInvisible; i++)
    {
        const NavNode& cellAt = nav.Nodes()[nav.Edges()[path[i]].mTo];
        if (bot.GetWorld().SlurgBy(cellAt.mX, cellAt.mY, cellAt.mHalf))
        {
            last = i - 1;
            break;
        }
    }
    return std::nullopt;
}

// WHEN: no further than the cell before a motion detector's sweep, and walked in it a step at a time, each timed
// between its passes.
std::optional<TaskStep> GoToTask::WalkAStepAtATimeInAMotionDetectorsSweep(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;

    // No further than the cell before a motion detector's sweep, and walked in it: a step at a time there, each
    // one timed between its passes (Bot::BeamHolds, which only stops him standing or walking). AO's Stock
    // Yards path 6: run into from a screen off, the three over the floor of 233 had him at 4461 every time.
    walk.mBeamWalk = false;
    bool& beamWalk = walk.mBeamWalk;
    for (std::size_t i = 0; i <= last && (!bot.GetWorld().mBeams.empty() || !bot.GetWorld().mBeamAreas.empty()); i++)
    {
        const NavNode& cellAt = nav.Nodes()[nav.Edges()[path[i]].mTo];
        if (!bot.GetWorld().BeamSwept(cellAt.mX, cellAt.mY, cellAt.mHalf))
        {
            continue;
        }
        if (i > 0 && !bot.GetWorld().BeamSwept(here.mX, here.mY, here.mHalf))
        {
            last = i - 1;
        }
        else
        {
            beamWalk = true;
        }
        break;
    }
    return std::nullopt;
}

// WHERE (AO): the first cell of the next screen, or the edge of the screen of a Slig in the background that shoots
// into the foreground, is no place to stop: one cell on.
std::optional<TaskStep> GoToTask::DoNotStopAtTheFirstCellOfTheNextScreen(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    // (AO: nor on over the edge of the screen of a Slig in the background that shoots into the foreground (Domain::ZShotScreen)
    // where a cover is the first or second cell in: walked into it and stopped there (the rule below takes him one cell on),
    // and ZWatched times the open from there. Run in, he is on its screen before ZWatched sees one, and slides on past the
    // cover into the open. Scrabania's path 6, from the lift at 4611,1757 to the well of 3562: run in over 3687, he slid to
    // 3587 and was shot at 3645 by the Slig of 3603 going back for the cover of 3662, 30 deaths and stuck. Walked
    // in, the guide's "walk behind the rock".)
    if (!bot.IsAe() && !abe.mRiding && !Domain::ZShotScreen(nav, bot.GetWorld(), cur))
    {
        for (std::size_t i = 0; i < last && i + 1 < path.size(); i++)
        {
            const NavEdge& in = nav.Edges()[path[i]];
            const NavEdge& next = nav.Edges()[path[i + 1]];
            if (!CrossesAScreenEdge(walk, i) || in.mLeft != first.mLeft || !Domain::ZShotScreen(nav, bot.GetWorld(), in.mTo))
            {
                continue;
            }
            if (nav.Nodes()[in.mTo].mZCover || (next.mKind == EdgeKind::eWalk && next.mLeft == first.mLeft && nav.Nodes()[next.mTo].mZCover))
            {
                last = i;
            }
            break;
        }
    }
    return std::nullopt;
}

// WHERE (AO): not the last cell before a screen crossing: a walk's stop slides him on over it.
std::optional<TaskStep> GoToTask::DoNotStopRightBeforeAScreenCrossing(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    if (!bot.IsAe() && last + 1 < path.size() && !CrossesAScreenEdge(walk, last) && CrossesAScreenEdge(walk, last + 1) && nav.Edges()[path[last + 1]].mLeft == first.mLeft)
    {
        last++;
    }
    return std::nullopt;
}

// WHERE (AO): where the way goes on down off the end of the floor onto the other screen: walked on off it, as the
// fall it is.
std::optional<TaskStep> GoToTask::WalkOnOffTheEndOfTheFloorOntoTheOtherScreen(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    // (and where the way goes on down off the end of the floor at that edge, onto the other screen: walked on off it, as
    // the fall it is. Monsaic Lines' path 1: stopped for at 6384,657, he slid over onto 5754,677 and walked back for it.)
    if (!bot.IsAe() && last + 1 < path.size())
    {
        const NavEdge& off = nav.Edges()[path[last + 1]];
        if (off.mKind == EdgeKind::eFall && off.mLeft == first.mLeft && std::abs(nav.Nodes()[off.mTo].mX - nav.Nodes()[off.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[cur].mHalf))
        {
            mLastEdge = path[last + 1];
            return TaskStep::Do(Prim::WalkOff(first.mLeft));
        }
    }
    return std::nullopt;
}

// WHERE (AO): the same one more cell on.
std::optional<TaskStep> GoToTask::DoNotStopRightBeforeAWalkOffTheScreen(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    if (!bot.IsAe() && last + 1 < path.size())
    {
        const NavEdge& over = nav.Edges()[path[last]];
        const NavEdge& on = nav.Edges()[path[last + 1]];
        if (std::abs(nav.Nodes()[over.mTo].mX - nav.Nodes()[over.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[cur].mHalf) && on.mKind == EdgeKind::eWalk && on.mLeft == first.mLeft)
        {
            last++;
        }
    }
    return std::nullopt;
}

// HOW (AE, saving them all): unseen for a while only, and a low stretch where the walk ends: run to its mouth and on
// into the roll.
std::optional<TaskStep> GoToTask::RunToTheMouthOfALowStretchWhileUnseen(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& run = walk.mRun;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;

    // (AE, saving them all: unseen for a while only, and a low stretch the same way where the walk ends: run to its mouth
    // and on down into the roll, with no stop there. FeeCo's path 3, the power of the lock of 1087,1880 (95 frames and
    // the fade): run to 999, rolled to 937 and stopped, 11 frames coming up out of it and a crouch before the roll on
    // under the fence at 912; the power out at 924 and he was shot at 837 by the Slig of 1037.)
    if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mInvisible && bot.UnseenMerged() && last == run && first.mKind == EdgeKind::eWalk && last + 1 < path.size() &&
        nav.Edges()[path[last + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[last + 1]].mLeft == first.mLeft)
    {
        std::size_t end = last + 1;
        while (end + 1 < path.size() && nav.Edges()[path[end + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[end + 1]].mLeft == first.mLeft)
        {
            end++;
        }
        const s32 mouth = nav.Nodes()[nav.Edges()[path[last]].mTo].mX;
        if (std::abs(mouth - here.mX) >= 2 * NavGraph::GridStep(here.mHalf))
        {
            Prim roll = Prim::MoveTo(nav.Nodes()[nav.Edges()[path[end]].mTo].mX, Gait::eRoll);
            roll.mRunUp = mouth;
            return TaskStep::Do(roll);
        }
    }
    return std::nullopt;
}

// HOW: the gait the bot asks for this step; a run is left for a walk a few cells short of its end; a run over a
// screen's edge is from a full run.
std::optional<TaskStep> GoToTask::TakeTheGaitOfTheStep(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    bool& beamWalk = walk.mBeamWalk;

    walk.mTo = &nav.Nodes()[nav.Edges()[path[last]].mTo];
    walk.mGait = bot.GaitFor(static_cast<s32>(last) + 1);
    Gait& gait = walk.mGait;
    if (gait == Gait::eRun && mTopGait != Gait::eRun)
    {
        gait = mTopGait;
    }
    if (beamWalk && gait == Gait::eRun)
    {
        gait = Gait::eWalk;
    }
    // A run is left for a walk a few cells short of its end (Kinematics::mRunLeave2), counted in the world's x: over
    // a screen's edge those cells aren't there to go, so a stop fewer than that past one is made from a full run
    // (Rupture Farms' path 16: run from 3562 onto the short floor that ends at 4424, stopped for at 4361, he slid
    // off its end). Walked.
    // (with a Slog after him on his floor, run still where the floor goes on past the stop as far as the run slides him:
    // at a walk they catch him. Scrabania's path 9: off the well at 3362 for the portal at 4561, the two from 1386 and 1571
    // after him, walked to the stop at 4336 over the screen's edge, and caught there.)
    bool slogAfter = false;
    for (const SlogAt& slog : bot.GetWorld().mSlogs)
    {
        slogAfter = slogAfter || (slog.mChasing && !slog.mAsleep && std::abs(slog.mY - here.mY) <= 30);
    }
    bool slides = true;
    if (slogAfter)
    {
        const NavNode& stopAt = nav.Nodes()[nav.Edges()[path[last]].mTo];
        const s32 cell = NavGraph::GridStep(stopAt.mHalf);
        const s32 ahead = nav.NodeAt(stopAt.mX + (first.mLeft ? -1 : 1) * (Kinematics{}.mRunLeave2 / 2 + 1) * cell, stopAt.mY, stopAt.mHalf);
        slides = ahead < 0 || nav.Nodes()[ahead].mLine != stopAt.mLine;
    }
    for (std::size_t i = 0; i <= last && gait == Gait::eRun && slides; i++)
    {
        if (CrossesAScreenEdge(walk, i) && static_cast<s32>(last - i) < Kinematics{}.mRunLeave2 / 2)
        {
            gait = Gait::eWalk;
        }
    }
    return std::nullopt;
}

// HOW: one asleep on the next screen, which is not there to be seen until he is on it: by where the level has it.
std::optional<TaskStep> GoToTask::SneakPastASleepingSligOnTheNextScreen(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    bool& sneak = walk.mSneak;
    const NavNode& here = *walk.mHere;

    // (and one asleep on the next screen, which is not there to be seen until he is on it: by where the
    // level has it. The Mudomo vault's path 4: the run from 662,1000 to the lever under three of them at
    // 1012 was begun a screen away and woke them.)
    for (const Entity& e : bot.GetWorld().mEntities)
    {
        if (e.mKind != EntityKind::eFleech || e.mGone || e.mInputs[0] == 0 || e.mHalf != here.mHalf || bot.GetWorld().mFleechKilled.count(e.mId) != 0 ||
            nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(here.mX, here.mY - 5))
        {
            continue;
        }
        const s32 reach = (150 + 40) / (here.mHalf ? 2 : 1);
        for (std::size_t i = 0; i <= last; i++)
        {
            const NavNode& on = nav.Nodes()[nav.Edges()[path[i]].mTo];
            sneak = sneak || (std::abs(e.CentreX() - on.mX) <= reach && std::abs(e.mY2 - on.mY) <= 200 / (here.mHalf ? 2 : 1) && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(on.mX, on.mY - 5));
        }
    }
    return std::nullopt;
}

// HOW (AO): a Slig asleep, which a step heard within its TLV's wake distance wakes.
std::optional<TaskStep> GoToTask::SneakPastASleepingSligInAO(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    bool& sneak = walk.mSneak;
    const NavNode& here = *walk.mHere;

    // (AO: and a Slig asleep, which a step heard within its TLV's wake distance wakes (Slig::Brain_Sleeping, a walk's
    // noise): Zulag 3's Door #3, path 7, walked past the one at 1453 on the way back to the door, woken, and shot there)
    for (const Entity& e : nav.Input().mIsAe ? NoneOf<Entity>() : bot.GetWorld().mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mState != 1 || e.mHalf != here.mHalf || e.mSwitch > 1)
        {
            continue;
        }
        bool asleep = true;
        for (const SligAt& live : bot.GetWorld().mSligs)
        {
            asleep = asleep && !(live.mHalf == e.mHalf && !live.mAsleep && std::abs(live.mX - e.CentreX()) < 120 && std::abs(live.mY - e.mY2) <= 45);
        }
        const s32 reach = (std::max(1, static_cast<s32>(e.mInputs[2])) * NavGraph::GridStep(here.mHalf) + 40);
        for (std::size_t i = 0; asleep && i <= last; i++)
        {
            const NavNode& on = nav.Nodes()[nav.Edges()[path[i]].mTo];
            sneak = sneak || (std::abs(e.CentreX() - on.mX) <= reach && std::abs(e.mY2 - on.mY) <= 60 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(on.mX, on.mY - 5));
        }
    }
    return std::nullopt;
}

// HOW: a flying Slig about and no shadow to stand in: at a run.
std::optional<TaskStep> GoToTask::RunPastAFlyingSligWithNoShadowToStandIn(Walking& walk)
{
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;

    // A flying Slig about and no shadow to stand in (the reflex takes him to one if there is): at a run
    walk.mFlier = false;
    bool& flier = walk.mFlier;
    for (const FlierAt& f : bot.GetWorld().mFliers)
    {
        flier = flier || (f.mHalf == here.mHalf && std::abs(f.mY - here.mY) < 220 && std::abs(f.mX - here.mX) < 1000);
    }
    return std::nullopt;
}

// HOW: a Fleech awake on his screen crawls faster than he walks and slower than he runs; invisible, nothing hears or
// sees him.
std::optional<TaskStep> GoToTask::RunFromAFleechAwakeOnHisScreen(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    const NavNode& here = *walk.mHere;

    // A Fleech awake on his screen: it crawls faster than he walks and slower than he runs
    walk.mFleech = false;
    bool& fleech = walk.mFleech;
    for (const RockAt& f : bot.GetWorld().mFleechesAwake)
    {
        fleech = fleech || (f.mHalf == here.mHalf && nav.CameraOf(f.mX, f.mY - 5) == nav.CameraOf(here.mX, here.mY - 5));
    }
    // (invisible, nothing hears or sees him and the clock is running)
    if (bot.GetWorld().mInvisible)
    {
        sneak = false;
        fleech = true;
    }
    if (mFleechAwakeHere)
    {
        sneak = false;
        fleech = true;
    }
    return std::nullopt;
}

// WHEN (AO): a Scrab on a ledge over his floor that is ahead of him, or not far enough behind: waited for where he
// is, up to 600 frames.
std::optional<TaskStep> GoToTask::WaitForAScrabOnALedgeOverHisFloor(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;

    // AO: a Scrab on a ledge over his floor that is ahead of him, or not far enough behind: waited for where he is until it
    // is, then at a run (below). It stays up there while he is under its ledge, and comes down off it after him.
    // (The Scrabanian Temple's door 8: "The Scrab above won't jump off as long as you stay under the ledge. When the
    // Scrab is to the left then start running right with the Scrab in hot pursuit. Jump to the ledge and pull the
    // lever". Gone at once, it came down at his back as he climbed to the lever.)
    // (not in a hurry: a dash past one is the run without a wait, ScrabWellLureTask's, the nest's camera 10 with the Scrab of
    // its floor coming)
    if (!bot.IsAe() && mLedgeScrabWaits < 600 && !mHurry)
    {
        const s32 way = first.mLeft ? -1 : 1;
        for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
        {
            const bool overHead = scrab.mY < here.mY - 30 && here.mY - scrab.mY <= 150 && nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30) >= 0;
            // (behind him is some 20 back and facing away: its beat there is 4386..4461 over him at 4411)
            const bool behind = (scrab.mX - here.mX) * way <= -20 && scrab.mFacesLeft == (way > 0);
            if (!scrab.mPossessed && scrab.mHalf == here.mHalf && overHead && std::abs(scrab.mX - here.mX) < 700 && !behind)
            {
                if (mLedgeScrabWaits++ == 0)
                {
                    bot.Log("a Scrab on the ledge over him at " + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + " is not behind him yet: waiting under it");
                }
                return TaskStep::Do(Prim::Wait(2));
            }
        }
    }
    return std::nullopt;
}

// HOW: a Scrab loose on his floor: there is only running; unseen with a floor Sligs watch on the way: run like a
// chase.
std::optional<TaskStep> GoToTask::RunFromAScrabLooseOnHisFloor(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    bool& fleech = walk.mFleech;

    // A Scrab loose on his floor: there is only running
    walk.mChased = false;
    bool& chased = walk.mChased;
    walk.mUnseenChase = false;
    bool& unseenChase = walk.mUnseenChase;
    // (and unseen with a floor Sligs watch on the way: the power runs out, so it is run like a chase,
    // with no stop for a roll, a drop or a climb. Feeco's path 3 gives 235 frames for a way that takes
    // about that.)
    // (when it is a crossing the power is for: a thing used unseen keeps the pace it was timed at)
    for (std::size_t k = 0; bot.GetWorld().mInvisible && bot.InvisRun() && !chased && k < path.size(); k++)
    {
        const NavNode& ahead = nav.Nodes()[nav.Edges()[path[k]].mTo];
        if (Domain::SligWatched(nav, bot.GetWorld(), ahead.mX, ahead.mY, ahead.mHalf))
        {
            sneak = false;
            fleech = true;
            chased = true;
            unseenChase = true;
        }
    }
    return std::nullopt;
}

// HOW: each Scrab about, by where it is and whether it is after him.
std::optional<TaskStep> GoToTask::RunFromEachScrabOnHisFloor(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    const NavNode& here = *walk.mHere;
    bool& fleech = walk.mFleech;
    bool& chased = walk.mChased;

    for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
    {
        // (or one in the air over his floor, on its way down to it: the Mudanchee trial's first, let in by
        // the plate that sends him there)
        const bool dropsIn = scrab.mY < here.mY - 30 && scrab.mY > here.mY - 260 && nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30) < 0 &&
                             nav.NodeAt(scrab.mX, here.mY, here.mHalf, 30) >= 0;
        // (AO: or on a ledge over his floor, which it comes down off to him as he goes by under it, and on after him: the
        // Scrabanian Temple's door 8, walked to the lever of 6002 under the one on the ledge at 694, it jumped down on him)
        const bool overHead = !bot.IsAe() && scrab.mY < here.mY - 30 && here.mY - scrab.mY <= 150 && nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30) >= 0;
        if (!scrab.mPossessed && scrab.mHalf == here.mHalf && (std::abs(scrab.mY - here.mY) <= 30 || dropsIn || overHead) && std::abs(scrab.mX - here.mX) < 700)
        {
            // (one shut in behind a gate is no reason to wake the Fleeches he is sneaking by: the
            // Mudanchee vault's path 4, where the run to the lock woke the four asleep round it)
            // (nor one behind a wall)
            if (Domain::GateBetween(nav, bot.GetWorld(), scrab.mX, here.mX, here.mY, here.mHalf) || Domain::WallBetween(nav, scrab.mX, here.mX, here.mY, here.mHalf))
            {
                continue;
            }
            sneak = false;
            fleech = true;
            chased = true;
        }
    }
    return std::nullopt;
}

// HOW: a Slog up on his floor, or about to be, is the same.
std::optional<TaskStep> GoToTask::RunFromASlogUpOnHisFloor(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    const NavNode& here = *walk.mHere;
    bool& fleech = walk.mFleech;
    bool& chased = walk.mChased;

    // A Slog up on his floor, or about to be, is the same
    for (const SlogAt& slog : bot.GetWorld().mSlogs)
    {
        const s32 slogNode = nav.NodeAt(slog.mX, slog.mY, here.mHalf, 30);
        if ((!slog.mAsleep || slog.mWaking) && std::abs(slog.mY - here.mY) <= 30 && std::abs(slog.mX - here.mX) < 700 && slogNode >= 0 && nav.Nodes()[slogNode].mLine == here.mLine &&
            !Domain::GateBetween(nav, bot.GetWorld(), slog.mX, here.mX, here.mY, here.mHalf) && !Domain::WallBetween(nav, slog.mX, here.mX, here.mY, here.mHalf))
        {
            sneak = false;
            fleech = true;
            chased = true;
        }
    }
    return std::nullopt;
}

// HOW: Paramites that are after him, a team or one set on him, and ones on their way down a web.
std::optional<TaskStep> GoToTask::RunFromParamitesAfterHim(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    const NavNode& here = *walk.mHere;
    bool& fleech = walk.mFleech;
    bool& chased = walk.mChased;

    walk.mPack = false;
    bool& pack = walk.mPack;
    // Paramites that are after him (Paramite.cpp, Brain_2_ChasingAbe: a team of them, or one that was
    // set on him) are the same again, and so are ones on their way down a web to be (brain 3, past its
    // wait: the Mudomo vault's path 3, where the first lock's slap lets two down behind him)
    for (const ParamiteAt& p : bot.GetWorld().mParamites)
    {
        if (!p.mPossessed && (p.mBrain == 2 || (p.mBrain == 3 && p.mSub >= 3)) && p.mHalf == here.mHalf && std::abs(p.mY - here.mY) <= 60 && std::abs(p.mX - here.mX) < 700 &&
            !Domain::GateBetween(nav, bot.GetWorld(), p.mX, here.mX, here.mY, here.mHalf) && !Domain::ParamiteWall(nav, p.mX, here.mX, here.mY, here.mHalf))
        {
            sneak = false;
            fleech = true;
            chased = true;
            pack = true;
        }
    }
    return std::nullopt;
}

// HOW (AO, saving them): a pack up and about on his floor within its sight: no stopping to walk.
std::optional<TaskStep> GoToTask::RunFromAPackOfParamitesInSight(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    const NavNode& here = *walk.mHere;
    bool& fleech = walk.mFleech;
    bool& chased = walk.mChased;
    bool& pack = walk.mPack;

    // (AO, saving them: a pack up and about on his floor within its sight, eating or not: no stopping to walk. After meat for a
    // pack he has 258 frames from its first bite before it is done and runs for him: the Paramonian Temple's path 2.)
    if (!bot.IsAe() && bot.SavesMudokons() && bot.AbeNode() >= 0 && Domain::PackAwakeNear(nav, bot.GetWorld(), bot.AbeNode()))
    {
        sneak = false;
        fleech = true;
        chased = true;
    }
    // And so is a crowd of Fleeches that is after him: one or two can be led about, three or more only
    // run from (the Mudomo trial: four let loose at its lever and more woken on every screen)
    {
        s32 after = 0;
        for (const RockAt& f : bot.GetWorld().mFleechesAwake)
        {
            // (not ones a wall keeps from him: Necrum's path 6, the three left behind the door of the room
            // before, 125 off through the wall, had him walk in under the two that sleep over the rings)
            after += f.mChasing && f.mHalf == here.mHalf && std::abs(f.mX - here.mX) < 500 && std::abs(f.mY - here.mY) < 200 && !Domain::ParamiteWall(nav, f.mX, here.mX, here.mY, here.mHalf) ? 1 : 0;
        }
        if (after >= 3)
        {
            sneak = false;
            fleech = true;
            chased = true;
            pack = true;
        }
    }
    return std::nullopt;
}

// HOW: a pack is chased from; once chased in a path, in a hurry for the rest of it; through something that shuts by
// itself; told to be.
std::optional<TaskStep> GoToTask::RunOnceChasedUntilThePathIsDone(Walking& walk)
{
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    bool& fleech = walk.mFleech;
    bool& chased = walk.mChased;
    bool& pack = walk.mPack;

    // (and once chased in a path, in a hurry for the rest of it: Bot::RecentlyChased)
    // (a pack or a crowd, that is: a Scrab's chase is timed, and its crossings are their own steps)
    if (pack)
    {
        bot.NoteChased();
    }
    else if (bot.RecentlyChased() && !sneak)
    {
        fleech = true;
        chased = true;
    }
    // (and through something that shuts by itself, TimedDoorTask: the trap door of FeeCo's path 9 was
    // missed by ten frames, walked to and walked off)
    chased = chased || bot.TimedRunOn();
    // (or told to be: ScrabLureTask's way into the hang from a ledge web Paramites come down onto)
    if (mChased && !sneak)
    {
        fleech = true;
        chased = true;
    }
    return std::nullopt;
}

// WHERE (AO): quiet: not to a cell in a screen's void past its edge but to the first cell out of it.
std::optional<TaskStep> GoToTask::SneakToTheFirstCellOutOfTheVoid(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    bool& dash = walk.mDash;
    const NavNode& to = *walk.mTo;

    if (mQuiet && !dash && !bot.GetWorld().mInvisible)
    {
        // (AO: not to a cell in a screen's void past its edge, which the pilot takes as reached two cells short of it on
        // its own screen: on the way's way to the first cell out of the void. The Stock Yards' way back, path 2: a sneak to
        // 665 between 615 and 1264, stood at 615 with it done, and "too many steps".)
        s32 toX = to.mX;
        if (!bot.IsAe())
        {
            const auto inVoid = [](s32 x)
            {
                const s32 camX = (x >= 0 ? x / 1024 : (x - 1023) / 1024) * 1024;
                return x - camX < 256 || x - camX > 624;
            };
            // (the way itself on past it: the walks after that cell, the same way, to the first out of the void)
            for (std::size_t k = last + 1; inVoid(toX) && k < path.size() && k <= last + 8; k++)
            {
                const NavEdge& w = nav.Edges()[path[k]];
                if (w.mKind != EdgeKind::eWalk || w.mLeft != first.mLeft)
                {
                    break;
                }
                toX = nav.Nodes()[w.mTo].mX;
            }
            if (inVoid(toX))
            {
                toX = to.mX;
            }
        }
        return TaskStep::Do(Prim::MoveTo(toX, Gait::eSneak));
    }
    return std::nullopt;
}

// WHERE: behind a Slig in the background no nearer than a cell and a half behind it; in front of it at a run.
std::optional<TaskStep> GoToTask::StayBehindASligInTheBackground(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    std::size_t& last = walk.mLast;
    bool& overhead = walk.mOverhead;
    bool& zRun = walk.mZRun;
    bool& zHold = walk.mZHold;
    s32& trailX = walk.mTrailX;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;

    // (behind a Slig in the background: no nearer than a cell and a half behind it; in front of it: at a run)
    if (overhead && !zRun)
    {
        const s32 way = first.mLeft ? -1 : 1;
        if (zHold)
        {
            return TaskStep::Do(Prim::Wait(3));
        }
        std::size_t end = path.size();
        for (std::size_t k = 0; k <= last; k++)
        {
            if ((nav.Nodes()[nav.Edges()[path[k]].mTo].mX - trailX) * way <= 0)
            {
                end = k;
            }
        }
        if (end == path.size())
        {
            return TaskStep::Do(Prim::Wait(3));
        }
        const s32 x = nav.Nodes()[nav.Edges()[path[end]].mTo].mX;
        return TaskStep::Do(Prim::MoveTo(x, (x - here.mX) * way > 4 * cell ? Gait::eRun : Gait::eWalk));
    }
    return std::nullopt;
}

// The flags of the walk, for the log.
std::optional<TaskStep> GoToTask::NoteTheWalkFlagsForTheLog(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    bool& overhead = walk.mOverhead;
    bool& zRun = walk.mZRun;
    bool& zHold = walk.mZHold;
    bool& outrun = walk.mOutrun;
    const NavNode& here = *walk.mHere;
    bool& pastItAny = walk.mPastItAny;
    bool& nearsItAny = walk.mNearsItAny;
    const NavNode& to = *walk.mTo;

    if (!nav.Input().mIsAe && bot.SavesMudokons())
    {
        mWalkFlags = std::string("from ") + std::to_string(here.mX) + " to " + std::to_string(to.mX) + (sneak ? " sneak" : "") + (outrun ? " outrun" : "") + (overhead ? " overhead" : "") + (zHold ? " zHold" : "") +
                     (zRun ? " zRun" : "") + (mHurry ? " hurry" : "") + (pastItAny ? " pastIt" : "") + (nearsItAny ? " nearsIt" : "");
    }
    return std::nullopt;
}

// HOW: crossing under Sligs in the background: at a run to the cell.
std::optional<TaskStep> GoToTask::RunBetweenBackgroundSligs(Walking& walk)
{
    bool& zRun = walk.mZRun;
    const NavNode& to = *walk.mTo;

    if (zRun)
    {
        return TaskStep::Do(Prim::MoveTo(to.mX, Gait::eRun));
    }
    return std::nullopt;
}

// AO, a diagnostic: the way he goes past a Slig asleep in reach of the way's end.
std::optional<TaskStep> GoToTask::NoteHowHeGoesPastASligAsleepAtTheWaysEnd(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    bool& sneak = walk.mSneak;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;
    Gait& gait = walk.mGait;

    // (AO, a diagnostic: the way he goes past a Slig asleep in reach of the way's end, Zulag 3's Door #2, path 5)
    if (!nav.Input().mIsAe)
    {
        for (const SligAt& slig : bot.GetWorld().Threats())
        {
            if (slig.mAsleep && !slig.mPossessed && nav.CameraOf(to.mX, to.mY - 5) == nav.CameraOf(slig.mX, slig.mY - 5) && std::abs(to.mX - slig.mX) <= 8 * cell)
            {
                bot.Log("by the Slig asleep at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + (slig.mSeen ? "" : " (unseen)") + ": to " + std::to_string(to.mX) + " at " +
                        (gait == Gait::eSneak ? "a sneak" : gait == Gait::eRun ? "a run" : gait == Gait::eRoll ? "a roll" : "a walk") + (sneak ? "" : ", no sneak called for"));
                break;
            }
        }
    }
    return std::nullopt;
}

// HOW: past a Slog asleep: a few cells at a time, and a look at what is ahead between.
std::optional<TaskStep> GoToTask::WalkPastASleepingSlogAFewCellsAtATime(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    std::size_t& last = walk.mLast;
    bool& slurgRun = walk.mSlurgRun;
    bool& slogSneak = walk.mSlogSneak;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;

    walk.mMoveX = to.mX;
    s32& moveX = walk.mMoveX;
    // (past a Slog asleep: a few cells at a time, and a look at what is ahead between. What is on the next
    // screen is not there to be seen from this one: the sneak that began a screen off went through the
    // Slurgs.)
    if (slogSneak && !slurgRun && std::abs(moveX - here.mX) > 3 * cell)
    {
        moveX = here.mX + (first.mLeft ? -1 : 1) * 3 * cell;
        // (AO: to the way's own cells, the furthest within the three, or the first over a screen's edge when the way
        // crosses it at once. Three cells on from the first cell of a screen are in the gap between the cameras, and a
        // move to there is no move at all: Zulag 3's path 13, from 1289 to 1214 on the way to 515 by the Slog asleep at
        // 1555, stood at 1289 for 400 frames at a time. Nor to a screen's first or last cell (the one that walks over the
        // edge): a move from 1289 to 1264 is none either (rfr/t1.txt). Over the edge it is the first cell past those.)
        if (!nav.Input().mIsAe)
        {
            s32 best = -1;
            for (std::size_t k = 0; k <= last; k++)
            {
                const s32 n = nav.Edges()[path[k]].mTo;
                const s32 x = nav.Nodes()[n].mX;
                if (std::abs(x - here.mX) > 3 * cell)
                {
                    if (best < 0)
                    {
                        best = x;
                        for (std::size_t j = k; j <= last; j++)
                        {
                            if (!nav.AtScreenEdge(nav.Edges()[path[j]].mTo))
                            {
                                best = nav.Nodes()[nav.Edges()[path[j]].mTo].mX;
                                break;
                            }
                        }
                    }
                    break;
                }
                best = nav.AtScreenEdge(n) ? best : x;
            }
            moveX = best < 0 ? moveX : best;
        }
    }
    return std::nullopt;
}

// HOW: a sneak is made to the stop before a Slurg.
std::optional<TaskStep> GoToTask::SneakToTheStopBeforeASlurg(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const NavEdge& first = way.mFirst;
    bool& sneak = walk.mSneak;
    bool& slurgRun = walk.mSlurgRun;
    s32& slurgStop = walk.mSlurgStop;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;
    s32& moveX = walk.mMoveX;

    if (sneak && !slurgRun && slurgStop >= 0)
    {
        const s32 stopNode = nav.NodeAt(slurgStop, here.mY, here.mHalf, cell);
        if (stopNode >= 0 && (to.mX - nav.Nodes()[stopNode].mX) * (first.mLeft ? -1 : 1) > 0)
        {
            moveX = nav.Nodes()[stopNode].mX;
        }
    }
    return std::nullopt;
}

// HOW: on to the plate of a teleporter that is next, if it is the cell after.
std::optional<TaskStep> GoToTask::StopAtTheEdgeOfATeleportersPlateWhileInvisible(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;
    s32& moveX = walk.mMoveX;

    // (and on to the plate of a teleporter that is next, if it is the cell after: stopped for at the
    // edge of its box and walked onto it is 11 frames more)
    if (bot.GetWorld().mInvisible && last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eTeleport && nav.Edges()[path[last + 1]].mFeature >= 0)
    {
        const NavFeature& tele = nav.Input().mFeatures[nav.Edges()[path[last + 1]].mFeature];
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eFootSwitch && e.mHalf == tele.mHalf && tele.Contains(e.CentreX(), std::min(e.mY2 - 2, tele.mY2)) && e.mY2 <= tele.mY2 + 12 &&
                (e.CentreX() - to.mX) * (first.mLeft ? -1 : 1) > 0 && std::abs(e.CentreX() - to.mX) <= cell + 2 && nav.NodeAt(e.CentreX(), to.mY, to.mHalf, 5) >= 0)
            {
                moveX = nav.Nodes()[nav.NodeAt(e.CentreX(), to.mY, to.mHalf, 5)].mX;
            }
        }
    }
    return std::nullopt;
}

// HOW: out from under a thing that falls: at a run.
std::optional<TaskStep> GoToTask::RunOutFromUnderAFallingThing(Walking& walk)
{
    Bot& bot = *walk.mBot;
    Gait& gait = walk.mGait;

    // (out from under a thing that falls: at a run. "Pull the lever, and run back out.")
    if (mFallerUnder && bot.IsAe())
    {
        gait = Gait::eRun;
    }
    return std::nullopt;
}

// HOW (AO, saving them): with a pack of Paramites about, a walk to a cell a few before an open bird portal is not
// stopped at.
std::optional<TaskStep> GoToTask::RunPastAPackToABirdPortal(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;

    // (AO, saving them: with a pack of Paramites up and about on his floor, a walk to a cell a few before an open bird portal is not
    // stopped at: on from where he is in the run into the running jump, as PortalStep does from a stop. The Paramonian Temple's
    // path 2, from the chant at 7683 to 7583 and the stop there before the hop at 7508: 100 px in 40 frames of their 220.)
    if (!bot.IsAe() && bot.SavesMudokons() && abe.mOnGround && bot.AbeNode() >= 0 && Domain::PackAwakeNear(nav, bot.GetWorld(), bot.AbeNode()))
    {
        const s32 side = first.mLeft ? -1 : 1;
        for (s32 k = 0; k <= 4; k++)
        {
            const s32 pn = nav.NodeAt(to.mX + side * k * cell, to.mY, to.mHalf, 5);
            if (pn < 0 || nav.Nodes()[pn].mLine != to.mLine)
            {
                continue;
            }
            const NavNode& at = nav.Nodes()[pn];
            for (s32 i = at.mFirstEdge; i < at.mFirstEdge + at.mEdgeCount; i++)
            {
                const NavEdge& e = nav.Edges()[i];
                if (e.mKind != EdgeKind::ePortal || e.mFeature < 0 || e.mLeft != first.mLeft)
                {
                    continue;
                }
                const NavFeature& portal = nav.Input().mFeatures[e.mFeature];
                const s32 px = (portal.mX1 + portal.mX2) / 2;
                bool open = false;
                for (const RockAt& op : bot.GetWorld().mPortalsOpen)
                {
                    open = open || (std::abs(op.mX - px) <= 40 && std::abs(op.mY - portal.mY2) <= 120);
                }
                const s32 hopX = PortalHopX(nav, px, portal.mDir == 0 ? -1 : 1, abe.mY, at.mHalf);
                if (open && hopX >= 0 && (hopX - abe.mX) * side > 0 && std::abs(abe.mX - hopX) >= 2 * cell)
                {
                    if (!abe.Settled())
                    {
                        // (still at the end of the chant: the run starts when he can)
                        mSteps--;
                        return TaskStep::Do(Prim::Wait(2));
                    }
                    bot.Log("a pack is up on his floor: on from the walk to " + std::to_string(to.mX) + " in the run into the running jump at " + std::to_string(hopX));
                    mLastEdge = -1;
                    mRanOnThrough = true;
                    return TaskStep::Do(Prim::RunJump(hopX, first.mLeft));
                }
            }
        }
    }
    return std::nullopt;
}

// HOW: the move, and into the run from the turn five frames sooner.
std::optional<TaskStep> GoToTask::MakeTheMove(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    Gait& gait = walk.mGait;
    s32& moveX = walk.mMoveX;

    Prim move = Prim::MoveTo(moveX, gait);
    // (and into the run from the turn, Abe::Motion_2_StandingTurn's fifth frame with run held: five frames
    // sooner out than the whole turn and a step, which is what the crates of Bonewerkz' path 3 leave)
    const bool outFromUnder = mFallerUnder && bot.IsAe() && abe.mMove == Move::eIdle && abe.Settled() && abe.mFacingLeft != first.mLeft;

    // Unseen the clock is running: a stretch of four cells or six from a stand is run and slid to a stop
    {
        const s32 cells = std::abs(moveX - abe.mX) / cell;
        move.mSlide = outFromUnder || (gait == Gait::eRun && bot.GetWorld().mInvisible && abe.mMove == Move::eIdle && abe.Settled() && std::abs(abe.mX - here.mX) <= 2 && cells >= 4 && cells <= 8 && cells % 2 == 0);
    }
    return TaskStep::Do(move);
    return std::nullopt;
}

} // namespace Bot
