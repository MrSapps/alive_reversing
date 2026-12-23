// What the original games hard-coded per level and path, as data (see Source/Tools/editor/DATA_DRIVEN.md): the movie list, the path's grid and throwable,
// the level's music, and a hidden status board as the camera's area.

#include "data_conversion/PathMeta.hpp"
#include "data_conversion/relive_tlvs_serialization.hpp"
#include "data_conversion/PathAreaBoards.hpp"
#include "data_conversion/FmvList.hpp"
#include "data_conversion/GameConfig.hpp"
#include "data_conversion/LegacyOutputs.hpp"
#include <filesystem>
#include <fstream>
#include "SwitchStates.hpp"
#include "LevelRegistry.hpp"
#include "GameObjects/ThrowableCarry.hpp"
#include "data_conversion/file_system.hpp"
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

TEST(DataDriven, AHiddenStatusBoardSetsTheCamerasAreaAndStaysAndAShownOneLosesItsFlag)
{
    nlohmann::json cameras = nlohmann::json::array();
    cameras.push_back({{"name", "1"}, {"map_objects", nlohmann::json::array({Board(true, 3, 40), nlohmann::json{{"tlv_type", "hoist"}}})}});
    cameras.push_back({{"name", "2"}, {"map_objects", nlohmann::json::array({Board(false, 4, 41)})}});
    cameras.push_back({{"name", "3"}, {"map_objects", nlohmann::json::array({Board(true, 5, 42), Board(false, 6, 43)})}});
    ASSERT_TRUE(PathAreaBoards::ToCameras(cameras, 1));
    EXPECT_EQ(cameras[0]["zulag_number"], 3);
    EXPECT_EQ(cameras[0]["muds_in_area"], 40);
    // (still an object, first: the game makes it, and its place decides the order the camera's objects update in)
    ASSERT_EQ(cameras[0]["map_objects"].size(), 2u);
    EXPECT_EQ(cameras[0]["map_objects"][0]["tlv_type"], "lcd_status_board");
    EXPECT_TRUE(cameras[0]["map_objects"][0]["hide_board"].get<bool>());
    EXPECT_FALSE(cameras[1].contains("zulag_number"));
    EXPECT_EQ(cameras[1]["map_objects"].size(), 1u);
    EXPECT_FALSE(cameras[1]["map_objects"][0].contains("hide_board"));
    // Hidden, then shown: the shown one wins in the game as before, and the camera's own is set first
    EXPECT_EQ(cameras[2]["zulag_number"], 5);
    EXPECT_EQ(cameras[2]["map_objects"].size(), 2u);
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

// The single-level hacks of objects are TLV fields (PathMeta::WriteObjectKeys): written for the one place the original games asked the level, nowhere else
static nlohmann::json PathWithObject(int pathId, const char* cameraName, const char* type)
{
    nlohmann::json path = OldPath("AE", pathId);
    path["map"]["cameras"] = nlohmann::json::array({nlohmann::json{{"name", cameraName}, {"map_objects", nlohmann::json::array({nlohmann::json{{"tlv_type", type}}})}}});
    return path;
}

static const nlohmann::json& FirstObject(const nlohmann::json& path)
{
    return path["map"]["cameras"][0]["map_objects"][0];
}

TEST(DataDriven, ASligOfBonewerkzPath2Camera5HasNoEyesOffsetAndNoOtherSligHas)
{
    nlohmann::json hack = PathWithObject(2, "5", "slig");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(hack, false, EReliveLevelIds::eBonewerkz, true));
    EXPECT_EQ(FirstObject(hack)["no_eyes_x_offset"], true);

    nlohmann::json bound = PathWithObject(2, "5", "slig_bound_left");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(bound, false, EReliveLevelIds::eBonewerkz, true));
    EXPECT_EQ(FirstObject(bound)["no_eyes_x_offset"], true);

    nlohmann::json otherCamera = PathWithObject(2, "6", "slig");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(otherCamera, false, EReliveLevelIds::eBonewerkz, true));
    EXPECT_FALSE(FirstObject(otherCamera).contains("no_eyes_x_offset"));

    nlohmann::json otherPath = PathWithObject(3, "5", "slig");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(otherPath, false, EReliveLevelIds::eBonewerkz, true));

    nlohmann::json otherLevel = PathWithObject(2, "5", "slig");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(otherLevel, false, EReliveLevelIds::eMines, true));

    // A file that has the key keeps its value (onlyMissing), and the converter writes over the default
    nlohmann::json own = PathWithObject(2, "5", "slig");
    own["map"]["cameras"][0]["map_objects"][0]["no_eyes_x_offset"] = false;
    EXPECT_FALSE(PathMeta::WriteObjectKeys(own, false, EReliveLevelIds::eBonewerkz, true));
    EXPECT_EQ(FirstObject(own)["no_eyes_x_offset"], false);
    EXPECT_TRUE(PathMeta::WriteObjectKeys(own, false, EReliveLevelIds::eBonewerkz, false));
    EXPECT_EQ(FirstObject(own)["no_eyes_x_offset"], true);
}

TEST(DataDriven, TheFleechOfTheMudancheeVaultEnderCameraIsDisabledAndNoOtherIs)
{
    // The ender's paths are in the folder of the vault: path 9 of it is the ender
    nlohmann::json hack = PathWithObject(9, "4", "fleech");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(hack, false, EReliveLevelIds::eMudancheeVault, true));
    EXPECT_EQ(FirstObject(hack)["disabled"], true);

    nlohmann::json otherCamera = PathWithObject(9, "5", "fleech");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(otherCamera, false, EReliveLevelIds::eMudancheeVault, true));
    nlohmann::json otherLevel = PathWithObject(9, "4", "fleech");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(otherLevel, false, EReliveLevelIds::eMudomoVault, true));
}

TEST(DataDriven, TheMinesExplosionSetHasAirExplosionsAndNoOtherDoes)
{
    nlohmann::json mines = PathWithObject(1, "1", "explosion_set");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(mines, false, EReliveLevelIds::eMines, true));
    EXPECT_EQ(FirstObject(mines)["air_explosions"], true);
    nlohmann::json bonewerkz = PathWithObject(1, "1", "explosion_set");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(bonewerkz, false, EReliveLevelIds::eBonewerkz, true));
}

TEST(DataDriven, TheAoHacksAreWrittenForTheirLevelsOnly)
{
    const auto aoPath = [](int pathId, const char* type)
    {
        nlohmann::json path = PathWithObject(pathId, "1", type);
        path["game"] = "AO";
        return path;
    };
    nlohmann::json ball = aoPath(2, "rolling_ball");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(ball, true, EReliveLevelIds::eForestTemple, true));
    EXPECT_EQ(FirstObject(ball)["ends_as_crushed_bees"], true);
    EXPECT_EQ(FirstObject(ball)["crushed_bees_x"], 2522);
    EXPECT_EQ(FirstObject(ball)["crushed_bees_y"], 1300);
    nlohmann::json otherPath = aoPath(1, "rolling_ball");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(otherPath, true, EReliveLevelIds::eForestTemple, true));

    nlohmann::json zball = aoPath(1, "z_ball");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(zball, true, EReliveLevelIds::eForestTemple, true));
    EXPECT_EQ(FirstObject(zball)["use_start_pos_effects"], true);
    nlohmann::json zballElsewhere = aoPath(1, "z_ball");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(zballElsewhere, true, EReliveLevelIds::eRuptureFarms, true));

    for (const EReliveLevelIds level : {EReliveLevelIds::eRuptureFarms, EReliveLevelIds::eRuptureFarmsReturn})
    {
        nlohmann::json hoist = aoPath(1, "hoist");
        EXPECT_TRUE(PathMeta::WriteObjectKeys(hoist, true, level, true));
        EXPECT_EQ(FirstObject(hoist)["rocks"], "RuptureFarms");
    }
    nlohmann::json hoistElsewhere = aoPath(1, "hoist");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(hoistElsewhere, true, EReliveLevelIds::eStockYards, true));

    nlohmann::json item = aoPath(1, "falling_item");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(item, true, EReliveLevelIds::eLines, true));
    EXPECT_EQ(FirstObject(item)["tinted"], true);
    EXPECT_EQ(FirstObject(item)["tint_r"], 77);
    EXPECT_EQ(FirstObject(item)["tint_g"], 120);
    EXPECT_EQ(FirstObject(item)["tint_b"], 190);
    nlohmann::json itemElsewhere = aoPath(1, "falling_item");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(itemElsewhere, true, EReliveLevelIds::eStockYards, true));
}

TEST(DataDriven, AnOlderAoGasCountdownGetsTheBoardRoomsValues)
{
    nlohmann::json path = OldPath("AO", 1);
    path["map"]["cameras"] = nlohmann::json::array({nlohmann::json{{"name", "1"}, {"map_objects", nlohmann::json::array({nlohmann::json{{"tlv_type", "gas_countdown"}, {"gas_countdown_timer", 0}, {"stop_timer_switch_id", 0}}})}}});
    EXPECT_TRUE(PathMeta::WriteObjectKeys(path, true, EReliveLevelIds::eBoardRoom, true));
    EXPECT_EQ(FirstObject(path)["gas_countdown_timer"], 3600);
    EXPECT_EQ(FirstObject(path)["stop_timer_switch_id"], 70);
    // Done once: a second upgrade changes nothing
    EXPECT_FALSE(PathMeta::WriteObjectKeys(path, true, EReliveLevelIds::eBoardRoom, true));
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

TEST(DataDriven, ASwitchFieldOfATlvIsANumberOrTheNameOfAGlobalSwitch)
{
    relive::Path_Door door;
    door.mSwitchId = 7;
    door.mHub2.mName = "a_global";
    const nlohmann::json j = door;
    // a level switch stays a plain number in the json, a global is its name
    EXPECT_TRUE(j["switch_id"].is_number_unsigned());
    EXPECT_EQ(j["switch_id"], 7);
    EXPECT_EQ(j["hub_1"], 0);
    EXPECT_EQ(j["hub_2"], "a_global");
    const relive::Path_Door back = j.get<relive::Path_Door>();
    EXPECT_EQ(back.mSwitchId.mId, 7);
    EXPECT_TRUE(back.mSwitchId.mName.empty());
    EXPECT_EQ(back.mHub2.mName, "a_global");
    // an old path json (numbers only) reads as before, and the field reads as the number
    EXPECT_EQ(static_cast<u16>(back.mSwitchId), 7);
    EXPECT_FALSE(back.mHub1.IsSet());

    // a name the game declares reads as its global id, one it does not is no switch
    SwitchStates_DeclareGlobals({"a_global"});
    EXPECT_EQ(static_cast<u16>(back.mHub2), SwitchStates::kGlobalFirst);
    SwitchStates_DeclareGlobals({});
    EXPECT_EQ(static_cast<u16>(back.mHub2), SwitchStates::kNoSwitch);
}

TEST(DataDriven, TheOriginalLevelsKeepTheirNumbersAndAModLevelIsNumberedFrom3000ByItsName)
{
    LevelRegistry::Reset();
    EXPECT_EQ(LevelRegistry::FromName("mines"), EReliveLevelIds::eMines);
    EXPECT_EQ(LevelRegistry::FromName("scrabania_temple_escape"), EReliveLevelIds::eDesertEscape);
    EXPECT_EQ(LevelRegistry::FromName("none"), EReliveLevelIds::eNone);
    EXPECT_EQ(LevelRegistry::Name(EReliveLevelIds::eLines), "monsaic_lines");
    EXPECT_FALSE(LevelRegistry::IsModLevel(EReliveLevelIds::eDesertEscape));

    EReliveLevelIds found = EReliveLevelIds::eNone;
    EXPECT_FALSE(LevelRegistry::Find("my_mod_level", found));
    const EReliveLevelIds mod = LevelRegistry::FromName("my_mod_level");
    EXPECT_EQ(static_cast<s32>(mod), 3000);
    EXPECT_TRUE(LevelRegistry::IsModLevel(mod));
    EXPECT_EQ(LevelRegistry::FromName("my_mod_level"), mod);
    EXPECT_EQ(static_cast<s32>(LevelRegistry::FromName("another")), 3001);
    EXPECT_EQ(LevelRegistry::Name(mod), "my_mod_level");

    // the json of a level is its name, and a name read makes the level
    EXPECT_EQ(nlohmann::json(mod), "my_mod_level");
    EXPECT_EQ(nlohmann::json(EReliveLevelIds::eMines), "mines");
    EXPECT_EQ(nlohmann::json("third").get<EReliveLevelIds>(), static_cast<EReliveLevelIds>(3002));

    // an ender's files are in the level before it; a mod's level can say the same
    EXPECT_EQ(LevelRegistry::DataFolder(EReliveLevelIds::eBarracks_Ender), "barracks");
    EXPECT_EQ(LevelRegistry::DataFolder(EReliveLevelIds::eBrewery_Ender), "brewery_ender");
    const EReliveLevelIds modEnder = LevelRegistry::Declare("my_ender", "my_mod_level");
    EXPECT_EQ(LevelRegistry::DataLevel(modEnder), mod);
    EXPECT_EQ(LevelRegistry::DataFolder(mod), "my_mod_level");
    LevelRegistry::Reset();
}

TEST(DataDriven, TheLevelsOfADataRootAndAModAreListedWithoutTheRegistryAndScannedInto)
{
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "relive_level_list_test";
    fs::remove_all(root);
    fs::create_directories(root / "data" / "levels" / "mines");
    fs::create_directories(root / "mod" / "levels" / "zeta");
    fs::create_directories(root / "mod" / "levels" / "alpha_ender");
    fs::create_directories(root / "mod" / "levels" / "no_info");
    std::ofstream(root / "data" / "levels" / "mines" / "level_info.json") << "{}";
    std::ofstream(root / "mod" / "levels" / "zeta" / "level_info.json") << "{}";
    std::ofstream(root / "mod" / "levels" / "alpha_ender" / "level_info.json") << R"({"files_in": "zeta"})";

    FileSystem files;
    LevelRegistry::Reset();
    const auto list = LevelRegistry::List(files, {(root / "data").string(), (root / "mod").string()});
    // the registry was not touched
    EReliveLevelIds found = EReliveLevelIds::eNone;
    EXPECT_FALSE(LevelRegistry::Find("zeta", found));
    ASSERT_EQ(list.size(), 30u);
    EXPECT_EQ(list[0].mName, "menu");
    EXPECT_TRUE(list[0].mOriginal);
    EXPECT_EQ(list[7].mName, "mudanchee_vault_ender");
    EXPECT_EQ(list[7].mFilesIn, "mudanchee_vault");
    EXPECT_EQ(list[28].mName, "alpha_ender");
    EXPECT_EQ(list[28].mFilesIn, "zeta");
    EXPECT_FALSE(list[28].mOriginal);
    EXPECT_EQ(list[29].mName, "zeta");

    // the game's scan declares the same
    LevelRegistry::Scan(files, (root / "mod").string());
    EXPECT_EQ(static_cast<s32>(LevelRegistry::FromName("alpha_ender")), 3000);
    EXPECT_EQ(static_cast<s32>(LevelRegistry::FromName("zeta")), 3001);
    EXPECT_EQ(LevelRegistry::DataFolder(LevelRegistry::FromName("alpha_ender")), "zeta");
    LevelRegistry::Reset();
    fs::remove_all(root);
}

TEST(DataDriven, WhatAbeCarriesHasItsTypeAndTheRulesOfPickingUp)
{
    ThrowableCarry carry;
    // Nothing carried: he throws the path's, picks up anything, and takes the type of what he picks up
    EXPECT_EQ(carry.ThrowType(0, PathThrowable::eRock), PathThrowable::eRock);
    EXPECT_TRUE(carry.CanPickUp(0, PathThrowable::eMeat, PathThrowable::eRock));
    carry.OnPickedUp(0, PathThrowable::eMeat, PathThrowable::eRock);
    EXPECT_EQ(carry.mType, PathThrowable::eMeat);
    // Carrying meat in a rock path: he throws meat, can pick up meat, not a rock
    EXPECT_EQ(carry.ThrowType(2, PathThrowable::eRock), PathThrowable::eMeat);
    EXPECT_TRUE(carry.CanPickUp(2, PathThrowable::eMeat, PathThrowable::eRock));
    EXPECT_FALSE(carry.CanPickUp(2, PathThrowable::eRock, PathThrowable::eRock));
    EXPECT_FALSE(carry.CanPickUp(1, PathThrowable::eBone, PathThrowable::eRock));
    // Having thrown the last, he takes what he finds next (the stale type is no obstacle)
    EXPECT_TRUE(carry.CanPickUp(0, PathThrowable::eRock, PathThrowable::eRock));
    carry.OnPickedUp(0, PathThrowable::eRock, PathThrowable::eRock);
    EXPECT_EQ(carry.mType, PathThrowable::eRock);

    // A count with no type (infinite throwables, the automation, a save from before the type was kept) is the path's
    ThrowableCarry unknown;
    EXPECT_EQ(unknown.ThrowType(3, PathThrowable::eBone), PathThrowable::eBone);
    EXPECT_TRUE(unknown.CanPickUp(3, PathThrowable::eBone, PathThrowable::eBone));
    EXPECT_FALSE(unknown.CanPickUp(3, PathThrowable::eRock, PathThrowable::eBone));
    unknown.OnPickedUp(3, PathThrowable::eBone, PathThrowable::eBone);
    EXPECT_EQ(unknown.mType, PathThrowable::eBone);

    EXPECT_EQ(ThrowableCarry::TypeOf(ReliveTypes::eRock), PathThrowable::eRock);
    EXPECT_EQ(ThrowableCarry::TypeOf(ReliveTypes::eGrenade), PathThrowable::eGrenade);
    EXPECT_EQ(ThrowableCarry::TypeOf(ReliveTypes::eAbe), PathThrowable::eNone);
}

TEST(DataDriven, ThePathsMapHasNoOverlayIdAndTheThrowableOfTheOriginalTable)
{
    nlohmann::json map = nlohmann::json::object();
    PathMeta::WritePathKeys(map, false, EReliveLevelIds::eMines, 1);
    EXPECT_EQ(map.value("throwable", std::string()), "rock");
    EXPECT_FALSE(map.contains("overlay_id"));
    nlohmann::json ao = nlohmann::json::object();
    PathMeta::WritePathKeys(ao, true, EReliveLevelIds::eForestTemple, 2);
    EXPECT_EQ(ao.value("throwable", std::string()), "meat");
    EXPECT_FALSE(ao.contains("overlay_id"));
}

TEST(DataDriven, TheStartOfTheConfigSaysWhereAbeBeginsInALevel)
{
    StoryConfig::StartSpec spec;
    ASSERT_TRUE(StoryConfig::ParseStartSpec(R"({"start": {"level": "mines", "path": 2, "camera": 3}})", spec));
    EXPECT_EQ(spec.mLevel, EReliveLevelIds::eMines);
    EXPECT_EQ(spec.mPath, 2);
    EXPECT_EQ(spec.mCamera, 3);
    EXPECT_FALSE(spec.mHasPosition);
    EXPECT_FALSE(spec.mHalf);
    EXPECT_EQ(spec.mAt, StoryConfig::StartSpec::At::eCameraDefault);

    ASSERT_TRUE(StoryConfig::ParseStartSpec(R"({"start": {"level": "mines", "x": 1312, "y": 460, "scale": "half"}})", spec));
    EXPECT_TRUE(spec.mHasPosition);
    EXPECT_EQ(spec.mX, 1312);
    EXPECT_EQ(spec.mY, 460);
    EXPECT_TRUE(spec.mHalf);
    EXPECT_EQ(spec.mPath, 1);

    // one of x and y is no position
    ASSERT_TRUE(StoryConfig::ParseStartSpec(R"({"start": {"level": "mines", "x": 5}})", spec));
    EXPECT_FALSE(spec.mHasPosition);

    ASSERT_TRUE(StoryConfig::ParseStartSpec(R"({"start": {"level": "mines", "at": "continue_point"}})", spec));
    EXPECT_EQ(spec.mAt, StoryConfig::StartSpec::At::eContinuePoint);
    ASSERT_TRUE(StoryConfig::ParseStartSpec(R"({"start": {"level": "mines", "at": "start"}})", spec));
    EXPECT_EQ(spec.mAt, StoryConfig::StartSpec::At::eStart);
}

TEST(DataDriven, ALevelNumberOfASaveIsKeptByNameWhenItIsAModLevel)
{
    LevelRegistry::Reset();
    nlohmann::json original;
    LevelRegistry::SaveNumber(original, "level", static_cast<s16>(EReliveLevelIds::eMines));
    // the original's levels are saved as the number only, as they always were
    EXPECT_EQ(original.size(), 1u);
    EXPECT_EQ(LevelRegistry::LoadNumber(original, "level"), static_cast<s16>(EReliveLevelIds::eMines));

    const s16 mod = static_cast<s16>(LevelRegistry::FromName("my_mod_level"));
    nlohmann::json saved;
    LevelRegistry::SaveNumber(saved, "level", mod);
    EXPECT_EQ(saved["level_name"], "my_mod_level");
    // a session where the mod level got another number reads the name
    LevelRegistry::Reset();
    LevelRegistry::FromName("first_other");
    EXPECT_EQ(LevelRegistry::LoadNumber(saved, "level"), 3001);
    LevelRegistry::Reset();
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

TEST(DataDriven, TheMinesDeathDropsAreSilentForAMineCarAndTheLiftsOfTheVaultsHaveTheirWheelKeys)
{
    nlohmann::json drop = PathWithObject(1, "1", "death_drop");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(drop, false, EReliveLevelIds::eMines, true));
    EXPECT_EQ(FirstObject(drop)["silent_for_mine_car"], true);
    nlohmann::json dropElsewhere = PathWithObject(1, "1", "death_drop");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(dropElsewhere, false, EReliveLevelIds::eBonewerkz, true));

    // Necrum's lifts: the wheel squeaks every frame and is in front; the vaults' squeak every frame only; Mines' have neither
    nlohmann::json necrum = PathWithObject(1, "1", "lift_point");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(necrum, false, EReliveLevelIds::eNecrum, true));
    EXPECT_EQ(FirstObject(necrum)["wheel_squeaks_every_frame"], true);
    EXPECT_EQ(FirstObject(necrum)["wheel_in_front_of_lift"], true);
    nlohmann::json vault = PathWithObject(1, "1", "lift_point");
    EXPECT_TRUE(PathMeta::WriteObjectKeys(vault, false, EReliveLevelIds::eMudomoVault, true));
    EXPECT_EQ(FirstObject(vault)["wheel_squeaks_every_frame"], true);
    EXPECT_EQ(FirstObject(vault)["wheel_in_front_of_lift"], false);
    nlohmann::json mines = PathWithObject(1, "1", "lift_point");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(mines, false, EReliveLevelIds::eMines, true));
}

TEST(DataDriven, AoTrialAndHubDoorsExitAtHalfScaleOutsideRuptureFarmsReturnAndTheElumPathsAreMarked)
{
    const auto aoDoor = [](const char* doorType)
    {
        nlohmann::json path = PathWithObject(1, "1", "door");
        path["game"] = "AO";
        path["map"]["cameras"][0]["map_objects"][0]["door_type"] = doorType;
        return path;
    };
    for (const char* type : {"trial_door", "hub_door"})
    {
        nlohmann::json inTemple = aoDoor(type);
        EXPECT_TRUE(PathMeta::WriteObjectKeys(inTemple, true, EReliveLevelIds::eForestTemple, true));
        EXPECT_EQ(FirstObject(inTemple)["exit_half_scale"], true);
        nlohmann::json inReturn = aoDoor(type);
        EXPECT_FALSE(PathMeta::WriteObjectKeys(inReturn, true, EReliveLevelIds::eRuptureFarmsReturn, true));
    }
    nlohmann::json basic = aoDoor("basic_door");
    EXPECT_FALSE(PathMeta::WriteObjectKeys(basic, true, EReliveLevelIds::eForestTemple, true));

    // The paths the Elum is killed on the way into: every path of Monsaic Lines, and path 9 of the Desert
    nlohmann::json lines = OldPath("AO", 3);
    ASSERT_TRUE(PathMeta::UpgradePathByFolderName(lines, "monsaic_lines"));
    EXPECT_EQ(lines["map"]["kills_elum"], true);
    nlohmann::json other = OldPath("AO", 15);
    ASSERT_TRUE(PathMeta::UpgradePathByFolderName(other, "rupture_farms"));
    EXPECT_EQ(other["map"]["kills_elum"], false);
}

#include "LevelColours.hpp"
#include "data_conversion/original_tables/OriginalTints.hpp"

static LevelInfo ColoursOf(bool isAo, EReliveLevelIds level)
{
    nlohmann::json json = nlohmann::json::object();
    OriginalTints::Write(json, isAo, level);
    LevelInfo info;
    LevelColours::Read(json, info);
    return info;
}

TEST(DataDriven, TheOriginalTintsAreWrittenPerLevelAsTheObjectTablesGaveThem)
{
    u8 r = 0;
    u8 g = 0;
    u8 b = 0;
    // AE: Abe is 102 everywhere but in a few levels; a lift's colour is 127 but in the Barracks
    EXPECT_TRUE(LevelColours::Tint(ColoursOf(false, EReliveLevelIds::eMines), "abe", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(102, 102, 102));
    EXPECT_TRUE(LevelColours::Tint(ColoursOf(false, EReliveLevelIds::eNecrum), "abe", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(102, 102, 80));
    EXPECT_TRUE(LevelColours::Tint(ColoursOf(false, EReliveLevelIds::eMudomoVault), "abe", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(120, 90, 120));
    EXPECT_TRUE(LevelColours::Tint(ColoursOf(false, EReliveLevelIds::eBarracks), "lift_point", r, g, b));
    EXPECT_NE(std::make_tuple(r, g, b), std::make_tuple(127, 127, 127));
    // An AE class the AO does not have, and the other way round
    EXPECT_FALSE(LevelColours::Tint(ColoursOf(true, EReliveLevelIds::eRuptureFarms), "fleech", r, g, b));
    EXPECT_FALSE(LevelColours::Tint(ColoursOf(false, EReliveLevelIds::eMines), "security_claw", r, g, b));
    // AO Sligs and timed mines are only coloured (and given their palette) in the levels that have a row; Stock Yards has one
    const LevelInfo stockYards = ColoursOf(true, EReliveLevelIds::eStockYards);
    EXPECT_TRUE(LevelColours::Tint(stockYards, "slig", r, g, b));
    EXPECT_EQ(LevelColours::Palette(stockYards, "slig"), "stock_yards_slig.pal");
    EXPECT_EQ(LevelColours::Palette(stockYards, "rock"), "blue_rock.pal");
    EXPECT_EQ(LevelColours::Palette(stockYards, "rock_sack"), "blue_rock_sack.pal");
    EXPECT_EQ(LevelColours::Palette(stockYards, "slog_gib"), "stock_yards_slog_gib.pal");
    EXPECT_TRUE(LevelColours::Tint(stockYards, "dove", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(30, 30, 30));
    EXPECT_TRUE(LevelColours::Tint(stockYards, "particle_burst", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(60, 60, 60));
    const LevelInfo farms = ColoursOf(true, EReliveLevelIds::eRuptureFarms);
    EXPECT_FALSE(LevelColours::Tint(farms, "slig", r, g, b));
    EXPECT_TRUE(LevelColours::Palette(farms, "slig").empty());
    EXPECT_TRUE(LevelColours::Palette(farms, "rock").empty());
    EXPECT_FALSE(LevelColours::Tint(farms, "dove", r, g, b));
    // A level that is not in a table (a table that has no terminator gives the last row; one that has gives its terminator's)
    EXPECT_TRUE(LevelColours::Tint(ColoursOf(false, EReliveLevelIds::eFeeCoDepot_Ender), "abe", r, g, b));
    EXPECT_TRUE(LevelColours::Tint(ColoursOf(true, EReliveLevelIds::eRuptureFarms), "abe", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(102, 102, 102));
}

TEST(DataDriven, ALevelsTintsAndPalettesAreReadAndAnEnderPathsOwnReplaceThem)
{
    nlohmann::json level = {{"tints", {{"abe", {1, 2, 3}}, {"slig", {4, 5, 6}}}}, {"palettes", {{"rock", "x.pal"}}}};
    LevelInfo info;
    LevelColours::Read(level, info);
    u8 r = 0;
    u8 g = 0;
    u8 b = 0;
    EXPECT_TRUE(LevelColours::Tint(info, "slig", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(4, 5, 6));
    EXPECT_EQ(LevelColours::Palette(info, "rock"), "x.pal");
    // a path of an ender level has its own, which replace the level's: a class it does not name has none
    nlohmann::json ender = {{"tints", {{"abe", {7, 8, 9}}}}, {"palettes", nlohmann::json::object()}};
    LevelColours::Read(ender, info);
    EXPECT_TRUE(LevelColours::Tint(info, "abe", r, g, b));
    EXPECT_EQ(std::make_tuple(r, g, b), std::make_tuple(7, 8, 9));
    EXPECT_FALSE(LevelColours::Tint(info, "slig", r, g, b));
    EXPECT_TRUE(LevelColours::Palette(info, "rock").empty());
    // a json without them leaves what the info had
    LevelColours::Read(nlohmann::json::object(), info);
    EXPECT_TRUE(LevelColours::Tint(info, "abe", r, g, b));
}

#include <set>
#include <algorithm>

TEST(DataDriven, TheKnownTintClassesAreUniqueCoverEveryClassTheConverterWritesAndEveryTlvClassIsKnown)
{
    const std::vector<std::string>& known = LevelColours::KnownClasses();
    EXPECT_FALSE(known.empty());
    EXPECT_EQ(std::set<std::string>(known.begin(), known.end()).size(), known.size()) << "a class is listed once";
    // every class the converter writes into a level_info.json, for every level of both games, is a known class (the editor offers the known ones)
    for (const bool isAo : {false, true})
    {
        for (int level = static_cast<int>(EReliveLevelIds::eMenu); level <= static_cast<int>(EReliveLevelIds::eDesertEscape); ++level)
        {
            nlohmann::json json = nlohmann::json::object();
            OriginalTints::Write(json, isAo, static_cast<EReliveLevelIds>(level));
            for (const char* key : {"tints", "palettes"})
            {
                if (json.contains(key))
                {
                    for (auto it = json[key].begin(); it != json[key].end(); ++it)
                    {
                        EXPECT_NE(std::find(known.begin(), known.end(), it.key()), known.end()) << "the converter writes " << key << " for the class " << it.key() << " which LevelColours::KnownClasses does not list";
                    }
                }
            }
        }
    }
    // the class an object of a TLV type is made with is a known class, and the common ones are what the games call them
    for (int t = 0; t < 400; ++t)
    {
        const char* cls = LevelColours::ClassOf(static_cast<ReliveTypes>(t));
        if (*cls)
        {
            EXPECT_NE(std::find(known.begin(), known.end(), cls), known.end()) << cls;
        }
    }
    EXPECT_STREQ(LevelColours::ClassOf(ReliveTypes::eSlig), "slig");
    EXPECT_STREQ(LevelColours::ClassOf(ReliveTypes::eMudokon), "mudokon");
    EXPECT_STREQ(LevelColours::ClassOf(ReliveTypes::eLiftPoint), "lift_point");
    EXPECT_STREQ(LevelColours::ClassOf(ReliveTypes::eDoor), "") << "a door takes no level colour";
}


// ---- what a TLV's rectangle means to the game (ObjectInit/RectUse.hpp) ----

#include "../ObjectInit/RectUse.hpp"

TEST(RectUse, PointAndPositionOnlyTypesAreNotAreasPerGameAndTheTypesThatReadTheSizeAreAreas)
{
    EXPECT_EQ(RectUse::Of(ReliveTypes::eSecurityOrb, GameType::eAe), RectUse::Kind::ePoint);
    EXPECT_EQ(RectUse::Of(ReliveTypes::eSecurityOrb, GameType::eAo), RectUse::Kind::ePoint);
    EXPECT_NE(std::string(RectUse::Reason(ReliveTypes::eSecurityOrb, GameType::eAe)).find("SecurityOrb.cpp"), std::string::npos);
    // The size is only used to work out one position
    for (const ReliveTypes t : {ReliveTypes::eMine, ReliveTypes::eUXB, ReliveTypes::eFlyingSlig, ReliveTypes::eMudokon, ReliveTypes::eSlog, ReliveTypes::eFootSwitch})
    {
        EXPECT_EQ(RectUse::Of(t, GameType::eAe), RectUse::Kind::ePositionOnly) << static_cast<int>(t);
    }
    // A lever is an area in AE (the Slig finds it by its rectangle) and position only in AO
    EXPECT_EQ(RectUse::Of(ReliveTypes::eLever, GameType::eAe), RectUse::Kind::eArea);
    EXPECT_EQ(RectUse::Of(ReliveTypes::eLever, GameType::eAo), RectUse::Kind::ePositionOnly);
    // A trigger, a range, a floor to stand on, a door Abe finds by area
    for (const ReliveTypes area : {ReliveTypes::eDeathDrop, ReliveTypes::eSoftLanding, ReliveTypes::eMotionDetector, ReliveTypes::eTrapDoor, ReliveTypes::eDoor, ReliveTypes::eHoist, ReliveTypes::eEdge,
                                   ReliveTypes::eLiftPoint, ReliveTypes::eMusicTrigger, ReliveTypes::eShadowZone, ReliveTypes::eSlig})
    {
        EXPECT_EQ(RectUse::Of(area, GameType::eAe), RectUse::Kind::eArea) << static_cast<int>(area);
        EXPECT_STREQ(RectUse::Reason(area, GameType::eAe), "");
    }
}
