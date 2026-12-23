#include "stdafx.h"
#include "LevelRegistry.hpp"
#include "data_conversion/file_system.hpp"
#include "FatalError.hpp"
#include "logger.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <map>
#include <mutex>

struct LevelRow final
{
    EReliveLevelIds mLevel;
    const char* mName;
    EReliveLevelIds mFilesIn;
};

// The original game's levels: the names are the folders and the json names, the enders' files are in the level before
static const LevelRow kOriginalLevels[] = {
    {EReliveLevelIds::eMenu, "menu", EReliveLevelIds::eNone},
    {EReliveLevelIds::eMines, "mines", EReliveLevelIds::eNone},
    {EReliveLevelIds::eNecrum, "necrum", EReliveLevelIds::eNone},
    {EReliveLevelIds::eMudomoVault, "mudomo_vault", EReliveLevelIds::eNone},
    {EReliveLevelIds::eMudancheeVault, "mudanchee_vault", EReliveLevelIds::eNone},
    {EReliveLevelIds::eFeeCoDepot, "feeco_depot", EReliveLevelIds::eNone},
    {EReliveLevelIds::eBarracks, "barracks", EReliveLevelIds::eNone},
    {EReliveLevelIds::eMudancheeVault_Ender, "mudanchee_vault_ender", EReliveLevelIds::eMudancheeVault},
    {EReliveLevelIds::eBonewerkz, "bonewerkz", EReliveLevelIds::eNone},
    {EReliveLevelIds::eBrewery, "brewery", EReliveLevelIds::eNone},
    {EReliveLevelIds::eBrewery_Ender, "brewery_ender", EReliveLevelIds::eNone},
    {EReliveLevelIds::eMudomoVault_Ender, "mudomo_vault_ender", EReliveLevelIds::eMudomoVault},
    {EReliveLevelIds::eFeeCoDepot_Ender, "feeco_depot_ender", EReliveLevelIds::eFeeCoDepot},
    {EReliveLevelIds::eBarracks_Ender, "barracks_ender", EReliveLevelIds::eBarracks},
    {EReliveLevelIds::eBonewerkz_Ender, "bonewerkz_ender", EReliveLevelIds::eBonewerkz},
    {EReliveLevelIds::eCredits, "credits", EReliveLevelIds::eNone},
    {EReliveLevelIds::eRuptureFarms, "rupture_farms", EReliveLevelIds::eNone},
    {EReliveLevelIds::eLines, "monsaic_lines", EReliveLevelIds::eNone},
    {EReliveLevelIds::eForest, "paramonia", EReliveLevelIds::eNone},
    {EReliveLevelIds::eForestTemple, "paramonia_temple", EReliveLevelIds::eNone},
    {EReliveLevelIds::eStockYards, "stock_yards", EReliveLevelIds::eNone},
    {EReliveLevelIds::eStockYardsReturn, "stock_yards_return", EReliveLevelIds::eNone},
    {EReliveLevelIds::eDesert, "scrabania", EReliveLevelIds::eNone},
    {EReliveLevelIds::eDesertTemple, "scrabania_temple", EReliveLevelIds::eNone},
    {EReliveLevelIds::eBoardRoom, "board_room", EReliveLevelIds::eNone},
    {EReliveLevelIds::eRuptureFarmsReturn, "rupture_farms_return", EReliveLevelIds::eNone},
    {EReliveLevelIds::eForestChase, "paramonia_temple_escape", EReliveLevelIds::eNone},
    {EReliveLevelIds::eDesertEscape, "scrabania_temple_escape", EReliveLevelIds::eNone},
};

struct LevelState final
{
    std::map<std::string, EReliveLevelIds> mByName;
    std::map<s16, std::string> mNames;
    std::map<s16, EReliveLevelIds> mFilesIn;
    s16 mNextMod = LevelRegistry::kFirstModLevel;
    bool mInitialised = false;
};

static std::mutex sMutex;
static LevelState sState;

// The caller holds the mutex
static void EnsureOriginals()
{
    if (sState.mInitialised)
    {
        return;
    }
    sState.mInitialised = true;
    for (const LevelRow& row : kOriginalLevels)
    {
        sState.mByName[row.mName] = row.mLevel;
        sState.mNames[static_cast<s16>(row.mLevel)] = row.mName;
        if (row.mFilesIn != EReliveLevelIds::eNone)
        {
            sState.mFilesIn[static_cast<s16>(row.mLevel)] = row.mFilesIn;
        }
    }
}

// The caller holds the mutex
static EReliveLevelIds AddLevel(const std::string& name)
{
    const auto it = sState.mByName.find(name);
    if (it != sState.mByName.end())
    {
        return it->second;
    }
    const EReliveLevelIds level = static_cast<EReliveLevelIds>(sState.mNextMod++);
    sState.mByName[name] = level;
    sState.mNames[static_cast<s16>(level)] = name;
    LOG_INFO("Level \"%s\" is a mod level (number %d)", name.c_str(), static_cast<s32>(level));
    return level;
}

bool LevelRegistry::Find(const std::string& name, EReliveLevelIds& level)
{
    if (name.empty() || name == "none")
    {
        level = EReliveLevelIds::eNone;
        return true;
    }
    std::lock_guard<std::mutex> lock(sMutex);
    EnsureOriginals();
    const auto it = sState.mByName.find(name);
    if (it == sState.mByName.end())
    {
        return false;
    }
    level = it->second;
    return true;
}

EReliveLevelIds LevelRegistry::FromName(const std::string& name)
{
    if (name.empty() || name == "none")
    {
        return EReliveLevelIds::eNone;
    }
    std::lock_guard<std::mutex> lock(sMutex);
    EnsureOriginals();
    return AddLevel(name);
}

std::string LevelRegistry::Name(EReliveLevelIds level)
{
    std::lock_guard<std::mutex> lock(sMutex);
    EnsureOriginals();
    const auto it = sState.mNames.find(static_cast<s16>(level));
    return it == sState.mNames.end() ? "none" : it->second;
}

EReliveLevelIds LevelRegistry::DataLevel(EReliveLevelIds level)
{
    std::lock_guard<std::mutex> lock(sMutex);
    EnsureOriginals();
    const auto it = sState.mFilesIn.find(static_cast<s16>(level));
    return it == sState.mFilesIn.end() ? level : it->second;
}

std::string LevelRegistry::DataFolder(EReliveLevelIds level)
{
    return Name(DataLevel(level));
}

EReliveLevelIds LevelRegistry::Declare(const std::string& name, const std::string& filesIn)
{
    std::lock_guard<std::mutex> lock(sMutex);
    EnsureOriginals();
    const EReliveLevelIds level = AddLevel(name);
    if (!filesIn.empty() && filesIn != name)
    {
        sState.mFilesIn[static_cast<s16>(level)] = AddLevel(filesIn);
    }
    return level;
}

// The folders of one base path that are levels, as (name, files_in) in name order
static std::vector<std::pair<std::string, std::string>> LevelFolders(FileSystem& fs, const std::string& basePath)
{
    std::vector<std::string> folders;
    const std::string levelsDir = basePath + "/levels";
    fs.EnumerateSubDirectories(levelsDir.c_str(), [&folders](const char_type* name, u32) { folders.push_back(name); });
    std::sort(folders.begin(), folders.end());
    std::vector<std::pair<std::string, std::string>> result;
    for (const std::string& folder : folders)
    {
        FileSystem::Path infoPath(levelsDir);
        infoPath.Append(folder).Append("level_info.json");
        const std::string text = fs.LoadToString(infoPath);
        if (text.empty())
        {
            continue;
        }
        std::string filesIn;
        const nlohmann::json info = nlohmann::json::parse(text, nullptr, false);
        if (!info.is_discarded() && info.is_object() && info.contains("files_in") && info["files_in"].is_string())
        {
            filesIn = info["files_in"].get<std::string>();
        }
        result.emplace_back(folder, filesIn);
    }
    return result;
}

void LevelRegistry::Scan(FileSystem& fs, const std::string& basePath)
{
    for (const auto& level : LevelFolders(fs, basePath))
    {
        Declare(level.first, level.second);
    }
}

std::vector<LevelRegistry::ListedLevel> LevelRegistry::List(FileSystem& fs, const std::vector<std::string>& basePaths)
{
    std::vector<ListedLevel> result;
    for (const LevelRow& row : kOriginalLevels)
    {
        ListedLevel level;
        level.mName = row.mName;
        level.mOriginal = true;
        if (row.mFilesIn != EReliveLevelIds::eNone)
        {
            for (const LevelRow& parent : kOriginalLevels)
            {
                if (parent.mLevel == row.mFilesIn)
                {
                    level.mFilesIn = parent.mName;
                }
            }
        }
        result.push_back(level);
    }
    for (const std::string& basePath : basePaths)
    {
        for (const auto& found : LevelFolders(fs, basePath))
        {
            const bool known = std::any_of(result.begin(), result.end(), [&found](const ListedLevel& l) { return l.mName == found.first; });
            if (!known)
            {
                ListedLevel level;
                level.mName = found.first;
                level.mFilesIn = found.second;
                result.push_back(level);
            }
        }
    }
    return result;
}

std::vector<std::string> LevelRegistry::Names()
{
    std::lock_guard<std::mutex> lock(sMutex);
    EnsureOriginals();
    std::vector<std::string> result;
    for (const auto& n : sState.mNames)
    {
        result.push_back(n.second);
    }
    return result;
}

void LevelRegistry::SaveNumber(nlohmann::json& j, const char* key, s16 number)
{
    j[key] = number;
    const EReliveLevelIds level = static_cast<EReliveLevelIds>(number);
    if (IsModLevel(level))
    {
        j[std::string(key) + "_name"] = Name(level);
    }
}

s16 LevelRegistry::LoadNumber(const nlohmann::json& j, const char* key)
{
    const std::string nameKey = std::string(key) + "_name";
    if (j.contains(nameKey) && j[nameKey].is_string())
    {
        return static_cast<s16>(FromName(j[nameKey].get<std::string>()));
    }
    return j.at(key).get<s16>();
}

void LevelRegistry::Reset()
{
    std::lock_guard<std::mutex> lock(sMutex);
    sState = LevelState();
}

// What the json of a level is: its name. A name the game has not heard of is a new mod level, so no tool loses a level it does not know.
void to_json(nlohmann::json& j, const EReliveLevelIds& level)
{
    j = LevelRegistry::Name(level);
}

void from_json(const nlohmann::json& j, EReliveLevelIds& level)
{
    if (j.is_string())
    {
        level = LevelRegistry::FromName(j.get<std::string>());
    }
    else if (j.is_number_integer())
    {
        level = static_cast<EReliveLevelIds>(j.get<s32>());
    }
    else
    {
        level = EReliveLevelIds::eNone;
    }
}
