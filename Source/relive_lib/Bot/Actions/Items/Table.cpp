#include "Table.hpp"

namespace Bot {

void FindItemActions(const WorldView& world, PossibleActions& actions)
{
    FindPickUp(world, actions);
}

} // namespace Bot
