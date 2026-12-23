#include <cmath>
#include "../TaskBase.hpp"
#include "PickUp.hpp"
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

namespace Bot {

PickUpTask::~PickUpTask() = default;

TaskStep PickUpTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (mRocksBefore < 0)
    {
        mRocksBefore = world.mRocks;
    }
    if (world.mRocks > mRocksBefore)
    {
        // (and up again)
        return abe.mMove == Move::eCrouch && !(mBeside >= 0 && bot.Nav().Nodes()[mBeside].mLow) ? TaskStep::Do(Prim::Press(Btn::eUp)) : TaskStep::Done();
    }
    // AO: one under a low ceiling, where he can't stand to crouch over it: from the cell beside it, crouched and facing it,
    // with the action button (Abe::Motion_19_CrouchIdle picks up what lies a cell ahead of him). The Stock Yards' way back,
    // path 3: the rock of the sack by the Slog lies at 466,698 under the ledge's low end; rolled onto it, he pressed up to
    // stand again and again and never picked it up.
    const NavGraph& nav = bot.Nav();
    if (mBeside == -2)
    {
        mBeside = -1;
        if (!bot.IsAe() && mAt >= 0 && nav.Nodes()[mAt].mLow)
        {
            const NavNode& rock = nav.Nodes()[mAt];
            const s32 cell = NavGraph::GridStep(rock.mHalf);
            const s32 first = abe.mX < rock.mX ? -1 : 1;
            for (s32 k = 0; k < 2 && mBeside < 0; k++)
            {
                const s32 side = k == 0 ? first : -first;
                const s32 n = nav.NodeAt(rock.mX + side * cell, rock.mY, rock.mHalf, 12);
                if (n >= 0 && n != mAt && nav.Nodes()[n].mLine == rock.mLine && !nav.Nodes()[n].mHazard && std::abs(nav.Nodes()[n].mX - (rock.mX + side * cell)) <= cell / 2)
                {
                    mBeside = n;
                }
            }
        }
    }
    if (mBeside >= 0)
    {
        const NavNode& rock = nav.Nodes()[mAt];
        if (bot.AbeNode() != mBeside)
        {
            if (abe.mMove == Move::eCrouch && bot.AbeNode() == mAt)
            {
                // (on it already: off it to the cell beside, a crouched turn first if he faces the other way, then a roll)
                if (++mTries > 6)
                {
                    return TaskStep::Failed("the rock wasn't picked up");
                }
                return TaskStep::Do(Prim::Press(nav.Nodes()[mBeside].mX < rock.mX ? Btn::eLeft : Btn::eRight));
            }
            if (!mGo)
            {
                mGo = GoToNode(mBeside);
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
            if (bot.AbeNode() != mBeside)
            {
                return TaskStep::Failed("can't get to the rock");
            }
        }
        if (!abe.Settled() && abe.mMove != Move::eCrouch)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mMove != Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        if (++mTries > 8)
        {
            return TaskStep::Failed("the rock wasn't picked up");
        }
        const bool left = rock.mX < abe.mX;
        if (abe.mFacingLeft != left)
        {
            // (a crouched turn)
            return TaskStep::Do(Prim::Press(left ? Btn::eLeft : Btn::eRight));
        }
        return TaskStep::Do(Prim::Press(Btn::eAction));
    }
    if (bot.AbeNode() != mAt && abe.mMove != Move::eCrouch)
    {
        if (!mGo)
        {
            mGo = GoToNode(mAt);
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
        if (bot.AbeNode() != mAt)
        {
            return TaskStep::Failed("can't get to the rock");
        }
    }
    if (++mTries > 6)
    {
        return TaskStep::Failed("the rock wasn't picked up");
    }
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!abe.Settled())
    {
        mTries--;
        return TaskStep::Do(Prim::Wait(1));
    }
    return TaskStep::Do(Prim::Press(Btn::eDown));
}

} // namespace Bot
