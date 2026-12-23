#pragma once

#include "Replanning.hpp"

namespace BotAe {

// What a part of WeighEachGoal says: nothing (the next part looks), or the end of this goal, or of all of them
enum class WeighingVerdict
{
    eSkipThisGoal,   // what is left of this goal is not looked at (a `continue`)
    eStopWeighing,   // no goal after this one is looked at (a `break`)
};

// One goal being weighed against the plan found so far: what the parts of WeighEachGoal find out about it, in turn.
struct Weighing final
{
    Replanning& mRe;
    const std::pair<s32, std::size_t>* mEntry;   // the goal: its place in the order

    const GoalSpec* mGoal{};   // the goal: its name, its facts (made by TakeTheNextGoal)
    Goap::Plan mPlan{};   // the plan for it (made by FindThePlanForTheGoal)
    std::map<u32, std::vector<Goap::Fact>>::iterator mGuessedWay{};   // its way by a guess, if it has no plan (made by PlanByTheGuessWhereTheGoalHasNoWay)
    bool mLeftNoPlan{};   // sparing the Sligs left it with no plan (made by SpareTheSligsOtherGoalsWantAlive)
    std::vector<Goap::Fact> mFacts{};   // what the plan is to make true (made by NotDownWhereThereIsNoComingBackUnlessTheWayBackIsPlanned)
    bool mByGuess{};   // the plan is by a guess (made by PlanWithTheWayOutWhereARescueLeavesNone)
    bool mFreedGoal{};   // the goal is a Mudokon that came free (made by NoteWhatThePlanDoesToTheRest)
    bool mGainsShrykull{};   // the plan gains the Shrykull's power (made by NoteWhatThePlanDoesToTheRest)
    bool mLetsOut{};   // the plan lets Sligs out (made by NoteWhatThePlanDoesToTheRest)
    bool mWastesRing{};   // the plan wastes a spirit ring (made by NoteWhatThePlanDoesToTheRest)
    std::vector<std::vector<Goap::Fact>> mOtherSaves{};   // the other rescues that have a plan (made by ListTheOtherRescuesThePlanMustNotStrand)
    std::vector<std::vector<Goap::Fact>> mOtherGuessed{};   // the other rescues that only a guess has a way to (made by ListTheOtherRescuesOnlyAGuessHasAWayTo)
    bool mStrandsSaves{};   // the plan strands another rescue (made by PutAPlanAfterTheOthersWhenItLeavesARescueWithNoWay)
    bool mLeavesAtHand{};   // the plan goes away from a rescue that is one step off (made by PutAPlanThatGoesAwayFromANearbySaveAfterTheOthers)
};

} // namespace BotAe
