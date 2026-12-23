#include <gtest/gtest.h>
#include "Automation.hpp"
#include "../AliveLibAO/QuikSave.hpp"
#include "../AliveLibAO/QuikSaveJson.hpp"
#include <nlohmann/json.hpp>

static bool Parse(const std::string& script, std::vector<Automation::Command>& commands, std::string& error)
{
    return Automation::Parse(script, commands, error);
}

static std::string ParseError(const std::string& script)
{
    std::vector<Automation::Command> commands;
    std::string error;
    EXPECT_FALSE(Parse(script, commands, error)) << script;
    return error;
}

TEST(Automation, ParsesEveryCommand)
{
    const std::string script =
        "# Look at a camera\n"
        "timeout 60\n"
        "start rupture_farms 15 1\n"
        "start rupture_farms 15 1 1378 83\n"
        "wait_until in_game\n"
        "wait_until camera rupture_farms 15 2   # after walking right\n"
        "\n"
        "wait_frames 30\n"
        "screenshot out/shot.png\n"
        "dump_state out/state.json\n"
        "dump_objects out/objects.json\n"
        "switch 100 1\n"
        "expect_objects eSlamDoor 0\n"
        "quit\n";

    std::vector<Automation::Command> commands;
    std::string error;
    ASSERT_TRUE(Parse(script, commands, error)) << error;
    ASSERT_EQ(commands.size(), 12u);

    EXPECT_EQ(commands[0].mName, "timeout");
    EXPECT_EQ(commands[0].mLine, 2);

    EXPECT_EQ(commands[1].mName, "start");
    EXPECT_EQ(commands[1].mArgs, (std::vector<std::string>{"rupture_farms", "15", "1"}));
    EXPECT_EQ(commands[2].mArgs.size(), 5u);

    EXPECT_EQ(commands[4].mName, "wait_until");
    EXPECT_EQ(commands[4].mArgs, (std::vector<std::string>{"camera", "rupture_farms", "15", "2"}));
    EXPECT_EQ(commands[4].mLine, 6);

    EXPECT_EQ(commands[6].mArgs, (std::vector<std::string>{"out/shot.png"}));
    EXPECT_EQ(commands[11].mName, "quit");
    EXPECT_TRUE(commands[11].mArgs.empty());
}

TEST(Automation, EmptyScriptHasNoCommands)
{
    std::vector<Automation::Command> commands;
    std::string error;
    EXPECT_TRUE(Parse("\n  # nothing\n", commands, error));
    EXPECT_TRUE(commands.empty());
}

TEST(Automation, ErrorsSayWhichLine)
{
    EXPECT_EQ(ParseError("quit\nfly_away\n"), "line 2: unknown command 'fly_away'");
}

TEST(Automation, RejectsBadArguments)
{
    EXPECT_NE(ParseError("start atlantis 1 1").find("unknown level 'atlantis'"), std::string::npos);
    EXPECT_NE(ParseError("start none 1 1").find("unknown level"), std::string::npos);
    EXPECT_NE(ParseError("start rupture_farms 15").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("start rupture_farms 15 1 100").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("start rupture_farms fifteen 1").find("'fifteen'"), std::string::npos);
    EXPECT_NE(ParseError("wait_frames 0").find("'0'"), std::string::npos);
    EXPECT_NE(ParseError("wait_frames 3x").find("'3x'"), std::string::npos);
    EXPECT_NE(ParseError("wait_until lunch").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("wait_until camera mines 1").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("screenshot").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("quit now").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("timeout -5").find("'-5'"), std::string::npos);
}

TEST(Automation, SoundCommands)
{
    std::vector<Automation::Command> commands;
    std::string error;
    ASSERT_TRUE(Parse("music tension\nmusic 13\nsfx 5\nsfx 5 90\nseq_play 12\nseq_play 12 80 0\nseq_stop 12\nmusic tension other 0 1\nmusic 0 none\nkill_other\nsfx 5 20 90\n", commands, error)) << error;
    EXPECT_EQ(commands.size(), 11u);
    EXPECT_NE(ParseError("music 4 nobody").find("line 1"), std::string::npos);
    EXPECT_NE(ParseError("music 4 abe 2").find("line 1"), std::string::npos);
    EXPECT_NE(ParseError("kill_other now").find("expected"), std::string::npos);

    EXPECT_NE(ParseError("music bogus").find("line 1"), std::string::npos);
    EXPECT_NE(ParseError("music").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("sfx 99999").find("line 1"), std::string::npos);
    EXPECT_NE(ParseError("sfx 5 200").find("line 1"), std::string::npos);
    EXPECT_NE(ParseError("seq_play").find("expected"), std::string::npos);
    EXPECT_NE(ParseError("seq_stop 1 2").find("expected"), std::string::npos);
}

TEST(Automation, ParsesStateHashAndQuicksaveCommands)
{
    std::vector<Automation::Command> commands;
    std::string error;
    ASSERT_TRUE(Parse("hash_log out/h.txt\nhash_log out/h.txt full\nquicksave\nquickload\n", commands, error)) << error;
    ASSERT_EQ(commands.size(), 4u);

    ASSERT_TRUE(Parse("hash_mark a\nexpect_hash a\nexpect_hash a ignore Spark Gibs\n", commands, error)) << error;
    ASSERT_EQ(commands.size(), 3u);
    EXPECT_FALSE(ParseError("hash_mark\n").empty());
    EXPECT_FALSE(ParseError("expect_hash\n").empty());
    EXPECT_FALSE(ParseError("expect_hash a ignore\n").empty());
    EXPECT_FALSE(ParseError("expect_hash a Spark\n").empty());

    EXPECT_FALSE(ParseError("hash_log\n").empty());
    EXPECT_FALSE(ParseError("hash_log a.txt everything\n").empty());
    EXPECT_FALSE(ParseError("quicksave now\n").empty());
    EXPECT_FALSE(ParseError("quickload now\n").empty());
}

// AO's quicksave as a file (save_world / load_world): through json and back it is the same bytes, so a restore from the file is the restore from memory
TEST(Automation, AoQuicksaveSurvivesItsJson)
{
    auto saved = std::make_unique<AO::Quicksave>();
    saved->mWorldInfo.mGnFrame = 12345;
    saved->mWorldInfo.mLevel = EReliveLevelIds::eRuptureFarms;
    saved->mWorldInfo.mPath = 13;
    saved->mWorldInfo.mCam = 2;
    saved->mWorldInfo.mControlledCharX = -77;
    saved->mWorldInfo.mRandomSeed = 201;
    saved->mWorldInfo.mGuidCounter = 99000;
    saved->mWorldInfo.mAbeInvincible = true;
    saved->mRestartPathWorldInfo.mRescuedMudokons = 5;
    saved->mSwitchStates.mData[3] = 1;
    saved->mSwitchStates.mData[255] = -2;
    saved->mRestartPathSwitchStates.mGlobal[7] = 4;
    for (u32 i = 0; i < 3000; i++)
    {
        saved->mObjectsStateData.WriteU8(static_cast<u8>(i * 7));
        saved->mRestartPathObjectData.mObjectBlyData.WriteU8(static_cast<u8>(i * 3));
    }
    saved->mObjectBlyData.WriteU32(0xDEADBEEF);
    saved->mRestartPathAbeState.mXPos = FP_FromInteger(1234);
    saved->mRestartPathAbeState.mCurrentPath = 9;

    nlohmann::json j;
    AO::to_json(j, *saved);
    auto loaded = std::make_unique<AO::Quicksave>();
    AO::from_json(nlohmann::json::parse(j.dump()), *loaded);

    EXPECT_EQ(loaded->mWorldInfo.mGnFrame, 12345);
    EXPECT_EQ(loaded->mWorldInfo.mLevel, EReliveLevelIds::eRuptureFarms);
    EXPECT_EQ(loaded->mWorldInfo.mPath, 13);
    EXPECT_EQ(loaded->mWorldInfo.mControlledCharX, -77);
    EXPECT_EQ(loaded->mWorldInfo.mRandomSeed, 201);
    EXPECT_EQ(loaded->mWorldInfo.mGuidCounter, 99000u);
    EXPECT_TRUE(loaded->mWorldInfo.mAbeInvincible);
    EXPECT_EQ(loaded->mRestartPathWorldInfo.mRescuedMudokons, 5);
    EXPECT_EQ(loaded->mSwitchStates.mData[3], 1);
    EXPECT_EQ(loaded->mSwitchStates.mData[255], -2);
    EXPECT_EQ(loaded->mRestartPathSwitchStates.mGlobal[7], 4);
    ASSERT_EQ(loaded->mObjectsStateData.Size(), saved->mObjectsStateData.Size());
    EXPECT_EQ(0, std::memcmp(loaded->mObjectsStateData.Data(), saved->mObjectsStateData.Data(), saved->mObjectsStateData.Size()));
    ASSERT_EQ(loaded->mObjectBlyData.Size(), 4u);
    EXPECT_EQ(0, std::memcmp(loaded->mObjectBlyData.Data(), saved->mObjectBlyData.Data(), 4));
    ASSERT_EQ(loaded->mRestartPathObjectData.mObjectBlyData.Size(), 3000u);
    EXPECT_EQ(0, std::memcmp(&loaded->mRestartPathAbeState, &saved->mRestartPathAbeState, sizeof(saved->mRestartPathAbeState)));
}
