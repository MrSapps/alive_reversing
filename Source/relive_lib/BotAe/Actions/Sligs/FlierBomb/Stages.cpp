#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Flying.hpp"

namespace BotAe {

// The spawner, the places to throw from, the end of the flight at 15000 frames; whether it is for a lever, a security
// orb or a Slig lock, and whether nothing is left.
std::optional<TaskStep> FlierBombTask::SetUpTheFlightAndFindWhatItIsFor(Flying& fly)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // The spawner, and whether the flying Slig is the spawner's (AE, saving them).
        {"FindTheSpawner", &FlierBombTask::FindTheSpawner},
        // Found anew every so often and when one is dead: a way through the air for every place to throw from; the targets that
        // can be got at and have not been given up.
        {"WorkOutTheWaysToThrowFromAndKeepTheTargetsThatCanBeGotAt", &FlierBombTask::WorkOutTheWaysToThrowFromAndKeepTheTargetsThatCanBeGotAt},
        // After 15000 frames the flying Slig is burst first, then it fails.
        {"GiveUpAfter15000Frames", &FlierBombTask::GiveUpAfter15000Frames},
        // With a lever to pull that is all it is for, done when the lever's switch has changed; with a security orb to burst it
        // by, done when the orb is gone.
        {"FindTheLeverOrTheOrbItIsFor", &FlierBombTask::FindTheLeverOrTheOrbItIsFor},
        // The one flying Slig does all a flying Slig is wanted for before it is burst: sent first to a shut Slig lock it can get
        // to.
        {"TakeAShutLockTheFlyingSligCanGetTo", &FlierBombTask::TakeAShutLockTheFlyingSligCanGetTo},
        // With a Slig lock: that until it is open; whether nothing is left; burst for a lever it did not get pulled: the end of
        // it.
        {"FindTheLockAndWhetherNothingIsLeft", &FlierBombTask::FindTheLockAndWhetherNothingIsLeft},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return std::nullopt;
}

// What could kill the flying Slig; when Abe is not in one: after it is lost, walk to the spot, chant at one that is
// about, wait for one to come; its first frame.
std::optional<TaskStep> FlierBombTask::GetIntoTheFlyingSlig(Flying& fly)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // What could kill it, as it was in the last frames it lived: a Slig in its shoot motion, the other flying Slig after him.
        {"NoteWhatCouldKillTheFlyingSlig", &FlierBombTask::NoteWhatCouldKillTheFlyingSlig},
        // Abe before it is his or after it is gone: note it lost, wait, walk to the spot, chant at one that is about, or wait for
        // another to come.
        {"StayAbeUntilAFlyingSligIsAboutAndTakeItOver", &FlierBombTask::StayAbeUntilAFlyingSligIsAboutAndTakeItOver},
        // The flying Slig: its first frame, the chant let go first or it would burst.
        {"LetGoOfTheChantInTheFirstFrameInTheFlyingSlig", &FlierBombTask::LetGoOfTheChantInTheFirstFrameInTheFlyingSlig},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return std::nullopt;
}

// Zulag 2 (AE, saving them): the first flying Slig bombs the mines in its reach before Lever#10000; and where the
// flying Slig is.
std::optional<TaskStep> FlierBombTask::TakeZulagTwosMinesFirstAndNoteWhereItIs(Flying& fly)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // AE, saving them, the Brewery's Zulag 2: the first flying Slig, taken over for Lever#10000, gets the mines in its reach
        // first.
        {"TakeZulagTwosMinesBeforeLever10000", &FlierBombTask::TakeZulagTwosMinesBeforeLever10000},
        // Where the flying Slig is, and whether it is still.
        {"NoteWhereTheFlyingSligIs", &FlierBombTask::NoteWhereTheFlyingSligIs},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return std::nullopt;
}

// When nothing is left for it (or it is bursting): the Zulag 2 and Barracks errands that go on, the plan's next step,
// and the burst by the chant.
std::optional<TaskStep> FlierBombTask::SeeWhetherItIsOverAndGoOnToWhatIsNext(Flying& fly)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // When nothing is left for it: the errands that go on, the plan's next step, the burst.
        {"FinishWhatNothingIsLeftFor", &FlierBombTask::FinishWhatNothingIsLeftFor},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return std::nullopt;
}

// The place to fly to: the lock's box, the lever's pull place, the orb or the nearest Slig; the Slig itself; the shot
// and the way to steer it.
std::optional<TaskStep> FlierBombTask::ChooseTheTargetAndTheShot(Flying& fly)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // The target of the lock, lever or orb pull; otherwise the nearest Slig still to get.
        {"ChooseWhatToFlyTo", &FlierBombTask::ChooseWhatToFlyTo},
        // The Slig itself, if it is to be seen; where it is off its place the places are worked out again; after three rounds no
        // grenade gets it: left.
        {"FindTheSligItselfAndGiveItUpAfterThreeRounds", &FlierBombTask::FindTheSligItselfAndGiveItUpAfterThreeRounds},
        // The shot to fly to, its fuse, and what it held a frame ago.
        {"TakeTheShot", &FlierBombTask::TakeTheShot},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return std::nullopt;
}

// Another flying Slig on the screen on the way to a lock, lever or orb: bombed first, ambushed, waited for, kept
// clear of.
std::optional<TaskStep> FlierBombTask::KeepClearOfTheOtherFlyingSligs(Flying& fly)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // Another flying Slig on its screen, on the way to a lock, lever or orb: that one bombs the one he flies as soon as it
        // faces it.
        {"BombTheOtherFlyingSligOnTheWayToTheLockLeverOrOrb", &FlierBombTask::BombTheOtherFlyingSligOnTheWayToTheLockLeverOrOrb},
        // Another flying Slig on the way: held where it threw from while the grenade comes down, kept out of its sight, thrown
        // at, gone round.
        {"KeepClearOfTheFlyingSligsOnTheWay", &FlierBombTask::KeepClearOfTheFlyingSligsOnTheWay},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return std::nullopt;
}

// The stages of the flight to a throw: the way found, flown, arrived at, the throw, back to the wait.
std::optional<TaskStep> FlierBombTask::FlyItThroughItsStages(Flying& fly)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // Thrown: back to where it waited until it has gone off, then whether the Slig is still there.
        {"GoBackToTheWaitAfterTheThrow", &FlierBombTask::GoBackToTheWaitAfterTheThrow},
        // Up (or down) to where it throws from, and thrown the moment it is there.
        {"RiseAndThrow", &FlierBombTask::RiseAndThrow},
        // The way to where it waits is found anew every so often from where it is.
        {"FindTheWayToWhereItWaits", &FlierBombTask::FindTheWayToWhereItWaits},
        // Flying the way to where it waits, a corner at a time.
        {"FlyTheWayToWhereItWaits", &FlierBombTask::FlyTheWayToWhereItWaits},
        // Where it waits: facing the Slig, until nothing sees it where it throws from and the Slig is where the grenade lands.
        {"FaceTheSligAtTheWaitAndGoUpToThrow", &FlierBombTask::FaceTheSligAtTheWaitAndGoUpToThrow},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
