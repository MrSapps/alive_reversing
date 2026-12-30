#pragma once

#include "../../Types.hpp"
#include "StepKinds.hpp"
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

// Goal oriented action planning: a world of facts, actions with what they need and what they change, and a search
// for the cheapest list of actions that makes the goal true. Knows nothing about the games.
namespace Bot::Goap {

struct Fact final
{
    u32 mKey = 0;
    s32 mValue = 0;

    bool operator==(const Fact& rhs) const
    {
        return mKey == rhs.mKey && mValue == rhs.mValue;
    }
};

// A fact (or any value) put in a list unless it is in it already: whether it was put in
template <class T>
inline bool AddOnce(std::vector<T>& list, const typename std::vector<T>::value_type& value)
{
    if (std::find(list.begin(), list.end(), value) != list.end())
    {
        return false;
    }
    list.push_back(value);
    return true;
}

// Fact values by key, kept in key order so two equal states are equal memory. A key that isn't there is 0.
class State final
{
public:
    s32 Get(u32 key) const;
    void Set(u32 key, s32 value);
    bool Has(const Fact& fact) const
    {
        return Get(fact.mKey) == fact.mValue;
    }
    bool HasAll(const std::vector<Fact>& facts) const;
    bool operator==(const State& rhs) const
    {
        return mFacts == rhs.mFacts;
    }
    bool operator<(const State& rhs) const;
    const std::vector<Fact>& Facts() const
    {
        return mFacts;
    }

private:
    std::vector<Fact> mFacts;
};

struct Action final
{
    std::string mName;
    std::vector<Fact> mPre;
    std::vector<Fact> mEffects;
    s32 mCost = 1;
    // 0: none. Of two such actions next to each other in a plan that can be done either way round, the one of the lower key first
    // (a flying Slig's errands: the nearer lever first, as it is not flown back for)
    s32 mOrderKey = 0;
    // What it uses up of something that is counted (rocks): the fact's key and how many. It needs at least that
    // many and leaves that many less. Key 0: nothing.
    Fact mSpend;
    // Whatever the maker of the action wants to find it by
    s32 mTag = 0;
};

struct Plan final
{
    bool mFound = false;
    // Indices into the actions, in the order to do them
    std::vector<s32> mSteps;
    s32 mCost = 0;
    // When there's none: the goal facts nothing can make true, or why the search gave up
    std::string mMiss;
    // (the search ran out of states: mMiss says so first)
    bool mGaveUp = false;
    s32 mExpanded = 0;
    // When the search gave up: the facts that differ most between the states it had found (fact, in how many of them it holds): what multiplies them
    std::vector<std::pair<Fact, s32>> mVarying;
    s32 mStatesFound = 0;
};

class Planner final
{
public:
    // The cheapest plan from start to a state with every goal fact. Actions that can't help the goal are left out
    // of the search, and equal-cost plans come out the same way every time.
    // That holds for plans found within a few hundred states. A longer one is found by going for what looks nearest
    // the goal, and can cost somewhat more than the cheapest.
    static Plan Find(const State& start, const std::vector<Fact>& goal, const std::vector<Action>& actions, s32 maxExpanded = 5000);
    static Plan FindUnordered(const State& start, const std::vector<Fact>& goal, const std::vector<Action>& actions, s32 maxExpanded);
    // Where the search for the whole goal gives up: what its last steps need is taken one by one (as long as one action alone gives a thing, on to what that one needs, until it needs
    // several), and the plan is for the one that costs least. lasts: whether a fact, once made, stays (where somebody is does not: it is no part to begin with). None: not found
    static Plan FindAPart(const State& start, const std::vector<Fact>& goal, const std::vector<Action>& actions, const std::function<bool(const Fact&)>& lasts, std::vector<Fact>& part);
    // Whether an action can be done in a state, and the state it leaves
    static bool Can(const State& state, const Action& action);
    static void InputToPerform(State& state, const Action& action);
    // The actions that make a fact what the goal needs it to be, directly or through another action's needs (not those that only make it something else)
    static std::vector<bool> Relevant(const std::vector<Fact>& goal, const std::vector<Action>& actions);
};

} // namespace Bot::Goap
