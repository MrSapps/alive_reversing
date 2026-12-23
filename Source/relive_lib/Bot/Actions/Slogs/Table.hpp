#pragma once

#include "../Action.hpp"

// What the actions of Actions/Slogs/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace Bot {

void FindSlogActions(const WorldView& world, PossibleActions& actions);

} // namespace Bot
