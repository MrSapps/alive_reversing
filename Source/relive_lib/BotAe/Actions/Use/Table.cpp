#include "Table.hpp"

namespace BotAe {

void FindUseActions(const WorldView& world, PossibleActions& actions)
{
    FindPullLever(world, actions);
    FindReadStone(world, actions);
    FindLiftCallByWheel(world, actions);
    FindLiftCallByLever(world, actions);
    FindSwitchZone(world, actions);
    FindPassword(world, actions);
    FindBells(world, actions);
}

} // namespace BotAe
