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

bool GoToTask::LetsGoAfterJump(const NavGraph& nav, const NavEdge& e, s32 abeX, s32 abeY)
{
    if (nav.Input().mIsAe || e.mKind != EdgeKind::eRunJump)
    {
        return false;
    }
    const NavNode& to = nav.Nodes()[e.mTo];
    const s32 under = nav.NodeAt(abeX, to.mY, to.mHalf);
    return to.mY > abeY + 30 && under >= 0 && nav.Nodes()[under].mLine == to.mLine && !nav.Nodes()[under].mHazard;
}

bool GoToTask::CatchingRunJumpWanted(const NavGraph& nav, const World& world, const NavEdge& e)
{
    if (e.mKind != EdgeKind::eRunJump || !CatchesLedge(nav, e))
    {
        return true;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    bool plainExists = false;
    for (const NavEdge& p : nav.Edges())
    {
        if (p.mTo != e.mTo || p.mFeature >= 0 || (p.mKind != EdgeKind::eRunJump && p.mKind != EdgeKind::eHop) || nav.Nodes()[p.mFrom].mLine != from.mLine)
        {
            continue;
        }
        plainExists = true;
        if (LandsBySligWithCatch(nav, world, p))
        {
            return true;
        }
    }
    return !plainExists;
}

bool GoToTask::HopsOver(const NavGraph& nav, const World& world, const std::vector<s32>& path)
{
    if (path.size() < 3)
    {
        return false;
    }
    const NavEdge& first = nav.Edges()[path[0]];
    bool under = false;
    for (std::size_t k = 0; k < 3; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        if (e.mKind != EdgeKind::eWalk || e.mLeft != first.mLeft || e.mCrouched)
        {
            return false;
        }
        const NavNode& to = nav.Nodes()[e.mTo];
        if (k < 2)
        {
            under = under || Domain::TooFastToWalk(nav, world, to);
        }
        else if (Domain::TooFastToWalk(nav, world, to) || to.mHazard || to.mLow)
        {
            return false;
        }
    }
    // (from a cell that is clear of it himself)
    return under && !Domain::TooFastToWalk(nav, world, nav.Nodes()[first.mFrom]);
}

bool GoToTask::HopOnBack(bool faces, s32 frame, s32& faced)
{
    if (faces)
    {
        faced = frame;
    }
    // (not while it faces him, nor on a back it has had turned for a while already)
    return !(faces || faced < 0 || frame - faced > 8);
}

TaskStep GoToTask::RunJumpStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    // (AE, saving Mudokons: a running jump up whose run-up is out in the open under Sligs, told of)
    if (bot.IsAe() && bot.SavesMudokons() && path[0] != mJumpTold && nav.Nodes()[first.mTo].mY < nav.Nodes()[cur].mY - 20)
    {
        mJumpTold = path[0];
        const s32 open = Bot::OpenRunUnderSligs(nav, bot.GetWorld(), first);
        if (open > 0)
        {
            bot.Log("running jump " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " -> " + std::to_string(nav.Nodes()[first.mTo].mX) + "," + std::to_string(nav.Nodes()[first.mTo].mY) +
                    " takes off at " + std::to_string(first.mX) + ", " + std::to_string(open) + " open cells under Sligs, cost " + std::to_string(bot.EdgeCostFn()(first)));
        }
    }
{
    // A run-up of one cell: only out of a turn does he run at once (from a stand facing the way he is not
    // at a run by the take-off, and goes off the end without the jump: the Mines' path 4, off 2537,1400
    // into the drill's pit, twice). So he is turned away first, and the jump's own run turns him back.
    // (AO: a takeoff at the cell he stands on: a step back first, where the cell behind is clear and on his floor, and the
    // running jump from there at a run through this cell (WalkStep). The turn away and back is no run up in AO: stood at
    // the takeoff, he was a cell on before he was off the ground. The Stock Yards' way back, path 2: from 440 onto the mine
    // at 465 each time; from 415, three frames of a run and the jump at 440 catch the ledge of 515.)
    if (!bot.IsAe() && !mJumpBackedUp && abe.Settled() && abe.mMove == Move::eIdle && std::abs(first.mX - abe.mX) * (nav.Nodes()[cur].mHalf ? 2 : 1) <= 12)
    {
        const NavNode& here = nav.Nodes()[cur];
        const NavGraph::EdgeCost cost = bot.EdgeCostFn();
        for (s32 k = here.mFirstEdge; k < here.mFirstEdge + here.mEdgeCount; k++)
        {
            const NavEdge& back = nav.Edges()[k];
            const NavNode& to = nav.Nodes()[back.mTo];
            if (back.mKind == EdgeKind::eWalk && back.mLeft != first.mLeft && to.mLine == here.mLine && !to.mHazard && cost(back) >= 0)
            {
                mJumpBackedUp = true;
                bot.Log("a cell back from " + std::to_string(here.mX) + " for a run up to the running jump");
                return TaskStep::Do(Prim::MoveTo(to.mX, Gait::eWalk));
            }
        }
    }
    const bool shortRun = std::abs(first.mX - abe.mX) * (nav.Nodes()[cur].mHalf ? 2 : 1) <= 38;
    // (AO: stood facing away from a short run's way already, he is as good as turned away: the jump's own run turns him at
    // once. Off the Paramonian Temple nest's lift at 2538,2239, facing right, he was turned left and back right first, twenty
    // frames, and the Paramites that drop there had him.)
    // (nor, AO, with a Scrab loose on his floor near him: the turn away and back is twenty frames in its reach, and from a
    // stand he is off a cell past the takeoff, which a catch of the ledge allows. The Stock Yards' path 6: down at 2463,339
    // in the timed crossing of the Scrab's floor, the jump to hang from 2363 from the takeoff at 2438; turned to face the
    // Scrab at 2538 first, it had him. In the run of 12-03 he ran at once from 2463, was off at 2413 and hung at 2363.)
    bool scrabNear = false;
    for (const ScrabAt& scrab : !bot.IsAe() && shortRun ? bot.GetWorld().mScrabs : NoneOf<ScrabAt>())
    {
        scrabNear = scrabNear || (!scrab.mPossessed && scrab.mHalf == nav.Nodes()[cur].mHalf && std::abs(scrab.mY - abe.mY) <= 30 && std::abs(scrab.mX - abe.mX) <= 400);
    }
    if (!bot.IsAe() && shortRun && abe.mMove == Move::eIdle && (abe.mFacingLeft != first.mLeft || scrabNear) && !mJumpTurned)
    {
        mJumpTurned = true;
    }
    if (shortRun && abe.mMove == Move::eIdle && abe.mFacingLeft == first.mLeft && !mJumpTurned)
    {
        mJumpTurned = true;
        return TaskStep::Do(Prim::Face(!first.mLeft));
    }
    if (abe.mFacingLeft != first.mLeft && !(shortRun && mJumpTurned))
    {
        return TaskStep::Do(Prim::Face(first.mLeft));
    }
    mJumpTurned = false;
}
    // Over a gap a drill comes down in, between floors at one height: begun when the whole of the jump is
    // clear of it (EdgeCostFn lets such a jump be, for this). The brewery's third Zulag, along its top.
    {
        const NavNode& a = nav.Nodes()[first.mFrom];
        const NavNode& b = nav.Nodes()[first.mTo];
        const s32 cell = NavGraph::GridStep(a.mHalf);
        bool drill = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            drill = drill || (f.mKind == FeatureKind::eSweep && f.mHalf == a.mHalf && f.mY2 - f.mY1 > f.mX2 - f.mX1 && f.mX2 > std::min(a.mX, b.mX) + cell / 2 && f.mX1 < std::max(a.mX, b.mX) - cell / 2 &&
                              f.mY2 >= std::min(a.mY, b.mY) - 60 / (a.mHalf ? 2 : 1) && f.mY1 <= std::max(a.mY, b.mY));
        }
        if (drill && abe.Settled() && mJumpDrillWaits < 3000 && !SweepsClear(nav, bot.GetWorld(), path, 1, bot.SweepLate()))
        {
            if (mJumpDrillWaits++ == 0)
            {
                bot.Log("a drill in the gap he jumps: waiting for it to be down and out of the way");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mJumpDrillWaits = 0;
    }
    mLastEdge = path[0];
    {
        Prim jump = Prim::RunJump(first.mX, first.mLeft);
        // (AE, saving them: from under a low ceiling, begun as a roll that comes up into the run, NavGraph's roll into a
        // running jump to a ledge)
        if (bot.IsAe() && bot.SavesMudokons() && nav.Nodes()[first.mFrom].mLow && !nav.Nodes()[first.mFrom].mHalf)
        {
            jump.mRunUp = nav.Nodes()[first.mFrom].mX;
        }
        // (chased, and six cells of floor to run on where he comes down: on at a run)
        std::size_t on = 1;
        while (on < path.size() && nav.Edges()[path[on]].mKind == EdgeKind::eWalk && nav.Edges()[path[on]].mLeft == first.mLeft)
        {
            on++;
        }
        // (or in a hurry: a run past a Scrab, ScrabWellLureTask's dash in the Scrabs' nest, where the one that came down
        // off the ledge jumped the gap after him and had him as he slid to a stop)
        // (or up a hoist a few cells on that his run takes through: on at a run into its jump, a stop at the landing would put the jump's run-up
        // a cell and a half too far on, into the portal of his own that takes it. The Scrabanian Temple's path 8, 1464 on to the ledge of 1564.)
        const bool hoistNext = on < path.size() && nav.Edges()[path[on]].mKind == EdgeKind::eHoistUp && nav.Edges()[path[on]].mFeature >= 0 && !bot.IsAe() &&
                               (nav.Input().mFeatures[static_cast<std::size_t>(nav.Edges()[path[on]].mFeature)].mDir == 2 ||
                                (nav.Input().mFeatures[static_cast<std::size_t>(nav.Edges()[path[on]].mFeature)].mDir == 0) == first.mLeft);
        jump.mRunOut = (bot.RecentlyChased() || mHurry) && first.mFeature < 0 && (on >= 7 || hoistNext);
        jump.mX2 = first.mX2;
        jump.mX3 = first.mX3;
        mLastEdge = path[ChainJumps(bot, path, 0, jump, mHurry)];
        return TaskStep::Do(jump);
    }
}

s32 GoToTask::RunIntoJump(const NavGraph& nav, const std::vector<s32>& path, s32 abeX, bool half)
{
    const s32 cell = NavGraph::GridStep(half);
    // (as far as a walk goes the same way at one go, WalkStep's 40 edges)
    for (std::size_t k = 0; k < path.size() && k < 40; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        const NavNode& from = nav.Nodes()[e.mFrom];
        if (from.mHazard || from.mLow || from.mSweep >= 0 || from.mSweepHigh >= 0 || from.mHalf != half)
        {
            return -1;
        }
        // (a hoist up at the end of the walks, grabbed facing the way he runs: a running jump through it catches its ledge,
        // NavGraph::AddRunJumps, from two cells short of its foot, as WalkStep's hurry takes it. Not a running jump of the
        // path's own: begun from a run that long, over gaps and screens, it fell short in the escapes from the temples.)
        if (e.mKind == EdgeKind::eHoistUp && k > 0 && e.mFeature >= 0)
        {
            const bool left = nav.Edges()[path[0]].mLeft;
            const NavFeature& hoist = nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)];
            const bool faces = hoist.mDir == 2 || (hoist.mDir == 0) == left;
            return faces && (from.mX - abeX) * (left ? -1 : 1) >= 4 * cell ? static_cast<s32>(k) : -1;
        }
        if (e.mKind != EdgeKind::eWalk || e.mLeft != nav.Edges()[path[0]].mLeft || e.mFeature >= 0)
        {
            return -1;
        }
    }
    return -1;
}

TaskStep GoToTask::HopStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    if (abe.mFacingLeft != first.mLeft)
    {
        return TaskStep::Do(Prim::Face(first.mLeft));
    }
    // Down to the level of a Slig that stands on that screen and looks one way and the other: as it turns
    // its back to where he lands, which is when it is longest before it looks that way again. (It hears
    // him land: what comes next is to be done at once. Bonewerkz' path 1: "hop from directly over the
    // lever to the middle of the lift when the Slig faces left, and immediately go down".)
    // (not at a run from Slogs: there is no waiting then, and its back is what there is. The Executive Office
    // of Bonewerkz: "jump over him and keep going".)
    // (down beside the lever of an open gate: as the Sligs are all beyond it, see the drop)
    if (nav.Input().mIsAe && !bot.GetWorld().mInvisible && GateShutsOut(bot, nav, first.mTo, &mSligMoved, mHopWaits > 3000) == 2 && mHopWaits < 12000)
    {
        mHopWaits++;
        mSteps--;
        return TaskStep::Do(Prim::Wait(1));
    }
    if (GateShutsOut(bot, nav, first.mTo) == 0 && nav.Input().mIsAe && !bot.GetWorld().mInvisible && !DrivenOn(bot, cur) && nav.Nodes()[first.mTo].mY > nav.Nodes()[cur].mY + 30 && !nav.Nodes()[first.mTo].mHidden && (mHopWaits < 600 || bot.SavesMudokons()) && !mCycleOn && !OnCyclingDoor(bot, nav, cur))
    {
        const NavNode& to = nav.Nodes()[first.mTo];
        bool wait = false;
        const bool saves = bot.SavesMudokons();
        const OpenVerdict ov = saves ? OpenPieceGo(bot, path) : OpenVerdict();
        TaskStep beamFail;
        const bool owned = saves && OpenOwns(bot, path, ov, "the hop down", beamFail);
        if (saves && beamFail.mKind == TaskStep::Kind::eFailed)
        {
            return beamFail;
        }
        if (owned)
        {
            // (saving them: the whole open piece from the hop to the next safe place is timed as one, OpenPieceGo. Not the hop down
            // behind a Slig's back, or with quiet for a way on: a Slig that is off his screen is the one that matters, and for as long
            // as the piece takes. The Mines' path 5: down off the ledge at 2312,620 with the Sligs of 2587..2737.)
            const OpenVerdict& v = ov;
            wait = !v.mGo;
            if (wait)
            {
                if (OpenPiece::kNoWindowSteps <= mOpenWaits)
                {
                    return TaskStep::Failed("Sligs never away for " + std::to_string(mOpenWaits) + " frames from the hop down to " + std::to_string(to.mX) + "," + std::to_string(to.mY) + " (open " + std::to_string(v.mFrames) + ")", FailWhy::eOther, FailFlag::kNoWindow);
                }
                if (mOpenWaits++ == 0)
                {
                    bot.Log("hop down to " + std::to_string(to.mX) + "," + std::to_string(to.mY) + ": held, " + std::to_string(v.mFrames) + " open frames, a Slig certain " + std::to_string(v.mCertain) + (v.mBeam ? "" : ", the beam on it") + ", most " + std::to_string(v.mMost) + (v.mMost < v.mFrames + OpenPiece::kMargin ? " NEVER" : " EXISTS"));
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (mOpenWaits > 0)
            {
                bot.Log("hop down to " + std::to_string(to.mX) + "," + std::to_string(to.mY) + ": the window came after " + std::to_string(mOpenWaits) + " frames held (open " + std::to_string(v.mFrames) + ", a Slig certain " + std::to_string(v.mCertain) + ")");
            }
            // (a leg begun in a window that is certain for this long, and no longer than the leg itself (its open frames), is not broken off by the flee
// reflex: Bot::MakeFlee. FeeCo's depot, path 3: with no Slig the certain frames are endless, and the reflex was off for the rest of the path.)
            bot.KeepOnUntil(bot.Abe().mFrame + static_cast<u32>(std::max(0, std::min(v.mCertain, v.mFrames))));
            mOpenWaits = 0;
        }
        else
        {
            // (the older rule: not owned by OpenPiece, or no Mudokons to save)
            // (the way on from the landing: left or right, along the floor)
            const bool goesLeft = path.size() > 1 ? nav.Edges()[path[1]].mLeft : first.mLeft;
            bool clear = true;
            for (const SligAt& slig : bot.GetWorld().mSligs)
            {
                if (slig.mAsleep || slig.mPossessed || slig.mHalf != to.mHalf || std::abs(slig.mY - to.mY) > 10 || std::abs(slig.mX - to.mX) > 350)
                {
                    continue;
                }
                const bool onScreen = nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(to.mX, to.mY - 5);
                clear = clear && SligClearOfLanding(slig, onScreen, to.mX, goesLeft);
                if (!onScreen)
                {
                    continue;
                }
                wait = !HopOnBack(slig.mFacingLeft == (to.mX < slig.mX), static_cast<s32>(abe.mFrame), mHopFaced) || wait;
                // (with Mudokons to save: not with it on the way on, or where it can turn to him as he goes: behind him, walking away)
                wait = wait || (saves && !SligBehindWayOn(slig, to.mX, goesLeft));
            }
            // (with Mudokons to save, a back turned isn't enough: one that stops at the end of its beat turns again
            // soon, and seen below it shoots, at a Mudokon in the way too. Down only with quiet for what comes after.
            // The Mines' path 5: down off the ledge at 2312,620 with the Slig at 2587.)
            // (and for as long as the way on needs, not a flat 120: the frames he is in the open from the landing, and 10, at most 120)
            wait = wait || (saves && SligSeesIn(bot, to.mX, to.mY, to.mHalf) < HopQuietAsked(FramesSeenFrom(nav, path, 1, to.mHalf, true)));
            // (and when the first waiting is spent, with Mudokons to save: not blind, but as the Sligs are clear of the landing, as it
            // begins, or after a long clear. Zulag 9's third office: the Slig of 1412..1562 is never behind its back for the quiet asked,
            // and goes off the landing's screen once a cycle.)
            if (saves && wait && mHopWaits >= 600)
            {
                mHopClearFor = clear ? mHopClearFor + 1 : 0;
                if (HopLateGo(clear, mHopClearFor))
                {
                    bot.Log("no quiet moment came: down as the Sligs of that floor are clear of the landing at " + std::to_string(to.mX) + "," + std::to_string(to.mY));
                    wait = false;
                }
            }
            // (and when that is spent too, the step fails)
            if (HopWaitFails(saves, wait, mHopWaits))
            {
                return TaskStep::Failed("no quiet moment on the Slig's floor at " + std::to_string(to.mX) + "," + std::to_string(to.mY));
            }
        }
        if (wait)
        {
            if (mHopWaits++ == 0)
            {
                bot.Log("a Slig stands on the level he hops down to at " + std::to_string(to.mX) + "," + std::to_string(to.mY) + ": as it turns its back");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    // (AE, a run that saves Mudokons: over a gap a drill comes up and down in, between floors at one height, as RunJumpStep: when
    // the whole of the hop is clear of it. The Mines' path 4, back from the ring of 10001: "Jump back over the drill to the left
    // ledge", the hop from 2162,1400 to 2062,1400 over the drill of 2088..2112.)
    // (AO, saving them: and the hop along a floor over the cells a meat saw comes down on or a trap door of ones that take turns
    // opens under, Bot's EdgeCostFn lets such a hop be for this. The Rupture Farms' path 20: "When the first grinder is going up,
    // jump to get past it", from 1339,712 over the door of 1353 and the saw of 1378 to 1414.)
    const bool aoOverSweep = !bot.IsAe() && bot.SavesMudokons() && AoHopOverSweep(nav, first);
    if ((bot.IsAe() && bot.SavesMudokons()) || aoOverSweep)
    {
        // (AE, saving them, in FeeCo's lobby: and the hop that ends hung from the far ledge at his own height, its edge going on
        // down to the floor under it. Secret 26's way: off the shadow of 1837,360 to hang at 1737 over the drills of 1750..1800,
        // hopped as both Sligs walked away, he died at 1812,356 in the air, the hop was banned at its first death, and the way
        // round by the hoist at 1812 left him in the open there: 6 deaths and the lobby's three given up (seed 3, c58's full run).)
        const bool hungAcross = bot.GetWorld().mFeeco && bot.GetWorld().mFeecoLobby && first.mHung;
        const bool drill = aoOverSweep || DrillInHopGap(nav, first, hungAcross);
        if (drill && abe.Settled() && mJumpDrillWaits < 3000 && !SweepsClear(nav, bot.GetWorld(), path, 1, bot.SweepLate()))
        {
            if (mJumpDrillWaits++ == 0)
            {
                bot.Log("a drill in the gap he hops: waiting for it to be down and out of the way");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mJumpDrillWaits = 0;
    }
    mLastEdge = path[0];
    // Hop after hop the same way along a floor: in one, the button held on through them, with no stop between
    // (Bonewerkz' fifth annex: "hold the hop button to triple-jump over all of them". Hopped one at a time, he
    // stood between two mines as the flying Slig's grenade set one off.)
    Prim hop = Prim::Press(Btn::eHop);
    // (but not on from where flying mines have him duck: the next hop is timed against them from there. Scrabania's path
    // 8: down between the mines at 2413, on at once to 2488, under the mine that comes along over them.)
    const BombCycle& mines = bot.GetBombCycle();
    for (std::size_t i = 1; i < path.size() && nav.Edges()[path[i]].mKind == EdgeKind::eHop && nav.Edges()[path[i]].mLeft == first.mLeft &&
                            nav.Nodes()[nav.Edges()[path[i]].mTo].mLine == nav.Nodes()[cur].mLine && nav.Nodes()[first.mTo].mLine == nav.Nodes()[cur].mLine;
         i++)
    {
        bool duck = false;
        if (mines.Any() && BombStop(nav, mines, nav.Edges()[path[i]].mFrom, duck) && duck)
        {
            break;
        }
        hop.mRepeat++;
    }
    // (AO: down onto a floor with a Scrab on it and on along it: the way on and run held through the landing, as after a hoist's drop)
    hop.mAfter = LandRunAfter(nav, bot.GetWorld(), path);
    return TaskStep::Do(hop);
}

bool GoToTask::AoHopOverSweep(const NavGraph& nav, const NavEdge& hop)
{
    const NavNode& a = nav.Nodes()[hop.mFrom];
    const NavNode& b = nav.Nodes()[hop.mTo];
    if (nav.Input().mIsAe || !nav.Input().mSaves || hop.mKind != EdgeKind::eHop || hop.mHung || a.mHalf != b.mHalf || std::abs(a.mY - b.mY) > 5)
    {
        return false;
    }
    const s32 cell = NavGraph::GridStep(a.mHalf);
    bool over = false;
    for (s32 x = std::min(a.mX, b.mX) + cell; x < std::max(a.mX, b.mX); x += cell)
    {
        const s32 n = nav.NodeAt(x, a.mY, a.mHalf, 10);
        if (n >= 0 && nav.Nodes()[n].mSweep >= 0)
        {
            const NavFeature& f = nav.Input().mFeatures[nav.Nodes()[n].mSweep];
            // (a meat saw that comes down onto the floor, or a trap door of ones that take turns)
            if (!(f.mKind == FeatureKind::eTrapDoor && f.mCycles) && !(f.mKind == FeatureKind::eSweep && f.mY2 - f.mY1 > f.mX2 - f.mX1))
            {
                return false;
            }
            over = true;
        }
    }
    return over;
}

bool GoToTask::DrillInHopGap(const NavGraph& nav, const NavEdge& hop, bool hungAcross)
{
    // (a drill that comes up and down in the gap between the two floors, not one of them: the hung hop's far end is the ledge
    // he hangs from, at the height he hops from, not the floor under it that its edge ends on)
    const NavNode& a = nav.Nodes()[hop.mFrom];
    const NavNode& b = nav.Nodes()[hop.mTo];
    const s32 cell = NavGraph::GridStep(a.mHalf);
    const s32 bY = hungAcross ? a.mY : b.mY;
    if (std::abs(a.mY - bY) * (a.mHalf ? 2 : 1) > 20)
    {
        return false;
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eSweep && f.mHalf == a.mHalf && f.mY2 - f.mY1 > f.mX2 - f.mX1 && f.mX2 > std::min(a.mX, b.mX) + cell / 2 && f.mX1 < std::max(a.mX, b.mX) - cell / 2 &&
            f.mY2 >= std::min(a.mY, bY) - 60 / (a.mHalf ? 2 : 1) && f.mY1 <= std::max(a.mY, bY))
        {
            return true;
        }
    }
    return false;
}

s32 GoToTask::HangGap(const NavGraph& nav, const std::vector<s32>& path, std::size_t count, s32* hangX)
{
    for (std::size_t g = 0; g < count && g < path.size(); g++)
    {
        const NavEdge& e = nav.Edges()[path[g]];
        if (e.mLeft != nav.Edges()[path[0]].mLeft)
        {
            return -1;
        }
        if (e.mKind == EdgeKind::eWalk)
        {
            continue;
        }
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        if ((e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump) || std::abs(from.mY - to.mY) > 12 || from.mRide || to.mRide)
        {
            return -1;
        }
        const s32 step = NavGraph::GridStep(to.mHalf);
        // (at a run, from a cell back at least: from standing at the end he goes off too slowly to get across, and falls
        // short. Scrabania's path 7, off 3562 at the gap of 3576..3626; from 3387 at the one of 3425..3476 he got across.)
        const s32 lip = e.mKind == EdgeKind::eRunJump ? e.mX : from.mX;
        if (std::abs(lip - nav.Nodes()[nav.Edges()[path[0]].mFrom].mX) < step)
        {
            return -1;
        }
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            // (facing the way he goes, at the near end of the far floor)
            if (f.mKind == FeatureKind::eEdge && f.mA == 1 && (f.mAnyScale || f.mHalf == to.mHalf) && (f.mDir == 2 || (f.mDir == 0) == e.mLeft) && to.mX >= f.mX1 - step && to.mX <= f.mX2 + step &&
                std::abs(f.mY1 - to.mY) <= 12)
            {
                if (hangX)
                {
                    *hangX = (f.mX1 + f.mX2) / 2;
                }
                return static_cast<s32>(g);
            }
        }
        return -1;
    }
    return -1;
}

// One row of a measured climb: his box about his place (left, top, right, bottom, as he faces left), the place's y from its reference, and which of the two
// reference nodes it is about (0: the first, 1: the second)
struct ClimbRow final
{
    s32 mL;
    s32 mT;
    s32 mR;
    s32 mB;
    s32 mOff;
    s32 mRef;
};

// The widest a pixel grow of the mine's box that leaves every row clear, 0..12; -1 where it is hit already. Frame k of the rows is `later + k` frames from the last seen.
static s32 ClimbGap(const BombCycle& bombs, const std::vector<ClimbRow>& rows, s32 x, s32 y0, s32 y1, bool facingLeft, s32 later)
{
    s32 gap = 12;
    for (std::size_t k = 0; k < rows.size(); k++)
    {
        const ClimbRow& r = rows[k];
        const s32 l = facingLeft ? r.mL : -r.mR;
        const s32 rt = facingLeft ? r.mR : -r.mL;
        const s32 y = (r.mRef == 0 ? y0 : y1) + r.mOff;
        const BombCycle::Box box{x + l, y + r.mT, x + rt, y + r.mB};
        for (s32 g = 0; g <= gap; g++)
        {
            if (bombs.HitsExact(false, std::max(0, later + static_cast<s32>(k)), box, g))
            {
                gap = g - 1;
                break;
            }
        }
        if (gap < 0)
        {
            return -1;
        }
    }
    return gap;
}

s32 GoToTask::ChainGap(const NavGraph& nav, const BombCycle& bombs, s32 ledge, s32 edge, bool facingLeft, s32 later)
{
    const NavNode& a = nav.Nodes()[static_cast<std::size_t>(ledge)];
    const NavEdge& e = nav.Edges()[static_cast<std::size_t>(edge)];
    const NavNode& b = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    std::vector<ClimbRow> rows;
    for (s32 k = 0; k < 24 + 41 + 12; k++)
    {
        const s32 idx = std::min(k, 24 + 41 - 1);
        const s32* row = kAoChain[idx];
        // (his place is a pixel above the node's)
        rows.push_back({row[0], row[1], row[2], row[3], row[4], idx < 24 + 15 ? 0 : 1});
    }
    return ClimbGap(bombs, rows, a.mX, a.mY - 1, b.mY - 1, facingLeft, later);
}

s32 GoToTask::DescentGap(const NavGraph& nav, const BombCycle& bombs, s32 upper, s32 edge, bool facingLeft, s32 later)
{
    const NavNode& a = nav.Nodes()[static_cast<std::size_t>(upper)];
    const NavEdge& e = nav.Edges()[static_cast<std::size_t>(edge)];
    const NavNode& b = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    // (the first six rows are the end of the chant he came out of in the run that was measured, m=151: he is settled when the way down is
    // decided, and goes into the climb down two frames after the press, which is the table's row 6 three frames sooner than there)
    static const std::size_t kChantTail = 6;
    std::vector<ClimbRow> rows;
    for (std::size_t k = kChantTail; k < sizeof(kAoDescent) / sizeof(kAoDescent[0]); k++)
    {
        rows.push_back({kAoDescent[k][0], kAoDescent[k][1], kAoDescent[k][2], kAoDescent[k][3], kAoDescent[k][4], kAoDescent[k][5]});
    }
    later += 3;
    // (the walk off the end: 4 frames standing, then falling)
    for (s32 k = 0; k < 4; k++)
    {
        rows.push_back({-23, -52, 22, -1, 0, 1});
    }
    static const s32 kFall[9] = {1, 3, 6, 10, 16, 23, 32, 42, 53};
    for (const s32 f : kFall)
    {
        rows.push_back({-23, -52, 22, -1, f, 1});
    }
    return ClimbGap(bombs, rows, a.mX, a.mY - 1, b.mY - 1, facingLeft, later);
}

std::size_t GoToTask::ChainJumps(Bot& bot, const std::vector<s32>& path, std::size_t at, Prim& jump, bool hurry)
{
    // With a mine the way sets going after him (BombCycle::Sleepers): on into the running jumps after this one too, up
    // to four in all, at a run along the floors between with no stop (Prim::RunJump's mX2..mX4). Stopped, it catches
    // him. Scrabania's path 7 on the beast: "keep running and jump the gap and jump again over the second gap".
    const NavGraph& nav = bot.Nav();
    const NavEdge& jumpEdge = nav.Edges()[path[at]];
    std::size_t last = at;
    // (or in a hurry: a run past a Scrab that jumps each gap after him, the Scrabs' nest's dash, down off the gap at
    // camera 3 and straight on up the hoist of its ledge)
    if (bot.GetBombCycle().Sleepers().empty() && !bot.GetBombCycle().Chasing() && !hurry)
    {
        return last;
    }
    std::vector<s32> takeoffs{jumpEdge.mX};
    for (const s32 x : {jumpEdge.mX2, jumpEdge.mX3})
    {
        if (x != 0)
        {
            takeoffs.push_back(x);
        }
    }
    for (std::size_t k = at + 1; k < path.size() && k < at + 80; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        const std::size_t more = e.mKind != EdgeKind::eRunJump ? 0 : 1 + (e.mX2 != 0 ? 1 : 0) + (e.mX3 != 0 ? 1 : 0);
        if (e.mLeft != jumpEdge.mLeft || (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRunJump) || takeoffs.size() + more > 4)
        {
            break;
        }
        // (and only so far as all of it at a run is clear of the mines: not into one that waits in a gap. Scrabania's path
        // 7: the one of 52 in the gap at 5607,1740, sent off by its lever before the beast is jumped over.)
        if (e.mKind == EdgeKind::eRunJump && !BombsClear(nav, bot.GetBombCycle(), path, k + 1, false, 0, 0, true))
        {
            break;
        }
        if (e.mKind == EdgeKind::eRunJump)
        {
            takeoffs.push_back(e.mX);
            for (const s32 x : {e.mX2, e.mX3})
            {
                if (x != 0)
                {
                    takeoffs.push_back(x);
                }
            }
            last = k;
        }
    }
    // (in a hurry only, nothing to chain: as it was)
    if (last == at && bot.GetBombCycle().Sleepers().empty() && !bot.GetBombCycle().Chasing())
    {
        return last;
    }
    jump.mX2 = takeoffs.size() > 1 ? takeoffs[1] : 0;
    jump.mX3 = takeoffs.size() > 2 ? takeoffs[2] : 0;
    jump.mX4 = takeoffs.size() > 3 ? takeoffs[3] : 0;
    // (and still at a run where the last comes down: what comes next is on from the run)
    jump.mRunOut = true;
    if (last != at)
    {
        bot.Log(std::string(bot.GetBombCycle().Sleepers().empty() && !bot.GetBombCycle().Chasing() ? "in a hurry, no mine about: " : "a flying mine the way sets going after him: ") + std::to_string(takeoffs.size()) + " running jumps in one, to " + std::to_string(nav.Nodes()[nav.Edges()[path[last]].mTo].mX));
    }
    return last;
}

bool GoToTask::RunOn(Bot& bot, const std::vector<s32>& path, std::size_t count, s32 screen, std::size_t& roll, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    // (a run that ends over a screen's edge goes on along the next screen's floor: it can't stop at the edge, and
    // run to a place behind it, it slides on past it and comes back into what is there)
    std::size_t to = count;
    const NavNode& end = nav.Nodes()[nav.Edges()[path[count - 1]].mTo];
    if (nav.CameraOf(end.mX, end.mY - 5) != screen)
    {
        while (to < path.size() && nav.Edges()[path[to]].mKind == EdgeKind::eWalk && nav.Edges()[path[to]].mLeft == nav.Edges()[path[0]].mLeft)
        {
            to++;
        }
    }
    // (and on into a running jump that way at the end of that floor, without a stop: stopped there, he turns back for
    // the run-up, in the mines' way. Scrabania's path 3, "jump over the gap on the next screen and keep on going")
    if (to < path.size() && nav.Edges()[path[to]].mKind == EdgeKind::eRunJump && nav.Edges()[path[to]].mLeft == nav.Edges()[path[0]].mLeft)
    {
        const NavEdge& jumpEdge = nav.Edges()[path[to]];
        bot.Log("the flying mines are out of the way for " + std::to_string(count) + " edges at a run: on into the jump at " + std::to_string(jumpEdge.mX));
        Prim jump = Prim::RunJump(jumpEdge.mX, jumpEdge.mLeft);
        jump.mX2 = jumpEdge.mX2;
        jump.mX3 = jumpEdge.mX3;
        // (with a mine the way sets going after him: on into the running jumps after it too)
        const std::size_t last = ChainJumps(bot, path, to, jump, mHurry);
        mLastEdge = path[last];
        mBombWait = 0;
        step = TaskStep::Do(jump);
        return true;
    }
    // (riding with a mine on the move after him, on into the hop there at the floor's end at a run: the beast's running jump,
    // as at a hop's own step)
    if (to < path.size() && nav.Edges()[path[to]].mKind == EdgeKind::eHop && nav.Edges()[path[to]].mLeft == nav.Edges()[path[0]].mLeft && bot.Abe().mRiding && bot.GetBombCycle().Chasing())
    {
        const NavEdge& hop = nav.Edges()[path[to]];
        const NavNode& from = nav.Nodes()[hop.mFrom];
        const s32 land = nav.NodeAt(from.mX + (hop.mLeft ? -200 : 200), from.mY, false, 20);
        if (land >= 0 && !nav.Nodes()[land].mHazard && std::abs(nav.Nodes()[land].mY - from.mY) <= 20)
        {
            bot.Log("the flying mines are out of the way for " + std::to_string(count) + " edges at a run: on into the hop at " + std::to_string(from.mX) + " as a running jump, a mine after him");
            Prim jump = Prim::RunJump(from.mX, hop.mLeft);
            jump.mRunOut = true;
            mLastEdge = path[to];
            mBombWait = 0;
            step = TaskStep::Do(jump);
            return true;
        }
    }
    bot.Log("the flying mines are out of the way for " + std::to_string(count) + " edges at a run: on, to " + std::to_string(nav.Nodes()[nav.Edges()[path[to - 1]].mTo].mX));
    roll = to;
    return false;
}

bool GoToTask::DescentTimable(const BombCycle& bombs)
{
    return bombs.Any() && bombs.AllKnown();
}

} // namespace BotAe
