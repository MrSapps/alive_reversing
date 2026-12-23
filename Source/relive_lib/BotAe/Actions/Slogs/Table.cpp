#include "Table.hpp"

namespace BotAe {

void FindSlogActions(const WorldView& world, PossibleActions& actions)
{
    FindDrillSlogs(world, actions);
}

} // namespace BotAe
