#include "Table.hpp"

namespace BotAe {

void FindMudokonActions(const WorldView& world, PossibleActions& actions)
{
    FindHealRing(world, actions);
    FindMudLever(world, actions);
}

} // namespace BotAe
