#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "ScrabLure.hpp"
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

ScrabLureTask::~ScrabLureTask() = default;

TaskStep ScrabLureTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const NavNode& top = nav.Nodes()[mTop];
    s32 foot = -1;
    bool faceLeft = false;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mKind == EdgeKind::eHoistUp && e.mTo == mTop)
        {
            foot = e.mFrom;
            faceLeft = e.mLeft;
        }
    }
    if (foot < 0)
    {
        return TaskStep::Failed("no hoist up to the ledge");
    }
    if (++mFrames > 6000)
    {
        return TaskStep::Failed("the Scrabs would not be lured");
    }
    // The ones still up there: how near the nearest is, and whether one is coming at a run
    const s32 zone = Domain::ScrabZone(nav, mTop);
    s32 upThere = 0;
    s32 nearest = 100000;
    bool coming = false;
    // (AO: those that wait before they strike too, as Domain lures them: the Scrabanian Temple's path 7)
    std::vector<Domain::LooseScrab> loose = Domain::LooseScrabs(world);
    for (const Domain::LooseScrab& waits : bot.IsAe() ? std::vector<Domain::LooseScrab>() : Domain::LooseScrabs(world, true))
    {
        loose.push_back(waits);
    }
    for (const Domain::LooseScrab& scrab : loose)
    {
        const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        if (at < 0 || Domain::ScrabZone(nav, at) != zone)
        {
            continue;
        }
        upThere++;
        nearest = std::min(nearest, std::abs(scrab.mX - top.mX));
        const ScrabAt* live = world.ScrabOf(scrab.mId);
        // (Scrab.hpp: 2 runs, 10 from a stand into a run, 16 from a walk into one; AO's are 100 + Motion_3_Run and
        // Motion_11_StandToRun)
        const bool runs = live && (bot.IsAe() ? (live->mMotion == 2 || live->mMotion == 10 || live->mMotion == 16) : (live->mMotion == 103 || live->mMotion == 111));
        coming = coming || (runs && live->mFacesLeft == (top.mX < live->mX));
    }
    // Web Paramites (Domain::ParamiteWebHoist): the ones still to come down over the ledge, or down and on it or over
    // it on their way (they come down the web onto it and run off it past him and down)
    if (mParamites)
    {
        upThere = 0;
        const s32 topCam = nav.CameraOf(top.mX, top.mY - 5);
        // (only those of the top's own floor, or up a web over it: one coming down onto another floor is no matter, and
        // waited for, it walked on ahead of him. The escape's cam 2: the second of sw3 comes down 60 frames after the
        // first, on the ledge of 2488..2663; hung 900 frames for it, he met it again at the trap door of cam 3.)
        const auto overTop = [&](s32 x, s32 y)
        {
            const s32 under = nav.NodeAt(x, y, top.mHalf, 12);
            return under >= 0 && nav.Nodes()[under].mLine == top.mLine;
        };
        for (const Entity& p : world.mEntities)
        {
            upThere += p.mKind == EntityKind::eParamite && !p.mGone && p.mInputs[0] != 0 && p.mInputs[1] > 1 && world.Switch(p.mInputs[1]) == 0 && p.mHalf == top.mHalf &&
                               std::abs(p.CentreX() - top.mX) <= 250 && p.mY2 <= top.mY && nav.CameraOf(p.CentreX(), p.mY2 - 5) == topCam && overTop(p.CentreX(), top.mY)
                           ? 1
                           : 0;
        }
        for (const ParamiteAt& p : world.mParamites)
        {
            upThere += !p.mPossessed && p.mHalf == top.mHalf && std::abs(p.mX - top.mX) <= 300 && p.mY <= top.mY + 10 && p.mY >= top.mY - 300 && nav.CameraOf(p.mX, p.mY - 5) == topCam &&
                               overTop(p.mX, p.Hidden() ? top.mY : p.mY)
                           ? 1
                           : 0;
        }
    }
    // (none to wait for where waiting lets one down onto the way on: up at once, Domain::ParamiteWebElsewhere)
    const bool upAtOnce = mParamites && Domain::ParamiteWebElsewhere(nav, world, mTop);
    if (upAtOnce)
    {
        upThere = 0;
    }
    const bool hanging = abe.mMove == Move::eHang;
    const bool onTop = abe.mMove == Move::eIdle && std::abs(abe.mY - top.mY) <= 5 && std::abs(abe.mX - top.mX) <= 8;
    switch (mPhase)
    {
        case 0:
        {
            if (upThere == 0)
            {
                if (upAtOnce && !mGo)
                {
                    bot.Log("web Paramites over the ledge at " + std::to_string(top.mX) + "," + std::to_string(top.mY) + " and over the way on: up at once and on, no hang");
                }
                return TaskStep::Done();
            }
            if (mParamites && !mGo)
            {
                bot.Log("web Paramites over the ledge at " + std::to_string(top.mX) + "," + std::to_string(top.mY) + ": up to hang from it until they have run off past him");
            }
            // AO: where the foot of the hoist is where it comes down, a ledge level with its own on the same screen that
            // it can't get onto from either: it sees him there, runs at him, off the end of its ledge and down, and he
            // waits there for that. The Scrabanian Temple's path 7: its ledge has a wall at the right and comes down at
            // the left, over the hoist, where it had him; from the ledge at 696 across the gap it is lured down safe.
            // Paramites: up to hang by the running jump that catches the hoist, where there is one: no stop under it
            if (mParamites && mJump == -2)
            {
                mJump = -1;
                const NavGraph::EdgeCost cost = bot.EdgeCostFn();
                // (of those, the one off a cell or two short of the hoist: measured, the Paramonian Temple's escape, cam 9,
                // off 515 and 540 he hung from the ledge of 440 (its hoist 430..454), off 565 he came down short of it)
                s32 bestNear = 0;
                for (std::size_t i = 0; i < nav.Edges().size(); i++)
                {
                    const NavEdge& e = nav.Edges()[i];
                    if (e.mKind == EdgeKind::eRunJump && e.mTo == mTop && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist && cost(e) >= 0)
                    {
                        const NavFeature& hoist = nav.Input().mFeatures[e.mFeature];
                        const s32 near = e.mLeft ? e.mX - hoist.mX2 : hoist.mX1 - e.mX;
                        if (mJump < 0 || std::abs(near - 55) < std::abs(bestNear - 55))
                        {
                            mJump = static_cast<s32>(i);
                            bestNear = near;
                        }
                    }
                }
            }
            // (from another floor: a chased GoTo to the top itself, which runs on into the jump that catches the hoist
            // with no stop on the way (GoToTask's chase); taken off it as soon as he hangs. Stopped at the cell the jump
            // sets off from, at 3512 on cam 6 and 615 on cam 9 (the screen's edge), the Paramites below had him.)
            if (mParamites && mJump >= 0 && hanging)
            {
                mGo.reset();
                mPhase = 2;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (mParamites && mJump >= 0 && (mUpGo || (bot.AbeNode() >= 0 && nav.Nodes()[bot.AbeNode()].mLine != nav.Nodes()[nav.Edges()[mJump].mFrom].mLine)))
            {
                if (!mUpGo)
                {
                    mUpGo = true;
                    const s32 topNode = mTop;
                    mGo = std::make_unique<GoToTask>("GoTo the ledge", [topNode](s32 n)
                                                     { return n == topNode; });
                    mGo->SetChased(true);
                    // (and on through the jumps one after another: over cam 6's gap and straight into the one up to the ledge)
                    mGo->SetHurry(true);
                    bot.Log("at a run to the ledge at " + std::to_string(top.mX) + "," + std::to_string(top.mY) + ", into the hang with no stop");
                }
                TaskStep step;
                if (!RunGo(mGo, bot, lastFailed, step))
                {
                    return step;
                }
                if (step.mKind == TaskStep::Kind::eFailed)
                {
                    return step;
                }
                // (up on it without hanging: then on with what is up there)
                return TaskStep::Done();
            }
            if (mParamites && mJump >= 0)
            {
                const NavEdge& jump = nav.Edges()[mJump];
                // (on the floor it is run along, two cells and more back from where it sets off: off at a run from here, no
                // stop. Stopped on the way in at 615 on the Paramonian Temple's escape's cam 9, the Paramites below had him.)
                const s32 cur = bot.AbeNode();
                const NavNode& from = nav.Nodes()[jump.mFrom];
                const bool behind = cur >= 0 && nav.Nodes()[cur].mLine == from.mLine && (jump.mX - nav.Nodes()[cur].mX) * (jump.mLeft ? -1 : 1) >= 2 * NavGraph::GridStep(from.mHalf) &&
                                    !Domain::WallBetween(nav, nav.Nodes()[cur].mX, jump.mX, from.mY, from.mHalf);
                if (!mGo && cur != jump.mFrom && !behind)
                {
                    mGo = GoToNode(jump.mFrom);
                }
                TaskStep step;
                if (!RunGo(mGo, bot, lastFailed, step))
                {
                    return step;
                }
                if (step.mKind == TaskStep::Kind::eFailed)
                {
                    return step;
                }
                mGo.reset();
                bot.Log("a running jump off " + std::to_string(jump.mX) + " up to hang from the ledge at " + std::to_string(top.mX) + "," + std::to_string(top.mY));
                mPhase = 1;
                mJumped = true;
                return TaskStep::Do(Prim::RunJump(jump.mX, jump.mLeft));
            }
            if (!bot.IsAe() && !mParamites)
            {
                s32 watch = -1;
                const s32 topCam = nav.CameraOf(top.mX, top.mY - 5);
                for (std::size_t i = 0; i < nav.Nodes().size(); i++)
                {
                    const NavNode& n = nav.Nodes()[i];
                    if (n.mHalf != top.mHalf || std::abs(n.mY - top.mY) > 8 || n.mLine == top.mLine || n.mHazard || nav.CameraOf(n.mX, n.mY - 5) != topCam || std::abs(n.mX - top.mX) > 250 ||
                        Domain::ScrabZone(nav, static_cast<s32>(i)) == zone || (watch >= 0 && std::abs(n.mX - top.mX) >= std::abs(nav.Nodes()[watch].mX - top.mX)))
                    {
                        continue;
                    }
                    watch = static_cast<s32>(i);
                }
                if (watch >= 0)
                {
                    if (bot.AbeNode() != watch)
                    {
                        if (!mGo)
                        {
                            mGo = GoToNode(watch);
                        }
                        TaskStep step;
                        if (!RunGo(mGo, bot, lastFailed, step) || step.mKind == TaskStep::Kind::eFailed)
                        {
                            return step;
                        }
                        bot.Log("on the ledge at " + std::to_string(nav.Nodes()[watch].mX) + "," + std::to_string(nav.Nodes()[watch].mY) + " for the Scrab to see him and come down off its own");
                    }
                    if (++mWaits > 1500)
                    {
                        return TaskStep::Failed("the Scrabs would not come down");
                    }
                    return TaskStep::Do(Prim::Wait(2));
                }
            }
            if (!mGo && bot.AbeNode() != foot)
            {
                mGo = GoToNode(foot);
            }
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mPhase = 1;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 1:
            if (hanging)
            {
                mPhase = 2;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            // (the jump came down short of the ledge: to the foot of the hoist, and up)
            if (mJumped)
            {
                bot.Log("the jump did not catch the ledge: to the foot of the hoist");
                mJumped = false;
                mJump = -1;
                mPhase = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (++mTries > 8)
            {
                return TaskStep::Failed("could not get up to hang from the ledge");
            }
            if (abe.mFacingLeft != faceLeft)
            {
                return TaskStep::Do(Prim::Face(faceLeft));
            }
            return TaskStep::Do(Prim::Press(Btn::eUp));
        case 2:
            // Not seen while he hangs (Scrab::CanSeeAbe). Up when the nearest is far enough off for him to be down
            // again before it is here: measured, the climb takes 21 frames, back down to hang 24, and a Scrab
            // runs 7.6 pixels a frame
            if (!hanging)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            // (Paramites: hung on until they have gone, and a little more for the last to be down past him. Measured
            // there: they come down as he hangs in the zone, and some 80 frames later run at him and off the edge.)
            if (mParamites)
            {
                if (upThere == 0 ? ++mWaits > 2 : ++mTries > 900)
                {
                    bot.Log(upThere == 0 ? "the Paramites have run off the ledge: up" : "the Paramites stay on the ledge: up all the same");
                    mPhase = 5;
                    mWaits = 0;
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            if (upThere == 0)
            {
                mPhase = 5;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (nearest < 300)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            bot.Log("up to be seen by the Scrab, " + std::to_string(nearest) + " off");
            mPhase = 3;
            mWaits = 0;
            return TaskStep::Do(Prim::Press(Btn::eUp));
        case 3:
            if (!onTop)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (upThere == 0)
            {
                return TaskStep::Done();
            }
            if (coming || nearest < 200 || ++mWaits > 240)
            {
                if (!coming && nearest >= 200 && ++mTries > 8)
                {
                    return TaskStep::Failed("the Scrab does not come at him");
                }
                bot.Log(coming ? "the Scrab comes at a run: down to hang" : "down to hang again");
                mPhase = 4;
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eDown));
            }
            return TaskStep::Do(Prim::Wait(1));
        case 4:
            if (!hanging)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (upThere == 0)
            {
                // Up at once: it lands a cell from where he hangs
                bot.Log("the Scrab has gone over the edge: up");
                mPhase = 5;
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (!coming && ++mWaits > 30)
            {
                // It gave up, or there is another: again
                mPhase = 2;
            }
            return TaskStep::Do(Prim::Wait(1));
        default:
            if (onTop)
            {
                if (upThere != 0 && !mParamites)
                {
                    mPhase = 3;
                    mWaits = 0;
                    return TaskStep::Do(Prim::Wait(1));
                }
                return TaskStep::Done();
            }
            if (hanging && ++mWaits > 40)
            {
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            return TaskStep::Do(Prim::Wait(1));
    }
}

} // namespace BotAe
