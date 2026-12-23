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

// HOW: running jumps with no stop between: straight into them from the run; the lifts waited for (mLiftWaits) are a
// WHEN inside.
std::optional<TaskStep> GoToTask::RunStraightThroughRunningJumpsWithNoStop(Walking& walk)
{
    const Way& way = *walk.mWay;

    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (GoToTask::*mAsk)(Walking&);
    };
    static const Part kParts[] = {
        // HOW: the run into the next running jump goes on into it, without the stop at the cell the run-up would begin at.
        {"RunIntoTheNextRunningJumpWithNoStop", &GoToTask::RunIntoTheNextRunningJumpWithNoStop},
        // WHEN: the lifts the chain of running jumps goes over: watched, and waited for until they are all just come.
        {"WatchTheLiftsOfTheRunningJumpsBeforeCrossing", &GoToTask::WatchTheLiftsOfTheRunningJumpsBeforeCrossing},
    };
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(walk))
        {
            return *done;
        }
    }
    return std::nullopt;
}

} // namespace Bot

