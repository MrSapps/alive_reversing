#pragma once

#include "../../Types.hpp"
#include "nlohmann/json_fwd.hpp"

// What the two games' music controllers hard-coded per level, as the "sound_environment" of a level (see PathInfoTypes.hpp). CONVERSION ONLY.
namespace OriginalMusic
{
// By the game's own level number (AE LevelIds, AO AO::LevelIds)
nlohmann::json AeEnvironment(s32 level);
nlohmann::json AoEnvironment(s32 level);
}
