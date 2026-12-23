#include "../../Bot/Facts/MudokonListens.hpp"
#include <fstream>
#include <gtest/gtest.h>
#include <sstream>
#include <string>
#include <vector>

// The game itself, frame by frame (record_frames on Rupture Farms path 16, camera 1): Abe says hello, then follow me, beside a Mudokon that stands
// a cell away. Every row: frame, type, id, x, y, vx, vy, scale, left, motion, animation frame ...
namespace Bot {

struct TalkRow
{
    s32 mFrame = 0;
    bool mIsAbe = false;
    s32 mMotion = 0;
};

static std::vector<TalkRow> ReadTalk()
{
    const std::string here(__FILE__);
    std::ifstream file(here.substr(0, here.rfind('/')) + "/data/talk440.tsv");
    std::vector<TalkRow> rows;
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
        if (cells.size() >= 12)
        {
            rows.push_back({std::stoi(cells[0]), cells[1] == "eAbe", std::stoi(cells[9])});
        }
    }
    return rows;
}

static constexpr s32 kAbeSpeaks = 58;
static constexpr s32 kAbeSaysHello = 9;
static constexpr s32 kMudokonAnswers = 26;

// The first frame at or after `from` where this one is in `motion`, and how many frames in a row it stays there
static s32 FirstFrameOf(const std::vector<TalkRow>& rows, bool abe, s32 motion, s32 from, s32& framesInARow)
{
    framesInARow = 0;
    s32 first = -1;
    for (const TalkRow& row : rows)
    {
        if (row.mIsAbe != abe || row.mFrame < from)
        {
            continue;
        }
        if (row.mMotion == motion)
        {
            first = first < 0 ? row.mFrame : first;
            framesInARow++;
        }
        else if (first >= 0)
        {
            break;
        }
    }
    return first;
}

TEST(MudokonListensRecorded, ItAnswersHelloTwentyFramesAfterAbeBeginsToSpeak)
{
    const std::vector<TalkRow> rows = ReadTalk();
    ASSERT_FALSE(rows.empty());
    s32 abeSpeaks = 0;
    s32 mudokonAnswers = 0;
    const s32 speakStart = FirstFrameOf(rows, true, kAbeSpeaks, 0, abeSpeaks);
    const s32 answerStart = FirstFrameOf(rows, false, kMudokonAnswers, 0, mudokonAnswers);
    ASSERT_GE(speakStart, 0);
    ASSERT_GE(answerStart, 0);
    // The facts count from the frame it hears the word (one after Abe's first speaking frame)
    EXPECT_EQ(answerStart - speakStart, MudokonListens::LeastFramesBeforeItAnswers(MudokonWord::eHello) - 1);
    EXPECT_EQ(abeSpeaks, 4);
    EXPECT_EQ(mudokonAnswers, 6);
    s32 helloFrames = 0;
    EXPECT_EQ(FirstFrameOf(rows, true, kAbeSaysHello, 0, helloFrames), speakStart + abeSpeaks);
    EXPECT_EQ(helloFrames, 13);
}

} // namespace Bot
