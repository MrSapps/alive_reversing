#include "BotTestsShared.hpp"
#include "../Bot/Ask/Oracle.hpp"
#include "../../AliveLibAO/Abe.hpp"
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

// An ask of moves to these places, that keeps these facts (each by a number) and is for this goal
static ::Bot::Ask AskOf(const std::vector<s32>& places, const std::vector<u64>& keeps, u64 goal)
{
    ::Bot::Ask ask;
    for (const s32 x : places)
    {
        ::Bot::LineStep step;
        step.mPrim = ::Bot::Prim::MoveTo(x);
        ask.mLine.push_back(step);
    }
    for (const u64 key : keeps)
    {
        ::Bot::Keep keep;
        keep.mKey = key;
        ask.mKeeps.push_back(keep);
    }
    ask.mDone.mKey = goal;
    return ask;
}

// A try that failed in the first step of its line is the answer to every line that begins as that one as far as the step after, from the same world and start, with no other
// facts kept than were
TEST(BotOracle, ATryIsAnsweredFromMemoryAsFarAsItCameToMatter)
{
    ::Bot::KeptTries kept;
    kept.Begin(7);
    ::Bot::KeptTries::Try died;
    died.mStop.mKind = ::Bot::StopKind::eAbeDead;
    died.mStop.mPrim = 0;
    died.mEnd = 40;
    kept.Note(7, AskOf({100, 200, 300}, {11, 12}, 5), 8, 0, std::move(died), false);
    const ::Bot::KeptTries::Try* found = kept.Find(7, AskOf({100, 200, 400}, {11, 12}, 6), 8, 0);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->mEnd, 40);
    EXPECT_NE(kept.Find(7, AskOf({100, 200}, {12}, 6), 8, 0), nullptr);
    EXPECT_EQ(kept.Find(7, AskOf({100, 250, 300}, {11, 12}, 5), 8, 0), nullptr); // (another step after it)
    EXPECT_EQ(kept.Find(7, AskOf({100, 200, 300}, {12, 13}, 5), 8, 0), nullptr); // (a fact that was not kept)
    EXPECT_EQ(kept.Find(7, AskOf({100, 200, 300}, {11, 12}, 5), 16, 0), nullptr);
    EXPECT_EQ(kept.Find(7, AskOf({100, 200, 300}, {11, 12}, 5), 8, 8), nullptr); // (gone on with from elsewhere)
    EXPECT_EQ(kept.Find(9, AskOf({100, 200, 300}, {11, 12}, 5), 8, 0), nullptr);
    EXPECT_EQ(kept.Find(7, AskOf({100, 200, 300}, {11, 12}, 0), 8, 0), nullptr); // (an ask that says it is like none)
    kept.Begin(8);
    EXPECT_EQ(kept.Find(7, AskOf({100, 200, 400}, {11, 12}, 6), 8, 0), nullptr); // (a frame has passed for good)
}

// A fact that broke is the answer only where it is kept, by its number there; where the line came to its end the goal and the whole line have to be the same
TEST(BotOracle, WhatEndedATryHasToBeAskedForToo)
{
    ::Bot::KeptTries kept;
    kept.Begin(7);
    ::Bot::KeptTries::Try broke;
    broke.mStop.mKind = ::Bot::StopKind::eKeepBroken;
    broke.mStop.mPrim = 0;
    broke.mStop.mKeep = 1;
    kept.Note(7, AskOf({100, 200}, {11, 12}, 5), 0, 0, std::move(broke), false);
    EXPECT_EQ(kept.Find(7, AskOf({100, 200}, {11}, 5), 0, 0), nullptr);
    const ::Bot::Ask without = AskOf({100, 200}, {12}, 5);
    ASSERT_NE(kept.Find(7, without, 0, 0), nullptr);
    EXPECT_EQ(::Bot::KeptTries::KeepOf(without, *kept.Find(7, without, 0, 0)), 0);
    ::Bot::KeptTries::Try passed;
    passed.mPass = true;
    kept.Note(7, AskOf({500, 600}, {}, 5), 0, 0, std::move(passed), true);
    EXPECT_NE(kept.Find(7, AskOf({500, 600}, {}, 5), 0, 0), nullptr);
    EXPECT_EQ(kept.Find(7, AskOf({500, 600}, {}, 6), 0, 0), nullptr);
    EXPECT_EQ(kept.Find(7, AskOf({500, 600, 700}, {}, 5), 0, 0), nullptr);
}

// What a trace says of the game is kept as numbers: two turns that would read the same are the same, and the text is made of them when it is asked for
TEST(BotOracle, AGameNoteIsNumbersUntilItIsShown)
{
    const auto of = [](s32 x, bool dead)
    {
        ::Bot::GameNote note;
        note.Add(" slig #,# id @", {x, -7, Guid::FromString("{0123ABCD-1-2-3}").FirstPart()});
        note.AddIf(dead, " dead");
        return note;
    };
    EXPECT_EQ(of(5, true).Text(), " slig 5,-7 id " + Guid::FromString("{0123ABCD-1-2-3}").ToString().substr(0, 8) + " dead");
    EXPECT_TRUE(of(5, true) == of(5, true));
    EXPECT_FALSE(of(5, true) == of(5, false));
    EXPECT_FALSE(of(5, true) == of(6, true));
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

// A save of his own world that takes out what is dead before the game does it gives another game than no save
TEST(BotOracle, NothingIsAskedWhileSomethingDeadWaitsToGo)
{
    DynamicArrayT<BaseGameObject> objects(4);
    DynamicArrayT<BaseGameObject>* const pBefore = gBaseGameObjects;
    gBaseGameObjects = &objects;
    EXPECT_TRUE(Checkpoint::TheDeadAreGone());
    PlainObject died;
    objects.Push_Back(&died);
    EXPECT_TRUE(Checkpoint::TheDeadAreGone());
    died.SetDead(true);
    EXPECT_FALSE(Checkpoint::TheDeadAreGone());
    died.mChaseCounter = 1; // (it is saved, and stays)
    EXPECT_TRUE(Checkpoint::TheDeadAreGone());
    gBaseGameObjects = pBefore;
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
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 3, 2, false), StopKind::eNone); // (the profile that saves nobody: it ends no try)
    // The way out of a level counts who was left behind there as killed: that is no killing of the try (28 to account for, 27 rescued). One more is, and so is any where the
    // path sets no count, or he has not left
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 1, Oracle::KilledBefore(0, 27, true, 28)), StopKind::eNone);
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 2, Oracle::KilledBefore(0, 27, true, 28)), StopKind::eMudokonKilled);
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 1, Oracle::KilledBefore(0, 28, true, 28)), StopKind::eMudokonKilled);
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 1, Oracle::KilledBefore(0, 27, true, 0)), StopKind::eMudokonKilled);
    EXPECT_EQ(Oracle::Judge(true, false, full, full, 1, Oracle::KilledBefore(0, 27, false, 28)), StopKind::eMudokonKilled);
    EXPECT_EQ(Oracle::KilledBefore(3, 27, true, 28), 3);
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

// Out of a door he stands still for some fifty turns before he takes a key. The roll that comes next waits that long; from a crouch that does not move for as long it gives up
TEST(BotOracleLine, ARollOutOfADoorIsNotTakenForOneThatIsHeldUp)
{
    using ::Bot::PilotStatus;
    for (const ::Bot::Move before : {::Bot::Move::eBusy, ::Bot::Move::eCrouch})
    {
        std::vector<::Bot::LineStep> steps(1);
        steps[0].mPrim = ::Bot::Prim::MoveTo(200, ::Bot::Gait::eRoll);
        ::Bot::LinePlayer player;
        player.Begin(steps);
        ::Bot::AbeState abe = ValidAbe();
        abe.mX = 100;
        PilotStatus status = PilotStatus::eRunning;
        u32 bits = 0;
        for (s32 turn = 0; turn < 70 && status == PilotStatus::eRunning; turn++)
        {
            abe.mMove = turn < 58 ? before : ::Bot::Move::eCrouch;
            status = player.Turn(abe, bits);
        }
        EXPECT_EQ(status, before == ::Bot::Move::eBusy ? PilotStatus::eRunning : PilotStatus::eFailed);
        EXPECT_EQ(bits != 0, before == ::Bot::Move::eBusy);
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

TEST(BotOracleLine, AnUntilStepWaitsWithNoButtonsForTheFactThenGoesOn)
{
    s32 turns = 0;
    std::vector<::Bot::LineStep> steps;
    steps.push_back(::Bot::LineStep::Until([&turns]() { return turns >= 3; }, 10));
    ::Bot::LineStep hold;
    hold.mHold = true;
    hold.mPrim = ::Bot::Prim::Wait(1, 4);
    steps.push_back(hold);
    ::Bot::LinePlayer player;
    player.Begin(steps);
    const ::Bot::AbeState abe = ValidAbe();
    const u32 expected[] = {0, 0, 0, 4, 0};
    for (std::size_t turn = 0; turn < 5; turn++)
    {
        u32 bits = 99;
        const ::Bot::PilotStatus status = player.Turn(abe, bits);
        EXPECT_EQ(bits, expected[turn]) << "turn " << turn;
        EXPECT_EQ(status, turn == 4 ? ::Bot::PilotStatus::eDone : ::Bot::PilotStatus::eRunning) << "turn " << turn;
        turns++;
    }
}

TEST(BotOracleLine, AnUntilStepThatTheFactNeverEndsFailsTheTry)
{
    std::vector<::Bot::LineStep> steps;
    steps.push_back(::Bot::LineStep::Until([]() { return false; }, 5));
    ::Bot::LinePlayer player;
    player.Begin(steps);
    const ::Bot::AbeState abe = ValidAbe();
    ::Bot::PilotStatus status = ::Bot::PilotStatus::eRunning;
    s32 turns = 0;
    for (; turns < 20 && status == ::Bot::PilotStatus::eRunning; turns++)
    {
        u32 bits = 0;
        status = player.Turn(abe, bits);
    }
    EXPECT_EQ(status, ::Bot::PilotStatus::eFailed);
    EXPECT_EQ(turns, 6);
}

TEST(BotOracleLine, AHoldUntilStepHoldsItsButtonsUntilTheFactThenTheyAreOffAndTheNextStepGoesOn)
{
    s32 turns = 0;
    std::vector<::Bot::LineStep> steps;
    steps.push_back(::Bot::LineStep::HoldUntil(32, [&turns]() { return turns >= 3; }, 10, "portal took him"));
    ::Bot::LineStep hold;
    hold.mHold = true;
    hold.mPrim = ::Bot::Prim::Wait(1, 4);
    steps.push_back(hold);
    ::Bot::LinePlayer player;
    player.Begin(steps);
    const ::Bot::AbeState abe = ValidAbe();
    const u32 expected[] = {32, 32, 32, 4, 0};
    for (std::size_t turn = 0; turn < 5; turn++)
    {
        u32 bits = 99;
        const ::Bot::PilotStatus status = player.Turn(abe, bits);
        EXPECT_EQ(bits, expected[turn]) << "turn " << turn;
        EXPECT_EQ(status, turn == 4 ? ::Bot::PilotStatus::eDone : ::Bot::PilotStatus::eRunning) << "turn " << turn;
        turns++;
    }
}

TEST(BotOracleLine, AHoldUntilStepThatTheFactNeverEndsFailsAndNamesTheFact)
{
    std::vector<::Bot::LineStep> steps;
    steps.push_back(::Bot::LineStep::HoldUntil(32, []() { return false; }, 5, "portal took him"));
    ::Bot::LinePlayer player;
    player.Begin(steps);
    const ::Bot::AbeState abe = ValidAbe();
    ::Bot::PilotStatus status = ::Bot::PilotStatus::eRunning;
    s32 turns = 0;
    for (; turns < 20 && status == ::Bot::PilotStatus::eRunning; turns++)
    {
        u32 bits = 0;
        status = player.Turn(abe, bits);
        if (status == ::Bot::PilotStatus::eRunning)
        {
            EXPECT_EQ(bits, 32u);
        }
    }
    EXPECT_EQ(status, ::Bot::PilotStatus::eFailed);
    EXPECT_EQ(turns, 6);
    EXPECT_TRUE(player.TimedOut());
    EXPECT_EQ(player.TimedOutFact(), "portal took him");
}

TEST(BotOracleJudge, APassPlaysTheFramesBeforeTheStartAndTheLineAndNotTheTail)
{
    using ::Bot::Oracle;
    EXPECT_EQ(Oracle::PlayLength(40, 12, 9), 52);
    // the goal true after the line's end (a settle): up to the goal's turn
    EXPECT_EQ(Oracle::PlayLength(40, 12, 15), 55);
    EXPECT_EQ(Oracle::PlayLength(0, 7, 7), 7);
}

TEST(BotOracleJudge, HurtInTheLineIsANeverAndHurtInTheTailIsACantStay)
{
    using ::Bot::Oracle;
    using ::Bot::Verdict;
    // (a stop is in the tail when the line was over and its goal true before it)
    EXPECT_FALSE(Oracle::InTail(false, false));
    EXPECT_FALSE(Oracle::InTail(true, false));
    EXPECT_FALSE(Oracle::InTail(false, true));
    EXPECT_TRUE(Oracle::InTail(true, true));
    // no start reached its goal: never; one did and was hurt after it: can't stay
    EXPECT_EQ(Oracle::NoStartVerdict(false, false), Verdict::eNoWay);
    EXPECT_EQ(Oracle::NoStartVerdict(false, true), Verdict::eCantStay);
    EXPECT_EQ(Oracle::NoStartVerdict(true, true), Verdict::eOverBudget);
}

TEST(BotOracleSearch, GoNowTakesTheFirstStartAtOnceWhenItPasses)
{
    ::Bot::StartSearch search;
    search.Begin(0, 300, 1, 8, false, true);
    EXPECT_EQ(search.Next(), 0);
    search.Result(0, true);
    EXPECT_EQ(search.Next(), -1);
    EXPECT_EQ(search.Chosen(), 0);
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
    ::Bot::Oracle oracle;
    EXPECT_NE(oracle.ReportLine().find("oracle asks=0 tries=0 restores=0 restore_diffs=0 prediction_diffs=0 cant_ask=0 over_budget=0"), std::string::npos);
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

TEST(BotOracleJudge, EveryTypeIsNamedByItsEnumsName)
{
    EXPECT_STREQ(::Bot::Oracle::TypeName(ReliveTypes::eScrab), "eScrab");
    EXPECT_STREQ(::Bot::Oracle::TypeName(ReliveTypes::eRedLaser), "eRedLaser");
}

TEST(BotOracleJudge, WhereTheGameHasNoObjectTheDeathIsNamedByHowItWasAndNothingNearIsGuessed)
{
    using ::Bot::Oracle;
    using M = AO::eAbeMotions;
    EXPECT_STREQ(Oracle::DeathWithoutObject(static_cast<s16>(M::Motion_59_DeathDropFall)), "pit");
    EXPECT_STREQ(Oracle::DeathWithoutObject(static_cast<s16>(M::Motion_86_FallLandDie)), "fall");
    EXPECT_STREQ(Oracle::DeathWithoutObject(static_cast<s16>(M::Motion_164_PoisonGasDeath)), "gas");
    EXPECT_STREQ(Oracle::DeathWithoutObject(static_cast<s16>(M::Motion_0_Idle)), "");
    // a fall and a pit are different stoppers, and the same fall is one wherever it was
    EXPECT_NE(Oracle::KeyOfStopper(ReliveTypes::eNone, ::Guid{}, "fall"), Oracle::KeyOfStopper(ReliveTypes::eNone, ::Guid{}, "pit"));
    EXPECT_EQ(Oracle::KeyOfStopper(ReliveTypes::eNone, ::Guid{}, ""), 0u);
    // the game's record: used when set, and only when it is from this ask
    BaseAliveGameObject* none = nullptr;
    ReliveTypes type = ReliveTypes::eNone;
    ::Guid id;
    ::Guid tlv;
    EXPECT_FALSE(Oracle::HurtByOf(none, 0, type, id, tlv));
}

// An orb broke his chant off and he stood there still when a grenade ended him: the orb is why. Not when he had gone on to another step, and not when nothing struck him
TEST(BotOracleJudge, WhoDiesInTheWaitHisChantWasBrokenOffInIsStoppedByWhatBrokeIt)
{
    using ::Bot::Oracle;
    ::Bot::Answer::Stop stop;
    stop.mKind = ::Bot::StopKind::eAbeDead;
    stop.mBy = ReliveTypes::eAirExplosion;
    stop.mPrim = 0;
    Oracle::Struck orb;
    EXPECT_FALSE(Oracle::DiedStruck(stop, orb));
    orb.mType = ReliveTypes::eSecurityOrb;
    orb.mIn = 0;
    EXPECT_TRUE(Oracle::DiedStruck(stop, orb));
    stop.mPrim = 1;
    EXPECT_FALSE(Oracle::DiedStruck(stop, orb));
    stop.mPrim = 0;
    stop.mKind = ::Bot::StopKind::eKeepBroken;
    EXPECT_FALSE(Oracle::DiedStruck(stop, orb));
}

// What struck him is noted at him with the frame, and stays noted: a strike of some turns ago is not of the step he is in now
TEST(BotOracleJudge, OnlyAStrikeOfThisTurnIsOfThisTry)
{
    using ::Bot::Oracle;
    EXPECT_TRUE(Oracle::StruckNow(ReliveTypes::eSecurityOrb, 500, 500));
    EXPECT_TRUE(Oracle::StruckNow(ReliveTypes::eSecurityClaw, 500, 501));
    EXPECT_FALSE(Oracle::StruckNow(ReliveTypes::eSecurityOrb, 500, 502));
    EXPECT_FALSE(Oracle::StruckNow(ReliveTypes::eSecurityOrb, 900, 500));
    EXPECT_FALSE(Oracle::StruckNow(ReliveTypes::eSlig, 500, 500));
}

TEST(BotOracleJudge, AMudokonIsNeverTheKiller)
{
    ::Bot::Ask ask;
    EXPECT_LT(ask.mSafeAfter, 0);
    EXPECT_TRUE(ask.mWatchMudokons);
}

TEST(BotOracleJudge, TheDrivenSligThatDiesFailsTheTryUnlessTheLineEndedThePossession)
{
    using ::Bot::Oracle;
    using ::Bot::StopKind;
    // driven, seen alive under control, not let go, dead now, the line still going: the try fails
    EXPECT_EQ(Oracle::JudgeDriven(true, true, false, false, false, false), StopKind::eDrivenDead);
    // alive: fine
    EXPECT_EQ(Oracle::JudgeDriven(true, true, false, true, false, false), StopKind::eNone);
    // its health is 0 through the start of a possession: not yet seen under control, so not dead
    EXPECT_EQ(Oracle::JudgeDriven(true, false, false, false, false, false), StopKind::eNone);
    // let go alive (control back to Abe): no longer judged
    EXPECT_EQ(Oracle::JudgeDriven(true, true, true, false, false, false), StopKind::eNone);
    // no body driven: nothing
    EXPECT_EQ(Oracle::JudgeDriven(false, true, false, false, false, false), StopKind::eNone);
    // the line ends the possession (a chant held blows the Slig up): its death in the line is the line's own end
    EXPECT_EQ(Oracle::JudgeDriven(true, true, false, false, true, true), StopKind::eNone);
    EXPECT_EQ(Oracle::JudgeDriven(true, true, false, false, false, true), StopKind::eNone);
}

TEST(BotOracleJudge, TheFirstKeptFactThatIsFalseEndsTheTryAndIsNamedByItsNumber)
{
    bool following = true;
    bool leverDown = true;
    std::vector<::Bot::Keep> keeps(2);
    keeps[0].mHolds = [&following]() { return following; };
    keeps[0].mName = "Following";
    keeps[1].mHolds = [&leverDown]() { return leverDown; };
    keeps[1].mName = "LeverDown";
    std::vector<bool> seen;
    EXPECT_EQ(::Bot::Oracle::FirstBrokenKeep(keeps, seen), -1);
    leverDown = false;
    EXPECT_EQ(::Bot::Oracle::FirstBrokenKeep(keeps, seen), 1);
    following = false;
    EXPECT_EQ(::Bot::Oracle::FirstBrokenKeep(keeps, seen), 0);
    std::vector<bool> seen2;
    EXPECT_EQ(::Bot::Oracle::FirstBrokenKeep({}, seen2), -1);
}

TEST(BotOracleJudge, AKeptFactCountsFromTheFirstTurnItIsTrue)
{
    // (false, false, true, false: broken in turn 4; false for ever: never broken)
    const bool facts[] = {false, false, true, false};
    s32 turn = 0;
    std::vector<::Bot::Keep> keeps(1);
    keeps[0].mHolds = [&]() { return facts[turn]; };
    std::vector<bool> seen;
    s32 brokenIn = 0;
    for (turn = 0; turn < 4 && !brokenIn; turn++)
    {
        brokenIn = ::Bot::Oracle::FirstBrokenKeep(keeps, seen) >= 0 ? turn + 1 : 0;
    }
    EXPECT_EQ(brokenIn, 4);
    std::vector<bool> never;
    keeps[0].mHolds = []() { return false; };
    for (s32 i = 0; i < 50; i++)
    {
        EXPECT_EQ(::Bot::Oracle::FirstBrokenKeep(keeps, never), -1);
    }
}

TEST(BotOracleJudge, AMudokonLostIsOneGoneAndNotRescuedOnTheScreenOfTheAskOnly)
{
    // nine alive at the ask: eight now and none rescued: one lost
    EXPECT_TRUE(::Bot::Oracle::MudokonsLost(true, 8, 0, 9));
    // eight now, one rescued since: none lost
    EXPECT_FALSE(::Bot::Oracle::MudokonsLost(true, 8, 1, 9));
    EXPECT_FALSE(::Bot::Oracle::MudokonsLost(true, 9, 0, 9));
    // on another screen those of the first are unloaded: not lost (a killed one is the killed count's)
    EXPECT_FALSE(::Bot::Oracle::MudokonsLost(false, 2, 0, 9));
    EXPECT_EQ(::Bot::Oracle::Judge(true, false, 100, 100, 1, 0), ::Bot::StopKind::eMudokonKilled);
}

// A Mudokon that was to follow is blown up by a mine: the kept fact that broke names the mine, where no keep names somebody itself
TEST(BotOracleJudge, AKeepBrokenInATryAMudokonWasKilledInIsNamedByItsKiller)
{
    EXPECT_TRUE(Oracle::NamedByTheKilled(StopKind::eMudokonKilled, false, true));
    EXPECT_TRUE(Oracle::NamedByTheKilled(StopKind::eKeepBroken, false, true));
    EXPECT_FALSE(Oracle::NamedByTheKilled(StopKind::eKeepBroken, true, true)); // (the Slig that noticed him is the keep's own)
    EXPECT_FALSE(Oracle::NamedByTheKilled(StopKind::eKeepBroken, false, false));
    EXPECT_FALSE(Oracle::NamedByTheKilled(StopKind::eAbeDead, false, true));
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

// A walk that stepped into a gap narrower than a cell leaves him with his hands on its far ledge: the pilot pulls him up and the walk goes on from on top
TEST(BotPilot, AWalkThatEndsHangingPullsUp)
{
    ::Bot::AbeState abe;
    abe.mValid = true;
    abe.mX = 350;
    abe.mY = 100;
    abe.mMove = ::Bot::Move::eHang;
    ::Bot::Pilot pilot;
    pilot.Start(::Bot::Prim::MoveTo(300, ::Bot::Gait::eWalk), abe);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe, bits), ::Bot::PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(::Bot::Btn::eUp));
}

// A next ask may have a next ask of its own: so many asks may come before one, and the next ask of the last is not asked
TEST(BotOracle, AChainOfNextAsksIsBoundedInItsDepth)
{
    EXPECT_TRUE(Bot::Oracle::MayGoOn(0));
    EXPECT_TRUE(Bot::Oracle::MayGoOn(Bot::Oracle::kChainDeep - 1));
    EXPECT_FALSE(Bot::Oracle::MayGoOn(Bot::Oracle::kChainDeep));
}

// A chain that passed is played button for button as far as it was seen: the first line to where its next ask began, then the links marked so (a pull that
// leaves him where he stands), each to where its own next ask began. A link that is not marked ends it, and with none marked the first line is played as it is
TEST(BotOracle, AChainThatPassedIsPlayedOnThroughTheLinksThatAreMarkedSo)
{
    const std::vector<u32> go = {1, 1, 1};
    const std::vector<u32> pull = {0, 32};
    EXPECT_EQ(Bot::Oracle::ChainButtons(go, {{true, pull}, {false, {}}}), (std::vector<u32>{1, 1, 1, 0, 32}));
    EXPECT_TRUE(Bot::Oracle::ChainButtons(go, {{false, pull}, {false, {}}}).empty());
    EXPECT_TRUE(Bot::Oracle::ChainButtons(go, {{false, {}}}).empty());
    EXPECT_EQ(Bot::Oracle::ChainButtons(go, {{true, pull}, {false, {7}}, {true, {9}}}), (std::vector<u32>{1, 1, 1, 0, 32}));
    EXPECT_TRUE(Bot::Oracle::ChainButtons(go, {{true, {}}}).empty()); // (the last of a chain was never recorded)
}
