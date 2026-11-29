#include "stdafx.h"
#include "PathMeta.hpp"
#include "../MapWrapper.hpp"
#include "../../AliveLibAE/PathData.hpp"
#include "../../AliveLibAO/PathData.hpp"
#include "nlohmann/json.hpp"
#include "data_conversion.hpp"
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
    map["overlay_id"] = overlayId;
    map["throwable"] = ThrowableForOverlayId(isAo, overlayId);
    if (level != folderLevel)
    {
        WriteLevelKeys(map, isAo, level);
    }
}

bool PathMeta::UpgradePath(nlohmann::json& pathRoot, bool isAo, EReliveLevelIds level)
{
    nlohmann::json& map = pathRoot.at("map");
    if (map.contains("grid_width") && map.contains("grid_height") && map.contains("x_size") && map.contains("y_size") && map.contains("throwable"))
    {
        return false;
    }
    const u16 pathId = map.at("path_id").get<u16>();
    nlohmann::json original = nlohmann::json::object();
    WritePathKeys(original, isAo, level, pathId);
    bool changed = false;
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

bool PathMeta::AreaBoardsToCameras(nlohmann::json& camerasArray, u32 pathId)
{
    bool changed = false;
    for (nlohmann::json& camera : camerasArray)
    {
        nlohmann::json& objects = camera["map_objects"];
        bool sawShown = false;
        nlohmann::json kept = nlohmann::json::array();
        for (nlohmann::json& object : objects)
        {
            if (object.at("tlv_type") == "lcd_status_board" && object.contains("hide_board"))
            {
                changed = true;
                if (object.at("hide_board").get<bool>())
                {
                    if (sawShown)
                    {
                        throw std::runtime_error("path " + std::to_string(pathId) + " camera " + camera.at("name").get<std::string>() + " has a hidden status board after a shown one: the camera property cannot say that");
                    }
                    camera["zulag_number"] = object.at("zulag_number");
                    camera["muds_in_area"] = object.at("number_of_muds");
                    continue;
                }
                object.erase("hide_board");
                sawShown = true;
            }
            else if (object.at("tlv_type") == "lcd_status_board")
            {
                sawShown = true;
            }
            kept.push_back(object);
        }
        objects = std::move(kept);
    }
    return changed;
}

bool PathMeta::UpgradePathByFolderName(nlohmann::json& pathRoot, const std::string& folderName, bool fromOriginalData)
{
    if (!fromOriginalData)
    {
        return false;
    }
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
        levelInfo["mudokons"] = {{"total", 99}, {"good_ending", 50}, {"bad_ending", 75}, {"in_level", 0}};
    }
    else
    {
        const s32 lvl = static_cast<s32>(MapWrapper::ToAE(level));
        const relive::PathRoot* pRoot = ::Path_Get_PathRoot(lvl);
        levelInfo["reverb"] = pRoot->mReverb;
        levelInfo["background_music"] = pRoot->mBgMusicId;
        levelInfo["mudokons"] = {{"total", 300}, {"good_ending", 150}, {"bad_ending", 255}, {"in_level", lvl < 15 ? kAeMudsInLevel[lvl] : 0}};
    }
}

bool PathMeta::UpgradeLevelInfo(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level)
{
    if (levelInfo.contains("reverb") && levelInfo.contains("background_music") && levelInfo.contains("mudokons"))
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
    return changed;
}
