#include <cmath>
#include "../TaskBase.hpp"
#include "HealRing.hpp"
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

HealRingTask::~HealRingTask() = default;

TaskStep HealRingTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (world.mHealing)
    {
        bot.SetGoalStandFrames(0);
        bot.Log("he has the healing ring");
        return TaskStep::Done();
    }
    const Entity* mud = world.Find(mMud);
    if (!mud || mud->mGone)
    {
        bot.SetGoalStandFrames(0);
        return TaskStep::Failed("the ring giver isn't there");
    }
    // (saving them: he stands there for the hello and the ring, 150 frames: the walk to the cell is cleared for as long)
    bot.SetGoalStandFrames(bot.SavesMudokons() ? 150 : 0);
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
            bot.SetGoalStandFrames(0);
            return TaskStep::Failed("not at the cell on the ring giver's screen");
        }
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (it greets him first as he comes onto its screen, 60 frames on; then a hello of his: okay, and the ring)
    if (mWaits > 0)
    {
        mWaits--;
        return TaskStep::Do(Prim::Wait(1));
    }
    if (++mHellos > 5)
    {
        bot.SetGoalStandFrames(0);
        return TaskStep::Failed("no ring for a hello");
    }
    const bool left = mud->CentreX() < abe.mX;
    if (abe.mFacingLeft != left && std::abs(mud->CentreX() - abe.mX) > 10)
    {
        mHellos--;
        return TaskStep::Do(Prim::Face(left));
    }
    mWaits = 150;
    bot.Log("hello to the ring giver Mudokon#" + std::to_string(mMud));
    return TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
}

} // namespace Bot
