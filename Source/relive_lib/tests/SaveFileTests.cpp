// The save files of both games as the menus read them (data_conversion/SaveFile.hpp, QuikSave::ReadText, AO::SaveGame::ReadText): any *.json in the game's
// folder can be picked, so whatever is in it has to come back as a reason, with nothing of the running game changed.

#include "data_conversion/SaveFile.hpp"
#include "data_conversion/file_system.hpp"
#include "data_conversion/AEQuicksaveJson.hpp"
#include "data_conversion/AOSaveSerialization.hpp"
#include "../AliveLibAE/QuikSave.hpp"
#include "../AliveLibAO/MainMenu.hpp"
#include "../AliveLibAO/SaveGame.hpp"

#include "ScratchDir.hpp"

#include <gtest/gtest.h>
#include <chrono>
#include <cstring>
#include <fstream>
#include <memory>

static nlohmann::json AeSave()
{
    auto save = std::make_unique<Quicksave>();
    save->mWorldInfo.mLevel = EReliveLevelIds::eMines;
    save->mWorldInfo.mPath = 4;
    save->mWorldInfo.mRescuedMudokons = 12;
    save->mObjectBlyData.WriteU32(1);
    save->mObjectBlyData.WriteU8(3);
    save->mObjectBlyData.WriteU8(5);
    nlohmann::json j;
    to_json(j, *save);
    return j;
}

static nlohmann::json AoSave()
{
    auto save = std::make_unique<AO::SaveData>();
    save->mCurrentLevel = EReliveLevelIds::eRuptureFarms;
    save->mCurrentPath = 15;
    save->mRescuedMudokons = 12;
    nlohmann::json j;
    AO::to_json(j, *save);
    return j;
}

// Reads the text into a save that already holds something, which must stay as it is when the text is refused
static SaveFile::Problem ReadAe(const std::string& text, SaveFile::Unversioned unversioned = SaveFile::Unversioned::eRefuse)
{
    auto save = std::make_unique<Quicksave>();
    save->mWorldInfo.mRescuedMudokons = 77;
    save->mObjectBlyData.WriteU32(0);
    const SaveFile::Problem problem = QuikSave::ReadText(text, unversioned, *save);
    EXPECT_EQ(save->mWorldInfo.mRescuedMudokons, problem == SaveFile::Problem::eNone ? 12 : 77);
    EXPECT_EQ(save->mObjectBlyData.Size(), problem == SaveFile::Problem::eNone ? 6u : 4u);
    return problem;
}

static SaveFile::Problem ReadAo(const std::string& text, SaveFile::Unversioned unversioned = SaveFile::Unversioned::eRefuse)
{
    auto save = std::make_unique<AO::SaveData>();
    save->mRescuedMudokons = 77;
    const SaveFile::Problem problem = AO::SaveGame::ReadText(text, unversioned, *save);
    EXPECT_EQ(save->mRescuedMudokons, problem == SaveFile::Problem::eNone ? 12 : 77);
    return problem;
}

// The numbers of the lift points are behind the flags, and a save from before they were kept loads without them
TEST(SaveFile, KeepsTheNumbersOfTheLifts)
{
    auto save = std::make_unique<Quicksave>();
    save->mWorldInfo.mLevel = EReliveLevelIds::eMines;
    save->mWorldInfo.mPath = 4;
    save->mObjectBlyData.WriteU32(1);
    save->mObjectBlyData.WriteU8(3);
    save->mObjectBlyData.WriteU8(5);
    save->mObjectBlyData.Write<s16>(30);
    save->mObjectBlyData.Write<s16>(-2);
    nlohmann::json j;
    to_json(j, *save);
    EXPECT_EQ(j.at("lift_numbers"), nlohmann::json::array({30, -2}));

    auto read = std::make_unique<Quicksave>();
    ASSERT_EQ(QuikSave::ReadText(j.dump(), SaveFile::Unversioned::eRefuse, *read), SaveFile::Problem::eNone);
    ASSERT_EQ(read->mObjectBlyData.Size(), save->mObjectBlyData.Size());
    EXPECT_EQ(std::memcmp(read->mObjectBlyData.Data(), save->mObjectBlyData.Data(), save->mObjectBlyData.Size()), 0);

    j.erase("lift_numbers");
    ASSERT_EQ(QuikSave::ReadText(j.dump(), SaveFile::Unversioned::eRefuse, *read), SaveFile::Problem::eNone);
    EXPECT_EQ(read->mObjectBlyData.Size(), 6u);

    auto aoSave = std::make_unique<AO::SaveData>();
    aoSave->mLiftNumbers = {30, 0};
    nlohmann::json ao;
    AO::to_json(ao, *aoSave);
    auto aoRead = std::make_unique<AO::SaveData>();
    ASSERT_EQ(AO::SaveGame::ReadText(ao.dump(), SaveFile::Unversioned::eRefuse, *aoRead), SaveFile::Problem::eNone);
    EXPECT_EQ(aoRead->mLiftNumbers, aoSave->mLiftNumbers);
    ao.erase("lift_numbers");
    ASSERT_EQ(AO::SaveGame::ReadText(ao.dump(), SaveFile::Unversioned::eRefuse, *aoRead), SaveFile::Problem::eNone);
    EXPECT_TRUE(aoRead->mLiftNumbers.empty());
}

static std::string Without(nlohmann::json j, const char* key)
{
    j.erase(key);
    return j.dump();
}

static std::string With(nlohmann::json j, const char* pointer, const nlohmann::json& value)
{
    j[nlohmann::json::json_pointer(pointer)] = value;
    return j.dump();
}

TEST(SaveFile, WhatAGameWroteIsRead)
{
    EXPECT_EQ(AeSave().at("version"), SaveFile::kVersion);
    EXPECT_EQ(AoSave().at("version"), SaveFile::kVersion);
    EXPECT_EQ(ReadAe(AeSave().dump()), SaveFile::Problem::eNone);
    EXPECT_EQ(ReadAo(AoSave().dump()), SaveFile::Problem::eNone);
}

TEST(SaveFile, WhatIsNoSaveIsDamaged)
{
    const std::string ae = AeSave().dump();
    const std::string ao = AoSave().dump();
    for (const std::string& text : {std::string(), std::string("{"), std::string("[]"), std::string("null"), std::string("12"), std::string(1000, '\0')})
    {
        EXPECT_EQ(ReadAe(text), SaveFile::Problem::eDamaged) << text;
        EXPECT_EQ(ReadAo(text), SaveFile::Problem::eDamaged) << text;
    }
    // Cut off, as a full disk left them
    EXPECT_EQ(ReadAe(ae.substr(0, ae.size() / 2)), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAe(ae.substr(0, ae.size() - 1)), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAo(ao.substr(0, ao.size() / 2)), SaveFile::Problem::eDamaged);
}

TEST(SaveFile, AnotherVersionIsRefused)
{
    for (const nlohmann::json& version : {nlohmann::json(0), nlohmann::json(SaveFile::kVersion + 1)})
    {
        EXPECT_EQ(ReadAe(With(AeSave(), "/version", version)), SaveFile::Problem::eOtherVersion);
        EXPECT_EQ(ReadAo(With(AoSave(), "/version", version)), SaveFile::Problem::eOtherVersion);
    }
    EXPECT_EQ(ReadAe(With(AeSave(), "/version", "one")), SaveFile::Problem::eDamaged);

    // From before there was one
    nlohmann::json ae = AeSave();
    nlohmann::json ao = AoSave();
    ae.erase("format");
    ao.erase("format");
    EXPECT_EQ(ReadAe(Without(ae, "version")), SaveFile::Problem::eOtherVersion);
    EXPECT_EQ(ReadAo(Without(ao, "version")), SaveFile::Problem::eOtherVersion);
    // The demos' saves in converted data have none
    EXPECT_EQ(ReadAe(Without(ae, "version"), SaveFile::Unversioned::eAllow), SaveFile::Problem::eNone);
    EXPECT_EQ(ReadAo(Without(ao, "version"), SaveFile::Unversioned::eAllow), SaveFile::Problem::eNone);
}

TEST(SaveFile, ASaveOfTheOtherGameIsRefused)
{
    EXPECT_EQ(ReadAe(AoSave().dump()), SaveFile::Problem::eOtherGame);
    EXPECT_EQ(ReadAo(AeSave().dump()), SaveFile::Problem::eOtherGame);
}

TEST(SaveFile, EveryFieldIsRequired)
{
    const nlohmann::json ae = AeSave();
    for (const char* key : {"world_info", "restart_path_world_info", "restart_path_abe_state", "switch_states", "object_states", "object_bly_data"})
    {
        EXPECT_EQ(ReadAe(Without(ae, key)), SaveFile::Problem::eDamaged) << key;
    }
    const nlohmann::json ao = AoSave();
    for (const auto& item : ao.items())
    {
        // (without its format it is one from nowhere, and Abe carries nothing; one from before the lifts' numbers were kept has none)
        if (item.key() != "format" && item.key() != "version" && item.key() != "lift_numbers")
        {
            EXPECT_EQ(ReadAo(Without(ao, item.key().c_str())), SaveFile::Problem::eDamaged) << item.key();
        }
    }
}

TEST(SaveFile, ListsOfTheWrongLengthAreDamage)
{
    const nlohmann::json ae = AeSave();
    EXPECT_EQ(ReadAe(With(ae, "/switch_states/data", nlohmann::json::array({1, 2, 3}))), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAe(With(ae, "/object_bly_data", nlohmann::json::array({1, 2}))), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAe(With(ae, "/object_bly_data", nlohmann::json::array({9, 3, 5}))), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAe(With(ae, "/object_bly_data", nlohmann::json::array())), SaveFile::Problem::eDamaged);

    const nlohmann::json ao = AoSave();
    nlohmann::json buffer = ao.at("save_buffer");
    buffer.push_back(0);
    EXPECT_EQ(ReadAo(With(ao, "/save_buffer", buffer)), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAo(With(ao, "/save_buffer", nlohmann::json::array({1, 2, 3}))), SaveFile::Problem::eDamaged);
}

TEST(SaveFile, AnObjectThatIsNoneIsDamage)
{
    const nlohmann::json ae = AeSave();
    EXPECT_EQ(ReadAe(With(ae, "/object_states", nlohmann::json::array({nlohmann::json{{"type", "a_unicorn"}}}))), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAe(With(ae, "/object_states", nlohmann::json::array({nlohmann::json{{"type", "slig"}}}))), SaveFile::Problem::eDamaged);
    EXPECT_EQ(ReadAe(With(ae, "/object_states", nlohmann::json::array({nlohmann::json{{"no_type", 1}}}))), SaveFile::Problem::eDamaged);
    // More parts than a Gibs has room for: they were read past the end
    const nlohmann::json gibs = {{"type", "gibs"}, {"parts_used_count", 500}};
    EXPECT_EQ(ReadAe(With(ae, "/object_states", nlohmann::json::array({gibs}))), SaveFile::Problem::eDamaged);
}

// The lists had room for 128 files, taken in the order the disk gave them, and 19 or 20 letters of a name, which was then the file that was opened
TEST(SaveFile, TheMenusListEverySaveByItsWholeName)
{
    ScratchDir dir;
    const ScopedCurrentDir current(dir.Path());
    const std::string longName = "Scrabanian Temple 10, from a friend";
    for (s32 i = 0; i < 200; i++)
    {
        const std::string name = std::to_string(i) + ".json";
        std::ofstream(name) << "{}";
        std::filesystem::last_write_time(name, std::filesystem::file_time_type::clock::now() - std::chrono::hours(300 - i));
    }
    std::ofstream(longName + ".json") << "{}";
    std::ofstream("Scrabanian Temple 1.json") << "{}";
    std::filesystem::last_write_time("Scrabanian Temple 1.json", std::filesystem::file_time_type::clock::now() - std::chrono::hours(1));
    std::ofstream("no save.txt") << "{}";

    FileSystem fs;
    QuikSave::FindSaves(fs);
    ASSERT_EQ(QuikSave::gTotalSaveFilesCount, 202);
    // The newest first
    EXPECT_EQ(QuikSave::gSaveFileRecords[0].mFileName, longName);
    EXPECT_EQ(QuikSave::gSaveFileRecords[1].mFileName, "Scrabanian Temple 1");
    EXPECT_EQ(QuikSave::gSaveFileRecords[2].mFileName, "199");
    EXPECT_EQ(QuikSave::gSaveFileRecords[201].mFileName, "0");

    // By name
    const std::vector<std::string> ao = AO::Menu::FindSaves(fs);
    ASSERT_EQ(ao.size(), 202u);
    EXPECT_EQ(ao[0], "0");
    EXPECT_EQ(ao[200], "Scrabanian Temple 1");
    EXPECT_EQ(ao[201], longName);
}
