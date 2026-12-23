#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// Enough quiet for what is left to say (all of it before the first word, a line and its answer after) is asked before
// going on towards it, so a walk out of the shadow is not begun at the wrong time.
std::optional<TaskStep> RecruitTask::HoldForTheSligBeforeTheFirstWord(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    TaskStep& step = talking.mStep;

    // Enough quiet for what is left to say: all of it before the first word, a line and its answer after.
    // Asked before going on towards it, so a walk out of the shadow is not begun at the wrong time.
    if (HoldForSlig(bot, *mud, mSaidHello ? QuietNeeded::kForALineAndItsAnswer : QuietNeeded::kForAHelloAndWhatFollows, mGo, mHeld, step))
    {
        return step;
    }
    return std::nullopt;
}

// A line and no more is coming (a sorry or a slap): its answer is waited for in the cover.
std::optional<TaskStep> RecruitTask::HoldInCoverForTheLineToBeSaid(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    TaskStep& step = talking.mStep;

    // (a line and no more: its answer is waited for in the cover)
    const bool sorryNext = mud->mLive && ((mud->mMood == MudMood::eUpset && (mSaidHello || mud->mState / 100 == 8) && mSorries < 3) || (mud->mMood == MudMood::eWired && mCalm));
    if (ZHoldForTalk(bot, *mud, 30, sorryNext, mGo, mZTalkFrom, mZTalkUntil, mZTalkHeld, step))
    {
        return step;
    }
    return std::nullopt;
}

// Goes on with the walk to where he talks from; a walk that failed ends the call.
std::optional<TaskStep> RecruitTask::WalkTheWayAlreadyBegunToTheMudokon(Talking& talking)
{
    Bot& bot = talking.mBot;
    const std::string& lastFailed = talking.mLastFailed;
    TaskStep& step = talking.mStep;

    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    return std::nullopt;
}

} // namespace Bot
