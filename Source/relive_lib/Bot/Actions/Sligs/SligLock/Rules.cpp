#include "Going.hpp"

namespace Bot {

// The pieces of SligLockTask::Next, in the order they run.  The order is the behaviour: a piece that has a step ends the call, one that has none lets the next look.
// What each is for: SligLock/<Piece>.cpp or SligLock/<Group>.cpp, over the piece.

// LookAtWhatTheStepIsAbout: What the step is about: the lock, the Slig, the lever, the Slig he has taken over, whether the lock is open.
const SligLockTask::Rule SligLockTask::kSetup[] = {
    // Looks up the lock, the Slig to take over and the lever that calls it, and the code the lock wants (or the lever the Slig is
    // to pull).
    {"NoteTheLockTheSligAndTheLever", &SligLockTask::NoteTheLockTheSligAndTheLever},
    // The lock, the Slig or the lever is not in the game any more, or the lock has no code: the step failed.
    {"GiveUpWhenSomethingIsGone", &SligLockTask::GiveUpWhenSomethingIsGone},
    // A lever the Slig is to pull: the cell it is pulled from, and the way it faces there.
    {"FindWhereTheLeverIsPulledFrom", &SligLockTask::FindWhereTheLeverIsPulledFrom},
    // Looks for the Slig in the game: found, he has taken it over.
    {"FindTheSligHeTookOver", &SligLockTask::FindTheSligHeTookOver},
    // Whether the lock is open already.
    {"NoteIfTheLockIsOpen", &SligLockTask::NoteIfTheLockIsOpen},
};

// TheSligIsNotHisYet: The Slig is not his yet: it is called, shown to, or chanted at until he has it.
const SligLockTask::Rule SligLockTask::kNotHisYet[] = {
    // It was his and is gone, burst or shot: waits for him to settle, then says how it ended.
    {"GiveUpWhenTheSligHeHadIsGone", &SligLockTask::GiveUpWhenTheSligHeHadIsGone},
    // The lock is open and the Slig is gone: how that ended.
    {"SayTheSligIsGoneWhenTheLockIsOpen", &SligLockTask::SayTheSligIsGoneWhenTheLockIsOpen},
    // The lever that calls a Slig is being pulled: the next step of that.
    {"ContinuePullingTheLeverThatCallsTheSlig", &SligLockTask::ContinuePullingTheLeverThatCallsTheSlig},
    // A Slig called by a lever comes out near him: he goes down off its floor first, down a hoist or a drop, so that it does not
    // shoot him at the lever.
    {"GetOffTheFloorTheCalledSligComesOnto", &SligLockTask::GetOffTheFloorTheCalledSligComesOnto},
    // AO: down off the Slig floor, the swap: up the hoist again as the Slig comes down after him, to chant from the ledge where
    // it cannot get at him.
    {"SwapPlacesWithTheSligComingDown", &SligLockTask::SwapPlacesWithTheSligComingDown},
    // The climb of the swap is being walked: the next step of that.
    {"ClimbToTheLedgeWhileTheSligComesDown", &SligLockTask::ClimbToTheLedgeWhileTheSligComesDown},
    // With a security orb on the lever's screen: he goes to where the Slig is taken over from, at a run along its floor so that
    // it comes after him.
    {"RunAlongItsFloorSoThatTheSligComesAfterHim", &SligLockTask::RunAlongItsFloorSoThatTheSligComesAfterHim},
    // He is shown to the Slig from its floor: waits for it to see him, then runs on ahead so that it comes after him.
    {"LetTheSligSeeHimFromItsFloor", &SligLockTask::LetTheSligSeeHimFromItsFloor},
    // The Slig comes after him: he runs on along its floor, over a gap at a running jump, to the ledge it is taken over from.
    {"RunOnAheadOfTheSligThatComesAfterHim", &SligLockTask::RunOnAheadOfTheSligThatComesAfterHim},
    // The walk along the Slig's floor to where it sees him is going on: the next step of that.
    {"ContinueTheWalkToWhereTheSligSeesHim", &SligLockTask::ContinueTheWalkToWhereTheSligSeesHim},
    // Whether a Slig that can be taken over (and, in the Barracks, can walk to the lock) is on his screen.
    {"FindIfASligIsOnHisScreen", &SligLockTask::FindIfASligIsOnHisScreen},
    // A Slig the map puts there, no lever: goes to the place on its screen it is taken over from first.
    {"GoToWhereTheMapSaysTheSligIsTakenOverFrom", &SligLockTask::GoToWhereTheMapSaysTheSligIsTakenOverFrom},
    // No Slig on his screen: the lever is pulled to make one (or the step fails when there is no lever).
    {"CallASligWithTheLeverOrGiveUp", &SligLockTask::CallASligWithTheLeverOrGiveUp},
    // A Slig is on his screen: he chants for it until it is his, or gives up after 900 frames.
    {"ChantUntilTheSligIsHis", &SligLockTask::ChantUntilTheSligIsHis},
};

// TheSligIsHis: The Slig is his: it is walked to the lock (or the lever), shooting the Sligs on the way, and speaks or pulls there.
const SligLockTask::Rule SligLockTask::kHis[] = {
    // The first time: writes down that the Slig is his, and the cells and edges of the map to walk by.
    {"NoteTheSligIsHis", &SligLockTask::NoteTheSligIsHis},
    // It is on a lift that was called: keep the button held until it has moved.
    {"KeepTheButtonHeldWhileTheLiftRides", &SligLockTask::KeepTheButtonHeldWhileTheLiftRides},
    // It has just pulled a lever: wait for what that does.
    {"WaitAfterThePullOfTheLever", &SligLockTask::WaitAfterThePullOfTheLever},
    // Another Slig on its floor shoots it on sight, and the naked ones crawl to a locker for a gun: those first, before the way
    // to the lock.
    {"ShootTheSligsThatWouldShootItOnItsFloor", &SligLockTask::ShootTheSligsThatWouldShootItOnItsFloor},
    // The cell it stands on (between cells: wait), and the count of frames it has been stuck on one cell.
    {"FindTheCellItStandsOn", &SligLockTask::FindTheCellItStandsOn},
    // The goal of a way: the cell a lever is pulled from, or the cell a lock is spoken to from.
    {"MakeTheGoalOfAWayToALockOrALever", &SligLockTask::MakeTheGoalOfAWayToALockOrALever},
    // The lock open: the first of the Sligs it is to kill that it can get to, and its floor and screen.
    {"ChooseTheSligToKillFirst", &SligLockTask::ChooseTheSligToKillFirst},
    // Writes down which Slig it goes after (gives no step).
    {"NoteWhichSligItGoesAfter", &SligLockTask::NoteWhichSligItGoesAfter},
    // AO: the lock open, and a spawner on its screen: waits for the Slig it lets out and shoots it as it comes onto this floor.
    {"WaitForTheSligTheLockLetsOut", &SligLockTask::WaitForTheSligTheLockLetsOut},
    // The lock open and none to kill: the Slig is kept for another lock or for what the plan does next, or it is burst (chanted
    // until it bursts).
    {"BurstTheSligOrKeepItForTheNextLock", &SligLockTask::BurstTheSligOrKeepItForTheNextLock},
    // Other Sligs on its floor: it stands where it came onto their floor and shoots each as it comes onto the screen.
    {"StandAndShootTheSligsThatComeOntoItsScreen", &SligLockTask::StandAndShootTheSligsThatComeOntoItsScreen},
    // At the lever: faces it and pulls it.
    {"PullTheLever", &SligLockTask::PullTheLever},
    // At the lock: says "Hi" and then the code the lock wants, a word at a time.
    {"SpeakToTheLock", &SligLockTask::SpeakToTheLock},
    // Works out the way: to the Slig it is to kill, or to the lock or lever.
    {"FindTheWayToWhatItIsGoingTo", &SligLockTask::FindTheWayToWhatItIsGoingTo},
    // At the floor of the Slig it is to kill, and that one is not in sight: waits for it.
    {"WaitForTheSligToComeInSight", &SligLockTask::WaitForTheSligToComeInSight},
    // AO: no way to the lock it was taken over for and another shut lock it can get to: on to that one instead.
    {"GoOnToAnotherLockWhenThereIsNoWay", &SligLockTask::GoOnToAnotherLockWhenThereIsNoWay},
    // No way to the lock or the lever: the step failed.
    {"GiveUpWhenThereIsNoWay", &SligLockTask::GiveUpWhenThereIsNoWay},
    // Sligs on a floor ahead that it would walk in among: shot from the background over them, where it gets to a cell there.
    {"ShootFromTheBackgroundOverSligsAhead", &SligLockTask::ShootFromTheBackgroundOverSligsAhead},
    // The first edge of the way, and the two cells it goes between.
    {"TakeTheFirstEdgeOfTheWay", &SligLockTask::TakeTheFirstEdgeOfTheWay},
    // The edge is a lift: stands at it and rides it.
    {"StandAtTheLiftAndRideIt", &SligLockTask::StandAtTheLiftAndRideIt},
    // The edge is a teleporter: stands at it, pulls its lever when it has one and goes through.
    {"StandAtTheTeleporterAndUseIt", &SligLockTask::StandAtTheTeleporterAndUseIt},
    // Not at a lever or a teleporter: the tries of the pull start again.
    {"ForgetTheTriesOfThePull", &SligLockTask::ForgetTheTriesOfThePull},
    // The edge is a drop off a floor's end: steps off when none of the Sligs below faces where it lands.
    {"StepDownWhenNoSligFacesWhereItLands", &SligLockTask::StepDownWhenNoSligFacesWhereItLands},
    // A walk: on through the cells that follow the same way, and where it has to stop at the end of them.
    {"WorkOutHowFarItWalksOnTheSameWay", &SligLockTask::WorkOutHowFarItWalksOnTheSameWay},
    // At the end of the walk it has to stop at (a lift, a teleporter, the lever cell, a beam ahead): single steps to the cell.
    {"StopAtTheEndOfTheWalk", &SligLockTask::StopAtTheEndOfTheWalk},
    // Walks on a step in the direction of the way.
    {"WalkOnTowardsTheEndOfTheWalk", &SligLockTask::WalkOnTowardsTheEndOfTheWalk},
};

// One step of the Slig lock: the first piece that has a step gives it.  Before the Slig is his, only the pieces of the take-over look.
TaskStep SligLockTask::Next(Bot& bot, const std::string& lastFailed)
{
    Going going{bot, lastFailed};
    for (const Rule& rule : kSetup)
    {
        if (const std::optional<TaskStep> step = (this->*rule.mAsk)(going))
        {
            return *step;
        }
    }
    if (!going.mMe)
    {
        for (const Rule& rule : kNotHisYet)
        {
            if (const std::optional<TaskStep> step = (this->*rule.mAsk)(going))
            {
                return *step;
            }
        }
        return TaskStep::Failed("no piece of the take-over had a step");
    }
    for (const Rule& rule : kHis)
    {
        if (const std::optional<TaskStep> step = (this->*rule.mAsk)(going))
        {
            return *step;
        }
    }
    return TaskStep::Failed("no piece of the Slig lock had a step");
}

} // namespace Bot
