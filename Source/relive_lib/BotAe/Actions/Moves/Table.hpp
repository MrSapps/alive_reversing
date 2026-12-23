#pragma once

#include "../../Task.hpp"
#include <memory>

// The moves of Actions/Moves/, made as parts of other tasks (they have no offers of their own): one maker each
namespace BotAe {

// AO: run off the end of the floor he faces: the quickest way off a floor that a Slig is about to shoot along
std::unique_ptr<Task> MakeRunOffTask(bool left);
// AO: held at a run the one way until he is on the floor of the cell (x, y) and that far; easesIntoADoor: the run is let go of in time to
// be walking at x (a door gone into)
std::unique_ptr<Task> MakeRunThroughTask(bool left, s32 x, s32 y, bool easesIntoADoor);
// AO: at a run to the take-off of the running jump (an edge of the map) and up onto its ledge, with no stop
std::unique_ptr<Task> MakeRunJumpUpTask(s32 runningJump);

} // namespace BotAe
