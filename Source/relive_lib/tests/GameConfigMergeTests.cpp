// A mod's game_config.json is laid over the game's section by section (GameConfigMerge.hpp, DATA_DRIVEN.md section 16)

#include "GameConfigMerge.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

static const char kGame[] = R"({"version": 5, "start": {"level": "menu"}, "menu_level": "menu", "global_switches": ["a", "b", "c"],
    "rules": [{"on_arrive": {"level": "mines"}}], "endings": [{"name": "good"}], "level_select": [{"name": "x"}]})";

TEST(GameConfigMerge, NoModFileIsTheGamesTextUnchanged)
{
    const GameConfigMerge::Result r = GameConfigMerge::Merge(kGame, "");
    EXPECT_EQ(r.mText, kGame);
    EXPECT_TRUE(r.mError.empty());
    EXPECT_EQ(r.mOrigins.at("rules"), GameConfigMerge::Origin::eGame);
}

TEST(GameConfigMerge, ASectionTheModHasReplacesTheGamesWholeAndTheOthersComeFromTheGame)
{
    const GameConfigMerge::Result r = GameConfigMerge::Merge(kGame, R"({"start": {"level": "mines", "path": 1}, "endings": []})");
    const nlohmann::json j = nlohmann::json::parse(r.mText);
    EXPECT_EQ(j["start"], (nlohmann::json{{"level", "mines"}, {"path", 1}}));
    // An explicit empty list is the mod saying "none"
    EXPECT_TRUE(j["endings"].empty());
    EXPECT_EQ(j["rules"].size(), 1u);
    EXPECT_EQ(j["level_select"].size(), 1u);
    EXPECT_EQ(j["version"], 5);
    EXPECT_EQ(r.mOrigins.at("start"), GameConfigMerge::Origin::eMod);
    EXPECT_EQ(r.mOrigins.at("endings"), GameConfigMerge::Origin::eMod);
    EXPECT_EQ(r.mOrigins.at("rules"), GameConfigMerge::Origin::eGame);
}

TEST(GameConfigMerge, TheGlobalSwitchesAreTheModsNamesInItsOrderThenTheGamesItDidNotList)
{
    const nlohmann::json j = nlohmann::json::parse(GameConfigMerge::Merge(kGame, R"({"global_switches": ["new", "c"]})").mText);
    EXPECT_EQ(j["global_switches"], (nlohmann::json::array({"new", "c", "a", "b"})));
    // An empty list does not undeclare the game's
    const GameConfigMerge::Result empty = GameConfigMerge::Merge(kGame, R"({"global_switches": []})");
    EXPECT_EQ(nlohmann::json::parse(empty.mText)["global_switches"], (nlohmann::json::array({"a", "b", "c"})));
    EXPECT_EQ(empty.mOrigins.at("global_switches"), GameConfigMerge::Origin::eBoth);
}

TEST(GameConfigMerge, AModsVersionIsIgnoredAndATextThatIsNotJsonLeavesTheGamesWithAnError)
{
    EXPECT_EQ(nlohmann::json::parse(GameConfigMerge::Merge(kGame, R"({"version": 1})").mText)["version"], 5);
    const GameConfigMerge::Result bad = GameConfigMerge::Merge(kGame, "{ not json");
    EXPECT_FALSE(bad.mError.empty());
    EXPECT_EQ(bad.mText, kGame);
}

TEST(GameConfigMerge, LayersAreAppliedInOrderTheFirstIsTheHighest)
{
    const GameConfigMerge::Result r = GameConfigMerge::MergeLayers({R"({"endings": [{"name": "top"}]})", R"({"endings": [{"name": "middle"}], "rules": []})", kGame});
    const nlohmann::json j = nlohmann::json::parse(r.mText);
    EXPECT_EQ(j["endings"][0]["name"], "top");
    EXPECT_TRUE(j["rules"].empty());
    EXPECT_EQ(j["level_select"].size(), 1u);
    EXPECT_EQ(r.mOrigins.at("endings"), GameConfigMerge::Origin::eMod);
    EXPECT_EQ(r.mOrigins.at("level_select"), GameConfigMerge::Origin::eGame);
}
