// Themes (Themes.hpp): the themes a type has in the data directories, a theme's data, an unknown theme's fall back, and the theme an old path gets from its level
// (ThemeSelection.hpp, PathPlacement::UpgradeToCurrent).

#include "Themes.hpp"
#include "GameObjects/SackLook.hpp"
#include "GameObjects/ThrowableCarry.hpp"
#include "ResourceManager.hpp"
#include "GameType.hpp"
#include "data_conversion/guid.hpp"
#include "data_conversion/file_system.hpp"
#include "data_conversion/PathPlacement.hpp"
#include "data_conversion/ThemeSelection.hpp"
#include "ScratchDir.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <filesystem>

static void MakeTheme(const std::string& base, const char* type, const char* theme, const std::string& data = std::string())
{
    const std::filesystem::path dir = std::filesystem::path(base) / "animations" / type / theme;
    std::filesystem::create_directories(dir);
    if (!data.empty())
    {
        FileSystem fs;
        const std::string path = (dir / Themes::kDataFileName).generic_string();
        fs.Save(path.c_str(), std::vector<u8>(data.begin(), data.end()));
    }
}

TEST(Themes, ListIsTheDirectoriesOfEveryDataDirectoryEachOnceSorted)
{
    ScratchDir dir;
    const std::string mod = dir.SubPath("mod");
    const std::string game = dir.SubPath("ae");
    const std::string other = dir.SubPath("ao");
    MakeTheme(game, "lifts", "Mines");
    MakeTheme(game, "lifts", "Necrum");
    MakeTheme(mod, "lifts", "Necrum");
    MakeTheme(mod, "lifts", "Glass");
    MakeTheme(other, "lifts", "Forest");
    MakeTheme(game, "trap_doors", "Industrial");

    FileSystem fs;
    const std::vector<std::string> paths = {mod, game, other};
    EXPECT_EQ(Themes::List(fs, paths, ThemedType::eLiftPoint), (std::vector<std::string>{"Forest", "Glass", "Mines", "Necrum"}));
    EXPECT_EQ(Themes::List(fs, paths, ThemedType::eTrapDoor), (std::vector<std::string>{"Industrial"}));
    EXPECT_TRUE(Themes::List(fs, paths, ThemedType::eLever).empty());
    EXPECT_TRUE(Themes::Exists(fs, paths, ThemedType::eLiftPoint, "Glass"));
    EXPECT_FALSE(Themes::Exists(fs, paths, ThemedType::eLiftPoint, "Nope"));
    EXPECT_FALSE(Themes::Exists(fs, paths, ThemedType::eLiftPoint, ""));
}

TEST(Themes, ADataFileGivesTheThemesDataTheFirstDirectoryThatHasOneWins)
{
    ScratchDir dir;
    const std::string mod = dir.SubPath("mod");
    const std::string game = dir.SubPath("ae");
    MakeTheme(game, "doors", "Barracks", R"({"yAdjust": 14})");
    MakeTheme(game, "lifts", "Desert", R"({"rope": "R1", "ropeXOffsets": [2, 1], "imagesFrom": "Forest"})");
    MakeTheme(mod, "doors", "Barracks", R"({"yAdjust": 3})");

    FileSystem fs;
    const std::vector<std::string> paths = {mod, game};
    EXPECT_EQ(Themes::LoadData(fs, paths, ThemedType::eDoor, "Barracks").mYAdjust, 3);
    const ThemeData lift = Themes::LoadData(fs, {game}, ThemedType::eLiftPoint, "Desert");
    EXPECT_EQ(lift.mRope, "R1");
    EXPECT_EQ(lift.mRopeXOffsets[0], 2);
    EXPECT_EQ(lift.mRopeXOffsets[1], 1);
    EXPECT_EQ(lift.mImagesFrom, "Forest");
    // A theme with no data file has the defaults
    MakeTheme(game, "doors", "Plain");
    EXPECT_EQ(Themes::LoadData(fs, {game}, ThemedType::eDoor, "Plain").mYAdjust, 0);
    // A data file round trips
    ThemeData data;
    data.mXOffset = -2;
    data.mRope = "Lines";
    data.mRopeXOffsets[1] = 5;
    const std::string text = Themes::ToJson(data);
    MakeTheme(game, "pull_ring_rope", "Round", text);
    const ThemeData back = Themes::LoadData(fs, {game}, ThemedType::ePullRingRope, "Round");
    EXPECT_EQ(back.mXOffset, -2);
    EXPECT_EQ(back.mRope, "Lines");
    EXPECT_EQ(back.mRopeXOffsets[1], 5);
}

TEST(Themes, TheFactsOfATrapDoorHaveTheBoundOfItsClosedFrameAndFollowImagesFrom)
{
    ScratchDir dir;
    const std::string game = dir.SubPath("ae");
    MakeTheme(game, "trap_doors", "Industrial");
    MakeTheme(game, "trap_doors", "Copy", R"({"imagesFrom": "Industrial"})");
    FileSystem fs;
    const std::string anim = R"({"attributes": {}, "frames": [{"bound_min": {"x": -22, "y": -83}, "bound_max": {"x": 1, "y": 2}}]})";
    const std::string path = (std::filesystem::path(game) / "animations" / "trap_doors" / "Industrial" / "TrapDoor_Closed.json").generic_string();
    fs.Save(path.c_str(), std::vector<u8>(anim.begin(), anim.end()));

    const ThemeFacts facts = Themes::ReadFacts(fs, {game}, ThemedType::eTrapDoor, "Copy");
    EXPECT_EQ(facts.mImages, "Industrial");
    EXPECT_EQ(facts.mBoundMinY, 83);
    EXPECT_TRUE(Themes::ReadFacts(fs, {game}, ThemedType::eTrapDoor, "Nope").mImages.empty());
}

TEST(ThemeSelection, EachLevelGetsTheLookTheOldCodeGaveIt)
{
    EXPECT_STREQ(ThemeSelection::For(false, "mines", "lift_point"), "Mines");
    EXPECT_STREQ(ThemeSelection::For(false, "necrum", "lift_point"), "Necrum");
    EXPECT_STREQ(ThemeSelection::For(false, "mudomo_vault_ender", "lift_point"), "Necrum");
    EXPECT_STREQ(ThemeSelection::For(false, "necrum", "trap_door"), "Industrial");
    EXPECT_STREQ(ThemeSelection::For(false, "mudanchee_vault", "trap_door"), "Tribal");
    EXPECT_STREQ(ThemeSelection::For(false, "necrum", "slam_door"), "Vault");
    EXPECT_STREQ(ThemeSelection::For(false, "bonewerkz_ender", "foot_switch"), "Bonewerkz");
    EXPECT_STREQ(ThemeSelection::For(false, "barracks", "foot_switch"), "Industrial");
    EXPECT_STREQ(ThemeSelection::For(true, "scrabania", "lift_point"), "Desert");
    EXPECT_STREQ(ThemeSelection::For(true, "scrabania_temple_escape", "lift_point"), "Desert2");
    EXPECT_STREQ(ThemeSelection::For(true, "paramonia_temple_escape", "lift_point"), "Forest");
    EXPECT_STREQ(ThemeSelection::For(true, "stock_yards", "lever"), "RuptureFarms");
    EXPECT_STREQ(ThemeSelection::For(true, "monsaic_lines", "lever"), "Lines");
    EXPECT_STREQ(ThemeSelection::For(true, "scrabania_temple", "pull_ring_rope"), "Desert2");
    EXPECT_STREQ(ThemeSelection::For(true, "paramonia", "pull_ring_rope"), "Default");
    EXPECT_STREQ(ThemeSelection::For(true, "board_room", "trap_door"), "RuptureFarms");
    EXPECT_TRUE(ThemeSelection::HasTheme("lever"));
    EXPECT_FALSE(ThemeSelection::HasTheme("door"));
}

TEST(ThemeSelection, AnOlderPathGetsItsThemesOnceAndOnlyWithALevel)
{
    const nlohmann::json original = nlohmann::json::parse(R"({"path_version": 26, "game": "AE", "map": {"path_id": 1, "collisions": [], "cameras": [{"id": 1, "name": "1", "x": 0, "y": 0, "map_objects": [
      {"tlv_type": "lift_point", "base": {"id": {"guid": "{01060F08-00000000-00000000-00000000}"}, "top_left_x": 0, "top_left_y": 0, "bottom_right_x": 24, "bottom_right_y": 24, "length": 0, "tlv_flags": 0, "tlv_specific_meaning": 0}},
      {"tlv_type": "slam_door", "base": {"id": {"guid": "{01060F09-00000000-00000000-00000000}"}, "top_left_x": 0, "top_left_y": 0, "bottom_right_x": 24, "bottom_right_y": 24, "length": 0, "tlv_flags": 0, "tlv_specific_meaning": 0}, "theme": "Mine"},
      {"tlv_type": "hoist", "base": {"id": {"guid": "{01060F0A-00000000-00000000-00000000}"}, "top_left_x": 0, "top_left_y": 0, "bottom_right_x": 24, "bottom_right_y": 24, "length": 0, "tlv_flags": 0, "tlv_specific_meaning": 0}}
    ]}]}})");

    // No level: nothing to say the themes by
    nlohmann::json path = original;
    EXPECT_FALSE(PathPlacement::UpgradeToCurrent(path, nullptr));
    EXPECT_EQ(path, original);

    ASSERT_TRUE(PathPlacement::UpgradeToCurrent(path, nullptr, "necrum"));
    const nlohmann::json& objects = path["map"]["cameras"][0]["map_objects"];
    EXPECT_EQ(objects[0]["theme"], "Necrum");
    // A theme that is there stays
    EXPECT_EQ(objects[1]["theme"], "Mine");
    EXPECT_FALSE(objects[2].contains("theme"));

    // Once
    const nlohmann::json once = path;
    EXPECT_FALSE(PathPlacement::UpgradeToCurrent(path, nullptr, "necrum"));
    EXPECT_EQ(path, once);
}

TEST(Themes, AnUnknownThemeFallsBackToTheTypesDefaultAndAKnownOneIsKept)
{
    ScratchDir dir;
    const std::string game = dir.SubPath("data");
    const bool isAo = GetGameType() == GameType::eAo;
    MakeTheme(game, "trap_doors", Themes::DefaultTheme(ThemedType::eTrapDoor, isAo));
    MakeTheme(game, "trap_doors", "Glass", R"({"imagesFrom": "Glass2"})");

    FileSystem fs;
    ResourceManager resMan(fs, "");
    resMan.mSearchPaths = {game};
    const Guid id;

    const ResourceManager::ResolvedTheme& bogus = resMan.ResolveTheme(ThemedType::eTrapDoor, "Bogus", "Trap door", id);
    EXPECT_EQ(bogus.mName, Themes::DefaultTheme(ThemedType::eTrapDoor, isAo));
    EXPECT_EQ(bogus.mImages, bogus.mName);
    // An empty theme (a path from before themes) is unknown too
    EXPECT_EQ(resMan.ResolveTheme(ThemedType::eTrapDoor, "", "Trap door", id).mName, Themes::DefaultTheme(ThemedType::eTrapDoor, isAo));

    const ResourceManager::ResolvedTheme& glass = resMan.ResolveTheme(ThemedType::eTrapDoor, "Glass", "Trap door", id);
    EXPECT_EQ(glass.mName, "Glass");
    EXPECT_EQ(glass.mImages, "Glass2");
}

TEST(Themes, ASacksLookIsItsOwnThemeThenThePathsThrowableThenItsOwnKinds)
{
    // The TLV's theme wins over everything
    EXPECT_EQ(Themes::SackThemeName("Bone", PathThrowable::eMeat, PathThrowable::eRock), "Bone");
    // Else what the path gives
    EXPECT_EQ(Themes::SackThemeName("", PathThrowable::eMeat, PathThrowable::eRock), "Meat");
    EXPECT_EQ(Themes::SackThemeName("", PathThrowable::eRock, PathThrowable::eBone), "Rock");
    EXPECT_EQ(Themes::SackThemeName("", PathThrowable::eBone, PathThrowable::eRock), "Bone");
    // A path with none (or a grenade, which no sack looks like) is the object's own kind
    EXPECT_EQ(Themes::SackThemeName("", PathThrowable::eNone, PathThrowable::eMeat), "Meat");
    EXPECT_EQ(Themes::SackThemeName("", PathThrowable::eGrenade, PathThrowable::eBone), "Bone");
}

TEST(Themes, ASackWhoseLookTheGameHasNoArtForFallsBackToItsOwnKind)
{
    // AO has Rock and Meat but no Bone: a bone path's sack there looks like the object's own kind
    ScratchDir dir;
    const std::string game = dir.SubPath("data");
    MakeTheme(game, "sacks", "Rock");
    MakeTheme(game, "sacks", "Meat", R"({"hardHit": false})");

    FileSystem fs;
    ResourceManager resMan(fs, "");
    resMan.mSearchPaths = {game};
    const Guid id;

    EXPECT_EQ(resMan.ResolveSack("", PathThrowable::eMeat, PathThrowable::eRock, id).mName, "Meat");
    EXPECT_FALSE(resMan.ResolveSack("", PathThrowable::eMeat, PathThrowable::eRock, id).mData.mHardHit);
    EXPECT_EQ(resMan.ResolveSack("", PathThrowable::eBone, PathThrowable::eRock, id).mName, "Rock");
    EXPECT_TRUE(resMan.ResolveSack("", PathThrowable::eBone, PathThrowable::eRock, id).mData.mHardHit);
    EXPECT_EQ(resMan.ResolveSack("", PathThrowable::eNone, PathThrowable::eMeat, id).mName, "Meat");
}

TEST(Themes, NoAnimIdMovedWhenTheSackLooksCame)
{
    // A save holds the number of an object's animation, and the dump of a world has it: the last id of before is where it was, and the sacks' are after it
    EXPECT_EQ(static_cast<s32>(AnimId::BG_PinkFlame2), 1048);
    EXPECT_EQ(static_cast<s32>(AnimId::Sack_Themed_Idle), 1049);
    EXPECT_EQ(static_cast<s32>(AnimId::Sack_Themed_SoftHit), 1050);
    EXPECT_EQ(static_cast<s32>(AnimId::Sack_Themed_HardHit), 1051);
    // The old ids a save can hold are the themed ones now
    EXPECT_EQ(SackLook::FromSaved(AnimId::BoneBag_SoftHit), AnimId::Sack_Themed_SoftHit);
    EXPECT_EQ(SackLook::FromSaved(AnimId::MeatSack_Hit), AnimId::Sack_Themed_SoftHit);
    EXPECT_EQ(SackLook::FromSaved(AnimId::RockSack_HardHit), AnimId::Sack_Themed_HardHit);
    EXPECT_EQ(SackLook::FromSaved(AnimId::RockSack_Idle), AnimId::Sack_Themed_Idle);
    EXPECT_EQ(SackLook::FromSaved(AnimId::Abe_Head_Gib), AnimId::Abe_Head_Gib);
}

TEST(Themes, ARefusedPickupIsSaidOnceForEachAttemptAndAgainAfterTheButtonWasLetGo)
{
    ThrowableCarry carry;
    carry.mType = PathThrowable::eMeat;
    // He carries meat: a rock is refused, the meat is not
    EXPECT_FALSE(carry.CanPickUp(2, PathThrowable::eRock, PathThrowable::eRock));
    EXPECT_TRUE(carry.CanPickUp(2, PathThrowable::eMeat, PathThrowable::eRock));
    // The button held for many frames says it once
    EXPECT_TRUE(carry.ShouldSayRefusal());
    for (int i = 0; i < 30; i++)
    {
        EXPECT_FALSE(carry.ShouldSayRefusal());
    }
    // Let go, press again: a new attempt
    carry.OnPickupButtonReleased();
    EXPECT_TRUE(carry.ShouldSayRefusal());
    EXPECT_FALSE(carry.ShouldSayRefusal());
}
