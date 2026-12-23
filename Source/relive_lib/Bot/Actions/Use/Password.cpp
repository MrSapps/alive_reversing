#include <cmath>
#include "../TaskBase.hpp"
#include "Password.hpp"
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

PasswordTask::~PasswordTask() = default;

TaskStep PasswordTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* sentry = world.Find(mSentry);
    if (!sentry || sentry->mGone)
    {
        return TaskStep::Done();
    }
    if (!mThere)
    {
        if (bot.AbeNode() != mAt)
        {
            if (!mGo)
            {
                mGo = GoToNode(mAt);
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
            if (bot.AbeNode() != mAt)
            {
                return TaskStep::Failed("not at the cell the password is said from");
            }
        }
        mThere = true;
    }
    const World::SentryAt* live = nullptr;
    for (const World::SentryAt& at : world.mSentries)
    {
        if (at.mHalf == sentry->mHalf && std::abs(at.mX - sentry->CentreX()) <= 60 && std::abs(at.mY - sentry->mY2) <= 40)
        {
            live = &at;
        }
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (word by word, each once he is still again)
    if (!mSay.empty())
    {
        const u32 word = mSay.front();
        mSay.erase(mSay.begin());
        return TaskStep::Do(Prim::Wait(3, word));
    }
    if (++mWaits > 1500)
    {
        return TaskStep::Failed("the sentry didn't take the password");
    }
    if (live && live->mListens && (!mSaid || mHeard))
    {
        if (++mTries > 4)
        {
            return TaskStep::Failed("the sentry wouldn't take the password");
        }
        bot.Log("the sentry listens: the password, " + std::to_string(live->mSay.size()) + " words");
        mSay = live->mSay;
        mSaid = true;
        mHeard = false;
        return Next(bot, lastFailed);
    }
    mHeard = mHeard || (mSaid && live && !live->mListens);
    return TaskStep::Do(Prim::Wait(2));
}

} // namespace Bot
