#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "RunJumpUpAndRunOff.hpp"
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

namespace Bot {

TaskStep RunOffTask::Next(Bot& bot, const std::string&)
{
    const AbeState& abe = bot.Abe();
    if (mFromY < 0)
    {
        mFromY = abe.mY;
    }
    mOff = mOff || !abe.mOnGround || std::abs(abe.mY - mFromY) > 20;
    if (mOff)
    {
        return abe.Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
    }
    if ((mFrames += 2) > 90)
    {
        return TaskStep::Failed("never got off the floor");
    }
    return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
}

TaskStep RunJumpUpTask::Next(Bot& bot, const std::string&)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mEdge < 0 || mEdge >= static_cast<s32>(nav.Edges().size()))
    {
        return TaskStep::Failed("no such running jump");
    }
    const NavEdge& e = nav.Edges()[static_cast<std::size_t>(mEdge)];
    if (mPhase == 0)
    {
        mPhase = 1;
        // (the Slog's flight reflex held off for the run: Bot::MakeSlogFlee, while the running jump's Prim is on. 300 frames: the
        // run is a screen or three)
        bot.SlogRun(abe.mFrame + 300);
        bot.Log("off at a run to " + std::to_string(e.mX) + " and up to " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + ", the Slog behind him");
        return TaskStep::Do(Prim::RunJump(e.mX, e.mLeft));
    }
    bot.SlogRun(0);
    if (bot.AbeNode() == e.mTo && abe.Settled() && abe.mMove == Move::eIdle)
    {
        return TaskStep::Done();
    }
    if (abe.mMove == Move::eHang)
    {
        return TaskStep::Do(Prim::Wait(6, Btn::eUp));
    }
    if (!abe.mOnGround || !abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return TaskStep::Failed("the running jump did not take him up onto the ledge");
}

} // namespace Bot
