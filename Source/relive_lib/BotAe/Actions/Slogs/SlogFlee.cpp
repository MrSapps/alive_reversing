#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "SlogFlee.hpp"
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

TaskStep SlogFleeTask::Next(Bot& bot, const std::string& lastFailed)
{
    const AbeState& abe = bot.Abe();
    // Into the well at the refuge, and done once out of it on his feet
    if (mWellEdge >= 0)
    {
        if (mInWell)
        {
            const s32 at = bot.AbeNode();
            if (abe.Settled() && abe.mOnGround && at >= 0 && at != mRefuge)
            {
                return TaskStep::Done();
            }
            if (++mHeld > 400)
            {
                return TaskStep::Failed("not out of the well");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        if (bot.AbeNode() == mRefuge && abe.Settled())
        {
            mInWell = true;
            mHeld = 0;
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
    }
    // At a run, the way held from the air on, until the way off is a couple of cells ahead: the rest is the
    // pilot's (which would walk a stretch this short from a standstill)
    const s32 ahead = mLeft ? abe.mX - mFromX : mFromX - abe.mX;
    // A teleporter a foot switch sets off: run over, not stopped on. It takes him from wherever he is by then, and
    // the stop is what the Slog catches him in (the Mudanchee trial: stopped a cell short of the plate out of a
    // run that looks every other cell, a step to the plate, and bitten there).
    if (mThrough < 0)
    {
        mThrough = 0;
        const NavGraph& nav = bot.Nav();
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mTo != mRefuge || e.mKind != EdgeKind::eTeleport || std::abs(nav.Nodes()[e.mFrom].mX - mFromX) > 2)
            {
                continue;
            }
            const NavNode& plate = nav.Nodes()[e.mFrom];
            for (const Entity& thing : bot.GetWorld().mEntities)
            {
                if (thing.mKind == EntityKind::eFootSwitch && thing.mHalf == plate.mHalf && plate.mX >= thing.mX1 && plate.mX <= thing.mX2 && std::abs(thing.mY2 - plate.mY) <= 30)
                {
                    mThrough = 1;
                }
            }
        }
    }
    if (mThrough == 1 && !mGo)
    {
        const NavNode& there = bot.Nav().Nodes()[mRefuge];
        const bool taken = std::abs(abe.mY - there.mY) <= 30 && std::abs(abe.mX - there.mX) <= 40;
        // (the run kept up until it has: some 13 frames after the switch, measured, and what he arrives in is what
        // he was in)
        if (!taken && ahead > -150 && ++mHeld < 260)
        {
            return TaskStep::Do(Prim::Wait(1, (mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
        }
        if (taken)
        {
            // (still at a run there: what comes next goes on from it. A stop would cost what the run over the
            // plate saved.)
            return TaskStep::Done();
        }
        // (past it and still here: the old way, back to the plate)
        mThrough = 0;
    }
    // (a running jump at a ledge: from the run he is in, as soon as he is on his feet and running the way of it,
    // when the take-off is ahead. Stopped where its run-up begins and off again from a stand, the Slogs had him:
    // Zulag 8's second pen, down off the ledge of 1187,620 as they leapt and caught at 1312, the stop.)
    if (!mGo && mJumpEdge >= 0 && !mJumped && mJumpEdge < static_cast<s32>(bot.Nav().Edges().size()))
    {
        const NavEdge& jump = bot.Nav().Edges()[mJumpEdge];
        const s32 toTakeoff = jump.mLeft ? abe.mX - jump.mX : jump.mX - abe.mX;
        // (over plain floor all the way to the take-off: no drill, nothing low to roll under, no hazard. Bonewerkz'
        // ender path 14: the run from the Slogs to the jump at 1187 goes under a drill and a roll, which the way
        // there takes care of, and the jump's own run went into the drill.)
        bool plain = true;
        {
            const NavGraph& nav = bot.Nav();
            const s32 cell = NavGraph::GridStep(abe.mHalfScale);
            for (s32 x = abe.mX; plain && (jump.mLeft ? x >= jump.mX : x <= jump.mX); x += jump.mLeft ? -cell : cell)
            {
                const s32 n = nav.NodeAt(x, abe.mY, abe.mHalfScale, 12);
                plain = n >= 0 && nav.Nodes()[n].mSweep < 0 && nav.Nodes()[n].mSweepHigh < 0 && !nav.Nodes()[n].mHazard && !nav.Nodes()[n].mLow;
            }
        }
        if (plain && abe.mOnGround && abe.mFacingLeft == jump.mLeft && JumpsFromRun(abe.mMove, toTakeoff))
        {
            mJumped = true;
            bot.Log("the running jump at the ledge from the run");
            return TaskStep::Do(Prim::RunJump(jump.mX, jump.mLeft));
        }
    }
    // (a run looks at what is held every other cell, and with nothing held there slides two cells to a stop: so
    // let go once the look four cells short is past, for the one two cells short. Measured: let go a frame after
    // that one he ran on to the next and stood two cells too far.)
    if (!mGo && !mJumped && (!abe.mOnGround || ahead > 88) && ++mHeld < 200)
    {
        return TaskStep::Do(Prim::Wait(abe.mOnGround ? std::max(1, std::min(8, (ahead - 88) / 7)) : 1, (mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
    }
    if (!mGo && !mJumped && abe.mMove == Move::eRun && ++mHeld < 260)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (!mGo)
    {
        const s32 refuge = mRefuge;
        mGo = std::make_unique<GoToTask>("off the Slog's floor", [refuge](s32 n)
                                         { return n == refuge; });
        mGo->SetHurry(true);
    }
    const TaskStep step = mGo->Next(bot, lastFailed);
    // (there with a well to go into: that is next, above)
    if (mWellEdge >= 0 && step.mKind == TaskStep::Kind::eDone)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return step;
}

bool SlogFleeTask::JumpsFromRun(Move move, s32 toTakeoff)
{
    return move == Move::eRun && toTakeoff > 0;
}

} // namespace BotAe
