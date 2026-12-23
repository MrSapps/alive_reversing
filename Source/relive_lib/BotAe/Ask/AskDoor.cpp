#include "AskDoor.hpp"
#include "../Bot.hpp"

namespace BotAe {

Ask AskDoor::Build(const Prim& move) const
{
    Ask ask;
    ask.mLine.push_back({move, false});
    ask.mLine.push_back({Prim::Wait(kLineWait), true});
    ask.mStarts.mFirst = 0;
    ask.mStarts.mLast = kLastStart;
    ask.mDone.mKind = Goal::Kind::eLineEnd;
    ask.mSafeAfter = 0;
    ask.mHorizon = 300;
    ask.mMaxTries = 64;
    ask.mWatchMudokons = true;
    return ask;
}

AskDoor::Reply AskDoor::Answered(const Answer& answer)
{
    mState = 0;
    if (answer.mVerdict == Verdict::eCantAsk)
    {
        return Reply::eCannot;
    }
    if (answer.mVerdict != Verdict::ePass)
    {
        return Reply::eNoWay;
    }
    mWait = answer.mStart;
    mState = 2;
    return mWait > 0 ? Reply::eWait : Reply::eGo;
}

AskDoor::Reply AskDoor::Poll(Bot& bot, const Prim& move)
{
    if (mState == 2)
    {
        mWait--;
        mState = mWait > 0 ? 2 : 0;
        return mWait > 0 ? Reply::eWait : Reply::eGo;
    }
    if (mState == 0)
    {
        if (!bot.MayAsk())
        {
            return Reply::eCannot;
        }
        mTicket = bot.QueueAsk(Build(move));
        mState = 1;
        return Reply::eWait;
    }
    const Answer* answer = bot.AskAnswer(mTicket);
    return answer ? Answered(*answer) : Reply::eWait;
}

} // namespace BotAe
