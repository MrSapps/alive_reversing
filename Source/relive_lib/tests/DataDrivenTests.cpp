// What the original games hard-coded per level and path, as data (see Source/Tools/editor/DATA_DRIVEN.md): the movie list, the path's grid and throwable,
// the level's music, and a hidden status board as the camera's area.

#include "data_conversion/PathMeta.hpp"
#include "data_conversion/PathAreaBoards.hpp"
#include "data_conversion/FmvList.hpp"
#include "data_conversion/PathPlacement.hpp"
#include "../AliveLibAE/PathData.hpp"
#include "../AliveLibAO/PathData.hpp"
#include "data_conversion/original_tables/AEOriginalTables.hpp"
#include "data_conversion/original_tables/AOOriginalTables.hpp"
#include "MapWrapper.hpp"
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
