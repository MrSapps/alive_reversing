#include <cmath>
#include "../TaskBase.hpp"
#include "SlogMine.hpp"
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

SlogMineTask::~SlogMineTask() = default;

TaskStep SlogMineTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* mine = world.Find(mMine);
    if (!mine || mine->mGone || world.Switch(World::HazardSwitch(mSlog)) != 0)
    {
        // (AO, crouched out of the blast: down till it has played out. Up at once as the mine went, the blast knocked him
        // onto the mine of 367 a cell off. The Stock Yards' way back, path 2.)
        if (mPhase == 3 && abe.mMove == Move::eCrouch && mAfterBlast < 45)
        {
            mAfterBlast += 5;
            return TaskStep::Do(Prim::Wait(5));
        }
        return TaskStep::Done();
    }
    // (AO, run past by a ledge the other way, SlogMineLedge: its own steps from the cell it is set on him from, as it was
    // seen there: once it is after him it is no longer by the mine)
    if (mPhase >= 10 && mLedge.mFoot >= 0)
    {
        return NextLedge(bot, mLedge, *mine, mLedgeDir, lastFailed);
    }
    if (mPhase == 0)
    {
        if (bot.AbeNode() != mBait)
        {
            if (!mGo)
            {
                mGo = GoToNode(mBait);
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
            if (bot.AbeNode() != mBait)
            {
                return TaskStep::Failed("not at the cell the Slog is called from");
            }
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // (run past it: no word, past it at a run and over the mine just behind it, and it comes after him onto it)
        bool runPast = false;
        for (const Domain::SlogMine& lure : Domain::SlogMines(world, bot.IsAe()))
        {
            runPast = runPast || (lure.mSlog == mSlog && lure.mMine == mMine && lure.mRunPast);
            // (AO: by a ledge the other way, where there is one: SlogMineLedge)
            if (lure.mSlog == mSlog && lure.mMine == mMine && lure.mRunPast && mLedge.mFoot < 0)
            {
                const Domain::SlogLedge ledge = Domain::SlogMineLedge(nav, world, lure);
                if (ledge.mBait == mBait)
                {
                    mLedge = ledge;
                    mLedgeDir = lure.mDir;
                }
            }
        }
        if (mLedge.mFoot >= 0)
        {
            mPhase = 10;
            bot.Log("the Slog set after him from " + std::to_string(abe.mX) + ", then up the ledge of " + std::to_string(nav.Nodes()[mLedge.mTop].mX) + "," +
                    std::to_string(nav.Nodes()[mLedge.mTop].mY) + " and back over it and Mine #" + std::to_string(mMine));
            return NextLedge(bot, mLedge, *mine, mLedgeDir, lastFailed);
        }
        if (runPast)
        {
            mPhase = 2;
            const s32 dir = mine->CentreX() > abe.mX ? 1 : -1;
            const s32 takeoff = Domain::MineJump(nav, *mine, dir);
            if (takeoff < 0)
            {
                return TaskStep::Failed("no jump over the mine");
            }
            bot.Log("past the Slog at a run from " + std::to_string(abe.mX) + " and over Mine #" + std::to_string(mMine) + " just behind it");
            return TaskStep::Do(Prim::RunJump(nav.Nodes()[takeoff].mX, dir < 0));
        }
        // (AO: from a floor over its own: a chant wakes it, and he goes down past the mine to a cell out of its blast and
        // crouches there as it runs onto the mine. The Stock Yards' way back, path 2, hand checked: chanted from 1314,218, the
        // Slog asleep at 1407 came and set off Mine#4013 at 514 as he crouched at 365 in the pit.)
        if (!bot.IsAe() && (mine->mY2 - nav.Nodes()[mBait].mY) * (mine->mHalf ? 2 : 1) >= 60)
        {
            mPhase = 3;
            mGo.reset();
            bot.Log("a chant from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " to wake the Slog, then down past Mine #" + std::to_string(mMine));
            return TaskStep::Do(Prim::Wait(60, Btn::eChant));
        }
        mPhase = 1;
        bot.Log("a word to set the Slog after him, from " + std::to_string(abe.mX) + ", then over Mine #" + std::to_string(mMine));
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
    }
    if (mPhase == 3)
    {
        s32 dir = 0;
        for (const Domain::SlogMine& lure : Domain::SlogMines(world, bot.IsAe()))
        {
            dir = lure.mSlog == mSlog && lure.mMine == mMine ? lure.mDir : dir;
        }
        const s32 refuge = Domain::SlogMineRefuge(nav, world, *mine, Domain::MineJumpEdge(nav, *mine, dir, true));
        if (refuge < 0)
        {
            return TaskStep::Failed("no cell out of the mine's blast");
        }
        if (bot.AbeNode() != refuge)
        {
            if (!mGo)
            {
                // (at a run, not sneaked: the Slog is awake and on its way)
                mGo = GoToNode(refuge);
                mGo->SetHurry(true);
                mGo->SetQuiet(false);
            }
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != refuge)
            {
                return step.mKind == TaskStep::Kind::eFailed ? step : TaskStep::Failed("not down past the mine");
            }
        }
        // (crouched: a blast on the screen knocks one standing over, onto a mine a cell or two off)
        if (abe.mMove != Move::eCrouch)
        {
            return abe.Settled() ? TaskStep::Do(Prim::Press(Btn::eDown)) : TaskStep::Do(Prim::Wait(1));
        }
        if (++mWaits > 120)
        {
            return TaskStep::Failed("the Slog didn't run onto the mine");
        }
        return TaskStep::Do(Prim::Wait(5));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        const s32 dir = mine->CentreX() > abe.mX ? 1 : -1;
        const s32 takeoff = Domain::MineJump(nav, *mine, dir);
        if (takeoff < 0)
        {
            return TaskStep::Failed("no jump over the mine");
        }
        return TaskStep::Do(Prim::RunJump(nav.Nodes()[takeoff].mX, dir < 0));
    }
    // (the blast, once it is onto the mine: it runs a little faster than he does, from a screen and more off)
    if (++mWaits > 40)
    {
        return TaskStep::Failed("the Slog didn't run onto the mine");
    }
    return TaskStep::Do(Prim::Wait(5));
}

// (Domain::SlogMineLedge's way, hand checked with the pilot's steps in the Stock Yards' path 4, build-bot/sy4/h15.txt: walked
// in from 3412 to 2638 and turned, the word: it ran at 126, he at 136, slid to a stop at 3587 at 183 and was up by 201, the
// Slog under the ledge 7 frames after. It leapt there 24 frames at a time. Run from 3662 as a leap began, off the ledge at
// 3612 over it, the landing at 3462 run out of with the way and the run held, it was after him 30 frames on and 170 behind;
// over the mine from 2463, it ran onto it as he ran off the screen. Stood at 2313, the blast killed him.)
TaskStep SlogMineTask::NextLedge(Bot& bot, const Domain::SlogLedge& ledge, const Entity& mine, s32 dir, const std::string& lastFailed)
{
    (void) lastFailed;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const NavNode& foot = nav.Nodes()[ledge.mFoot];
    const NavNode& top = nav.Nodes()[ledge.mTop];
    const s32 cell = NavGraph::GridStep(mine.mHalf);
    const s32 scale = mine.mHalf ? 2 : 1;
    // (the Slog as it is seen: the nearest to the ledge on the floor under it)
    const SlogAt* slog = nullptr;
    for (const SlogAt& s : world.mSlogs)
    {
        if (!s.mAsleep && std::abs(s.mY - foot.mY) * scale <= 30 && std::abs(s.mX - top.mX) <= 1100 && (!slog || std::abs(s.mX - top.mX) < std::abs(slog->mX - top.mX)))
        {
            slog = &s;
        }
    }
    if (mPhase == 10)
    {
        // Turned from it, then the word
        const bool left = foot.mX < abe.mX;
        if (abe.mFacingLeft != left)
        {
            return TaskStep::Do(Prim::Face(left));
        }
        mPhase = 11;
        return TaskStep::Do(Prim::Press(Btn::eSpeak1, 12));
    }
    if (mPhase == 11)
    {
        // At a run to the hoist, slid to a stop under it, and up at once
        mPhase = 12;
        Prim run = Prim::MoveTo(foot.mX, Gait::eRun);
        run.mSlide = true;
        run.mAfter = Btn::eUp;
        return TaskStep::Do(run);
    }
    const bool onTop = std::abs(abe.mY - top.mY) * scale <= 10;
    if (mPhase == 12)
    {
        // (up held on: let go as he catches the ledge, he hangs from it, and the Slog's leap has him)
        if (!abe.Settled() || abe.mMove == Move::eHang || (!onTop && bot.AbeNode() == ledge.mFoot))
        {
            if (++mWaits > 120)
            {
                return TaskStep::Failed("not up the ledge");
            }
            return TaskStep::Do(Prim::Wait(1, Btn::eUp));
        }
        if (!onTop)
        {
            return TaskStep::Failed("the run didn't stop under the ledge");
        }
        mWaits = 0;
        mPhase = 13;
    }
    if (mPhase == 13)
    {
        // Back from its end for the run-up, turned to it
        if (bot.AbeNode() != ledge.mRunUp)
        {
            if (++mWaits > 5)
            {
                return TaskStep::Failed("not at the run-up on the ledge");
            }
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[ledge.mRunUp].mX));
        }
        if (abe.mFacingLeft != (dir < 0))
        {
            return TaskStep::Do(Prim::Face(dir < 0));
        }
        mWaits = 0;
        mPhase = 14;
        mSlogMotion = slog ? slog->mMotion : -1;
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 14)
    {
        // As a leap of its begins (AO Slog Motion_20_JumpUpwards, 24 frames), off the ledge over it, on at a run and over
        // the mine from a running jump's length off it (from 2463 over 2388 he landed at 2362)
        const s32 motion = slog ? slog->mMotion : -1;
        const bool leap = motion == 20 && mSlogMotion != 20;
        mSlogMotion = motion;
        if (!leap)
        {
            if (++mWaits > 600)
            {
                return TaskStep::Failed("the Slog never leapt at the ledge");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        s32 takeoff = -1;
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            const s32 off = (mine.CentreX() - from.mX) * dir * scale;
            if (e.mKind == EdgeKind::eRunJump && from.mHalf == mine.mHalf && std::abs(from.mY - mine.mY2) * scale <= 10 && std::abs(to.mY - mine.mY2) * scale <= 10 && off >= 75 &&
                (to.mX - mine.CentreX()) * dir > 0 && (takeoff < 0 || off < (mine.CentreX() - nav.Nodes()[takeoff].mX) * dir * scale))
            {
                takeoff = e.mFrom;
            }
        }
        if (takeoff < 0)
        {
            takeoff = Domain::MineJump(nav, mine, dir);
        }
        if (takeoff < 0)
        {
            return TaskStep::Failed("no jump over the mine");
        }
        bot.Log("off the ledge over the Slog as it leaps, and over Mine #" + std::to_string(mMine) + " from " + std::to_string(nav.Nodes()[takeoff].mX));
        mPhase = 15;
        mWaits = 0;
        Prim jump = Prim::RunJump(top.mX - dir * cell, dir < 0);
        jump.mX2 = nav.Nodes()[takeoff].mX;
        jump.mRunOut = true;
        return TaskStep::Do(jump);
    }
    if (mPhase == 15)
    {
        // On at a run out of the blast (over the screen's edge if that is the nearest such cell)
        mPhase = 16;
        s32 n = bot.AbeNode();
        for (s32 k = 0; n >= 0 && k < 40; k++)
        {
            const NavNode& at = nav.Nodes()[n];
            if ((mine.CentreX() - at.mX) * dir * scale < -(ThrowArc::kBlastX + 25))
            {
                return TaskStep::Do(Prim::MoveTo(at.mX, Gait::eRun));
            }
            s32 to = -1;
            for (s32 i = 0; i < at.mEdgeCount && to < 0; i++)
            {
                const NavEdge& e = nav.Edges()[at.mFirstEdge + i];
                const NavNode& next = nav.Nodes()[e.mTo];
                to = e.mKind == EdgeKind::eWalk && next.mHalf == at.mHalf && std::abs(next.mY - at.mY) * scale <= 10 && (next.mX - at.mX) * dir > 0 ? e.mTo : -1;
            }
            n = to;
        }
    }
    // (the blast, once it is onto the mine)
    if (++mWaits > 60)
    {
        return TaskStep::Failed("the Slog didn't run onto the mine");
    }
    return TaskStep::Do(Prim::Wait(5));
}

} // namespace BotAe
