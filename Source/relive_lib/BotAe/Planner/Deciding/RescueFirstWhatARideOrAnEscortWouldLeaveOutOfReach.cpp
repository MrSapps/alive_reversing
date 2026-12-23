#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AE: the plan rides a lift, or leaves the blind Mudokons that are to be led down behind: a rescue that this plan
// would put out of reach goes first, if the plan can still be done after it.
std::optional<bool> Bot::RescueFirstWhatARideOrAnEscortWouldLeaveOutOfReach(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<GoalSpec>& goals = re.mGoals;
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;
    const bool& wayOut = re.mWayOut;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    const bool& keptOn = re.mKeptOn;
    const bool& onlyWhatWasUsed = re.mOnlyWhatWasUsed;

    // (AE, with every Mudokon to save: a plan that rides the mine car, after which others that can be had now can't: one of
    // those first, the cheapest whose plan leaves this one to be had after it, and the way out. The car goes on one way, and
    // where it is left is where it is ridden on from. The Mines' path 5: the car up to 3937,200 for #16000 left #9000, #10005
    // and #10006 by the portal of 3312 for good: "Bring all 3 blind Mudokons to the bird portal and chant ... Take the mine car
    // up the wall and across the ceiling, then up".)
    bool rides = false;
    for (const s32 k : mIsAe && SavesMudokons() && !keptOn && best.mFound && bestGoalId.Is(GoalKind::eSaveMud) ? best.mSteps : NoneOf<s32>())
    {
        rides = rides || domain.mSteps[actions[static_cast<std::size_t>(k)].mTag].mKind == StepKind::eRide;
    }
    // (the Brewery: so too a plan without the blind Mudokons gathered to be led down over the Slogs' floors, while they
    // can be: his way down there goes off ledges he can't get back up. Zulag 7: #13009 at the bottom was gone for first,
    // and #1000, #3003 and #11000 were left up top for good, Domain's BlindSlogEscorts.)
    bool escortLeft = false;
    if (!rides && mIsAe && SavesMudokons() && mWorld.mBrewery && !keptOn && best.mFound && bestGoalId.Is(GoalKind::eSaveMud))
    {
        for (const Goap::Action& a : actions)
        {
            escortLeft = escortLeft || domain.mSteps[a.mTag].mKind == StepKind::eBlindEscort;
        }
        for (const s32 k : escortLeft ? best.mSteps : NoneOf<s32>())
        {
            escortLeft = escortLeft && domain.mSteps[actions[static_cast<std::size_t>(k)].mTag].mKind != StepKind::eBlindEscort;
        }
    }
    if (rides || escortLeft)
    {
        const Goap::State after = Goap::Planner::Apply(domain.mStart, best, actions);
        Goap::Plan first;
        std::string firstGoal;
        GoalId firstGoalId;
        std::vector<Goap::Fact> firstFacts;
        for (const auto& entry : order)
        {
            const auto& goal = goals[entry.second];
            if (goal.first == bestGoal || Domain::WantedAsItIs(domain.mStart, goal.second[0], actions, true, nullptr, onlyWhatWasUsed) || Goap::Planner::Find(after, goal.second, actions).mFound)
            {
                continue;
            }
            const Goap::Plan plan = Goap::Planner::Find(domain.mStart, goal.second, actions);
            if (!plan.mFound || plan.mSteps.empty() || (first.mFound && plan.mCost >= first.mCost))
            {
                continue;
            }
            const Goap::State then = Goap::Planner::Apply(domain.mStart, plan, actions);
            if (!Goap::Planner::Find(then, bestFacts, actions).mFound || (wayOut && !Goap::Planner::Find(then, {{Key::kExited, 1}}, actions).mFound))
            {
                continue;
            }
            first = plan;
            firstGoal = goal.first;
            firstGoalId = goal.mId;
            firstFacts = goal.second;
        }
        if (first.mFound)
        {
            Log(firstGoal + " first: the " + (rides ? "ride" : "plan") + " for " + bestGoal + " leaves it out of reach");
            best = first;
            bestGoal = firstGoal;
            bestGoalId = firstGoalId;
            bestFacts = firstFacts;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
