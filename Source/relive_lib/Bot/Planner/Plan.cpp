#include "Plan.hpp"
#include "../Actions/Mudokons/Lead.hpp"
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

// The plan still does what it is for in that order
static bool Holds(const WorldView& view, const Facts& goal, const std::vector<Bot::Goap::Action>& actions, const std::vector<s32>& steps)
{
    Bot::Goap::State state = view.Now();
    for (const s32 step : steps)
    {
        const Bot::Goap::Action& action = actions[static_cast<std::size_t>(step)];
        if (!Bot::Goap::Planner::Can(state, action))
        {
            return false;
        }
        Bot::Goap::Planner::InputToPerform(state, action);
    }
    return state.HasAll(goal);
}

// That edge of a way brings him to the cell, or along its floor past it (a run, a jump along the floor)
static bool GoesPast(const Bot::NavGraph& map, s32 edge, Cell cell)
{
    const auto node = [&map](Cell at) -> const Bot::NavNode& { return map.Nodes()[static_cast<std::size_t>(at)]; };
    const Bot::NavEdge& way = map.Edges()[static_cast<std::size_t>(edge)];
    const Bot::NavNode& from = node(way.mFrom);
    const Bot::NavNode& to = node(way.mTo);
    const bool along = from.mY == to.mY && from.mHalf == to.mHalf && from.mY == node(cell).mY && from.mHalf == node(cell).mHalf;
    return way.mTo == cell || (along && node(cell).mX >= std::min(from.mX, to.mX) && node(cell).mX <= std::max(from.mX, to.mX));
}

static bool HisWayTo(const Action& action, Place& place)
{
    return action.WhoDoes().mKind == Who::Kind::eAbe && action.Destination(place) && place.mKind == PlaceKind::eLeverStand;
}

// He sets out for one lever or lock, and what the plan wants of another later lies on that very way: it is done as he comes by it, where the plan holds that way round too. The search
// knows no better: a way is a step whatever its length
static void ByTheWayFirst(const WorldView& view, const Facts& goal, const PossibleActions& offers, const std::vector<Bot::Goap::Action>& actions, std::vector<s32>& steps)
{
    const auto offer = [&](std::size_t i) -> const Action& { return *offers.All()[static_cast<std::size_t>(actions[static_cast<std::size_t>(steps[i])].mTag)]; };
    Place first;
    if (steps.size() < 4 || !HisWayTo(offer(0), first)) // search: two ways and what he does at the end of each
    {
        return;
    }
    const std::vector<Cell> cells = Lead::CellsByWay(view, first);
    const std::vector<s32> way = cells.empty() ? std::vector<s32>() : view.WayEdges(view.CellOf(Who::Abe()), cells[0], true);
    const auto comesBy = [&](const Place& place) {
        const std::vector<Cell> its = view.CellsOf(place);
        const auto at = std::find_if(way.begin(), way.end(), [&](s32 edge) { return std::any_of(its.begin(), its.end(), [&](Cell cell) { return GoesPast(view.Map(), edge, cell); }); });
        return at - way.begin();
    };
    std::ptrdiff_t nearest = static_cast<std::ptrdiff_t>(way.size());
    std::vector<s32> best = steps;
    for (std::size_t i = 2; i + 1 < steps.size(); i++)
    {
        Place place;
        std::vector<s32> other = steps;
        std::rotate(other.begin(), other.begin() + static_cast<std::ptrdiff_t>(i), other.begin() + static_cast<std::ptrdiff_t>(i) + 2);
        if (HisWayTo(offer(i), place) && place.mId != first.mId && comesBy(place) < nearest && Holds(view, goal, actions, other))
        {
            nearest = comesBy(place);
            best = other;
        }
    }
    steps = best;
}

// What lasts only a while is spent last: such an action is moved back to stand directly before the first step that does not hold without it. The search knows no better: a way is a
// step whatever its length, and to it the power he chants with at one end of the path is still his at the other
static void WhatLapsesLast(const WorldView& view, const Facts& goal, const PossibleActions& offers, const std::vector<Bot::Goap::Action>& actions, std::vector<s32>& steps)
{
    const auto lapses = [&](std::size_t i) { return offers.All()[static_cast<std::size_t>(actions[static_cast<std::size_t>(steps[i])].mTag)]->Lapses(); };
    for (std::size_t i = steps.size(); i-- > 0;)
    {
        for (std::size_t at = i; lapses(at) && at + 1 < steps.size(); at++)
        {
            std::vector<s32> later = steps;
            std::swap(later[at], later[at + 1]);
            if (!Holds(view, goal, actions, later))
            {
                break;
            }
            steps = later;
        }
    }
}

static const s32 kStatesFurther = 60000; // search: a bound on the second search, where the first gave up

Bot::Goap::Plan Plan::Make(const WorldView& view, const Facts& goal, const PossibleActions& offers, const std::vector<Never>& nevers) const
{
    std::vector<Bot::Goap::Action> actions = offers.ForSearch(view, nevers, true);
    Bot::Goap::Plan plan = Bot::Goap::Planner::Find(view.Now(), goal, actions);
    if (!plan.mFound && std::any_of(nevers.begin(), nevers.end(), [](const Never& never) { return !never.mBeyond.empty(); }))
    {
        // (not all of them can be done away with: he may get over those that are left)
        actions = offers.ForSearch(view, nevers, false);
        plan = Bot::Goap::Planner::Find(view.Now(), goal, actions);
    }
    // (the search stopped at its bound, it did not come to an end: that is no "there is none". Further before anything he has learned is let go for it)
    if (!plan.mFound && plan.mGaveUp)
    {
        plan = Bot::Goap::Planner::Find(view.Now(), goal, actions, kStatesFurther);
    }
    Facts wanted = goal;
    if (!plan.mFound && plan.mGaveUp)
    {
        // (a door that waits for four wheels, each a long way of its own: one of them, then the plan is made again)
        Bot::Goap::Plan part = Bot::Goap::Planner::FindAPart(view.Now(), goal, actions, [](const Fact& fact) { return KindOf(fact) != FactKind::eIn; }, wanted);
        plan = part.mFound ? part : plan;
    }
    ByTheWayFirst(view, wanted, offers, actions, plan.mSteps);
    WhatLapsesLast(view, wanted, offers, actions, plan.mSteps);
    // (a copy of an action made for a place is the action: its step is the offer it came from)
    for (s32& step : plan.mSteps)
    {
        step = actions[static_cast<std::size_t>(step)].mTag;
    }
    return plan;
}

} // namespace BotCore
