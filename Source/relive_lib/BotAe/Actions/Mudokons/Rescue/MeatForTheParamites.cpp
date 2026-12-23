#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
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

#include "Rescuing.hpp"

namespace BotAe {

// AO, saving them: the rescue the pack was fed for is done: noted, they are at their meat for a while.
std::optional<TaskStep> RescueTask::NoteThatThePackHasBeenFed(Rescuing& r)
{
    Bot& bot = r.mBot;

    // (AO, saving them: the rescue the pack was fed for is done: noted, they are at their meat for a while)
    if (mPackFed && !mPackNoted && mPackRescuedAt >= 0 && bot.GetWorld().mRescued > mPackRescuedAt)
    {
        mPackNoted = true;
        bot.NotePackFed();
    }
    return std::nullopt;
}

// AO: the meat for the Paramites of the level he chants from, once begun, is played out first.
std::optional<TaskStep> RescueTask::FinishFeedingThePackMeat(Rescuing& r)
{
    Bot& bot = r.mBot;

    // (AO: the meat for the Paramites of the level he chants from, once begun: played out first, PackMeatStep)
    if (mPackPhase > 0 && mPackBy >= 0)
    {
        const TaskStep fed = PackMeatStep(bot, mPackBy);
        if (fed.mKind == TaskStep::Kind::ePrim)
        {
            return fed;
        }
    }
    return std::nullopt;
}

// AO: the same for the meat taken from a sack.
std::optional<TaskStep> RescueTask::FinishFeedingThePackFromTheSack(Rescuing& r)
{
    Bot& bot = r.mBot;

    if (mSackPhase > 0 && mPackBy >= 0)
    {
        const TaskStep fed = PackSackStep(bot, mPackBy);
        if (fed.mKind == TaskStep::Kind::ePrim)
        {
            return fed;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
