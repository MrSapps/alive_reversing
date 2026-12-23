#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

namespace BotAe {

// In an ambush that is over (given up, or the Slig has been and gone): the task is done.
std::optional<TaskStep> ClearSligTask::FinishWhenTheSligToTakeOverIsDoneWith(Clearing& clearing)
{
    if (mGaveUp || mCleared >= 1)
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

// To where he chants from first: out of the flying mine's reach and off the Slig's floor.
std::optional<TaskStep> ClearSligTask::GoToWhereToChantFromFirst(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;
    const AbeState& abe = bot.Abe();

    // (to where he chants from first: out of the flying mine's reach and off the Slig's floor. The chant wakes a Slig
    // asleep, and the one of the Barracks' path 5, 25 from him on his floor at 1987, turned and shot him before he had
    // it; the walkthrough chants from the raised platform over it.)
    if (mPhase == Phase::eTheTaskItself && mBackNode >= 0)
    {
        if (++mBackFrames > 900)
        {
            return TaskStep::Failed("never got to where to take the Slig over from");
        }
        if (!mGo && mBackFrames == 1)
        {
            mGo = GoToNode(mBackNode);
            mGo->NoBombSlig();
        }
        TaskStep go;
        if (!RunGo(mGo, bot, lastFailed, go))
        {
            return go;
        }
        if (go.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Failed("no way to where to take the Slig over from: " + go.mWhy, go);
        }
        if (abe.mMove != Move::eIdle)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        bot.Log("at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", out of the flying mine's reach and off the Slig's floor: the chant");
        mBackNode = -1;
    }
    return std::nullopt;
}

// There: the chant begins.
std::optional<TaskStep> ClearSligTask::BeginTheChantOfAnAmbush(Clearing& clearing)
{
    if (mPhase == Phase::eTheTaskItself)
    {
        mPhase = Phase::eChanting;
        mFrames = 0;
    }
    return std::nullopt;
}

} // namespace BotAe
