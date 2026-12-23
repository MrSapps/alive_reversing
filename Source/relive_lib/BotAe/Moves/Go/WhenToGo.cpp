#include "../GoTo.hpp"
#include "../../Bot.hpp"
#include "WhenAsk.hpp"

namespace BotAe {

// Something can reach him on the way to the next place he can stand safe: the game says from which frame the way there is safe. A way no
// line can hold (RestLine::Askable), a way nothing threatens, a bot that does not play: the older rules behind this one decide.
std::optional<TaskStep> GoToTask::WhenToGo(Going& going)
{
    Bot& bot = going.mBot;
    if (going.mPath.empty() || !bot.MayAsk())
    {
        return std::nullopt;
    }
    const WorldView view(bot);
    const RestLine line = RestLine::ToNextRest(view, going.mPath, 0);
    if (!line.mAskable || !line.ThreatenedOn(view))
    {
        return std::nullopt;
    }
    switch (mWhen.Poll(bot, line, going.mCur))
    {
        case WhenAsk::Reply::eAsking:
        case WhenAsk::Reply::eGo:
            return TaskStep::Do(Prim::Wait(1));
        case WhenAsk::Reply::eNoWay:
            return TaskStep::Failed(mWhen.Stops(), FailWhy::eNoWindow);
        case WhenAsk::Reply::eCantAsk:
            break;
    }
    return std::nullopt;
}

} // namespace BotAe
