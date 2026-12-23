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

s32 GoToTask::JumpUpPastGuard(const NavGraph& nav, const World& world, s32 cell, const NavEdge& hoistUp, bool hurry)
{
    if (!nav.Input().mIsAe || hoistUp.mKind != EdgeKind::eHoistUp || hoistUp.mFeature < 0)
    {
        return 0;
    }
    const NavNode& at = nav.Nodes()[cell];
    const NavNode& under = nav.Nodes()[hoistUp.mFrom];
    const NavFeature& hoist = nav.Input().mFeatures[hoistUp.mFeature];
    const s32 step = NavGraph::GridStep(at.mHalf);
    const s32 way = under.mX > at.mX ? 1 : -1;
    if (at.mLine != under.mLine || std::abs(under.mX - at.mX) != 3 * step || (hoist.mDir != 2 && (hoist.mDir == 0) != (way < 0)) || (under.mY - nav.Nodes()[hoistUp.mTo].mY) * (at.mHalf ? 2 : 1) > 130)
    {
        return 0;
    }
    // (one further on than the hoist only in a hurry, off the floor of a Slig that has woken: FeeCo's Executive
    // Offices, where a Slig that walks through the gate past the hoist had stopped at its beat's end, was taken for
    // a guard and run past, and the noise of the jump split the two of them up)
    const SligAt* guard = Sentry(world, at.mX, at.mY, at.mHalf);
    const bool between = guard && (guard->mX - under.mX) * way <= step;
    return guard && (guard->mX - at.mX) * way > 0 && (between || hurry) ? at.mX + 2 * step * way : 0;
}

bool GoToTask::WayHangs(const NavGraph& nav, const std::vector<s32>& path)
{
    for (const s32 idx : path)
    {
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(idx)];
        if ((e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && CatchesLedge(nav, e))
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::CatchesLedge(const NavGraph& nav, const NavEdge& e)
{
    return !nav.Input().mIsAe && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && e.mFeature >= 0 &&
           e.mFeature < static_cast<s32>(nav.Input().mFeatures.size()) && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eEdge;
}

bool GoToTask::HangsForPullUpWindow(const NavGraph& nav, const World& world, s32 top, s32 lastEdge, bool chased)
{
    return !chased && lastEdge >= 0 && (nav.Edges()[lastEdge].mKind == EdgeKind::eHop || nav.Edges()[lastEdge].mKind == EdgeKind::eRunJump) &&
           !BeatWayTask::PullUpWindowOpen(nav, world, top);
}

bool GoToTask::HangsForLedgeSlig(const NavGraph& nav, const World& world, s32 top, s32 lastEdge, bool chased, const SligAt** why)
{
    if (chased || top < 0 || lastEdge < 0 || lastEdge >= static_cast<s32>(nav.Edges().size()) || !CatchesLedge(nav, nav.Edges()[lastEdge]))
    {
        return false;
    }
    return SligOnLedgeScreen(nav, world, top, why);
}

bool GoToTask::SligOnLedgeScreen(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why)
{
    if (ledge < 0 || ledge >= static_cast<s32>(nav.Nodes().size()))
    {
        return false;
    }
    const NavNode& top = nav.Nodes()[ledge];
    const s32 cam = nav.CameraOf(top.mX, top.mY - 5);
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mAsleep && !s.mPossessed && s.mSeen && s.mHalf == top.mHalf && std::abs(s.mY - top.mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == cam)
        {
            if (why)
            {
                *why = &s;
            }
            return true;
        }
    }
    return false;
}

bool GoToTask::LandsBySligWithCatch(const NavGraph& nav, const World& world, const NavEdge& e)
{
    if (nav.Input().mIsAe || (e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump) || CatchesLedge(nav, e))
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (from.mLine == to.mLine || to.mHidden)
    {
        return false;
    }
    const s32 cam = nav.CameraOf(to.mX, to.mY - 5);
    bool slig = false;
    for (const SligAt& s : world.mSligs)
    {
        // (on that floor itself, and facing the landing, or asleep where the landing wakes it: one walking away has gone off the
        // screen before he would be up from the hang, and the hang is no gain)
        // (level with the landing and no wall between: a Slig shoots across a gap, not only from the landing's own floor line)
        const bool onFloor = s.mHalf == to.mHalf && std::abs(s.mY - to.mY) * (to.mHalf ? 2 : 1) <= 12 && !nav.Walled(s.mX, to.mX, to.mY, to.mHalf);
        const bool sees = s.mAsleep ? (s.mWake <= 0 || std::abs(s.mX - to.mX) <= s.mWake) : s.mFacingLeft == (to.mX < s.mX);
        slig = slig || (!s.mPossessed && onFloor && sees && nav.CameraOf(s.mX, s.mY - 5) == cam);
    }
    if (!slig)
    {
        return false;
    }
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        for (s32 k = 0; c.mLine == from.mLine && k < c.mEdgeCount; k++)
        {
            const NavEdge& h = nav.Edges()[c.mFirstEdge + k];
            // (the one that catches the rim the jump flies over to land two cells on)
            if (CatchesLedge(nav, h) && nav.Nodes()[h.mTo].mLine == to.mLine && std::abs(nav.Nodes()[h.mTo].mX - to.mX) <= 2 * NavGraph::GridStep(to.mHalf))

            {
                return true;
            }
        }
    }
    return false;
}

// AE, saving them: hung under the ledge, a Slig that walks a beat on the ledge's floor, on its screen, and has not its back
// to the ledge for as long as the pull up takes (24 frames, and some). Sentry leaves out the ones that walk, and UpBehind
// then lets him up in their faces. why: that Slig.
bool GoToTask::PullUpSeen(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why)
{
    static const s32 kPullUp = 35;
    const NavNode& at = nav.Nodes()[ledge];
    const s32 scale = at.mHalf ? 2 : 1;
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || !slig.mSeen || slig.mHalf != at.mHalf || slig.mBeatMax <= slig.mBeatMin || slig.mWaitsForNoise || std::abs(slig.mY - at.mY) * scale > 12 || nav.CameraOf(slig.mX, slig.mY - 5) != cam || TurnsFrom(slig, at.mX))
        {
            continue;
        }
        if (SligBackFor(slig, at.mX) < kPullUp)
        {
            if (why)
            {
                *why = &slig;
            }
            return true;
        }
    }
    return false;
}

// AE, saving them, FeeCo: whether to wait before the step out of a shadow to a hoist. The top floor's Slig, where the hoist
// comes up in a shadow, is timed for the pull up only: it is turning away, or has its back for 75 frames (the step and the
// jump take some 40 and the pull up 24). Any other Slig needs its back turned for 70.
bool GoToTask::HoistSortieWaits(const SligAt& slig, bool topSlig, bool hoistTopHidden, s32 hoistTopX, s32 hereX)
{
    const bool topOk = topSlig && hoistTopHidden ? (TurnsFrom(slig, hoistTopX) || SligBackFor(slig, hoistTopX) >= 75) : false;
    return !topOk && SligBackFor(slig, topSlig ? hoistTopX : hereX) < 70;
}

// AO, saving them: whether to wait under a hoist before the climb up it. A Slig of the floor he stands on needs its back turned for the
// jump and the grab (20 frames, SligBackFor), one of the floor above for the pull up and the stand (60, or walking away: SligBackFor
// counts its walk to the end of its beat). The Stock Yards' path 3, the hoist at 1464: the climb was begun with the Slig of the floor above
// facing him, and under the one on his own.
bool GoToTask::ClimbSortieWaits(const SligAt& slig, bool topSlig, s32 x)
{
    return SligBackFor(slig, x) < (topSlig ? kClimbTopBack : kClimbHereBack);
}

bool GoToTask::NextHoistSligClear(const SligAt& slig, s32 x)
{
    if (OnATimer(slig))
    {
        return true;
    }
    const bool back = slig.mMotion != 5 && slig.mFacingLeft == (slig.mX < x);
    return SligBackFor(slig, x) >= 120 || (back && slig.mMotion != 2 && std::abs(slig.mX - x) >= 200);
}

TaskStep GoToTask::ClimbStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    // A door that a slapped lock opens, the ghost not at its tomb yet: here is where to wait for it
    s32 sw = 0;
    s32 value = 0;
    if (nav.Condition(first, &sw, &value) && bot.GetWorld().Switch(sw, true) != value && mGhostWaits < 150)
    {
        mGhostWaits++;
        mSteps--;
        return TaskStep::Do(Prim::Wait(6));
    }
    // Up onto a floor a Slig walks, where its beat comes onto the screen he comes up on: not when it can be
    // on that screen and facing him within 90 frames (54 of them the hoist; SligComes). The Barracks'
    // path 7: up at 887,100 as the Slig of 1012 to 1262 came, he was shot the moment it was on his screen.
    // Up a hoist a drill goes by: over his head where he stands under it, or over the ledge it leads up to.
    // Only when every drill is clear, for as long as that takes (to his feet 8, to the ledge 18, the pull up
    // 24 and a little), of all he goes through: from the floor to his height over the ledge. (Bonewerkz' path
    // 4: the hoist at 662,1239 by the drill of the shaft, and the one at 2837,1760 in the first boiler,
    // "hoisting up when both horizontal drills are to the left".)
    if (first.mKind == EdgeKind::eHoistUp && nav.Input().mIsAe)
    {
        const NavNode& foot = nav.Nodes()[cur];
        const NavNode& ledge = nav.Nodes()[first.mTo];
        const Entity* over = SweepHigh(nav, bot.GetWorld(), cur);
        // (not where the drill comes to where he stands to wait, on his feet: that is a stretch timed as a
        // whole, the hoist its last step, and stood there for it he is got. The Mines' path 4, the hoist at
        // 2062,1500 at the end of the roll under the drill.)
        bool stoodIn = false;
        for (const SweepAt& sweep : bot.GetWorld().mSweeps)
        {
            stoodIn = stoodIn || (!over && sweep.mHalf == foot.mHalf && sweep.Hits(0, 400, foot.mX - 12, foot.mY - (foot.mHalf ? 30 : 60), foot.mX + 12, foot.mY));
        }
        // (AE, saving them all: where a whole stroke of the drills leaves no time with 12 either side of him, timed by what
        // the drill kills (his middle within 3 of its box); and where not even that, the hoist is given up for another way
        // up. The Mudomo vault's path 15: the hoist at 1437,719 under drill #7004, waited at for 10,000 frames; the
        // walkthrough's way is the one at 1387, "climb up on the left side of the right gap".)
        bool past = PastDrills(bot.GetWorld(), foot.mX, foot.mY, ledge.mY, foot.mHalf, over != nullptr);
        // (timed that narrowly, once he is getting up for it, he goes: looked at again on his feet, 8 frames of it gone, it
        // was too late, and he crouched again, every stroke for 3,000 frames)
        const bool committed = mHoistCommit == cur && abe.mMove != Move::eCrouch;
        if (committed)
        {
            past = false;
        }
        if (!committed && !stoodIn && past && bot.IsAe() && bot.SavesMudokons() && mDrillWaits == 0)
        {
            const World& world = bot.GetWorld();
            const s32 tall = foot.mHalf ? 30 : 60;
            const auto clearAt = [&world, &foot, &ledge, tall](s32 t, s32 margin)
            {
                for (const SweepAt& sweep : world.mSweeps)
                {
                    if (sweep.mHalf == foot.mHalf && sweep.Hits(t, t + kHoistPastDrill, foot.mX - margin, ledge.mY - tall, foot.mX + margin, foot.mY))
                    {
                        return false;
                    }
                }
                return true;
            };
            bool wide = false;
            bool narrow = false;
            for (s32 t = 0; t < 600 && !wide; t++)
            {
                wide = clearAt(t, 12);
                narrow = narrow || clearAt(t, 3);
            }
            mHoistNarrow = !wide && narrow;
            if (!wide && !narrow && !world.mSweeps.empty())
            {
                bot.Log("a drill goes by the hoist at " + std::to_string(foot.mX) + "," + std::to_string(foot.mY) + " with no time for it in its whole stroke: another way up");
                bot.BanEdge(path[0]);
                return TaskStep::Failed("a drill is always by the hoist");
            }
        }
        if (mHoistNarrow && past)
        {
            past = false;
            for (const SweepAt& sweep : bot.GetWorld().mSweeps)
            {
                past = past || (sweep.mHalf == foot.mHalf && sweep.Hits(0, kHoistPastDrill, foot.mX - 3, ledge.mY - (foot.mHalf ? 30 : 60), foot.mX + 3, foot.mY));
            }
        }
        // (AE, saving them: up onto a ledge under a drill that goes over his head there, where a hoist's top is, which
        // down at would take him down again: he stands on it after the pull up and walks a cell on to get down out of
        // the drill's way. Up only when both are clear for that long: the top from the end of the pull up (some 20 frames
        // on) until he is off it, and the next cell until he is down in it. The Mudanchee hub's Secret 13, the hoist at
        // 1012,1240 to the ledge of Lever#9005 under the drill of 974..1076,1100: "climb up to the next drill when it's
        // past you, duck under it".)
        bool walkOnGot = false;
        if (!committed && bot.IsAe() && bot.SavesMudokons() && path.size() >= 2 && nav.Edges()[path[1]].mKind == EdgeKind::eRoll && SweepHigh(nav, bot.GetWorld(), first.mTo))
        {
            const NavNode& next = nav.Nodes()[nav.Edges()[path[1]].mTo];
            const s32 tall = ledge.mHalf ? 30 : 60;
            // (the pull up 41 frames, measured there; the walk of a cell 10 (the hand run: on the ledge +245, ducked at 1037 +256, crouched 11
            // after the pull up); a duck at the top would take him down the hoist again, LedgeDescend)
            for (const SweepAt& sweep : bot.GetWorld().mSweeps)
            {
                walkOnGot = walkOnGot || (sweep.mHalf == ledge.mHalf && (sweep.Hits(20, 41 + 9, ledge.mX - 12, ledge.mY - tall, ledge.mX + 12, ledge.mY) ||
                                                                         sweep.Hits(41 + 9, 41 + 18, next.mX - 6, ledge.mY - tall, next.mX + 6, ledge.mY)));
            }
        }
        if (!stoodIn && (past || walkOnGot) && mDrillWaits < 1500)
        {
            if (mDrillWaits++ == 0)
            {
                bot.Log("a drill goes by the hoist at " + std::to_string(foot.mX) + "," + std::to_string(foot.mY) + ": up when it is away");
            }
            mSteps--;
            if (over)
            {
                return abe.mMove == Move::eCrouch || !abe.Settled() ? TaskStep::Do(Prim::Wait(1)) : TaskStep::Do(Prim::Press(Btn::eDown));
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mDrillWaits = 0;
        mHoistCommit = mHoistNarrow ? cur : -1;
        if (over && abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
    }
    if (first.mKind == EdgeKind::eHoistUp && nav.Input().mIsAe)
    {
        const NavNode& top = nav.Nodes()[first.mTo];
        const NavNode& under = nav.Nodes()[first.mFrom];
        const s32 camW = nav.Input().mCamW;
        const s32 cell = NavGraph::GridStep(top.mHalf);
        // (AE, saving them, in FeeCo: not into a shadow up there, waited for out in the open under it: the shadow is where
        // he waits. FeeCo's lobby, Secret 26: under the hoist of 1562,460 up into the shadow of 1562,360, he stood waiting
        // for the Slig of 1587..1712,360 to go, and the one of his floor came back and shot him, nine times in v115.)
        const bool upIntoShade = bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mFeeco && (top.mHidden || top.mHiddenStill) && !under.mHidden && !under.mHiddenStill;
        if (mSligWaits < 100 && !upIntoShade && SligComes(bot, nav, top) < 90)
        {
            mSligWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(3));
        }
        // AE, saving Mudokons: up out of a shadow on a floor awake Sligs walk, on their screen: only while each of
        // them has its back to him and walks away, or stands 150 or more off with its back to him. The climb is
        // some 54 frames in their sight. (FeeCo's path 1, Secret 18's way out: up from the left box's shadow at
        // 2362,980 with the Slig of 2487 turned his way, shot 14 times.)
        if (bot.SavesMudokons() && (under.mHidden || under.mHiddenStill) && !bot.GetWorld().mInvisible && mShadeHoistWaits < 600)
        {
            const s32 cam = nav.CameraOf(under.mX, under.mY - 5);
            bool wait = false;
            for (const SligAt& slig : bot.GetWorld().mSligs)
            {
                if (slig.mAsleep || slig.mPossessed || slig.mHalf != under.mHalf || std::abs(slig.mY - under.mY) > 30 || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
                {
                    continue;
                }
                const bool back = slig.mMotion != 5 && slig.mFacingLeft == (slig.mX < under.mX);
                const s32 off = std::abs(slig.mX - under.mX);
                wait = wait || !back || (slig.mMotion != 2 && off < 150) || off < 40;
                // (walking away: with the climb's frames, and some, before it can face him again: its walk to the end of
                // its beat ahead, its pause there and its turn. Secret 18's way out, seed 2: up as the Slig of 2387 turned its
                // back at its beat's end 25 off, shot on the climb as it came back, again and again.)
                if (slig.mMotion == 2 && slig.mBeatMax > slig.mBeatMin)
                {
                    wait = wait || SligBackFor(slig, under.mX) < 64;
                }
            }
            if (wait)
            {
                if (mShadeHoistWaits++ == 0)
                {
                    // (FeeCo: with the way on from there, to see why it is up here)
                    std::string on;
                    for (std::size_t k = 0; bot.GetWorld().mFeeco && k < path.size() && k < 12; k++)
                    {
                        const NavEdge& pe = nav.Edges()[path[k]];
                        on += " " + std::to_string(nav.Nodes()[pe.mTo].mX) + "," + std::to_string(nav.Nodes()[pe.mTo].mY) + "c" + std::to_string(pe.mClear);
                        if (pe.mClear >= 0)
                        {
                            const NavFeature& cf = nav.Input().mFeatures[pe.mClear];
                            on += "[k" + std::to_string(static_cast<s32>(cf.mKind)) + " " + std::to_string(cf.mX1) + ".." + std::to_string(cf.mX2) + " sw" + std::to_string(cf.mSwitch) + "=" +
                                std::to_string(bot.GetWorld().Switch(cf.mSwitch)) + "]";
                        }
                    }
                    bot.Log("under the hoist at " + std::to_string(under.mX) + "," + std::to_string(under.mY) + " in the shadow: up when the Sligs of this floor have their backs to him" + (on.empty() ? std::string() : " (way on:" + on + ")"));
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
        // Up onto a ledge a Slig stands on and turns: as it turns its back, so that all of the time it
        // stands that way is ahead (its sight is by its box and his: he is in it from the pull up, 30
        // frames on). And one that stands on that level across a gap: when it has its back to him.
        // Waited for under the ledge, which is a floor of its own with a Slig of its own: when that one
        // can be on his screen with its face to him within 75 frames he is off back to the last shadow
        // he was in, to come again when it has gone. The Barracks' path 9 (the trophy room): the Slig
        // at 1162,399 stands 90 to 120 with its back to the hoist at 1212 and 150 to 180 the other way,
        // and the one under it is back every 370.
        bool ledge = false;
        bool go = true;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            if (slig.mAsleep || slig.mPossessed || !slig.mSeen || slig.mHalf != top.mHalf || std::abs(slig.mY - top.mY) > 10 || slig.mX / camW != top.mX / camW)
            {
                continue;
            }
            if (slig.mBeatMax - slig.mBeatMin - 4 * cell >= 2 * cell)
            {
                continue;
            }
            const bool toward = slig.mFacingLeft == (slig.mX > top.mX);
            const s32 at = nav.NodeAt(slig.mX, slig.mY, slig.mHalf, 12);
            if (at < 0 || nav.Nodes()[at].mLine != top.mLine)
            {
                go = go && !toward;
                continue;
            }
            ledge = true;
            const u32 now = bot.Abe().mFrame;
            if (toward)
            {
                mLedgeToward = true;
                mLedgeAway = false;
            }
            else if (!mLedgeAway)
            {
                mLedgeAway = true;
                mLedgeSince = now;
            }
            go = go && ((!toward && mLedgeToward && now - mLedgeSince <= 8) || (toward && slig.mMotion == 5));
        }
        // (AE, saving them: and with another hoist up from the ledge next, onto a floor a Slig walks, only as that one
        // walks away with the time for both climbs and some: right beside the Slig of the ledge there is no waiting for
        // it. The Barracks' path 9, the trophy room: up at 1212,400 as the ledge's Slig turned, on up at once to 1187,340
        // as the one of 1287,339 turned back at the end of its beat; shot there, 12 deaths.)
        // (the next hoist up: after a walk or two along the ledge, as at 1212,400 -> 1187,400)
        s32 nextUp = -1;
        for (std::size_t i = 1; i < path.size() && i <= 3 && nextUp < 0; i++)
        {
            const EdgeKind kind = nav.Edges()[path[i]].mKind;
            if (kind == EdgeKind::eHoistUp)
            {
                nextUp = path[i];
            }
            else if (kind != EdgeKind::eWalk)
            {
                break;
            }
        }
        if (ledge && go && bot.IsAe() && bot.SavesMudokons() && nextUp >= 0)
        {
            const NavNode& top2 = nav.Nodes()[nav.Edges()[nextUp].mTo];
            for (const SligAt& slig : bot.GetWorld().mSligs)
            {
                if (slig.mAsleep || slig.mPossessed || slig.mHalf != top2.mHalf || std::abs(slig.mY - top2.mY) > 10 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(top2.mX, top2.mY - 5))
                {
                    continue;
                }
                if (!NextHoistSligClear(slig, top2.mX))
                {
                    go = false;
                    if (mTopSligSaid != static_cast<s32>(top2.mY))
                    {
                        mTopSligSaid = static_cast<s32>(top2.mY);
                        bot.Log("a Slig walks the floor of the next hoist up at " + std::to_string(top2.mX) + "," + std::to_string(top2.mY) + ": up onto the ledge only as it walks away too");
                    }
                }
            }
        }
        const s32 comes = ledge ? SligComes(bot, nav, under) : 9999;
        // (the wait ends after 1500 frames and he goes up whatever they do: failed instead, the Barracks' path 9 chant place search
        // gave up on the ledge of 1212,400 251 times and was then shot going up all the same)
        if (ledge && LedgeWaitOn(mLedgeWaits, go, comes))
        {
            if (comes < 75 && mSafeNode >= 0 && mSafeNode != cur && mLedgeRetreats < 12)
            {
                mLedgeRetreats++;
                bot.Log("a Slig is on its way back to this floor (" + std::to_string(comes) + " frames) before the one on the ledge has turned: back to the shadow at " + std::to_string(nav.Nodes()[mSafeNode].mX) + "," + std::to_string(nav.Nodes()[mSafeNode].mY));
                const s32 safe = mSafeNode;
                mBack = std::make_unique<GoToTask>("back to the shadow", [safe](s32 n)
                                                   { return n == safe; });
                return Next(bot, "");
            }
            mLedgeWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (ledge)
        {
            bot.Log("the Slig on the ledge turns its back: up at " + std::to_string(top.mX) + "," + std::to_string(top.mY) + " (the one of this floor " + std::to_string(comes) + " frames off)");
        }
        else if (!go && mSligWaits < 100)
        {
            mSligWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(3));
        }
    }
    // AO, up a hoist with a Scrab running at him along his floor: faced the way the hoist is grabbed, and up as its
    // run's last slide begins. The nest's camera 11, the hoist at 7483 and the floor Scrab after him from camera 10:
    // the jump up begun 4 frames before the slide, it came in on him still crouched to jump; begun 1 to 7 frames into
    // it, he was up and its lunge from where it stopped fell short; 9 or more, the lunge had him on the floor.
    if (first.mKind == EdgeKind::eHoistUp && !nav.Input().mIsAe && first.mFeature >= 0 && mScrabHoistWaits < 600)
    {
        const NavNode& foot = nav.Nodes()[cur];
        const s32 scrab = ScrabRunsAt(bot.GetWorld(), foot.mX, foot.mY, foot.mHalf);
        if (scrab >= 0)
        {
            const s32 dir = nav.Input().mFeatures[first.mFeature].mDir;
            if (dir != 2 && (dir == 0) != abe.mFacingLeft)
            {
                bot.Log("a Scrab runs at him under the hoist at " + std::to_string(foot.mX) + "," + std::to_string(foot.mY) + ": faced to it, up as it slides to a stop");
                mSteps--;
                return TaskStep::Do(Prim::Face(dir == 0));
            }
            if (scrab != 105)
            {
                mScrabHoistWaits++;
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    // AO, saving them: up a hoist only with the backs of the Sligs of both floors turned on his screen (ClimbSortieWaits), 600 frames at most. Not in a
    // flight (mHurry: the reflex off the floor of a Slig that woke): that Slig has seen him already, and waiting is what it shoots him in.
    if (first.mKind == EdgeKind::eHoistUp && !nav.Input().mIsAe && bot.SavesMudokons() && !bot.GetWorld().mInvisible && mClimbSligWaits < kClimbSligWaitMax && !mHurry)
    {
        const NavNode& under = nav.Nodes()[first.mFrom];
        const NavNode& top = nav.Nodes()[first.mTo];
        bool wait = false;
        const SligAt* why = nullptr;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != under.mHalf)
            {
                continue;
            }
            const bool here = std::abs(slig.mY - under.mY) <= 30 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(under.mX, under.mY - 5);
            const bool above = !here && std::abs(slig.mY - top.mY) <= 30 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(top.mX, top.mY - 5);
            // (not for one of his own floor whose beat goes over the hoist's foot: it walks by there, and there is no stretch of its back turned at the
            // foot to wait for; he stands in its beat as long as he waits. The Scrabanian Temple's path 1, Slig#7000 over 1353..1577 and the hoist of 1539:
            // waited under, shot on six tries; hoisted up at once, it walks by under him.)
            if (here && GoToTask::BeatCrossesFoot(slig.mBeatMin, slig.mBeatMax, under.mX))
            {
                continue;
            }
            if ((here || above) && ClimbSortieWaits(slig, above, above ? top.mX : under.mX))
            {
                wait = true;
                why = &slig;
            }
        }
        // (AO: the Sligs of the way beyond the hoist as well, not these two backs only: the way past their beats is asked for first, from
        // this very cell, once. A Slig waited for is noted as in the way (BeatWayTask::Wanted); this crossing is planned again from here,
        // with the beat way if it has one, and a plain one, waiting as it does, if not: Bot::NoteSligInTheWay, World::mBeatWayAsked.)
        if (wait && bot.GetWorld().mBeatWayAsked.count(first.mFrom) == 0)
        {
            bot.NoteSligInTheWay(why->mId, first.mFrom);
            bot.Log("under the hoist at " + std::to_string(under.mX) + "," + std::to_string(under.mY) + ": the Slig at " + std::to_string(why->mX) + "," + std::to_string(why->mY) +
                    " is in the way: the way past the Sligs' beats first");
            return TaskStep::Done();
        }
        if (wait)
        {
            if (mClimbSligWaits++ == 0)
            {
                bot.Log("under the hoist at " + std::to_string(under.mX) + "," + std::to_string(under.mY) + ": up when the Slig at " + std::to_string(why->mX) + "," + std::to_string(why->mY) +
                        " and the others of both floors have their backs to him");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    mClimbSligWaits = 0;
    mScrabHoistWaits = 0;
    mLastEdge = path[0];
    Prim press = Prim::Press(Btn::eUp);
    if (first.mKind == EdgeKind::eWell)
    {
        press.mAfter = LandingBits(bot, nav, path);
    }
    return TaskStep::Do(press);
}

TaskStep GoToTask::HoistDownStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    // Down into a shadow on a floor Sligs walk: he is seen as he drops and lands (not wholly in the
    // shadow until he stands in it), and the landing is heard by every Slig on that screen (AE: a noise
    // is heard on the screen it is made on, Events.cpp), which turns to it. So only while every Slig
    // awake on that floor is walking away from where he comes down and is off that screen. Feeco's
    // path 9, off the ledge at 1037,340: let down as the two came his way he was shot as he landed, and
    // let down behind their backs the nearer one, still on his screen, turned and shot.
    const NavNode& land = nav.Nodes()[first.mTo];
    // (AE's only: AO's Rupture Farms got through as it was, and did not with this)
    // (or down beside a shadow, the cell next to where he lands being one: the same, he steps into it.
    // And a Slig whose beat never leaves that screen is waited for at its beat's far end with its back to
    // him instead: FeeCo's Executive Offices, "lower yourself down when the bottom Slig is facing right",
    // the hoist at 1612 two pixels short of the shadow of 1589..1662.)
    bool beside = false;
    s32 shadeCell = -1;
    for (s32 k = 0; k < land.mEdgeCount; k++)
    {
        const NavEdge& on = nav.Edges()[land.mFirstEdge + k];
        // (hidden stood still is enough: he stands in it. Zulag 9's sixth level, the shadow of 513..565 a cell
        // from the hoist at 512.)
        if (on.mKind == EdgeKind::eWalk && (nav.Nodes()[on.mTo].mHidden || nav.Nodes()[on.mTo].mHiddenStill))
        {
            beside = true;
            shadeCell = on.mTo;
        }
    }
    // (any landing in the open: not while an awake Slig of that floor and screen faces it. Hung from the ledge he is
    // not seen; down on the floor he is. Zulag 9's third executive office: "When the Slig leaves, go down and drink a
    // Brew"; let down with the two walking his way, he was shot as he landed.)
    // (with Mudokons to save, OpenPiece owns the piece unless no certain window can ever come: then the older rule below, too)
    OpenVerdict letV;
    bool letOwned = false;
    if (nav.Input().mIsAe && bot.SavesMudokons() && !bot.GetWorld().mInvisible)
    {
        letV = OpenPieceGo(bot, path);
        TaskStep beamFail;
        letOwned = OpenOwns(bot, path, letV, "the let-down", beamFail);
        if (beamFail.mKind == TaskStep::Kind::eFailed)
        {
            return beamFail;
        }
    }
    if (nav.Input().mIsAe && !(bot.SavesMudokons() && letOwned) && !mDropTimed && !land.mHidden && !beside && !bot.GetWorld().mInvisible && mDropWait < 3000)
    {
        for (const SligAt& s : bot.GetWorld().mSligs)
        {
            if (s.mAsleep || s.mPossessed || s.mHalf != land.mHalf || std::abs(s.mY - land.mY) > 30 || nav.CameraOf(s.mX, s.mY - 5) != nav.CameraOf(land.mX, land.mY - 5))
            {
                continue;
            }
            const bool faces = s.mFacingLeft == (land.mX < s.mX);
            if (faces && std::abs(s.mX - land.mX) < 350)
            {
                if (mDropWait == 0)
                {
                    bot.Log("a Slig faces where he would be let down at " + std::to_string(land.mX) + "," + std::to_string(land.mY) + ": not till it turns");
                }
                mDropWait += 2;
                mSteps--;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
    }
    // (AE, saving them, in the Brewery: down as it turns its back at the near end of its beat with a shadow beside, below:
    // that is the time, and the wait for quiet that follows is not for it. It would see him in under 120 frames by its
    // walk alone, but it stands at the far end a while and he is in the shadow by then. Zulag 9's sixth level: the moment
    // waited out, he went down 3,000 frames on as it came back, s22/brew/z9v.)
    bool beatTimed = false;
    if (nav.Input().mIsAe && (land.mHidden || beside) && mDropWait < 1500)
    {
        for (const SligAt& s : bot.GetWorld().mSligs)
        {
            if (s.mAsleep || s.mPossessed || s.mHalf != land.mHalf || std::abs(s.mY - land.mY) > 30 || std::abs(s.mX - land.mX) > 700)
            {
                continue;
            }
            const bool away = s.mFacingLeft == (s.mX < land.mX);
            const s32 landCam = nav.CameraOf(land.mX, land.mY - 5);
            // (or by its beat as watched, where the map's bounds for it are not known: Zulag 9's sixth level)
            const bool stays = (s.mBeatMax > s.mBeatMin && nav.CameraOf(s.mBeatMin, s.mY - 5) == landCam && nav.CameraOf(s.mBeatMax, s.mY - 5) == landCam) ||
                               (nav.CameraOf(s.mX, s.mY - 5) == landCam && bot.BeatStaysOnScreen(s));
            // (the way down is 48 frames and the step into the shadow some 20 more: for as long as that it is
            // not to look his way again. Measured: let down with it 130 off and walking away, it was at
            // its beat's end and back to face him as he landed.)
            const s32 camX = (land.mX / nav.Input().mCamW) * nav.Input().mCamW;
            // (or as it turns its back at the end of its beat nearest him, wherever that turns out to be: a
            // door shut across its beat makes it shorter than its bounds say. Measured there: 1662 to 1762,
            // 78 frames from its turn at 1662 to its turn back at 1762.)
            bool room = stays ? (Domain::FramesUntilSees(nav, s, land.mX, camX, camX + nav.Input().mCamW) >= 70 || (std::abs(s.mX - land.mX) <= 60 && s.mMotion != 0)) : nav.CameraOf(s.mX, s.mY - 5) != landCam;
            // (one that never leaves, with a shadow beside where he lands: only as it turns its back at the near end
            // of its beat, within a cell of him. The way down and the step into the shadow are some 40 frames, and a
            // short beat has it at the far end and back sooner than that from further on. "Lower yourself over the
            // edge when the Slig is facing right, drop and immediately sneak one step forward to the shadow." Let
            // down with it 60 on, it turned as he stepped into the shadow: Zulag 9, a beat of 100.)
            if (stays && beside && !land.mHidden)
            {
                room = std::abs(s.mX - land.mX) <= 25 && s.mMotion != 0;
                beatTimed = room && away && bot.SavesMudokons() && bot.GetWorld().mBrewery;
            }
            if (!away || !room)
            {
                mDropWait += 2;
                mSteps--;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
    }
    // (with Mudokons to save, let down onto a Slig's floor anywhere only when the whole open piece from the Down press to the next safe
    // place is certain, OpenPieceGo: hung he is shot too. The Mines' path 5, down off the ledge at 2312,620 with the Sligs of 2587..2737,
    // to the car at 2287: some 82 frames.)
    if (nav.Input().mIsAe && bot.SavesMudokons() && !beatTimed && !bot.GetWorld().mInvisible && !letOwned && mDropWait < 3000 && SligSeesIn(bot, land.mX, land.mY, land.mHalf) < 120)
    {
        // (the older rule: no certain window can ever come for this piece, or it is marked)
        mDropWait += 2;
        mSteps--;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (nav.Input().mIsAe && bot.SavesMudokons() && !beatTimed && !bot.GetWorld().mInvisible && letOwned)
    {
        const OpenVerdict& v = letV;
        if (!v.mGo)
        {
            if (mOpenWaits >= OpenPiece::kNoWindowSteps)
            {
                return TaskStep::Failed("Sligs never away for " + std::to_string(mOpenWaits) + " frames from the let-down at " + std::to_string(land.mX) + "," + std::to_string(land.mY) + " (open " + std::to_string(v.mFrames) + ")", FailWhy::eOther, FailFlag::kNoWindow);
            }
            if (mOpenWaits++ == 0)
            {
                bot.Log("let down to " + std::to_string(land.mX) + "," + std::to_string(land.mY) + ": held, " + std::to_string(v.mFrames) + " open frames, a Slig certain " + std::to_string(v.mCertain) + (v.mBeam ? "" : ", the beam on it") + ", most " + std::to_string(v.mMost) + (v.mMost < v.mFrames + OpenPiece::kMargin ? " NEVER" : " EXISTS"));
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mOpenWaits > 0)
        {
            bot.Log("let down to " + std::to_string(land.mX) + "," + std::to_string(land.mY) + ": the window came after " + std::to_string(mOpenWaits) + " frames held (open " + std::to_string(v.mFrames) + ", a Slig certain " + std::to_string(v.mCertain) + ")");
        }
        // (a leg begun in a window that is certain for this long, and no longer than the leg itself (its open frames), is not broken off by the flee
// reflex: Bot::MakeFlee. FeeCo's depot, path 3: with no Slig the certain frames are endless, and the reflex was off for the rest of the path.)
        bot.KeepOnUntil(bot.Abe().mFrame + static_cast<u32>(std::max(0, std::min(v.mCertain, v.mFrames))));
        mOpenWaits = 0;
    }
    mDropWait = 0;
    mLastEdge = path[0];
    // (and once down, the step into the shadow beside before anything else: next)
    mShadeAfterDrop = !land.mHidden && beside ? shadeCell : -1;
    mShadeFrom = first.mTo;
    mShadeSteps = 0;
    // (AO: down onto a floor with a Scrab on it, and on along it: the way on and run held through the landing, so that he lands into the run
    // as his feet touch)
    Prim press = Prim::Press(Btn::eDown);
    press.mAfter = LandRunAfter(nav, bot.GetWorld(), path);
    return TaskStep::Do(press);
}

} // namespace BotAe
