#include "Plan.hpp"

namespace BotCore {

Facts Plan::GoalsOf(const View& view, s32 exitIndex, bool savesMudokons)
{
    Facts goal;
    if (savesMudokons)
    {
        for (const Mudokon& mud : view.Mudokons())
        {
            if (mud.mAlive)
            {
                goal.push_back(Rescued(mud.mId));
            }
        }
    }
    if (exitIndex >= 0)
    {
        goal.push_back(Left(exitIndex));
    }
    return goal;
}

Bot::Goap::Plan Plan::Make(const View& view, const Facts& goal, const Offers& offers, const std::vector<Never>& nevers) const
{
    const std::vector<Bot::Goap::Action> actions = offers.ForSearch(view, nevers);
    Bot::Goap::Plan plan = Bot::Goap::Planner::Find(view.Now(), goal, actions);
    // (a copy of an action made for a place is the action: its step is the offer it came from)
    for (s32& step : plan.mSteps)
    {
        step = actions[static_cast<std::size_t>(step)].mTag;
    }
    return plan;
}

} // namespace BotCore
