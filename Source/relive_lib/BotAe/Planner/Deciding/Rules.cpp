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

// What Abe is to do next, and with which task: Bot::Replan asks the rules in turn, in this order.  The order is the behaviour: a rule that
// has an answer (a task is made, or he waits, or he is stuck) ends the call, one that has none lets the next look.
// What each is for: Planner/Deciding/<Rule>.cpp or <Phase>.cpp, over the rule.
bool Bot::Replan(BaseMap& map)
{
    struct Rule final
    {
        const char* mName;
        std::optional<bool> (Bot::*mAsk)(Replanning&);
    };
    static const Rule kRules[] = {
        // LookAtHimself: Notes what changed since the last look, and waits when he is not in a state to plan.
        // AE: in a side trip, remember how many Mudokons were rescued when he came in (gives no plan).
        {"NoteTheSideTripRescueCount", &Bot::NoteTheSideTripRescueCount},
        // Finds his cell on the map and notes the targets worth a grenade (fills know, abeNode).
        {"FindWhereHeIsAndNoteGrenadeTargets", &Bot::FindWhereHeIsAndNoteGrenadeTargets},
        // AE: loaded from a save made in a secret: act as if he had gone in by its bird portal.
        {"GoIntoTheSecretASaveBelongsTo", &Bot::GoIntoTheSecretASaveBelongsTo},
        // AE: the plan in hand is for a Mudokon of a secret given up on: drop it.
        {"ThinkAgainAboutAGivenUpSecret", &Bot::ThinkAgainAboutAGivenUpSecret},
        // AE: he is in a Paramite that no task has: chant out of it.
        {"ChantOutOfAParamiteNoTaskHas", &Bot::ChantOutOfAParamiteNoTaskHas},
        // AE: in a trance and what he is in is out of sight (on its way somewhere): look again shortly.
        {"WaitWhileTheThingHeIsInIsOnItsWay", &Bot::WaitWhileTheThingHeIsInIsOnItsWay},
        // AO: he is in a Slig that no task has: chant out of it.
        {"ChantOutOfASligNoTaskHas", &Bot::ChantOutOfASligNoTaskHas},
        // In the air, on a lift or in a door: wait and look again shortly, or give up (STUCK) when it takes too long.
        {"WaitToLandOrToComeOutOfADoor", &Bot::WaitToLandOrToComeOutOfADoor},
        // A mine has gone since the last look: throws that had only the mine to hit may work now.
        {"AllowThrowsAgainWhenAMineIsGone", &Bot::AllowThrowsAgainWhenAMineIsGone},
        // A switch tried for the sake of it has changed: do not try it again (unless a checkpoint put it back).
        {"NoteSwitchesThatChanged", &Bot::NoteSwitchesThatChanged},

        // WorkOutWhatCanBeDone: Builds the domain and the actions he can use, and lets given up goals have another try.
        // Builds the domain (what exists and what each action does) and the actions he can use now (fills domain, actions).
        {"BuildWhatCanBeDone", &Bot::BuildWhatCanBeDone},
        // Waits for the rocks held back for later to be put back (see RockReserve).
        {"WaitForTheRockReserve", &Bot::WaitForTheRockReserve},
        // AE: a Mudokon given up on is tried again when Mudokons were rescued on its screen.
        {"TryAGivenUpMudokonAgainWhenOthersWereRescuedNearIt", &Bot::TryAGivenUpMudokonAgainWhenOthersWereRescuedNearIt},
        // AE, Brewery: the first path's two angry workers are left once their rescue is spent (out by the way a run to the ending
        // takes); where none is left to go for but some could be with the rules eased, a few more tries (every 5,000 frames at
        // most) before the way out.
        {"SettleWhichBreweryMudokonsAreGivenUpOrTriedAgain", &Bot::SettleWhichBreweryMudokonsAreGivenUpOrTriedAgain},
        // AO: rescues that failed with ways ruled out: those ways allowed again and the rescues tried once more before leaving.
        {"TryTheFailedRescuesAgainBeforeLeaving", &Bot::TryTheFailedRescuesAgainBeforeLeaving},
        // AE: remember how many Mudokons are left on this path and the switches as they are, for a return later.
        {"NoteHowManyMudokonsAreLeftHere", &Bot::NoteHowManyMudokonsAreLeftHere},
        // AE, Barracks: a flying Slig was let out on his screen and the plan has one to take over: no Mudokon first (fills
        // flierFirst).
        {"LookForAFlyingSligLetOutOnHisScreen", &Bot::LookForAFlyingSligLetOutOnHisScreen},

        // ListTheGoals: What he could want, in the order it looks nearest.
        // Lists the Mudokons this run saves (or kills), the cheapest first (fills goals).
        {"ListTheMudokonsToSaveOrKill", &Bot::ListTheMudokonsToSaveOrKill},
        // AE, Barracks: ways banned for Sligs in the background open again once none is left on the screen.
        {"OpenTheBannedWaysAgainOnceNoBackgroundSligIsLeft", &Bot::OpenTheBannedWaysAgainOnceNoBackgroundSligIsLeft},
        // A Slig in the background on a screen where a task ran out of steps: burst it first, while that can be done.
        {"BurstTheBackgroundSligsFirst", &Bot::BurstTheBackgroundSligsFirst},
        // AE, Barracks: with a flying Slig to take over, the orb over a rescue portal is burst first.
        {"BurstTheOrbOverARescuePortalFirst", &Bot::BurstTheOrbOverARescuePortalFirst},
        // Estimates each goal and orders them nearest first (fills order, misses); a goal with no way is noted.
        {"PutTheGoalsInOrderOfHowNearTheyLook", &Bot::PutTheGoalsInOrderOfHowNearTheyLook},
        // AE, Barracks: of the Mudokons saved at one bird portal, not the higher one first when another lies well below (lifts
        // are ridden up).
        {"NotTheHigherMudokonOfAPortalWhenAnotherLiesFarBelow", &Bot::NotTheHigherMudokonOfAPortalWhenAnotherLiesFarBelow},

        // KeepOrDropThePlanInHand: The plan made before is kept while it still holds.
        // Keeps the plan in hand (fills best, wantedNow); a Mudokon that was left as it was for something else and is free now is
        // weighed again.
        {"KeepThePlanInHandUnlessAMudokonIsFreeNow", &Bot::KeepThePlanInHandUnlessAMudokonIsFreeNow},
        // Mudokons that came free are weighed first, while they are still to be got at.
        {"PutTheFreedMudokonsFirst", &Bot::PutTheFreedMudokonsFirst},
        // AE, Brewery: a kept way out that is not the path off the way worth the detour is thought out again.
        {"DropAWayOutThatIsNotThePathOffTheWay", &Bot::DropAWayOutThatIsNotThePathOffTheWay},
        // Notes what the plan in hand is for (fills bestGoal, bestGoalId, keptOn); a plan in hand empties the goal list.
        {"NoteWhatTheKeptPlanIs", &Bot::NoteWhatTheKeptPlanIs},

        // FindAWayOut: The ways out as things stand: with a bag of bones, riding, ending the game, a side trip.
        // Out of a path with a bag of bones he has none of, with them where that can be had.
        {"LookForABagOfBonesWayOut", &Bot::LookForABagOfBonesWayOut},
        // With the beast he rides about in this path: out on it if there is a way.
        {"LookForAWayOutRiding", &Bot::LookForAWayOutRiding},
        // With no way out on the beast yet: look into what is on foot first (fills lookFirst).
        {"DecideToLookRoundBeforeLeavingWithTheBeast", &Bot::DecideToLookRoundBeforeLeavingWithTheBeast},
        // AO: where the game ends comes before any way out.
        {"LookForTheEndOfTheGame", &Bot::LookForTheEndOfTheGame},
        // AE: a path off the way worth the detour before the way on, wherever he is in this path.
        {"LookForASideTripWayOut", &Bot::LookForASideTripWayOut},
        // Picks the way out: end the game, riding, bones, side trip, or none (fills leave, wayOut).
        {"ChooseTheWayOut", &Bot::ChooseTheWayOut},
        // No way out as things stand: look for one with Sligs taken over from a floor of the other size.
        {"TryTheWayOutWithSligsTakenOverFromOtherScales", &Bot::TryTheWayOutWithSligsTakenOverFromOtherScales},
        // AE: no way out after Abe was killed into giving something up: look for one with a lift called back by its lever.
        {"TryTheWayOutWithLiftsCalledBack", &Bot::TryTheWayOutWithLiftsCalledBack},

        // PrepareToWeighTheGoals: What the weighing of each goal needs to know.
        // AO: the goals one plan's Slig kills are weighed against, and the Sligs there are.
        {"FindTheGoalsOneSligsKillsAreWeighedAgainst", &Bot::FindTheGoalsOneSligsKillsAreWeighedAgainst},
        // AO: a save with no plan only for being further than a screen off: planned again with those Slig facings trusted.
        {"PlanAgainWithFarPairsOfSligsTrusted", &Bot::PlanAgainWithFarPairsOfSligsTrusted},
        // AE, Brewery: what a Mudokon is wanted for is had another way only by actions that have not failed yet.
        {"LeaveOutActionsThatFailedBefore", &Bot::LeaveOutActionsThatFailedBefore},

        // WeighTheGoals: Finds a plan for each goal in turn and takes the best.
        // For each goal, nearest first, up to three plans: find the plan and check it does not strand a rescue, waste a ring or
        // let Sligs out (to be cut again: see the top).
        {"WeighEachGoal", &Bot::WeighEachGoal},

        // AfterWeighing: What is added to or taken out of the plan found.
        // AE: the plan rides a lift, or leaves the blind Mudokons that are to be led down behind: a rescue that this plan would
        // put out of reach goes first, if the plan can still be done after it.
        {"RescueFirstWhatARideOrAnEscortWouldLeaveOutOfReach", &Bot::RescueFirstWhatARideOrAnEscortWouldLeaveOutOfReach},
        // AE, Barracks: the plan is a rescue by the secret's flying Slig: a door's errand that can be done goes before it (fills
        // secretBest).
        {"NoteWhenThePlanIsASecretsFlyingSligRescue", &Bot::NoteWhenThePlanIsASecretsFlyingSligRescue},
        // AO: out for a spirit ring for another path: got here, and back with it.
        {"FetchTheRingForAnotherPath", &Bot::FetchTheRingForAnotherPath},
        // AO: out for grenades for another path: on to a boom machine, stocked up there, and back with them.
        {"FetchGrenadesForAnotherPath", &Bot::FetchGrenadesForAnotherPath},
        // What a door of another path wants and can be set here is what he is in this path for: the switch is planned for, and
        // taken if cheaper than the plan found.
        {"SetTheSwitchADoorOfAnotherPathWants", &Bot::SetTheSwitchADoorOfAnotherPathWants},
        // AO: a Bell Song to learn here, nearer than the door's errand, goes first: the way out is by its bells.
        {"LearnTheBellSongFirst", &Bot::LearnTheBellSongFirst},
        // AO: the moving bombs a grenade can get at their stoppers are got first, one at a time, the cheapest first, where the
        // door's errand is still to come.
        {"BlowUpTheMovingBombsBeforeTheErrand", &Bot::BlowUpTheMovingBombsBeforeTheErrand},
        // AO: with a grenade in hand, a Slig asleep by a boom machine is killed first with one thrown from a floor above (it
        // never wakes, the machine is his then).
        {"KillTheSligAsleepByTheBoomMachineWithAGrenadeFirst", &Bot::KillTheSligAsleepByTheBoomMachineWithAGrenadeFirst},
        // While a switch that a door of this path wants is still to be set, the way out is not what he wants: he looks for a way
        // to the switch (fills errandOpen).
        {"NoteWhetherADoorsSwitchIsStillToBeSet", &Bot::NoteWhetherADoorsSwitchIsStillToBeSet},
        // Electric walls are on across a floor of Sligs they have not got yet: waiting for that comes first, whatever else there
        // is to do.
        {"LetTheElectricWallsGetTheSligsFirst", &Bot::LetTheElectricWallsGetTheSligsFirst},
        // No goal has a plan: take the way out (after stocking up grenades, rocks or a ring where it needs them), or explore a
        // switch (to be cut again: see the top).
        {"DecideTheWayOutOrExplore", &Bot::DecideTheWayOutOrExplore},

        // RememberTheDecision: Writes down what was decided.
        // Not trying a switch any more: exploring is over.
        {"StopExploringWhenTheGoalIsNotASwitch", &Bot::StopExploringWhenTheGoalIsNotASwitch},
        // A new goal (not the plan kept from before): remember it, its name, its facts, and since when.
        {"RememberTheGoalWhenItIsNew", &Bot::RememberTheGoalWhenItIsNew},
        // The power to go invisible is kept for a step ahead that wants him unseen, and chanted as late as can be (not in a path
        // with security orbs: there it is used where it is got).
        {"KeepTheInvisibilityForTheStepThatWantsHimUnseen", &Bot::KeepTheInvisibilityForTheStepThatWantsHimUnseen},
        // AE: in a path with orbs, invisibility is got and used at once when the step at hand wants him unseen; and levers one
        // flying Slig is to pull one after the other: the one that lets another flying Slig out is pulled last.
        {"PutTheLeverThatLetsAFlyingSligOutLast", &Bot::PutTheLeverThatLetsAFlyingSligOutLast},
        // A bone for Slogs is eaten in a couple of seconds: thrown just before the step that wants them fed, later by as many
        // steps as do nothing to where he is.
        {"ThrowTheBoneJustBeforeTheStepThatWantsTheSlogsFed", &Bot::ThrowTheBoneJustBeforeTheStepThatWantsTheSlogsFed},
        // AE, Brewery: a lever that has a Slig made is pulled after the farts the plan flies, where the plan can still be done
        // that way.
        {"PutTheBreweryLeversAfterTheFartsTheSligWalksInto", &Bot::PutTheBreweryLeversAfterTheFartsTheSligWalksInto},
        // AE, Brewery: at a Brew machine the plan farts from, a Brew left over goes on a Slig awake by where a drop lands (a drop
        // the walk will not take): added to the plan as a step.
        {"KillTheSligAwakeWhereAFartDropLands", &Bot::KillTheSligAwakeWhereAFartDropLands},
        // Writes down the plan's steps, its lift stops, and where the next two things to do are (what the walk and the tasks look
        // at).
        {"WriteDownThePlan", &Bot::WriteDownThePlan},
        // Takes the plan's first action (fills first); notes whether giving the goal up would leave something to do, and whether
        // the plan lost a flying Slig and cost Mudokons (then rewinds).
        {"NoteWhetherGivingTheGoalUpWouldLeaveSomething", &Bot::NoteWhetherGivingTheGoalUpWouldLeaveSomething},

        // StartTheTask: The first step of the plan becomes the task.
        // A new action begins: say the goal and the plan in the log and note when it began; hold back one of two goals that undo
        // each other (AO); give a goal up that was set out on too many times with no Mudokon saved (AE).
        {"NoteTheGoalBegunAndGiveUpGoalsSetOutOnTooOften", &Bot::NoteTheGoalBegunAndGiveUpGoalsSetOutOnTooOften},
        // In a Glukkon, and the next thing is Abe's to do: wait until he is himself again (the Glukkon's last errand may be the
        // end of it), then chant out of it.
        {"WaitUntilHeIsHimselfAgainWhenHeIsInAGlukkon", &Bot::WaitUntilHeIsHimselfAgainWhenHeIsInAGlukkon},
        // The old task goes; the secret's Mudokons are called and led first where he is in a secret, else the task for the plan's
        // first step is made.
        {"MakeTheTaskForTheFirstStep", &Bot::MakeTheTaskForTheFirstStep},
        // Crossings on foot that follow one another the same way along a floor are gone in one go, not a stop at each.
        {"JoinTheWalksThatFollowOneAnother", &Bot::JoinTheWalksThatFollowOneAnother},
        // With a crowd after him (three Fleeches, Paramites on the hunt) or a run of crossings that want him unseen: every
        // crossing that follows is gone in the same go (fills doing).
        {"JoinTheCrossingsWhenACrowdIsAfterHim", &Bot::JoinTheCrossingsWhenACrowdIsAfterHim},
        // Crossings that only take him to where wheels are worked together from: straight on to that, its task leads the Mudokons
        // there by the same way.
        {"GoStraightOnToWheelsWorkedTogether", &Bot::GoStraightOnToWheelsWorkedTogether},
        // AO: walks that lead into a zone that lets out a Slig to take over: straight on to the take-over, so that it is taken
        // over however soon the zone is set off.
        {"GoStraightOnToTheZoneThatLetsASligOut", &Bot::GoStraightOnToTheZoneThatLetsASligOut},
        // Notes the task as begun: its action, since when, whether it is optional.
        {"NoteTheTaskBegun", &Bot::NoteTheTaskBegun},
        // No task for the step (a switch that follows from others, a door a lock opens): wait for it, at the way out if that is
        // the next step.
        {"WaitWhenThereIsNoTask", &Bot::WaitWhenThereIsNoTask},
    };
    Replanning re{map};
    for (const Rule& rule : kRules)
    {
        if (const std::optional<bool> done = (this->*rule.mAsk)(re))
        {
            return *done;
        }
    }
    mLogicWaits = 0;
    return true;
}

} // namespace BotAe
