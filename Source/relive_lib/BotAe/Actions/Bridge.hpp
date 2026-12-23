#pragma once

#include "TaskBase.hpp"
#include "Facts.hpp"
#include <memory>
#include <string>

namespace BotAe {

class Action;

// Everything that is there only because the old tasks still live beside the new actions: which cases they take, the old wording of
// the log. No action file mentions it. The whole of it goes when the old tasks do.
namespace Bridge {

// Use thing `entity` until its switch is `want`; fixedSide: 1 to use it from its right. Null: the old task takes the case.
std::unique_ptr<Task> ForUse(Bot& bot, u32 entity, s32 want, s32 fixedSide);

// The actions that are lists of steps (StepsAction). Where the finder has no such offer: an action that fails at once ("no such entity").
// Set off the rolling ball `ball`, from the cell `before` its plate.
std::unique_ptr<Task> ForRollBall(Bot& bot, u32 ball, Cell before);

// Bring the lift back to lift stop `stop` (a feature of the map) with the wheel or lever `entity`.
std::unique_ptr<Task> ForLiftCall(Bot& bot, u32 entity, s32 stop);
// Set the drills of lever `lever` on the Slogs under them, and off again.
std::unique_ptr<Task> ForDrillSlogs(Bot& bot, u32 lever);

// What the old tasks' log said
std::string TaskName(const std::string& action, u32 subject);
std::string NoEffect(const Facts& changes);
std::string NoWay(const Facts& changes);

} // namespace Bridge
} // namespace BotAe
