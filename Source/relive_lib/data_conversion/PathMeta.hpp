#pragma once

#include "../Types.hpp"
#include "nlohmann/json_fwd.hpp"
#include <string>

enum class EReliveLevelIds : s16;

// What the two original games hard-coded per level and per path, as the data the engine reads: written into the level's level_info.json and each path's
// path.json by the converter, and added to an older file in memory when it is loaded (see ResourceManager's path loading). CONVERSION ONLY: the engine
// itself never includes this; it reads the keys.
//
// path.json "map": "x_size", "y_size" (cameras across and down), "grid_width", "grid_height" (a camera's size in game units), "overlay_id", "throwable"
// level_info.json: "reverb", "background_music" (-1: none), "mudokons": {"total", "good_ending", "bad_ending", "in_level"}
namespace PathMeta
{
// Adds what path.json lacks of the original path (level, path id) to the json's "map". False if the path is not one of the originals or nothing was missing.
bool UpgradePath(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds level);

// The same, finding the level by the name of its folder in the data (the way the loader and the editor know it). False if there is no such level.
// The original games' tables are consulted only for data that was converted from the originals (fromOriginalData: the base data directory's own files); a path of a mod, or of
// a file whose origin is not known (the editor's), is never given another level's values: it gets the game's defaults when loaded.
bool UpgradePathByFolderName(nlohmann::json& pathRoot, const std::string& folderName, bool fromOriginalData);

// The same for level_info.json
// (only for the base data directory's own level_info.json, see above)
bool UpgradeLevelInfo(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level);

// AE's ender levels share the folder of the level before them: the level a path of a folder belongs to in the original tables (the same level for every other path)
EReliveLevelIds RecordLevel(EReliveLevelIds folderLevel, u32 pathId);

// AE: a status board that is hidden does nothing but say which Zulag the camera is in and how many Mudokons that area has (its constructor sets
// gZulagNumber and gMudokonsInArea). That is the camera's property, not an object: this takes the hidden boards out of the cameras' objects (the converter's
// marker objects, or the "hide_board": true of a path from before) and writes "zulag_number" and "muds_in_area" on the camera. A shown board loses its
// "hide_board". A camera that loads sets the two before its objects are made, so a shown board of the same camera that comes later still wins, as it did; a hidden
// board after a shown one would not, and is an error. True if anything changed.
bool AreaBoardsToCameras(nlohmann::json& camerasArray, u32 pathId);

// The throwable the original game gave a level record's overlay id ("rock", "meat", "bone", "grenade" or "none")
const char* ThrowableForOverlayId(bool isAo, u32 overlayId);

// The values the converter writes for an original path of the level's folder: the path's keys, and the level's keys too (the music, the reverb, the Mudokon
// counts) if the path belongs to another level than its folder (an ender)
void WritePathKeys(nlohmann::json& map, bool isAo, EReliveLevelIds folderLevel, u16 pathId);
void WriteLevelKeys(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level);
}
