#include <cmath>
#include "../TaskBase.hpp"
#include "SwapFloors.hpp"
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

SwapFloorsTask::~SwapFloorsTask() = default;

TaskStep SwapFloorsTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const World& world = bot.GetWorld();
    if (mEdge < 0 || mEdge >= static_cast<s32>(nav.Edges().size()))
    {
        return TaskStep::Failed("no jump to the hoist under the Slig's ledge");
    }
    const NavEdge& jump = nav.Edges()[static_cast<std::size_t>(mEdge)];
    const NavNode& top = nav.Nodes()[static_cast<std::size_t>(jump.mTo)];
    const SligAt* slig = nullptr;
    for (const SligAt& at : world.mSligs)
    {
        slig = at.mId == mSlig && !at.mPossessed ? &at : slig;
    }
    // (seen lower than its ledge: off its end and falling, or down)
    const bool down = slig && slig->mY > top.mY + 20;
    const s32 cur = bot.AbeNode();
    // (hung from the hoist under the ledge's end, not from one on the way there)
    if (abe.mMove == Move::eHang && std::abs(abe.mX - top.mX) <= 12 && std::abs(abe.mY - top.mY) <= 30)
    {
        if (!mHung)
        {
            mHung = true;
            mWaits = 0;
            bot.Log("hangs under the end of the ledge of Slig#" + std::to_string(mSlig) + " at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " until it has walked off it");
        }
        if (down)
        {
            if (mUps++ == 0)
            {
                bot.Log("Slig#" + std::to_string(mSlig) + " is off its ledge at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + ": up onto it");
            }
            return TaskStep::Do(Prim::Press(Btn::eUp, 12));
        }
        // (it never went: up all the same, and something else. Let go of, he falls into whatever the hoist is over.)
        if (++mWaits > kHangFrames)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp, 12));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (!abe.Settled() && !mGo && !mWay)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mWaits > kHangFrames)
    {
        return TaskStep::Failed("Slig#" + std::to_string(mSlig) + " never walked off its ledge");
    }
    const bool onLedge = cur >= 0 && nav.Nodes()[static_cast<std::size_t>(cur)].mLine == top.mLine;
    if (onLedge && down)
    {
        bot.Log("floors swapped: on the ledge at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " with Slig#" + std::to_string(mSlig) + " down at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY));
        return TaskStep::Done();
    }
    if (mHung && onLedge)
    {
        // (up on the ledge with it: it came back, or was never seen to go)
        return TaskStep::Failed("up on the ledge with Slig#" + std::to_string(mSlig) + " not seen down");
    }
    // (down already, and he not on its ledge: nothing left to swap, the way to the ledge is the take-over's own)
    if (down)
    {
        bot.Log("Slig#" + std::to_string(mSlig) + " is off its ledge already, at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + ": no swap");
        return TaskStep::Done();
    }
    mHung = false;
    const s32 start = StartOf(nav, mEdge);
    // (the way there as the take-over's own way to its cell is gone: past the Sligs of the screens on it by their beats)
    if (mWay && cur != start)
    {
        const TaskStep step = mWay->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
    }
    mWay.reset();
    if (cur != start)
    {
        if (!mGo)
        {
            mGo = GoToNode(start);
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step) || step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    mGo.reset();
    if (abe.mFacingLeft != jump.mLeft)
    {
        return TaskStep::Do(Prim::Face(jump.mLeft));
    }
    if (++mJumps > 4)
    {
        return TaskStep::Failed("the jump at the hoist under the ledge of Slig#" + std::to_string(mSlig) + " never caught it");
    }
    return TaskStep::Do(Prim::RunJump(jump.mX, jump.mLeft));
}

s32 SwapFloorsTask::StartOf(const NavGraph& nav, s32 edge)
{
    // A full run short of the take-off on the jump's floor, or as far back as that floor goes
    const NavEdge& jump = nav.Edges()[static_cast<std::size_t>(edge)];
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(jump.mFrom)];
    const s32 dir = jump.mLeft ? -1 : 1;
    const s32 cell = NavGraph::GridStep(from.mHalf);
    for (s32 back = 3; back >= 1; back--)
    {
        const s32 at = nav.NodeAt(jump.mX - dir * back * cell, from.mY, from.mHalf, 8);
        if (at >= 0 && nav.Nodes()[static_cast<std::size_t>(at)].mLine == from.mLine && !nav.Nodes()[static_cast<std::size_t>(at)].mHazard && (jump.mX - nav.Nodes()[static_cast<std::size_t>(at)].mX) * dir >= (jump.mX - from.mX) * dir)
        {
            return at;
        }
    }
    return jump.mFrom;
}

} // namespace BotAe
