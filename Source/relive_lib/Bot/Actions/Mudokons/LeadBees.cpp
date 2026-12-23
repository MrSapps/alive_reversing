#include <cmath>
#include "../TaskBase.hpp"
#include "LeadBees.hpp"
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

LeadBeesTask::~LeadBeesTask() = default;

TaskStep LeadBeesTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const Entity* honey = world.Find(mHoney);
    if (!honey || world.Switch(honey->mSwitch) != 0)
    {
        return TaskStep::Done();
    }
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
            mGo.reset();
            return TaskStep::Failed("can't get past the beast");
        }
    }
    // (there: for the bees to come by it and set upon it)
    if (world.mBeesAfter.empty() && ++mWaits > 60)
    {
        return TaskStep::Failed("the bees aren't after him to lead");
    }
    if (++mWaits > 300)
    {
        return TaskStep::Failed("the bees didn't take to the beast");
    }
    return TaskStep::Do(Prim::Wait(2));
}

} // namespace Bot
