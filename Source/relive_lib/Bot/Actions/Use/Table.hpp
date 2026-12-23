#pragma once

#include "../Action.hpp"

// What the actions of Actions/Use/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace Bot {

void FindPullLever(const WorldView& world, PossibleActions& actions);
void FindReadStone(const WorldView& world, PossibleActions& actions);
void FindLiftCallByWheel(const WorldView& world, PossibleActions& actions);
void FindLiftCallByLever(const WorldView& world, PossibleActions& actions);
void FindUseActions(const WorldView& world, PossibleActions& actions);

} // namespace Bot
