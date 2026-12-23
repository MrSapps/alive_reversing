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

#include "Weighing.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace Bot {

// The plan becomes the best so far if it comes before it (by what it does to the rest, then by its cost); with no
// plan, the log says why not.
std::optional<WeighingVerdict> Bot::TakeThePlanIfItIsTheBestSoFarOrSayWhyThereIsNone(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::string& misses = re.mMisses;
    const bool& wayOut = re.mWayOut;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    bool& missedSave = re.mMissedSave;
    s32& plansFound = re.mPlansFound;
    bool& tookFreed = re.mTookFreed;
    bool& bestLetsOut = re.mBestLetsOut;
    bool& bestWastesRing = re.mBestWastesRing;
    bool& bestGainsShrykull = re.mBestGainsShrykull;
    bool& bestStrandsSaves = re.mBestStrandsSaves;
    bool& bestLeavesAtHand = re.mBestLeavesAtHand;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    std::vector<Goap::Fact>& facts = weighing.mFacts;
    const bool& byGuess = weighing.mByGuess;
    const bool& freedGoal = weighing.mFreedGoal;
    const bool& gainsShrykull = weighing.mGainsShrykull;
    const bool& letsOut = weighing.mLetsOut;
    const bool& wastesRing = weighing.mWastesRing;
    bool& strandsSaves = weighing.mStrandsSaves;
    const bool& leavesAtHand = weighing.mLeavesAtHand;

    if (plan.mFound && !plan.mSteps.empty() &&
        (!best.mFound || SaveGoalBefore({strandsSaves, leavesAtHand, wastesRing, gainsShrykull, letsOut, freedGoal, plan.mCost},
                                        {
                                            bestStrandsSaves, bestLeavesAtHand, bestWastesRing, bestGainsShrykull, bestLetsOut, tookFreed, best.mCost})))
    {
        if (wayOut && !byGuess && !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kExited, 1}}, actions).mFound)
        {
            misses += goal.first + ": the way out needs it as it is; ";
            missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
            // (saving them: say what the way out then lacks)
            if (SavesMudokons())
            {
                const Goap::State after = Goap::Planner::Apply(domain.mStart, plan, actions);
                std::string steps;
                for (const s32 k : plan.mSteps)
                {
                    steps += (steps.empty() ? "" : ", ") + actions[static_cast<std::size_t>(k)].mName;
                }
                Log(goal.first + ": no way out after " + std::to_string(plan.mSteps.size()) + " steps: " + Goap::Planner::Find(after, {{Key::kExited, 1}}, actions).mMiss +
                    (" [" + steps + "] frontier:" + FrontierDiag(after, actions)));
            }
            return WeighingVerdict::eSkipThisGoal;
        }
        best = plan;
        bestGoal = goal.first;
        bestGoalId = goal.mId;
        bestFacts = facts;
        tookFreed = freedGoal;
        bestLetsOut = letsOut;
        bestWastesRing = wastesRing;
        bestGainsShrykull = gainsShrykull;
        bestStrandsSaves = strandsSaves;
        bestLeavesAtHand = leavesAtHand;
        // (one that strands other saves does not count towards the plans looked for: the looking goes on past it)
        plansFound += strandsSaves || leavesAtHand ? 0 : 1;
    }
    else if (!plan.mFound)
    {
        misses += goal.first + ": " + plan.mMiss + "; ";
        missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
    }
    return std::nullopt;
}

} // namespace Bot
