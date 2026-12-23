#include "Table.hpp"

namespace BotAe {

void FindItemActions(const WorldView& world, PossibleActions& actions)
{
    FindPickUp(world, actions);
    FindRollBall(world, actions);
}

} // namespace BotAe
