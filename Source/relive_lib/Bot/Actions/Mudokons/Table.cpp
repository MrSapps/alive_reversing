#include "Table.hpp"

namespace Bot {

void FindMudokonActions(const WorldView& world, PossibleActions& actions)
{
    FindHealRing(world, actions);
    FindMudLever(world, actions);
}

} // namespace Bot
