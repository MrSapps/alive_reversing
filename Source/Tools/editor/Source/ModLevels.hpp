#pragma once

#include <QString>
#include <QStringList>
#include <string>
#include <vector>
#include "nlohmann/json_fwd.hpp"

// What a mod's levels are on disk, and the operations on them that do not need a window: a level is a folder `<mod>/levels/<name>/` with a level_info.json (and its paths in subfolders); other levels
// name it in the doors, wells, portals and hand stones of their paths (`next_level` and the like: a string value under a key that has "level" in it) and the game config names it in its rules, endings,
// start, menu, credits and lists. The window uses these for Add, Rename and Delete level in the mod tree.
class ModLevels
{
public:
    // Letters, digits and _ (the name of a folder and the value in the files; the games' own are lower case)
    static bool IsValidName(const QString& name);

    // Makes the level: the folder is made as a temporary one next to it and renamed into place, so nothing half made is ever there. level_info.json is a copy of `copyInfoFile` (another level's, with its
    // paths list emptied) or the defaults. False and `error` if the name is not valid, a level of the mod has it, or the folder could not be made.
    static bool Create(const QString& modDirectory, const QString& name, const QString& copyInfoFile, QString* error);

    // The strings of a json that name the level (a string under a key with "level" in it, or "from")
    static int CountLevel(const nlohmann::json& json, const std::string& level);
    // Changes them to another name; how many were changed
    static int RewriteLevel(nlohmann::json& json, const std::string& from, const std::string& to);

    // Every file of the mod that names the level, as it is on disk: the path files of every level and game_config.json
    struct FileUse final
    {
        QString mFile;
        int mCount = 0;
    };
    static std::vector<FileUse> UsesOnDisk(const QString& modDirectory, const std::string& level);
    // The path files of the mod (every level_info.json folder's numbered subfolders)
    static QStringList PathFiles(const QString& modDirectory);

    // Takes the level's folder out of levels/ without deleting anything: it goes to <mod>/deleted_levels/<name> (a number is added if that is taken). False and `error` if it could not.
    static bool MoveToDeleted(const QString& modDirectory, const QString& name, QString* movedTo, QString* error);
};
