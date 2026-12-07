#pragma once

#include <map>
#include <string>
#include <vector>

// The game_config.json a game runs with is the game's file with the mod's laid over it, section by section (DATA_DRIVEN.md section 16). Engine free (nlohmann only), so
// the editor shows the same result as the engine.
//
//  - A top-level section the mod's file has (even an empty array or object) is the mod's, whole: the game's section is not looked at. That is how a mod says "none".
//  - A section the mod's file does not have comes from the game's file.
//  - "global_switches" is the exception: the mod's names (in its order, so their slots stay as they were), then the game's names it did not list. A mod can add switches, it
//    cannot undeclare one the game's rules and levels use.
//  - "version" is the game's.
namespace GameConfigMerge
{
// Where a top-level section of the effective file came from
enum class Origin
{
    eGame, // the mod's file does not have it
    eMod,  // the mod's file has it (replaces the game's)
    eBoth, // global_switches: the mod's names and the game's that it did not list
};

struct Result final
{
    // The effective file (the game's text unchanged if the mod's is empty or is not json)
    std::string mText;
    // Every top-level section of mText and where it came from
    std::map<std::string, Origin> mOrigins;
    // Set if the mod's text could not be read as a json object (then mText is the game's)
    std::string mError;
};

// The file with `modText` laid over `gameText`. An empty modText is no mod file.
Result Merge(const std::string& gameText, const std::string& modText);

// The same for several layers: the texts in priority order (the first is the highest, the last the game's)
Result MergeLayers(const std::vector<std::string>& highestFirst);

// The top-level sections the game's own file has (what a mod's file may replace), in the order the converter writes them
const std::vector<std::string>& KnownSections();
} // namespace GameConfigMerge
