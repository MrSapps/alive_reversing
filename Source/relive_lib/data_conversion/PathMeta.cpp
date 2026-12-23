#include "stdafx.h"
#include "PathMeta.hpp"
#include "../MapWrapper.hpp"
#include "../../AliveLibAE/PathData.hpp"
#include "../../AliveLibAO/PathData.hpp"
#include "original_tables/AEOriginalTables.hpp"
#include "original_tables/AOOriginalTables.hpp"
#include "nlohmann/json.hpp"
#include "data_conversion.hpp"
#include "original_tables/OriginalMusic.hpp"
#include "original_tables/OriginalTints.hpp"
#include <stdexcept>

// The original games' tables of which throwable a path has, by the overlay id of the level record: one letter each, n(one) r(ock) m(eat) b(one) g(renade)
static const char kThrowableByOverlayAo[] = "nnngnnrnrrnrnrnrnnrnmnmnrnrrrnrnrnrnrnngngggggggngnnnn";
static const char kThrowableByOverlayAe[] = "nnnnrrrnnnnnnnnnnnrnnnrnnnrnnnrnnnnnrnnnmnnnnnmnnnmnnnrnnnnnnnnnnnnnbnnnnnbnnnbnnnbnnnbnnnbnnngnnnnngnnngnnngnnngnnnbnnnnnbnnnbnnnbnnnbnnnbnnngnnnnngnnnbnnngnnngnnngnnngnnnnnnnbnnngnnngnnngnnngnnngnnngnnngnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn";

const char* PathMeta::ThrowableForOverlayId(bool isAo, u32 overlayId)
{
    const char* table = isAo ? kThrowableByOverlayAo : kThrowableByOverlayAe;
    const u32 count = isAo ? sizeof(kThrowableByOverlayAo) - 1 : sizeof(kThrowableByOverlayAe) - 1;
    if (overlayId >= count)
    {
        return "none";
    }
    switch (table[overlayId])
    {
        case 'r': return "rock";
        case 'm': return "meat";
        case 'b': return "bone";
        case 'g': return "grenade";
        default: return "none";
    }
}

// The original path record, or null if the path is not one of the original games'
template <typename Rec>
static bool RecordIsReal(const Rec* pRec)
{
    return pRec && pRec->mBlyName && pRec->mPathData && pRec->mCollisionData;
}

static const relive::PathData* FindOriginalPath(bool isAo, EReliveLevelIds level, u16 pathId, u32* pOverlayId)
{
    if (pathId >= 99)
    {
        return nullptr;
    }
    if (isAo)
    {
        const AO::PathRoot* pRoot = AO::Path_Get_PathRoot(static_cast<s32>(MapWrapper::ToAO(level)));
        const AO::PathBlyRec* pRec = pRoot->mBlyArrayPtr ? &pRoot->mBlyArrayPtr[pathId] : nullptr;
        if (!RecordIsReal(pRec))
        {
            return nullptr;
        }
        *pOverlayId = pRec->mOverlayId & 0xFF;
        return pRec->mPathData;
    }
    const relive::PathRoot* pRoot = ::Path_Get_PathRoot(static_cast<s32>(MapWrapper::ToAE(level)));
    const relive::PathBlyRec* pRec = pRoot->mBlyArrayPtr ? &pRoot->mBlyArrayPtr[pathId] : nullptr;
    if (!RecordIsReal(pRec))
    {
        return nullptr;
    }
    *pOverlayId = pRec->mOverlayId & 0xFF;
    return pRec->mPathData;
}

EReliveLevelIds PathMeta::RecordLevel(EReliveLevelIds levelId, u32 pathId)
{
    if (levelId == EReliveLevelIds::eMudomoVault && pathId == 13)
    {
        return EReliveLevelIds::eMudomoVault_Ender;
    }
    else if (levelId == EReliveLevelIds::eMudancheeVault && (pathId == 9 || pathId == 10 || pathId == 11 || pathId == 14))
    {
        return EReliveLevelIds::eMudancheeVault_Ender;
    }
    else if (levelId == EReliveLevelIds::eFeeCoDepot && pathId == 11)
    {
        return EReliveLevelIds::eFeeCoDepot_Ender;
    }
    else if (levelId == EReliveLevelIds::eBarracks && (pathId == 11 || pathId == 16))
    {
        return EReliveLevelIds::eBarracks_Ender;
    }
    else if (levelId == EReliveLevelIds::eBonewerkz && (pathId == 14 || pathId == 9 || pathId == 12))
    {
        return EReliveLevelIds::eBonewerkz_Ender;
    }
    return levelId;
}

void PathMeta::WritePathKeys(nlohmann::json& map, bool isAo, EReliveLevelIds folderLevel, u16 pathId)
{
    const EReliveLevelIds level = isAo ? folderLevel : RecordLevel(folderLevel, pathId);
    u32 overlayId = 0;
    const relive::PathData* pData = FindOriginalPath(isAo, level, pathId, &overlayId);
    if (!pData)
    {
        return;
    }
    map["x_size"] = (pData->mTop - pData->mLeft) / pData->mGridWidth;
    map["y_size"] = (pData->mBottom - pData->mRight) / pData->mGridHeight;
    map["grid_width"] = pData->mGridWidth;
    map["grid_height"] = pData->mGridHeight;
    // The original's overlay id is only an input of the conversion: what it decided is in the file ("throwable", a door's "theme"), the id is not
    map["throwable"] = ThrowableForOverlayId(isAo, overlayId);
    if (isAo)
    {
        // The Elum is killed on the way into every path of Monsaic Lines and into the Desert's path 9 (Elum.cpp's old tests)
        map["kills_elum"] = level == EReliveLevelIds::eLines || (level == EReliveLevelIds::eDesert && pathId == 9);
    }
    if (level != folderLevel)
    {
        WriteLevelKeys(map, isAo, level);
    }
}

bool PathMeta::WriteStorySwitches(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds level)
{
    nlohmann::json& map = pathRoot.at("map");
    // 1: the story's switches; 2: and the continue point that remembers the Mudokon tally
    if (map.value("story_switches", 0) >= 2 || !map.contains("cameras"))
    {
        return false;
    }
    const u32 pathId = map.value("path_id", 0u);
    bool changed = false;
    for (nlohmann::json& camera : map["cameras"])
    {
        if (!camera.contains("map_objects"))
        {
            continue;
        }
        for (nlohmann::json& tlv : camera["map_objects"])
        {
            const std::string type = tlv.value("tlv_type", std::string());
            if (isAo && type == "continue_point" && level == EReliveLevelIds::eRuptureFarmsReturn && pathId == 19 && camera.value("name", std::string()) == "3")
            {
                // The Mudokons rescued and killed up to here are what a restart after a bad ending goes back to
                tlv["snapshot_muds"] = true;
                changed = true;
            }
            else if (!isAo && type == "glukkon")
            {
                const std::string glukkonType = tlv.value("glukkon_type", std::string());
                // Aslik, Dripik and Phleg: the FeeCo ender's, the Barracks' and the Bonewerkz's story Glukkon
                if (glukkonType == "story_aslik")
                {
                    tlv["done_switch"] = "visited_feeco_ender";
                changed = true;
                }
                else if (glukkonType == "story_dripik")
                {
                    tlv["done_switch"] = "visited_barracks";
                changed = true;
                }
                else if (glukkonType == "story_phleg")
                {
                    tlv["done_switch"] = "visited_bonewerkz";
                changed = true;
                }
            }
            else if (isAo && type == "well_express" && level == EReliveLevelIds::eLines)
            {
                const std::string on = tlv.value("on_dest_level", std::string());
                if (on == "paramonia")
                {
                    tlv["once_switch"] = "paramonia_done";
                changed = true;
                }
                else if (on == "scrabania")
                {
                    tlv["once_switch"] = "scrabania_done";
                changed = true;
                }
            }
            else if (isAo && type == "bird_portal" && !tlv.value("movie_all_done_1", std::string()).empty())
            {
                tlv["movie_switches"] = nlohmann::json::array({"paramonia_done", "scrabania_done"});
                changed = true;
            }
        }
    }
    if (changed)
    {
        map["story_switches"] = 2;
    }
    return changed;
}

// Sets a key of a TLV object (always, or only if the file has none)
static bool SetKey(nlohmann::json& object, const char* key, const nlohmann::json& value, bool onlyMissing)
{
    if (onlyMissing && object.contains(key))
    {
        return false;
    }
    object[key] = value;
    return true;
}

bool PathMeta::WriteObjectKeys(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds folderLevel, bool onlyMissing)
{
    const nlohmann::json& mapJson = pathRoot.at("map");
    const u32 pathId = mapJson.at("path_id").get<u32>();
    const EReliveLevelIds level = isAo ? folderLevel : RecordLevel(folderLevel, pathId);
    bool changed = false;
    for (nlohmann::json& camera : pathRoot.at("map").at("cameras"))
    {
        if (!camera.contains("map_objects"))
        {
            continue;
        }
        const std::string cameraName = camera.value("name", std::string());
        for (nlohmann::json& object : camera.at("map_objects"))
        {
            const std::string type = object.value("tlv_type", std::string());
            if (isAo)
            {
                if (type == "rolling_ball" && level == EReliveLevelIds::eForestTemple && pathId == 2)
                {
                    changed |= SetKey(object, "ends_as_crushed_bees", true, onlyMissing);
                    changed |= SetKey(object, "crushed_bees_x", 2522, onlyMissing);
                    changed |= SetKey(object, "crushed_bees_y", 1300, onlyMissing);
                }
                else if (type == "z_ball" && level == EReliveLevelIds::eForestTemple)
                {
                    changed |= SetKey(object, "use_start_pos_effects", true, onlyMissing);
                }
                else if (type == "hoist" && (level == EReliveLevelIds::eRuptureFarms || level == EReliveLevelIds::eRuptureFarmsReturn))
                {
                    changed |= SetKey(object, "rocks", "RuptureFarms", onlyMissing);
                }
                else if (type == "falling_item" && level == EReliveLevelIds::eLines)
                {
                    changed |= SetKey(object, "tinted", true, onlyMissing);
                    changed |= SetKey(object, "tint_r", 77, onlyMissing);
                    changed |= SetKey(object, "tint_g", 120, onlyMissing);
                    changed |= SetKey(object, "tint_b", 190, onlyMissing);
                }
                else if (type == "door" && level != EReliveLevelIds::eRuptureFarmsReturn && (object.value("door_type", std::string()) == "trial_door" || object.value("door_type", std::string()) == "hub_door"))
                {
                    changed |= SetKey(object, "exit_half_scale", true, onlyMissing);
                }
                else if (type == "gas_countdown" && onlyMissing && object.value("gas_countdown_timer", 0) == 0 && object.value("stop_timer_switch_id", 0) == 0)
                {
                    // An older file: AO's TLV had neither (the board room's values)
                    object["gas_countdown_timer"] = 3600;
                    object["stop_timer_switch_id"] = 70;
                    changed = true;
                }
            }
            else
            {
                // Every Slig made while that camera was the current one: the Slig TLVs there and the bounds that make the Sligs of the TLVs they find (the Sligs of other cameras too)
                if ((type == "slig" || type == "slig_bound_left" || type == "slig_bound_right" || type == "slig_persist") && level == EReliveLevelIds::eBonewerkz && pathId == 2 && cameraName == "5")
                {
                    changed |= SetKey(object, "no_eyes_x_offset", true, onlyMissing);
                }
                else if (type == "fleech" && level == EReliveLevelIds::eMudancheeVault_Ender && pathId == 9 && cameraName == "4")
                {
                    changed |= SetKey(object, "disabled", true, onlyMissing);
                }
                else if (type == "lift_point" && (level == EReliveLevelIds::eNecrum || level == EReliveLevelIds::eMudomoVault || level == EReliveLevelIds::eMudomoVault_Ender || level == EReliveLevelIds::eMudancheeVault
                                                  || level == EReliveLevelIds::eMudancheeVault_Ender))
                {
                    // The wheel of these levels' lifts squeaks on every frame of its turn, and in Necrum's it is drawn in front of the platform
                    changed |= SetKey(object, "wheel_squeaks_every_frame", true, onlyMissing);
                    changed |= SetKey(object, "wheel_in_front_of_lift", level == EReliveLevelIds::eNecrum, onlyMissing);
                }
                else if (type == "death_drop" && level == EReliveLevelIds::eMines)
                {
                    changed |= SetKey(object, "silent_for_mine_car", true, onlyMissing);
                }
                else if (type == "explosion_set" && level == EReliveLevelIds::eMines)
                {
                    changed |= SetKey(object, "air_explosions", true, onlyMissing);
                }
            }
        }
    }
    return changed;
}

static bool UpgradePathKeys(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds level)
{
    const bool storyChanged = PathMeta::WriteStorySwitches(pathRoot, isAo, level);
    nlohmann::json& map = pathRoot.at("map");
    const u16 pathId = map.at("path_id").get<u16>();
    // An ender's path says its own level's music too
    const bool needsLevelKeys = !isAo && PathMeta::RecordLevel(level, pathId) != level && (!map.contains("sound_environment") || !map.contains("world_rules") || !map.contains("tints"));
    if (!needsLevelKeys && map.contains("grid_width") && map.contains("grid_height") && map.contains("x_size") && map.contains("y_size") && map.contains("throwable") && (!isAo || map.contains("kills_elum")))
    {
        return storyChanged;
    }
    nlohmann::json original = nlohmann::json::object();
    PathMeta::WritePathKeys(original, isAo, level, pathId);
    bool changed = storyChanged;
    for (auto it = original.begin(); it != original.end(); ++it)
    {
        if (!map.contains(it.key()))
        {
            map[it.key()] = it.value();
            changed = true;
        }
    }
    return changed;
}

bool PathMeta::UpgradePath(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds level)
{
    // The path's keys, and the TLV keys of the single-level hacks (which only the original data's files get)
    const bool pathChanged = UpgradePathKeys(pathRoot, isAo, level);
    const bool objectsChanged = WriteObjectKeys(pathRoot, isAo, level, true);
    return pathChanged || objectsChanged;
}

bool PathMeta::UpgradePathByFolderName(nlohmann::json& pathRoot, const std::string& folderName)
{
    const bool isAo = pathRoot.value("game", std::string("AE")) == "AO";
    for (s32 i = 0; i < 17; i++)
    {
        if (isAo)
        {
            if (i >= 16)
            {
                break;
            }
            if (folderName == ToString(static_cast<AO::LevelIds>(i)))
            {
                return UpgradePath(pathRoot, true, MapWrapper::FromAO(static_cast<AO::LevelIds>(i)));
            }
        }
        else
        {
            if (folderName == ToString(static_cast<::LevelIds>(i)))
            {
                return UpgradePath(pathRoot, false, MapWrapper::FromAE(static_cast<::LevelIds>(i)));
            }
        }
    }
    return false;
}

// AE: how many Mudokons the Mines etc. have, by the level's number (the original table has 15 entries: the credits and the test level have none)
static const s16 kAeMudsInLevel[15] = {0, 75, 10, 5, 14, 26, 49, 14, 31, 90, 90, 5, 26, 49, 31};

void PathMeta::WriteLevelKeys(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level)
{
    if (isAo)
    {
        const AO::PathRoot* pRoot = AO::Path_Get_PathRoot(static_cast<s32>(MapWrapper::ToAO(level)));
        levelInfo["reverb"] = pRoot->mReverb;
        levelInfo["background_music"] = pRoot->mBgMusicId;
        levelInfo["sound_environment"] = OriginalMusic::AoEnvironment(static_cast<s32>(MapWrapper::ToAO(level)));
        // The Board Room has no purple light effect; the Stock Yards' alarm does not flash
        levelInfo["world_rules"] = {{"purple_light", level != EReliveLevelIds::eBoardRoom}, {"alarm_flash", level != EReliveLevelIds::eStockYards && level != EReliveLevelIds::eStockYardsReturn},
                                    // The music goes on into the return to Rupture Farms and the two nests
                                    {"keep_sound_channels", level == EReliveLevelIds::eRuptureFarmsReturn || level == EReliveLevelIds::eForestChase || level == EReliveLevelIds::eDesertEscape}};
        levelInfo["mudokons"] = {{"total", 99}, {"good_ending", 50}, {"bad_ending", 75}, {"in_level", 0}};
        OriginalTints::Write(levelInfo, true, level);
    }
    else
    {
        const s32 lvl = static_cast<s32>(MapWrapper::ToAE(level));
        const relive::PathRoot* pRoot = ::Path_Get_PathRoot(lvl);
        levelInfo["reverb"] = pRoot->mReverb;
        levelInfo["background_music"] = pRoot->mBgMusicId;
        levelInfo["sound_environment"] = OriginalMusic::AeEnvironment(lvl);
        levelInfo["world_rules"] = {{"purple_light", true}, {"alarm_flash", true}};
        levelInfo["mudokons"] = {{"total", 300}, {"good_ending", 150}, {"bad_ending", 255}, {"in_level", lvl < 15 ? kAeMudsInLevel[lvl] : 0}};
        OriginalTints::Write(levelInfo, false, level);
    }
}

bool PathMeta::UpgradeLevelInfo(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level)
{
    if (levelInfo.contains("reverb") && levelInfo.contains("background_music") && levelInfo.contains("mudokons") && levelInfo.contains("sound_environment") && levelInfo.contains("world_rules") && levelInfo.contains("tints") && levelInfo.contains("palettes") && (!isAo || levelInfo["world_rules"].contains("keep_sound_channels")))
    {
        return false;
    }
    nlohmann::json original = nlohmann::json::object();
    WriteLevelKeys(original, isAo, level);
    bool changed = false;
    for (auto it = original.begin(); it != original.end(); ++it)
    {
        if (!levelInfo.contains(it.key()))
        {
            levelInfo[it.key()] = it.value();
            changed = true;
        }
    }
    // A key of the rules that were written before it
    if (isAo && levelInfo["world_rules"].is_object() && !levelInfo["world_rules"].contains("keep_sound_channels") && original.contains("world_rules"))
    {
        levelInfo["world_rules"]["keep_sound_channels"] = original["world_rules"].value("keep_sound_channels", false);
        changed = true;
    }
    return changed;
}
