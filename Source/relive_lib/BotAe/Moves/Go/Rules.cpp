#include "../GoTo.hpp"

namespace BotAe {

// The rules of GoToTask::Next, in the order they run.  The order is the behaviour: a rule that has a step ends the call,
// one that has none lets the next look.  What each is for: Moves/Go/<Rule>.cpp or <Phase>.cpp, over the rule.
const GoToTask::Rule GoToTask::kRules[] = {
    // KeepGoingWithWhatWasBegun: What an earlier step began goes on first, before anything looks at the world.
    // He began a climb down off a ledge and its floor in one go: keep the down button held until he is on the floor below.
    {"KeepClimbingDown", &GoToTask::KeepClimbingDown},
    // He began a climb up two ledges in one go: keep the up button held until he hangs from the upper ledge.
    {"KeepClimbingUp", &GoToTask::KeepClimbingUp},
    // AO: the walk ran on into the jump through the portal, so this step is over: the portal is the next step.
    {"FinishAfterRunningOnToThePortal", &GoToTask::FinishAfterRunningOnToThePortal},
    // AO: the doves of a bird portal on the way are gone: walk off its screen and back before going on.
    {"LeaveTheBirdPortalScreenFirst", &GoToTask::LeaveTheBirdPortalScreenFirst},
    // AO: let out of a bird portal onto Paramites that team up: throw a piece of meat down for them before going on.
    {"ThrowMeatForTheParamites", &GoToTask::ThrowMeatForTheParamites},
    // AE: stay on the lift's rope, short of a drill across the shaft, until the drill has passed.
    {"HoldTheLiftBeforeTheDrill", &GoToTask::HoldTheLiftBeforeTheDrill},
    // AE: he has run off the floor a teleporter let him out on: that step is over, he does not go back to the landing.
    {"FinishWhenTheRunOffTheTeleporterIsDone", &GoToTask::FinishWhenTheRunOffTheTeleporterIsDone},
    // AE: let out of a teleporter where the way on is off its screen: run off the end of that floor as he lands.
    {"RunOffTheTeleporterFloorAtOnce", &GoToTask::RunOffTheTeleporterFloorAtOnce},
    // AO: landed from a jump on the beast with more screen to ride: carry on at a run, do not slide to a stop.
    {"KeepRunningAfterTheRiddenJump", &GoToTask::KeepRunningAfterTheRiddenJump},
    // AE: remember since when the Slig that can hear him has faced the way it faces (gives no step).
    {"NoteWhichWayTheListeningSligFaces", &GoToTask::NoteWhichWayTheListeningSligFaces},
    // A Slig was sent to a flying mine: its next step.
    {"ContinueTakingTheSligToTheFlyingMine", &GoToTask::ContinueTakingTheSligToTheFlyingMine},
    // A mine on the floor (UXB) is being turned off: the next step of that.
    {"ContinueTurningTheMineOff", &GoToTask::ContinueTurningTheMineOff},
    // He is on his way back into the shadow: the next step of that.
    {"ContinueBackIntoTheShadow", &GoToTask::ContinueBackIntoTheShadow},
    // Standing in a shadow: remember that cell as a safe one to go back to (gives no step).
    {"RememberTheShadowAsSafe", &GoToTask::RememberTheShadowAsSafe},
    // A lift is being called: the next step of that.
    {"ContinueCallingTheLift", &GoToTask::ContinueCallingTheLift},
    // The lever that stops the drill in the way is being pulled: the next step of that.
    {"ContinuePullingTheLeverThatStopsTheDrill", &GoToTask::ContinuePullingTheLeverThatStopsTheDrill},

    // GiveUpOnWalksThatGoNowhere: Steps are counted: a walk that goes nowhere is given up, a try after a death waits.
    // A walk of more than 400 steps is given up.
    {"GiveUpAfter400Steps", &GoToTask::GiveUpAfter400Steps},
    // AO: he keeps turning back between the same two cells: the way is given up after a few turns.
    {"GiveUpWhenTurningBackAndForth", &GoToTask::GiveUpWhenTurningBackAndForth},
    // A try after a death waits a little first: most of what kills is on a timer or a patrol.
    {"WaitABitAfterADeath", &GoToTask::WaitABitAfterADeath},

    // HangingFromALedge: Hanging from a ledge.
    // Hanging from a ledge: when to pull up or let go (still one long rule).
    {"DecideWhenToPullUpOrLetGo", &GoToTask::DecideWhenToPullUpOrLetGo},

    // RidingALift: On a lift.
    // On a lift that is between two stops (a ride cut short): wait while it glides on to the next one.
    {"LetTheLiftGlideOnToTheNextStop", &GoToTask::LetTheLiftGlideOnToTheNextStop},

    // WhereHeIs: Where he is, and what the last edge did.
    // Finds the map cell he stands on (gives no step).
    {"FindWhereHeIs", &GoToTask::FindWhereHeIs},
    // He got off a ridden lift on its platform: the way from there is worked on foot, and he gets on again where it stops.
    {"GetBackOnTheLiftHeLeft", &GoToTask::GetBackOnTheLiftHeLeft},
    // He stands on no cell of the map: stand up from a crouch, or step onto the next cell.
    {"GetOntoAKnownCell", &GoToTask::GetOntoAKnownCell},
    // Let down beside a shadow on a Slig's floor: sneak into the shadow before anything else.
    {"SneakIntoTheShadowBesideTheLanding", &GoToTask::SneakIntoTheShadowBesideTheLanding},
    // What the last edge did: he waited in a door, went nowhere (the edge is banned), got meat, or where it led (learned).
    {"JudgeWhatTheLastEdgeDid", &GoToTask::JudgeWhatTheLastEdgeDid},

    // LeadingMudokons: Leading Mudokons: waiting for them, calling them, keeping them out of harm.
    // AO: a follower above him can step off its ledge: stop waiting, it is called down instead.
    {"StopWaitingWhenAFollowerAboveCanStepOff", &GoToTask::StopWaitingWhenAFollowerAboveCanStepOff},
    // Leading: move on from under the drop and wait for the followers to come down and catch up.
    {"WaitBelowTheDropForFollowers", &GoToTask::WaitBelowTheDropForFollowers},
    // Leading: a follower close by on his floor has stopped following: tell it to follow again before going on.
    {"TellAFollowerWhoStoppedToFollowAgain", &GoToTask::TellAFollowerWhoStoppedToFollowAgain},
    // AE: followers wait before a lift that is away, he brings the lift, then calls them on to it.
    {"BringTheLiftToTheFollowers", &GoToTask::BringTheLiftToTheFollowers},
    // Leading: finds the way the followers can go by (fills the path, whether he is at the goal, whether he leads).
    {"FindTheWayTheFollowersCanTake", &GoToTask::FindTheWayTheFollowersCanTake},
    // AO: a follower stops at the end of its floor after he went down: from below he calls it down.
    {"CallAFollowerDownFromAbove", &GoToTask::CallAFollowerDownFromAbove},
    // Leading and no way the followers can take just now: wait for a while (or send the lift away, or wait for the doves).
    {"WaitWhenTheFollowersHaveNoWay", &GoToTask::WaitWhenTheFollowersHaveNoWay},
    // AE: past a thing that falls over and over: followers wait short of it, he passes, then calls them just after it lands.
    {"GetPastFallingThingsBeforeTheFollowers", &GoToTask::GetPastFallingThingsBeforeTheFollowers},
    // AE: out of cover into the open under Slig(s) in the background: followers wait, he crosses alone, then calls them over.
    {"LeaveFollowersBehindBeforeBackgroundSligs", &GoToTask::LeaveFollowersBehindBeforeBackgroundSligs},
    // AE: two or more following with a fast drill ahead: split them up before the drill.
    {"SplitUpFollowersBeforeAFastDrill", &GoToTask::SplitUpFollowersBeforeAFastDrill},
    // AE: a slam door keeps a follower from him: press the foot switch that works it, come back, call the follower.
    {"PressTheFootSwitchForAFollowerShutAway", &GoToTask::PressTheFootSwitchForAFollowerShutAway},
    // AE: keep the foot switch of a slam door pressed while the followers come through.
    {"KeepTheSlamDoorOpenForTheFollowers", &GoToTask::KeepTheSlamDoorOpenForTheFollowers},
    // Leading onto a lift: wait until the followers stand on it.
    {"WaitForTheFollowersToStandOnTheLift", &GoToTask::WaitForTheFollowersToStandOnTheLift},

    // FindingTheWay: The way to the goal, and the rules that look at it before it is walked.
    // Looks for a way without the leaps out of a cover that got him shot, if it is not much longer (fills the way).
    {"AvoidLeapsThatGotHimShot", &GoToTask::AvoidLeapsThatGotHimShot},
    // The way down lands in front of a Slig that faces it: wait where he is until the Slig has turned or gone.
    {"WaitForASligToTurnAwayFromTheLanding", &GoToTask::WaitForASligToTurnAwayFromTheLanding},
    // AO: in a shadow on the floor of a Slig on its beat: leave it only while the Slig walks away with room enough.
    {"LeaveTheShadowWhenTheSligWalksAway", &GoToTask::LeaveTheShadowWhenTheSligWalksAway},
    // Finds the way to the goal; with none: a lift comes, a lift is called, a gate is pulled, or the step fails.
    {"FindTheWayToTheGoal", &GoToTask::FindTheWayToTheGoal},
    // AO: a fall onto a floor where a Slog is awake is not made now: wait, up to a limit.
    {"WaitForASlogAtTheLanding", &GoToTask::WaitForASlogAtTheLanding},
    // AO: Sligs in the background shoot into the floor: wait at rest until none can see the next stretch, then go it whole.
    {"CrossBackgroundSligsFromStopToStop", &GoToTask::CrossBackgroundSligsFromStopToStop},
    // AE: the way keeps changing as he walks it: from the fourth turn back on, the way on does not walk back.
    {"StopWalkingBackAndForthAlongAFloor", &GoToTask::StopWalkingBackAndForthAlongAFloor},
    // Leading and a mine (UXB) to hop: the followers cannot hop, so turn it off first.
    {"TurnOffAMineTheFollowersCannotHop", &GoToTask::TurnOffAMineTheFollowersCannotHop},
    // Leading: wait for the followers behind him before the next step.
    {"WaitForTheFollowersToCatchUp", &GoToTask::WaitForTheFollowersToCatchUp},
    // AE: do not drop onto a floor beside a Greeter: wait up there until it is off the landing.
    {"WaitForAGreeterToLeaveTheLanding", &GoToTask::WaitForAGreeterToLeaveTheLanding},
    // AE: along a Greeter's floor to the hoist past it: walk onto its screen and stop, to see it first.
    {"WalkOntoAGreetersScreenAndStop", &GoToTask::WalkOntoAGreetersScreenAndStop},
    // AE, leading: a run leg once begun is run to its end; a used-up go-ahead is cleared.
    {"FinishTheRunLegWithFollowers", &GoToTask::FinishTheRunLegWithFollowers},
    // A hold in cover goes on while he is not settled (a bullet hurt him there).
    {"StayInCoverWhileTheHoldLasts", &GoToTask::StayInCoverWhileTheHoldLasts},
    // Finds whether the next step stays inside one cover: a walk inside a cover is free (gives no step).
    {"FindIfTheStepStaysInOneCover", &GoToTask::FindIfTheStepStaysInOneCover},
    // AE, leading: not out of cover into the open while a Slig in the background will face him there.
    {"LeadOutOfCoverOnlyWhenTheBackgroundSligLooksAway", &GoToTask::LeadOutOfCoverOnlyWhenTheBackgroundSligLooksAway},
    // Out of cover under Sligs in the background: the crossing is timed so that none sees him.
    {"CrossOpenGroundWatchedByBackgroundSligs", &GoToTask::CrossOpenGroundWatchedByBackgroundSligs},

    // ArrivingAtTheGoal: At the goal, or about to stand up from a crouch.
    // At the goal, crouched under a flying mine's track: stay down.
    {"StayCrouchedUnderAFlyingMinesTrack", &GoToTask::StayCrouchedUnderAFlyingMinesTrack},
    // Crouched after a roll: stand up, unless there is more to roll or no room to stand.
    {"StandUpAfterARoll", &GoToTask::StandUpAfterARoll},
    // At the goal: the step is done.
    {"FinishAtTheGoal", &GoToTask::FinishAtTheGoal},
    // A Slig is awake on the floor the way leads along and a drill over it can be dropped: do that first.
    {"DropADrillOnTheSligFirst", &GoToTask::DropADrillOnTheSligFirst},

    // DrillsThatSweep: Drills that sweep the cells ahead.
    // A drill sweeps the cells ahead: works out how far to go before it and whether to roll on (fills the sweep values).
    {"WorkOutHowFarPastTheDrills", &GoToTask::WorkOutHowFarPastTheDrills},
    // A drill sweeps cells ahead: go up to the last cell it does not reach, then on when all the way through fits in before it is
    // back.
    {"GoPastTheSweepingDrills", &GoToTask::GoPastTheSweepingDrills},

    // DangersOnTheStep: What can hurt him on the step: Sligs, mines, falling things, swinging things.
    // AE: a hop onto a floor where a Slig is awake: wait for quiet to follow it.
    {"HopOntoAFloorASligWalks", &GoToTask::HopOntoAFloorASligWalks},
    // Under flying mines: the step is timed by what the mines do.
    {"TimeTheStepForFlyingMines", &GoToTask::TimeTheStepForFlyingMines},
    // Takes the first edge of the way as the one to walk now (fills the first edge).
    {"TakeTheFirstEdgeOfTheWay", &GoToTask::TakeTheFirstEdgeOfTheWay},
    // Something can reach him on the way to the next place he can stand safe: the game says from which frame (nothing askable yet).
    {"WhenToGo", &GoToTask::WhenToGo},
    // AE: not onto the screen of a sleeping Slig with a wired follower: wired, it runs, and the noise wakes the Slig.
    {"KeepAWiredFollowerAwayFromASleepingSlig", &GoToTask::KeepAWiredFollowerAwayFromASleepingSlig},
    // AE: hidden, where he can only roll: roll two cells just after the Slig has turned its back.
    {"RollOnlyAfterTheListeningSligHasTurnedItsBack", &GoToTask::RollOnlyAfterTheListeningSligHasTurnedItsBack},
    // Writes down in the log where a Scrab that is after him is (gives no step).
    {"SayWhereTheScrabAfterHimIs", &GoToTask::SayWhereTheScrabAfterHimIs},
    // A hop that ends hanging from a ledge with a Scrab loose just under it: not while the Scrab is by that ledge.
    {"WaitForTheScrabUnderTheLedge", &GoToTask::WaitForTheScrabUnderTheLedge},
    // The roll or run that was worked out before.
    {"RollOrRunAsWorkedOut", &GoToTask::RollOrRunAsWorkedOut},
    // AO: over a foot switch whose rock falls on the way on: go to the cell past the switch and stop there.
    {"StopPastTheFootSwitchWhoseRockFalls", &GoToTask::StopPastTheFootSwitchWhoseRockFalls},
    // AO: swinging balls and bats about the next step: hold back, crouched if need be, until it is clear.
    {"WaitForSwingingBallsAndBats", &GoToTask::WaitForSwingingBallsAndBats},
    // A thing that falls from the ceiling over and over on the stretch ahead: go just after it has fallen.
    {"WaitBetweenFallingThings", &GoToTask::WaitBetweenFallingThings},
    // AO: no roll out towards a Slig in the background that faces him or is turning.
    {"DoNotRollTowardsABackgroundSligThatFacesHim", &GoToTask::DoNotRollTowardsABackgroundSligThatFacesHim},
    // AE: in the open on a floor Sligs walk: go to the next shadow on the way and no further.
    {"WalkInTheOpenOnlyToTheNextShadow", &GoToTask::WalkInTheOpenOnlyToTheNextShadow},
    // AE: off a floor onto one with Sligs that turn on timers: only when each has its back to him.
    {"LeaveTheFloorWhenTheTimerSligsLookAway", &GoToTask::LeaveTheFloorWhenTheTimerSligsLookAway},
    // AE: along a floor out of one shadow to the next: only when no Slig of the floor can see him on the way.
    {"SneakFromShadowToShadow", &GoToTask::SneakFromShadowToShadow},
    // AE: out of a shadow on a Slig's floor to a hoist, a jump or the next shadow: only while they walk away.
    {"LeaveTheShadowWhileTheSligsWalkAway", &GoToTask::LeaveTheShadowWhileTheSligsWalkAway},
    // Trap doors and fences that a switch turns over and over: pass when it is safe.
    {"PassTrapDoorsAndFencesAtTheRightTime", &GoToTask::PassTrapDoorsAndFencesAtTheRightTime},
    // He would walk back to the cell he just left and then back again: he stands and looks at the way again.
    {"StandInsteadOfWalkingBackAndForth", &GoToTask::StandInsteadOfWalkingBackAndForth},

    // TheStepItself: The step along the first edge of the way, and what comes just before it.
    // Gathers what the step along the edge is worked out from (fills the way values).
    {"GatherWhatTheStepIsWorkedOutFrom", &GoToTask::GatherWhatTheStepIsWorkedOutFrom},
    // AE: onto the screen of a bird portal with a flying Slig near: wait, and chant the portal open.
    {"WaitForAFlyingSligByTheBirdPortal", &GoToTask::WaitForAFlyingSligByTheBirdPortal},
    // Riding the beast with a mine after him: hop at a run, as the beast's running jump.
    {"HopAsARunningJumpWithAMineAfterHim", &GoToTask::HopAsARunningJumpWithAMineAfterHim},
    // AO: a bird portal not open yet that the way passes within three cells: chant it open first.
    {"ChantTheBirdPortalOpenBeforeGoingNear", &GoToTask::ChantTheBirdPortalOpenBeforeGoingNear},
    // AO: riding over the screen of a Slig in the background: the walks and jumps taken in one run, not stopped.
    {"RideThroughABackgroundSligsScreenInOneRun", &GoToTask::RideThroughABackgroundSligsScreenInOneRun},
    // AO: down onto the floor of a bird portal, into its scare reach: chant it open from up here first.
    {"ChantTheBirdPortalOpenBeforeDroppingToIt", &GoToTask::ChantTheBirdPortalOpenBeforeDroppingToIt},
    // AE: run on from a teleporter onto a Slig's floor: run off its end without a stop.
    {"RunOnFromTheTeleporterOntoASligFloor", &GoToTask::RunOnFromTheTeleporterOntoASligFloor},
    // AO: a Slig that has heard one noise listens: no hop, running jump or roll until it has turned its back.
    {"NoSecondNoiseWhileASligListens", &GoToTask::NoSecondNoiseWhileASligListens},
    // The step along the first edge of the way, by its kind: walk, hop, climb, lift, door, portal...
    {"WalkTheEdge", &GoToTask::WalkTheEdge},
};

// One step of the way to the goal: the first rule that has a step gives it.
TaskStep GoToTask::Next(Bot& bot, const std::string& lastFailed)
{
    Going going{bot, lastFailed};
    for (const Rule& rule : kRules)
    {
        if (const std::optional<TaskStep> step = (this->*rule.mAsk)(going))
        {
            return *step;
        }
    }
    return TaskStep::Failed("unknown edge");
}

} // namespace BotAe
