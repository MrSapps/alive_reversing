#pragma once

#include "Types.hpp"
#include "MapWrapper.hpp"
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

class FileSystem;

// Which levels exist. A level's key is its NAME everywhere in data and in saves (the folder `levels/<name>`, a TLV's next_level, a save's
// current level); the number (EReliveLevelIds) is only for code inside one session. The original game's 28 levels have their own fixed
// numbers (2000 to 2027) and are always known; every other folder of `levels/` that has a level_info.json in the data or in a mod is a mod
// level, numbered from 3000 in the order of the names (the same for one set of mods, but a number is not stable between sets: never store it).
// A name nobody has declared that data or a save mentions (a mod's door to a level of another mod) becomes a level too, so no tool loses it.
//
// A level whose files are in another level's folder (AE's five enders: the folder of their level before) has "files_in" in its level_info.json
// (a mod's ender level); the five originals are built in, so data converted before is as good as new.
// Everything here may be called from the loader threads.
class LevelRegistry final
{
public:
    static constexpr s16 kFirstModLevel = 3000;

    // The level of this name if it is known; "none" and "" are eNone
    static bool Find(const std::string& name, EReliveLevelIds& level);

    // The level of this name, made a new mod level if nobody has declared it
    static EReliveLevelIds FromName(const std::string& name);

    // The name of a level ("none" for eNone and for a number no level has)
    static std::string Name(EReliveLevelIds level);

    // True for a level that is not one of the original game's
    static bool IsModLevel(EReliveLevelIds level)
    {
        return static_cast<s16>(level) >= kFirstModLevel;
    }

    // The folder of `levels/` that holds a level's paths and cameras: its own name, or its files_in
    static std::string DataFolder(EReliveLevelIds level);

    // The level whose folder it is (the level itself unless its files are in another's)
    static EReliveLevelIds DataLevel(EReliveLevelIds level);

    // Declares a level the way its level_info.json does (files_in empty: its own folder)
    static EReliveLevelIds Declare(const std::string& name, const std::string& filesIn);

    // Reads `<basePath>/levels/*/level_info.json`: each folder with one is a level (a mod level when the game has none of that name)
    static void Scan(FileSystem& fs, const std::string& basePath);

    // A level as the data has it
    struct ListedLevel final
    {
        std::string mName;
        std::string mFilesIn; // empty: its own folder
        bool mOriginal = false;
    };

    // The levels of a data root and its mods, WITHOUT touching the registry (so a tool with its own state, the editor, can list them): the original
    // 28 first, then every folder of `<basePath>/levels/` with a level_info.json for each base path, in name order, each name once. The editor's
    // level drop-down is this list.
    static std::vector<ListedLevel> List(FileSystem& fs, const std::vector<std::string>& basePaths);

    // The names of the levels declared so far, in number order
    static std::vector<std::string> Names();

    // A save field that holds a level as a number (the original levels' numbers are fixed, so a save from before reads as it did). A mod level's
    // number is only good for the session, so its name is saved next to it (`<key>_name`) and wins on load.
    static void SaveNumber(nlohmann::json& j, const char* key, s16 number);
    static s16 LoadNumber(const nlohmann::json& j, const char* key);

    // Only the original 28 again (tests)
    static void Reset();
};

// The json of a level is its name; a name nobody has declared makes a new mod level
void to_json(nlohmann::json& j, const EReliveLevelIds& level);
void from_json(const nlohmann::json& j, EReliveLevelIds& level);
