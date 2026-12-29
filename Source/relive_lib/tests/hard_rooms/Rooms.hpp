#pragma once
// Shared by the tests of this folder: a view filled by hand over a small map, what is offered in it and what is planned.
#include "../BotTestsShared.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Planner/Plan.hpp"
#include "Bot/World/WorldView.hpp"
#include <string>

inline BotCore::Mudokon MudokonAt(u32 id, BotCore::Cell cell)
{
    BotCore::Mudokon mud;
    mud.mId = id;
    mud.mCell = cell;
    mud.mTalkCells = {cell};
    return mud;
}

// The offers of one action's Find
template <class T>
BotCore::PossibleActions OffersOf(const BotCore::WorldView& view)
{
    BotCore::PossibleActions offers;
    T::Find(view, offers);
    return offers;
}

// The texts of a plan's steps, one after the other; "no plan" when there is none. without: the actions that have no line from where he stands (the Runner drops them)
inline std::string PlanText(const BotCore::WorldView& view, const BotCore::Fact& goal, const std::vector<std::string>& without = {}, const std::vector<BotCore::Never>& nevers = {})
{
    BotCore::PossibleActions offers;
    BotCore::FindAll(view, offers);
    for (const std::string& text : without)
    {
        offers.Drop(text);
    }
    const Goap::Plan plan = BotCore::Plan().Make(view, {goal}, offers, nevers);
    std::string text = plan.mFound ? "" : "no plan";
    for (const s32 step : plan.mSteps)
    {
        text += (text.empty() ? "" : " > ") + offers.All()[static_cast<std::size_t>(step)]->Text();
    }
    return text;
}

// No start of that action passes and nothing it names changes
inline BotCore::Never NeverOf(const std::string& action)
{
    BotCore::Never never;
    never.mAction = action;
    return never;
}

inline bool HasFact(const BotCore::Facts& facts, const BotCore::Fact& fact)
{
    return std::find(facts.begin(), facts.end(), fact) != facts.end();
}
