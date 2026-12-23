#pragma once

#include "../Action.hpp"

// What the actions of Actions/Fleeches/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace BotAe {

void FindFleechActions(const WorldView& world, PossibleActions& actions);

} // namespace BotAe
