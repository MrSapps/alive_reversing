#include "Table.hpp"
#include "Use/Table.hpp"
#include "Items/Table.hpp"
#include "Mudokons/Table.hpp"
#include "Sligs/Table.hpp"
#include "Slogs/Table.hpp"
#include "Scrabs/Table.hpp"
#include "Paramites/Table.hpp"
#include "Fleeches/Table.hpp"

namespace BotAe {

void FindAllActions(const WorldView& world, PossibleActions& actions)
{
    FindUseActions(world, actions);
    FindItemActions(world, actions);
    FindMudokonActions(world, actions);
    FindSligActions(world, actions);
    FindSlogActions(world, actions);
    FindScrabActions(world, actions);
    FindParamiteActions(world, actions);
    FindFleechActions(world, actions);
}

} // namespace BotAe
