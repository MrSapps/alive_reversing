#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "ScrabPen.hpp"
#include "../Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

ScrabPenTask::~ScrabPenTask() = default;

TaskStep ScrabPenTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const Entity* lever = world.Find(mLever);
    if (!lever || mFeature < 0 || mFeature >= static_cast<s32>(nav.Input().mFeatures.size()))
    {
        return TaskStep::Failed("no such lever or gate");
    }
    const NavFeature& gate = nav.Input().mFeatures[mFeature];
    const s32 gx = (gate.mX1 + gate.mX2) / 2;
    const s32 shutValue = gate.mStartClosed ? 0 : 1;
    const bool shut = world.Switch(gate.mSwitch) == shutValue;
    if (++mFrames > 9000)
    {
        return TaskStep::Failed("the Scrabs never were all on one side of the gate");
    }
    if (mUse)
    {
        TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mUse.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    // (on the lift ride that puts the drills back up, ResetDrills; done once back)
    if (mReset == 1 || mReset == 2)
    {
        TaskStep ride;
        if (ResetDrills(bot, gate, ride))
        {
            return ride;
        }
    }
    if (mReset == 3 && mParks > 0)
    {
        return TaskStep::Done();
    }
    // At the lever, to be quick with it
    const s32 at = Domain::UseNode(nav, *lever, nullptr);
    if (at < 0)
    {
        return TaskStep::Failed("no place to pull the lever from");
    }
    // AE, saving them: the Scrab taken over and walked to its side first where the lever is only got to over its floor,
    // or where it is on the wrong side as he stands at the lever (Park)
    bool muds = false;
    {
        const s32 cam = nav.CameraOf((gate.mX1 + gate.mX2) / 2, gate.mY2 - 5);
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            muds = muds || (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == gate.mHalf && std::abs(e.mY2 - gate.mY2) * (gate.mHalf ? 2 : 1) <= 30 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam);
        }
    }
    if (bot.IsAe() && bot.SavesMudokons() && !shut && muds)
    {
        TaskStep parked;
        if (Park(bot, lastFailed, gate, at, shutValue, parked))
        {
            return parked;
        }
    }
    if (!mGo && bot.AbeNode() != at && bot.Abe().Settled() && std::abs(bot.Abe().mX - nav.Nodes()[at].mX) > 2 * NavGraph::GridStep(nav.Nodes()[at].mHalf))
    {
        mGo = GoToNode(at);
    }
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
    }
    // The Scrabs of the two stretches the gate parts
    const s32 cell = NavGraph::GridStep(gate.mHalf);
    const s32 nl = nav.NodeAt(gate.mX1 - cell / 2, gate.mY2, gate.mHalf, 30);
    const s32 nr = nav.NodeAt(gate.mX2 + cell / 2, gate.mY2, gate.mHalf, 30);
    if (nl < 0 || nr < 0)
    {
        return TaskStep::Failed("no floor on both sides of the gate");
    }
    const s32 zl = Domain::ScrabZone(nav, nl);
    const s32 zr = Domain::ScrabZone(nav, nr);
    s32 count = 0;
    s32 left = 0;
    s32 right = 0;
    bool clearOfGate = true;
    bool onScreen = true;
    const s32 cam = nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5);
    for (const Domain::LooseScrab& scrab : Domain::LooseScrabs(world))
    {
        const s32 under = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        if (under < 0 || (Domain::ScrabZone(nav, under) != zl && Domain::ScrabZone(nav, under) != zr))
        {
            // (one in the air on its way down counts as there, and as not yet where it is wanted)
            if (scrab.mHalf == gate.mHalf && std::abs(scrab.mY - gate.mY2) <= 120 && under < 0 && std::abs(scrab.mX - gx) < 1200)
            {
                count++;
                clearOfGate = false;
            }
            continue;
        }
        count++;
        (scrab.mX < gx ? left : right)++;
        const ScrabAt* live = world.ScrabOf(scrab.mId);
        // Far enough from the gate not to be through it before it is shut: the pull takes some 20 frames, and
        // one that comes this way walks 2.3 pixels a frame or runs 7.6
        const bool away = live && live->mFacesLeft == (scrab.mX < gx);
        clearOfGate = clearOfGate && std::abs(scrab.mX - gx) >= (away ? 50 : 220);
        onScreen = onScreen && nav.CameraOf(scrab.mX, scrab.mY - 5) == cam;
    }
    const bool asWanted = mLeft ? right == 0 : left == 0;
    if (shut)
    {
        if (count == 0 || asWanted)
        {
            TaskStep reset;
            if (mParks > 0 && bot.IsAe() && bot.SavesMudokons() && ResetDrills(bot, gate, reset))
            {
                return reset;
            }
            return TaskStep::Done();
        }
        // One on each side: opened while both are on his screen they fight, and one is left
        if (left != 0 && right != 0 && !onScreen && ++mHold < 1500)
        {
            if (!mSaid)
            {
                mSaid = true;
                bot.Log("at the lever until the Scrabs on both sides of the gate are on this screen: they fight then");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        bot.Log("opening the gate at " + std::to_string(gx) + " with " + std::to_string(left) + " Scrabs left of it and " + std::to_string(right) + " right");
        mUse = std::make_unique<UseTask>(mLever, 1 - shutValue);
        return TaskStep::Do(Prim::Wait(1));
    }
    if (count != 0 && asWanted && clearOfGate)
    {
        bot.Log("shutting the gate at " + std::to_string(gx) + " on " + std::to_string(count) + " Scrabs " + (mLeft ? "left" : "right") + " of it");
        mUse = std::make_unique<UseTask>(mLever, shutValue);
        return TaskStep::Do(Prim::Wait(1));
    }
    if (count == 0)
    {
        return TaskStep::Done();
    }
    return TaskStep::Do(Prim::Wait(2));
}

bool ScrabPenTask::Park(Bot& bot, const std::string& lastFailed, const NavFeature& gate, s32 at, s32 shutValue, TaskStep& out)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const s32 gx = (gate.mX1 + gate.mX2) / 2;
    const s32 side = mLeft ? -1 : 1;
    const s32 cell = NavGraph::GridStep(gate.mHalf);
    const s32 scale = gate.mHalf ? 2 : 1;
    const ScrabAt* me = nullptr;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        me = scrab.mPossessed ? &scrab : me;
    }
    switch (mPark)
    {
        case 0:
        {
            const s32 cur = bot.AbeNode();
            if (cur < 0 || mParks >= 3 || !abe.Settled())
            {
                return false;
            }
            std::vector<s32> way;
            if (cur == at || nav.FindPath(cur, at, bot.EdgeCostFn(), way))
            {
                if (cur != at)
                {
                    return false;
                }
                // At the lever: only with one of them on the wrong side of the gate, on its screen
                bool wrong = false;
                const s32 cam = nav.CameraOf(gx, gate.mY2 - 5);
                for (const Domain::LooseScrab& scrab : Domain::LooseScrabs(world))
                {
                    wrong = wrong || (scrab.mHalf == gate.mHalf && std::abs(scrab.mY - gate.mY2) * scale <= 30 && (scrab.mX - gx) * side < cell && nav.CameraOf(scrab.mX, scrab.mY - 5) == cam);
                }
                if (!wrong)
                {
                    return false;
                }
                bot.Log("at the lever with the Scrab on the wrong side of the gate at " + std::to_string(gx) + ": taken over and walked to the other side, and the gate shut as it is let go");
                mPullAtOnce = true;
                mParkFar = false;
                mParks++;
                mParkFrames = 0;
                mPark = 2;
                out = TaskStep::Do(Prim::Wait(10, Btn::eChant));
                return true;
            }
            if (!nav.FindPath(cur, at, bot.EdgeCostFn(true), way))
            {
                return false;
            }
            mParkFrom = -1;
            for (s32 e : way)
            {
                const NavNode& f = nav.Nodes()[nav.Edges()[e].mFrom];
                const NavNode& t = nav.Nodes()[nav.Edges()[e].mTo];
                if (Domain::ScrabReaches(nav, world, t.mX, t.mY, t.mHalf) && !Domain::ScrabReaches(nav, world, f.mX, f.mY, f.mHalf))
                {
                    mParkFrom = nav.Edges()[e].mFrom;
                    mParkLeft = nav.Edges()[e].mLeft;
                    break;
                }
            }
            if (mParkFrom < 0)
            {
                return false;
            }
            // (a run jump onto that floor from the same ledge, landing nearest the lever, where there is one: the hop
            // down from the ledge's end went nowhere, and the walk from where it came down was too slow, caught 36
            // from the lever. Stood at its take-off before the chant, facing the way, he is off at once.)
            mParkJump = -1;
            for (std::size_t e = 0; e < nav.Edges().size(); e++)
            {
                const NavEdge& j = nav.Edges()[e];
                const NavNode& jf = nav.Nodes()[j.mFrom];
                const NavNode& jt = nav.Nodes()[j.mTo];
                if (j.mKind == EdgeKind::eRunJump && jf.mLine == nav.Nodes()[mParkFrom].mLine && jt.mLine != jf.mLine && Domain::ScrabReaches(nav, world, jt.mX, jt.mY, jt.mHalf) &&
                    std::abs(jt.mY - nav.Nodes()[at].mY) <= 120 &&
                    (mParkJump < 0 || std::abs(jt.mX - nav.Nodes()[at].mX) < std::abs(nav.Nodes()[nav.Edges()[mParkJump].mTo].mX - nav.Nodes()[at].mX)))
                {
                    mParkJump = static_cast<s32>(e);
                }
            }
            // (AE, saving them: a hop down from the ledge's end onto that floor, on the lever's side of the gate, where there
            // is one: off at once from where he chanted, down some 10 frames sooner than by the run up and run jump. Down by
            // the run jump the Scrab's howl was over some 15 frames before his chant could hold it again, and unless it
            // roared it walked his way, saw him and ran: stopped by the chant at 115 off, it slid into him (Scrab::
            // Motion_4_RunToStand's KillTarget). The Mudanchee vault's path 2, Secret 15, from the hub: s15f/dd, 2 of 3 tries.)
            mParkHop = false;
            mParkHopWait = false;
            mParkFar = false;
            mParkAwayFrames = 0;
            if (mParkJump >= 0 && nav.Input().mIsAe && bot.SavesMudokons())
            {
                const NavNode& rf = nav.Nodes()[nav.Edges()[mParkJump].mFrom];
                for (std::size_t e = 0; e < nav.Edges().size(); e++)
                {
                    const NavEdge& h = nav.Edges()[e];
                    const NavNode& hf = nav.Nodes()[h.mFrom];
                    const NavNode& ht = nav.Nodes()[h.mTo];
                    if (h.mKind == EdgeKind::eHop && h.mLeft == nav.Edges()[mParkJump].mLeft && hf.mLine == rf.mLine && ht.mLine != hf.mLine && ht.mY > hf.mY + 30 &&
                        Domain::ScrabReaches(nav, world, ht.mX, ht.mY, ht.mHalf) && std::abs(ht.mY - nav.Nodes()[at].mY) <= 120 && (ht.mX - gx) * side < 0 &&
                        (!mParkHop || std::abs(ht.mX - nav.Nodes()[at].mX) < std::abs(nav.Nodes()[nav.Edges()[mParkJump].mTo].mX - nav.Nodes()[at].mX)))
                    {
                        mParkJump = static_cast<s32>(e);
                        mParkHop = true;
                        mParkLandX = ht.mX;
                    }
                }
                // (AE, saving them, by the hop: the Scrab is walked the other way, to the lever's end of its floor, and let
                // go there. Let go at the far end, past the gate, it shook off his hold, turned from the wall, paused (20) and
                // walked back his way while his own chant played out (no kEventAbeOhm while unpossessing); unless it roared
                // at random (30 in 256) it saw him as he landed (Scrab::CanSeeAbe: no facing, only 45 above it), stood and
                // ran, and slid into him before his chant held it: the Mudanchee vault's path 2, Secret 15, the run from the
                // Mines, nec/pen/fd. Let go at the lever's end it turns there and walks back the other way, and he hops as it
                // walks off from where he comes down: seen as he lands, it stops and turns round first (Brain_1's Idle_1),
                // his chant holds it before it runs. From the lever it is taken over again and walked behind the gate.)
                mParkFar = mParkHop;
            }
            if (mParkJump >= 0)
            {
                mParkFrom = nav.Edges()[mParkJump].mFrom;
                mParkLeft = nav.Edges()[mParkJump].mLeft;
                // (taken off from the end of the ledge, the latest it can be: from 337 he came down at 187 and walked to the
                // lever's ledge under the Scrab; from the end, 258, at 137, x/w7/c4)
                const NavNode& jf = nav.Nodes()[mParkFrom];
                mParkTakeoff = jf.mX;
                for (const NavNode& n : nav.Nodes())
                {
                    if (n.mLine == jf.mLine && (mParkLeft ? n.mX < mParkTakeoff : n.mX > mParkTakeoff))
                    {
                        mParkTakeoff = n.mX;
                    }
                }
            }
            bot.Log("the lever is only had over the Scrab's floor: from " + std::to_string(nav.Nodes()[mParkFrom].mX) + "," + std::to_string(nav.Nodes()[mParkFrom].mY) +
                    " it is taken over and walked to the far side of the gate at " + std::to_string(gx) + ", let go, and the lever made for at a run");
            mPullAtOnce = false;
            mParkJumped = false;
            mParks++;
            mParkFrames = 0;
            mPark = 1;
            mParkGo = GoToNode(mParkFrom);
            [[fallthrough]];
        }
        case 1:
        {
            TaskStep step;
            if (!RunGo(mParkGo, bot, lastFailed, step))
            {
                out = step;
                return true;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                out = step;
                return true;
            }
            if (bot.AbeNode() != mParkFrom)
            {
                mParkGo = GoToNode(mParkFrom);
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (abe.mFacingLeft != mParkLeft)
            {
                out = TaskStep::Do(Prim::Face(mParkLeft));
                return true;
            }
            mPark = 2;
            [[fallthrough]];
        }
        case 2:
            if (!me)
            {
                // (2 frames at a time: the drills over the Mudokons leave no frames to spare, x/w7b/b6)
                if (++mParkFrames > 300)
                {
                    out = TaskStep::Failed("the Scrab was not taken over");
                    return true;
                }
                out = TaskStep::Do(Prim::Wait(2, Btn::eChant));
                return true;
            }
            bot.Log("in the Scrab at " + std::to_string(me->mX) + (mParkFar ? ": to the lever's end of its floor" : ": to the far end of its side of the gate"));
            mPark = 3;
            mParkFrames = 0;
            mParkStill = 0;
            mParkLastX = me->mX;
            mFreezeFrames = 0;
            mFreezePrev = me->mX;
            [[fallthrough]];
        case 3:
            if (!me)
            {
                out = TaskStep::Failed("lost the Scrab");
                return true;
            }
            if ((me->mX - mParkLastX) * (mParkFar ? -side : side) > 0)
            {
                mParkStill = 0;
                mParkLastX = me->mX;
            }
            else
            {
                mParkStill++;
            }
            if (mParkFar)
            {
                // (at a run until it is stopped, against the wall or a shut door, knocked back off it, and let go there
                // stood facing it. Walked there, 212 to 112 took 92 frames, and with the drills over the Mudokons (see
                // ResetDrills) a Mudokon was cut down as he made for the lift after the gate was shut, nec/pen/v1d1.)
                mFreezeFrames = mFreezeFrames || me->mMotion == kScrabKnockback || (mParkStill >= 2 && me->mMotion == 0 && me->mX != mFreezePrev) ? 1 : 0;
                // (and not before it has moved: taken over, it stands some frames before the run starts, nec/pen/v2d1)
                if ((mParkStill < 3 || me->mMotion != 0 || (me->mX == mFreezePrev && mParkFrames < 60)) && ++mParkFrames < 300)
                {
                    out = TaskStep::Do(Prim::Wait(1, mFreezeFrames ? 0u : static_cast<u32>(side < 0 ? Btn::eRight : Btn::eLeft) | static_cast<u32>(Btn::eRun)));
                    return true;
                }
                bot.Log("the Scrab left at " + std::to_string(me->mX) + ", the lever's end of its floor");
                mPark = 4;
                mParkFrames = 0;
                return Park(bot, lastFailed, gate, at, shutValue, out);
            }
            // (stopped means stood still against the wall, not slowing from the run to a walk: let go at 321, short of
            // the wall, it was back on him as he landed, x/w7b/b4)
            // (two cells past the gate where it can be: let go at 312, one cell past, it would be in the gate before the
            // lever has shut it, x/w7b/x/b11, where it came back from 337 to 316)
            if (((mParkStill < 3 || (me->mMotion != 0 && mParkStill < 30)) || (me->mX - gx) * side < cell || ((me->mX - gx) * side < 2 * cell && mParkStill < 30)) && ++mParkFrames < 300)
            {
                // (at a run until it is at the gate, walked the rest: the Mudokons' drills come down some 925 frames
                // after the screen is come to, and walked both ways the gate was shut at 832, x/w7b/b3. Run into the
                // wall it is knocked back to 312, too near the gate to be let go: x/w7b/x/r4, r5)
                // (a run is let go of altogether once past the cell short of the gate: it stops at its next stride's end,
                // snapped to the grid, and slides a cell on (Scrab::Motion_4_RunToStand, 25 pixels). Its strides ended at
                // 262 and 312 in the run: stopped at 312, it stood at 337 against the wall. Run to the gate and walked on,
                // it was in the walk at 312 and knocked back off the wall, stood at 337 again 32 frames after 312, x/w7c/c1,
                // where the drills left no such frames. With the other stride, stopped at 287, it slides to 312 and walks
                // the last cell.)
                const u32 way = static_cast<u32>(side < 0 ? Btn::eLeft : Btn::eRight);
                if ((me->mMotion == kScrabRun && (me->mX - gx) * side > -cell) || me->mMotion == kScrabRunToStand)
                {
                    out = TaskStep::Do(Prim::Wait(1));
                    return true;
                }
                out = TaskStep::Do(Prim::Wait(me->mMotion == kScrabRun ? 1 : 2, (me->mX - gx) * side <= -cell ? way | static_cast<u32>(Btn::eRun) : way));
                return true;
            }
            bot.Log("the Scrab left at " + std::to_string(me->mX) + ", " + std::to_string((me->mX - gx) * side) + " past the gate");
            mPark = 4;
            mParkFrames = 0;
            [[fallthrough]];
        case 4:
            if (me)
            {
                // (a frame or two at a time: off the moment it is let go, while it howls at the wall; x/w7/h*)
                if (++mParkFrames > 150)
                {
                    out = TaskStep::Failed("could not let the Scrab go");
                    return true;
                }
                out = TaskStep::Do(Prim::Wait(2, Btn::eChant));
                mParkStill = 0;
                mFreezeFrames = 0;
                mFreezePrev = -1;
                return true;
            }
            // (and a few frames more: let go, it howls at his chant for some 35 frames before it walks, x/w7/c4: then
            // off, already facing the way)
            // (AE, saving them, by the hop: off the moment it is let go, while it shakes off his hold facing the wall and
            // turns from it: down by the hop he stands as it is round, chanting before it sees him. Waited for its
            // howl at the chant first, it was over as he landed, and it ran at him: s15f/dumps3.)
            if (!mPullAtOnce && mParkHop)
            {
                mParkHopWait = true;
            }
            if (!mPullAtOnce && mParkStill < 3 && !mParkHopWait)
            {
                mParkStill++;
                out = TaskStep::Do(Prim::Wait(2, Btn::eChant));
                return true;
            }
            // (and on until it begins a howl, off as it does: let go and turned from the wall at once, it was on its way
            // as he landed and on him before his chant held it, x/w7b/x/b5; howling as he went, it was held at the gate's
            // side, x/w7b/x/r1)
            if (!mPullAtOnce && !mParkJumped && mParkJump >= 0 && !mParkHopWait)
            {
                const ScrabAt* loose = nullptr;
                for (const ScrabAt& scrab : world.mScrabs)
                {
                    if (!scrab.mPossessed && scrab.mHalf == gate.mHalf && std::abs(scrab.mY - gate.mY2) * scale <= 30 && (!loose || std::abs(scrab.mX - gx) < std::abs(loose->mX - gx)))
                    {
                        loose = &scrab;
                    }
                }
                const bool fresh = loose && loose->mMotion == kScrabHowl && mFreezePrev >= 0 && mFreezePrev != kScrabHowl;
                mFreezePrev = loose ? loose->mMotion : -1;
                if (loose && !fresh && ++mFreezeFrames < 90)
                {
                    out = TaskStep::Do(Prim::Wait(1, Btn::eChant));
                    return true;
                }
                if (loose)
                {
                    bot.Log("the Scrab at " + std::to_string(loose->mX) + " howls at the chant, " + std::to_string(mFreezeFrames) + " frames: off at a run");
                }
            }
            if (mPullAtOnce)
            {
                mPark = 8;
                bot.Log("shutting the gate at " + std::to_string(gx) + " as the Scrab is let go");
                mUse = std::make_unique<UseTask>(mLever, shutValue);
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            mPark = 7;
            if (mParkJump >= 0 && !mParkJumped)
            {
                // (off by the run jump first, then on to the lever)
                // (the hop pressed as the chant ends is lost: pressed once he stands)
                if (mParkHop && (abe.mMotion == kAbeChant || abe.mMove != Move::eIdle) && ++mParkFrames < 400)
                {
                    mParkHopWait = true;
                    mPark = 4;
                    out = TaskStep::Do(Prim::Wait(1));
                    return true;
                }
                // (let go at the lever's end: the hop as it walks off from where he comes down, 1 to 4 cells past it, so
                // that it is still on its way off, short of its floor's far end, as he lands some 20 frames on)
                if (mParkHop && mParkFar)
                {
                    const ScrabAt* loose = nullptr;
                    for (const ScrabAt& scrab : world.mScrabs)
                    {
                        if (!scrab.mPossessed && scrab.mHalf == gate.mHalf && std::abs(scrab.mY - gate.mY2) * scale <= 30 &&
                            (!loose || std::abs(scrab.mX - mParkLandX) < std::abs(loose->mX - mParkLandX)))
                        {
                            loose = &scrab;
                        }
                    }
                    const s32 off = loose ? (loose->mX - mParkLandX) * side : 0;
                    const bool away = loose && loose->mFacesLeft == (side < 0) && loose->mMotion == kScrabWalk && off >= cell && off <= 4 * cell;
                    if (loose && !away && ++mParkAwayFrames < 900)
                    {
                        mParkHopWait = true;
                        mPark = 4;
                        out = TaskStep::Do(Prim::Wait(1));
                        return true;
                    }
                    bot.Log(loose ? "the Scrab at " + std::to_string(loose->mX) + " walks off from where he comes down, " + std::to_string(mParkAwayFrames) + " frames: down by the hop"
                                  : std::string("no Scrab on its floor: down by the hop"));
                }
                mParkJumped = true;
                mPark = 4;
                out = TaskStep::Do(mParkHop ? Prim::Press(Btn::eHop) : Prim::RunJump(mParkTakeoff, mParkLeft));
                return true;
            }
            if (mParkJumped && mClimbFoot < 0 && ClimbFoot(bot, at))
            {
                // (down on its floor: not raced to the lever, the Scrab is held by his chant, x/w7b/x/w*)
                mPark = 9;
                mFreezeFrames = 0;
                mFreezePrev = -1;
                return Park(bot, lastFailed, gate, at, shutValue, out);
            }
            mParkGo = std::make_unique<GoToTask>("GoTo node", [at](s32 n)
                                                 { return n == at; });
            mParkGo->SetPastScrabs(true);
            mParkGo->SetChased(true);
            [[fallthrough]];
        case 7:
        {
            TaskStep step;
            if (!RunGo(mParkGo, bot, lastFailed, step))
            {
                out = step;
                return true;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                out = step;
                return true;
            }
            // (at the lever: on as ever, a second time from there if it has come round)
            mPark = 0;
            return false;
        }
        // Down on the Scrab's floor after the run jump, short of the hoist up to the lever's ledge: no race to it (lost
        // by a few frames in every try, x/w7/c4, k*). Abe's chant (kEventAbeOhm) stops a Scrab, patrolling or after him:
        // it howls (Scrab::Brain_0_Patrol, Brain_1_ChasingEnemy's Panic) and stands until the howl has played out, some
        // 30 frames, even when the chant has stopped. So: chant as he lands until it howls, walk to the hoist's foot while
        // it does, chant again until it begins a fresh howl, and hoist up as that plays out. Up there it can't see him
        // (CanSeeAbe: 45 above it), and from the lever it is taken over and walked behind the gate (case 0, at once).
        // Measured (x/w7b/x/w*.txt, from the foot): let go of the chant as it begins the fresh howl, up and alive when his
        // chant ended 7 to 12 frames into it, caught at 23 and when it ended during the first howl's end.
        case 9:
        case 11:
        {
            const ScrabAt* loose = FloorScrab(bot);
            if (!loose)
            {
                bot.Log("no Scrab on this floor: on to the lever");
                mPark = 7;
                mParkGo = std::make_unique<GoToTask>("GoTo node", [at](s32 n)
                                                     { return n == at; });
                mParkGo->SetPastScrabs(true);
                mParkGo->SetChased(true);
                return Park(bot, lastFailed, gate, at, shutValue, out);
            }
            if (abe.mMove == Move::eAir || abe.mMove == Move::eDead)
            {
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            // (a howl begun while he chants: not one it was in already, which may be nearly over)
            const bool chanting = abe.mMotion == kAbeChant;
            const bool fresh = chanting && loose->mMotion == kScrabHowl && mFreezePrev >= 0 && mFreezePrev != kScrabHowl;
            mFreezePrev = loose->mMotion;
            if (fresh || (mFreezeFrames > 70 && loose->mMotion == kScrabHowl))
            {
                bot.Log(std::string(mPark == 9 ? "landed: " : "at the hoist: ") + "the Scrab at " + std::to_string(loose->mX) + " howls at the chant, " + std::to_string(mFreezeFrames) + " frames: " + (mPark == 9 ? "to the hoist's foot" : "up"));
                mPark = mPark == 9 ? 10 : 12;
                mFreezeFrames = 0;
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (++mFreezeFrames > 120)
            {
                out = TaskStep::Failed("the Scrab did not howl at the chant");
                return true;
            }
            // (no chant until he stands: the press is lost on a landing)
            if (!chanting)
            {
                mFreezeFrames = std::min(mFreezeFrames, 1);
            }
            out = TaskStep::Do(Prim::Wait(1, Btn::eChant));
            return true;
        }
        case 10:
        {
            const NavNode& foot = nav.Nodes()[mClimbFoot];
            if (!abe.Settled() || abe.mMotion == kAbeChant)
            {
                if (++mFreezeFrames > 60)
                {
                    out = TaskStep::Failed("did not stand after the chant");
                    return true;
                }
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (std::abs(abe.mX - foot.mX) > 2)
            {
                out = TaskStep::Do(Prim::MoveTo(foot.mX));
                return true;
            }
            if (abe.mFacingLeft != mClimbLeft)
            {
                out = TaskStep::Do(Prim::Face(mClimbLeft));
                return true;
            }
            mPark = 11;
            mFreezeFrames = 0;
            mFreezePrev = -1;
            return Park(bot, lastFailed, gate, at, shutValue, out);
        }
        case 12:
        {
            // Up held until he stands on the ledge: let go hung, he would hang where it sees him (CanSeeAbe)
            const NavNode& to = nav.Nodes()[at];
            if (abe.mMove == Move::eIdle && std::abs(abe.mY - to.mY) <= 5)
            {
                // (and chanting at once: the howl played out, it runs for under the ledge and attacks the Mudokons'
                // door, a Mudokon killed in b1 while he stood there. His chant holds it, takes it over, and it is walked
                // behind the gate and let go with the lever pulled at once, x/w7b/x/r2.)
                bot.Log("up at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", out of the Scrab's sight: chanting to take it over again from the lever");
                mPullAtOnce = true;
                mParkFar = false;
                mParkFrames = 0;
                mPark = 2;
                out = TaskStep::Do(Prim::Wait(2, Btn::eChant));
                return true;
            }
            if (abe.mMove == Move::eDead || ++mFreezeFrames > 120)
            {
                out = TaskStep::Failed("did not get up to the lever's ledge");
                return true;
            }
            // (up let go of once he is at the ledge's height: held through the ledge ascend, he hoisted again at its top, a
            // jump up and down of 20 frames with the Scrab on its way, x/w7b/x/b7)
            out = TaskStep::Do(Prim::Wait(1, abe.mMotion == kAbeChant || abe.mY <= to.mY + 5 ? 0u : static_cast<u32>(Btn::eUp)));
            return true;
        }
    }
    return false;
}

// AE, saving them, the Scrab shut in by Park: the drills over the Mudokons of the gate's screen come down once, from
// when the screen is come to (the Mudanchee vault's path 2, camera 6: not_interactable, always on, 0.2 a frame, at the
// Mudokons some 885 frames after he got there by the portal; the gate was shut at 763 and a Mudokon cut down at 888,
// x/w7b/b9). A drill is made again at the top of its stroke when its screen is come back to (Drill::VScreenChanged,
// measured x/w7b/x/d2: down by the lift to 1240 and back, the drill was at 780 again). So with too few frames left, away
// by a lift whose other stop is on another screen, and back.
bool ScrabPenTask::ResetDrills(Bot& bot, const NavFeature& gate, TaskStep& out)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    // (some 300 frames to let the Mudokons out from under them: the lever, down to it, and the call)
    static constexpr s32 kNeed = 300;
    if (mReset == 0)
    {
        mReset = 3;
        const s32 cam = nav.CameraOf((gate.mX1 + gate.mX2) / 2, gate.mY2 - 5);
        bool close = false;
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || mud.mGone || mud.mHalf != gate.mHalf)
            {
                continue;
            }
            const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
            const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
            if (nav.CameraOf(x, y - 5) != cam)
            {
                continue;
            }
            for (const SweepAt& sweep : world.mSweeps)
            {
                close = close || (sweep.mHalf == mud.mHalf && sweep.Hits(0, kNeed, x - 10, y - 50, x + 10, y));
            }
        }
        const s32 cur = bot.AbeNode();
        if (!close || cur < 0)
        {
            return false;
        }
        // (the nearest lift on the screen that goes off it)
        s32 best = -1;
        s32 bestCost = 0;
        for (std::size_t e = 0; e < nav.Edges().size(); e++)
        {
            const NavEdge& lift = nav.Edges()[e];
            const NavNode& f = nav.Nodes()[lift.mFrom];
            const NavNode& t = nav.Nodes()[lift.mTo];
            std::vector<s32> way;
            s32 cost = 0;
            if (lift.mKind != EdgeKind::eLift || nav.CameraOf(f.mX, f.mY - 5) != cam || nav.CameraOf(t.mX, t.mY - 5) == cam ||
                !nav.FindPath(cur, lift.mFrom, bot.EdgeCostFn(), way, &cost))
            {
                continue;
            }
            if (best < 0 || cost < bestCost)
            {
                best = static_cast<s32>(e);
                bestCost = cost;
            }
        }
        if (best < 0)
        {
            bot.Log("the drills over the Mudokons are close to them, and no lift off this screen to put them back up with");
            return false;
        }
        mResetFrom = nav.Edges()[best].mFrom;
        mResetTo = nav.Edges()[best].mTo;
        bot.Log("the drills over the Mudokons are on them within " + std::to_string(kNeed) + " frames: off the screen by the lift at " +
                std::to_string(nav.Nodes()[mResetFrom].mX) + "," + std::to_string(nav.Nodes()[mResetFrom].mY) + " to " + std::to_string(nav.Nodes()[mResetTo].mY) +
                " and back, which puts them back up");
        mReset = 1;
        const s32 to = mResetTo;
        mResetGo = std::make_unique<GoToTask>("GoTo node", [to](s32 n)
                                              { return n == to; });
        // (over the Scrab's floor: it is shut in behind the gate)
        mResetGo->SetPastScrabs(true);
    }
    if (mReset == 3)
    {
        return false;
    }
    TaskStep step;
    if (!RunGo(mResetGo, bot, "", step))
    {
        out = step;
        return true;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        mReset = 3;
        out = step;
        return true;
    }
    if (mReset == 1)
    {
        if (bot.AbeNode() != mResetTo)
        {
            const s32 to = mResetTo;
            mResetGo = std::make_unique<GoToTask>("GoTo node", [to](s32 n)
                                                  { return n == to; });
            mResetGo->SetPastScrabs(true);
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mReset = 2;
        const s32 back = mResetFrom;
        mResetGo = std::make_unique<GoToTask>("GoTo node", [back](s32 n)
                                              { return n == back; });
        mResetGo->SetPastScrabs(true);
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (bot.AbeNode() != mResetFrom)
    {
        const s32 back = mResetFrom;
        mResetGo = std::make_unique<GoToTask>("GoTo node", [back](s32 n)
                                              { return n == back; });
        mResetGo->SetPastScrabs(true);
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    bot.Log("back up by the lift: the drills over the Mudokons are at the top again");
    mReset = 3;
    return false;
}

// The way up from the Scrab's floor to the lever's ledge: the first hoist up on the way from where he is to the lever
// that leaves the floors the Scrab gets to
bool ScrabPenTask::ClimbFoot(Bot& bot, s32 at)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cur = bot.AbeNode();
    std::vector<s32> way;
    if (cur < 0 || !nav.FindPath(cur, at, bot.EdgeCostFn(true), way))
    {
        return false;
    }
    for (s32 e : way)
    {
        const NavEdge& edge = nav.Edges()[e];
        const NavNode& f = nav.Nodes()[edge.mFrom];
        const NavNode& t = nav.Nodes()[edge.mTo];
        if (edge.mKind == EdgeKind::eHoistUp && Domain::ScrabReaches(nav, world, f.mX, f.mY, f.mHalf) && !Domain::ScrabReaches(nav, world, t.mX, t.mY, t.mHalf))
        {
            mClimbFoot = edge.mFrom;
            mClimbLeft = edge.mLeft;
            bot.Log("down on the Scrab's floor: held by the chant, and up by the hoist at " + std::to_string(f.mX) + "," + std::to_string(f.mY));
            return true;
        }
        if (!Domain::ScrabReaches(nav, world, f.mX, f.mY, f.mHalf))
        {
            break;
        }
    }
    return false;
}

// The Scrab loose on the floor Abe stands on (not one he is in), nearest him
const ScrabAt* ScrabPenTask::FloorScrab(Bot& bot)
{
    const AbeState& abe = bot.Abe();
    const ScrabAt* best = nullptr;
    for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
    {
        if (!scrab.mPossessed && scrab.mHalf == abe.mHalfScale && std::abs(scrab.mY - abe.mY) <= 30 && (!best || std::abs(scrab.mX - abe.mX) < std::abs(best->mX - abe.mX)))
        {
            best = &scrab;
        }
    }
    return best;
}

} // namespace BotAe
