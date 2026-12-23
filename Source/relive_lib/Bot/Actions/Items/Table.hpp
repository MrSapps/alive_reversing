#pragma once

#include "../Action.hpp"

// What the actions of Actions/Items/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace Bot {

void FindPickUp(const WorldView& world, PossibleActions& actions);
void FindRollBall(const WorldView& world, PossibleActions& actions);
void FindItemActions(const WorldView& world, PossibleActions& actions);

} // namespace Bot
