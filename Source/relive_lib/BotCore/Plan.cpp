#include "Plan.hpp"
#include <algorithm>

namespace BotCore {

Never::Stopper Never::OfThing(const Bot::NavFeature& thing)
{
    Stopper stopper;
    stopper.mType = thing.mKind == Bot::FeatureKind::eWellLocal ? ReliveTypes::eWellLocal : thing.mKind == Bot::FeatureKind::eWellExpress ? ReliveTypes::eWellExpress : thing.mKind == Bot::FeatureKind::eLiftStop ? ReliveTypes::eLiftPoint : thing.mKind == Bot::FeatureKind::eDoor ? ReliveTypes::eDoor : ReliveTypes::eMine;
    stopper.mGuid = thing.mGuid;
    stopper.mTlv = thing.mGuid;
    stopper.mSwitch = thing.mSwitch;
    stopper.mCount = 1;
    return stopper;
}

Bot::Goap::Plan Plan::Make(const View& view, const Facts& goal, const Offers& offers, const std::vector<Never>& nevers) const
{
    std::vector<Bot::Goap::Action> actions = offers.ForSearch(view, nevers, true);
    Bot::Goap::Plan plan = Bot::Goap::Planner::Find(view.Now(), goal, actions);
    if (!plan.mFound && std::any_of(nevers.begin(), nevers.end(), [](const Never& never) { return !never.mBeyond.empty(); }))
    {
        // (not all of them can be done away with: he may get over those that are left)
        actions = offers.ForSearch(view, nevers, false);
        plan = Bot::Goap::Planner::Find(view.Now(), goal, actions);
    }
    // (a copy of an action made for a place is the action: its step is the offer it came from)
    for (s32& step : plan.mSteps)
    {
        step = actions[static_cast<std::size_t>(step)].mTag;
    }
    return plan;
}

} // namespace BotCore
