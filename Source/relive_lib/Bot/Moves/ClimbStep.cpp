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

namespace Bot {

s32 GoToTask::JumpUpPastGuard(const NavGraph& nav, const World& world, s32 cell, const NavEdge& hoistUp, bool hurry)
{
    return 0;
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
    return (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && e.mFeature >= 0 &&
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
    if ((e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump) || CatchesLedge(nav, e))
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
    if (first.mKind == EdgeKind::eHoistUp && first.mFeature >= 0 && mScrabHoistWaits < 600)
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
    if (first.mKind == EdgeKind::eHoistUp && bot.SavesMudokons() && !bot.GetWorld().mInvisible && mClimbSligWaits < kClimbSligWaitMax && !mHurry)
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
    bool beatTimed = false;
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

} // namespace Bot
