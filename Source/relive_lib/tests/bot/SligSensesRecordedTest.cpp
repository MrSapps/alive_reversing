#include "../../Bot/Facts/SligSenses.hpp"
#include <fstream>
#include <gtest/gtest.h>
#include <map>
#include <sstream>
#include <string>
#include <vector>

// The game itself, frame by frame (record_frames on Rupture Farms path 16, camera 3: a Slig that walks 3437..3662 and Abe stood at several places):
// whenever the Slig turns to spotting or shooting, it looks at Abe by the pure function the game's brain calls.
// Not measured at half scale, and not from another camera: only the five scenes above.
namespace Bot {

struct Row
{
    s32 mFrame = 0;
    std::string mType;
    float mX = 0;
    s32 mLeft = 0;
    s32 mMotion = 0;
    s32 mAnimFrame = 0;
    s32 mBrain = 0;
};

static std::vector<Row> Read(const std::string& name)
{
    std::ifstream file(std::string(__FILE__).substr(0, std::string(__FILE__).rfind('/')) + "/data/sight_" + name + ".tsv");
    std::vector<Row> rows;
    std::string line;
    std::getline(file, line);
    while (std::getline(file, line))
    {
        std::istringstream in(line);
        std::vector<std::string> cells;
        std::string cell;
        while (std::getline(in, cell, '\t'))
        {
            cells.push_back(cell);
        }
        if (cells.size() < 12)
        {
            continue;
        }
        Row row;
        row.mFrame = std::stoi(cells[0]);
        row.mType = cells[1];
        row.mX = std::stof(cells[3]);
        row.mLeft = std::stoi(cells[8]);
        row.mMotion = std::stoi(cells[9]);
        row.mAnimFrame = std::stoi(cells[10]);
        row.mBrain = std::stoi(cells[11]);
        rows.push_back(row);
    }
    return rows;
}

static constexpr s32 kBrainSpotted = 1;
static constexpr s32 kBrainIdle = 16;
static constexpr s32 kBrainTurning = 17;
static constexpr s32 kBrainWalking = 18;
static constexpr s32 kBrainShooting = 25;
static constexpr s32 kMotionStandingTurn = 5;

static void ExpectSpottingOnlyWhereItLooksAtAbe(const std::string& name, s32& spottings)
{
    const std::vector<Row> rows = Read(name);
    ASSERT_FALSE(rows.empty()) << name;
    std::map<s32, float> abeX;
    for (const Row& row : rows)
    {
        if (row.mType == "eAbe")
        {
            abeX[row.mFrame] = row.mX;
        }
    }
    s32 before = 0;
    for (const Row& row : rows)
    {
        if (row.mType != "eSlig")
        {
            continue;
        }
        const bool spots = (row.mBrain == kBrainSpotted || row.mBrain == kBrainShooting) && (before == kBrainIdle || before == kBrainTurning || before == kBrainWalking);
        if (spots && abeX.count(row.mFrame))
        {
            SligBody slig;
            slig.mX = static_cast<s32>(row.mX);
            slig.mFacingLeft = row.mLeft != 0;
            slig.mTurningAroundStanding = row.mMotion == kMotionStandingTurn;
            slig.mTurnFrame = row.mAnimFrame;
            EXPECT_TRUE(SligSenses::IsFacing(slig, static_cast<s32>(abeX[row.mFrame]))) << name << " frame " << row.mFrame;
            spottings++;
        }
        before = row.mBrain;
    }
}

TEST(SligSensesRecorded, TheRealSligOnlySpotsOrShootsAtAbeWhereItLooksAtHim)
{
    s32 spottings = 0;
    for (const char* name : {"a3400", "a3500", "a3700", "a3812", "above"})
    {
        ExpectSpottingOnlyWhereItLooksAtAbe(name, spottings);
    }
    // (a3812: spotted; a3400 and a3500: shooting once it had turned to him)
    EXPECT_GE(spottings, 3);
}

TEST(SligSensesRecorded, ItDoesNotSpotHimWhileItsBackIsTurned)
{
    // a3700: Abe stands at 3712 right of the Slig that has turned left at 3662 and walks away: nothing spotted until he died
    const std::vector<Row> rows = Read("a3700");
    for (const Row& row : rows)
    {
        if (row.mType == "eSlig" && row.mFrame > 82 && row.mFrame < 150)
        {
            EXPECT_NE(row.mBrain, kBrainSpotted) << row.mFrame;
            EXPECT_NE(row.mBrain, kBrainShooting) << row.mFrame;
        }
    }
}

} // namespace Bot
