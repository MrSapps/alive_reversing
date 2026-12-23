#include "stdafx.h"
#include "GameConfig.hpp"
#include "nlohmann/json.hpp"
#include "EnumSerialization.hpp"
#include "../../AliveLibAE/OriginalMenuTables.hpp"
#include "../../AliveLibAO/OriginalMenuTables.hpp"

// The original games' menu lists, as they were compiled into the menus (AliveLibAE/MainMenu.cpp, AliveLibAO/MainMenu.cpp): conversion only.
struct MenuMovieRow final { const char* mName; EReliveLevelIds mLevel; s32 mMovieIndex; };
struct MenuLevelRow final { const char* mName; EReliveLevelIds mLevel; s32 mPath; s32 mCamera; s32 mStartScale; s32 mX; s32 mY; };
struct MenuDemoRow final { const char* mName; EReliveLevelIds mLevel; s32 mPath; s32 mCamera; s32 mDemoId; };
static const MenuMovieRow kAeMovieSelect[] = {{"GT Logo", EReliveLevelIds::eMenu, 3}, {"Oddworld Intro", EReliveLevelIds::eMenu, 1}, {"Abe's Exoddus", EReliveLevelIds::eMenu, 5}, {"Backstory", EReliveLevelIds::eMenu, 4}, {"Prophecy", EReliveLevelIds::eMines, 1}, {"Vision", EReliveLevelIds::eMines, 24}, {"Game Opening", EReliveLevelIds::eMines, 2}, {"Brew", EReliveLevelIds::eMines, 26}, {"Brew Transition", EReliveLevelIds::eMines, 31}, {"Escape", EReliveLevelIds::eMines, 25}, {"Reward", EReliveLevelIds::eNecrum, 22}, {"FeeCo", EReliveLevelIds::eFeeCoDepot, 4}, {"Information Booth", EReliveLevelIds::eFeeCoDepot, 3}, {"Train 1", EReliveLevelIds::eBarracks, 5}, {"Train 2", EReliveLevelIds::eBrewery, 15}, {"Train 3", EReliveLevelIds::eBonewerkz, 6}, {"Aslik Info", EReliveLevelIds::eFeeCoDepot, 2}, {"Aslik Explodes", EReliveLevelIds::eFeeCoDepot, 1}, {"Dripek Info", EReliveLevelIds::eBarracks, 4}, {"Dripek Explodes", EReliveLevelIds::eBarracks, 3}, {"Phleg Info", EReliveLevelIds::eBonewerkz, 4}, {"Phleg Explodes", EReliveLevelIds::eBonewerkz, 5}, {"Soulstorm Info", EReliveLevelIds::eBrewery, 14}, {"Ingredient", EReliveLevelIds::eBrewery, 16}, {"Conference", EReliveLevelIds::eBrewery, 13}, {"Happy Ending", EReliveLevelIds::eBrewery, 17}, {"Sad Ending", EReliveLevelIds::eBrewery, 18}, {"Credits", EReliveLevelIds::eCredits, -1}};
// A 65535 or 65534 in the original is the start scale, as -1 and -2 (it was stored as an unsigned)
static const MenuLevelRow kAeLevelSelect[] = {{"Mines", EReliveLevelIds::eMines, 1, 4, -1, 2712, 1300}, {"Mines Ender", EReliveLevelIds::eMines, 6, 10, -1, 2935, 2525}, {"Necrum", EReliveLevelIds::eNecrum, 2, 1, -1, 2885, 1388}, {"Mudomo Vault", EReliveLevelIds::eMudomoVault, 1, 1, -1, 110, 917}, {"Mudomo Vault Ender", EReliveLevelIds::eMudomoVault_Ender, 13, 1, -1, 437, 454}, {"Mudanchee Vault", EReliveLevelIds::eMudancheeVault, 6, 3, -1, 836, 873}, {"Mudanchee Vault Ender", EReliveLevelIds::eMudancheeVault_Ender, 9, 4, -2, 1600, 550}, {"FeeCo Depot", EReliveLevelIds::eFeeCoDepot, 1, 1, -1, 4563, 972}, {"FeeCo Depot Ender", EReliveLevelIds::eFeeCoDepot_Ender, 11, 5, -1, 1965, 1650}, {"Barracks", EReliveLevelIds::eBarracks, 1, 4, -1, 1562, 1651}, {"Barracks Ender", EReliveLevelIds::eBarracks_Ender, 11, 5, -1, 961, 1132}, {"Bonewerkz", EReliveLevelIds::eBonewerkz, 1, 1, -1, 813, 451}, {"Bonewerkz Ender", EReliveLevelIds::eBonewerkz_Ender, 14, 10, -1, 810, 710}, {"Brewery", EReliveLevelIds::eBrewery, 16, 6, -1, 1962, 1232}, {"Game Ender", EReliveLevelIds::eBrewery_Ender, 1, 1, -1, 460, 968}};
static const MenuDemoRow kAeDemos[] = {{"Mudokons 1", EReliveLevelIds::eMines, 8, 5, 0}, {"Mudokons 2", EReliveLevelIds::eMines, 8, 32, 1}, {"Mudokons 3", EReliveLevelIds::eMines, 8, 21, 2}, {"Flying Slig", EReliveLevelIds::eMines, 9, 18, 4}, {"Blind Mudokons 1", EReliveLevelIds::eMines, 11, 27, 5}, {"Blind Mudokons 2", EReliveLevelIds::eMines, 11, 22, 3}, {"Minecar", EReliveLevelIds::eMines, 12, 2, 6}, {"Fleeches", EReliveLevelIds::eNecrum, 7, 1, 7}, {"Paramite Chase", EReliveLevelIds::eMudomoVault, 2, 13, 8}, {"Paramites Talk", EReliveLevelIds::eMudomoVault, 6, 8, 27}, {"Scrab and Fleeches", EReliveLevelIds::eMudancheeVault, 12, 2, 9}, {"Invisibility", EReliveLevelIds::eMudancheeVault, 13, 5, 10}, {"Farts-a-poppin'", EReliveLevelIds::eFeeCoDepot, 6, 3, 12}, {"Flying Sligs 2", EReliveLevelIds::eFeeCoDepot, 12, 1, 14}, {"Baggage Claim", EReliveLevelIds::eFeeCoDepot_Ender, 13, 1, 15}, {"Shrykull", EReliveLevelIds::eBarracks, 3, 10, 16}, {"Crawling Sligs", EReliveLevelIds::eBarracks, 4, 6, 17}, {"Slogs Attack", EReliveLevelIds::eBonewerkz, 11, 7, 18}, {"Glukkon", EReliveLevelIds::eBonewerkz_Ender, 13, 9, 19}, {"Angry Mudokons", EReliveLevelIds::eBrewery, 13, 10, 22}, {"Sligs", EReliveLevelIds::eBrewery, 26, 4, 23}, {"Tortured Mudokons", EReliveLevelIds::eBrewery, 27, 7, 24}, {"Greeters Go Boom", EReliveLevelIds::eBrewery, 28, 4, 25}};
static const MenuMovieRow kAoMovieSelect[] = {{"Oddworld Intro", EReliveLevelIds::eMenu, 1}, {"This is RuptureFarms", EReliveLevelIds::eRuptureFarms, 1}, {"Barrel Ride", EReliveLevelIds::eStockYards, 4}, {"Abe's Moon", EReliveLevelIds::eStockYards, 2}, {"Paramite Scar", EReliveLevelIds::eLines, 3}, {"Scrab Scar", EReliveLevelIds::eLines, 4}, {"Shrykull Revealed", EReliveLevelIds::eLines, 16}, {"Mullock Watches", EReliveLevelIds::eRuptureFarmsReturn, 2}, {"The Factory Halts", EReliveLevelIds::eRuptureFarmsReturn, 1}, {"What a Drag", EReliveLevelIds::eRuptureFarmsReturn, 3}, {"Bad Ending", EReliveLevelIds::eRuptureFarmsReturn, 4}, {"Good Ending", EReliveLevelIds::eRuptureFarmsReturn, 16}, {"Credits", EReliveLevelIds::eCredits, -1}};
static const MenuLevelRow kAoLevelSelect[] = {{"RuptureFarms", EReliveLevelIds::eRuptureFarms, 15, 1, -1, 1390, 245}, {"Stockyard Escape", EReliveLevelIds::eStockYards, 6, 6, -1, 5656, 133}, {"Monsaic Lines", EReliveLevelIds::eLines, 1, 14, -1, 11810, 681}, {"Paramonia", EReliveLevelIds::eForest, 1, 1, -1, 330, 660}, {"Paramonian Temple", EReliveLevelIds::eForestTemple, 1, 1, -1, 565, 170}, {"Paramonian Nests", EReliveLevelIds::eForestChase, 9, 1, -1, 2439, 2621}, {"Scrabania", EReliveLevelIds::eDesert, 1, 1, -1, 4677, 750}, {"Scrabanian Temple", EReliveLevelIds::eDesertTemple, 1, 1, -1, 4410, 203}, {"Scrabanian Nests", EReliveLevelIds::eDesertEscape, 11, 1, -1, 466, 2124}, {"Stockyards", EReliveLevelIds::eStockYardsReturn, 4, 7, -1, 540, 640}, {"Rescue Zulag 1", EReliveLevelIds::eRuptureFarmsReturn, 19, 3, -1, 2589, 193}, {"Rescue Zulag 2", EReliveLevelIds::eRuptureFarmsReturn, 1, 1, -1, 1514, 705}, {"Rescue Zulag 3", EReliveLevelIds::eRuptureFarmsReturn, 13, 1, -1, 1389, 694}, {"Rescue Zulag 4", EReliveLevelIds::eRuptureFarmsReturn, 14, 1, -1, 1390, 700}, {"The Boardroom", EReliveLevelIds::eBoardRoom, 6, 1, -1, 592, 157}};

// The movie select list of the menu: name and the movie to play (the original found it by the level's list and an index)
static nlohmann::json MovieSelect(bool isAo)
{
    nlohmann::json rows = nlohmann::json::array();
    const MenuMovieRow* pRows = isAo ? kAoMovieSelect : kAeMovieSelect;
    const size_t count = isAo ? ALIVE_COUNTOF(kAoMovieSelect) : ALIVE_COUNTOF(kAeMovieSelect);
    for (size_t i = 0; i < count; i++)
    {
        const char* movie = nullptr;
        if (pRows[i].mMovieIndex >= 0)
        {
            movie = isAo ? AO::MenuMovieName(pRows[i].mLevel, static_cast<u16>(pRows[i].mMovieIndex)) : MenuMovieName(pRows[i].mLevel, static_cast<u16>(pRows[i].mMovieIndex));
        }
        // An entry with no movie (the credits) plays none
        rows.push_back({{"name", pRows[i].mName}, {"movie", movie ? movie : ""}});
    }
    return rows;
}

// The level select list: where each entry puts Abe (AE: the list's position less the path's own start, as the menu worked it out)
static nlohmann::json LevelSelect(bool isAo)
{
    nlohmann::json rows = nlohmann::json::array();
    const MenuLevelRow* pRows = isAo ? kAoLevelSelect : kAeLevelSelect;
    const size_t count = isAo ? ALIVE_COUNTOF(kAoLevelSelect) : ALIVE_COUNTOF(kAeLevelSelect);
    for (size_t i = 0; i < count; i++)
    {
        s32 x = pRows[i].mX;
        s32 y = pRows[i].mY;
        if (!isAo)
        {
            s16 startX = 0;
            s16 startY = 0;
            MenuAbeStart(pRows[i].mLevel, static_cast<u16>(pRows[i].mPath), &startX, &startY);
            x -= startX;
            y -= startY;
        }
        rows.push_back({{"name", pRows[i].mName}, {"level", nlohmann::json(pRows[i].mLevel)}, {"path", pRows[i].mPath}, {"camera", pRows[i].mCamera}, {"start_scale", pRows[i].mStartScale}, {"abe_x", x}, {"abe_y", y}});
    }
    return rows;
}

static nlohmann::json Demos()
{
    nlohmann::json rows = nlohmann::json::array();
    for (const MenuDemoRow& row : kAeDemos)
    {
        rows.push_back({{"name", row.mName}, {"level", nlohmann::json(row.mLevel)}, {"path", row.mPath}, {"camera", row.mCamera}, {"demo_id", row.mDemoId}});
    }
    return rows;
}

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
    // The endings, tried in this order (the thresholds are the level's, level_info.json "mudokons"); GameEnderController keeps the state machine
    json endings = json::array();
    auto go = [](const char* level, s32 path, s32 camera, json movies = json::array(), bool freeAnimations = false) {
        json step = {{"go", {{"level", level}, {"path", path}, {"camera", camera}}}};
        if (!movies.empty())
        {
            step["go"]["movies"] = movies;
        }
        if (freeAnimations)
        {
            step["free_all_anim"] = true;
        }
        return step;
    };
    if (!isAo)
    {
        const json brewery = json::array({"visited_bonewerkz", "visited_barracks", "visited_feeco_ender"});
        json perfect = go("brewery_ender", 1, 17, json::array({"GDENDING.DDV"}));
        perfect["name"] = "perfect";
        perfect["when"] = {{"rescued_at_least", "total"}};
        perfect["abe_invincible"] = false;
        perfect["remove_pause_menu"] = true;
        perfect["then"] = json::array({go("brewery_ender", 1, 20), go("credits", 2, 1, json::array(), true)});
        json good = go("brewery_ender", 1, 18, json::array({"GDENDING.DDV"}));
        good["name"] = "good";
        good["when"] = {{"rescued_at_least", "good"}};
        good["abe_invincible"] = false;
        good["remove_pause_menu"] = true;
        good["then"] = json::array({go("credits", 1, 1)});
        json veryBad = go("brewery_ender", 1, 15, json::array({"BDENDING.DDV"}));
        veryBad["name"] = "very_bad";
        veryBad["when"] = {{"killed_at_least", "bad"}};
        veryBad["abe_invincible"] = true;
        veryBad["clears"] = brewery;
        veryBad["then"] = json::array({go("feeco_depot", 1, 1)});
        json bad = go("brewery_ender", 1, 16, json::array({"BDENDING.DDV"}));
        bad["name"] = "bad";
        bad["abe_invincible"] = false;
        bad["restore_tally"] = true;
        bad["clears"] = brewery;
        bad["then"] = json::array({go("feeco_depot", 1, 1)});
        endings = json::array({perfect, good, veryBad, bad});
    }
    else
    {
        json perfect = go("board_room", 6, 11, json::array({"DRAG.DDV", "GOODEND.DDV"}));
        perfect["name"] = "perfect";
        perfect["when"] = {{"rescued_at_least", "total"}};
        perfect["stop_gas"] = true;
        perfect["infinite_throwables"] = false;
        perfect["clear_restart_tally"] = true;
        perfect["remove_pause_menu"] = true;
        perfect["kill_abe"] = true;
        perfect["then"] = json::array({go("menu", 1, 30, json::array(), true)});
        json good = go("credits", 1, 1, json::array({"DRAG.DDV", "GOODEND.DDV"}));
        good["name"] = "good";
        good["when"] = {{"rescued_at_least", "good"}};
        good["stop_gas"] = true;
        good["infinite_throwables"] = false;
        good["clear_restart_tally"] = true;
        good["remove_pause_menu"] = true;
        json veryBad = go("board_room", 6, 9, json::array({"DRAG.DDV", "BADEND.DDV"}));
        veryBad["name"] = "very_bad";
        veryBad["when"] = {{"killed_at_least", "bad"}};
        veryBad["infinite_throwables"] = true;
        veryBad["give_throwable"] = true;
        veryBad["restore_tally"] = true;
        veryBad["kill_abe"] = true;
        veryBad["then"] = json::array({go("rupture_farms_return", 19, 3)});
        json bad = go("board_room", 6, 10, json::array({"DRAG.DDV", "BADEND.DDV"}));
        bad["name"] = "bad";
        bad["infinite_throwables"] = false;
        bad["restore_tally"] = true;
        bad["kill_abe"] = true;
        bad["then"] = json::array({go("rupture_farms_return", 19, 3)});
        endings = json::array({perfect, good, veryBad, bad});
    }

    json j;
    j["version"] = 5;
    j["endings"] = endings;
    j["movie_select"] = MovieSelect(isAo);
    j["level_select"] = LevelSelect(isAo);
    if (!isAo)
    {
        j["demos"] = Demos();
        // The movie of the main menu's "backstory" button
        j["backstory_movie"] = MenuMovieName(EReliveLevelIds::eMenu, 4u);
    }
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
