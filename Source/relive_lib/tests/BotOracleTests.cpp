#include "BotTestsShared.hpp"
#include "../Bot/Ask/Oracle.hpp"
#include "../LineScript.hpp"
#include "../SerializedObjectData.hpp"
#include "../GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"

// ---------------------------------------------------------------------------------------------------------------------------------
// The Oracle (Bot/Ask/Oracle.hpp): asking the game. The tries against the game are tested by the ctest automation_oracle_ask; these
// are the parts that need no game: which starts are tried and which is taken, the typed stops, and the turns of a line.

// Plays a search to its end against a stand-in world (pass: the starts that get through), the order of the starts it asked for
static std::vector<s32> RunSearch(::Bot::StartSearch& search, s32 first, s32 last, s32 step, s32 coarse, bool all, const std::set<s32>& passing)
{
    std::vector<s32> order;
    search.Begin(first, last, step, coarse, all);
    for (s32 start = search.Next(); start >= 0; start = search.Next())
    {
        order.push_back(start);
        search.Result(start, passing.count(start) != 0);
        if (order.size() > 10000)
        {
            break;
        }
    }
    return order;
}

// An object with nothing of its own. (What its base class only holds on to is never looked at here)
class PlainObject final : public BaseGameObject
{
public:
    PlainObject() : BaseGameObject(0, 0, reinterpret_cast<ResourceManager&>(sNowhere), reinterpret_cast<BaseMap&>(sNowhere)) {}
    void VUpdate() override {}

private:
    alignas(16) static char sNowhere[16];
};
alignas(16) char PlainObject::sNowhere[16] = {};

// Two Scrabs fight and one dies: it is there, dead, until the other has seen it. A save without it left the other fighting nobody
TEST(QuickSave, TheDeadThatIsStillChasedIsSavedAndIsDeadAgain)
{
    PlainObject died;
    EXPECT_TRUE(died.IsSaved());
    died.SetDead(true);
    EXPECT_FALSE(died.IsSaved());
    died.mChaseCounter = 1;
    EXPECT_TRUE(died.IsSaved());
    SerializedObjectData save;
    died.SaveState(save);
    AnimationStateSaveState state = *save.ReadTmpPtr<AnimationStateSaveState>();
    PlainObject again;
    state.mObjectId = again.mBaseGameObjectId;
    BaseGameObject::RestoreAnimationState(state);
    EXPECT_TRUE(again.GetDead());
    EXPECT_EQ(again.mChaseCounter, 1u);
}

// A save keeps no link to an object that is gone for good (the circle that closed over a stone he read, long ago): every restore looked for it in vain
TEST(QuickSave, ALinkToWhatIsGoneIsNotSaved)
{
    Guid made = Guid::NewGuid();
    Guid ofATlv = Guid::FromTlvId(Guid::FromString("{12-0-0-0}"));
    Guid none;
    EXPECT_TRUE(BaseGameObject::LinkToSave(made) == Guid{});
    EXPECT_TRUE(made == Guid{}); // (who had it forgets it)
    EXPECT_TRUE(BaseGameObject::LinkToSave(ofATlv) == ofATlv);
    EXPECT_TRUE(ofATlv.IsFirstOfTlv());
    EXPECT_TRUE(BaseGameObject::LinkToSave(none) == Guid{});
}

TEST(BotOracleSearch, EveryEighthStartFirstThenTheNeighboursOfTheFirstPassThenTheMiddleOfTheLongestRun)
{
    std::set<s32> passing;
    for (s32 s = 60; s <= 100; s++)
    {
        passing.insert(s);
    }
    passing.insert(150);
    passing.insert(151);
    ::Bot::StartSearch search;
    const std::vector<s32> order = RunSearch(search, 0, 200, 1, 8, false, passing);
    // The coarse pass: 0, 8, ... 96 (the fifth coarse pass in a row, 64..96, ends it), nothing else before it is over
    for (s32 i = 0; i <= 12; i++)
    {
        ASSERT_LT(static_cast<std::size_t>(i), order.size());
        EXPECT_EQ(order[static_cast<std::size_t>(i)], i * 8);
    }
    // 64 is the first of them that passes: then the starts either side, down to the first that does not (59), up to 101
    std::set<s32> after(order.begin() + 13, order.end());
    EXPECT_EQ(after.size(), order.size() - 13);
    // (only the edges of the run are walked: the starts between its coarse passes are taken to pass)
    for (s32 s = 59; s <= 63; s++)
    {
        EXPECT_EQ(after.count(s), 1u) << s;
    }
    for (s32 s = 97; s <= 101; s++)
    {
        EXPECT_EQ(after.count(s), 1u) << s;
    }
    EXPECT_EQ(after.count(70), 0u);
    EXPECT_EQ(after.count(58), 0u);
    EXPECT_EQ(after.count(102), 0u);
    // Not a start of the later pass (150, 151) beyond its coarse one: the first pass's run is what is refined
    EXPECT_EQ(after.count(149), 0u);
    EXPECT_EQ(search.Chosen(), 80);
}

TEST(BotOracleSearch, ALongerRunLaterBeatsAShortOneFirstAndTheLongestIsRefined)
{
    // A run of two coarse passes (24, 32 -> 20..35) first, then one of four (104..128 -> 100..131): the second is the longest
    std::set<s32> passing;
    for (s32 s = 20; s <= 35; s++)
    {
        passing.insert(s);
    }
    for (s32 s = 100; s <= 131; s++)
    {
        passing.insert(s);
    }
    ::Bot::StartSearch search;
    const std::vector<s32> order = RunSearch(search, 0, 200, 1, 8, false, passing);
    // No five coarse passes in a row: the whole coarse pass is made
    EXPECT_GE(order.size(), 26u);
    EXPECT_EQ(order[25], 200);
    // The refined run is the longest one: 100..131, the middle 115 (or 116)
    EXPECT_GE(search.Chosen(), 114);
    EXPECT_LE(search.Chosen(), 117);
    const std::set<s32> tried(order.begin(), order.end());
    EXPECT_EQ(tried.count(99), 1u);
    EXPECT_EQ(tried.count(132), 1u);
    // The short run is not refined
    EXPECT_EQ(tried.count(19), 0u);
}

TEST(BotOracleSearch, FiveCoarsePassesInARowEndTheCoarsePassAtOnce)
{
    std::set<s32> passing;
    for (s32 s = 8; s <= 100; s++)
    {
        passing.insert(s);
    }
    ::Bot::StartSearch search;
    const std::vector<s32> order = RunSearch(search, 0, 400, 1, 8, false, passing);
    // 0 fails, 8..40 pass: stopped there, no start beyond 40 + the refinement upwards is tried in coarse steps
    for (const s32 s : order)
    {
        EXPECT_LE(s, 120);
    }
    EXPECT_GE(search.Chosen(), 8);
}

TEST(BotOracleSearch, NothingPassingTriesOnlyTheCoarseStartsAndChoosesNone)
{
    ::Bot::StartSearch search;
    const std::vector<s32> order = RunSearch(search, 10, 100, 1, 8, false, {});
    EXPECT_EQ(order.size(), 12u);
    EXPECT_EQ(order.front(), 10);
    EXPECT_EQ(search.Chosen(), -1);
}

TEST(BotOracleSearch, AWindowOneFrameWideIsFoundWhenACoarseStartIsInIt)
{
    ::Bot::StartSearch search;
    RunSearch(search, 0, 100, 1, 8, false, {40});
    EXPECT_EQ(search.Chosen(), 40);
    // (and one that falls between coarse starts is not asked for: the neighbours of a pass are only tried once there is one)
    ::Bot::StartSearch missed;
    RunSearch(missed, 0, 100, 1, 8, false, {41});
    EXPECT_EQ(missed.Chosen(), -1);
}

TEST(BotOracleSearch, WithAllEveryStartIsTriedInOrderAndTheLongestRunWins)
{
    ::Bot::StartSearch search;
    const std::vector<s32> order = RunSearch(search, 1, 40, 1, 8, true, {3, 4, 5, 20, 21, 22, 23, 24});
    // The coarse ones first (1, 9, 17, 25, 33), then the rest in order
    ASSERT_EQ(order.size(), 40u);
    EXPECT_EQ(order[0], 1);
    EXPECT_EQ(order[4], 33);
    EXPECT_EQ(order[5], 2);
    EXPECT_EQ(search.Tried().size(), 40u);
    // 20..24 is longer than 3..5: its middle
    EXPECT_EQ(search.Chosen(), 22);
}

TEST(BotOracleSearch, AStepOfSeveralFramesMovesTheCoarseAndTheFineStartsAlike)
{
    ::Bot::StartSearch search;
    const std::vector<s32> order = RunSearch(search, 0, 160, 2, 8, false, {32, 34, 36, 38});
    EXPECT_EQ(order[0], 0);
    EXPECT_EQ(order[1], 16);
    EXPECT_EQ(order[2], 32);
    // 32 passes: 30 and 40 are the fine ones either side that stop it
    EXPECT_EQ(search.Chosen(), 34);
    EXPECT_NE(std::find(order.begin(), order.end(), 30), order.end());
    EXPECT_NE(std::find(order.begin(), order.end(), 40), order.end());
}

TEST(BotOracleJudge, TheStopsAreTypedAndDeathComesFirst)
{
    using ::Bot::Oracle;
    using ::Bot::StopKind;
    const s32 full = 0x10000;
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 0, 0), StopKind::eNone);
    EXPECT_EQ(Oracle::Judge(true, false, full / 2, full, 0, 0), StopKind::eAbeHurt);
    EXPECT_EQ(Oracle::Judge(true, true, full, full, 0, 0), StopKind::eAbeDead);
    EXPECT_EQ(Oracle::Judge(true, false, 0, full, 0, 0), StopKind::eAbeDead);
    EXPECT_EQ(Oracle::Judge(false, false, full, full, 0, 0), StopKind::eAbeDead);
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 3, 2), StopKind::eMudokonKilled);
    // Killed before the try is not the try's
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 2, 2), StopKind::eNone);
    // Dead and a Mudokon killed: dead is what is said
    EXPECT_EQ(Oracle::Judge(true, true, 0, full, 5, 2), StopKind::eAbeDead);
}

static ::Bot::AbeState ValidAbe()
{
    ::Bot::AbeState abe;
    abe.mValid = true;
    abe.mMove = ::Bot::Move::eIdle;
    return abe;
}

TEST(BotOracleLine, AHoldBeginsInTheTurnTheStepBeforeEndedAndAPilotStepInTheNextOne)
{
    using ::Bot::PilotStatus;
    const u32 a = 1, b = 2, c = 4;
    std::vector<::Bot::LineStep> steps(3);
    steps[0].mHold = true;
    steps[0].mPrim = ::Bot::Prim::Wait(3, a);
    steps[1].mHold = true;
    steps[1].mPrim = ::Bot::Prim::Wait(2, b);
    steps[2].mPrim = ::Bot::Prim::Wait(2, c);
    ::Bot::LinePlayer player;
    player.Begin(steps);
    const u32 expected[] = {a, a, a, b, b, 0, c, c, 0};
    const ::Bot::AbeState abe = ValidAbe();
    for (std::size_t turn = 0; turn < 9; turn++)
    {
        u32 bits = 99;
        const PilotStatus status = player.Turn(abe, bits);
        EXPECT_EQ(bits, expected[turn]) << "turn " << turn;
        EXPECT_EQ(status, turn == 8 ? PilotStatus::eDone : PilotStatus::eRunning) << "turn " << turn;
    }
}

TEST(BotOracleLine, TheFirstStepIsTakenToBeginWhenTheStepBeforeItEnds)
{
    // (the wait of a script ends in the turn its next command begins: a hold starts then, a bot_do the turn after)
    std::vector<::Bot::LineStep> steps(1);
    steps[0].mPrim = ::Bot::Prim::Wait(1, 8);
    ::Bot::LinePlayer player;
    player.Begin(steps);
    const ::Bot::AbeState abe = ValidAbe();
    u32 bits = 99;
    EXPECT_EQ(player.Turn(abe, bits), ::Bot::PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(player.Turn(abe, bits), ::Bot::PilotStatus::eRunning);
    EXPECT_EQ(bits, 8u);
    EXPECT_EQ(player.Turn(abe, bits), ::Bot::PilotStatus::eDone);
    EXPECT_EQ(bits, 0u);
}

TEST(BotOracleLine, AStepThatFailsEndsTheLineWithTheWhy)
{
    std::vector<::Bot::LineStep> steps(1);
    steps[0].mPrim = ::Bot::Prim::Wait(5, 1);
    ::Bot::LinePlayer player;
    player.Begin(steps);
    ::Bot::AbeState abe = ValidAbe();
    u32 bits = 0;
    player.Turn(abe, bits);
    abe.mValid = false;
    EXPECT_EQ(player.Turn(abe, bits), ::Bot::PilotStatus::eFailed);
    EXPECT_EQ(player.Why(), "no abe");
}

TEST(BotOracleLine, TheLinesOfAScriptAreTheSteps)
{
    std::vector<::Bot::LineStep> steps;
    std::string error;
    ASSERT_TRUE(::Bot::LineScript::Parse("# a line\nbot_do runjump 1432 left\nbot_do press action 40\nbot_do face right  # turn\nbot_do move 340 run\nhold left+run 8\n\nwait_frames 60\n", steps, error)) << error;
    ASSERT_EQ(steps.size(), 6u);
    EXPECT_EQ(steps[0].mPrim.mKind, ::Bot::Prim::Kind::eRunJump);
    EXPECT_EQ(steps[0].mPrim.mX, 1432);
    EXPECT_TRUE(steps[0].mPrim.mFaceLeft);
    EXPECT_FALSE(steps[0].mHold);
    EXPECT_EQ(steps[1].mPrim.mKind, ::Bot::Prim::Kind::ePress);
    EXPECT_EQ(steps[1].mPrim.mFrames, 40);
    EXPECT_EQ(steps[2].mPrim.mKind, ::Bot::Prim::Kind::eFace);
    EXPECT_FALSE(steps[2].mPrim.mFaceLeft);
    EXPECT_EQ(steps[3].mPrim.mKind, ::Bot::Prim::Kind::eMoveTo);
    EXPECT_EQ(steps[3].mPrim.mGait, ::Bot::Gait::eRun);
    EXPECT_TRUE(steps[4].mHold);
    EXPECT_EQ(steps[4].mPrim.mFrames, 8);
    EXPECT_NE(steps[4].mPrim.mBits, 0u);
    EXPECT_TRUE(steps[5].mHold);
    EXPECT_EQ(steps[5].mPrim.mFrames, 60);
    EXPECT_EQ(steps[5].mPrim.mBits, 0u);
}

TEST(BotOracleLine, ALineWithSomethingElseInItIsRefusedWithItsLineNumber)
{
    std::vector<::Bot::LineStep> steps;
    std::string error;
    EXPECT_FALSE(::Bot::LineScript::Parse("hold left 5\nquit\n", steps, error));
    EXPECT_NE(error.find("line 2"), std::string::npos) << error;
    EXPECT_FALSE(::Bot::LineScript::Parse("# nothing\n", steps, error));
    EXPECT_FALSE(::Bot::LineScript::Parse("hold sideways 5\n", steps, error));
}

TEST(BotOracle, ItsCountersAreInItsReportLine)
{
    ::Bot::Bot bot;
    EXPECT_NE(bot.TheOracle().ReportLine().find("oracle asks=0 tries=0 restores=0 restore_diffs=0 prediction_diffs=0 cant_ask=0 over_budget=0"), std::string::npos);
}

TEST(BotOracleSearch, TheAnswerKnowsTheLengthOfTheRunItTookTheMiddleOfAndHowManyCoarsePassesWereInIt)
{
    std::set<s32> passing;
    for (s32 s = 100; s <= 131; s++)
    {
        passing.insert(s);
    }
    ::Bot::StartSearch search;
    RunSearch(search, 0, 200, 1, 8, false, passing);
    s32 coarse = 0;
    EXPECT_EQ(search.ChosenRun(&coarse), 32);
    // 104, 112, 120, 128 are the coarse starts in it
    EXPECT_EQ(coarse, 4);
}

static ::Bot::Answer::Stop AlikeStop(::Bot::StopKind kind, ReliveTypes by, s32 prim)
{
    ::Bot::Answer::Stop s;
    s.mKind = kind;
    s.mBy = by;
    s.mPrim = prim;
    return s;
}

TEST(BotOracleSearch, AFirstFiveTriesThatAllStoppedAlikeDropTheLine)
{
    using ::Bot::StopKind;
    std::vector<::Bot::Answer::Stop> stops(5, AlikeStop(StopKind::eAbeDead, ReliveTypes::eScrab, 3));
    EXPECT_TRUE(::Bot::Oracle::Alike(stops, 5, 5));
    // not before the fifth, not with one that stopped elsewhere in the line or by another thing, not with a pass among them
    EXPECT_FALSE(::Bot::Oracle::Alike(stops, 4, 5));
    stops[2].mPrim = 4;
    EXPECT_FALSE(::Bot::Oracle::Alike(stops, 5, 5));
    stops[2] = AlikeStop(StopKind::eAbeDead, ReliveTypes::eSlig, 3);
    EXPECT_FALSE(::Bot::Oracle::Alike(stops, 5, 5));
    stops[2] = AlikeStop(StopKind::eAbeDead, ReliveTypes::eScrab, 3);
    stops.pop_back();
    EXPECT_FALSE(::Bot::Oracle::Alike(stops, 5, 5));
    EXPECT_FALSE(::Bot::Oracle::Alike(std::vector<::Bot::Answer::Stop>(), 0, 0));
}

TEST(BotOracleJudge, TheThingsThatHurtHaveNamesAndTheRestHaveNone)
{
    EXPECT_STREQ(::Bot::Oracle::TypeName(ReliveTypes::eScrab), "Scrab");
    EXPECT_STREQ(::Bot::Oracle::TypeName(ReliveTypes::eRedLaser), "");
}

TEST(BotOracleSearch, AMiddleThatWasNeverTriedIsNotKnownToPassAndWhenItFailsAnotherIsChosen)
{
    ::Bot::StartSearch search;
    search.Begin(0, 40, 1, 8, false);
    search.Result(8, true);
    search.Result(16, true);
    search.Result(24, true);
    EXPECT_EQ(search.Chosen(), 16);
    EXPECT_FALSE(search.WasTriedPassing(16 - 1));
    EXPECT_TRUE(search.WasTriedPassing(16));
    search.Result(12, false);
    EXPECT_FALSE(search.WasTriedPassing(12));
    // 8 stands alone and 16 to 24 is the longest run: its middle is 20
    EXPECT_EQ(search.Chosen(), 20);
}
