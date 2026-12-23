#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "Walking.hpp"

namespace Bot {

// WHEN: the lifts the chain of running jumps goes over: watched, and waited for until they are all just come.
std::optional<TaskStep> GoToTask::WatchTheLiftsOfTheRunningJumpsBeforeCrossing(Walking& walk)
{
    const Way& way = *walk.mWay;

    // Lifts ahead on this walk that come and go by themselves (seen away from their stops while he was at this):
    // waited for until all of them have just come, then crossed at a run in one go, the led ones with him. The
    // final Zulag: "run across the lifts when they're even", 2037 and 2112 of 1120 that its timer moves 60
    // frames on from each time they are even; walked, he went off the end of the second one into its shaft.
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (GoToTask::*mAsk)(Walking&);
        };
        static const Part kParts[] = {
            // WHERE: the lifts the chain goes over: which of them are here, moving, worked by a mover.
            {"FindTheLiftsOnTheRunningJumpChain", &GoToTask::FindTheLiftsOnTheRunningJumpChain},
            // WHEN: lifts a mover works are watched a while first (130 frames), to see whether they come and go.
            {"WatchTheLiftsAMoverWorksBeforeTheChain", &GoToTask::WatchTheLiftsAMoverWorksBeforeTheChain},
            // WHEN: waited for until all of them have just come, then crossed at a run in one go, the led ones with him.
            {"WaitUntilTheLiftsAreAllJustCome", &GoToTask::WaitUntilTheLiftsAreAllJustCome},
        };
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(walk))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
    return std::nullopt;
}

} // namespace Bot

