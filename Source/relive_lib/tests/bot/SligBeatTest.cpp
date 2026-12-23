// Where a walking Slig will be: the questions of Bot/Facts/SligBeat asked at one frame of a real recording (a Slig of the game, frame by frame,
// made with record_frames) and answered against what the real Slig did in the frames after it.
#include "../../Bot/Facts/SligBeat.hpp"
#include "../../Grid.hpp"
#include "../../SligWalk.hpp"
#include <algorithm>
#include <gtest/gtest.h>
#include <cmath>
#include <map>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace Bot {

// What the recording says of the Slig after each game frame (the columns of the files, in this order)
struct SligRecorded final
{
    s32 mFrame = 0;
    f64 mX = 0;
    f64 mScale = 1;
    bool mLeft = false;
    s32 mMotion = 0;
    s32 mAnimFrame = 0;
    s32 mBrain = 0;
    s32 mTimerLeft = 0;
    s32 mZoneLeft = 0;
    s32 mZoneRight = 0;
    s32 mPauseLeftLeast = 0;
    s32 mPauseLeftMost = 0;
    s32 mPauseRightLeast = 0;
    s32 mPauseRightMost = 0;
};

// The game's own numbers for what it does (Slig::sSligMotionTable and the brains' table order, as the recorder prints them)
static const s32 kStandIdle = 0;
static const s32 kStandToWalk = 1;
static const s32 kWalking = 2;
static const s32 kTurnAroundStanding = 5;
static const s32 kWalkToStand = 19;
static const s32 kBrainIdle = 16;
static const s32 kBrainTurning = 17;
static const s32 kBrainWalking = 18;

// The lengths of the animations the Slig walks with, in frames: what its Animation says of them
static const s32 kStartFrames = 3;
static const s32 kWalkFrames = 18;
static const s32 kStopFrames = 3;
static const s32 kTurnFrames = 9;

static std::vector<SligRecorded> LoadRecording(const std::string& name)
{
    std::vector<SligRecorded> rows;
    std::ifstream in(std::string(RELIVE_SLIG_BEAT_DATA_DIR) + "/" + name);
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line))
    {
        std::istringstream cells(line);
        SligRecorded r;
        s32 left = 0;
        if (cells >> r.mFrame >> r.mX >> r.mScale >> left >> r.mMotion >> r.mAnimFrame >> r.mBrain >> r.mTimerLeft >> r.mZoneLeft >> r.mZoneRight >> r.mPauseLeftLeast >> r.mPauseLeftMost >> r.mPauseRightLeast >> r.mPauseRightMost)
        {
            r.mLeft = left != 0;
            rows.push_back(r);
        }
    }
    return rows;
}

static bool OnTheBeat(const SligRecorded& r)
{
    const bool motion = r.mMotion == kStandIdle || r.mMotion == kStandToWalk || r.mMotion == kWalking || r.mMotion == kWalkToStand || r.mMotion == kTurnAroundStanding;
    const bool brain = r.mBrain == kBrainIdle || r.mBrain == kBrainTurning || r.mBrain == kBrainWalking;
    return motion && brain;
}

static f64 Double(FP value)
{
    return static_cast<f64>(value.fpValue) / 65536.0;
}

// The step the recording itself shows a walking Slig takes: the one that most frames of the walk move it by
static f64 RecordedStep(const std::vector<SligRecorded>& rows)
{
    std::map<s32, s32> counts;
    for (size_t i = 1; i < rows.size(); i++)
    {
        if (rows[i].mMotion == kWalking && rows[i - 1].mMotion == kWalking && rows[i].mFrame == rows[i - 1].mFrame + 1)
        {
            counts[static_cast<s32>(std::lround(std::fabs(rows[i].mX - rows[i - 1].mX) * 1000))]++;
        }
    }
    s32 best = 0;
    s32 most = 0;
    for (const auto& count : counts)
    {
        if (count.second > most)
        {
            most = count.second;
            best = count.first;
        }
    }
    return best / 1000.0;
}

// One frame to the next, the Slig moved by nothing or by a step: not where the floor under it moved it by something else
static bool MovedByItsOwnStep(const SligRecorded& before, const SligRecorded& after, f64 step)
{
    const f64 moved = std::fabs(after.mX - before.mX);
    return moved < 0.001 || std::fabs(moved - step) < 0.002;
}

static SligBeatPlace PlaceOf(const SligRecorded& r)
{
    SligBeatPlace place;
    place.mZoneLeft = r.mZoneLeft;
    place.mZoneRight = r.mZoneRight;
    place.mGridCell = ScaleToGridSize(FP_FromDouble(r.mScale));
    place.mPauseLeftLeast = r.mPauseLeftLeast;
    place.mPauseLeftMost = r.mPauseLeftMost;
    place.mPauseRightLeast = r.mPauseRightLeast;
    place.mPauseRightMost = r.mPauseRightMost;
    place.mStartFrames = kStartFrames;
    place.mWalkFrames = kWalkFrames;
    place.mStopFrames = kStopFrames;
    place.mTurnFrames = kTurnFrames;
    return place;
}

static SligNow NowOf(const SligRecorded& r)
{
    SligNow now;
    now.mX = FP_FromDouble(r.mX + 0.00005);
    now.mFacingLeft = r.mLeft;
    now.mFrame = r.mAnimFrame;
    switch (r.mMotion)
    {
        case kStandToWalk:
            now.mStage = SligStage::StartingToWalk;
            break;
        case kWalking:
            now.mStage = SligStage::Walking;
            break;
        case kWalkToStand:
            now.mStage = SligStage::StoppingToStand;
            break;
        case kTurnAroundStanding:
            now.mStage = SligStage::TurningAround;
            break;
        default:
            now.mStage = SligStage::Standing;
            now.mFrame = 0;
            break;
    }
    now.mIntent = r.mBrain == kBrainIdle ? SligIntent::Pause : (r.mBrain == kBrainTurning ? SligIntent::TurnAround : SligIntent::WalkOn);
    now.mPauseLeft = r.mTimerLeft;
    return now;
}

// What the answers may differ from the recording by (it prints four decimals). Where the floor under the Slig is made of lines that do not join on a
// whole pixel, or slope, the game moves it by something else than its step: the runs are cut there, see MovedByItsOwnStep.
static const f64 kPixel = 0.005;

// The recording files: each is a run of one Slig (and the rows between are cut where Abe made it do something else)
static const char* const kFiles[] = {"rf_16_3.tsv", "rf_18_3.tsv", "sy_1_3.tsv", "sy_1_6_a.tsv", "sy_1_6_b.tsv", "sy_2_3.tsv"};

struct SligCompared final
{
    s32 mAsked = 0;
    s32 mSure = 0;
    s32 mWrongSure = 0;
    s32 mOutside = 0;
    s32 mSureTooShort = 0;
    f64 mWorst = 0;
};

// Asks at every row of every run on the beat, for the frames after it, and compares with the real Slig
static SligCompared CompareFile(const std::string& name, s32 draws)
{
    SligCompared compared;
    const std::vector<SligRecorded> rows = LoadRecording(name);
    const f64 step = RecordedStep(rows);
    size_t from = 0;
    while (from < rows.size())
    {
        // a run: rows on the beat, one frame after the other, the same Slig, the same zone
        size_t to = from;
        while (to < rows.size() && OnTheBeat(rows[to]) && rows[to].mFrame == rows[from].mFrame + static_cast<s32>(to - from) && rows[to].mZoneLeft == rows[from].mZoneLeft && rows[to].mZoneRight == rows[from].mZoneRight && (to == from || MovedByItsOwnStep(rows[to - 1], rows[to], step)))
        {
            to++;
        }
        if (to == from)
        {
            from++;
            continue;
        }
        const s32 length = static_cast<s32>(to - from);
        for (s32 start = 0; start + 1 < length; start++)
        {
            const SligRecorded& at = rows[from + static_cast<size_t>(start)];
            const s32 frames = std::min<s32>(length - 1 - start, 150);
            const std::vector<SligWhere> answer = SligAhead::Where(NowOf(at), PlaceOf(at), frames, draws);
            // the first frame after which the real Slig goes to pause: before it the future is settled
            s32 settled = frames;
            for (s32 n = 1; n <= frames; n++)
            {
                const SligRecorded& was = rows[from + static_cast<size_t>(start + n)];
                const SligRecorded& before = rows[from + static_cast<size_t>(start + n - 1)];
                if (was.mBrain == kBrainIdle && before.mBrain != kBrainIdle)
                {
                    settled = n;
                    break;
                }
            }
            for (s32 n = 0; n <= frames; n++)
            {
                const SligRecorded& real = rows[from + static_cast<size_t>(start + n)];
                const SligWhere& said = answer[static_cast<size_t>(n)];
                compared.mAsked++;
                const bool inside = Double(said.mLeast) - kPixel <= real.mX && real.mX <= Double(said.mMost) + kPixel;
                const bool sideRight = said.mFacing == SligSide::NotSure || (said.mFacing == SligSide::Left) == real.mLeft;
                if (!inside || !sideRight)
                {
                    compared.mOutside++;
                }
                if (said.mSure)
                {
                    compared.mSure++;
                    compared.mWorst = std::max(compared.mWorst, std::fabs(Double(said.mLeast) - real.mX));
                    if (std::fabs(Double(said.mLeast) - real.mX) > kPixel || !inside || !sideRight)
                    {
                        compared.mWrongSure++;
                    }
                }
                else if (n <= settled)
                {
                    compared.mSureTooShort++;
                }
            }
        }
        from = to;
    }
    return compared;
}

TEST(SligBeat, TheAnimationsLastAsLongAsTheRecordingSaysTheyDo)
{
    for (const char* name : kFiles)
    {
        const std::vector<SligRecorded> rows = LoadRecording(name);
        ASSERT_GT(rows.size(), 100u) << name;
        s32 started = 0;
        s32 stopped = 0;
        s32 turned = 0;
        for (size_t i = 1; i + 1 < rows.size(); i++)
        {
            // a whole run of one motion, from its first frame to its last, the Slig following the beat
            for (const s32 motion : {kStandToWalk, kWalkToStand, kTurnAroundStanding})
            {
                if (rows[i].mMotion == motion && rows[i - 1].mMotion != motion && OnTheBeat(rows[i - 1]))
                {
                    size_t end = i;
                    while (end < rows.size() && rows[end].mMotion == motion && rows[end].mAnimFrame == static_cast<s32>(end - i))
                    {
                        end++;
                    }
                    if (end < rows.size() && OnTheBeat(rows[end]) && rows[end].mFrame == rows[i].mFrame + static_cast<s32>(end - i))
                    {
                        const s32 frames = static_cast<s32>(end - i);
                        if (motion == kStandToWalk)
                        {
                            EXPECT_EQ(frames, kStartFrames);
                            started++;
                        }
                        else if (motion == kWalkToStand)
                        {
                            EXPECT_EQ(frames, kStopFrames);
                            stopped++;
                        }
                        else
                        {
                            EXPECT_EQ(frames, kTurnFrames);
                            turned++;
                        }
                    }
                }
            }
        }
        // the walk cycle: its frames count up to the last and begin again, where it did not stop
        s32 lastWalkFrame = 0;
        for (const SligRecorded& r : rows)
        {
            if (r.mMotion == kWalking)
            {
                lastWalkFrame = std::max(lastWalkFrame, r.mAnimFrame);
            }
        }
        EXPECT_EQ(lastWalkFrame + 1, kWalkFrames) << name;
        EXPECT_EQ(SligWalk::kWalkFrameItMayStopAt, 11);
        EXPECT_GT(started, 0) << name;
        EXPECT_GT(stopped, 0) << name;
        EXPECT_GT(turned, 0) << name;
    }
}

// The runs on the beat of a file, as (first row, one past the last row)
static std::vector<std::pair<size_t, size_t>> RunsOf(const std::vector<SligRecorded>& rows)
{
    std::vector<std::pair<size_t, size_t>> runs;
    const f64 step = RecordedStep(rows);
    size_t from = 0;
    while (from < rows.size())
    {
        size_t to = from;
        while (to < rows.size() && OnTheBeat(rows[to]) && rows[to].mFrame == rows[from].mFrame + static_cast<s32>(to - from) && rows[to].mZoneLeft == rows[from].mZoneLeft && rows[to].mZoneRight == rows[from].mZoneRight && (to == from || MovedByItsOwnStep(rows[to - 1], rows[to], step)))
        {
            to++;
        }
        if (to == from)
        {
            from++;
            continue;
        }
        runs.push_back({from, to});
        from = to;
    }
    return runs;
}

TEST(SligBeat, ItSaysWhenItTurnsAndWhenTheTurnIsOver)
{
    s32 compared = 0;
    s32 sure = 0;
    for (const char* name : kFiles)
    {
        const std::vector<SligRecorded> rows = LoadRecording(name);
        for (const auto& run : RunsOf(rows))
        {
            for (size_t start = run.first; start + 1 < run.second; start++)
            {
                const s32 frames = static_cast<s32>(run.second - 1 - start);
                s32 begins = -1;
                s32 ends = -1;
                for (s32 n = 0; n <= frames; n++)
                {
                    const SligRecorded& at = rows[start + static_cast<size_t>(n)];
                    const SligRecorded& before = rows[start + static_cast<size_t>(n > 0 ? n - 1 : 0)];
                    if (begins < 0 && at.mMotion == kTurnAroundStanding && (n == 0 || before.mMotion != kTurnAroundStanding))
                    {
                        begins = n;
                    }
                    if (begins >= 0 && ends < 0 && at.mMotion != kTurnAroundStanding)
                    {
                        ends = n;
                        break;
                    }
                }
                const SligWhen begin = SligAhead::TurnBegins(NowOf(rows[start]), PlaceOf(rows[start]), frames);
                const SligWhen end = SligAhead::TurnEnds(NowOf(rows[start]), PlaceOf(rows[start]), frames);
                if (begins >= 0)
                {
                    // a turn is there: it is not said to come later or sooner than it does, and where it is sure it is exact
                    EXPECT_TRUE(begin.mMaybe) << name << " row " << start;
                    EXPECT_LE(begin.mLeast, begins) << name << " row " << start;
                    EXPECT_GE(begin.mMost, begins) << name << " row " << start;
                    compared++;
                    if (begin.mSure)
                    {
                        sure++;
                        EXPECT_EQ(begin.mLeast, begins) << name << " row " << start;
                    }
                }
                if (begins < 0)
                {
                    // none there: it is not said to come in every way
                    EXPECT_FALSE(begin.mAlways) << name << " row " << start;
                }
                if (ends < 0)
                {
                    EXPECT_FALSE(end.mAlways) << name << " row " << start;
                }
                if (ends >= 0)
                {
                    EXPECT_TRUE(end.mMaybe) << name << " row " << start;
                    EXPECT_LE(end.mLeast, ends) << name << " row " << start;
                    EXPECT_GE(end.mMost, ends) << name << " row " << start;
                    if (end.mSure)
                    {
                        EXPECT_EQ(end.mLeast, ends) << name << " row " << start;
                    }
                }
            }
        }
    }
    EXPECT_GT(compared, 300);
    EXPECT_GT(sure, 100);
}

TEST(SligBeat, ItIsExactWhereItSaysItIsSureAndInsideTheRangeElsewhere)
{
    for (const char* name : kFiles)
    {
        const SligCompared compared = CompareFile(name, 1);
        EXPECT_GT(compared.mAsked, 1000) << name;
        EXPECT_GT(compared.mSure, 500) << name;
        EXPECT_EQ(compared.mWrongSure, 0) << name;
        EXPECT_EQ(compared.mOutside, 0) << name;
        // up to its next pause it is not allowed to be unsure
        EXPECT_EQ(compared.mSureTooShort, 0) << name;
    }
}

// A beat with a zone from 0 to 1000, on a whole scale; the pause as given
static SligBeatPlace PlainPlace(s32 least, s32 most)
{
    SligBeatPlace place;
    place.mZoneLeft = 0;
    place.mZoneRight = 1000;
    place.mGridCell = FP_FromInteger(25);
    place.mPauseLeftLeast = least;
    place.mPauseLeftMost = most;
    place.mPauseRightLeast = least;
    place.mPauseRightMost = most;
    place.mStartFrames = kStartFrames;
    place.mWalkFrames = kWalkFrames;
    place.mStopFrames = kStopFrames;
    place.mTurnFrames = kTurnFrames;
    return place;
}

static SligNow WalkingRightAt(s32 x)
{
    SligNow now;
    now.mX = FP_FromInteger(x);
    now.mStage = SligStage::Walking;
    now.mIntent = SligIntent::WalkOn;
    return now;
}

TEST(SligBeat, ItWalksANinthOfACellAFrameAndStopsTwoCellsShortOfTheEnd)
{
    EXPECT_EQ(SligWalk::StepPerFrame(FP_FromInteger(25)).fpValue, FP_FromInteger(25).fpValue / 9);
    EXPECT_EQ(SligWalk::StepPerFrame(FP_FromInteger(13)).fpValue, FP_FromInteger(13).fpValue / 9);
    // two cells (50) short of the right end 1000: 950 is the place
    EXPECT_FALSE(SligWalk::IsAtTheEndOfItsBeat(FP_FromDouble(949.99), FP_FromInteger(25), false, 0, 1000));
    EXPECT_TRUE(SligWalk::IsAtTheEndOfItsBeat(FP_FromInteger(950), FP_FromInteger(25), false, 0, 1000));
    EXPECT_FALSE(SligWalk::IsAtTheEndOfItsBeat(FP_FromDouble(50.01), FP_FromInteger(25), true, 0, 1000));
    EXPECT_TRUE(SligWalk::IsAtTheEndOfItsBeat(FP_FromInteger(50), FP_FromInteger(25), true, 0, 1000));
    // a half scale Slig has the cell of 13
    EXPECT_TRUE(SligWalk::IsAtTheEndOfItsBeat(FP_FromInteger(975), FP_FromInteger(13), false, 0, 1000));
    EXPECT_FALSE(SligWalk::IsAtTheEndOfItsBeat(FP_FromInteger(973), FP_FromInteger(13), false, 0, 1000));
}

TEST(SligBeat, AFixedPauseLeavesNothingToChance)
{
    // from the middle of the zone it walks right, stops, pauses 40, turns and walks back: for 600 frames it is sure every frame
    const std::vector<SligWhere> answer = SligAhead::Where(WalkingRightAt(500), PlainPlace(40, 40), 600);
    for (const SligWhere& where : answer)
    {
        EXPECT_TRUE(where.mSure);
    }
    // it has gone right, and been round, and is on its way back
    EXPECT_EQ(answer[600].mFacing, SligSide::Left);
    EXPECT_LT(answer[600].mLeast.fpValue, FP_FromInteger(950).fpValue);
    const SligWhen begins = SligAhead::TurnBegins(WalkingRightAt(500), PlainPlace(40, 40), 600);
    EXPECT_TRUE(begins.mSure);
}

TEST(SligBeat, ARangeOfPauseIsNotSureOnceTheTurnCanComeButItsEndsAreTheLeastAndTheMost)
{
    // at the end of the zone already: it decides at once, stands the pause (30 to 59 frames: the game draws min + n % (max - min)), then turns
    const SligBeatPlace place = PlainPlace(30, 60);
    const SligNow now = WalkingRightAt(950);
    const SligWhen begins = SligAhead::TurnBegins(now, place, 200);
    EXPECT_TRUE(begins.mAlways);
    EXPECT_FALSE(begins.mSure);
    EXPECT_EQ(begins.mLeast, 1 + 30);
    EXPECT_EQ(begins.mMost, 1 + 59);
    const std::vector<SligWhere> answer = SligAhead::Where(now, place, 200);
    // it walks on to where its walk cycle lets it stop and stands there: sure up to the earliest turn
    EXPECT_TRUE(answer[begins.mLeast - 1].mSure);
    // after the turn can end (the earliest turn and its frames) it may look either way
    EXPECT_EQ(answer[begins.mMost + kTurnFrames + 1].mFacing, SligSide::Left);
    EXPECT_EQ(answer[begins.mLeast + 1].mFacing, SligSide::Right);
    EXPECT_FALSE(answer[begins.mLeast + kTurnFrames].mSure);
}

} // namespace Bot
