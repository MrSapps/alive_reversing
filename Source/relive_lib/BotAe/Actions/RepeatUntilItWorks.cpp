#include "Action.hpp"

namespace BotAe {

std::string RepeatUntilItWorks::WhatToSayWhenThereIsNoWay() const
{
    return "can't get where it is done from";
}

std::string RepeatUntilItWorks::WhatToSayWhenItBegins(const WorldView&) const
{
    return std::string();
}

Step RepeatUntilItWorks::Next(ActionContext& context)
{
    const WorldView& world = context.World();
    if (world.AreTrue(ExpectedResult(world)))
    {
        return Step::Done(); // seen in the game, not assumed
    }
    // Where it is done from: on the cell, and settled there, or else walk (and look again)
    const Facts needs = Preconditions(world);
    for (const Fact& need : needs)
    {
        if (world.IsTrue(need) && world.Abe().Settled())
        {
            continue;
        }
        const Step walked = context.WalkTo(mWalk, needs, 0);
        if (!walked.IsDone())
        {
            return walked;
        }
        if (!world.IsTrue(need))
        {
            return Step::Failed(FailWhy::eOther, WhatToSayWhenThereIsNoWay());
        }
    }
    if (mInputsGiven >= InputsBeforeGivingUp())
    {
        return Step::Failed(FailWhy::eOther, WhatToSayWhenItDoesNotWork());
    }
    if (mInputsGiven == 0)
    {
        const std::string begins = WhatToSayWhenItBegins(world);
        if (!begins.empty())
        {
            context.Log(begins);
        }
    }
    mInputsGiven++;
    return Step::Play(InputToRepeat(world));
}

} // namespace BotAe
