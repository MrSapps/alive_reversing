#pragma once
#include "../Bot.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Moves/GoTo.hpp"
#include "../Actions/Items/PlateAmbush.hpp"

namespace Bot {

// Marks a line of the input log as held while a modal (a movie) ran, not for a game frame
inline const u32 kModalInput = 0x80000000u;

// AO: stocking up before leaving a path with a sack hopped into: the rocks thrown down for the sack to give again at most in
// a path (they may be lost), and the hops into it at most in a path (the Stock Yards' way back, path 4: four of them go on
// the flying mines and the mine by the alarm's flying mine before the stock-up)
// AO: deaths on the way to stock up in a path after which it is done without
inline const s32 kStockDeaths = 6;

// AO: the times the reflex off a Slig's floor may turn him back from the same step of a plan in a path before that step is
// given up (Bot::MakeReflex)
inline const s32 kFleeTurns = 3;

inline const s32 kStockRounds = 3;

inline const s32 kStockHops = 8;

// AO: fewer grenades than this in hand on the way out of a path with a boom machine: spent, and stocked up from it.
// (Zulag 3's Door #2, path 5, wants two for its moving bombs, and more for its Sligs and orbs past them.)
inline const s32 kFewGrenades = 3;

bool RockSackHere(const World& world);

inline const s32 kMaxCheckpoints = 8;

inline const s32 kAttemptsPerCheckpoint = 6;

inline const s32 kTripDeaths = 15;

// AO: the last-resort tries from one save, each held back two frames more: 0 to 78 frames, past a Scrab's whole
// round (Bot::SweepInstead)
inline const s32 kSweepTries = 40;

inline const u32 kCheckpointEveryFrames = 90;

// AE, saving them: how often a Mudokon goal is set out on with none saved meanwhile before it is given up in the path
// (the most a goal that was then had took in the runs so far: 74, Mudokon#22005)
inline const s32 kGoalStartsMax = 120;

// Looking ahead: how often a save is taken with a Slig awake on the screen, and how many tries may fail without a
// save somewhere new before being hurt is put up with (and as many again before it is given up)
inline const u32 kCheckpointEveryFramesWatched = 30;

inline const s32 kTriesPerObstacle = 600;

// The same in frames of the game played in tries that failed: for a way through unhurt, and for one at all
inline const s32 kFramesPerObstacle = 6000;

inline const s32 kPopsPerObstacleDying = 8;

inline const s32 kFramesPerObstacleDying = 60000;

// and how many saves it goes back for a way through unhurt before that
inline const s32 kPopsPerObstacle = 2;

// What a switch tried to see what it does costs more when nothing known takes him back from it
inline const s32 kNoWayBackCost = 200000;

// AO: a cell along from under where the Slig a lever has let out comes down, once he is done pulling it, out of the way
// of its first shots (Domain's SpawnedSligTakeOvers)
class StepAsideTask final : public Task
{
public:
    explicit StepAsideTask(s32 x)
        : mX(x)
    {
    }
    std::string Name() const override
    {
        return "a cell along from under the Slig";
    }
    TaskStep Next(Bot& bot, const std::string& /*lastFailed*/) override
    {
        if (mGiven)
        {
            return TaskStep::Done();
        }
        if (!bot.Abe().Settled() && ++mWaits < 60)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mGiven = true;
        return TaskStep::Do(Prim::MoveTo(mX, Gait::eWalk));
    }

private:
    s32 mX;
    bool mGiven = false;
    s32 mWaits = 0;
};

// AO: a timed mine slapped from the cell beside it, crouched, and back out of its blast at a roll (Domain's TimedMines). On
// the same floor already, rolled to that cell (under the low ceiling there a roll is the only way); else to the cell to
// roll back to first.
// (slog: for a Slog asleep on the far side of the mine. Onto the mine's floor and no further, in at a sneak (a walk wakes
// it), and away at a run once it is slapped: the run wakes the Slog, which comes after him and is at the mine as it goes
// off. paramonia_temple path 7, measured (build-bot/t2/tm1.txt): sneaked from 590 to 440, slapped the mine of 411 facing
// left, ran to 590; the Slog of 291 woke as he ran and was gone in the blast 66 frames after the slap. Walked in from
// 590 instead, it woke with him at 548 and was over the mine before it was set.)
class ArmMineTask final : public Task
{
public:
    ArmMineTask(u32 mine, s32 arm, s32 retreat, u32 slig, bool slog = false)
        : mMine(mine)
        , mArm(arm)
        , mRetreat(retreat)
        , mSlig(slig)
        , mSlog(slog)
    {
    }
    std::string Name() const override
    {
        return "Arm TimedMine#" + std::to_string(mMine);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        const NavGraph& nav = bot.Nav();
        const AbeState& abe = bot.Abe();
        const NavNode& arm = nav.Nodes()[mArm];
        const NavNode& back = nav.Nodes()[mRetreat];
        const Entity* mine = bot.GetWorld().Find(mMine);
        if (++mSteps > 200)
        {
            return TaskStep::Failed("the mine was never set off");
        }
        switch (mPhase)
        {
            case 0:
            {
                // (on that floor already, by its height: the run past the Slig of 2651 left him at 3437,773, a cell the nav
                // graph has as another than the one the plan has, and a GoTo to where he stood waited on the Slig for good)
                const s32 at = bot.AbeNode();
                if ((at >= 0 && nav.Nodes()[at].mLine == arm.mLine) || (abe.mOnGround && std::abs(abe.mY - arm.mY) <= 12 && std::abs(abe.mX - back.mX) <= 3 * NavGraph::GridStep(arm.mHalf)))
                {
                    bot.Log("at the mine's floor by " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": for TimedMine#" + std::to_string(mMine));
                    mPhase = 1;
                    return Next(bot, lastFailed);
                }
                if (!mGo && mSlog)
                {
                    // (to a cell off it that walks onto it, over a screen's edge as a rule: the rest at a sneak. Walked onto
                    // it, the stop there slid him on a cell, and the Slog woke: paramonia_temple path 7, in from 1264 to 615 and
                    // on to 590.)
                    const NavGraph* graph = &nav;
                    const s32 line = arm.mLine;
                    std::vector<bool> into(nav.Nodes().size(), false);
                    bool any = false;
                    for (const NavEdge& e : nav.Edges())
                    {
                        if (e.mKind == EdgeKind::eWalk && nav.Nodes()[e.mFrom].mLine != line && nav.Nodes()[e.mTo].mLine == line && nav.Nodes()[e.mFrom].mHalf == arm.mHalf &&
                            std::abs(nav.Nodes()[e.mFrom].mY - arm.mY) <= 12)
                        {
                            into[static_cast<std::size_t>(e.mFrom)] = true;
                            any = true;
                        }
                    }
                    mGo = std::make_unique<GoToTask>("to the mine's floor", [graph, line, into, any](s32 n)
                                                     { return any ? into[static_cast<std::size_t>(n)] : graph->Nodes()[n].mLine == line; });
                }
                if (!mGo)
                {
                    const s32 to = mRetreat;
                    mGo = std::make_unique<GoToTask>("to the mine's floor", [to](s32 n)
                                                     { return n == to; });
                }
                const TaskStep step = mGo->Next(bot, lastFailed);
                if (step.mKind != TaskStep::Kind::eDone)
                {
                    return step;
                }
                mPhase = 1;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 1:
            {
                // (with the Slig awake, from the cell he rolls back to, out of its sight behind the tube's walls, and only
                // once it walks off away from him: rolled in while it stood facing him there, or turned to, he was shot as
                // he turned to roll back. The Rupture Farms return's path 4, the Slig of 3612 woken by the alarm: from
                // 3437 as it walked off right from 3537, the mine got it each time (measured); as it stood at 3537, it got
                // him.)
                const SligAt* awake = nullptr;
                // (looked at in the world's own list: a pointer into a copy of it, as a conditional over the list makes, is
                // gone after the loop)
                for (const SligAt& s : bot.GetWorld().mSligs)
                {
                    awake = mSlig != 0 && s.mId == mSlig && !s.mAsleep && !s.mPossessed ? &s : awake;
                }
                const bool walkingOff = awake && (awake->mMotion == 1 || awake->mMotion == 2) && awake->mFacingLeft == (abe.mX > awake->mX);
                if (awake && !mStarted && !walkingOff)
                {
                    if (mWaits == 0)
                    {
                        bot.Log("the Slig at " + std::to_string(awake->mX) + " is awake: waiting at " + std::to_string(back.mX) + " for it to walk off");
                    }
                    if (std::abs(abe.mX - back.mX) > 6)
                    {
                        return TaskStep::Do(Prim::MoveTo(back.mX, Gait::eWalk));
                    }
                    if (++mWaits > 750)
                    {
                        return TaskStep::Failed("the Slig never walked off");
                    }
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (!mStarted)
                {
                    bot.Log(awake ? "the Slig walks off from " + std::to_string(awake->mX) + ": in to the mine" : std::string("in to the mine"));
                }
                mStarted = true;
                if (std::abs(abe.mX - arm.mX) > 6)
                {
                    if (mSlog && abe.mMove == Move::eCrouch)
                    {
                        return TaskStep::Do(Prim::Press(Btn::eUp));
                    }
                    return TaskStep::Do(Prim::MoveTo(arm.mX, mSlog ? Gait::eSneak : Gait::eRoll));
                }
                mWaits = 0;
                mPhase = 2;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 2:
                // (facing it: the sneak in may have ended turned away)
                if (mSlog && mine && abe.mMove != Move::eCrouch && abe.Settled() && abe.mFacingLeft != (mine->CentreX() < abe.mX))
                {
                    return TaskStep::Do(Prim::Face(mine->CentreX() < abe.mX));
                }
                // (crouched: standing, the action is a shrug)
                if (abe.mMove != Move::eCrouch)
                {
                    return abe.Settled() ? TaskStep::Do(Prim::Press(Btn::eDown)) : TaskStep::Do(Prim::Wait(1));
                }
                mPhase = 3;
                return TaskStep::Do(Prim::Press(Btn::eAction));
            case 3:
                mPhase = 4;
                return TaskStep::Do(Prim::MoveTo(back.mX, mSlog ? Gait::eRun : Gait::eRoll));
            default:
                // (until it has gone off)
                if (!mine || mine->mGone || ++mWaits > 120)
                {
                    return TaskStep::Done();
                }
                return TaskStep::Do(Prim::Wait(2));
        }
    }

private:
    u32 mMine;
    s32 mArm;
    s32 mRetreat;
    u32 mSlig;
    bool mSlog = false;
    bool mStarted = false;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: Paramites up webs set coming down and led onto the rocks of a foot switch (Domain's PlateAmbushes). Made RUNNERS, as they
// are by the guide ("run and jump down and to the left, drop and roll in mid-run to slip beneath the barrier and roll across the
// plate just in time to crush the pursuing Paramites"), measured in paramonia_temple path 5 (research/ao_pt5_plan.md, the second
// plan, 16 starts by hand): run past the webs to set them coming down, back to the last cell of their screen and stand there
// facing out until two are after him (seen), and out at once, so that they are made a pack on that screen and come at a run, one
// speed, 21 px apart; to the barrier at a run and rolled into its tunnel, crouched, until both will be in the first rock's reach as
// it lands (16 frames after the switch, his roll onto it 4 more, a runner's 7 px a frame); rolled on over the switch, up and
// turned to the rocks: the third hisses, and runs 40 frames after its hiss began, so he is on the switch again as its last
// motion begins (the rocks come down on it as it runs by). Done when none is after him. No checkpoint from the run past the webs
// on (a checkpoint taken in the race was where the old runs' hundreds of deaths came from).
class PlateAmbushTask final : public Task
{
public:
    PlateAmbushTask(s32 back, s32 past, s32 on, s32 off)
        : mBack(back)
        , mPast(past)
        , mOn(on)
        , mOff(off)
    {
    }
    std::string Name() const override
    {
        return "the web Paramites onto the foot switch's rocks";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        const NavGraph& nav = bot.Nav();
        const AbeState& abe = bot.Abe();
        const NavNode& back = nav.Nodes()[mBack];
        const NavNode& on = nav.Nodes()[mOn];
        const s32 cell = NavGraph::GridStep(on.mHalf);
        const bool toWebs = nav.Nodes()[mPast].mX > back.mX;
        const s32 dir = toWebs ? 1 : -1;
        if (++mSteps > 600)
        {
            return TaskStep::Failed("never got through the ambush");
        }
        if (mPhase > 0)
        {
            bot.HoldCheckpoints(abe.mFrame + 4);
        }
        if (!mReady)
        {
            mReady = true;
            const PlateAmbushRules::Cells c = PlateAmbushRules::CellsOf(nav, bot.GetWorld().mEntities, mBack, mPast, mOn, dir);
            mEdgeX = c.mEdgeX;
            mRockX = c.mRockX;
            mRunX = c.mRunX;
            mTunnelX = c.mTunnelX;
            mRollAt = c.mRollAt;
        }
        // (its phase is read from the world: Paramites already after him are not run past the webs to set off: the pack is down, to the
        // cell off the switch at once, and the way on from there)
        if (mPhase == 0 && !mGo && Pack(bot) > 0)
        {
            bot.Log("the Paramites are down already: not past the webs again, to the cell off the switch at " + std::to_string(nav.Nodes()[mOff].mX));
            mPhase = 20;
        }
        switch (mPhase)
        {
            case 20:
            {
                if (bot.AbeNode() != mOff)
                {
                    if (!mGo)
                    {
                        const s32 at = mOff;
                        mGo = std::make_unique<GoToTask>("to the cell off the switch", [at](s32 n)
                                                         { return n == at; });
                        mGo->SetChased(true);
                    }
                    const TaskStep step = mGo->Next(bot, lastFailed);
                    if (step.mKind != TaskStep::Kind::eDone)
                    {
                        return step;
                    }
                }
                mPhase = 10;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 0:
            {
                if (bot.AbeNode() != mBack)
                {
                    if (!mGo)
                    {
                        const s32 at = mBack;
                        mGo = std::make_unique<GoToTask>("to the rocks' far side", [at](s32 n)
                                                         { return n == at; });
                    }
                    const TaskStep step = mGo->Next(bot, lastFailed);
                    if (step.mKind != TaskStep::Kind::eDone)
                    {
                        return step;
                    }
                }
                bot.Log("past the webs to " + std::to_string(nav.Nodes()[mPast].mX) + ", back to the last cell of their screen at " + std::to_string(mEdgeX) +
                        ", and their Paramites onto the rocks of the switch at " + std::to_string(on.mX));
                mPhase = 1;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mPast].mX, Gait::eRun));
            }
            case 1:
                mPhase = 2;
                return TaskStep::Do(Prim::Face(toWebs));
            case 2:
                mPhase = 3;
                mWait = 0;
                return TaskStep::Do(Prim::MoveTo(mEdgeX, Gait::eRun));
            case 3:
            {
                // (until two are after him, seen; out at once then, before the one nearest turns and hisses at him)
                if (Pack(bot) >= 2 || ++mWait > 120)
                {
                    bot.Log(std::string(Pack(bot) >= 2 ? "two are after him" : "no two after him in 120 frames") + ": out at a run to " + std::to_string(mRunX) + ", rolled into the tunnel at " + std::to_string(mTunnelX) + " (the nearest rock at " + std::to_string(mRockX) + ")");
                    mPhase = 4;
                    mWait = 0;
                    return TaskStep::Do(Prim::MoveTo(mRunX, Gait::eRun));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            case 4:
                mPhase = 5;
                mWait = 0;
                return TaskStep::Do(Prim::MoveTo(mTunnelX, Gait::eRoll));
            case 5:
            {
                // (crouched in the tunnel, the switch before him: on over it when both will be in the first rock's reach as it lands)
                if (++mWait > 150 || PlateAmbushRules::RollNow(bot.GetWorld().mParamites, abe.mY, PlateAmbushRules::Cells{mEdgeX, mRockX, mRunX, mTunnelX, mRollAt}, dir))
                {
                    mPhase = 6;
                    return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mOff].mX, Gait::eRoll));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            case 6:
                mPhase = 10;
                return abe.mMove == Move::eCrouch ? TaskStep::Do(Prim::Press(Btn::eUp)) : TaskStep::Do(Prim::Wait(1));
            case 10:
                mPhase = 11;
                mWait = 0;
                return TaskStep::Do(Prim::Face(!toWebs));
            case 11:
            {
                // (armed, facing the rocks: looked at every frame. Onto the switch as the last motion of the hiss of one that is not
                // yet running begins, its run 40 frames after the hiss began; or when one stands or runs where a rock lands)
                if (mWait >= 6 && Pack(bot) == 0)
                {
                    return TaskStep::Done();
                }
                const bool cue = PlateAmbushRules::Cue(bot.GetWorld().mParamites, abe.mY);
                if (++mWait > 150 || cue || Under(bot, on.mX, PlateAmbushRules::kLook))
                {
                    mPhase = 12;
                    mAfter = 0;
                    return TaskStep::Do(Prim::MoveTo(on.mX, Gait::eWalk));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            default:
                // (done only when every Paramite that came down is seen gone; one left is led on again, from the cell off the switch)
                if (++mAfter < 14)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (Pack(bot) > 0 && mTries < 4)
                {
                    mTries++;
                    mPhase = 21;
                    return TaskStep::Do(Prim::Wait(1));
                }
                return TaskStep::Done();
            case 21:
                mPhase = 10;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mOff].mX, Gait::eWalk));
        }
    }


    // The Paramites after him on his floor
    static s32 Pack(const Bot& bot)
    {
        s32 n = 0;
        for (const ParamiteAt& p : bot.GetWorld().mParamites)
        {
            n += !p.mPossessed && p.mBrain == 2 && std::abs(p.mY - bot.Abe().mY) < 40 ? 1 : 0;
        }
        return n;
    }

private:
private:
    // Whether a Paramite on his floor stands, or runs at him, where a rock lands in the frames ahead
    static bool Under(const Bot& bot, s32 switchX, s32 ahead)
    {
        const World& world = bot.GetWorld();
        s32 lo = 0;
        s32 hi = 0;
        for (const Entity& drop : world.mEntities)
        {
            if (drop.mKind == EntityKind::eDropper && !drop.mGone && std::abs(drop.CentreX() - switchX) <= 260 && std::abs(drop.CentreX() - switchX) >= 50)
            {
                lo = lo == 0 ? drop.CentreX() : std::min(lo, drop.CentreX());
                hi = std::max(hi, drop.CentreX());
            }
        }
        if (lo == 0)
        {
            return false;
        }
        lo -= 22;
        hi += 50;
        for (const ParamiteAt& p : world.mParamites)
        {
            if (p.mPossessed || p.Hidden() || std::abs(p.mY - bot.Abe().mY) >= 40)
            {
                continue;
            }
            const bool runs = p.mMotion == 3 && p.mBrain == 2 && p.mSub == 7;
            const s32 at = runs ? p.mX + (p.mFacesLeft ? -1 : 1) * PlateAmbushRules::kRunnerStep * ahead : p.mX;
            if (at >= lo && at <= hi)
            {
                return true;
            }
        }
        return false;
    }

    s32 mBack;
    s32 mPast;
    s32 mOn;
    s32 mOff;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mWait = 0;
    s32 mAfter = 0;
    s32 mTries = 0;
    bool mReady = false;
    s32 mEdgeX = 0;
    s32 mRockX = 0;
    s32 mRunX = 0;
    s32 mTunnelX = 0;
    s32 mRollAt = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: a Paramite led over a foot switch whose rock comes down behind him onto it (Domain's PlateLures). To the cell by it,
// turned to it until it has seen him and backed off (it follows only once it has), then away at a walk with no stop over the
// switch and on to the cell past it, and a wait for the rock.
class PlateLureTask final : public Task
{
public:
    PlateLureTask(u32 paramite, s32 from, s32 to)
        : mParamite(paramite)
        , mFrom(from)
        , mTo(to)
    {
    }
    std::string Name() const override
    {
        return "Lead Paramite#" + std::to_string(mParamite) + " over the foot switch";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        const NavGraph& nav = bot.Nav();
        const AbeState& abe = bot.Abe();
        const NavNode& from = nav.Nodes()[mFrom];
        const NavNode& to = nav.Nodes()[mTo];
        if (++mSteps > 400)
        {
            return TaskStep::Failed("the Paramite was never led off");
        }
        const ParamiteAt* para = nullptr;
        for (const ParamiteAt& p : bot.GetWorld().mParamites)
        {
            para = p.mId == mParamite ? &p : para;
        }
        switch (mPhase)
        {
            case 0:
            {
                if (bot.AbeNode() != mFrom)
                {
                    if (!mGo)
                    {
                        const s32 at = mFrom;
                        mGo = std::make_unique<GoToTask>("to the Paramite", [at](s32 n)
                                                         { return n == at; });
                        mGo->SetTopGait(Gait::eWalk);
                    }
                    const TaskStep step = mGo->Next(bot, lastFailed);
                    if (step.mKind != TaskStep::Kind::eDone)
                    {
                        return step;
                    }
                }
                mPhase = 1;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 1:
            {
                // (facing it for 30 frames: measured, it backed off from 515 to 365 in that time, and then came after him)
                const bool left = from.mX > to.mX;
                if (abe.mFacingLeft == left && abe.Settled())
                {
                    return TaskStep::Do(Prim::Face(!left));
                }
                if (mWaits == 0)
                {
                    bot.Log("by the Paramite at " + std::to_string(para ? para->mX : 0) + ": led away over the foot switch to " + std::to_string(to.mX));
                }
                if (++mWaits < 15)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                mPhase = 2;
                return TaskStep::Do(Prim::Face(left));
            }
            case 2:
                mPhase = 3;
                mWaits = 0;
                return TaskStep::Do(Prim::MoveTo(to.mX, Gait::eWalk));
            default:
                // (until the rock is down)
                if (++mWaits > 30 || !para)
                {
                    return TaskStep::Done();
                }
                return TaskStep::Do(Prim::Wait(2));
        }
    }

private:
    u32 mParamite;
    s32 mFrom;
    s32 mTo;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: held at a run the one way until he is on the floor of the cell at (x, y) and that far, whatever comes between (a
// screen's edge, a drop): Domain's RunPasts
class RunThroughTask final : public Task
{
public:
    // stopAtIt: the run is let go of in time to be walking at x (a door gone into), Domain::EasesRunForDoor
    RunThroughTask(bool left, s32 x, s32 y, bool stopAtIt = false)
        : mLeft(left)
        , mX(x)
        , mY(y)
        , mStopAtIt(stopAtIt)
    {
    }
    std::string Name() const override
    {
        return std::string("at a run to the ") + (mLeft ? "left" : "right") + " to " + std::to_string(mX) + "," + std::to_string(mY);
    }
    TaskStep Next(Bot& bot, const std::string& /*lastFailed*/) override
    {
        const AbeState& abe = bot.Abe();
        if (!mThere && abe.mOnGround && std::abs(abe.mY - mY) <= 20 && (mLeft ? abe.mX <= mX + 12 : abe.mX >= mX - 12))
        {
            mThere = true;
        }
        if (mThere)
        {
            return abe.Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
        }
        if ((mFrames += 2) > 400)
        {
            return TaskStep::Failed("never got there at a run");
        }
        // (a run only slides to a stop on its two frames of a step, so far on: let go of it early enough, the direction held)
        const bool ease = mStopAtIt && Domain::EasesRunForDoor(mLeft ? abe.mX - mX : mX - abe.mX);
        return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | (ease ? 0u : static_cast<u32>(Btn::eRun))));
    }

private:
    bool mLeft;
    s32 mX;
    s32 mY;
    bool mStopAtIt;
    bool mThere = false;
    s32 mFrames = 0;
};

std::map<std::string, s32> FailuresKept(const std::map<std::string, s32>& failedActions, const std::map<std::string, s32>& deaths, const std::map<std::string, s32>& total);

// The shift a timing past a drill takes after each death under drills on that screen
inline const s32 kSweepLate[] = {0, 6, -6, 12, -12, 18, 24, -18};

bool TrackAt(const NavInput& in, s32 x, s32 y, s32& along, s32& total, s32* off = nullptr);

bool AoSligFloor(const NavGraph& nav, const World& world, const NavNode& node);

// AE, saving them all, the Brewery: "Stop it!" to Mudokons slapping each other on his screen, again every 30 frames while any
// of them still does (one said as he came out of a well was not said at all: Zulag 6, Abe still in Well_Idle at 437,884 as it
// was pressed, and they slapped on), up to eight times; then "Sorry", which all of them on his screen hear. Stood where he is
// for all of it.
class StopItTask final : public Task
{
public:
    StopItTask() = default;
    // (for a Mudokon its switch has made angry, or is about to: waited for on its screen till it is, then as below)
    explicit StopItTask(u32 waitFor)
        : mPhase(-1)
        , mWaitFor(waitFor)
    {
    }
    std::string Name() const override
    {
        return "Stop it, then sorry";
    }
    // AE, the Brewery: a Mudokon on his screen and at his scale whose angry switch is on (Mudokon.cpp: angry 20 frames
    // after, once only), that he has not said it for since. Zulag 6: lever #1008 of switch 30 works the well and showers
    // #1001. In candidate 32's full run he came out of the well onto their screen 400 frames after the lever, before the
    // others were upset (StopItTask::Angry wants two), walked on to the lift, and two died off his screen in the fight.
    static const Entity* Showered(const Bot& bot, const std::map<std::pair<s32, u32>, u32>& calmed)
    {
        const AbeState& abe = bot.Abe();
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && !e.mFollowing && e.mInputs[5] > 1 && bot.GetWorld().Switch(e.mInputs[5], true) != 0 &&
                e.mHalf == abe.mHalfScale && e.mLiveX / 375 == abe.mX / 375 && (e.mLiveY - 5) / 260 == (abe.mY - 5) / 260 && calmed.count({abe.mLevel * 1000 + abe.mPath, e.mId}) == 0)
            {
                return &e;
            }
        }
        return nullptr;
    }
    static bool Fighting(const Bot& bot)
    {
        const AbeState& abe = bot.Abe();
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && (e.mState == 417 || e.mState == 418) && e.mHalf == abe.mHalfScale && e.mLiveX / 375 == abe.mX / 375 &&
                (e.mLiveY - 5) / 260 == (abe.mY - 5) / 260)
            {
                return true;
            }
        }
        return false;
    }
    // Mudokons angry at each other on his screen, at his scale, between slaps: two or more listening to him (brain 4) and
    // upset, not following. Zulag 6's shower: as he came out of the well at 437,880 all four were angry in
    // ListeningToAbe 12 and 7 (brs6/r D1..D5), slapping only now and then; looked for in the slap states alone, the one
    // check as he came out found them between slaps (smg25), he walked on to the lift and #1002 died off his screen.
    static const Entity* Angry(const Bot& bot)
    {
        const AbeState& abe = bot.Abe();
        const Entity* first = nullptr;
        s32 count = 0;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && !e.mFollowing && e.mMood == MudMood::eUpset && e.mState / 100 == 4 && e.mHalf == abe.mHalfScale &&
                e.mLiveX / 375 == abe.mX / 375 && (e.mLiveY - 5) / 260 == (abe.mY - 5) / 260)
            {
                first = first ? first : &e;
                count++;
            }
        }
        return count >= 2 ? first : nullptr;
    }
    TaskStep Next(Bot& bot, const std::string&) override
    {
        switch (mPhase)
        {
            case -1:
            {
                // (till it is upset, or they slap: "Stop it" before that is heard by none, and its anger comes after)
                const Entity* mud = bot.GetWorld().Find(mWaitFor);
                if (mud && !mud->mGone && mud->mLive && mud->mMood != MudMood::eUpset && !Fighting(bot) && mWaited < 240)
                {
                    mWaited += 5;
                    return TaskStep::Do(Prim::Wait(5));
                }
                mPhase = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 0:
                // (only from his idle stance: Motion_0_Idle. Pressed in the well's way out (Well_Idle, which the bot takes for
                // stood still), it was not said, and the next try found them between slaps and said "Sorry" to a fight.)
                if (bot.Abe().mMotion != 0 && mStanding < 90)
                {
                    mStanding++;
                    return TaskStep::Do(Prim::Wait(1));
                }
                // (three times at least, 30 frames apart: they are in their slap states (17, 18) only part of the time)
                if (mTries < 8 && (mTries < 3 || Fighting(bot)))
                {
                    mTries++;
                    mPhase = 1;
                    return TaskStep::Do(Prim::Wait(6, Btn::eSpeak8));
                }
                mPhase = 2;
                return TaskStep::Do(Prim::Wait(10));
            case 1:
                mPhase = 0;
                return TaskStep::Do(Prim::Wait(30));
            // (then "All o' ya" and sorry, twice: all five on the screen hear it, where a sorry on its own is for the one
            // he faces. Raw tests from Zulag 6's shower: after Stop it, all five stood still with the two said, and stayed
            // calm while he stood on their screen.)
            case 2:
                mPhase = 3;
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak6));
            case 3:
                mPhase = 4;
                return TaskStep::Do(Prim::Wait(25));
            case 4:
                mPhase = 5;
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak7));
            case 5:
                mPhase = ++mSorries < 2 ? 2 : 6;
                return TaskStep::Do(Prim::Wait(60));
            // (then a sorry of his own to each one still upset, from the cell next to it, facing it: Abe's Motion_63_Sorry
            // is a touch, heard by the Mudokon one cell ahead and no other, and it is that which calms one for good. Raw tests
            // from Zulag 6's shower: after the "All o' ya" sorries #1004 stayed angry (and #1005, the angry worker at lever
            // #1011, heard nothing but a sorry of his own); once he was off their screen they went back to work and the
            // angry ones slapped the rest again, two dead. Walked down the line with a sorry to each, all five went back to
            // work calm and stayed so, 1,500 frames off their screen and back. "walk down the line saying "Sorry" to each in
            // turn".)
            case 6:
            {
                if (Fighting(bot) && mRestarts < 2)
                {
                    mRestarts++;
                    mTries = 0;
                    mPhase = 0;
                    return TaskStep::Do(Prim::Wait(1));
                }
                const Entity* mud = Upset(bot);
                if (!mud || mLineSteps >= 24)
                {
                    return TaskStep::Done();
                }
                mLineSteps++;
                const AbeState& abe = bot.Abe();
                const s32 cell = NavGraph::GridStep(mud->mHalf);
                bool fromRight = abe.mX > mud->mLiveX;
                s32 standX = mud->mLiveX + (fromRight ? cell : -cell);
                mTarget = mud->mId;
                // (not into the sight of a Slig that shoots from the background, for the walk there and the sorry (a touch, its
                // answer and the wait for it, 80 frames): the other side of the Mudokon if that is out of it, or a wait until
                // one is. The Barracks' path 10, #5016 at 937 with Sligs walking 860..1055 under it: up to 912 in the open, shot.)
                if (std::abs(abe.mX - standX) > 3)
                {
                    const NavGraph& nav = bot.Nav();
                    const auto watched = [&](s32 x)
                    {
                        const s32 node = nav.NodeAt(x, mud->mLiveY, mud->mHalf);
                        if (node < 0 || nav.Nodes()[node].mZCover || !GoToTask::ZShooterAbout(nav, bot.GetWorld(), x, mud->mLiveY))
                        {
                            return false;
                        }
                        const SligCycle& cycle = bot.GetSligCycle();
                        return cycle.Key() != abe.mPath * 65536 + nav.CameraOf(x, mud->mLiveY - 5) || cycle.WatchedFor(x, std::abs(abe.mX - x) / 2 + 80);
                    };
                    const s32 otherX = mud->mLiveX + (fromRight ? -cell : cell);
                    if (watched(standX) && nav.NodeAt(otherX, mud->mLiveY, mud->mHalf) >= 0 && !watched(otherX))
                    {
                        standX = otherX;
                        fromRight = !fromRight;
                    }
                    else if (watched(standX) && mSightWaits < 900)
                    {
                        mSightWaits += 3;
                        return TaskStep::Do(Prim::Wait(3));
                    }
                }
                if (std::abs(abe.mX - standX) > 3 && mWalks[mTarget]++ < 3)
                {
                    bot.Log("Mudokon#" + std::to_string(mud->mId) + " still upset at " + std::to_string(mud->mLiveX) + " (state " + std::to_string(mud->mState) + "): up to " + std::to_string(standX) + " for a sorry of its own");
                    return TaskStep::Do(Prim::MoveTo(standX, Gait::eWalk));
                }
                mPhase = 7;
                return TaskStep::Do(Prim::Face(fromRight));
            }
            case 7:
                mPhase = 8;
                mSaid[mTarget]++;
                return TaskStep::Do(Prim::Press(bot.SpeakSorry(), 6));
            case 8:
                // (its answer comes 20 frames and its response delay after the touch)
                mPhase = 6;
                return TaskStep::Do(Prim::Wait(45));
            default:
                return TaskStep::Done();
        }
    }

private:
    // A Mudokon on his screen and floor, at his scale, still upset (or at an angry worker's lever), and not told sorry three
    // times yet: the nearest
    const Entity* Upset(const Bot& bot)
    {
        const AbeState& abe = bot.Abe();
        const Entity* best = nullptr;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || e.mGone || !e.mLive || e.mHalf != abe.mHalfScale || e.mLiveX / 375 != abe.mX / 375 || std::abs(e.mLiveY - abe.mY) > 10 ||
                (e.mMood != MudMood::eUpset && e.mState / 100 != 8) || mSaid[e.mId] >= 3)
            {
                continue;
            }
            if (!best || std::abs(e.mLiveX - abe.mX) < std::abs(best->mLiveX - abe.mX))
            {
                best = &e;
            }
        }
        return best;
    }

    s32 mPhase = 0;
    u32 mWaitFor = 0;
    s32 mWaited = 0;
    s32 mTries = 0;
    s32 mStanding = 0;
    s32 mSorries = 0;
    s32 mRestarts = 0;
    s32 mLineSteps = 0;
    u32 mTarget = 0;
    std::map<u32, s32> mSaid;
    std::map<u32, s32> mWalks;
    s32 mSightWaits = 0;
};

} // namespace Bot
