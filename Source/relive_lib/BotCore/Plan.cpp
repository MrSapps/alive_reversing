#include "Plan.hpp"

namespace BotCore {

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
