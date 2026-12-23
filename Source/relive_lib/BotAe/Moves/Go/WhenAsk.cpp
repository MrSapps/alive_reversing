#include "WhenAsk.hpp"
#include "../../Bot.hpp"

namespace BotAe {

// The stretch to the next rest from the next start: stand k frames as he is, then the line, then the goal at rest. The Oracle plays the chosen start.
Ask WhenAsk::Build(const RestLine& line) const
{
    Ask ask;
    ask.mLine = line.mSteps;
    ask.mStarts.mFirst = 0;
    ask.mStarts.mLast = 300;
    ask.mDone = line.mGoal;
    ask.mSafeAfter = 0;
    ask.mHorizon = 600;
    ask.mMaxTries = 64;
    ask.mPlay = true;
    ask.mWatchMudokons = true;
    return ask;
}

WhenAsk::Reply WhenAsk::Answered(const Answer& answer)
{
    mState = 0;
    if (answer.mVerdict == Verdict::eCantAsk)
    {
        return Reply::eCantAsk;
    }
    if (answer.mVerdict == Verdict::ePass)
    {
        return Reply::eGo;
    }
    mStops = std::to_string(answer.mStops.size()) + " tries stopped";
    return Reply::eNoWay;
}

WhenAsk::Reply WhenAsk::Poll(Bot& bot, const RestLine& line, s32 abeCell)
{
    if (mState == 0)
    {
        if (mClosedAt == abeCell)
        {
            return Reply::eNoWay;
        }
        if (!bot.MayAsk())
        {
            return Reply::eCantAsk;
        }
        mClosedAt = -2;
        mTicket = bot.QueueAsk(Build(line));
        mState = 1;
        return Reply::eAsking;
    }
    const Answer* answer = bot.AskAnswer(mTicket);
    if (!answer)
    {
        return Reply::eAsking;
    }
    const Reply reply = Answered(*answer);
    mClosedAt = reply == Reply::eNoWay ? abeCell : -2;
    return reply;
}

} // namespace BotAe
