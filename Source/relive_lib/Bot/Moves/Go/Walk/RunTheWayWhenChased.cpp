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

// HOW: chased: no walking the last cells to stop on the right one; into the roll, the drop or the climb at a run; cut
// again.
std::optional<TaskStep> GoToTask::RunTheWayWhenChased(Walking& walk)
{
    const Way& way = *walk.mWay;
    bool& chased = walk.mChased;

    // And no walking the last cells to stop on the right one (a run is left four cells early for that,
    // twenty frames a Scrab does not give): from the run into a roll, which stops where it is told
    if (chased)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (GoToTask::*mAsk)(Walking&);
        };
        static const Part kParts[] = {
            // The way the run goes: left or right.
            {"NoteWhichWayTheRunGoes", &GoToTask::NoteWhichWayTheRunGoes},
            // HOW: up a hoist at the end of the run: by the running jump into it from here, if there is one.
            {"RunUpAHoistAtTheEndOfTheRunByARunningJump", &GoToTask::RunUpAHoistAtTheEndOfTheRunByARunningJump},
            // HOW: off the end of the floor at the end of the run, where the way goes on down: without stopping.
            {"RunOffTheEndOfTheFloorWithoutStopping", &GoToTask::RunOffTheEndOfTheFloorWithoutStopping},
            // WHERE: a run off the end carries him a quarter of the drop past the walk's landing.
            {"NoteWhetherTheRunCarriesIntoAWall", &GoToTask::NoteWhetherTheRunCarriesIntoAWall},
            // HOW: run off the end into the fall the same way.
            {"RunOffTheEndOfTheFloorBeforeTheFallLandsOnTheWay", &GoToTask::RunOffTheEndOfTheFloorBeforeTheFallLandsOnTheWay},
            // HOW: run off the end of the floor and on after the fall.
            {"RunOffTheEndOfTheFloorAndOnAfterTheFall", &GoToTask::RunOffTheEndOfTheFloorAndOnAfterTheFall},
            // HOW: into a well at the end of the run without stopping.
            {"RunIntoAWellAtTheEndOfTheRun", &GoToTask::RunIntoAWellAtTheEndOfTheRun},
            // WHERE: on under something low: from the run into the roll and through it.
            {"FindTheEndOfALowStretch", &GoToTask::FindTheEndOfALowStretch},
            // WHERE: and on under the next low thing a few cells on, and the next: one roll under the lot.
            {"RollUnderTheNextLowThingsInOne", &GoToTask::RollUnderTheNextLowThingsInOne},
            // HOW: and on from there with a running jump the same way: the run-up, the roll under and the jump.
            {"RunUpTheRollIntoARunningJump", &GoToTask::RunUpTheRollIntoARunningJump},
            // WHEN: through a gate only if it is one that stands open now.
            {"RunIntoTheRollOnlyThroughAGateThatIsOpen", &GoToTask::RunIntoTheRollOnlyThroughAGateThatIsOpen},
            // HOW: from the run straight into the roll.
            {"RunIntoTheRollUnderTheLowThing", &GoToTask::RunIntoTheRollUnderTheLowThing},
            // HOW: the last cells of the way at a run.
            {"RunTheLastCellsOfTheWay", &GoToTask::RunTheLastCellsOfTheWay},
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
}

} // namespace Bot

