#include <cmath>
#include "../TaskBase.hpp"
#include "ZoneSlog.hpp"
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

ZoneSlogTask::~ZoneSlogTask() = default;

TaskStep ZoneSlogTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* slog = nullptr;
    for (const Entity& e : world.mAoSlogsAsleep)
    {
        slog = e.mId == mSlog ? &e : slog;
    }
    if (!slog || mFrom < 0 || mFrom >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such Slog");
    }
    if (slog->mGone)
    {
        bot.Log("the grenade got Slog#" + std::to_string(mSlog));
        return TaskStep::Done();
    }
    const bool left = slog->CentreX() < nav.Nodes()[mFrom].mX;
    if (mPhase == 0)
    {
        if (world.mRocks <= 0)
        {
            return TaskStep::Failed("no grenade");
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
        if (bot.AbeNode() != mFrom)
        {
            if (abe.mMove == Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            mGo = GoToNode(mFrom);
            return Next(bot, "");
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mFacingLeft != left)
        {
            return TaskStep::Do(abe.mMove == Move::eCrouch ? Prim::Press(Btn::eUp) : Prim::Face(left));
        }
        if (abe.mMove != Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        mPhase = 1;
        bot.Log("a grenade for Slog#" + std::to_string(mSlog) + " asleep at " + std::to_string(slog->CentreX()) + ": held " + std::to_string(mCook) + " frames from " +
                std::to_string(abe.mX) + ", rolled at it, and a roll away");
        return TaskStep::Do(Prim::Wait(mCook, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow | (left ? Btn::eLeft : Btn::eRight)));
    }
    if (mPhase == 2)
    {
        // (from his knees: the way away held turns him and rolls him, measured 40 frames to 150 off)
        mPhase = 3;
        return TaskStep::Do(Prim::Wait(40, left ? Btn::eRight : Btn::eLeft));
    }
    if (++mWait < 30)
    {
        return TaskStep::Do(Prim::Wait(4));
    }
    bot.Log("the grenade did not get Slog#" + std::to_string(mSlog));
    return TaskStep::Failed("the grenade missed the Slog");
}

} // namespace Bot
