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
#include "Weighing.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// For each goal, nearest first, up to three plans: find the plan and check it does not strand a rescue, waste a ring
// or let Sligs out (to be cut again: see the top).
std::optional<bool> Bot::WeighEachGoal(Replanning& re)
{
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;

    for (const auto& entry : order)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<WeighingVerdict> (Bot::*mAsk)(Replanning&, Weighing&);
        };
        static const Part kParts[] = {
            // Three goals have plans: the rest are not looked at.
            {"StopWhenThreeGoalsHavePlans", &Bot::StopWhenThreeGoalsHavePlans},
            // The goal to weigh next, nearest first.
            {"TakeTheNextGoal", &Bot::TakeTheNextGoal},
            // AE, killing them: not while its death would take a sad Mudokon's hand with it.
            {"SkipAKillWhoseDeathWouldBeHeardByASadMudokon", &Bot::SkipAKillWhoseDeathWouldBeHeardByASadMudokon},
            // Something else has a use for this Mudokon as it is (its rescue sets a switch, or it is a hand for wheels): it is
            // left for that.
            {"SkipAMudokonSomethingElseNeedsAsItIs", &Bot::SkipAMudokonSomethingElseNeedsAsItIs},
            // Looks for the plan that makes the goal true.
            {"FindThePlanForTheGoal", &Bot::FindThePlanForTheGoal},
            // AO, saving them: a goal with no plan and a guessed way: planned by the guess, after any plan of its own.
            {"PlanByTheGuessWhereTheGoalHasNoWay", &Bot::PlanByTheGuessWhereTheGoalHasNoWay},
            // AO, saving them: the plan is made again so that it does not kill Sligs that other goals need alive.
            {"SpareTheSligsOtherGoalsWantAlive", &Bot::SpareTheSligsOtherGoalsWantAlive},
            // AE, saving them, where the search gave up after 5,000 states: looked for again in 200,000, not again for a while if
            // that failed too.
            {"SearchLongerWhereTheFirstSearchGaveUp", &Bot::SearchLongerWhereTheFirstSearchGaveUp},
            // AE, saving them: a plan that goes down where there is no coming back from is made again with the way back in its
            // goal.
            {"NotDownWhereThereIsNoComingBackUnlessTheWayBackIsPlanned", &Bot::NotDownWhereThereIsNoComingBackUnlessTheWayBackIsPlanned},
            // AE, saving them: with a Slog loose, a rescue that leaves no way out is planned again with the Slog seen to first.
            {"SeeToTheLooseSlogBeforeARescueThatLeavesNoWayOut", &Bot::SeeToTheLooseSlogBeforeARescueThatLeavesNoWayOut},
            // A rescue that leaves him with no way out is planned again with the way out in its goal, so that what the way out
            // needs is done on the way.
            {"PlanWithTheWayOutWhereARescueLeavesNone", &Bot::PlanWithTheWayOutWhereARescueLeavesNone},
            // Notes what the plan does: the goal came free, gains the Shrykull's power, lets Sligs out, wastes a spirit ring.
            {"NoteWhatThePlanDoesToTheRest", &Bot::NoteWhatThePlanDoesToTheRest},
            // AO, saving them: the other rescues that have a plan, which this plan must not leave with no way to them.
            {"ListTheOtherRescuesThePlanMustNotStrand", &Bot::ListTheOtherRescuesThePlanMustNotStrand},
            // AO, saving them: the rescues planned only by a guess.
            {"ListTheOtherRescuesOnlyAGuessHasAWayTo", &Bot::ListTheOtherRescuesOnlyAGuessHasAWayTo},
            // AO, saving them: a plan after which another rescue has no way to it comes after every plan that strands nothing.
            {"PutAPlanAfterTheOthersWhenItLeavesARescueWithNoWay", &Bot::PutAPlanAfterTheOthersWhenItLeavesARescueWithNoWay},
            // AO, saving them: the same where it is the way a guessed rescue starts by that is gone.
            {"PutAPlanAfterTheOthersWhenItLeavesAGuessedWayWithNoWay", &Bot::PutAPlanAfterTheOthersWhenItLeavesAGuessedWayWithNoWay},
            // AO, saving them: the same where the plan kills a Slig and another rescue's plan is gone after it.
            {"PutAPlanThatKillsASligAfterTheOthersWhenItLeavesARescueWithNoPlan", &Bot::PutAPlanThatKillsASligAfterTheOthersWhenItLeavesARescueWithNoPlan},
            // AO, saving them: a plan that goes one way only, away from a rescue that is one step from here, comes after the
            // plans that do not.
            {"PutAPlanThatGoesAwayFromANearbySaveAfterTheOthers", &Bot::PutAPlanThatGoesAwayFromANearbySaveAfterTheOthers},
            // The plan becomes the best so far if it comes before it (by what it does to the rest, then by its cost); with no
            // plan, the log says why not.
            {"TakeThePlanIfItIsTheBestSoFarOrSayWhyThereIsNone", &Bot::TakeThePlanIfItIsTheBestSoFarOrSayWhyThereIsNone},
        };
        Weighing weighing{re, &entry};
        bool stop = false;
        for (const Part& part : kParts)
        {
            const std::optional<WeighingVerdict> verdict = (this->*part.mAsk)(re, weighing);
            if (verdict)
            {
                stop = *verdict == WeighingVerdict::eStopWeighing;
                break;
            }
        }
        if (stop)
        {
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

