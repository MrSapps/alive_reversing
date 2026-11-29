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

// The switches of the story the original games' code set where a TLV was (see DATA_DRIVEN.md section 13): the story Glukkons'
// "done_switch", the "once_switch" of the AO wells from Lines to the temples, the "movie_switches" of the AO portals that play other movies once
// both temples are done. Written when the path is converted, and added to a path converted before (a path that has any is marked by the map's "story_switches").
// True if it changed the path.
bool WriteStorySwitches(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds level);

// The same, finding the level by the name of its folder in the data (the way the loader and the editor know it). False if there is no such level.
// The original games' tables are consulted only for data that was converted from the originals (fromOriginalData: the base data directory's own files); a path of a mod, or of
// a file whose origin is not known (the editor's), is never given another level's values: it gets the game's defaults when loaded.
bool UpgradePathByFolderName(nlohmann::json& pathRoot, const std::string& folderName);

// The same for level_info.json
// (only for the base data directory's own level_info.json, see above)
bool UpgradeLevelInfo(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level);

// AE's ender levels share the folder of the level before them: the level a path of a folder belongs to in the original tables (the same level for every other path)
EReliveLevelIds RecordLevel(EReliveLevelIds folderLevel, u32 pathId);

// The throwable the original game gave a level record's overlay id ("rock", "meat", "bone", "grenade" or "none")
const char* ThrowableForOverlayId(bool isAo, u32 overlayId);

// The object keys of the original games' single-level hacks (a Slig's eyes in Bonewerkz path 2 camera 5, the Fleech that is never made in a Mudanchee Vault ender camera, the Forest Temple's
// balls, the Mines' air explosions, the Rupture Farms hoist rocks, the Monsaic Lines' falling items' tint, the board room's gas countdown): the TLV fields the engine reads in place of asking
// the level. onlyMissing: for an older file, which has no such key (the converter writes them all, over the defaults). True if something was written.
bool WriteObjectKeys(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds folderLevel, bool onlyMissing);

// The values the converter writes for an original path of the level's folder: the path's keys, and the level's keys too (the music, the reverb, the Mudokon
// counts) if the path belongs to another level than its folder (an ender)
void WritePathKeys(nlohmann::json& map, bool isAo, EReliveLevelIds folderLevel, u16 pathId);
void WriteLevelKeys(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level);
}
