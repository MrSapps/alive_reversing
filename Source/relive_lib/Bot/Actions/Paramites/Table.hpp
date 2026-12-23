#pragma once

#include "../Action.hpp"

// What the actions of Actions/Paramites/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace Bot {

void FindParamiteActions(const WorldView& world, PossibleActions& actions);

} // namespace Bot
