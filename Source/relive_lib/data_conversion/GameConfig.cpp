#include "stdafx.h"
#include "GameConfig.hpp"
#include "nlohmann/json.hpp"

std::string GameConfig::OriginalText(bool isAo)
{
    nlohmann::json names = nlohmann::json::array();
    if (isAo)
    {
        // AO Abe's saved flags: the two temples done, and the Shrykull from the big face
        for (const char* name : {"paramonia_done", "scrabania_done", "shrykull_to_give", "got_shrykull"})
        {
            names.push_back(name);
        }
    }
    else
    {
        // AE: the two trials (Abe's saved flags) and the story Glukkons (the quicksave's world info)
        for (const char* name : {"mudanchee_done", "mudomo_done", "visited_bonewerkz", "visited_barracks", "visited_feeco_ender"})
        {
            names.push_back(name);
        }
    }
    nlohmann::json j;
    j["version"] = 1;
    j["global_switches"] = names;
    return j.dump(2);
}

void GameConfig::Write(FileSystem& fs, const FileSystem::Path& dataDir, bool isAo)
{
    FileSystem::Path file = dataDir;
    file.Append("game_config.json");
    const std::string text = OriginalText(isAo);
    fs.Save(file, std::vector<u8>(text.begin(), text.end()));
}
