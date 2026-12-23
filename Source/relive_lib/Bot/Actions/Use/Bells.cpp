#include <cmath>
#include "../TaskBase.hpp"
#include "Bells.hpp"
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

BellsTask::~BellsTask() = default;

TaskStep BellsTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const Entity* lock = world.Find(mLock);
    if (!lock || world.Switch(lock->mSwitch) != 0)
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
                return TaskStep::Failed("not at the cell the bells are rung from");
            }
        }
        mThere = true;
    }
    const World::ChimeAt* chime = nullptr;
    for (const World::ChimeAt& at : world.mChimes)
    {
        if (std::abs(at.mX - lock->mX1) <= 60 && std::abs(at.mY - lock->mY1) <= 80)
        {
            chime = &at;
        }
    }
    if (++mWaits > 1500)
    {
        return TaskStep::Failed("the bells didn't open");
    }
    if (!chime)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    // (that came in before the song was learned: no notes count, ChimeLock::DoNote)
    if (!chime->mKnowsSong)
    {
        return TaskStep::Failed("the bells came in before their song was learned");
    }
    if (!chime->mPossessed)
    {
        if (mRung)
        {
            return TaskStep::Do(Prim::Wait(5));
        }
        if (++mChants > 12)
        {
            return TaskStep::Failed("the bells weren't taken over");
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    if (!mRung)
    {
        mRung = true;
        mRing = chime->mRing;
        bot.Log("in the bells: their code, " + std::to_string(mRing.size()) + " notes");
    }
    // (a note held for the time the ball takes to get to the bell and back, ChimeLock::UpdateBall: a press counts once
    // however long it is held, and only two notes wait their turn)
    if (!mRing.empty())
    {
        const u32 note = mRing.front();
        mRing.erase(mRing.begin());
        return TaskStep::Do(Prim::Wait(25, note));
    }
    return TaskStep::Do(Prim::Wait(30));
}

} // namespace Bot
