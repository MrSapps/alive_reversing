#include "BotTestsShared.hpp"
#include <fstream>
#include <sstream>
#include <string>
#include "../Bot/Facts/AbeMoves.hpp"
#include "../../AliveLibAO/Abe.hpp"


using ::Bot::AbeMoves;

// ---------------------------------------------------------------------------------------------------------------------------------
// Abe's own moves (Bot/Facts/AbeMoves): the numbers are the game's (AliveLibAO/Abe.hpp), so these compare the bot's with the game's, and with
// the sums the game's code makes (Abe.cpp: Motion_29_HopBegin, Motion_32_RunJumpBegin, BaseAliveGameObject::InAirCollision).

TEST(BotAbeMoves, TheGridAndTheSpeedsAreTheGamesAtBothScales)
{
    EXPECT_EQ(AbeMoves::Grid(false), 25.0);
    EXPECT_EQ(AbeMoves::Grid(true), 13.0);
    // (grid / 9 for a walk, / 4 for a run and a roll, / 10 for a sneak, in 16.16 fixed point)
    EXPECT_NEAR(AbeMoves::Walk(false), 25.0 / 9, 1e-4);
    EXPECT_NEAR(AbeMoves::Walk(true), 13.0 / 9, 1e-4);
    EXPECT_EQ(AbeMoves::Run(false), 6.25);
    EXPECT_EQ(AbeMoves::Run(true), 3.25);
    EXPECT_EQ(AbeMoves::Roll(false), AbeMoves::Run(false));
    EXPECT_EQ(AbeMoves::Sneak(false), 2.5);
    EXPECT_NEAR(AbeMoves::Sneak(true), 1.3, 1e-4);
}

TEST(BotAbeMoves, AHopGoesOffAt13_57AlongAnd2_7UpAndFallsFasterEachFrame)
{
    const std::vector<AbeMoves::Point> arc = AbeMoves::HopArc(false, 12);
    ASSERT_EQ(arc.size(), 12u);
    EXPECT_NEAR(arc[0].mX, 13.57, 1e-3);
    EXPECT_NEAR(arc[0].mY, -2.7, 1e-3);
    // (the fall 1.8 a frame faster each frame: up 2.7, 0.9, then down 0.9, 2.7 ...)
    double velY = -2.7;
    double y = -2.7;
    for (std::size_t k = 1; k < arc.size(); k++)
    {
        velY = std::min(velY + 1.8, 20.0);
        y += velY;
        EXPECT_NEAR(arc[k].mY, y, 0.01) << k;
        EXPECT_NEAR(arc[k].mX, 13.57 * (k + 1), 0.01) << k;
    }
    // (at half scale everything is halved)
    const std::vector<AbeMoves::Point> half = AbeMoves::HopArc(true, 12);
    EXPECT_NEAR(half[5].mX, arc[5].mX / 2, 0.01);
    EXPECT_NEAR(half[5].mY, arc[5].mY / 2, 0.01);
}

TEST(BotAbeMoves, ARunningJumpGoesUp9_6AtOnceAndAlongAt7_6FromTheNextFrame)
{
    const std::vector<AbeMoves::Point> arc = AbeMoves::RunJumpArc(false, 20);
    EXPECT_NEAR(arc[0].mX, 0.0, 1e-9);
    EXPECT_NEAR(arc[0].mY, -9.6, 1e-3);
    EXPECT_NEAR(arc[1].mX, 7.6, 1e-3);
    EXPECT_NEAR(arc[1].mY, -9.6 + (-9.6 + 1.8), 0.01);
    // (back at the height it went off at on the 11th frame: 16 frames in the air to a ledge as high as that is the bot's note, "some 16 frames")
    s32 back = -1;
    for (std::size_t k = 1; k < arc.size() && back < 0; k++)
    {
        back = arc[k].mY >= 0 ? static_cast<s32>(k) : -1;
    }
    EXPECT_EQ(back, 11);
}

TEST(BotAbeMoves, AFallIsOneAndAHalfPixelsFasterEachFrameUpTo20)
{
    const std::vector<AbeMoves::Point> arc = AbeMoves::FallArc(false, 40);
    EXPECT_NEAR(arc[1].mY, 1.8, 1e-3);
    EXPECT_NEAR(arc[2].mY, 1.8 + 3.6, 1e-3);
    // (the cap: 20 a frame at full scale, 10 at half, from the 12th frame on)
    EXPECT_NEAR(arc[30].mY - arc[29].mY, 20.0, 1e-3);
    const std::vector<AbeMoves::Point> half = AbeMoves::FallArc(true, 40);
    EXPECT_NEAR(half[30].mY - half[29].mY, 10.0, 1e-3);
    EXPECT_EQ(AbeMoves::FallMax(false), 20.0);
    EXPECT_NEAR(AbeMoves::Gravity(false), 1.8, 1e-3);
    // (the frames to come down 100 pixels, 300: 11 and 21)
    EXPECT_EQ(AbeMoves::FallFrames(false, 100, 200), 11);
    EXPECT_EQ(AbeMoves::FallFrames(false, 300, 200), 21);
}

TEST(BotAbeMoves, TheHopsStepAndTheHoistsRiseAreTheGamesAtBothScales)
{
    EXPECT_EQ(AbeMoves::HopStepOnFrame9(false), 17.0);
    EXPECT_EQ(AbeMoves::HopStepOnFrame9(true), 8.5);
    EXPECT_EQ(AbeMoves::HoistBeginRise(false), -8.0);
    EXPECT_EQ(AbeMoves::HoistBeginRise(true), -4.0);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// The data test: Abe's moves played once in the real game (AO, rupture_farms path 15 camera 1, full scale), frame by frame, and AbeMoves' numbers against them.
// The recordings are tests/abe_moves/*.tsv, made by `record_frames` (columns as helper_rules.md has them) from the scripts beside them (m1, m2, m3):
//   relive -AO -automation=m1.txt   (and m2.txt, m3.txt; m3 makes two files)
// A change of the game's numbers that AbeMoves does not follow, or the other way, fails here.

struct RecFrame
{
    s32 mFrame = 0;
    double mX = 0;
    double mY = 0;
    double mVx = 0;
    double mVy = 0;
    s32 mMotion = 0;
    s32 mAnim = 0;
};

static std::vector<RecFrame> LoadRec(const char* name)
{
    const std::string path = std::string(RELIVE_ABE_MOVES_DIR) + name;
    std::ifstream in(path);
    std::vector<RecFrame> frames;
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line))
    {
        std::vector<std::string> col;
        std::stringstream ss(line);
        std::string cell;
        while (std::getline(ss, cell, '\t'))
        {
            col.push_back(cell);
        }
        if (col.size() >= 11 && col[1] == "eAbe")
        {
            RecFrame f;
            f.mFrame = std::stoi(col[0]);
            f.mX = std::stod(col[3]);
            f.mY = std::stod(col[4]);
            f.mVx = std::stod(col[5]);
            f.mVy = std::stod(col[6]);
            f.mMotion = std::stoi(col[9]);
            f.mAnim = std::stoi(col[10]);
            frames.push_back(f);
        }
    }
    return frames;
}

// The first and one past the last index of every run of that motion
static std::vector<std::pair<std::size_t, std::size_t>> RunsOf(const std::vector<RecFrame>& frames, s32 motion)
{
    std::vector<std::pair<std::size_t, std::size_t>> runs;
    for (std::size_t i = 0; i < frames.size(); i++)
    {
        if (frames[i].mMotion == motion && (i == 0 || frames[i - 1].mMotion != motion))
        {
            std::size_t j = i;
            while (j < frames.size() && frames[j].mMotion == motion)
            {
                j++;
            }
            runs.push_back({i, j});
        }
    }
    return runs;
}

// A loop of the move goes `speed` a frame: its speed is the fact's, and the next frame is that far on (but for a camera's jump over a gap)
static void ExpectGoesAt(const std::vector<RecFrame>& frames, s32 motion, double speed, std::size_t& checked)
{
    for (const auto& run : RunsOf(frames, motion))
    {
        for (std::size_t i = run.first; i < run.second; i++)
        {
            EXPECT_NEAR(std::abs(frames[i].mVx), speed, 1e-3) << "motion " << motion << " frame " << frames[i].mFrame;
            if (i + 1 < frames.size() && frames[i + 1].mFrame == frames[i].mFrame + 1 && std::abs(frames[i + 1].mX - frames[i].mX) < 100)
            {
                EXPECT_NEAR(frames[i + 1].mX - frames[i].mX, frames[i].mVx, 2e-3) << "motion " << motion << " frame " << frames[i].mFrame;
            }
            checked++;
        }
    }
}

TEST(BotAbeMovesData, AWalkARunARollAndASneakGoTheFactsPixelsAFrame)
{
    std::size_t walk = 0;
    std::size_t run = 0;
    std::size_t sneak = 0;
    std::size_t roll = 0;
    for (const char* name : {"m1.tsv", "m2.tsv", "m3.tsv"})
    {
        const std::vector<RecFrame> frames = LoadRec(name);
        ASSERT_FALSE(frames.empty()) << name;
        ExpectGoesAt(frames, 1, AbeMoves::Walk(false), walk);
        ExpectGoesAt(frames, 6, AbeMoves::Walk(false), walk);
        ExpectGoesAt(frames, 35, AbeMoves::Run(false), run);
        ExpectGoesAt(frames, 63, AbeMoves::Run(false), run);
        ExpectGoesAt(frames, 41, AbeMoves::Run(false), run);
        ExpectGoesAt(frames, 42, AbeMoves::Sneak(false), sneak);
        ExpectGoesAt(frames, 47, AbeMoves::Sneak(false), sneak);
        ExpectGoesAt(frames, 25, AbeMoves::Roll(false), roll);
    }
    // (each was recorded: a recording that has none of a move checks nothing)
    EXPECT_GT(walk, 20u);
    EXPECT_GT(run, 40u);
    EXPECT_GT(sneak, 15u);
    EXPECT_GT(roll, 8u);
}

TEST(BotAbeMovesData, ARunSlideStopSlowsByTheFactsEachFrame)
{
    const std::vector<RecFrame> frames = LoadRec("m2.tsv");
    const auto runs = RunsOf(frames, 27);
    ASSERT_FALSE(runs.empty());
    std::size_t steps = 0;
    for (const auto& run : runs)
    {
        for (std::size_t i = run.first; i + 1 < run.second && frames[i + 1].mVx > 0; i++)
        {
            EXPECT_NEAR(frames[i].mVx - frames[i + 1].mVx, AO::kAbeRunSlideSlowBy, 1e-3) << frames[i].mFrame;
            steps++;
        }
    }
    EXPECT_GT(steps, 10u);
}

TEST(BotAbeMovesData, AHopGoesOffAsTheArcSaysAndStepsOn17AtItsFrame9)
{
    const std::vector<RecFrame> frames = LoadRec("m3.tsv");
    const auto begins = RunsOf(frames, 29);
    ASSERT_GE(begins.size(), 2u);
    const std::vector<AbeMoves::Point> arc = AbeMoves::HopArc(false, 4);
    for (const auto& begin : begins)
    {
        const RecFrame& last = frames[begin.second - 1];
        // (the step on at its frame 9: along 17 the next frame, the way the arc then starts from the last frame's place)
        EXPECT_NEAR(last.mVx, AbeMoves::HopStepOnFrame9(false), 1e-3);
        ASSERT_EQ(frames[begin.second].mMotion, 30);
        for (std::size_t k = 0; k < arc.size(); k++)
        {
            EXPECT_NEAR(frames[begin.second + k].mX - last.mX, arc[k].mX, 0.01) << k;
            EXPECT_NEAR(frames[begin.second + k].mY - last.mY, arc[k].mY, 0.01) << k;
        }
    }
}

TEST(BotAbeMovesData, ARunningJumpFliesAsTheArcSaysAndLandsOnTheFrameTheArcDoes)
{
    const std::vector<RecFrame> frames = LoadRec("m2.tsv");
    const auto runs = RunsOf(frames, 33);
    ASSERT_EQ(runs.size(), 1u);
    const std::size_t first = runs[0].first;
    const std::vector<AbeMoves::Point> arc = AbeMoves::RunJumpArc(false, static_cast<s32>(runs[0].second - first));
    for (std::size_t k = 0; k < arc.size(); k++)
    {
        EXPECT_NEAR(frames[first + k].mX - frames[first].mX, arc[k].mX, 0.01) << k;
        // (up is measured from the floor it went off: the frame before the first of the flight)
        EXPECT_NEAR(frames[first + k].mY - frames[first - 1].mY, arc[k].mY, 0.01) << k;
    }
    // (11 frames in the air from the first of the flight to the landing, as FallFrames of the arc counts)
    EXPECT_EQ(runs[0].second - first, 11u);
    EXPECT_NEAR(frames[first].mVy, AbeMoves::RunJumpVelY(false), 1e-3);
}

TEST(BotAbeMovesData, AFallGoesFasterByTheGravityEachFrameAndALongHoistStartsAtItsRise)
{
    const std::vector<RecFrame> frames = LoadRec("m3b.tsv");
    std::size_t steps = 0;
    for (const s32 motion : {91, 87, 17})
    {
        for (const auto& run : RunsOf(frames, motion))
        {
            for (std::size_t i = run.first; i + 1 < run.second; i++)
            {
                if (frames[i].mVy < AbeMoves::FallMax(false) - AbeMoves::Gravity(false))
                {
                    EXPECT_NEAR(frames[i + 1].mVy - frames[i].mVy, AbeMoves::Gravity(false), 2e-3) << motion << " " << frames[i].mFrame;
                    steps++;
                }
            }
        }
    }
    EXPECT_GT(steps, 8u);
    // (a long hoist goes up at -8 times 1.3 on its last frame, and the hoist idle that follows starts there)
    const auto hoists = RunsOf(frames, 17);
    ASSERT_FALSE(hoists.empty());
    EXPECT_NEAR(frames[hoists[0].first].mVy, AbeMoves::HoistLongRise(false), 1e-3);
}
