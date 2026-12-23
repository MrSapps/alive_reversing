#include <cmath>
#include "../TaskBase.hpp"
#include "DrawSlogs.hpp"
#include "../../Moves/GoTo.hpp"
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

DrawSlogsTask::~DrawSlogsTask() = default;

TaskStep DrawSlogsTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const Entity* slog = world.Find(mSlog);
    if (!slog)
    {
        return TaskStep::Failed("no such Slog");
    }
    if (world.SlogsOut(*slog))
    {
        return TaskStep::Done();
    }
    if (bot.AbeNode() != mStand || !bot.Abe().Settled())
    {
        if (!mGo)
        {
            const s32 stand = mStand;
            mGo = std::make_unique<GoToTask>("to where the Slogs see him", [stand](s32 n)
                                             { return n == stand; });
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mGo.reset();
    }
    if (mWaits == 0)
    {
        bot.Log("over the Slogs at " + std::to_string(slog->mInputs[2]) + ".." + std::to_string(slog->mInputs[3]) + ": here until they are after him");
    }
    if (mWaits++ > 900)
    {
        return TaskStep::Failed("the Slogs did not come after him");
    }
    // (what sets a Slog on him from where it waits: him within a few steps on its floor, a noise, or his voice on
    // its screen, and the voice is the one that reaches it from up here. Slog.cpp, Brain_1_Idle.)
    if (bot.Abe().Settled() && bot.Abe().mMove == Move::eIdle)
    {
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace Bot
