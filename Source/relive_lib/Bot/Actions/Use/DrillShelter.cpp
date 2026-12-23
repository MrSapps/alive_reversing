#include <cmath>
#include "../TaskBase.hpp"
#include "DrillShelter.hpp"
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

DrillShelterTask::~DrillShelterTask() = default;

// (Fleeches after him near enough to come at him)
static bool FleechesAfterHim(Bot& bot)
{
    for (const RockAt& f : bot.GetWorld().mFleechesAwake)
    {
        if (f.mChasing && f.mHalf == bot.Abe().mHalfScale && std::abs(f.mX - bot.Abe().mX) <= 600 && std::abs(f.mY - bot.Abe().mY) <= 400)
        {
            return true;
        }
    }
    return false;
}

s32 DrillShelterTask::Find(Bot& bot)
{
    {
        return -1;
    }
}

TaskStep DrillShelterTask::Next(Bot& bot, const std::string& lastFailed)
{
    const AbeState& abe = bot.Abe();
    if (!mThere)
    {
        if (bot.AbeNode() == mNode && abe.Settled())
        {
            mThere = true;
            mGo.reset();
            bot.Log("in the corner at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " under the drill: crouched there for the Fleeches");
        }
        else
        {
            if (!mGo)
            {
                mGo = GoToNode(mNode);
                mGo->SetStayDown();
                mGo->SetHurry(true);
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
            if (bot.AbeNode() != mNode)
            {
                return TaskStep::Failed("couldn't get to the corner under the drill");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (abe.mMove != Move::eCrouch)
    {
        return abe.Settled() ? TaskStep::Do(Prim::Press(Btn::eDown)) : TaskStep::Do(Prim::Wait(1));
    }
    if (FleechesAfterHim(bot) && mWaits < 1500)
    {
        mWaits += 4;
        return TaskStep::Do(Prim::Wait(4));
    }
    bot.Log(mWaits >= 1500 ? "the Fleeches are still about: on all the same" : "no Fleech after him any more");
    return TaskStep::Done();
}

} // namespace Bot
