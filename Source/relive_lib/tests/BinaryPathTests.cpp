// Unit tests for BinaryPath's TLV spawn flags, which restart path relies on to bring back objects
// that removed themselves (an opened slam door) without reloading the path.

#include "BinaryPath.hpp"
#include "nlohmann/json.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include <gtest/gtest.h>

static relive::Path_TLV* AddSlamDoor(BinaryPath::CamEntry& cam, bool lastInCamera)
{
    auto pTlv = std::make_unique<relive::Path_SlamDoor>();
    if (lastInCamera)
    {
        pTlv->mTlvFlags.Set(relive::TlvFlags::eBit3_End_TLV_List);
    }
    relive::Path_TLV* raw = pTlv.get();
    cam.AddTLV(std::move(pTlv));
    return raw;
}

static void MarkSpawnedAndGone(relive::Path_TLV* pTlv)
{
    // What the path loader does when it constructs an object
    pTlv->mTlvFlags.Set(relive::TlvFlags::eBit1_Created);
    pTlv->mTlvFlags.Set(relive::TlvFlags::eBit2_Destroyed);
}

TEST(BinaryPath, ClearSpawnedFlagsMakesEveryTlvSpawnableAgain)
{
    BinaryPath path("path.json", 1);
    path.GetCameras().push_back(std::make_unique<BinaryPath::CamEntry>());
    path.GetCameras().push_back(std::make_unique<BinaryPath::CamEntry>());

    relive::Path_TLV* a = AddSlamDoor(*path.GetCameras()[0], false);
    relive::Path_TLV* b = AddSlamDoor(*path.GetCameras()[0], true);
    relive::Path_TLV* c = AddSlamDoor(*path.GetCameras()[1], true);
    for (auto* pTlv : {a, b, c})
    {
        MarkSpawnedAndGone(pTlv);
    }

    path.ClearSpawnedFlags();

    for (auto* pTlv : {a, b, c})
    {
        EXPECT_FALSE(pTlv->mTlvFlags.Get(relive::TlvFlags::eBit1_Created));
        EXPECT_FALSE(pTlv->mTlvFlags.Get(relive::TlvFlags::eBit2_Destroyed));
    }
}

TEST(BinaryPath, ClearSpawnedFlagsKeepsTheEndOfListMarker)
{
    BinaryPath path("path.json", 1);
    path.GetCameras().push_back(std::make_unique<BinaryPath::CamEntry>());
    relive::Path_TLV* first = AddSlamDoor(*path.GetCameras()[0], false);
    relive::Path_TLV* last = AddSlamDoor(*path.GetCameras()[0], true);
    MarkSpawnedAndGone(first);
    MarkSpawnedAndGone(last);

    path.ClearSpawnedFlags();

    EXPECT_FALSE(first->mTlvFlags.Get(relive::TlvFlags::eBit3_End_TLV_List));
    EXPECT_TRUE(last->mTlvFlags.Get(relive::TlvFlags::eBit3_End_TLV_List));
}

TEST(BinaryPath, TlvsOfAnUntouchedCameraAreLeftAlone)
{
    BinaryPath path("path.json", 1);
    path.GetCameras().push_back(std::make_unique<BinaryPath::CamEntry>());
    relive::Path_TLV* pTlv = AddSlamDoor(*path.GetCameras()[0], true);
    pTlv->mTlvSpecificMeaning = 7;

    path.ClearSpawnedFlags();

    EXPECT_EQ(pTlv->mTlvSpecificMeaning, 7);
}

// The editor keeps its own data (the manual routes of link lines) in an "editor" block at the top of the path json, next to "map". The game's loader reads "map" only: a path with the block loads
// to exactly what the path without it does.
TEST(BinaryPath, TheEditorBlockOfAPathJsonIsNotReadByTheLoader)
{
    nlohmann::json path = {
        {"game", "AE"},
        {"path_version", 21},
        {"map", {{"path_id", 3}, {"sound_info", {{"sound_theme", "mines"}}}, {"collisions", nlohmann::json::array()}, {"x_size", 2}, {"y_size", 1}, {"grid_width", 375}, {"grid_height", 260}, {"cameras", nlohmann::json::array({{{"x", 0}, {"y", 0}, {"id", 5}, {"name", "P03C01"}, {"map_objects", nlohmann::json::array()}}, {{"x", 1}, {"y", 0}, {"id", 6}, {"name", "P03C02"}, {"map_objects", nlohmann::json::array()}}})}}}};
    nlohmann::json withBlock = path;
    withBlock["editor"] = {{"link_routes", nlohmann::json::array({{{"from", {{"id", "{0A000008-00000000-00000000-00000000}"}, {"field", "Switch ID"}}}, {"to", {{"id", "{0A000028-00000000-00000000-00000000}"}, {"field", "Switch ID"}}}, {"from_at", {100.0, 200.0}}, {"to_at", {300.0, 200.0}}, {"points", {{160.0, 122.0}}}, {"label", 0.4}}})}, {"unknown_key", 1}};

    BinaryPath plain("path.json", 3);
    BinaryPath edited("path.json", 3);
    nlohmann::json a = path;
    nlohmann::json b = withBlock;
    plain.CreateFromJson(a);
    edited.CreateFromJson(b);
    ASSERT_EQ(plain.GetCameras().size(), edited.GetCameras().size());
    for (size_t i = 0; i < plain.GetCameras().size(); ++i)
    {
        EXPECT_EQ(plain.GetCameras()[i]->mX, edited.GetCameras()[i]->mX);
        EXPECT_EQ(plain.GetCameras()[i]->mId, edited.GetCameras()[i]->mId);
        EXPECT_EQ(plain.GetCameras()[i]->mName, edited.GetCameras()[i]->mName);
    }
    EXPECT_EQ(plain.CamsX(), edited.CamsX());
    EXPECT_EQ(plain.CamsY(), edited.CamsY());
    // and the loader did not touch the block
    EXPECT_EQ(b["editor"], withBlock["editor"]);
}
