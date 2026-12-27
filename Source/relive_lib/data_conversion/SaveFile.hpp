#pragma once

#include "../Types.hpp"
#include <nlohmann/json_fwd.hpp>
#include <functional>
#include <string>

class ResourceManager;
enum class EReliveLevelIds : s16;

// What the save files of both games have in common. Any *.json in the game's folder is offered as a save, so a file is never trusted: what can't be
// loaded is refused with a reason, before anything of the running game was touched.
class SaveFile final
{
public:
    // The version of the format, in every file as "version". There is no reading of other versions: a file of another one, or from before there was
    // one, is refused. So every field is required, and whoever adds a field, takes one away or changes what it means raises this number.
    // (2: the flags of the rolling balls' stoppers have a place of their own, behind the flags of version 1's third kind)
    static constexpr s32 kVersion = 2;

    // What a file says it is ("format")
    static constexpr const char_type* kAeSave = "ae_save";           // Exoddus: the quick save, which is also what the menu writes
    static constexpr const char_type* kAoSave = "ao_save";           // Oddysee: what the menu writes (AO::SaveData)
    static constexpr const char_type* kAoWorld = "ao_quicksave";     // Oddysee: the whole world (AO::Quicksave), for tools and tests

    enum class Problem
    {
        eNone,
        eDamaged,
        eOtherVersion,
        eOtherGame,
        eNoSuchPlace, // a level, path or camera the game doesn't have: a mod's save without the mod
    };

    // What the player is told
    static const char_type* Message(Problem problem);

    enum class Unversioned
    {
        eRefuse,
        // For what the player doesn't pick: the demos and the path skips that were converted before there was a version, and the scripts' own worlds
        eAllow,
    };

    // A file's name as a menu's list shows it: a long one is cut for the eye only
    static std::string ShownName(const std::string& name);

    // Writes the format and the version into a save's json
    static void AddHeader(nlohmann::json& j, const char_type* format);

    // The save in the text of a file: read takes the fields out of the json and may throw. The reason for a problem goes to the log.
    static Problem Read(const std::string& text, const char_type* format, Unversioned unversioned, const std::function<void(const nlohmann::json&)>& read);

    // Whether the game has the place a save is at, if there was no problem so far
    static Problem CheckPlace(Problem soFar, ResourceManager& resMan, EReliveLevelIds level, s32 path, s32 camera);
};
