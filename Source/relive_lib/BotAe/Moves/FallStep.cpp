#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "GoTo.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../Actions/TaskHelpers.hpp"

namespace BotAe {

bool GoToTask::FallLandsInLine(const NavGraph& nav, const World& world, const NavEdge& e)
{
    return e.mKind == EdgeKind::eFall && SligHasHimInLine(nav, world, nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY, nav.Nodes()[e.mTo].mHalf);
}

bool GoToTask::UpBehind(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why)
{
    const NavNode& at = nav.Nodes()[ledge];
    const SligAt* guard = Sentry(world, at.mX, at.mY, at.mHalf);
    if (why)
    {
        *why = guard;
    }
    if (!guard)
    {
        return true;
    }
    // (one that waits for a noise is never waited for: it has no timer and never turns of itself. With its back to him, what counts is
    // the others, as for one that has turned away; facing him it does not come, and the hang fails at once. Barracks' first path, the
    // Slig at 2137 over the ledge of 2087: he hung 3,000 frames for it, and came up blind)
    const bool noise = guard->mWaitsForNoise && guard->mMotion == 0;
    if (noise && NeverTurns(*guard, at.mX))
    {
        return false;
    }
    if (!noise && !TurnsFrom(*guard, at.mX))
    {
        // (with its back to him as it stands, and a Slig on a floor under the ledge that sees him where he hangs:
        // up at once. The brewery's fourth Zulag: "hop across the next gap only when both Sligs are facing away,
        // hoisting up immediately". Hung from 2089,309 for the one at 2206,309 to turn again, he was shot by the
        // one at 2206,339 when that one turned.)
        const s32 scale = at.mHalf ? 2 : 1;
        bool below = false;
        for (const SligAt& other : world.mSligs)
        {
            below = below || (&other != guard && !other.mAsleep && !other.mPossessed && other.mHalf == at.mHalf && (other.mY - at.mY) * scale > 20 && (other.mY - at.mY) * scale <= 130 &&
                              nav.CameraOf(other.mX, other.mY - 5) == nav.CameraOf(at.mX, at.mY - 5));
        }
        const bool away = (at.mX < guard->mX) != guard->mFacingLeft;
        return below && away && guard->mMotion == 0;
    }
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    const s32 step = NavGraph::GridStep(at.mHalf);
    s32 camX1 = at.mX;
    s32 camX2 = at.mX;
    while (camX1 > at.mX - 2000 && nav.CameraOf(camX1 - step, at.mY - 5) == cam)
    {
        camX1 -= step;
    }
    while (camX2 < at.mX + 2000 && nav.CameraOf(camX2 + step, at.mY - 5) == cam)
    {
        camX2 += step;
    }
    for (const SligAt& other : world.mSligs)
    {
        // (one on a floor a step up or down sees him as he comes up: as near as the game's test of the two
        // boxes goes)
        if (&other != guard && !other.mAsleep && !other.mPossessed && other.mHalf == at.mHalf && std::abs(other.mY - at.mY) * (at.mHalf ? 2 : 1) <= 45 && (Domain::FramesUntilSees(nav, other, at.mX, camX1 - step, camX2 + step) < kUpAndOff || (noise && !WalksAwayFrom(other, at.mX))))
        {
            if (why)
            {
                *why = &other;
            }
            return false;
        }
    }
    return true;
}

// Whether that edge is a fall onto a screen a flying Slig lives on
bool GoToTask::FlierUnderFall(const Bot& bot, const NavGraph& nav, s32 edge)
{
    const NavEdge& fall = nav.Edges()[edge];
    const NavNode& from = nav.Nodes()[fall.mFrom];
    const NavNode& to = nav.Nodes()[fall.mTo];
    if (!bot.IsAe() || fall.mKind != EdgeKind::eFall || to.mY <= from.mY + 30)
    {
        return false;
    }
    const World& world = bot.GetWorld();
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eFlier && !e.mGone && world.mFleechKilled.count(e.mId) == 0 && e.mHalf == to.mHalf && nav.CameraOf(e.CentreX(), (e.mY1 + e.mY2) / 2) == nav.CameraOf(to.mX, to.mY - 5))
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::RunsOffTheFall(bool onAlong, bool wallBy, bool pack)
{
    return onAlong && !wallBy && pack;
}

// (let out by a bird portal on the floor of a pack up and about, a few cells from the cell the map has for its exit: out of it, and the next step is from where he landed)
bool GoToTask::DoneOnLanding(const NavGraph& nav, const World& world, EdgeKind kind, s32 cur, s32 builtTo, bool ae, bool saves)
{
    return kind == EdgeKind::ePortal && !ae && saves && nav.Nodes()[cur].mLine == nav.Nodes()[builtTo].mLine && Domain::PackAwakeNear(nav, world, cur);
}

TaskStep GoToTask::FallStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    // (AE, saving them, the Brewery: a fall that lands about level with where it starts (over a gap, down a step) onto a Slig's
    // floor, the same: down with quiet for what comes after. Zulag 1's fall 1937,460 -> 2012,460 to Lever#6010, the Slig of
    // 2387 facing this way: it came to 2187 and shot him, 300 tries, given up, nec/f_m11)
    // (Zulag 1's path, brewery 1, only: no other level fall there was looked at)
    const bool fallSlig = bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && bot.Abe().mPath == 1 && !bot.GetWorld().mInvisible && nav.Nodes()[first.mTo].mY <= nav.Nodes()[cur].mY + 30 &&
        !nav.Nodes()[first.mTo].mHidden &&
        [&]
        {
            // (any awake within 450 of where he lands: that one stood at 2387 turning, off the screen, its beat taken as long)
            const NavNode& to = nav.Nodes()[first.mTo];
            for (const SligAt& slig : bot.GetWorld().mSligs)
            {
                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) <= 45 && std::abs(slig.mX - to.mX) <= 450)
                {
                    return true;
                }
            }
            return false;
        }();
    if (fallSlig && mFallSligWaits < 3000)
    {
        if (mFallSligWaits++ == 0)
        {
            bot.Log("a Slig walks the floor he falls onto at " + std::to_string(nav.Nodes()[first.mTo].mX) + "," + std::to_string(nav.Nodes()[first.mTo].mY) + ": when it has left");
        }
        mSteps--;
        return TaskStep::Do(Prim::Wait(1));
    }
    mFallSligWaits = fallSlig ? mFallSligWaits : 0;
    // Down onto a floor a Slig walks: when it cannot be on that screen with its face to where he lands
    // within 110 frames (SligComes), which is as it walks off it. The Barracks' path 9: out of the
    // tunnel at 712,340 "when the patrolling Slig below has left".
    // (and when it is off that screen by the time he lands, 35 frames on: the landing is heard on it.
    // Dropped behind it as it walked away at 700, it turned at the thud and shot.)
    bool hears = false;
    {
        const NavNode& to = nav.Nodes()[first.mTo];
        const s32 camW = nav.Input().mCamW;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != to.mHalf || std::abs(slig.mY - to.mY) > 10)
            {
                continue;
            }
            const bool walks = slig.mMotion != 0 && slig.mMotion != 5;
            const s32 then = slig.mX + (walks ? (slig.mFacingLeft ? -96 : 96) : 0);
            hears = hears || slig.mX / camW == to.mX / camW || then / camW == to.mX / camW;
        }
    }
    // Down beside the lever of an open gate across that floor, with every Slig of it on the gate's far side and
    // walking away: then, for the lever shuts it on them. ("From the left edge, hop right to land beside the
    // lever and pull it, all while the Sligs are at the left side.") They never leave that screen.
    const s32 gateState = GateShutsOut(bot, nav, first.mTo, &mSligMoved);
    const bool behindGate = gateState == 1;
    if (gateState == 2 && mFallWaits < 12000)
    {
        mFallWaits++;
        mSteps--;
        return TaskStep::Do(Prim::Wait(1));
    }
    if (behindGate && mFallWaits > 0)
    {
        bot.Log("the Sligs are all beyond the gate and walking away: down now");
    }
    // (AO, saving them: not into a drill on the way down: FallClear. Rupture Farms' path 16, the fall 3637,795 -> 3562,1174 past
    // the drill of 3571..3595,1084..1107, fallen into twice leading #9008. As stood on the edge; the ones he leads come down later.)
    if (!nav.Input().mIsAe && bot.SavesMudokons() && mFallSweepWaits < 900 && abe.Settled() && abe.mOnGround)
    {
        const NavNode& from = nav.Nodes()[cur];
        const NavNode& to = nav.Nodes()[first.mTo];
        if (!FallClear(bot.GetWorld(), from.mX, from.mY, to.mX, to.mY, from.mHalf, bot.SweepLate()))
        {
            // (never clear in the next 300 frames: a meat saw parked in the way down, which grinds there too. Another way, as
            // for a fall that killed him: the Rupture Farms' path 16, the hoist down of 3637 by the saw of 3572..3596,1083..1106.)
            bool ever = false;
            for (s32 late = 15; late <= 300 && !ever && mFallSweepWaits == 0; late += 15)
            {
                ever = FallClear(bot.GetWorld(), from.mX, from.mY, to.mX, to.mY, from.mHalf, bot.SweepLate() + late);
            }
            if (!ever && mFallSweepWaits == 0)
            {
                bot.Log("a meat saw is in the way down from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " for good: another way");
                bot.BanEdge(path[0]);
                return TaskStep::Failed("a meat saw is in the way down");
            }
            if (mFallSweepWaits == 0)
            {
                bot.Log("a drill goes by the way down from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + ": waiting for it to be out of the way");
            }
            mFallSweepWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    // (one whose beat never leaves that screen: down only as it turns its back at the end of its beat nearest where
    // he lands, as HoistDownStep does. Zulag 9's sixth level: down as it neared its far end, it turned and shot.)
    // (stood at the edge, with a shadow to step into by where he lands: Bonewerkz' path 1 is not this, where a
    // fall gone wrong left him at 1173,920 by the Slig, and held there he was shot)
    bool shadeBy = false;
    // (AE, saving them, in the Brewery: its back turned at the near end of its beat is the time, and the wait below
    // for it to leave is not for this one. It never leaves: Zulag 9's sixth level, the go-ahead as it turned at 512
    // was waited out 3 frames at a time, and after 3000 frames he went down as it came back, s22/brew/z9t.)
    bool turnedAway = false;
    {
        const NavNode& to = nav.Nodes()[first.mTo];
        for (const NavNode& h : nav.Nodes())
        {
            shadeBy = shadeBy || ((h.mHidden || h.mHiddenStill) && h.mLine == to.mLine && std::abs(h.mX - to.mX) <= 2 * NavGraph::GridStep(to.mHalf));
        }
    }
    if (shadeBy && !mDropTimed && std::abs(abe.mX - nav.Nodes()[cur].mX) <= 3 && !behindGate && nav.Input().mIsAe && !bot.GetWorld().mInvisible && !nav.Nodes()[first.mTo].mHidden && nav.Nodes()[first.mTo].mY > nav.Nodes()[cur].mY + 30 && mFallWaits < 3000)
    {
        const NavNode& to = nav.Nodes()[first.mTo];
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            // (any awake on that floor and screen: settled first and its beat watched, not straight on down as he
            // comes there, before its beat is known. Zulag 9's sixth level on the first time there.)
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != to.mHalf || std::abs(slig.mY - to.mY) > 30 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(to.mX, to.mY - 5))
            {
                continue;
            }
            if (!abe.Settled() || abe.mMove != Move::eIdle || (!bot.BeatStaysOnScreen(slig) && mFallWaits < 600))
            {
                mFallWaits++;
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!bot.BeatStaysOnScreen(slig))
            {
                continue;
            }
            const bool away = slig.mFacingLeft == (slig.mX < to.mX);
            // (just turned: within a cell of where he lands. Further on, a short beat has it at its far end and back
            // before he is down and in the shadow: Zulag 9, 100 long)
            if (!away || std::abs(slig.mX - to.mX) > 25 || slig.mMotion == 0)
            {
                if (mFallWaits++ == 0)
                {
                    bot.Log("a Slig that never leaves walks the floor under " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + ": down as it turns its back at the near end of its beat");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            turnedAway = bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery;
        }
    }
    if (!behindGate && !mDropTimed && !turnedAway && nav.Input().mIsAe && !bot.GetWorld().mInvisible && !nav.Nodes()[first.mTo].mHidden && nav.Nodes()[first.mTo].mY > nav.Nodes()[cur].mY + 30 && mFallWaits < 700 && (hears || SligComes(bot, nav, nav.Nodes()[first.mTo], true) < 135))
    {
        if (mFallWaits++ == 0)
        {
            bot.Log("a Slig walks the floor under " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + ": down when it has left");
        }
        mSteps--;
        return TaskStep::Do(Prim::Wait(3));
    }
    // (AO: into an open trap door at a run, NavGraph::RunIntoTrap: run held until he is down)
    if (first.mRunIn)
    {
        bot.Log("into the trap door at a run, to come down at " + std::to_string(nav.Nodes()[first.mTo].mX) + "," + std::to_string(nav.Nodes()[first.mTo].mY));
        mLastEdge = path[0];
        Prim run = Prim::WalkOff(first.mLeft);
        run.mRunOff = 1;
        return TaskStep::Do(run);
    }
    // (under something low: down first, and it is rolled off)
    if (first.mCrouched && abe.mMove == Move::eIdle)
    {
        if (abe.mFacingLeft != first.mLeft)
        {
            return TaskStep::Do(Prim::Face(first.mLeft));
        }
        mSteps--;
        return TaskStep::Do(Prim::Press(Btn::eDown, 12));
    }
    // A well on the floor he comes down on, between the end of this one and where the fall ends: walked off
    // he drops into it; run off he comes down past it. Measured in the Barracks' war room, off the ledge
    // at 2162,340: walked, into the well at 2137,461 and thrown back up; run, down at 2112,461. The
    // walkthrough: "Have Abe RUN off the ledge so that you don't fall into the well".
    // (at full size, where it was measured. At half size the run carries him over to the next ledge: the
    // Scrab vault's path 2, off 266,320 to 292,320 with its Fleeches behind him and no way on from there.)
    if (!first.mCrouched && RunPastWell(nav, nav.Nodes()[cur], nav.Nodes()[first.mTo]))
    {
        const NavNode& from = nav.Nodes()[cur];
        bot.Log("a well under the end of the floor at " + std::to_string(from.mX) + "," + std::to_string(from.mY) + ": off it at a run");
        Prim run = Prim::WalkOff(first.mLeft);
        run.mRunOff = 1;
        return TaskStep::Do(run);
    }
    // Down onto a floor a pack of Paramites hunts him on, seen: run off, through every ledge on the way
    // down, and on. A walk off, or a hop with its landing, leaves him standing a cell or two from them.
    {
        s32 falls = 0;
        s32 count = 0;
        // (unseen too: the power's clock is running. Only where the way goes on the same way after the
        // last of them: he comes down at a run.)
        for (std::size_t i = 0; !first.mCrouched && i < path.size() && i < 12; i++)
        {
            const NavEdge& e = nav.Edges()[path[i]];
            if ((e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eFall) || e.mLeft != first.mLeft)
            {
                break;
            }
            // (not down through a trap door: the escape's cam 3, the way past the one of 3476 is the running jump over
            // it; run off through it, he came down on the Paramite of 3537 under it)
            if (e.mKind == EdgeKind::eFall && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eTrapDoor)
            {
                break;
            }
            if (e.mKind == EdgeKind::eFall)
            {
                count++;
                const NavNode& to = nav.Nodes()[e.mTo];
                const bool on = i + 1 < path.size() && nav.Edges()[path[i + 1]].mLeft == first.mLeft && (nav.Edges()[path[i + 1]].mKind == EdgeKind::eWalk || nav.Edges()[path[i + 1]].mKind == EdgeKind::eRunJump);
                // (AO, saving them: not at a run where a wall at his height is by the landing, in the way of the run's slide on: it is a knockback and
                // a get-up with the pack below, StopSlidesIntoWall. The Paramonian Temple's path 2, off the ledge of 8732 to the wall of 8596.)
                const bool wallBy = !bot.IsAe() && bot.SavesMudokons() && StopSlidesIntoWall(nav, to, first.mLeft);
                if (RunsOffTheFall(on, wallBy, Domain::ParamitePack(nav, bot.GetWorld(), to.mX, to.mY, to.mHalf)))
                {
                    falls = count;
                }
            }
        }
        if (falls > 0)
        {
            bot.Log("Paramites on the floor below: off the edge at a run, " + std::to_string(falls) + " down");
            mLastEdge = -1;
            Prim run = Prim::WalkOff(first.mLeft);
            run.mRunOff = falls;
            // (AO: and on at a run out of the last landing, Pilot::StepWalkOff: let go as he landed, he stood through the
            // long landing and they had him. The Paramonian Temple's escape, cam 5, at 4411,1279.)
            if (!bot.IsAe())
            {
                run.mAfter = static_cast<u32>(first.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
            }
            return TaskStep::Do(run);
        }
    }
    // (crouched at the end of a roll, with a wall just past the edge: on his feet first. Rolled off he
    // bounces off the wall and comes down on his back: 30 frames, measured in the Mudomo trial at 2112,620,
    // with two Paramites coming down behind him.)
    if (!first.mCrouched && (abe.mMove == Move::eCrouch || abe.mMove == Move::eRoll))
    {
        const NavNode& off = nav.Nodes()[first.mFrom];
        const s32 cell = NavGraph::GridStep(off.mHalf);
        // (not from under something low: there he cannot stand, and it is rolled off as it was drawn)
        if (!off.mLow && Domain::WallBetween(nav, off.mX, off.mX + (first.mLeft ? -3 : 3) * cell, off.mY, off.mHalf))
        {
            // (out of the roll first: it ends crouched when nothing is held)
            return TaskStep::Do(abe.mMove == Move::eRoll ? Prim::Wait(1) : Prim::Press(Btn::eUp));
        }
    }
    mLastEdge = path[0];
    Prim fall = Prim::WalkOff(first.mLeft);
    fall.mIdleOffLine = bot.IsAe() && bot.SavesMudokons();
    // (off it at a run from under a thing that falls: the turn into the run and gone, where the turn and
    // a walk to the edge is under the next one. Bonewerkz' path 3, down off the ledge under the crates.)
    if (mFallerUnder && bot.IsAe() && !first.mCrouched)
    {
        fall.mRunOff = 1;
    }
    fall.mAfter = LandingBits(bot, nav, path);
    if (fall.mAfter == 0 && (mHurry || bot.TimedRunOn()))
    {
        fall.mAfter = WalkOutOfLanding(bot, nav, path, 0, mPlanSecond);
    }
    // (in a hurry, on at a run as he lands, the landing skipped, when the way goes on along the floor: the nest's
    // camera 10, down off the ledge at 6559 in front of its Scrab, whose lead decides the hoist of camera 11)
    // (AO: and down onto a floor a pack of Paramites is on, ParamitePack: rolled off from under something low, which
    // the run off above is not for (or with no fall after it). The Paramonian Temple's escape, cam 5: rolled off the ledge of 1179 at 4486 onto
    // the floor of the two at 4500/4524, he stood up out of the landing at 4411 and they had him; on at a run as he
    // lands, they were 30 behind him at the screen's edge.)
    const NavNode& landOn = nav.Nodes()[first.mTo];
    const bool packBelow = !bot.IsAe() && Domain::ParamitePack(nav, bot.GetWorld(), landOn.mX, landOn.mY, landOn.mHalf);
    if (packBelow)
    {
        bot.Log("Paramites on the floor below: rolled off, and on at a run as he lands");
    }
    // (where the crossing ends as he lands, the next one goes on from there: the run held all the same, so as not to
    // stand through the landing with them coming. Measured there: the crossing "fall 4486,1179->4436,1280" ends at the
    // landing, and with nothing held he stood 14 frames.)
    if (packBelow && fall.mAfter == 0 && path.size() == 1)
    {
        fall.mAfter = static_cast<u32>(first.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
    }
    if ((mHurry || packBelow) && fall.mAfter == 0 && path.size() >= 2 && !bot.IsAe())
    {
        const NavEdge& next = nav.Edges()[path[1]];
        if ((next.mKind == EdgeKind::eWalk || next.mKind == EdgeKind::eRoll || next.mKind == EdgeKind::eRunJump) && next.mLeft == first.mLeft)
        {
            fall.mAfter = static_cast<u32>(first.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
        }
    }
    // (a roll timed through drills that goes on past this: on as he lands, the landing skipped. At a run where
    // that is far enough for one, else walking: the final Zulag's door is three cells on, under the drill of
    // 477..677,417 that sets off as he lands, "run as soon as you hit the ground")
    if (mRollTo >= 0 && path.size() >= 2)
    {
        std::size_t cells = 0;
        for (std::size_t i = 1; i < path.size() && (nav.Edges()[path[i]].mKind == EdgeKind::eWalk || nav.Edges()[path[i]].mKind == EdgeKind::eRoll); i++)
        {
            cells++;
        }
        if (cells > 0)
        {
            fall.mAfter = static_cast<u32>(nav.Edges()[path[1]].mLeft ? Btn::eLeft : Btn::eRight) | (cells >= 5 ? static_cast<u32>(Btn::eRun) : 0u);
        }
    }
    return TaskStep::Do(fall);
}

// AO: the keys to hold on through a hoist's drop onto a floor a Scrab is on, when the way goes on along that floor: the way on and run.
// Landing is 3 frames into a run, against 15 stood and then run. The Scrabanian Temple's path 6, down from the ledge at 1464,213 onto the
// floor of 317 with the Scrab at 1589 walking away: pressed after the landing the run began 15 frames late, and the Scrab, that sees him
// the moment he is down, had him in the tunnel's mouth; run held, he was at the tunnel's mouth 180 px ahead of it (tpl/s6h66..74).
bool GoToTask::HoldsRunThroughLanding(EdgeKind kind, s32 gap)
{
    // (a hop's landing is stood 18 frames in without it, and it is the Scrab that can have him in that: one the run of the stood frames reaches, a Scrab's
    // 14 run frames are 100 px: 18 frames of them and a box's reach, 165. Stock Yards 6's 25 px past the landing; the Scrabanian Temple's path 9's 208, the Scrab at the far end of
    // the floor, was a landing 13 frames sooner and its turn at him instead of away. A hoist's let down is run from at any gap, as it was.)
    return kind != EdgeKind::eHop || gap <= kLandRunReach;
}

u32 GoToTask::LandRunAfter(const NavGraph& nav, const World& world, const std::vector<s32>& path)
{
    if (nav.Input().mIsAe || path.size() < 2)
    {
        return 0;
    }
    // (the hoist's drop, or a hop down off the ledge: the stint's first edge on Stock Yards 6 is the hop of 1389,1177 to 1489,1276)
    const NavEdge& down = nav.Edges()[path[0]];
    if (down.mKind != EdgeKind::eHoistDown && !(down.mKind == EdgeKind::eHop && nav.Nodes()[down.mTo].mY - nav.Nodes()[down.mFrom].mY > 40))
    {
        return 0;
    }
    const NavEdge& on = nav.Edges()[path[1]];
    const NavNode& land = nav.Nodes()[nav.Edges()[path[0]].mTo];
    // (a bird portal on the way on is walked to along the floor: the way on is toward where it stands)
    const bool toPortal = on.mKind == EdgeKind::ePortal && on.mFeature >= 0 && std::abs((nav.Input().mFeatures[static_cast<std::size_t>(on.mFeature)].mX1 + nav.Input().mFeatures[static_cast<std::size_t>(on.mFeature)].mX2) / 2 - land.mX) > 8;
    if ((on.mKind != EdgeKind::eWalk && on.mKind != EdgeKind::eRoll && !toPortal) || on.mFrom != nav.Edges()[path[0]].mTo)
    {
        return 0;
    }
    const bool left = toPortal ? (nav.Input().mFeatures[static_cast<std::size_t>(on.mFeature)].mX1 + nav.Input().mFeatures[static_cast<std::size_t>(on.mFeature)].mX2) / 2 < land.mX : on.mLeft;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        if (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == land.mHalf && std::abs(scrab.mY - land.mY) <= 30 && HoldsRunThroughLanding(down.mKind, std::abs(scrab.mX - land.mX)))
        {
            return (left ? Btn::eLeft : Btn::eRight) | Btn::eRun;
        }
    }
    return 0;
}

bool GoToTask::FallClear(const World& world, s32 x0, s32 y0, s32 x1, s32 y1, bool half, s32 late)
{
    if (world.mSweeps.empty() || y1 <= y0)
    {
        return true;
    }
    const s32 scale = half ? 2 : 1;
    const s32 tall = 60 / scale;
    const s32 wide = 15 / scale;
    // (the drop's frames: dy = 0.9 t^2, 1.8 a frame faster each frame; across as far as down, of the way: the Rupture Farms'
    // path 16, dead at 3587,1104 on the way from 3637,795 to 3562,1174)
    s32 drop = 1;
    while (9 * drop * drop < 10 * (y1 - y0) * scale)
    {
        drop++;
    }
    // (from when he goes, late frames on: where he stands till then is not the fall's)
    const s32 edge = 3 + std::max(0, late);
    for (s32 t = std::max(0, late); t <= edge + drop; t++)
    {
        const s32 f = std::max(0, t - edge);
        const s32 y = y0 + (y1 - y0) * f * f / (drop * drop);
        const s32 x = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
        for (const SweepAt& sweep : world.mSweeps)
        {
            if (sweep.mHalf != half || !sweep.mShutAt.empty())
            {
                continue;
            }
            for (s32 dt = -6; dt <= 6; dt++)
            {
                s32 sx1 = 0;
                s32 sy1 = 0;
                s32 sx2 = 0;
                s32 sy2 = 0;
                // (a meat saw kills only what has its middle within its box, a little either side for where the fall goes; and
                // it grinds where it is parked too: MeatSaw::VUpdate calls GrindUpObjects each frame, whatever its state)
                const bool kills = sweep.At(t + dt, sx1, sy1, sx2, sy2) || sweep.mByMiddle;
                if (t + dt >= 0 && kills && x + wide >= sx1 && x - wide <= sx2 && y >= sy1 && y - tall <= sy2)
                {
                    return false;
                }
            }
        }
    }
    return true;
}

} // namespace BotAe
