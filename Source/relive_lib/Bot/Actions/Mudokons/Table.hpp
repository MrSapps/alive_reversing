#pragma once

#include "../Action.hpp"

// What the actions of Actions/Mudokons/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace Bot {

void FindMudokonActions(const WorldView& world, PossibleActions& actions);

} // namespace Bot
