#pragma once

#include "Action.hpp"

// Every action there is, as the planner will ask for them: the folders' tables, in this order (the order of the offers decides plans).
namespace BotAe {

void FindAllActions(const WorldView& world, PossibleActions& actions);

} // namespace BotAe
