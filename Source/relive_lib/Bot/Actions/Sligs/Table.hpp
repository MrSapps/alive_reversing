#pragma once

#include "../Action.hpp"

// What the actions of Actions/Sligs/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace Bot {

void FindSligActions(const WorldView& world, PossibleActions& actions);

} // namespace Bot
