#include "Goap.hpp"

namespace Bot::Goap {

static const s32 kDeep = 6; // search: actions down from the goal at most

// What the only action that gives the fact needs and has not yet, of what lasts; nothing when several give it
static std::vector<Fact> NeedsOfItsOnlyGiver(const State& start, const Fact& fact, const std::vector<Action>& actions, const std::function<bool(const Fact&)>& lasts)
{
    const auto gives = [&fact](const Action& action) { return std::find(action.mEffects.begin(), action.mEffects.end(), fact) != action.mEffects.end(); };
    std::vector<Fact> needs;
    if (std::count_if(actions.begin(), actions.end(), gives) == 1)
    {
        const Action& giver = *std::find_if(actions.begin(), actions.end(), gives);
        std::copy_if(giver.mPre.begin(), giver.mPre.end(), std::back_inserter(needs), [&](const Fact& need) { return !start.Has(need) && lasts(need); });
    }
    return needs;
}

Plan Planner::FindAPart(const State& start, const std::vector<Fact>& goal, const std::vector<Action>& actions, const std::function<bool(const Fact&)>& lasts, std::vector<Fact>& part)
{
    std::vector<Fact> parts;
    std::copy_if(goal.begin(), goal.end(), std::back_inserter(parts), [&start](const Fact& fact) { return !start.Has(fact); });
    for (s32 deep = 0; deep < kDeep && parts.size() == 1; deep++)
    {
        parts = NeedsOfItsOnlyGiver(start, parts[0], actions, lasts);
    }
    Plan best;
    for (const Fact& one : parts.size() > 1 ? parts : std::vector<Fact>())
    {
        const Plan plan = Find(start, {one}, actions);
        if (plan.mFound && (!best.mFound || plan.mCost < best.mCost))
        {
            best = plan;
            part = {one};
        }
    }
    return best;
}

} // namespace Bot::Goap
