#include "Table.hpp"

namespace Bot {

void FindUseActions(const WorldView& world, PossibleActions& actions)
{
    FindPullLever(world, actions);
    FindReadStone(world, actions);
}

} // namespace Bot
