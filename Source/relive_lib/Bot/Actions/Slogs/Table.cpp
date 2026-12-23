#include "Table.hpp"

namespace Bot {

void FindSlogActions(const WorldView& world, PossibleActions& actions)
{
    FindDrillSlogs(world, actions);
}

} // namespace Bot
