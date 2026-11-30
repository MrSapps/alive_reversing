#include "GameConfigMerge.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>

static const char kSwitches[] = "global_switches";

const std::vector<std::string>& GameConfigMerge::KnownSections()
{
    static const std::vector<std::string> sections = {"version", "start", "menu_level", "credits_level", "entry_greeting", "backstory_movie", "movie_select", "level_select", "demos", "global_switches", "rules", "endings"};
    return sections;
}

GameConfigMerge::Result GameConfigMerge::Merge(const std::string& gameText, const std::string& modText)
{
    Result result;
    result.mText = gameText;

    nlohmann::json game = nlohmann::json::parse(gameText, nullptr, false);
    const bool gameOk = game.is_object();
    if (gameOk)
    {
        for (auto it = game.begin(); it != game.end(); ++it)
        {
            result.mOrigins[it.key()] = Origin::eGame;
        }
    }

    if (modText.empty())
    {
        return result;
    }
    const nlohmann::json mod = nlohmann::json::parse(modText, nullptr, false);
    if (!mod.is_object())
    {
        result.mError = "the mod's game_config.json is not a json object: the game's is used";
        return result;
    }
    if (!gameOk)
    {
        // No usable game file: the mod's is all there is
        result.mText = modText;
        result.mOrigins.clear();
        for (auto it = mod.begin(); it != mod.end(); ++it)
        {
            result.mOrigins[it.key()] = Origin::eMod;
        }
        return result;
    }

    for (auto it = mod.begin(); it != mod.end(); ++it)
    {
        const std::string& key = it.key();
        if (key == "version")
        {
            continue;
        }
        if (key == kSwitches && it.value().is_array() && game.contains(kSwitches) && game[kSwitches].is_array())
        {
            nlohmann::json names = nlohmann::json::array();
            for (const auto& n : it.value())
            {
                names.push_back(n);
            }
            for (const auto& n : game[kSwitches])
            {
                if (std::find(names.begin(), names.end(), n) == names.end())
                {
                    names.push_back(n);
                }
            }
            game[kSwitches] = std::move(names);
            result.mOrigins[key] = Origin::eBoth;
            continue;
        }
        game[key] = it.value();
        result.mOrigins[key] = Origin::eMod;
    }
    result.mText = game.dump(2);
    return result;
}

GameConfigMerge::Result GameConfigMerge::MergeLayers(const std::vector<std::string>& highestFirst)
{
    Result result;
    if (highestFirst.empty())
    {
        return result;
    }
    result.mText = highestFirst.back();
    for (const auto& pair : Merge(result.mText, std::string()).mOrigins)
    {
        result.mOrigins[pair.first] = pair.second;
    }
    for (std::size_t i = highestFirst.size() - 1; i-- > 0;)
    {
        Result next = Merge(result.mText, highestFirst[i]);
        if (!next.mError.empty())
        {
            result.mError = next.mError;
            continue;
        }
        // A section a layer above has is that layer's, a section only the layers below have keeps its origin
        for (const auto& pair : next.mOrigins)
        {
            if (pair.second != Origin::eGame || !result.mOrigins.count(pair.first))
            {
                result.mOrigins[pair.first] = pair.second;
            }
        }
        result.mText = std::move(next.mText);
    }
    return result;
}
