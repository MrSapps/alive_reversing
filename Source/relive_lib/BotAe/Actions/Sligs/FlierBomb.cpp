#include <cmath>
#include "../TaskBase.hpp"
#include "FlierBomb.hpp"
#include "SligLock.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"
#include "FlierBomb/Flying.hpp"

namespace BotAe {

FlierBombTask::~FlierBombTask() = default;

TaskStep FlierBombTask::Next(Bot& bot, const std::string& lastFailed)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
    };
    static const Part kParts[] = {
        // The spawner, the places to throw from, the end of the flight at 15000 frames; whether it is for a lever, a security orb
        // or a Slig lock, and whether nothing is left.
        {"SetUpTheFlightAndFindWhatItIsFor", &FlierBombTask::SetUpTheFlightAndFindWhatItIsFor},
        // What could kill the flying Slig; when Abe is not in one: after it is lost, walk to the spot, chant at one that is
        // about, wait for one to come; its first frame.
        {"GetIntoTheFlyingSlig", &FlierBombTask::GetIntoTheFlyingSlig},
        // Zulag 2 (AE, saving them): the first flying Slig bombs the mines in its reach before Lever#10000; and where the flying
        // Slig is.
        {"TakeZulagTwosMinesFirstAndNoteWhereItIs", &FlierBombTask::TakeZulagTwosMinesFirstAndNoteWhereItIs},
        // When nothing is left for it (or it is bursting): the Zulag 2 and Barracks errands that go on, the plan's next step, and
        // the burst by the chant.
        {"SeeWhetherItIsOverAndGoOnToWhatIsNext", &FlierBombTask::SeeWhetherItIsOverAndGoOnToWhatIsNext},
        // The place to fly to: the lock's box, the lever's pull place, the orb or the nearest Slig; the Slig itself; the shot and
        // the way to steer it.
        {"ChooseTheTargetAndTheShot", &FlierBombTask::ChooseTheTargetAndTheShot},
        // Another flying Slig on the screen on the way to a lock, lever or orb: bombed first, ambushed, waited for, kept clear
        // of.
        {"KeepClearOfTheOtherFlyingSligs", &FlierBombTask::KeepClearOfTheOtherFlyingSligs},
        // The stages of the flight to a throw: the way found, flown, arrived at, the throw, back to the wait.
        {"FlyItThroughItsStages", &FlierBombTask::FlyItThroughItsStages},
    };
    Flying fly{&bot, &lastFailed};
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
        {
            return *done;
        }
    }
    return TaskStep::Failed("no part of the flying Slig's step answered");
}

} // namespace BotAe

