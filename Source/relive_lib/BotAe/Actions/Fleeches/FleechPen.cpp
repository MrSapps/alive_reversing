#include <cmath>
#include "../TaskBase.hpp"
#include "FleechPen.hpp"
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

FleechPenTask::~FleechPenTask() = default;

TaskStep FleechPenTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lever = world.Find(mLever);
    if (!lever)
    {
        return TaskStep::Failed("no such entity");
    }
    if (++mFrames > 3000)
    {
        return TaskStep::Failed("shutting the Fleeches in took too long");
    }
    if (mGate < 0 && !Domain::FleechPen(nav, world, *lever, &mGate, &mOpen, &mShut, &mGroup))
    {
        return TaskStep::Failed("no gate to shut the Fleeches in behind");
    }
    const NavFeature& gate = nav.Input().mFeatures[mGate];
    const s32 gx = (gate.mX1 + gate.mX2) / 2;
    const NavNode& open = nav.Nodes()[mOpen];
    const NavNode& shut = nav.Nodes()[mShut];
    const s32 cell = NavGraph::GridStep(gate.mHalf);
    const bool beyondRight = open.mX > gx;
    switch (mPhase)
    {
        case 0:
        {
            if (!mUse)
            {
                // (from the side he is off to: they come down where they hang, and that is by the lever)
                mUse = std::make_unique<UseTask>(mLever, 1);
                mUse->FixSide(beyondRight ? 1 : -1);
            }
            // (pulled, and on his feet again: off, without what else the pull might be waited out for)
            const bool pulled = world.Switch(lever->mSwitch, true) != 0 && bot.Abe().Settled();
            const TaskStep step = pulled ? TaskStep::Done() : mUse->Next(bot, lastFailed);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            mUse.reset();
            mPhase = 1;
            mGo = GoToNode(mOpen);
            bot.Log("the lever is pulled and its Fleeches are awake: to the switch at " + std::to_string(open.mX) + "," + std::to_string(open.mY) + " that opens the gate at " + std::to_string(gx));
            return TaskStep::Do(Prim::Wait(1));
        }
        case 1:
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
            mPhase = 2;
            mWaits = 0;
            // (a cell off it toward the gate, so that they come down beyond him)
            const s32 near = nav.NodeAt(open.mX + (beyondRight ? -cell : cell), open.mY, open.mHalf, 12);
            if (near >= 0 && std::abs(nav.Nodes()[near].mX - gx) > cell / 2)
            {
                mGo = GoToNode(near);
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        case 2:
        {
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            s32 seen = 0;
            bool all = true;
            for (const RockAt& f : world.mFleechesAwake)
            {
                if (f.mHalf != gate.mHalf || std::abs(f.mX - gx) > 600 || std::abs(f.mY - gate.mY2) > 300)
                {
                    continue;
                }
                seen++;
                all = all && (beyondRight ? f.mX > gx : f.mX < gx);
            }
            if (seen == 0 ? ++mWaits < 120 : (!all && ++mWaits < 400))
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log(std::to_string(seen) + " Fleeches about, " + (all ? "all" : "not all") + " beyond the gate at " + std::to_string(gx) + ": back through it over the switch at " + std::to_string(shut.mX));
            mPhase = 3;
            // (two cells past the switch that shuts it)
            const s32 past = nav.NodeAt(shut.mX + (beyondRight ? -2 * cell : 2 * cell), shut.mY, shut.mHalf, 12);
            mGo = GoToNode(past >= 0 ? past : mShut);
            return TaskStep::Do(Prim::Wait(1));
        }
        default:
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
            bool in = world.Switch(gate.mSwitch, true) == 0;
            for (const RockAt& f : world.mFleechesAwake)
            {
                if (f.mHalf == gate.mHalf && std::abs(f.mX - gx) <= 600 && std::abs(f.mY - gate.mY2) <= 300)
                {
                    in = in && (beyondRight ? f.mX > gx : f.mX < gx);
                }
            }
            bot.Log(in ? "the gate is shut on the Fleeches" : "the Fleeches are not all behind the gate");
            for (u32 id : mGroup)
            {
                if (in)
                {
                    bot.FleechKilled(id);
                }
            }
            return TaskStep::Done();
        }
    }
}

} // namespace BotAe
