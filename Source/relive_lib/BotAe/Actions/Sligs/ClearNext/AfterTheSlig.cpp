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

// The Slig is gone (burst or dead): back in Abe once he has come round; the task is done, or fails if what it was for
// is not done yet.
std::optional<TaskStep> ClearSligTask::BeBackInAbeWhenTheSligIsGone(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();

    if (mPhase == Phase::eInTheSlig)
    {
        // It is gone: back in Abe, when he has come round
        if (abe.mMove != Move::eIdle && ++mFrames < 700)
        {
            return TaskStep::Do(Prim::Wait(10));
        }
        mPhase = Phase::eTheTaskItself;
        mCleared++;
        mRaid = false;
        // (one gone with the lever it was to pull not pulled yet: not done, the plan's next steps need that lever. The Rupture
        // Farms return's path 18 from the Stock Yards: ground up by the saw of 6667 on its way to lever 84, the take-over was
        // taken for done, and he went back and forth between paths 18 and 19 to the end.)
        // (AE: and one gone with the mine it was walked onto still there: the same)
        // (AO, saving them: and one gone with the Slig it was to shoot still about: the same. Scrabania's path 1: walked off the
        // ledge of 3487,317 it went down the pit past the floor of 696; "done", and the hoist down onto the beat of Slig#2005, alive,
        // was the way out, a23.)
        const std::string undone = mAmbush ? Undone(world, !bot.IsAe() && bot.SavesMudokons()) : std::string();
        if (!undone.empty())
        {
            return TaskStep::Failed("the Slig was gone before it " + undone, FailWhy::eOther);
        }
        if (mAmbush)
        {
            bot.Log(mMine ? "the Slig is gone, into the flying mine or burst" : "the Slig that woke is gone");
            return TaskStep::Done();
        }
        mInner = mMake();
        bot.Log("the Slig watching " + mInner->Name() + " is gone");
        return Next(bot, "");
    }
    return std::nullopt;
}

// A sortie is under way: out of the watching Slig's sight beside the thing, out to it while the Slig is off the
// screen, and back.
std::optional<TaskStep> ClearSligTask::GoOnWithTheSortieToTheThing(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;
    const Entity*& entity = clearing.mEntity;
    const s32& x = clearing.mX;
    const s32& y = clearing.mY;

    if (mSortie > 0 && mSortie < 5 && mPhase == Phase::eTheTaskItself && !mAmbush)
    {
        return Sortie(bot, lastFailed, x, y, entity->mHalf);
    }
    return std::nullopt;
}

} // namespace BotAe
