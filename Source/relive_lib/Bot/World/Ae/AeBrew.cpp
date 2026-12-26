#include "AeSide.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

// Exoddus' brew machines: what each has left.
namespace Bot {

// The machine keeps its number in the path's data (BrewMachine::VUpdate), whether its screen is loaded or not: nothing is written there before it has been, and an empty
// one writes a number no full one can have (BrewMachine's constructor reads it so)
static s32 BrewsLeft(const relive::Path_BrewMachine& machine)
{
    static const s32 kMostKept = 30;
    const s32 kept = machine.mTlvSpecificMeaning;
    return kept == 0 ? machine.mBrewCount : kept > kMostKept ? 0 : kept;
}

void AeSide::ReadTheBrewMachines(Reading& reading)
{
    World& world = reading.mWorld;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        if (world.mEntities[k].mKind == EntityKind::eBrewMachine)
        {
            world.mEntities[k].mMore = BrewsLeft(*static_cast<const relive::Path_BrewMachine*>(world.mTlvs[k]));
        }
    }
}

} // namespace Bot
