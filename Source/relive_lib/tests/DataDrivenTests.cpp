// What the original games hard-coded per level and path, as data (see Source/Tools/editor/DATA_DRIVEN.md): the movie list, the path's grid and throwable,
// the level's music, and a hidden status board as the camera's area.

#include "data_conversion/PathMeta.hpp"
#include "data_conversion/PathAreaBoards.hpp"
#include "data_conversion/FmvList.hpp"
#include "data_conversion/GameConfig.hpp"
#include "data_conversion/LegacyOutputs.hpp"
#include <filesystem>
#include "SwitchStates.hpp"
#include "StoryRules.hpp"
#include "data_conversion/PathPlacement.hpp"
#include "../AliveLibAE/PathData.hpp"
#include "../AliveLibAO/PathData.hpp"
#include "data_conversion/original_tables/AEOriginalTables.hpp"
#include "data_conversion/original_tables/AOOriginalTables.hpp"
#include "MapWrapper.hpp"
#include "../AliveLibAE/OriginalMenuTables.hpp"
#include "../AliveLibAO/OriginalMenuTables.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

static nlohmann::json OldPath(const char* game, int pathId)
{
    return nlohmann::json::parse(std::string(R"({"path_version": 28, "game": ")") + game + R"(", "map": {"path_id": )" + std::to_string(pathId) + R"(, "collisions": [], "cameras": [], "sound_info": {"sound_theme": "x"}}})");
}

TEST(DataDriven, ThrowableByOverlayIdMatchesTheOriginalTables)
{
    // AO: overlay 3 gives grenades, 6 rocks, 20 meat; AE: 4 rocks, 40 meat, 68 bones, 94 grenades; past the table nothing
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(true, 3), "grenade");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(true, 6), "rock");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(true, 20), "meat");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(true, 0), "none");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(false, 4), "rock");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(false, 40), "meat");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(false, 68), "bone");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(false, 94), "grenade");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(false, 251), "none");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(false, 252), "none");
    EXPECT_STREQ(PathMeta::ThrowableForOverlayId(false, 100000), "none");
}

TEST(DataDriven, AnOlderOriginalPathGetsItsGridAndThrowableFromTheOriginalTable)
{
    nlohmann::json path = OldPath("AE", 1);
    ASSERT_TRUE(PathMeta::UpgradePathByFolderName(path, "mines"));
    const nlohmann::json& map = path["map"];
    EXPECT_EQ(map["grid_width"], 375);
    EXPECT_EQ(map["grid_height"], 260);
    EXPECT_GT(map["x_size"].get<int>(), 0);
    EXPECT_GT(map["y_size"].get<int>(), 0);
    EXPECT_TRUE(map.contains("throwable"));
    // Nothing is added twice
    EXPECT_FALSE(PathMeta::UpgradePathByFolderName(path, "mines"));
}

TEST(DataDriven, APathWithItsOwnValuesKeepsThemAndAPathOfNoOriginalGetsNothing)
{
    nlohmann::json own = OldPath("AE", 1);
    own["map"]["grid_width"] = 400;
    own["map"]["grid_height"] = 300;
    own["map"]["x_size"] = 2;
    own["map"]["y_size"] = 2;
    own["map"]["throwable"] = "none";
    EXPECT_FALSE(PathMeta::UpgradePathByFolderName(own, "mines"));
    EXPECT_EQ(own["map"]["grid_width"], 400);

    nlohmann::json modPath = OldPath("AE", 98);
    EXPECT_FALSE(PathMeta::UpgradePathByFolderName(modPath, "mines"));
    EXPECT_FALSE(modPath["map"].contains("grid_width"));
    EXPECT_FALSE(PathMeta::UpgradePathByFolderName(modPath, "no_such_level"));
}

TEST(DataDriven, ThePathOfAModIsNeverGivenAnOriginalsValuesEvenWithTheSameId)
{
    // Path 1 of the mines is an original's id; a mod's (or an editor's) file with that id and no keys is not data converted from the original
    nlohmann::json modPath = OldPath("AE", 1);
    EXPECT_FALSE(PathPlacement::UpgradeToCurrent(modPath, nullptr, "mines"));  // no upgrader given: a file of unknown origin
    EXPECT_FALSE(modPath["map"].contains("grid_width"));
    EXPECT_FALSE(modPath["map"].contains("throwable"));
    EXPECT_FALSE(modPath["map"].contains("x_size"));
}

TEST(DataDriven, AnEnderPathOfASharedFolderHasItsOwnLevelsMusic)
{
    nlohmann::json ender = OldPath("AE", 13);
    ASSERT_TRUE(PathMeta::UpgradePathByFolderName(ender, "mudomo_vault"));
    EXPECT_TRUE(ender["map"].contains("background_music"));
    EXPECT_TRUE(ender["map"].contains("reverb"));
    nlohmann::json main = OldPath("AE", 1);
    ASSERT_TRUE(PathMeta::UpgradePathByFolderName(main, "mudomo_vault"));
    EXPECT_FALSE(main["map"].contains("reverb"));
}

TEST(DataDriven, LevelInfoGetsMusicReverbAndMudokonCounts)
{
    nlohmann::json info = nlohmann::json::parse(R"({"paths": [{"path_id": "1"}]})");
    ASSERT_TRUE(PathMeta::UpgradeLevelInfo(info, false, EReliveLevelIds::eMines));
    EXPECT_EQ(info["mudokons"]["total"], 300);
    EXPECT_EQ(info["mudokons"]["in_level"], 75);
    EXPECT_EQ(info["background_music"].get<int>(), ::Path_Get_PathRoot(static_cast<int>(MapWrapper::ToAE(EReliveLevelIds::eMines)))->mBgMusicId);
    EXPECT_FALSE(PathMeta::UpgradeLevelInfo(info, false, EReliveLevelIds::eMines));

    nlohmann::json ao = nlohmann::json::parse(R"({"paths": []})");
    ASSERT_TRUE(PathMeta::UpgradeLevelInfo(ao, true, EReliveLevelIds::eRuptureFarms));
    EXPECT_EQ(ao["mudokons"]["total"], 99);
    EXPECT_EQ(ao["mudokons"]["good_ending"], 50);
    EXPECT_EQ(ao["mudokons"]["bad_ending"], 75);
}

static nlohmann::json Board(bool hidden, int zulag, int muds)
{
    return nlohmann::json{{"tlv_type", "lcd_status_board"}, {"hide_board", hidden}, {"zulag_number", zulag}, {"number_of_muds", muds}};
}

TEST(DataDriven, AHiddenStatusBoardBecomesTheCamerasAreaAndAShownOneLosesItsFlag)
{
    nlohmann::json cameras = nlohmann::json::array();
    cameras.push_back({{"name", "1"}, {"map_objects", nlohmann::json::array({Board(true, 3, 40), nlohmann::json{{"tlv_type", "hoist"}}})}});
    cameras.push_back({{"name", "2"}, {"map_objects", nlohmann::json::array({Board(false, 4, 41)})}});
    cameras.push_back({{"name", "3"}, {"map_objects", nlohmann::json::array({Board(true, 5, 42), Board(false, 6, 43)})}});
    ASSERT_TRUE(PathAreaBoards::ToCameras(cameras, 1));
    EXPECT_EQ(cameras[0]["zulag_number"], 3);
    EXPECT_EQ(cameras[0]["muds_in_area"], 40);
    EXPECT_EQ(cameras[0]["map_objects"].size(), 1u);
    EXPECT_FALSE(cameras[1].contains("zulag_number"));
    EXPECT_EQ(cameras[1]["map_objects"].size(), 1u);
    EXPECT_FALSE(cameras[1]["map_objects"][0].contains("hide_board"));
    // Hidden, then shown: the shown one wins in the game as before, and the camera's own is set first
    EXPECT_EQ(cameras[2]["zulag_number"], 5);
    EXPECT_EQ(cameras[2]["map_objects"].size(), 1u);
    EXPECT_FALSE(PathAreaBoards::ToCameras(cameras, 1));
}

TEST(DataDriven, AHiddenBoardAfterAShownOneCannotBeACameraProperty)
{
    nlohmann::json cameras = nlohmann::json::array();
    cameras.push_back({{"name", "1"}, {"map_objects", nlohmann::json::array({Board(false, 6, 43), Board(true, 5, 42)})}});
    EXPECT_THROW(PathAreaBoards::ToCameras(cameras, 1), std::runtime_error);
}

TEST(DataDriven, AMovieTwoListsTreatDifferentlyIsAnEntryOfItsOwn)
{
    // AO's R1P18P1.DDV stops the music in the two Rupture Farms levels that share a list and not in the first
    const relive::PathRoot* pFarms = AO::Path_Get_PathRoot(static_cast<int>(MapWrapper::ToAO(EReliveLevelIds::eRuptureFarms)));
    const relive::PathRoot* pReturn = AO::Path_Get_PathRoot(static_cast<int>(MapWrapper::ToAO(EReliveLevelIds::eRuptureFarmsReturn)));
    std::string plain;
    std::string stops;
    for (size_t i = 0; i < pFarms->mFmvArray.mCount; i++)
    {
        if (pFarms->mFmvArray.mArray[i].mName && std::string(pFarms->mFmvArray.mArray[i].mName) == "R1P18P1.DDV")
        {
            plain = FmvList::NameInTlv(true, pFarms->mFmvArray.mArray[i]);
        }
    }
    for (size_t i = 0; i < pReturn->mFmvArray.mCount; i++)
    {
        if (pReturn->mFmvArray.mArray[i].mName && std::string(pReturn->mFmvArray.mArray[i].mName) == "R1P18P1.DDV")
        {
            stops = FmvList::NameInTlv(true, pReturn->mFmvArray.mArray[i]);
        }
    }
    EXPECT_EQ(plain, "R1P18P1.DDV");
    EXPECT_EQ(stops, "R1P18P1.DDV~STOP");
}

// The original menus' own tables (AliveLibA?/OriginalMenuTables.*) are copies of the original tables' values: they are the same
TEST(DataDriven, TheAEMenuTablesAreTheOriginalTablesValues)
{
    for (s32 lvl = 0; lvl < 17; lvl++)
    {
        if (lvl == 15)
        {
            continue; // the test level has no EReliveLevelIds
        }
        const EReliveLevelIds level = MapWrapper::FromAE(static_cast<::LevelIds>(lvl));
        const relive::FmvInfoArray& list = ::Path_Get_PathRoot(lvl)->mFmvArray;
        EXPECT_EQ(MenuMovieCount(level), list.mCount ? list.mCount : 1u) << "level " << lvl;
        for (size_t i = 0; i < list.mCount + 2; i++)
        {
            const char* want = i < list.mCount ? list.mArray[i].mName : nullptr;
            const char* got = MenuMovieName(level, static_cast<u16>(i));
            EXPECT_EQ(want == nullptr, got == nullptr) << "level " << lvl << " movie " << i;
            if (want && got)
            {
                EXPECT_STREQ(want, got);
            }
        }
    }
    // The level select's Abe starts: the record of the path
    s32 found = 0;
    for (s32 lvl = 1; lvl < 15; lvl++)
    {
        const EReliveLevelIds level = MapWrapper::FromAE(static_cast<::LevelIds>(lvl));
        for (u16 path = 1; path < 30; path++)
        {
            s16 x = 0;
            s16 y = 0;
            if (MenuAbeStart(level, path, &x, &y))
            {
                const relive::PathBlyRec* pRec = ::Path_Get_Bly_Record(level, path);
                EXPECT_EQ(x, pRec->mPathData->mAbeStartXPos);
                EXPECT_EQ(y, pRec->mPathData->mAbeStartYPos);
                found++;
            }
        }
    }
    EXPECT_EQ(found, 15);
}

TEST(DataDriven, TheAOMenuTablesAreTheOriginalTablesValues)
{
    for (s32 lvl = 0; lvl < 16; lvl++)
    {
        if (lvl == 7 || lvl == 11)
        {
            continue;
        }
        const EReliveLevelIds level = MapWrapper::FromAO(static_cast<AO::LevelIds>(lvl));
        const relive::FmvInfoArray& list = AO::Path_Get_PathRoot(lvl)->mFmvArray;
        for (size_t i = 0; i < list.mCount + 2; i++)
        {
            const char* want = i < list.mCount ? list.mArray[i].mName : nullptr;
            const char* got = AO::MenuMovieName(level, static_cast<u16>(i));
            // (an entry with an empty name is an entry without a movie)
            EXPECT_EQ(want == nullptr || *want == 0, got == nullptr || *got == 0) << "level " << lvl << " movie " << i;
            if (want && got && *want)
            {
                EXPECT_STREQ(want, got);
            }
        }
        for (u16 path = 1; path < 30; path++)
        {
            const relive::PathBlyRec* pRec = &AO::Path_Get_PathRoot(lvl)->mBlyArrayPtr[path];
            const bool real = pRec->mBlyName && pRec->mPathData && pRec->mCollisionData;
            EXPECT_EQ(real, AO::MenuPathExists(level, path)) << "level " << lvl << " path " << path;
        }
    }
}

TEST(DataDriven, TheMusicTablesOfALevelAreWrittenAsItsSoundEnvironment)
{
    // AE mines: the ambient rows, the beat and the tension record of the original tables
    nlohmann::json ae = nlohmann::json::object();
    PathMeta::WriteLevelKeys(ae, false, EReliveLevelIds::eMines);
    const nlohmann::json& env = ae["sound_environment"];
    EXPECT_EQ(env["ambient"][0], nlohmann::json::array({320, 103, 103}));
    EXPECT_EQ(env["ambient"][2], nlohmann::json::array({-1, 101, 101}));
    EXPECT_EQ(env["ambient_repeat"], 1);
    EXPECT_EQ(env["beat"], 20);
    EXPECT_EQ(env["records"]["tension"][1], 20);
    EXPECT_EQ(env["records"].size(), 6u);

    // AO: the Lines level has Abe on Elum play 86 after 16 beats, Rupture Farms has no such override
    nlohmann::json ao = nlohmann::json::object();
    PathMeta::WriteLevelKeys(ao, true, EReliveLevelIds::eLines);
    EXPECT_EQ(ao["sound_environment"]["overrides"]["abe_on_elum"], nlohmann::json::array({86, 16}));
    nlohmann::json farms = nlohmann::json::object();
    PathMeta::WriteLevelKeys(farms, true, EReliveLevelIds::eRuptureFarms);
    EXPECT_TRUE(farms["sound_environment"]["overrides"].empty());
    nlohmann::json board = nlohmann::json::object();
    PathMeta::WriteLevelKeys(board, true, EReliveLevelIds::eBoardRoom);
    EXPECT_EQ(board["sound_environment"]["overrides"]["intense_chase"], nlohmann::json::array({102, 1}));

    // An older level_info gets the environment added, and only when the data was converted from the original
    nlohmann::json old = nlohmann::json::parse(R"({"reverb": 32, "background_music": 1, "mudokons": {"total": 300}, "paths": []})");
    EXPECT_TRUE(PathMeta::UpgradeLevelInfo(old, false, EReliveLevelIds::eMines));
    EXPECT_TRUE(old.contains("sound_environment"));
}

TEST(DataDriven, GlobalSwitchesAreDeclaredByNameAndSurviveWhatClearsTheLevelOnes)
{
    const std::vector<std::string> saved = SwitchStates_GlobalNames();
    SwitchStates_DeclareGlobals({"beat_a", "beat_b"});
    ASSERT_EQ(SwitchStates_GlobalId("beat_a"), SwitchStates::GlobalId(0));
    ASSERT_EQ(SwitchStates_GlobalId("beat_b"), SwitchStates::GlobalId(1));
    EXPECT_TRUE(SwitchStates::IsGlobal(SwitchStates_GlobalId("beat_b")));
    EXPECT_FALSE(SwitchStates::IsGlobal(255));
    EXPECT_EQ(SwitchStates_GlobalId("not_declared"), SwitchStates::kNoSwitch);

    SwitchStates_Set(SwitchStates_GlobalId("beat_a"), 1);
    SwitchStates_Set(70, 1);
    // what a level change does
    SwitchStates_ClearRange(2, 255);
    EXPECT_EQ(SwitchStates_Get(70), 0);
    EXPECT_EQ(SwitchStates_Get(SwitchStates_GlobalId("beat_a")), 1);

    // a switch the game does not declare reads 0 and ignores writes
    SwitchStates_Set(SwitchStates_GlobalId("not_declared"), 1);
    EXPECT_EQ(SwitchStates_Get(SwitchStates_GlobalId("not_declared")), 0);
    // the story's switches of the original games are those of a game that does not declare them
    EXPECT_EQ(StorySwitch::Mudanchee(), SwitchStates::kNoSwitch);

    // the engine start clears all of it
    SwitchStates_ClearRange(0, SwitchStates::kTotal - 1);
    EXPECT_EQ(SwitchStates_Get(SwitchStates_GlobalId("beat_a")), 0);
    SwitchStates_DeclareGlobals(saved);
}

TEST(DataDriven, TheOriginalGamesDeclareTheStoryFlagsTheirCodeKept)
{
    const nlohmann::json ae = nlohmann::json::parse(GameConfig::OriginalText(false));
    const nlohmann::json ao = nlohmann::json::parse(GameConfig::OriginalText(true));
    EXPECT_EQ(ae["global_switches"].size(), 5u);
    EXPECT_EQ(ao["global_switches"].size(), 4u);
    std::vector<std::string> names;
    for (const auto& n : ae["global_switches"])
    {
        names.push_back(n.get<std::string>());
    }
    SwitchStates_DeclareGlobals(names);
    EXPECT_NE(StorySwitch::Mudanchee(), SwitchStates::kNoSwitch);
    EXPECT_NE(StorySwitch::VisitedFeecoEnder(), SwitchStates::kNoSwitch);
    EXPECT_EQ(StorySwitch::Paramonia(), SwitchStates::kNoSwitch);
    SwitchStates_DeclareGlobals({});
}

static void DeclareOriginalAe()
{
    std::vector<std::string> names;
    const nlohmann::json config = nlohmann::json::parse(GameConfig::OriginalText(false));
    for (const auto& n : config["global_switches"])
    {
        names.push_back(n.get<std::string>());
    }
    SwitchStates_DeclareGlobals(names);
    SwitchStates_ClearRange(0, SwitchStates::kTotal - 1);
}

TEST(DataDriven, TheOriginalAeStoryRulesSetTheTrialsAndGiveHealingWhenBothAreDone)
{
    DeclareOriginalAe();
    const auto story = StoryConfig::Parse(GameConfig::OriginalText(false));
    // from the Mudanchee ender to Necrum: that trial is done; from elsewhere nothing
    story->OnArrive(EReliveLevelIds::eMines, EReliveLevelIds::eNecrum);
    EXPECT_EQ(SwitchStates_Get(StorySwitch::Mudanchee()), 0);
    story->OnArrive(EReliveLevelIds::eMudancheeVault_Ender, EReliveLevelIds::eNecrum);
    EXPECT_EQ(SwitchStates_Get(StorySwitch::Mudanchee()), 1);
    EXPECT_TRUE(story->While(StoryRule::Kind::eWhileIn, EReliveLevelIds::eNecrum).empty());
    story->OnArrive(EReliveLevelIds::eMudomoVault_Ender, EReliveLevelIds::eNecrum);
    const auto abilities = story->While(StoryRule::Kind::eWhileIn, EReliveLevelIds::eNecrum);
    ASSERT_EQ(abilities.size(), 1u);
    EXPECT_EQ(abilities[0].mName, "healing");
    EXPECT_EQ(SwitchStates_Get(StorySwitch::Mudanchee()), 0);
    EXPECT_EQ(SwitchStates_Get(StorySwitch::Mudomo()), 0);

    // the vault enders' door sends Abe back to Necrum only with the other trial done
    EXPECT_EQ(story->OnCamera(EReliveLevelIds::eMudomoVault_Ender, 13, 14), nullptr);
    SwitchStates_Set(StorySwitch::Mudanchee(), 1);
    const StoryRule* pRule = story->OnCamera(EReliveLevelIds::eMudomoVault_Ender, 13, 14);
    ASSERT_NE(pRule, nullptr);
    EXPECT_EQ(pRule->mGo.mMovie, "REWARD.DDV");
    EXPECT_EQ(story->OnCamera(EReliveLevelIds::eMudomoVault_Ender, 13, 15), nullptr);

    // FeeCo's doors: shut with the Bonewerkz Glukkon dealt with, and the switches of the walls
    EXPECT_EQ(story->OnDoor(EReliveLevelIds::eFeeCoDepot, 30000), 0);
    SwitchStates_Set(StorySwitch::VisitedBonewerkz(), 1);
    EXPECT_EQ(story->OnDoor(EReliveLevelIds::eFeeCoDepot, 30000), 2);
    EXPECT_EQ(story->OnDoor(EReliveLevelIds::eFeeCoDepot, 30003), 0);
    EXPECT_EQ(SwitchStates_Get(250), 1);
    SwitchStates_Set(StorySwitch::VisitedBarracks(), 1);
    SwitchStates_Set(StorySwitch::VisitedFeecoEnder(), 1);
    EXPECT_EQ(story->OnDoor(EReliveLevelIds::eFeeCoDepot, 30003), 1);
    story->OnDoor(EReliveLevelIds::eFeeCoDepot, 30002);
    EXPECT_EQ(SwitchStates_Get(255), 0);
    SwitchStates_ClearRange(0, SwitchStates::kTotal - 1);
    SwitchStates_DeclareGlobals({});
}

TEST(DataDriven, ThePathsOfBeforeTheStorySwitchesGetThemFromTheirTlvs)
{
    nlohmann::json path = {{"map", {{"cameras", {{{"map_objects", {{{"tlv_type", "glukkon"}, {"glukkon_type", "story_dripik"}}, {{"tlv_type", "glukkon"}, {"glukkon_type", "normal"}}}}}}}}}};
    EXPECT_TRUE(PathMeta::WriteStorySwitches(path, false, EReliveLevelIds::eBarracks_Ender));
    const auto& objects = path["map"]["cameras"][0]["map_objects"];
    EXPECT_EQ(objects[0]["done_switch"], "visited_barracks");
    EXPECT_FALSE(objects[1].contains("done_switch"));
    // once only
    EXPECT_FALSE(PathMeta::WriteStorySwitches(path, false, EReliveLevelIds::eBarracks_Ender));

    nlohmann::json ao = {{"map", {{"cameras", {{{"map_objects", {{{"tlv_type", "well_express"}, {"on_dest_level", "paramonia"}}, {{"tlv_type", "well_express"}, {"on_dest_level", "monsaic_lines"}}, {{"tlv_type", "bird_portal"}, {"movie_all_done_1", "X.DDV"}}}}}}}}}};
    EXPECT_TRUE(PathMeta::WriteStorySwitches(ao, true, EReliveLevelIds::eLines));
    const auto& aoObjects = ao["map"]["cameras"][0]["map_objects"];
    EXPECT_EQ(aoObjects[0]["once_switch"], "paramonia_done");
    EXPECT_FALSE(aoObjects[1].contains("once_switch"));
    EXPECT_EQ(aoObjects[2]["movie_switches"].size(), 2u);
}

TEST(DataDriven, TheGameConfigSaysWhereTheGameOpensAndWhichLevelsAreItsMenuAndCredits)
{
    EReliveLevelIds level = EReliveLevelIds::eNone;
    s32 path = 0;
    s32 camera = 0;
    ASSERT_TRUE(StoryConfig::ParseStart(GameConfig::OriginalText(false), level, path, camera));
    EXPECT_EQ(level, EReliveLevelIds::eMenu);
    EXPECT_EQ(camera, 25);
    ASSERT_TRUE(StoryConfig::ParseStart(GameConfig::OriginalText(true), level, path, camera));
    EXPECT_EQ(camera, 10);
    // a mod that opens in its first level
    ASSERT_TRUE(StoryConfig::ParseStart(R"({"start": {"level": "mines", "path": 2, "camera": 3}})", level, path, camera));
    EXPECT_EQ(level, EReliveLevelIds::eMines);
    EXPECT_EQ(path, 2);
    EXPECT_FALSE(StoryConfig::ParseStart(R"({"global_switches": []})", level, path, camera));

    const auto ae = StoryConfig::Parse(GameConfig::OriginalText(false));
    EXPECT_TRUE(ae->IsEntryGreeting(EReliveLevelIds::eMines));
    EXPECT_FALSE(ae->IsEntryGreeting(EReliveLevelIds::eNecrum));
    EXPECT_TRUE(ae->IsMenuOrCredits(EReliveLevelIds::eMenu));
    EXPECT_TRUE(ae->IsMenuOrCredits(EReliveLevelIds::eCredits));
    EXPECT_FALSE(ae->IsMenuOrCredits(EReliveLevelIds::eMines));
    // a mod's config with none of it: the menu and the credits are the same, no greeting
    const auto mod = StoryConfig::Parse(R"({"global_switches": []})");
    EXPECT_TRUE(mod->IsMenuOrCredits(EReliveLevelIds::eMenu));
    EXPECT_FALSE(mod->IsEntryGreeting(EReliveLevelIds::eMines));
}

TEST(DataDriven, TheMenusListsAreInTheGameConfigWithTheOriginalsRows)
{
    const auto ae = StoryConfig::Parse(GameConfig::OriginalText(false));
    ASSERT_EQ(ae->LevelSelect().size(), 15u);
    ASSERT_EQ(ae->Demos().size(), 23u);
    ASSERT_EQ(ae->MovieSelect().size(), 28u);
    EXPECT_EQ(ae->LevelSelect()[0].mName, "Mines");
    EXPECT_EQ(ae->LevelSelect()[0].mLevel, EReliveLevelIds::eMines);
    EXPECT_EQ(ae->LevelSelect()[0].mPath, 1);
    // the position the list had, less the path's own start (the menu worked that out each time)
    s16 startX = 0;
    s16 startY = 0;
    ASSERT_TRUE(MenuAbeStart(EReliveLevelIds::eMines, 1, &startX, &startY));
    EXPECT_EQ(ae->LevelSelect()[0].mAbeX, 2712 - startX);
    EXPECT_EQ(ae->LevelSelect()[0].mAbeY, 1300 - startY);
    EXPECT_EQ(ae->LevelSelect()[6].mStartScale, -2);
    EXPECT_EQ(ae->Demos()[9].mName, "Paramites Talk");
    EXPECT_EQ(ae->Demos()[9].mDemoId, 27);
    EXPECT_EQ(ae->MovieSelect()[3].mMovie, MenuMovieName(EReliveLevelIds::eMenu, 4));
    EXPECT_EQ(ae->BackstoryMovie(), ae->MovieSelect()[3].mMovie);
    EXPECT_TRUE(ae->MovieSelect()[27].mMovie.empty());

    const auto ao = StoryConfig::Parse(GameConfig::OriginalText(true));
    ASSERT_EQ(ao->LevelSelect().size(), 15u);
    ASSERT_EQ(ao->MovieSelect().size(), 13u);
    EXPECT_TRUE(ao->Demos().empty());
    EXPECT_EQ(ao->LevelSelect()[0].mAbeX, 1390);
    EXPECT_EQ(ao->MovieSelect()[4].mMovie, AO::MenuMovieName(EReliveLevelIds::eLines, 3));
}

TEST(DataDriven, TheLegacyOutputsRuleFindsOnlyWhatOlderConversionsLeft)
{
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "relive_legacy_outputs_test";
    fs::remove_all(root);
    auto touch = [&](const char* rel) {
        fs::create_directories((root / rel).parent_path());
        FILE* f = fopen((root / rel).string().c_str(), "wb");
        fclose(f);
    };
    // today's files
    touch("animations/lifts/Mines/Lift_Platform.json");
    touch("animations/doors/Door_Open.json");
    touch("ledfont_1.png");
    touch("angry_mud.pal");
    touch("animations/pages/menu_abe_speak_3.png");
    touch("fmvs/A.DDV");
    touch("fmvs/A.webm");
    // an older conversion's
    touch("animations/lifts/LiftPlatform_Mines.json");
    touch("animations/falling_items/AE_FallingRock_Falling.png");
    touch("ledfont_1.pal");
    touch("main_menu_font_mainmenu.png");
    touch("main_menu_font_mainmenu.pal");
    touch("main_menu_font_mainmenu_mask.png");
    touch("animations/pages/meat_sack_3.png");
    touch("fmvs/A.DDV.webm");
    touch("fmvs/B.DDV.webm"); // no B.webm: not removed

    const std::vector<std::string> found = LegacyOutputs::Find(root.string());
    const std::vector<std::string> expected = {"animations/falling_items/AE_FallingRock_Falling.png", "animations/lifts/LiftPlatform_Mines.json", "animations/pages/meat_sack_3.png", "fmvs/A.DDV.webm", "ledfont_1.pal", "main_menu_font_mainmenu.pal", "main_menu_font_mainmenu_mask.png"};
    EXPECT_EQ(found, expected);
    EXPECT_EQ(LegacyOutputs::Remove(root.string()), expected.size());
    EXPECT_TRUE(fs::exists(root / "animations/lifts/Mines/Lift_Platform.json"));
    EXPECT_TRUE(fs::exists(root / "angry_mud.pal"));
    EXPECT_TRUE(fs::exists(root / "fmvs/B.DDV.webm"));
    EXPECT_TRUE(LegacyOutputs::Find(root.string()).empty());
    // a directory that is not there: nothing, no error
    EXPECT_TRUE(LegacyOutputs::Find((root / "nothing").string()).empty());
    fs::remove_all(root);
}

TEST(DataDriven, TheEndingsAreChosenByTheLevelsCountsInTheOrderOfTheConfig)
{
    const auto ae = StoryConfig::Parse(GameConfig::OriginalText(false));
    ASSERT_EQ(ae->Endings().size(), 4u);
    // AE: 300 Mudokons, 150 for the good ending, 255 killed for the very bad one
    EXPECT_EQ(ae->ChooseEnding(300, 0, 300, 150, 255)->mName, "perfect");
    EXPECT_EQ(ae->ChooseEnding(299, 0, 300, 150, 255)->mName, "good");
    EXPECT_EQ(ae->ChooseEnding(150, 255, 300, 150, 255)->mName, "good");
    EXPECT_EQ(ae->ChooseEnding(149, 255, 300, 150, 255)->mName, "very_bad");
    EXPECT_EQ(ae->ChooseEnding(10, 254, 300, 150, 255)->mName, "bad");
    const StoryEnding* perfect = ae->FindEnding("perfect");
    ASSERT_NE(perfect, nullptr);
    EXPECT_EQ(perfect->mGo.mLevel, EReliveLevelIds::eBrewery_Ender);
    EXPECT_EQ(perfect->mGo.mCamera, 17);
    EXPECT_EQ(perfect->mGo.mMovies.size(), 1u);
    ASSERT_EQ(perfect->mThen.size(), 2u);
    EXPECT_TRUE(perfect->mThen[1].mFreeAnimations);
    EXPECT_EQ(ae->FindEnding("very_bad")->mAbeInvincible, 1);
    EXPECT_EQ(ae->FindEnding("nothing"), nullptr);

    const auto ao = StoryConfig::Parse(GameConfig::OriginalText(true));
    ASSERT_EQ(ao->Endings().size(), 4u);
    EXPECT_EQ(ao->ChooseEnding(99, 0, 99, 50, 75)->mName, "perfect");
    EXPECT_EQ(ao->ChooseEnding(50, 0, 99, 50, 75)->mName, "good");
    EXPECT_TRUE(ao->FindEnding("good")->mThen.empty());
    EXPECT_EQ(ao->ChooseEnding(0, 75, 99, 50, 75)->mName, "very_bad");
    EXPECT_EQ(ao->ChooseEnding(0, 74, 99, 50, 75)->mName, "bad");
    // a mod's config without endings has none
    EXPECT_EQ(StoryConfig::Parse(R"({"global_switches": []})")->ChooseEnding(1, 1, 1, 1, 1), nullptr);
}
