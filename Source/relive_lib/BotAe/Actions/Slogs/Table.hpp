#pragma once

#include "../Action.hpp"
#include <memory>

// What the actions of Actions/Slogs/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace BotAe {

// The actions that only the planner's old steps make (their offers live in the giant builders): one maker each
std::unique_ptr<Action> MakeZoneSlog(u32 slog, Cell rollFrom, s32 cookFrames);
// The task is one that rolls a grenade at a Slog asleep (he flees from nothing while it is under way)
bool IsRollingAGrenadeAtASlog(const Task* task);

void FindDrillSlogs(const WorldView& world, PossibleActions& actions);
// Called for the Slogs of the stretch of the Slog `slog`, from the cell `stand` over their screen
std::unique_ptr<Action> MakeDrawSlogs(u32 slog, Cell stand);
void FindSlogActions(const WorldView& world, PossibleActions& actions);

} // namespace BotAe
