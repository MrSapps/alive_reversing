#include "stdafx.h"
#include "GameConfig.hpp"
#include "nlohmann/json.hpp"

// A rule of the original games, written as the JSON a mod author would write
static nlohmann::json Rule(nlohmann::json trigger, const char* triggerName, nlohmann::json rest)
{
    nlohmann::json r = std::move(rest);
    r[triggerName] = std::move(trigger);
    return r;
}

std::string GameConfig::OriginalText(bool isAo)
{
    using nlohmann::json;
    json names = json::array();
    json rules = json::array();
    if (isAo)
    {
        // AO Abe's saved flags: the two temples done, and the Shrykull from the big face
        for (const char* name : {"paramonia_done", "scrabania_done", "shrykull_to_give", "got_shrykull"})
        {
            names.push_back(name);
        }
        // Going to Lines with both temples done: the Shrykull is to be given; in Lines it is given once (Abe.cpp)
        rules.push_back(Rule({{"level", "monsaic_lines"}}, "while_going_to", {{"when", {"paramonia_done", "scrabania_done"}}, {"unless", {"shrykull_to_give"}}, {"sets", {"shrykull_to_give"}}}));
        rules.push_back(Rule({{"level", "monsaic_lines"}}, "while_in", {{"when", {"shrykull_to_give"}}, {"unless", {"got_shrykull"}}, {"abilities", {{{"name", "shrykull"}, {"ring_frames", 32000}}}}, {"sets", {"got_shrykull"}}}));
    }
    else
    {
        // AE: the two trials (Abe's saved flags) and the story Glukkons (the quicksave's world info)
        for (const char* name : {"mudanchee_done", "mudomo_done", "visited_bonewerkz", "visited_barracks", "visited_feeco_ender"})
        {
            names.push_back(name);
        }
        // The trials are done when Abe goes from their enders to Necrum
        rules.push_back(Rule({{"level", "necrum"}, {"from", "mudanchee_vault_ender"}}, "on_arrive", {{"sets", {"mudanchee_done"}}}));
        rules.push_back(Rule({{"level", "necrum"}, {"from", "mudomo_vault_ender"}}, "on_arrive", {{"sets", {"mudomo_done"}}}));
        // With both done, in Necrum, Abe gets the healing power and they are used up
        rules.push_back(Rule({{"level", "necrum"}}, "while_in", {{"when", {"mudanchee_done", "mudomo_done"}}, {"clears", {"mudomo_done", "mudanchee_done"}}, {"abilities", {{{"name", "healing"}, {"ring_frames", 200000}}}}}));
        // A door of a vault ender, with the other trial done, sends Abe back to Necrum (path 3 camera 10) with the movie
        const json go = {{"level", "necrum"}, {"path", 3}, {"camera", 10}, {"movie", "REWARD.DDV"}, {"x", 2287}, {"y", 800}};
        rules.push_back(Rule({{"level", "mudomo_vault_ender"}, {"path", 13}, {"camera", 14}}, "on_camera", {{"when", {"mudanchee_done"}}, {"go", go}}));
        rules.push_back(Rule({{"level", "mudanchee_vault_ender"}, {"path", 11}, {"camera", 2}}, "on_camera", {{"when", {"mudomo_done"}}, {"go", go}}));
        // FeeCo Depot's doors, as each is made: which are shut, and the switches of the electric walls
        auto door = [&](s32 id, json rest) { rules.push_back(Rule({{"level", "feeco_depot"}, {"door_id", id}}, "on_door", std::move(rest))); };
        door(30000, {{"when", {"visited_bonewerkz"}}, {"door", "closed"}});
        door(30001, {{"when", {"visited_barracks"}}, {"door", "closed"}});
        door(30004, {{"when", {"visited_barracks"}}, {"door", "closed"}});
        door(30002, {{"when", {"visited_bonewerkz"}}, {"sets", {255}}});
        door(30002, {{"when", {"visited_barracks"}}, {"sets", {254}}});
        door(30002, {{"when", {"visited_feeco_ender"}}, {"clears", {255, 254}}});
        door(30003, {{"when", {"visited_bonewerkz", "visited_barracks", "visited_feeco_ender"}}, {"door", "open"}});
        door(30003, {{"when", {"visited_bonewerkz"}}, {"sets", {250}}});
        door(30003, {{"when", {"visited_barracks"}}, {"sets", {251}}});
        door(30003, {{"when", {"visited_feeco_ender"}}, {"sets", {253}}});
    }
    json j;
    j["version"] = 3;
    // Where the game opens, and which levels its flow treats as the menu and the credits
    j["start"] = {{"level", "menu"}, {"path", 1}, {"camera", isAo ? 10 : 25}};
    j["menu_level"] = "menu";
    j["credits_level"] = "credits";
    if (!isAo)
    {
        // Abe greets in the first screen of the Mines
        j["entry_greeting"] = {{"level", "mines"}};
    }
    j["global_switches"] = names;
    j["rules"] = rules;
    return j.dump(2);
}

void GameConfig::Write(FileSystem& fs, const FileSystem::Path& dataDir, bool isAo)
{
    FileSystem::Path file = dataDir;
    file.Append("game_config.json");
    const std::string text = OriginalText(isAo);
    fs.Save(file, std::vector<u8>(text.begin(), text.end()));
}
