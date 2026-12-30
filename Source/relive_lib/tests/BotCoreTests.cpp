#include "BotTestsShared.hpp"
#include "Bot/Ask/LinePlayer.hpp"
#include "Bot/Run/Runner.hpp"
#include "Bot/Planner/Explain.hpp"
#include "Bot/Planner/WaysAlike.hpp"
#include "Bot/Run/WayBack.hpp"
#include "Bot/Run/WayOn.hpp"
#include "Bot/Ask/Oracle.hpp"
#include "Bot/Run/Widen.hpp"
#include "Bot/Actions/Use/Go.hpp"
#include "Bot/Run/HubDoors.hpp"
#include "Bot/Planner/Order.hpp"
#include "Bot/World/LeadsOn.hpp"
#include "Bot/Run/Route.hpp"
#include "Bot/World/RoundAbout.hpp"
#include "Bot/Run/Rounds.hpp"
#include "Bot/Run/Owner.hpp"
#include "Bot/World/World.hpp"
#include "Bot/Actions/Use/PullLever.hpp"
#include "Bot/Actions/Use/Exit.hpp"
#include "Bot/Actions/Mudokons/Lead.hpp"
#include "Bot/Actions/Mudokons/WalkIn.hpp"
#include "Bot/Actions/Sligs/TakeOver.hpp"
#include "Bot/Actions/Items/Throw.hpp"
#include "Bot/World/WorldView.hpp"
#include "PsxDisplay.hpp"
#include <map>

// The core's Runner (Bot/Run/Runner.hpp) against an AskPort made of a table: what it asks, and what it does with the answers.

namespace
{
// One action: makes Rescued(7) with one line (a chant)
class DoIt final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return {};
    }
    BotCore::Facts ExpectedResult() const override
    {
        return {BotCore::Rescued(7)};
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {{BotCore::Step::Press(Bot::Btn::eChant)}};
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return "Do it";
    }
};

class TablePort : public BotCore::AskPort
{
public:
    u32 Put(const Bot::Ask& ask) override
    {
        mPuts++;
        mAsked.push_back(ask.mStarts);
        mLineLens.push_back(ask.mLine.size());
        mKeepCounts.push_back(ask.mKeeps.size());
        mMayLeave.push_back(ask.mMayLeavePath);
        if (mPassAt >= 0)
        {
            // (a start is found when it is on the ask's grid: the first start and every coarse step after it; the same Slig stops the others)
            const bool passes = ask.mStarts.mFirst <= mPassAt && mPassAt <= ask.mStarts.mLast && (mPassAt - ask.mStarts.mFirst) % ask.mStarts.mCoarse == 0;
            mAnswer.mVerdict = passes ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
            mAnswer.mNever.mType = ReliveTypes::eSlig;
            mAnswer.mNever.mKey = 5;
        }
        if (mRespond)
        {
            mRespond(ask, mAnswer);
        }
        return ++mTicket;
    }
    std::unique_ptr<BotCore::WorldView> Look() override
    {
        return mLook ? mLook() : nullptr;
    }
    bool OnlyLooks() const override
    {
        return mOnlyLooks;
    }
    u32 Frame() const override
    {
        return mFrame;
    }
    u32 mFrame = 1;
    bool mOnlyLooks = false;
    std::function<std::unique_ptr<BotCore::WorldView>()> mLook; // (the look-ahead's world, for the tests that need one)
    std::function<void(const Bot::Ask&, Bot::Answer&)> mRespond; // (the answer to an ask made from the ask itself)
    const Bot::Answer* Get(u32) override
    {
        return &mAnswer;
    }
    bool CanAsk() const override
    {
        return mCanAsk;
    }
    std::function<bool()> Live(const BotCore::Fact& fact) override
    {
        return [so = !(mLands && fact == BotCore::HeStands())]() { return so; };
    }
    bool mLands = false; // he does not stand yet
    std::function<s32()> AbeCell() override
    {
        return []() { return -1; };
    }
    u64 StopperKey(ReliveTypes, const Guid&, const Guid& tlv) override
    {
        mKeyTlv = tlv;
        return mKeyOf ? mKeyOf(tlv) : mKey;
    }
    s32 PredictionDiffs() const override
    {
        return 0;
    }
    s32 RescuedCount() override
    {
        return mRescuedCount;
    }
    void Probe(Bot::GameNote&) override
    {
    }
    s32 SwitchValue(s32 switchId) override
    {
        return mSwitches[switchId];
    }
    std::string Costs() const override
    {
        return "";
    }
    void Log(const std::string& line) override
    {
        mLogs.push_back(line);
    }
    std::vector<std::string> mLogs;
    s32 mRescuedCount = 0;
    std::map<s32, s32> mSwitches;
    int mPuts = 0;
    int mPassAt = -1;                // a start that passes (-1: the answer is the one set)
    std::vector<Bot::Starts> mAsked; // the starts of each ask
    std::vector<bool> mMayLeave;       // whether each ask let him leave the path
    std::vector<std::size_t> mKeepCounts; // the number of facts each ask kept
    std::vector<std::size_t> mLineLens; // the length of the line of each ask (which variant it was)
    u32 mTicket = 0;
    bool mCanAsk = true;
    u64 mKey = 5;
    std::function<u64(const Guid&)> mKeyOf; // (one for each stopper, for the tests with several)
    // What the runner has said, shortened, for a test that fails
    std::string Said() const
    {
        std::string said = "\n";
        for (const std::string& line : mLogs)
        {
            said += line.find("] answer") == std::string::npos ? line.substr(0, 170) + "\n" : "";
        }
        return said.substr(0, 6000);
    }
    Guid mKeyTlv; // the TLV the last stopper's key was asked with
    Bot::Answer mAnswer;
};

static bool Logged(const TablePort& port, const std::string& text)
{
    return std::any_of(port.mLogs.begin(), port.mLogs.end(), [&text](const std::string& line) { return line.find(text) != std::string::npos; });
}

// The whole log, for a test that failed
static std::string AllOf(const TablePort& port)
{
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line + "\n";
    }
    return all;
}

// An action with two variants, the second one step longer; and one that changes what stops it
class DoTwoWays final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return {};
    }
    BotCore::Facts ExpectedResult() const override
    {
        return {BotCore::Rescued(7)};
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {{BotCore::Step::Press(Bot::Btn::eChant)}, {BotCore::Step::Press(Bot::Btn::eChant), BotCore::Step::Press(Bot::Btn::eChant)}};
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return "Do two ways";
    }
};

class ChangesTheStopper final : public BotCore::Action
{
public:
    explicit ChangesTheStopper(const Guid& stopper) : mStopper(stopper) {}
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return {};
    }
    BotCore::Facts ExpectedResult() const override
    {
        return {BotCore::Changed(BotCore::NumberOfGuid(mStopper))};
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {{BotCore::Step::Press(Bot::Btn::eChant)}};
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return "Pull the lever";
    }

private:
    Guid mStopper;
};

// A lever: the switch is turned, and the line waits at its end for what the lever sets going
class TurnsAndWaits final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::SwitchIs(30, 1)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {{BotCore::Step::Press(Bot::Btn::eAction), BotCore::Step::Until(BotCore::SwitchIs(30, 1)), BotCore::Step::Until(BotCore::Rescued(9))}};
    }
    s32 Cost(const Bot::NavGraph&) const override { return 10; }
    std::string Text() const override { return "Turn and wait"; }
};

struct Scene final
{
    Bot::NavGraph mMap;
    TablePort mPort;
    BotCore::PossibleActions mOffers;
    BotCore::Runner mRunner{mPort, mOffers, [](const BotCore::WorldView&, BotCore::PossibleActions& offers) { offers.Add<DoIt>(); }};
    BotCore::Facts mGoal{BotCore::Rescued(7)};
    Scene()
    {
        const BotCore::WorldView view(mMap);
        mRunner.Begin(view, mGoal);
    }
};
} // namespace

// A door that waits for four wheels, and of each it is known what it wants: where the search for all of it gives up, the wheel that is had for the least is a plan. Not the way to
// the door, which is had at once, and nothing when the goal has only one need
TEST(BotGoap, APartOfTheGoalIsThePlanWhereTheWholeIsTooWide)
{
    std::vector<Bot::Goap::Action> actions(6);
    const auto lasts = [](const Bot::Goap::Fact& fact) { return fact.mKey != 9; };
    actions[0].mPre = {{1, 1}, {2, 1}, {3, 1}, {9, 1}};
    actions[0].mEffects = {{10, 1}};
    for (u32 wheel = 1; wheel <= 3; wheel++)
    {
        actions[wheel].mEffects = {{wheel, 1}};
        actions[wheel].mCost = wheel == 2 ? 3 : 7;
    }
    actions[4].mEffects = {{9, 1}};
    actions[5].mPre = {{10, 1}};
    actions[5].mEffects = {{11, 1}};
    std::vector<Bot::Goap::Fact> part;
    const Bot::Goap::Plan plan = Bot::Goap::Planner::FindAPart(Bot::Goap::State(), {{11, 1}}, actions, lasts, part);
    ASSERT_TRUE(plan.mFound);
    EXPECT_EQ(plan.mSteps, std::vector<s32>{2});
    ASSERT_EQ(part.size(), 1u);
    EXPECT_EQ(part[0].mKey, 2u);
    EXPECT_FALSE(Bot::Goap::Planner::FindAPart(Bot::Goap::State(), {{1, 1}}, actions, lasts, part).mFound);
}

TEST(BotCoreRunner, WhenTheGameCanNotBeAskedHeStandsAndAsksAgainNextTurn)
{
    Scene scene;
    scene.mPort.mCanAsk = false;
    const BotCore::WorldView view(scene.mMap);
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eAsking);
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eAsking);
    EXPECT_EQ(scene.mPort.mPuts, 0);
    EXPECT_EQ(scene.mRunner.Count().mCantAsk, 2);
    scene.mPort.mCanAsk = true;
    scene.mRunner.Step(view);
    EXPECT_EQ(scene.mPort.mPuts, 1);
}

// The cheapest action has no line from where he stands: he plans again. The game gets a turn for that, but not while he lands on the floor of one that hunts, where there is something to run on to
class HasNoLine final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Rescued(7)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {}; }
    s32 Cost(const Bot::NavGraph&) const override { return 1; }
    std::string Text() const override { return "Has no line"; }
};

TEST(BotCoreRunner, LandingBesideAHunterHePlansAgainInTheSameTurn)
{
    Bot::NavInput in;
    in.mPath = 5;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 260, 610, 260, 0), Line(250, 160, 610, 160, 0)};
    Bot::NavGraph map;
    map.Build(in);
    struct Case final
    {
        bool mHere;
        bool mLands;
        bool mPlate;
    };
    for (const auto& [here, lands, plate] : {Case{true, true, true}, Case{true, false, true}, Case{false, true, true}, Case{true, true, false}})
    {
        TablePort port;
        port.mLands = lands;
        BotCore::PossibleActions offers;
        BotCore::Runner runner{port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& all) { all.Add<HasNoLine>(), all.Add<DoIt>(); }};
        Bot::AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mMove = Bot::Move::eIdle;
        abe.mPath = in.mPath;
        abe.mX = 300;
        abe.mY = 260;
        BotCore::WorldView view(Bot::World(), abe, map);
        BotCore::Hunter slog;
        slog.mId = 4;
        slog.mAsleep = true;
        slog.mCell = map.NodeAt(500, here ? 260 : 160, false); // (his floor, or the one over it)
        view.Add(slog);
        plate ? view.AddStep(BotCore::Lever()) : void();
        runner.Begin(view, {BotCore::Rescued(7)});
        EXPECT_EQ(runner.Step(view), BotCore::Turn::eAsking);
        EXPECT_EQ(port.mPuts, here && lands && plate ? 1 : 0);
        runner.Step(view);
        EXPECT_GE(port.mPuts, 1);
    }
}

// The first failed try's trace is in the log, and the first of each other kind of stop and of thing that did it too (he died in a later try: what he did there is
// seen), each once a step of the plan
TEST(BotCoreRunner, TheFirstTryOfEachKindOfStopIsTracedOnce)
{
    Scene scene;
    Bot::Answer& answer = scene.mPort.mAnswer;
    answer.mVerdict = Bot::Verdict::eNoWay;
    Bot::Answer::TraceRow waited;
    waited.mX = 100;
    Bot::Answer::TraceRow died;
    died.mX = 200;
    died.mStart = 8;
    answer.mTrace = {waited};
    answer.mKindTraces = {{Bot::StopKind::eFactNotTrue, ReliveTypes::eNone, {waited}}, {Bot::StopKind::eAbeDead, ReliveTypes::eNone, {died}}, {Bot::StopKind::eAbeDead, ReliveTypes::eFlyingSlig, {died}}};
    const BotCore::WorldView view(scene.mMap);
    scene.mRunner.Step(view); // put
    scene.mRunner.Step(view); // the answer
    scene.mRunner.Step(view); // put
    scene.mRunner.Step(view); // the same answer once more
    const auto count = [&scene](const std::string& text) {
        return std::count_if(scene.mPort.mLogs.begin(), scene.mPort.mLogs.end(), [&text](const std::string& line) { return line.find(text) != std::string::npos; });
    };
    EXPECT_EQ(count("[core] try trace start 0 "), 1);
    EXPECT_EQ(count("[core] kind try (Abe dead) trace start 8 "), 1);
    EXPECT_EQ(count("[core] kind try (Abe dead by eFlyingSlig) trace start 8 "), 1); // (what killed him is another kind of stop)
    EXPECT_EQ(count("kind try (a wait ran out)"), 0); // (the first failed try itself)
}

// (a Slig rides down the lift the lever sets going and has him at the lever: the pull and the way off the ledge are one)
TEST(BotCoreRunner, ASwitchWhoseLastWaitIsTheEndOfHimIsAskedWithoutItAndTheWayOnFromThatMoment)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<TurnsAndWaits>(); });
    const BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::SwitchIs(30, 1)});
    std::vector<Bot::Ask> asks;
    port.mRespond = [&asks](const Bot::Ask& ask, Bot::Answer& answer) {
        asks.push_back(ask);
        Bot::Answer::Stop died;
        died.mKind = Bot::StopKind::eAbeDead;
        died.mPrim = static_cast<s32>(ask.mLine.size()) - 1;
        answer.mVerdict = Bot::Verdict::eNoWay;
        answer.mStops = {died};
    };
    runner.Step(view); // put
    runner.Step(view); // the answer, and it is put again
    ASSERT_EQ(asks.size(), 2u);
    EXPECT_EQ(asks[1].mLine.size() + 1, asks[0].mLine.size());
    EXPECT_NE(asks[0].mSafeAfter, 0);
    EXPECT_EQ(asks[1].mSafeAfter, 0); // (he does not stay)
    EXPECT_TRUE(asks[1].mThenAtGoal);
    EXPECT_TRUE(asks[1].mMakeThen != nullptr);
    runner.Step(view); // the same end without the wait: nothing is cut twice
    ASSERT_EQ(asks.size(), 3u);
    EXPECT_EQ(asks[2].mLine.size(), asks[1].mLine.size());
}

// (he can not stay at the lever, and nothing that is wanted has a way from there: that is no "he only has no plan yet". Nothing is played, and who ends him is named)
TEST(BotCoreRunner, ASwitchWhoseLastWaitIsTheEndOfHimIsNotTurnedWhenNothingHasAWayFromThatMoment)
{
    Bot::NavGraph map;
    TablePort port;
    port.mLook = [&map]() { return std::make_unique<BotCore::WorldView>(map); };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<TurnsAndWaits>(); });
    const BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::SwitchIs(30, 1)});
    s32 played = 0;
    port.mRespond = [&played](const Bot::Ask& ask, Bot::Answer& answer) {
        if (!ask.mThenAtGoal)
        {
            Bot::Answer::Stop died;
            died.mKind = Bot::StopKind::eAbeDead;
            died.mBy = ReliveTypes::eRockSpawner;
            died.mPrim = static_cast<s32>(ask.mLine.size()) - 1;
            answer.mVerdict = Bot::Verdict::eNoWay;
            answer.mStops = {died};
            return;
        }
        // (as the Oracle has it: the line passes, and there is nothing to ask from its end)
        answer.mVerdict = Bot::Verdict::ePass;
        const bool then = ask.mMakeThen && ask.mMakeThen(nullptr);
        if (!then && ask.mOnlyWithThen)
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
        }
        played += !then && !ask.mOnlyWithThen ? 1 : 0;
    };
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (s32 i = 0; i < 60 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    EXPECT_EQ(played, 0);
    ASSERT_EQ(runner.Nevers().size(), 1u);
    ASSERT_FALSE(runner.Nevers()[0].mStoppers.empty());
    EXPECT_EQ(runner.Nevers()[0].mStoppers[0].mType, ReliveTypes::eRockSpawner);
}

// A ring: the switch is turned by the one key that is held, and the line has no wait after it
class TurnsAtOnce final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::SwitchIs(30, 1)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {{BotCore::Step::HoldUntil(Bot::Btn::eUp, BotCore::SwitchIs(30, 1))}}; }
    s32 Cost(const Bot::NavGraph&) const override { return 10; }
    std::string Text() const override { return "Turn at once"; }
};

// (the ring wakes a Slog that has him where he comes down: the turns he is to stay unhurt after the line are its wait, and the line itself is left whole)
TEST(BotCoreRunner, ASwitchWithNoWaitWhoseStayIsTheEndOfHimIsAskedWithoutTheStayAndTheWayOnFromThatMoment)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<TurnsAtOnce>(); });
    const BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::SwitchIs(30, 1)});
    std::vector<Bot::Ask> asks;
    port.mRespond = [&asks](const Bot::Ask& ask, Bot::Answer& answer) {
        asks.push_back(ask);
        Bot::Answer::Stop died;
        died.mKind = Bot::StopKind::eAbeDead;
        died.mPrim = static_cast<s32>(ask.mLine.size()); // (after the line's last step)
        answer.mVerdict = Bot::Verdict::eNoWay;
        answer.mStops = {died};
    };
    runner.Step(view); // put
    runner.Step(view); // the answer, and it is put again
    ASSERT_EQ(asks.size(), 2u);
    EXPECT_EQ(asks[1].mLine.size(), asks[0].mLine.size());
    EXPECT_NE(asks[0].mSafeAfter, 0);
    EXPECT_EQ(asks[1].mSafeAfter, 0);
    EXPECT_TRUE(asks[1].mThenAtGoal);
    EXPECT_TRUE(asks[1].mMakeThen != nullptr);
}

// (what is no switch is not for good: a wait at its end is its own matter; and a stop elsewhere in the line is not the wait's)
TEST(BotCoreRunner, OnlyADeathInTheLastWaitOfASwitchCutsTheWait)
{
    Scene scene;
    std::vector<std::size_t> lens;
    scene.mPort.mRespond = [&lens](const Bot::Ask& ask, Bot::Answer& answer) {
        lens.push_back(ask.mLine.size());
        Bot::Answer::Stop died;
        died.mKind = Bot::StopKind::eAbeDead;
        died.mPrim = static_cast<s32>(ask.mLine.size()) - 1;
        answer.mVerdict = Bot::Verdict::eNoWay;
        answer.mStops = {died};
    };
    const BotCore::WorldView view(scene.mMap);
    scene.mRunner.Step(view);
    scene.mRunner.Step(view);
    ASSERT_GE(lens.size(), 2u);
    EXPECT_EQ(lens[1], lens[0]);
}

TEST(BotCoreRunner, APassedLineIsDoneOnceTheGameShowsItsChanges)
{
    Scene scene;
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::ePass;
    BotCore::WorldView view(scene.mMap);
    scene.mRunner.Step(view); // put
    scene.mRunner.Step(view); // the answer
    view.SetTrue(BotCore::Rescued(7));
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eDone);
}

TEST(BotCoreRunner, AWayThatDoesNotLeaveThePathMayNotLeaveIt)
{
    Scene scene;
    BotCore::WorldView view(scene.mMap);
    scene.mRunner.Step(view);
    ASSERT_EQ(scene.mPort.mMayLeave.size(), 1u);
    EXPECT_FALSE(scene.mPort.mMayLeave[0]);
}

TEST(BotCoreRunner, ChangesAlreadyTrueAreSkippedWithoutAsking)
{
    Scene scene;
    BotCore::WorldView view(scene.mMap);
    view.SetTrue(BotCore::Rescued(7));
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eDone);
    EXPECT_EQ(scene.mPort.mPuts, 0);
}

TEST(BotCoreRunner, ANeverBecomesANeedNothingMakesAndTheEndIsStuckNamingTheAction)
{
    Scene scene;
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    scene.mPort.mAnswer.mNever.mType = ReliveTypes::eSlig;
    scene.mPort.mAnswer.mNever.mKey = 5;
    const BotCore::WorldView view(scene.mMap);
    for (int i = 0; i < 20 && scene.mRunner.Count().mNevers == 0; i++)
    {
        scene.mRunner.Step(view); // a put, then its answer, in each stage
    }
    EXPECT_EQ(scene.mPort.mPuts, BotCore::Widen::Stages());
    EXPECT_EQ(scene.mRunner.Count().mNevers, 1);
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eStuck);
    EXPECT_NE(scene.mRunner.Why().find("Do it"), std::string::npos);
}

TEST(BotCoreRunner, ANeverIsOverWhenTheStoppersKeyHasChanged)
{
    Scene scene;
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    scene.mPort.mAnswer.mNever.mType = ReliveTypes::eSlig;
    scene.mPort.mAnswer.mNever.mKey = 5;
    const BotCore::WorldView view(scene.mMap);
    for (int i = 0; i < 20 && scene.mRunner.Count().mNevers == 0; i++)
    {
        scene.mRunner.Step(view);
    }
    const int before = scene.mPort.mPuts;
    scene.mPort.mKey = 6; // the stopper moved
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eAsking);
    EXPECT_EQ(scene.mPort.mPuts, before + 1);
}

// A stopper named while its screen was not loaded has no object (key 0); the object the game makes of it when he comes there is no change of it
TEST(BotCoreRunner, AStoppersObjectComingIntoBeingDoesNotEndTheNever)
{
    Scene scene;
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    scene.mPort.mAnswer.mNever.mType = ReliveTypes::eSlig;
    scene.mPort.mAnswer.mNever.mKey = 0;
    scene.mPort.mAnswer.mNever.mFirstTried = 0; // (its own starts were tried)
    scene.mPort.mKey = 0;
    const BotCore::WorldView view(scene.mMap);
    for (int i = 0; i < 20 && scene.mRunner.Count().mNevers == 0; i++)
    {
        scene.mRunner.Step(view);
    }
    const int before = scene.mPort.mPuts;
    scene.mPort.mKey = 6; // its screen is loaded: there it is
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eStuck);
    EXPECT_EQ(scene.mPort.mPuts, before);
    scene.mPort.mKey = 7; // and now it has changed
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eAsking);
    EXPECT_EQ(scene.mPort.mPuts, before + 1);
}

// But a never without a start of its own (it came of a look at what would follow, from far off) ends when its stopper comes in sight
TEST(BotCoreRunner, ANeverSaidFromFarOffEndsWhenItsStopperComesInSight)
{
    Scene scene;
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    scene.mPort.mAnswer.mNever.mType = ReliveTypes::eSlig;
    scene.mPort.mAnswer.mNever.mKey = 0;
    scene.mPort.mKey = 0;
    const BotCore::WorldView view(scene.mMap);
    for (int i = 0; i < 20 && scene.mRunner.Count().mNevers == 0; i++)
    {
        scene.mRunner.Step(view);
    }
    scene.mPort.mKey = 6; // its screen is loaded: there it is
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eAsking);
}

// (the game's object of a Slig that was blown up is gone: only its TLV says that it is dead, so the key is asked with it, whichever answer named the stopper)
TEST(BotCoreRunner, AStoppersKeyIsAskedWithItsTlv)
{
    Scene scene;
    Bot::Answer::Stop stop;
    stop.mKind = Bot::StopKind::eAbeDead;
    stop.mBy = ReliveTypes::eSlig;
    stop.mById = Guid::NewGuid();
    stop.mByTlv = Guid::NewGuid();
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    scene.mPort.mAnswer.mStops = {stop};
    const BotCore::WorldView view(scene.mMap);
    for (int i = 0; i < 20 && scene.mRunner.Count().mNevers == 0; i++)
    {
        scene.mRunner.Step(view);
    }
    EXPECT_EQ(scene.mRunner.Count().mNevers, 1);
    EXPECT_EQ(scene.mPort.mKeyTlv, stop.mByTlv);
}

// Feeds one creature (a turning away), and what ends something: both stopped by that creature
class FeedsIt final : public BotCore::Action
{
public:
    explicit FeedsIt(const Guid& it) : mIt(it) {}
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Changed(BotCore::NumberOfGuid(mIt))}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {{BotCore::Step::Press(Bot::Btn::eChant)}}; }
    s32 Cost(const Bot::NavGraph&) const override { return 100; }
    std::string Text() const override { return "Feed it"; }
    u32 TurnsAway() const override { return BotCore::NumberOfGuid(mIt); }

private:
    Guid mIt;
};

class EndsAnother final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Dead(9), BotCore::Rescued(8)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {{BotCore::Step::Press(Bot::Btn::eChant)}}; }
    s32 Cost(const Bot::NavGraph&) const override { return 100; }
    std::string Text() const override { return "End another"; }
};

// To pull the lever he has to be there with meat. To go to another place ends his being where he is: that alone is no help, nor is what has only that place as its use
TEST(BotCorePlan, WhatOnlyUndoesAFactIsNotLookedAt)
{
    static const u32 kHere = 1;
    static const u32 kElsewhere = 2;
    static const u32 kMeat = 3;
    static const u32 kPulled = 4;
    static const u32 kLed = 5;
    static const u32 kStones = 6;
    static const u32 kGone = 7;
    const auto action = [](const char* name, const std::vector<Bot::Goap::Fact>& needs, const std::vector<Bot::Goap::Fact>& gives) {
        Bot::Goap::Action a;
        a.mName = name;
        a.mPre = needs;
        a.mEffects = gives;
        a.mCost = 100;
        return a;
    };
    std::vector<Bot::Goap::Action> actions = {
        action("go to the lever", {}, {{kHere, 1}, {kElsewhere, 0}}),
        action("go to the portal", {}, {{kElsewhere, 1}, {kHere, 0}}),
        action("lead one there", {{kElsewhere, 1}}, {{kLed, 1}, {kHere, 0}}),
        action("take meat", {}, {{kMeat, 1}}),
        action("pull", {{kHere, 1}, {kMeat, 1}, {kGone, 1}}, {{kPulled, 1}}),
        action("fill up", {}, {{kStones, 3}}),
        action("throw", {}, {{kGone, 1}}),
    };
    actions.back().mSpend = {kStones, 2};
    EXPECT_EQ(Bot::Goap::Planner::Relevant({{kPulled, 1}}, actions), (std::vector<bool>{true, false, false, true, true, true, true}));
    const Bot::Goap::Plan plan = Bot::Goap::Planner::Find(Bot::Goap::State(), {{kPulled, 1}}, actions);
    EXPECT_TRUE(plan.mFound);
    EXPECT_EQ(plan.mCost, 500);
    // (wanted is that he is NOT there: then going elsewhere is the help)
    EXPECT_EQ(Bot::Goap::Planner::Relevant({{kHere, 0}}, actions), (std::vector<bool>{false, true, true, false, false, false, false}));
}

// A creature that was turned away kTurnedAwayInVain times and is in his way again is turned away once more only for an action that ends something (the
// ball, which needs it fed first), not to get past it yet again; before that for either
TEST(BotCorePlan, ACreatureTurnedAwayInVainIsTurnedAwayAgainOnlyForWhatEndsSomething)
{
    Bot::NavGraph map;
    const BotCore::WorldView view(map);
    const Guid it = Guid::NewGuid();
    BotCore::PossibleActions offers;
    offers.Add<DoIt>();
    offers.Add<EndsAnother>();
    offers.Add<FeedsIt>(it);
    const auto stoppedByIt = [&it](const std::string& action) {
        BotCore::Never never;
        never.mAction = action;
        BotCore::Never::Stopper stopper;
        stopper.mType = ReliveTypes::eParamite;
        stopper.mGuid = it;
        stopper.mTlv = it;
        never.mStoppers.push_back(stopper);
        never.mStopperId = BotCore::NumberOfGuid(it);
        return never;
    };
    const std::vector<BotCore::Never> nevers = {stoppedByIt("Do it"), stoppedByIt("End another")};
    offers.SetTurnedAway({{BotCore::NumberOfGuid(it), BotCore::kTurnedAwayInVain - 1}});
    EXPECT_TRUE(BotCore::Plan().Make(view, {BotCore::Rescued(7)}, offers, nevers).mFound);
    EXPECT_TRUE(BotCore::Plan().Make(view, {BotCore::Rescued(8)}, offers, nevers).mFound);
    offers.SetTurnedAway({{BotCore::NumberOfGuid(it), BotCore::kTurnedAwayInVain}});
    EXPECT_FALSE(BotCore::Plan().Make(view, {BotCore::Rescued(7)}, offers, nevers).mFound);
    const Bot::Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::Rescued(8)}, offers, nevers);
    ASSERT_TRUE(plan.mFound);
    ASSERT_EQ(plan.mSteps.size(), 2u);
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[0])]->Text(), "Feed it");
    EXPECT_EQ(plan.mCost, (100 << BotCore::kTurnedAwayInVain) + 100); // (and dearer each time)
    offers.SetTurnedAway({{BotCore::NumberOfGuid(it), BotCore::kTurnedAwayMost}});
    EXPECT_FALSE(BotCore::Plan().Make(view, {BotCore::Rescued(8)}, offers, nevers).mFound); // (and that has an end too)
}

// Waits for nothing to be out before it does its thing
class WaitsForNoneOut final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Rescued(7)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {{BotCore::Step::Until(BotCore::Thrown(BotCore::Throwing::eGiven, false), 5), BotCore::Step::Press(Bot::Btn::eChant)}}; }
    s32 Cost(const Bot::NavGraph&) const override { return 100; }
    std::string Text() const override { return "Take it"; }
};

// A never that nothing earned but a wait for a fact (no creature is named) is over when that fact holds: until then nothing is asked, then the action is
// asked again. One that a creature earned does not hang on the wait
TEST(BotCoreRunner, ANeverEarnedByAWaitIsOverWhenTheFactItWaitedForHolds)
{
    for (const bool byACreature : {false, true})
    {
        Bot::NavGraph map;
        TablePort port;
        port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eFactNotTrue;
        if (byACreature)
        {
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eParamite;
        }
        port.mAnswer.mStops = {stop};
        port.mAnswer.mNever.mKey = port.mKey; // (what is named as its stopper does not change)
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<WaitsForNoneOut>(); });
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::Thrown(BotCore::Throwing::eGiven)); // (a piece is out)
        runner.Begin(view, {BotCore::Rescued(7)});
        for (int i = 0; i < 60 && runner.Count().mNevers == 0; i++)
        {
            runner.Step(view);
        }
        ASSERT_EQ(runner.Count().mNevers, 1);
        int before = port.mPuts;
        runner.Step(view);
        EXPECT_EQ(port.mPuts, before); // (it holds while the piece is out)
        view.SetFalse(BotCore::Thrown(BotCore::Throwing::eGiven));
        before = port.mPuts;
        runner.Step(view);
        runner.Step(view);
        EXPECT_EQ(port.mPuts > before, !byACreature);
    }
}

// Feeds or draws off a creature, which is alive and at large after it
class TurnsItAway final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Changed(77)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {{BotCore::Step::Press(Bot::Btn::eChant)}}; }
    s32 Cost(const Bot::NavGraph&) const override { return 100; }
    std::string Text() const override { return "Feed it"; }
    u32 TurnsAway() const override { return 77; }
};

// Each time a creature has been turned away on a path the price of doing it again doubles; after kTurnedAwayMost times it is no offer, and the search says
// that nothing makes what it was for. The count goes on to the Runner of the next goal, in another world of the path too
TEST(BotCoreRunner, TurningACreatureAwayIsDearerEachTimeAndComesToAnEnd)
{
    Bot::NavGraph map;
    TablePort port;
    port.mPassAt = 0;
    BotCore::PossibleActions offers;
    const auto find = [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<TurnsItAway>(); };
    BotCore::Runner runner(port, offers, find);
    const BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::Changed(77)}); // (never true in this view: it is planned again each time it is done)
    BotCore::Turn turn = BotCore::Turn::eAsking;
    std::vector<std::string> plans;
    for (int i = 0; i < 400 && turn != BotCore::Turn::eStuck; i++)
    {
        turn = runner.Step(view);
        plans.clear();
        std::copy_if(port.mLogs.begin(), port.mLogs.end(), std::back_inserter(plans), [](const std::string& l) { return l.find("plan: Feed it") != std::string::npos; });
        if (plans.size() == 2 && offers.All().size() == 1 && port.mLogs.back().find("turned away 2 times") != std::string::npos)
        {
            const std::size_t before = port.mLogs.size();
            BotCore::Runner next(port, offers, find);
            next.TakeLearnedFrom(runner, false);
            next.Begin(view, {BotCore::Changed(77)});
            next.Step(view);
            const bool dear = std::any_of(port.mLogs.begin() + static_cast<std::ptrdiff_t>(before), port.mLogs.end(), [](const std::string& l) { return l.find("cost 400)") != std::string::npos; });
            EXPECT_TRUE(dear);
            port.mLogs.resize(before - 1); // (seen once)
        }
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    EXPECT_NE(runner.Why().find("Changed(77)=1: no action makes it"), std::string::npos) << runner.Why();
    // (what it was for here ends nothing: after kTurnedAwayInVain times it is no more turned away for it)
    ASSERT_EQ(plans.size(), static_cast<std::size_t>(BotCore::kTurnedAwayInVain));
    EXPECT_NE(plans[0].find("cost 100)"), std::string::npos);
    EXPECT_NE(plans[1].find("cost 200)"), std::string::npos);
    EXPECT_NE(plans[2].find("cost 400)"), std::string::npos);
}

TEST(BotCoreRunner, WithNoPlanTheSentenceWalksBackFromTheGoalToWhatNothingMakes)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions&) {});
    BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::Rescued(7)});
    EXPECT_EQ(runner.Step(view), BotCore::Turn::eStuck);
    EXPECT_NE(runner.Why().find("Rescued(7)=1: no action makes it"), std::string::npos) << runner.Why();
}

TEST(BotCoreRunner, WhenNothingPassesTheStartsWidenFromWhereTheLastEndedAndOnlyThePassingOneIsWaitedFor)
{
    Scene scene;
    scene.mPort.mPassAt = 209; // he has to wait 209 frames: the Slig is gone then
    BotCore::WorldView view(scene.mMap);
    for (int i = 0; i < 20 && scene.mPort.mAsked.size() < 4; i++)
    {
        scene.mRunner.Step(view);
    }
    ASSERT_EQ(scene.mPort.mAsked.size(), 4u);
    EXPECT_EQ(scene.mPort.mAsked[0].mFirst, 0);
    EXPECT_EQ(scene.mPort.mAsked[0].mLast, 40);
    EXPECT_EQ(scene.mPort.mAsked[1].mFirst, 41);
    EXPECT_EQ(scene.mPort.mAsked[1].mLast, 80);
    EXPECT_EQ(scene.mPort.mAsked[2].mFirst, 81);
    EXPECT_EQ(scene.mPort.mAsked[3].mFirst, 161);
    EXPECT_LE(scene.mPort.mAsked[3].mFirst, 209);
    EXPECT_GE(scene.mPort.mAsked[3].mLast, 209);
    scene.mRunner.Step(view); // the pass of the fourth
    view.SetTrue(BotCore::Rescued(7));
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eDone);
    EXPECT_EQ(scene.mRunner.Count().mNevers, 0);
}

// Runs the scene until it is done or has a never; the number of asks made
static int RunToTheEnd(Scene& scene, BotCore::WorldView& view)
{
    for (int i = 0; i < 40 && scene.mRunner.Count().mNevers == 0; i++)
    {
        scene.mRunner.Step(view);
        if (scene.mPort.mAnswer.mVerdict == Bot::Verdict::ePass && scene.mPort.mTicket > 0 && scene.mRunner.Count().mAsks == scene.mPort.mPuts)
        {
            view.SetTrue(BotCore::Rescued(7));
        }
    }
    return scene.mPort.mPuts;
}

TEST(BotCoreRunner, ALoneStartThatPassesOnTheGridIsFoundEvenWhenTheSameSligStopsTheOthersAround)
{
    Scene scene;
    scene.mPort.mPassAt = 353; // 321, 337, 369, 385 are stopped by the Slig
    BotCore::WorldView view(scene.mMap);
    RunToTheEnd(scene, view);
    EXPECT_EQ(scene.mRunner.Count().mNevers, 0);
    EXPECT_EQ(scene.mPort.mAsked.back().mFirst, 321);
}

TEST(BotCoreRunner, AStartTheGridNeverLooksAtGivesANeverOnlyAfterTheLastStage)
{
    Scene scene;
    scene.mPort.mPassAt = 420; // between the starts of the grid at 16 and at 8
    BotCore::WorldView view(scene.mMap);
    EXPECT_EQ(RunToTheEnd(scene, view), BotCore::Widen::Stages());
    EXPECT_EQ(scene.mRunner.Count().mNevers, 1);
    EXPECT_EQ(scene.mPort.mAsked.back().mCoarse, 7); // the last widths once more, at every 7th start (an odd number: 128 turns round has other places for each)
}

TEST(BotCoreRunner, EveryStartStoppedBeforeTheLineBeganIsTheActionsFaultAndWideningStops)
{
    Scene scene;
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    for (int start = 0; start < 5; start++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = start * 8;
        stop.mKind = Bot::StopKind::ePilotFailed;
        stop.mFrame = 0;
        stop.mPrim = -1;
        scene.mPort.mAnswer.mStops.push_back(stop);
        scene.mPort.mAnswer.mTried.push_back({start * 8, false});
    }
    const BotCore::WorldView view(scene.mMap);
    scene.mRunner.Step(view); // put
    scene.mRunner.Step(view); // the answer
    EXPECT_EQ(scene.mRunner.Step(view), BotCore::Turn::eStuck);
    EXPECT_EQ(scene.mPort.mPuts, 1);
    EXPECT_NE(scene.mRunner.Why().find("FAULT"), std::string::npos);
}

TEST(BotCoreRunner, AKeptFactBrokenByTheGameIsNeverTheActionsFault)
{
    Scene scene;
    scene.mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    for (int start = 0; start < 5; start++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = start * 8;
        stop.mKind = Bot::StopKind::eKeepBroken;
        stop.mFrame = 0;
        stop.mPrim = -1;
        scene.mPort.mAnswer.mStops.push_back(stop);
        scene.mPort.mAnswer.mTried.push_back({start * 8, false});
    }
    const BotCore::WorldView view(scene.mMap);
    scene.mRunner.Step(view); // put
    EXPECT_NE(scene.mRunner.Step(view), BotCore::Turn::eStuck); // the answer: the next width is asked in the same turn
    EXPECT_EQ(scene.mPort.mPuts, 2);
}

TEST(BotCoreRunner, EveryStartStoppedInTheSameStepTheSameTurnsAfterItsStartIsTheActionsFault)
{
    Bot::Answer answer;
    answer.mVerdict = Bot::Verdict::eNoWay;
    for (int start = 0; start < 4; start++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = start * 8;
        stop.mKind = Bot::StopKind::eKeepBroken;
        stop.mFrame = start * 8 + 208; // 208 turns after the start, whatever the start
        stop.mPrim = 4;
        answer.mStops.push_back(stop);
        answer.mTried.push_back({start * 8, false});
    }
    EXPECT_TRUE(BotCore::Widen::IsFault(answer));
    answer.mStops[2].mFrame += 5; // one later: a matter of timing after all
    EXPECT_FALSE(BotCore::Widen::IsFault(answer));
}

// The first start came while he was still ending a chant: its line began five turns later than the others'. It is the same miss all the same
TEST(BotCoreRunner, TheFirstStartMayBeginAFewTurnsLaterAndTheStartsAreStillAlike)
{
    Bot::Answer answer;
    answer.mVerdict = Bot::Verdict::eNoWay;
    for (int start = 0; start < 6; start++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = start * 8;
        stop.mKind = Bot::StopKind::eGoalNotReached;
        stop.mFrame = start * 8 + (start == 0 ? 130 : 125);
        stop.mPrim = 4;
        answer.mStops.push_back(stop);
        answer.mTried.push_back({start * 8, false});
    }
    EXPECT_TRUE(BotCore::Widen::IsFault(answer));
    answer.mStops[0].mFrame += 8; // more than a step between the starts: a matter of timing
    EXPECT_FALSE(BotCore::Widen::IsFault(answer));
}

// Round nine: a Slig on its beat shot him 60 turns after each of the first starts; that was taken for a fault and he never waited for the gap
TEST(BotCoreRunner, ASligThatShootsHimTheSameTurnsAfterEveryStartIsNoFault)
{
    Bot::Answer answer;
    answer.mVerdict = Bot::Verdict::eNoWay;
    for (int start = 0; start < 6; start++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = start * 8;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mFrame = start * 8 + 60;
        stop.mPrim = 1;
        answer.mStops.push_back(stop);
        answer.mTried.push_back({start * 8, false});
    }
    EXPECT_FALSE(BotCore::Widen::IsFault(answer));
}

static Bot::Answer FaultAnswer()
{
    Bot::Answer answer;
    answer.mVerdict = Bot::Verdict::eNoWay;
    for (int start = 0; start < 4; start++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = start * 8;
        stop.mKind = Bot::StopKind::ePilotFailed;
        stop.mFrame = 0;
        stop.mPrim = -1;
        answer.mStops.push_back(stop);
        answer.mTried.push_back({start * 8, false});
    }
    return answer;
}

// An action with many ways that all begin alike, which counts how often its lines are made
class DoManyWays final : public BotCore::Action
{
public:
    DoManyWays(std::size_t ways, s32* made) : mWays(ways), mMade(made) {}
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Rescued(7)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        ++*mMade;
        BotCore::Lines lines;
        for (std::size_t way = 0; way < mWays; way++)
        {
            lines.push_back(BotCore::Line(2 + way, BotCore::Step::Press(Bot::Btn::eChant)));
        }
        return lines;
    }
    s32 Cost(const Bot::NavGraph&) const override { return 10; }
    std::string Text() const override { return "Do many ways"; }
    bool LinesAreOfTheViewAlone() const override { return true; }

private:
    std::size_t mWays;
    s32* mMade;
};

// The first way failed at its first step, and every other way begins with that step: they are passed over without an ask. The lines are made once for all of them, not
// once more for each (Paramonia's path 8: with some hundred ways a single answer took minutes, and nothing was written meanwhile)
TEST(BotCoreRunner, TheLinesAreMadeOnceForAllTheWaysThatArePassedOver)
{
    const auto madeForTheAnswer = [](std::size_t ways, std::size_t& asked) {
        Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        s32 made = 0;
        BotCore::Runner runner(port, offers, [ways, &made](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<DoManyWays>(ways, &made); });
        const BotCore::WorldView view(map);
        runner.Begin(view, {BotCore::Rescued(7)});
        port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
        for (int start = 0; start < 4; start++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = start * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eSlig;
            stop.mFrame = 3 + start;
            stop.mPrim = 0;
            port.mAnswer.mStops.push_back(stop);
            port.mAnswer.mTried.push_back({start * 8, false});
        }
        runner.Step(view); // asks the first way
        const s32 before = made;
        const s32 same = runner.Count().mSame;
        runner.Step(view); // its answer: the other ways begin as the one that failed
        asked = static_cast<std::size_t>(runner.Count().mSame - same);
        return made - before;
    };
    std::size_t fewPassed = 0;
    std::size_t manyPassed = 0;
    const s32 few = madeForTheAnswer(4, fewPassed);
    const s32 many = madeForTheAnswer(40, manyPassed);
    EXPECT_EQ(fewPassed, 3u);
    EXPECT_EQ(manyPassed, 39u);
    EXPECT_EQ(many, few) << "the lines were made " << many << " times for 40 ways and " << few << " times for 4";
    EXPECT_LE(few, 2) << "one answer: the lines are made once, and once more when the answer has taught the view something";
}

// The lines that are kept are of one view as the Runner has taught it: made anew when a dear edge is taught, for another view, and after the turn
TEST(BotCoreRunner, TheLinesKeptAreMadeAnewWhenWhatTheViewWasTaughtChangesAndForAnotherView)
{
    Bot::NavGraph map;
    s32 made = 0;
    const DoManyWays action(3, &made);
    const BotCore::WorldView view(map);
    const BotCore::WorldView other(map);
    BotCore::LinesOnce once;
    once.Of(action, view);
    once.Of(action, view);
    EXPECT_EQ(made, 2); // (no turn is under way: nothing is kept)
    {
        const BotCore::LinesOnce::Turn turn(once, view);
        EXPECT_EQ(once.Of(action, view).size(), 3u);
        EXPECT_EQ(once.Of(action, view).size(), 3u);
        EXPECT_EQ(made, 3);
        view.SetDearEdges({});
        once.Of(action, view);
        EXPECT_EQ(made, 3); // (taught what it knew already)
        view.SetDearEdges({4});
        once.Of(action, view);
        EXPECT_EQ(made, 4);
        view.SetDearEdges({});
        once.Of(action, view);
        EXPECT_EQ(made, 5); // (and untaught again)
        once.Of(action, other);
        once.Of(action, other);
        EXPECT_EQ(made, 7); // (another view is not the turn's)
        once.Forget();
        once.Of(action, view);
        EXPECT_EQ(made, 8);
        const DoTwoWays notOfTheViewAlone;
        EXPECT_EQ(once.Of(notOfTheViewAlone, view).size(), 2u); // (an action that does not say so is asked each time)
    }
    once.Of(action, view);
    once.Of(action, view);
    EXPECT_EQ(made, 10); // (the turn is over)
}

TEST(BotCoreRunner, AVariantThatFailsAloneDropsOutAndTheOtherIsAskedTheFaultIsWhenNoneIsLeft)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<DoTwoWays>(); });
    const BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::Rescued(7)});
    port.mAnswer = FaultAnswer();
    runner.Step(view); // asks the first variant
    EXPECT_EQ(runner.Step(view), BotCore::Turn::eAsking); // its answer: a fault of that variant alone; the other variant is asked in the same turn
    ASSERT_EQ(port.mLineLens.size(), 2u);
    EXPECT_EQ(port.mLineLens[0], 1u);
    EXPECT_EQ(port.mLineLens[1], 2u); // the second variant is asked, no FAULT yet
    EXPECT_EQ(runner.Step(view), BotCore::Turn::eStuck); // the second one's answer, a fault too
    EXPECT_NE(runner.Why().find("FAULT"), std::string::npos);
}

TEST(BotCoreRunner, AnActionThatChangesWhatStoppedTheTriesComesFirstWhenTheNeverNamesIt)
{
    Bot::NavGraph map;
    BotCore::PossibleActions offers;
    const Guid saw = Guid::NewGuid();
    offers.Add<DoIt>();
    offers.Add<ChangesTheStopper>(saw);
    BotCore::Never never;
    never.mAction = "Do it";
    BotCore::Never::Stopper stopper;
    stopper.mType = ReliveTypes::eMeatSaw;
    stopper.mGuid = saw;
    stopper.mCount = 40;
    never.mStoppers.push_back(stopper);
    never.mStopperId = BotCore::NumberOfGuid(saw);
    const BotCore::WorldView view(map);
    const Bot::Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::Rescued(7)}, offers, {never});
    ASSERT_TRUE(plan.mFound);
    ASSERT_EQ(plan.mSteps.size(), 2u);
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[0])]->Text(), "Pull the lever");
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[1])]->Text(), "Do it");
}

// A saw hangs on switch 37, its TLV id is one thing and the live object another; the lever pulls the switch
struct SawScene final
{
    Bot::NavGraph mMap;
    TablePort mPort;
    BotCore::PossibleActions mOffers;
    Guid mLive = Guid::NewGuid();
    Guid mTlv = Guid::NewGuid();
    BotCore::Runner mRunner{mPort, mOffers, [](const BotCore::WorldView& view, BotCore::PossibleActions& offers) {
        offers.Add<DoIt>();
        BotCore::PullLever::Find(view, offers);
    }};
    BotCore::WorldView mView{mMap};
    SawScene()
    {
        BotCore::Lever lever;
        lever.mId = 1003;
        lever.mSwitch = 37;
        lever.mValueAfterPull = 1;
        lever.mHangs.push_back(BotCore::NumberOfGuid(mTlv));
        mView.Add(lever);
        mView.SetTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 1003})); // he stands at the lever
        mPort.mAnswer.mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eMudokonKilled;
        stop.mBy = ReliveTypes::eMeatSaw;
        stop.mById = mLive;
        stop.mByTlv = mTlv;
        stop.mPrim = 3;
        stop.mFrame = 50;
        for (int i = 0; i < 4; i++)
        {
            stop.mStart = i * 8;
            mPort.mAnswer.mStops.push_back(stop);
            mPort.mAnswer.mTried.push_back({i * 8, false});
        }
        mRunner.Begin(mView, {BotCore::Rescued(7)});
    }
    // Until the runner has said its never
    void UntilTheNever()
    {
        for (int i = 0; i < 40 && mRunner.Count().mNevers == 0; i++)
        {
            mRunner.Step(mView);
        }
    }
};

TEST(BotCoreRunner, ASawThatKilledAndHangsOnALeversSwitchMakesTheLeverComeFirst)
{
    SawScene scene;
    scene.UntilTheNever();
    ASSERT_EQ(scene.mRunner.Count().mNevers, 1);
    EXPECT_LT(scene.mPort.mPuts, BotCore::Widen::Stages()); // early: before the wider starts
    EXPECT_EQ(scene.mPort.mLineLens.back(), 3u); // the lever's line (face, press, until), not the rescue's
}

TEST(BotCoreRunner, AfterThePullTheSwitchChangesTheKeyAndTheNeverIsOver)
{
    SawScene scene;
    scene.UntilTheNever();
    ASSERT_EQ(scene.mRunner.Count().mNevers, 1);
    scene.mPort.mSwitches[37] = 1; // the lever was pulled by something else: the switch of the saw has its other value
    bool rescueAsked = false;
    for (int i = 0; i < 12 && !rescueAsked; i++)
    {
        scene.mRunner.Step(scene.mView);
        rescueAsked = scene.mPort.mLineLens.back() == 1u;
    }
    EXPECT_TRUE(rescueAsked); // the rescue is asked again, not the lever
}

TEST(BotCoreLine, EveryKindOfEdgeEndsWithUntilHeStandsInTheCellItLeadsTo)
{
    const Bot::EdgeKind kinds[] = {Bot::EdgeKind::eWalk, Bot::EdgeKind::eFall, Bot::EdgeKind::eHop, Bot::EdgeKind::eHoistUp, Bot::EdgeKind::eHoistDown,
                                   Bot::EdgeKind::eDoor, Bot::EdgeKind::eWell, Bot::EdgeKind::eRoll, Bot::EdgeKind::eLift, Bot::EdgeKind::eRunJump};
    for (const Bot::EdgeKind kind : kinds)
    {
        Bot::NavEdge edge;
        edge.mKind = kind;
        edge.mTo = 5;
        const Bot::NavNode to;
        BotCore::Fact asked{};
        const std::vector<Bot::LineStep> steps = BotCore::EdgeSteps(edge, to, [&asked](const BotCore::Fact& fact) {
            asked = fact;
            return std::function<bool()>([]() { return true; });
        });
        ASSERT_FALSE(steps.empty()) << static_cast<int>(kind);
        EXPECT_TRUE(static_cast<bool>(steps.back().mUntil)) << static_cast<int>(kind);
        EXPECT_EQ(asked.mKey, BotCore::At(BotCore::Who::Abe(), 5).mKey) << static_cast<int>(kind);
    }
}

TEST(BotCoreLine, AHoistUpHoldsUpOnlyUntilHePullsHimselfUp)
{
    Bot::NavEdge edge;
    edge.mKind = Bot::EdgeKind::eHoistUp;
    edge.mTo = 5;
    const std::vector<Bot::LineStep> steps = BotCore::EdgeSteps(edge, Bot::NavNode(), [](const BotCore::Fact&) { return std::function<bool()>([]() { return false; }); });
    ASSERT_EQ(steps.size(), 2u);
    EXPECT_EQ(steps[0].mUntilBits, static_cast<u32>(Bot::Btn::eUp));
    EXPECT_EQ(steps[1].mUntilBits, 0u); // (up held any longer would begin the hoist above this one)
}

// He climbs down over a shaft and lets go, and the well at its bottom throws him to the edge of a ledge: down is held only until the well has him, or he would drop off that too
TEST(BotCoreLine, AClimbDownIntoAWellLetsGoOfDownOnceTheWellHasHim)
{
    for (const s32 well : {-1, 7})
    {
        Bot::NavEdge edge;
        edge.mKind = Bot::EdgeKind::eHoistDown;
        edge.mTo = 5;
        edge.mWell = well;
        std::vector<u64> asked;
        const std::vector<Bot::LineStep> steps = BotCore::EdgeSteps(edge, Bot::NavNode(), [&asked](const BotCore::Fact& fact) {
            asked.push_back(fact.mKey);
            return std::function<bool()>([]() { return false; });
        });
        ASSERT_FALSE(steps.empty());
        EXPECT_EQ(steps[0].mUntilBits, static_cast<u32>(Bot::Btn::eDown));
        EXPECT_EQ(steps[0].mUntilName, BotCore::FactText(well < 0 ? BotCore::At(BotCore::Who::Abe(), 5) : BotCore::InWell()));
        const auto holds = [&steps](u32 bits) { return std::count_if(steps.begin(), steps.end(), [bits](const Bot::LineStep& step) { return step.mUntilBits == bits; }); };
        EXPECT_EQ(holds(Bot::Btn::eDown), 1);
        EXPECT_EQ(holds(Bot::Btn::eUp), well < 0 ? 0 : 1);
    }
}

// A well that throws him to a ledge's edge leaves him with his hands on it (the map's hung way): up is held again until he pulls himself up. One that puts
// him on his feet has no such step
TEST(BotCoreLine, AWellThatThrowsHimAtALedgeHasHimPullUp)
{
    const auto upSteps = [](bool hung) {
        Bot::NavEdge edge;
        edge.mKind = Bot::EdgeKind::eWell;
        edge.mHung = hung;
        const std::vector<Bot::LineStep> steps = BotCore::EdgeSteps(edge, Bot::NavNode(), [](const BotCore::Fact&) { return std::function<bool()>([]() { return false; }); });
        return std::count_if(steps.begin(), steps.end(), [](const Bot::LineStep& step) { return step.mUntilBits == static_cast<u32>(Bot::Btn::eUp); });
    };
    EXPECT_EQ(upSteps(false), 1);
    EXPECT_EQ(upSteps(true), 2);
}

// A well may put him down on the very floor he went in from: that he stands on it is not that he has been through
TEST(BotCoreLine, AWellIsWaitedForUntilItHasHimAndThenUntilHeIsOut)
{
    Bot::NavEdge edge;
    edge.mKind = Bot::EdgeKind::eWell;
    edge.mTo = 5;
    std::vector<BotCore::Fact> asked;
    const std::vector<Bot::LineStep> steps = BotCore::EdgeSteps(edge, Bot::NavNode(), [&asked](const BotCore::Fact& fact) {
        asked.push_back(fact);
        return std::function<bool()>([]() { return false; });
    });
    ASSERT_GE(steps.size(), 2u);
    EXPECT_EQ(steps[0].mUntilBits, static_cast<u32>(Bot::Btn::eUp));
    EXPECT_NE(std::find(asked.begin(), asked.end(), BotCore::InWell()), asked.end());
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    EXPECT_TRUE(abe.OnHisFeet());
    abe.mThrough = Bot::Through::eWell;
    EXPECT_FALSE(abe.OnHisFeet());
}

// A place that the saw stops the way to, for the first two widths: the way to the lever; the lever is what changes the saw
class GoToTheLever final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return {};
    }
    BotCore::Facts ExpectedResult() const override
    {
        return {BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 1003})};
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {{BotCore::Step::Press(Bot::Btn::eChant)}};
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return "Go to the lever";
    }
};

class NeedsTheSwitch final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return {BotCore::SwitchIs(37, 1)};
    }
    BotCore::Facts ExpectedResult() const override
    {
        return {BotCore::Rescued(7)};
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {{BotCore::Step::Press(Bot::Btn::eChant), BotCore::Step::Press(Bot::Btn::eChant)}};
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return "Rescue behind the switch";
    }
};

// The first starts of the asks for the way to the lever: its never comes after the second one, and then he stands in that cell
static std::vector<s32> WidthsAskedAt(BotCore::Cell then)
{
    Bot::NavInput in; // (a floor of one screen, for the two cells)
    in.mPath = 5;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 260, 610, 260, 0)};
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid tlv = Guid::NewGuid();
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        o.Add<GoToTheLever>();
        o.Add<NeedsTheSwitch>();
        BotCore::PullLever::Find(view, o);
    });
    BotCore::WorldView view(map);
    BotCore::Lever lever;
    lever.mId = 1003;
    lever.mSwitch = 37;
    lever.mValueAfterPull = 1;
    lever.mHangs.push_back(BotCore::NumberOfGuid(tlv));
    view.Add(lever);
    view.PretendAt(BotCore::Who::Abe(), 5);
    port.mPassAt = 209; // the way to the lever is free of the saw only after waiting for it
    Bot::Answer::Stop stop;
    stop.mKind = Bot::StopKind::eAbeHurt;
    stop.mBy = ReliveTypes::eMeatSaw;
    stop.mById = Guid::NewGuid();
    stop.mByTlv = tlv;
    stop.mPrim = 0;
    stop.mFrame = 30;
    for (int i = 0; i < 4; i++)
    {
        stop.mStart = i * 8 + 1;
        port.mAnswer.mStops.push_back(stop);
        port.mAnswer.mTried.push_back({i * 8 + 1, false});
    }
    runner.Begin(view, {BotCore::Rescued(7)});
    std::vector<s32> widths;
    for (int i = 0; i < 20 && port.mAsked.size() < 4; i++)
    {
        runner.Step(view);
        port.mAsked.size() == 2 ? view.PretendAt(BotCore::Who::Abe(), then) : void();
    }
    EXPECT_NE(runner.Step(view), BotCore::Turn::eStuck);
    std::transform(port.mAsked.begin(), port.mAsked.end(), std::back_inserter(widths), [](const auto& ask) { return ask.mFirst; });
    widths.resize(std::min<std::size_t>(widths.size(), 4));
    return widths;
}

TEST(BotCoreRunner, AnEarlyNeverThatLeavesNoPlanIsLetGoAndTheActionGoesOnAtTheNextWidth)
{
    // (it goes on, not from the start, and passes in the width of 209)
    EXPECT_EQ(WidthsAskedAt(5), (std::vector<s32>{0, 41, 81, 161}));
}

// FeeCo, terminal 2: he had waited long for a way at the top, and on the ledge below, where a flying Slig leaves him two seconds, the same way was asked only after a longer wait
TEST(BotCoreRunner, WhereHeStandsNowTheWaitsBeginAnew)
{
    EXPECT_EQ(WidthsAskedAt(6), (std::vector<s32>{0, 41, 0, 41}));
}

// An action made of its parts: what it needs, what it changes, how long its line is (to tell it from the others)
class FakeAction : public BotCore::Action
{
public:
    FakeAction(std::string text, BotCore::Facts needs, BotCore::Facts changes, std::size_t length, std::size_t ways = 1) : mText(std::move(text)), mNeeds(std::move(needs)), mChanges(std::move(changes)), mLength(length), mWays(ways) {}
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return mNeeds;
    }
    BotCore::Facts ExpectedResult() const override
    {
        return mChanges;
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        BotCore::Lines lines;
        for (std::size_t way = 0; way < mWays; way++)
        {
            lines.push_back(BotCore::Line(mLength + way, BotCore::Step::Press(Bot::Btn::eChant))); // (each way a step longer than the one before)
        }
        return lines;
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return mText;
    }
    bool Destination(BotCore::Place& place) const override
    {
        place = mTo.value_or(BotCore::Place());
        return mTo.has_value();
    }
    std::optional<BotCore::Place> mTo; // (it goes there)

private:
    std::string mText;
    BotCore::Facts mNeeds;
    BotCore::Facts mChanges;
    std::size_t mLength;
    std::size_t mWays;
};

// It moves a creature out of the way for a while, dearer than any other way
class MakesRoom final : public FakeAction
{
public:
    using FakeAction::FakeAction;
    bool OnlyMakesRoom() const override { return true; }
};

// A Paramite has him at the first starts and one of the later ones passes. What would change it for good comes before those are waited for; what only makes room (it is walked off, and
// he goes somewhere for that first) comes after them, and nothing of it is played
TEST(BotCoreRunner, WhatOnlyMakesRoomComesAfterEveryStartOfTheWayItself)
{
    for (const bool onlyRoom : {false, true})
    {
        Bot::NavGraph map;
        TablePort port;
        const Guid it = Guid::NewGuid();
        const BotCore::Fact changed = BotCore::Changed(BotCore::NumberOfGuid(it));
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Get there", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
            onlyRoom ? static_cast<void>(o.Add<MakesRoom>("Move it", BotCore::Facts{}, BotCore::Facts{changed}, 3u)) : static_cast<void>(o.Add<FakeAction>("Move it", BotCore::Facts{}, BotCore::Facts{changed}, 3u));
        });
        bool moved = false;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            moved = moved || ask.mLine.size() == 3;
            answer.mVerdict = ask.mLine.size() == 3 || ask.mStarts.mLast > 160 ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
            Bot::Answer::Stop dead;
            dead.mKind = Bot::StopKind::eAbeDead;
            dead.mBy = ReliveTypes::eParamite;
            dead.mById = dead.mByTlv = it;
            dead.mPrim = 1;
            for (s32 i = 0; i < 4 && answer.mVerdict != Bot::Verdict::ePass; i++)
            {
                dead.mStart = ask.mStarts.mFirst + i * 8;
                dead.mFrame = dead.mStart + 20 + i;
                answer.mStops.push_back(dead);
                answer.mTried.push_back({dead.mStart, false});
            }
        };
        const BotCore::WorldView view(map);
        runner.Begin(view, {BotCore::Rescued(7)});
        for (s32 i = 0; i < 80 && !moved && !Logged(port, "] passed"); i++)
        {
            runner.Step(view);
        }
        EXPECT_EQ(moved, !onlyRoom) << port.Said();
        EXPECT_EQ(Logged(port, "never (early"), !onlyRoom) << port.Said();
    }
}

// What turns a creature away is planned for just that, and nothing shows whether it is so: that all else it changes is true already (a piece of meat is about, or he has none
// left) does not make it done. It is asked, not passed over
class DrawItOff final : public FakeAction
{
public:
    using FakeAction::FakeAction;
    u32 TurnsAway() const override { return 5; }
};

TEST(BotCoreRunner, WhatTurnsACreatureAwayIsNeverDoneAlready)
{
    for (const bool turnsAway : {true, false})
    {
        const Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [turnsAway](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            const BotCore::Facts changes = {BotCore::Changed(5), BotCore::Thrown(BotCore::Throwing::eGiven)};
            turnsAway ? o.Add<DrawItOff>("Draw it off", BotCore::Facts{}, changes, 1u) : o.Add<FakeAction>("Draw it off", BotCore::Facts{}, changes, 1u);
            o.Add<FakeAction>("Go by", BotCore::Facts{BotCore::Changed(5)}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
        });
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::Thrown(BotCore::Throwing::eGiven));
        runner.Begin(view, {BotCore::Rescued(7)});
        runner.Step(view);
        EXPECT_EQ(port.mPuts, turnsAway ? 1 : 0); // (another action whose changes are all to be seen true is passed over still)
    }
}

// The reason of a goal without a plan names every need that is missing, not the first alone: the second may be the one nothing makes
TEST(BotCoreRunner, TheReasonNamesEveryMissingNeed)
{
    const Bot::NavGraph map;
    BotCore::PossibleActions offers;
    const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eChantFar, 7001});
    offers.Add<FakeAction>("Open it", BotCore::Facts{there, BotCore::BirdsAt(7001)}, BotCore::Facts{BotCore::Rescued(7)}, 1u);
    offers.Add<FakeAction>("Go there", BotCore::Facts{}, BotCore::Facts{there}, 1u);
    const std::string why = BotCore::ExplainNeeds(BotCore::WorldView(map), offers, {BotCore::Rescued(7)}, {});
    EXPECT_NE(why.find("BirdsAt(7001)=1: no action makes it"), std::string::npos) << why;
}

// A Lead begins by the Mudokon wherever he came from: its no holds on every screen. A Go begins where he stands
TEST(BotCoreRunner, TheNoOfAnActionThatBeginsInItsOwnPlaceIsNotOfAWay)
{
    const BotCore::Fact atHello = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
    EXPECT_TRUE(BotCore::Runner::BeginsInItsOwnPlace(FakeAction("Lead", BotCore::Facts{atHello, BotCore::BirdsAt(9)}, BotCore::Facts{}, 1)));
    EXPECT_FALSE(BotCore::Runner::BeginsInItsOwnPlace(FakeAction("Go", BotCore::Facts{BotCore::BirdsAt(9)}, BotCore::Facts{atHello}, 1)));
}

TEST(BotCoreRunner, WhenAStepScaredTheBirdsOffTheNextStepsNeedIsMissingAndTheSearchIsMadeAgainWithTheRestoringAction)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Fact atHello = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
    BotCore::Runner runner(port, offers, [&atHello](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{atHello}, 1);
        o.Add<FakeAction>("Rescue", BotCore::Facts{atHello, BotCore::BirdsAt(9)}, BotCore::Facts{BotCore::Rescued(7)}, 2);
        o.Add<FakeAction>("Restore", BotCore::Facts{}, BotCore::Facts{BotCore::BirdsAt(9), atHello}, 3);
    });
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::BirdsAt(9));
    runner.Begin(view, {BotCore::Rescued(7)});
    port.mAnswer.mVerdict = Bot::Verdict::ePass;
    runner.Step(view); // asks Go
    view.SetTrue(atHello);
    runner.Step(view); // its answer
    view.SetFalse(BotCore::BirdsAt(9)); // the Go scared the birds off the portal
    runner.Step(view);                  // Go is verified: Rescue next, its need is missing: planned again
    runner.Step(view);
    EXPECT_EQ(port.mLineLens.back(), 3u); // Restore is asked, not Rescue
}

// The birds of a portal, read from the game: three cases (its object lives with doves; no object and its screen is not the loaded one, so the
// game makes it when the screen is loaded, unless its TLV is used up; the screen is loaded and no object, or one without doves)
namespace
{
struct BirdsWorld final
{
    Bot::NavGraph mMap;
    Bot::World mWorld;
    Bot::AbeState mAbe;
    BirdsWorld()
    {
        Bot::Entity portal;
        portal.mKind = Bot::EntityKind::eBirdPortal;
        portal.mRescuePortal = true;
        portal.mId = 5001;
        portal.mCamera = 5;
        portal.mGuid = Guid::NewGuid();
        mWorld.mEntities.push_back(portal);
        mAbe.mCamera = 4; // on another screen than the portal
    }
    bool BirdsAt() const
    {
        const BotCore::WorldView view(mWorld, mAbe, mMap);
        return view.AreTrue({BotCore::BirdsAt(5001)});
    }
};
} // namespace

TEST(BotCoreView, APortalOnAnotherScreenThanTheLoadedOneStillHasItsBirdsTheGameMakesThemWhenTheScreenLoads)
{
    BirdsWorld w;
    EXPECT_TRUE(w.BirdsAt());
}

TEST(BotCoreView, APortalOnTheLoadedScreenWithNoObjectHasNoBirds)
{
    BirdsWorld w;
    w.mAbe.mCamera = 5;
    EXPECT_FALSE(w.BirdsAt());
}

TEST(BotCoreView, APortalWhoseTlvIsUsedUpHasNoBirdsOnAnyScreen)
{
    BirdsWorld w;
    w.mWorld.mEntities[0].mGone = true;
    EXPECT_FALSE(w.BirdsAt());
}

TEST(BotCoreView, APortalWithItsObjectAndDovesHasThemWhereverHeIs)
{
    BirdsWorld w;
    w.mAbe.mCamera = 5;
    w.mWorld.mPortalsWithBirds.push_back(w.mWorld.mEntities[0].mGuid);
    EXPECT_TRUE(w.BirdsAt());
}

namespace {
// A move to a place that says where it ends and what it leaves (the zones of the search are counted from the place's cells)
class ZoneGo final : public BotCore::Action
{
public:
    ZoneGo(std::string text, BotCore::Place place, BotCore::Facts changes, BotCore::Facts leaves) : mText(std::move(text)), mPlace(place), mChanges(std::move(changes)), mLeaves(std::move(leaves)) {}
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return {};
    }
    BotCore::Facts ExpectedResult() const override
    {
        return mChanges;
    }
    BotCore::Facts Leaves(const BotCore::WorldView&) const override
    {
        return mLeaves;
    }
    bool Destination(BotCore::Place& place) const override
    {
        place = mPlace;
        return true;
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {BotCore::Line(1, BotCore::Step::Press(Bot::Btn::eChant))};
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return mText;
    }

private:
    std::string mText;
    BotCore::Place mPlace;
    BotCore::Facts mChanges;
    BotCore::Facts mLeaves;
};
} // namespace

// Where HE is is no wish for an action that moves him: a Go whose next action needs him in the place he stands in is not asked to keep him there
TEST(BotCoreRunner, TheNextActionsPlaceIsNoWishForAnActionThatMovesHim)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place here{BotCore::PlaceKind::eHello, 3001};
    const BotCore::Place there{BotCore::PlaceKind::eHello, 4002};
    const BotCore::Who abe = BotCore::Who::Abe();
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<ZoneGo>("Go", there, BotCore::Facts{BotCore::In(abe, there), BotCore::BirdsAt(9)}, BotCore::Facts{});
        o.Add<FakeAction>("Last", BotCore::Facts{BotCore::In(abe, here), BotCore::BirdsAt(9)}, BotCore::Facts{BotCore::Rescued(7)}, 1);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10};
    view.Add(mud);
    BotCore::Mudokon other;
    other.mId = 4002;
    other.mTalkCells = {20};
    view.Add(other);
    view.SetTrue(BotCore::At(abe, 10));
    view.SetFalse(BotCore::BirdsAt(9));
    view.Refresh();
    ASSERT_TRUE(view.AreTrue({BotCore::In(abe, here)}));
    port.mAnswer.mVerdict = Bot::Verdict::ePass;
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 6 && port.mKeepCounts.empty(); i++)
    {
        runner.Step(view);
    }
    ASSERT_FALSE(port.mKeepCounts.empty());
    EXPECT_EQ(port.mKeepCounts[0], 0u);
}

// A never is said from where he stands: the action needs a place of several cells, the game says no from his cell, so that cell is barred and the
// plan goes to the next cell of the place (the Go) instead of making a never for the whole place.
TEST(BotCoreRunner, AFailFromOneCellOfAPlaceBarsThatCellAndTheGoTakesTheNextOne)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    const BotCore::Fact inPlace = BotCore::In(BotCore::Who::Abe(), place);
    BotCore::Runner runner(port, offers, [&inPlace](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Hello", BotCore::Facts{inPlace}, BotCore::Facts{BotCore::Rescued(7)}, 1);
        o.Add<FakeAction>("Go to the place", BotCore::Facts{}, BotCore::Facts{inPlace}, 2);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10, 11, 12};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), 10));
    view.Refresh();
    ASSERT_TRUE(view.AreTrue({inPlace}));
    // every start of every width is killed by the same Slig at the same frame
    port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    Bot::Answer::Stop stop;
    stop.mKind = Bot::StopKind::eAbeHurt;
    stop.mBy = ReliveTypes::eSlig;
    stop.mById = Guid::NewGuid();
    stop.mByTlv = Guid::NewGuid();
    stop.mPrim = 0;
    stop.mFrame = 30;
    for (int i = 0; i < 6; i++)
    {
        stop.mStart = i * 8;
        port.mAnswer.mStops.push_back(stop);
        port.mAnswer.mTried.push_back({i * 8, false});
    }
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 40 && runner.Barred().empty(); i++)
    {
        runner.Step(view);
    }
    ASSERT_EQ(runner.Barred().size(), 1u);
    EXPECT_EQ(runner.Barred()[0].mCell, 10);
    // the view with the cell barred (the Runner sets it): the place has two cells left and he is in none of them, so the plan has to go to a cell first
    runner.Step(view);
    runner.Step(view);
    EXPECT_EQ(view.CellsOf(place).size(), 2u);
    EXPECT_FALSE(view.AreTrue({inPlace}));
    EXPECT_EQ(port.mLineLens.back(), 2u); // the Go is asked, not the Hello again
    // (the next goal of this same frame knows of that cell; of a later one it does not)
    BotCore::Runner next(port, offers);
    next.TakeLearnedFrom(runner, true, false);
    EXPECT_TRUE(next.Barred().empty());
    next.TakeLearnedFrom(runner, true, true);
    ASSERT_EQ(next.Barred().size(), 1u);
    EXPECT_EQ(next.Barred()[0].mCell, 10);
}

// Two lures of one hunter, each ending where the other begins, and neither changes it: each is of no use from where it ended AND from where it began, so
// he does not go from the one to the other without end
TEST(BotCoreRunner, WhatWasDoneAndChangedNothingIsOfNoUseFromWhereItBeganEither)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid scrab = Guid::NewGuid();
    const BotCore::Fact changed = BotCore::Changed(BotCore::NumberOfGuid(scrab));
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
        o.Add<FakeAction>("Lure one", BotCore::Facts{}, BotCore::Facts{changed}, 3u);
        o.Add<FakeAction>("Lure two", BotCore::Facts{}, BotCore::Facts{changed}, 4u);
    });
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = ask.mLine.size() == 2 ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eScrab;
        stop.mById = scrab;
        stop.mByTlv = scrab;
        stop.mPrim = 1;
        for (s32 start = ask.mStarts.mFirst; ask.mLine.size() == 2 && start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            stop.mStart = start;
            stop.mFrame = start + 30;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({start, false});
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {BotCore::Rescued(7)});
    const auto lures = [&port]() { return std::count_if(port.mLogs.begin(), port.mLogs.end(), [](const std::string& line) { return line.find("] ask Lure") != std::string::npos; }); };
    BotCore::Turn turn = BotCore::Turn::eAsking;
    auto seen = lures();
    for (int i = 0; i < 600 && turn != BotCore::Turn::eStuck; i++)
    {
        turn = runner.Step(view);
        if (lures() != seen)
        {
            seen = lures();
            view.PretendAt(BotCore::Who::Abe(), seen % 2 == 1 ? 6 : 5); // (each lure ends in the other cell)
        }
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    EXPECT_GE(seen, 2);
    EXPECT_LE(seen, 4);
}

// How it ends for a Scrab in the way of "Go": "Move" has it elsewhere (a lure, or a lever that lets it out: its switch turns), and "Round" is a dearer way that needs none of it.
// helps: whether Go passes from the end of Move, as the game sees it there. The lines that were played, in turn
static std::string PlayedWithAScrabInTheWay(bool helps, bool lever, bool round, std::string& said, bool byAnother = false, bool asked = true)
{
    static Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid another = Guid::NewGuid();
    const Guid scrab = Guid::NewGuid();
    const BotCore::Fact there = BotCore::Rescued(7);
    BotCore::Facts moves = {BotCore::Changed(BotCore::NumberOfGuid(scrab))};
    lever ? moves.push_back(BotCore::SwitchIs(5, 1)) : void();
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", asked ? BotCore::Facts{} : BotCore::Facts{BotCore::Rescued(9)}, BotCore::Facts{there}, 10u, std::size_t{2});
        o.Add<FakeAction>("Move", BotCore::Facts{}, moves, 3u);
        round ? o.Add<FakeAction>("One", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(1)}, 4u) : void();
        round ? o.Add<FakeAction>("Two", BotCore::Facts{BotCore::Rescued(1)}, BotCore::Facts{BotCore::Rescued(2)}, 5u) : void();
        round ? o.Add<FakeAction>("Round", BotCore::Facts{BotCore::Rescued(2)}, BotCore::Facts{there}, 6u) : void();
    });
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    view.SetTrue(BotCore::SwitchIs(5, 0));
    view.SetTrue(BotCore::Rescued(9)); // (not so in the look from the end of the line)
    port.mLook = [&]() {
        auto look = std::make_unique<BotCore::WorldView>(map);
        look->PretendAt(BotCore::Who::Abe(), 5);
        return look;
    };
    std::string played;
    const auto answerTo = [&](const Bot::Ask& ask, bool moved) {
        Bot::Answer a;
        const bool refused = (ask.mLine.size() >= 10 && !(moved && helps)) || (ask.mLine.size() == 3 && ask.mStarts.mFirst > 0); // (the move has its line at the first width alone)
        a.mVerdict = refused ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
        a.mStart = ask.mStarts.mFirst;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eScrab;
        stop.mById = stop.mByTlv = moved && byAnother ? another : scrab;
        stop.mPrim = 1;
        for (s32 start = ask.mStarts.mFirst; refused && start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            stop.mStart = start;
            stop.mFrame = start + 30;
            a.mStops.push_back(stop);
            a.mTried.push_back({start, false});
        }
        return a;
    };
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = answerTo(ask, false);
        std::shared_ptr<Bot::Ask> then = answer.mVerdict == Bot::Verdict::ePass && ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr;
        bool played2 = false;
        while (then)
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>(answerTo(*then, true));
            played2 = answer.mThenAnswer->mVerdict == Bot::Verdict::ePass;
            then = played2 ? nullptr : ask.mMakeThen(answer.mThenAnswer.get());
        }
        if (answer.mVerdict != Bot::Verdict::ePass || (answer.mThenAnswer && !played2))
        {
            return;
        }
        played += std::to_string(ask.mLine.size()) + (played2 ? "2" : "") + " ";
        ask.mLine.size() == 4 ? view.SetTrue(BotCore::Rescued(1)) : ask.mLine.size() == 5 ? view.SetTrue(BotCore::Rescued(2)) : void();
        played2 || ask.mLine.size() == 6 ? view.SetTrue(there) : void();
    };
    runner.Begin(view, {there});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 300 && turn != BotCore::Turn::eStuck && turn != BotCore::Turn::eDone; i++)
    {
        turn = runner.Step(view);
    }
    said = port.Said();
    return played + (turn == BotCore::Turn::eDone ? "done" : "stuck");
}

// A Scrab is drawn off, or let out by a lever, to get past it: nothing of that is played when the way past is refused from the end of it, and he takes the dearer way (Mudanchee's fourth
// vault: he pulled one lever three times and took the Scrab and let it go again, for a way it stood in all the same)
TEST(BotCoreRunner, WhatIsDoneToHaveACreatureElsewhereIsPlayedOnlyWhenItHelps)
{
    std::string said;
    EXPECT_EQ(PlayedWithAScrabInTheWay(false, false, true, said), "4 5 6 done") << said;
    EXPECT_EQ(PlayedWithAScrabInTheWay(false, true, true, said), "4 5 6 done") << said;
}

// It helps: the two are played as they were seen, one after the other
TEST(BotCoreRunner, WhatIsDoneToHaveACreatureElsewhereIsPlayedWithWhatItIsDoneFor)
{
    std::string said;
    EXPECT_EQ(PlayedWithAScrabInTheWay(true, false, true, said), "32 done") << said;
    EXPECT_EQ(PlayedWithAScrabInTheWay(true, true, true, said), "32 done") << said;
}

// Mudanchee's fourth vault: a lever opens the gate between a Scrab and the Fleeches that sleep at that lever. They stop the pull, and the Scrab's kill of them waits for it: the lever of the
// Scrab's own pen comes first, then the pull is asked again. Without a kill that waits for both, the pen's lever is no help and is left alone
TEST(BotCoreRunner, TheOtherGateOfAKillIsOpenedBeforeTheLeverThatThoseItKillsSleepAt)
{
    for (const bool kills : {true, false})
    {
        Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        const Guid fleech = Guid::NewGuid();
        const BotCore::Fact pen = BotCore::SwitchIs(167, 1);
        const BotCore::Fact gate = BotCore::SwitchIs(172, 1);
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Gate", BotCore::Facts{}, BotCore::Facts{gate}, 4u);
            o.Add<FakeAction>("Pen", BotCore::Facts{}, BotCore::Facts{pen}, 3u);
            kills ? o.Add<FakeAction>("Kill", BotCore::Facts{pen, gate}, BotCore::Facts{BotCore::Dead(8), BotCore::Changed(BotCore::NumberOfGuid(fleech))}, 5u) : void();
        });
        BotCore::WorldView view(map);
        view.PretendAt(BotCore::Who::Abe(), 5);
        view.SetTrue(BotCore::SwitchIs(167, 0));
        view.SetTrue(BotCore::SwitchIs(172, 0));
        std::string played;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            const bool isGate = ask.mLine.size() == 4;
            const bool passes = !isGate || view.IsTrue(pen);
            answer = Bot::Answer();
            answer.mVerdict = passes ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
            answer.mStart = ask.mStarts.mFirst;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eFleech;
            stop.mById = stop.mByTlv = fleech;
            stop.mPrim = 1;
            for (s32 start = ask.mStarts.mFirst; !passes && start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
            {
                stop.mStart = start;
                stop.mFrame = start + 30;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({start, false});
            }
            if (passes)
            {
                played += isGate ? "gate " : "pen ";
                view.SetTrue(isGate ? gate : pen);
            }
        };
        runner.Begin(view, {gate});
        BotCore::Turn turn = BotCore::Turn::eAsking;
        for (int i = 0; i < 300 && turn != BotCore::Turn::eStuck && turn != BotCore::Turn::eDone; i++)
        {
            turn = runner.Step(view);
        }
        EXPECT_EQ(played, kills ? "pen gate " : "") << port.Said();
        EXPECT_EQ(turn, kills ? BotCore::Turn::eDone : BotCore::Turn::eStuck) << port.Said();
    }
}

// Scrabania's way out: the next step is a way through the whole level. He is drawn past the first Scrab and the second one stops him: that is a help, and so it is played. It is no no
// either when the next step cannot begin where the line ends: the game was not asked
TEST(BotCoreRunner, WhatGetsHimPastTheCreatureIsPlayedThoughAnotherStopsHimFartherOn)
{
    std::string said;
    EXPECT_EQ(PlayedWithAScrabInTheWay(false, false, true, said, true).substr(0, 2), "3 ") << said;
    EXPECT_EQ(PlayedWithAScrabInTheWay(false, false, true, said, false, false).substr(0, 2), "3 ") << said;
}

// Nothing else is left to do: it is done all the same, as before, and not without end
TEST(BotCoreRunner, WhatDoesNotHelpIsDoneWhenNothingElseIsLeft)
{
    std::string said;
    const std::string played = PlayedWithAScrabInTheWay(false, false, false, said);
    EXPECT_EQ(played.substr(0, 1), "3") << said;
    EXPECT_NE(played.find("stuck"), std::string::npos) << said;
}

// A lever is pulled for the lift it calls: its switch turns with every pull, and the lift is not there after any. That the switch has turned is no reason to pull again
TEST(BotCoreRunner, ALeverPulledForWhatDoesNotComeIsOfNoUseThoughItsSwitchTurns)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid lift = Guid::NewGuid();
    bool on = false;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
        o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(5, on ? 0 : 1), BotCore::Changed(BotCore::NumberOfGuid(lift))}, 3u);
    });
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    view.SetTrue(BotCore::SwitchIs(5, 0));
    s32 pulls = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        const bool goes = ask.mLine.size() == 2;
        answer.mVerdict = goes ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        pulls += goes ? 0 : 1;
        on = goes ? on : !on;
        view.SetTrue(BotCore::SwitchIs(5, on ? 1 : 0));
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eLiftPoint;
        stop.mById = lift;
        stop.mByTlv = lift;
        stop.mPrim = 1;
        for (s32 start = ask.mStarts.mFirst; goes && start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            stop.mStart = start;
            stop.mFrame = start + 30;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({start, false});
        }
    };
    runner.Begin(view, {BotCore::Rescued(7)});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 600 && turn != BotCore::Turn::eStuck; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    EXPECT_EQ(pulls, 2);
}

// A lever was pulled twice to turn away who stands in the way, and did not: of no use from there. Then that one is dead, and the same lever has shut the gate he has to go
// through: it is pulled again (Mudanchee's sixth vault: a Scrab killed the Fleeches, and he had "no plan" before the shut gate with the lever at his hand)
TEST(BotCoreRunner, ALeverThatWasOfNoUseIsPulledAgainWhenWhoItWasPulledForIsDead)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid fleech = Guid::NewGuid();
    bool open = false;
    bool dead = false;
    s32 pulls = 0;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        const BotCore::Fact changed = BotCore::Changed(BotCore::NumberOfGuid(fleech));
        o.Add<FakeAction>("Go", dead ? BotCore::Facts{BotCore::SwitchIs(5, 1)} : BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
        o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(5, open ? 0 : 1), changed}, 3u);
        if (pulls >= 2 && !dead)
        {
            o.Add<FakeAction>("Kill", BotCore::Facts{}, BotCore::Facts{changed}, 4u);
        }
    });
    port.mKeyOf = [&dead](const Guid&) { return dead ? BotCore::AskPort::kGoneForGood : 5u; };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    view.SetTrue(BotCore::SwitchIs(5, 0));
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        const bool stopped = ask.mLine.size() == 2 && !dead;
        answer.mVerdict = stopped ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        pulls += ask.mLine.size() == 3 ? 1 : 0;
        open = ask.mLine.size() == 3 ? !open : open;
        dead = dead || ask.mLine.size() == 4;
        view.SetTrue(BotCore::SwitchIs(5, open ? 1 : 0));
        ask.mLine.size() == 2 && !stopped ? view.SetTrue(BotCore::Rescued(7)) : void();
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eFleech;
        stop.mById = fleech;
        stop.mByTlv = fleech;
        stop.mPrim = 1;
        for (s32 start = ask.mStarts.mFirst; stopped && start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            stop.mStart = start;
            stop.mFrame = start + 30;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({start, false});
        }
    };
    runner.Begin(view, {BotCore::Rescued(7)});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 600 && turn != BotCore::Turn::eStuck && turn != BotCore::Turn::eDone; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_EQ(turn, BotCore::Turn::eDone) << port.Said();
    EXPECT_TRUE(dead);
    EXPECT_EQ(pulls, 3);
}

// The Slig he means to take over shoots him: another cell is tried, though a throw could change that Slig (it would be dead, not his)
TEST(BotCoreRunner, WhatTheActionItselfActsOnIsNotChangedByAnotherFirst)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    const BotCore::Fact inPlace = BotCore::In(BotCore::Who::Abe(), place);
    const Guid slig = Guid::NewGuid();
    const BotCore::Fact changed = BotCore::Changed(BotCore::NumberOfGuid(slig));
    BotCore::Runner runner(port, offers, [&inPlace, &changed](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Hello", BotCore::Facts{inPlace}, BotCore::Facts{BotCore::Rescued(7), changed}, 1);
        o.Add<FakeAction>("Throw at it", BotCore::Facts{}, BotCore::Facts{changed}, 2);
        o.Add<FakeAction>("Go to the place", BotCore::Facts{}, BotCore::Facts{inPlace}, 2);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10, 11, 12};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), 10));
    view.Refresh();
    ASSERT_TRUE(view.AreTrue({inPlace}));
    // every start of every width is killed by the same Slig at the same frame
    port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    Bot::Answer::Stop stop;
    stop.mKind = Bot::StopKind::eAbeHurt;
    stop.mBy = ReliveTypes::eSlig;
    stop.mById = Guid::NewGuid();
    stop.mByTlv = slig;
    stop.mPrim = 0;
    stop.mFrame = 30;
    for (int i = 0; i < 6; i++)
    {
        stop.mStart = i * 8;
        port.mAnswer.mStops.push_back(stop);
        port.mAnswer.mTried.push_back({i * 8, false});
    }
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 40 && runner.Barred().empty(); i++)
    {
        runner.Step(view);
    }
    ASSERT_EQ(runner.Barred().size(), 1u);
    EXPECT_EQ(runner.Barred()[0].mCell, 10);
    EXPECT_EQ(runner.Count().mNevers, 0);
}

// Every start of a line played to its end, or none got it going (kind), and in both cases the goal was not reached the same turns after each start
static Bot::Answer EveryStartAlike(Bot::StopKind kind, s32 step)
{
    Bot::Answer answer;
    answer.mVerdict = Bot::Verdict::eNoWay;
    for (int i = 0; i < 6; i++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = i * 8;
        stop.mKind = kind;
        stop.mPrim = step;
        stop.mFrame = i * 8 + 113;
        answer.mStops.push_back(stop);
        answer.mTried.push_back({i * 8, false});
    }
    return answer;
}

// A throw that misses (the line is played to its end, the goal not reached): the cell is barred; when the cells are used up it is a never and the other way
// to the goal is planned. It is no fault: the run goes on.
TEST(BotCoreRunner, ALinePlayedToItsEndThatMissesBarsTheCellAndThenIsANever)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    const BotCore::Fact inPlace = BotCore::In(BotCore::Who::Abe(), place);
    BotCore::Runner runner(port, offers, [&inPlace](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Throw", BotCore::Facts{inPlace}, BotCore::Facts{BotCore::Rescued(7)}, 1);
        o.Add<FakeAction>("Go to the place", BotCore::Facts{}, BotCore::Facts{inPlace}, 1);
        o.Add<FakeAction>("Another way", BotCore::Facts{}, BotCore::Facts{BotCore::BirdsAt(9)}, 2);
        o.Add<FakeAction>("Another way's end", BotCore::Facts{BotCore::BirdsAt(9)}, BotCore::Facts{BotCore::Rescued(7)}, 2);
    });
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10, 11};
    BotCore::WorldView view(map);
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), 10));
    view.Refresh();
    port.mKey = 0; // (nothing stopped it, and the game's key of nothing is 0: Oracle::KeyOfStopper)
    port.mAnswer = EveryStartAlike(Bot::StopKind::eGoalNotReached, 0);
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 10 && runner.Barred().empty(); i++)
    {
        ASSERT_NE(runner.Step(view), BotCore::Turn::eStuck) << runner.Why();
    }
    ASSERT_EQ(runner.Barred().size(), 1u);
    EXPECT_EQ(runner.Barred()[0].mCell, 10);
    // The only cell left is the one he stands in now: the miss from there is the action's never
    BotCore::WorldView there(map);
    mud.mTalkCells = {11};
    there.Add(mud);
    there.SetTrue(BotCore::At(BotCore::Who::Abe(), 11));
    there.Refresh();
    runner.Begin(there, {BotCore::Rescued(7)});
    for (int i = 0; i < 10 && runner.Nevers().empty(); i++)
    {
        ASSERT_NE(runner.Step(there), BotCore::Turn::eStuck) << runner.Why();
    }
    ASSERT_EQ(runner.Nevers().size(), 1u);
    EXPECT_EQ(runner.Nevers()[0].mAction, "Throw");
}

// A line that never gets going, whatever the start, is still the action's own fault
TEST(BotCoreRunner, ALineThatNeverGetsGoingIsStillAFault)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Fact inPlace = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 3001});
    BotCore::Runner runner(port, offers, [&inPlace](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Throw", BotCore::Facts{inPlace}, BotCore::Facts{BotCore::Rescued(7)}, 1);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10, 11};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), 10));
    view.Refresh();
    port.mAnswer = EveryStartAlike(Bot::StopKind::ePilotFailed, 0);
    runner.Begin(view, {BotCore::Rescued(7)});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 10 && turn != BotCore::Turn::eStuck; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    EXPECT_NE(runner.Why().find("FAULT"), std::string::npos);
    EXPECT_TRUE(runner.Barred().empty());
}

// One goal at a time: two Mudokons, one of them unreachable: the other is rescued, the unreachable one is parked with its reason, the run ends
TEST(BotCoreOwner, OneMudokonThatCanNotBeReachedIsParkedAndTheOtherIsRescued)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Rescue 7", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 1); });
    BotCore::WorldView view(map);
    BotCore::Mudokon reachable;
    reachable.mId = 7;
    BotCore::Mudokon unreachable;
    unreachable.mId = 8;
    view.Add(reachable);
    view.Add(unreachable);
    port.mAnswer.mVerdict = Bot::Verdict::ePass;
    owner.Enter(view, -1, -1, true, 0);
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 30 && turn != BotCore::Turn::eDone; i++)
    {
        turn = owner.Step(view);
        if (i == 3)
        {
            view.SetTrue(BotCore::Rescued(7)); // the played line did it
        }
    }
    EXPECT_EQ(turn, BotCore::Turn::eDone);
    const std::string report = owner.Report(1, 0);
    EXPECT_NE(report.find("given up: Rescued(8)"), std::string::npos) << report;
    EXPECT_EQ(report.find("Rescued(7)=1:"), std::string::npos) << report;
}

// Two obstacles one behind the other, each removed by a lever of its own: the first early never plans around the first saw, and once its lever is
// pulled the second saw (a new stopper) gives an early never of its own, not all the widths of every way
TEST(BotCoreRunner, ASecondStopperBehindTheFirstGivesAnEarlyNeverOfItsOwn)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid tlvA = Guid::NewGuid();
    const Guid tlvB = Guid::NewGuid();
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        o.Add<DoIt>();
        BotCore::PullLever::Find(view, o);
    });
    BotCore::WorldView view(map);
    const u32 levers[2] = {1003, 1004};
    const Guid* tlvs[2] = {&tlvA, &tlvB};
    for (int i = 0; i < 2; i++)
    {
        BotCore::Lever lever;
        lever.mId = levers[i];
        lever.mSwitch = 37 + i;
        lever.mValueAfterPull = 1;
        lever.mHangs.push_back(BotCore::NumberOfGuid(*tlvs[i]));
        view.Add(lever);
        view.SetTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, levers[i]}));
    }
    const auto stopBy = [&port](const Guid& tlv) {
        port.mAnswer = Bot::Answer();
        port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eMudokonKilled;
        stop.mBy = ReliveTypes::eMeatSaw;
        stop.mById = Guid::NewGuid();
        stop.mByTlv = tlv;
        stop.mPrim = 3;
        stop.mFrame = 50;
        for (int i = 0; i < 4; i++)
        {
            stop.mStart = i * 8;
            port.mAnswer.mStops.push_back(stop);
            port.mAnswer.mTried.push_back({i * 8, false});
        }
    };
    stopBy(tlvA);
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 40 && runner.Count().mNevers < 1; i++)
    {
        runner.Step(view);
    }
    ASSERT_EQ(runner.Count().mNevers, 1);
    port.mSwitches[37] = 1; // the first lever is pulled: the first saw is off; the way is stopped by the second saw
    stopBy(tlvB);
    for (int i = 0; i < 80 && runner.Count().mNevers < 2; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(runner.Count().mNevers, 2);
    EXPECT_LT(port.mPuts, 200);
    int early = 0;
    for (const std::string& line : port.mLogs)
    {
        early += line.find("never (early") != std::string::npos ? 1 : 0;
    }
    EXPECT_EQ(early, 2); // both nevers are early ones: the second stopper is a new one
    for (int i = 0; i < 10; i++)
    {
        runner.Step(view);
    }
    bool asked = false;
    for (const std::string& line : port.mLogs)
    {
        asked = asked || line.find("ask Pull lever#1004") != std::string::npos;
    }
    EXPECT_TRUE(asked); // the second lever is asked
}

// A creature that is fed goes off and is back when he comes by: it hangs on no switch, so it is fed again (Paramonia's temple 2)
TEST(BotCoreRunner, ACreatureThatIsBackIsFedAgain)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid paramite = Guid::NewGuid();
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Pass", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
        o.Add<FakeAction>("Feed", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(paramite))}, 3u);
    });
    u64 state = 5;
    s32 fed = 0;
    port.mKeyOf = [&state](const Guid&) { return state; };
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        const bool feeds = ask.mLine.size() == 3;
        answer = Bot::Answer();
        answer.mVerdict = feeds ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        answer.mStart = ask.mStarts.mFirst;
        fed += feeds ? 1 : 0;
        state = feeds ? 6 : 5; // (it is off, and back as he comes by)
        for (s32 i = 0; i < 3 && !feeds; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eParamite;
            stop.mById = paramite;
            stop.mByTlv = paramite;
            stop.mPrim = 1;
            stop.mFrame = stop.mStart + 40 + i * 25;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {BotCore::Rescued(7)});
    for (s32 i = 0; i < 60 && fed < 2; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(fed, 2) << port.Said();
}

// Two saws on ONE lever that turns to and fro: at each of its values another one stops him. Each gives its early never once; back at the first value the lever is not
// pulled again, the wider starts are tried (the Rupture Farms' path 15, lever 12006)
TEST(BotCoreRunner, ALeverTurnedBackIsNotPulledForTheSameSawsAgain)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid tlvs[2] = {Guid::NewGuid(), Guid::NewGuid()};
    const Guid live = Guid::NewGuid();
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        o.Add<DoIt>();
        BotCore::PullLever::Find(view, o);
    });
    s32 value = 0;
    s32 pulls = 0;
    s32 latest = 0; // (the latest start the rescue was asked from)
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        const bool isThePull = ask.mLine.size() == 3; // (face it, press, until it is turned)
        answer = Bot::Answer();
        answer.mVerdict = isThePull ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        answer.mTried.push_back({0, isThePull});
        if (isThePull)
        {
            pulls++;
            value = 1 - value;
            port.mSwitches[39] = value;
            return;
        }
        latest = std::max(latest, ask.mStarts.mFirst);
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eMudokonKilled;
        stop.mBy = ReliveTypes::eMeatSaw;
        stop.mById = live;
        stop.mByTlv = tlvs[value];
        stop.mPrim = 3;
        stop.mFrame = 50;
        answer.mStops.assign(4, stop);
    };
    const auto viewNow = [&]() {
        auto view = std::make_unique<BotCore::WorldView>(map);
        BotCore::Lever lever;
        lever.mId = 1003;
        lever.mSwitch = 39;
        lever.mValueAfterPull = 1 - value;
        lever.mHangs = {BotCore::NumberOfGuid(tlvs[0]), BotCore::NumberOfGuid(tlvs[1])};
        view->Add(lever);
        view->SetTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, lever.mId}));
        view->SetTrue(BotCore::SwitchIs(39, value));
        return view;
    };
    runner.Begin(*viewNow(), {BotCore::Rescued(7)});
    for (s32 i = 0; i < 150 && latest <= 80; i++)
    {
        runner.Step(*viewNow());
    }
    EXPECT_EQ(pulls, 2); // (one for each saw)
    EXPECT_GT(latest, 80); // (then the wider starts come)
}

// Two stoppers named in the same ask, each hung on a lever of its own: both levers are pulled (a stopper planned around once and not changed since still
// gives the early never), and the wide starts of every way are never run
TEST(BotCoreRunner, TwoStoppersNotedInOneAskAreBothChangedBeforeTheWideStartsAreTried)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid tlvA = Guid::NewGuid();
    const Guid tlvB = Guid::NewGuid();
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        o.Add<DoIt>();
        BotCore::PullLever::Find(view, o);
    });
    BotCore::WorldView view(map);
    const u32 levers[2] = {1003, 1004};
    const Guid* tlvs[2] = {&tlvA, &tlvB};
    for (int i = 0; i < 2; i++)
    {
        BotCore::Lever lever;
        lever.mId = levers[i];
        lever.mSwitch = 37 + i;
        lever.mValueAfterPull = 1;
        lever.mHangs.push_back(BotCore::NumberOfGuid(*tlvs[i]));
        view.Add(lever);
        view.SetTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, levers[i]}));
    }
    const auto stopBy = [&port](const Guid& tlv) {
        port.mAnswer = Bot::Answer();
        port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eMudokonKilled;
        stop.mBy = ReliveTypes::eMeatSaw;
        stop.mById = Guid::NewGuid();
        stop.mByTlv = tlv;
        stop.mPrim = 3;
        stop.mFrame = 50;
        for (int i = 0; i < 4; i++)
        {
            stop.mStart = i * 8;
            port.mAnswer.mStops.push_back(stop);
            port.mAnswer.mTried.push_back({i * 8, false});
        }
    };
    stopBy(tlvA);
    {
        // the same ask names the second saw too (a second stopper object, another TLV)
        std::vector<Bot::Answer::Stop> second = port.mAnswer.mStops;
        for (Bot::Answer::Stop& stop : second)
        {
            stop.mByTlv = tlvB;
            stop.mById = Guid::NewGuid();
        }
        port.mAnswer.mStops.insert(port.mAnswer.mStops.end(), second.begin(), second.end());
    }
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 40 && runner.Count().mNevers < 1; i++)
    {
        runner.Step(view);
    }
    ASSERT_EQ(runner.Count().mNevers, 1);
    port.mSwitches[37] = 1; // the first lever is pulled: the first saw is off; the way is stopped by the second saw
    for (int i = 0; i < 80 && runner.Count().mNevers < 2; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(runner.Count().mNevers, 2);
    EXPECT_LT(port.mPuts, 200);
    for (int i = 0; i < 10; i++)
    {
        runner.Step(view);
    }
    bool asked = false;
    for (const std::string& line : port.mLogs)
    {
        asked = asked || line.find("ask Pull lever#1004") != std::string::npos;
    }
    EXPECT_TRUE(asked); // the second lever is asked
}

// The numbers of facts are the same in every process: a Slig's live Guid is drawn anew, so no number is made from it
TEST(BotCoreView, TheCalmFactOfASligDoesNotDependOnItsLiveGuid)
{
    Bot::NavGraph map;
    const Bot::AbeState abe;
    std::vector<BotCore::Fact> first;
    for (int run = 0; run < 10; run++)
    {
        Bot::World world;
        Bot::SligAt slig;
        slig.mId = 2005;
        slig.mGuid = Guid::NewGuid();
        Bot::SligAt spawned;
        spawned.mGuid = Guid::NewGuid();
        world.mSligs = {slig, spawned};
        const BotCore::WorldView view(world, abe, map);
        std::vector<BotCore::Fact> calm;
        for (const u32 number : view.CalmSligs())
        {
            calm.push_back(BotCore::Calm(number));
        }
        if (run == 0)
        {
            first = calm;
            EXPECT_EQ(first.size(), 2u);
        }
        EXPECT_EQ(calm, first);
    }
}

// A Go-like action: variant 0 ends in the near cell, variant 1 in the far one
namespace
{
class FakeGo final : public BotCore::Action
{
public:
    explicit FakeGo(BotCore::Place place) : mPlace(place) {}
    BotCore::Who WhoDoes() const override
    {
        return BotCore::Who::Abe();
    }
    BotCore::Facts Preconditions() const override
    {
        return {};
    }
    BotCore::Facts ExpectedResult() const override
    {
        return {BotCore::In(BotCore::Who::Abe(), mPlace)};
    }
    // (a line for each cell of the place the view still has: 2 long to the near cell 10, 3 long to the others)
    BotCore::Lines InputToPerform(const BotCore::WorldView& view) const override
    {
        BotCore::Lines lines;
        for (const BotCore::Cell cell : view.CellsOf(mPlace))
        {
            lines.push_back(BotCore::Line(cell == 10 ? 2 : 3, BotCore::Step::Press(Bot::Btn::eChant)));
        }
        return lines;
    }
    BotCore::Cell EndCell(const BotCore::WorldView& view, std::size_t variant) const override
    {
        const std::vector<BotCore::Cell> cells = view.CellsOf(mPlace);
        return variant < cells.size() ? cells[variant] : -1;
    }
    s32 Cost(const Bot::NavGraph&) const override
    {
        return 10;
    }
    std::string Text() const override
    {
        return "Go to the place";
    }

private:
    BotCore::Place mPlace;
};
} // namespace

// A place with a near cell where the next action dies and a far one where it passes: the line to the near cell passes alone, but the next action asked
// from its end fails, so nothing is played to the near cell; it is barred and the far one is gone to
TEST(BotCoreRunner, ALineToANearCellWhereTheNextActionDiesIsNotPlayedAndTheFarCellIsAskedInstead)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    const BotCore::Fact inPlace = BotCore::In(BotCore::Who::Abe(), place);
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Hello", BotCore::Facts{inPlace}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
    });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        if (ask.mLine.size() == 2 && ask.mThen) // the near cell: the next action dies from its end
        {
            auto then = std::make_shared<Bot::Answer>();
            then->mVerdict = Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eSlig;
            stop.mById = Guid::NewGuid();
            stop.mByTlv = Guid::NewGuid();
            stop.mPrim = 0;
            stop.mFrame = 16;
            then->mStops.push_back(stop);
            then->mTried.push_back({0, false});
            answer.mThenAnswer = then;
        }
        else if (ask.mThen)
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::ePass;
        }
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10, 20};
    view.Add(mud);
    view.Refresh();
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 20 && port.mLineLens.size() < 2; i++)
    {
        runner.Step(view);
        runner.Step(view);
    }
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 200) + "\n";
    }
    SCOPED_TRACE(all);
    ASSERT_GE(port.mLineLens.size(), 2u);
    EXPECT_EQ(runner.Count().mSteps, 0); // nothing was played to the near cell
    bool barred = false;
    bool farPasses = false;
    for (const std::string& line : port.mLogs)
    {
        barred = barred || line.find("fails from its end (cell 10)") != std::string::npos;
    }
    EXPECT_TRUE(barred);
    EXPECT_EQ(port.mLineLens[1], 3u); // the second ask is the far cell's line, not the near one's again
    (void)farPasses;
}

// He goes to the near cell, and the next action from there breaks what it keeps. ride: the path has a beast to ride. harm: what broke is one whose loss is harm. The length of the line of the
// second ask (2: the near cell's again, he goes there to ask from it; 3: the far cell's), and what the first ask and the one chained to it keep
struct BrokenKeep final
{
    std::size_t mSecondLine = 0;
    std::vector<Bot::Keep> mKeeps;
    std::vector<Bot::Keep> mThenKeeps;
};
static BrokenKeep TheNextActionBreaksAKeep(bool ride, bool harm)
{
    Bot::NavInput in;
    in.mRide = ride;
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Hello", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
    });
    BrokenKeep seen;
    port.mRespond = [&seen, harm](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        if (ask.mThen && seen.mSecondLine == 0)
        {
            seen.mKeeps = ask.mKeeps;
            seen.mThenKeeps = ask.mThen->mKeeps;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eKeepBroken;
            stop.mPrim = 3;
            stop.mHarm = harm;
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mStops.push_back(stop);
            answer.mThenAnswer->mTried.push_back({0, false});
        }
        seen.mSecondLine = ask.mLine.size();
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10, 20};
    view.Add(mud);
    view.Refresh();
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 20 && port.mLineLens.size() < 2; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(runner.Count().mSteps, 0) << AllOf(port);
    return seen;
}

static bool KeepsTheBeast(const std::vector<Bot::Keep>& keeps)
{
    return std::any_of(keeps.begin(), keeps.end(), [](const Bot::Keep& keep) { return keep.mHarm && keep.mName == BotCore::FactText(BotCore::BeastLives()); });
}

// The beast he rides is his: the line and the action that is to follow it both keep it alive
TEST(BotCoreRunner, TheNextActionKeepsTheBeastToo)
{
    const BrokenKeep seen = TheNextActionBreaksAKeep(true, true);
    EXPECT_TRUE(KeepsTheBeast(seen.mKeeps));
    EXPECT_TRUE(KeepsTheBeast(seen.mThenKeeps));
}

// Where nothing is ridden an ask keeps what it did
TEST(BotCoreRunner, WithNoBeastNothingIsKept)
{
    const BrokenKeep seen = TheNextActionBreaksAKeep(false, true);
    EXPECT_TRUE(seen.mKeeps.empty());
    EXPECT_TRUE(seen.mThenKeeps.empty());
}

// The line passes and the beast dies in what follows: he does not go there to ask from it (as he does where nothing that broke is harm), the far cell is asked
TEST(BotCoreRunner, ALineThatKillsTheBeastHasFailed)
{
    EXPECT_EQ(TheNextActionBreaksAKeep(true, true).mSecondLine, 3u);
    EXPECT_EQ(TheNextActionBreaksAKeep(true, false).mSecondLine, 2u);
}

// "Draw off" is to change the Scrab that stops "Pass"; after it "Pass" fails still. ended: by that Scrab, else another one ends him and what "Draw off" changes only bars the way
static void PlansTwoInVain(bool ended)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const Guid scrab = Guid::NewGuid();
    const Guid other = Guid::NewGuid();
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Draw off", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(scrab))}, 3u);
        o.Add<FakeAction>("Pass", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
    });
    s32 chains = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eScrab;
        stop.mById = scrab;
        stop.mByTlv = scrab;
        const bool drawsOff = ask.mLine.size() == 3;
        answer.mVerdict = drawsOff ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        Bot::Answer failed;
        failed.mVerdict = Bot::Verdict::eNoWay;
        failed.mStops.push_back(stop);
        failed.mTried.push_back({0, false});
        if (!drawsOff)
        {
            answer = failed;
        }
        else if (ask.mThen)
        {
            if (!ended)
            {
                stop.mKind = Bot::StopKind::eFactNotTrue;
                failed.mStops[0].mById = other;
                failed.mStops[0].mByTlv = other;
                failed.mStops.push_back(stop);
            }
            answer.mThenAnswer = std::make_shared<Bot::Answer>(failed);
            chains++;
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {BotCore::Rescued(7)});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 4000 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_GT(chains, 0);
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    const bool struckOut = std::any_of(port.mLogs.begin(), port.mLogs.end(), [](const std::string& line) { return line.find("is of no use for Pass") != std::string::npos; });
    EXPECT_EQ(struckOut, ended);
    EXPECT_TRUE(!ended || runner.Why().find("no plan") != std::string::npos) << runner.Why();
    EXPECT_EQ(runner.Count().mSteps, 0); // (nothing of it was played)
}

// The first of two actions is to change who stops the second, and after it the second fails by him all the same: the first is of no use from there, the plan is not these
// two again without end
TEST(BotCoreRunner, WhatDidNotChangeWhoStopsTheNextOneIsNotPlannedForItAgain)
{
    PlansTwoInVain(true);
}

// But what the first changes may only bar the way still (the lift it has called is on its way), while another one ended him: that says nothing against the first
TEST(BotCoreRunner, WhatIsStillOnItsWayDoesNotMakeTheFirstOfNoUse)
{
    PlansTwoInVain(false);
}

// The same, but what the starts lose is the Mudokon, not him: the near line is asked again without the next step, and played
TEST(BotCoreRunner, WhereOnlyTheMudokonIsLostHeGoesAndAsksFromThere)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    const BotCore::Fact inPlace = BotCore::In(BotCore::Who::Abe(), place);
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Hello", BotCore::Facts{inPlace}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
    });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        if (ask.mLine.size() == 2 && ask.mThen) // the near cell: the next action dies from its end
        {
            auto then = std::make_shared<Bot::Answer>();
            then->mVerdict = Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eMudokonKilled;
            stop.mBy = ReliveTypes::eSlig;
            stop.mById = Guid::NewGuid();
            stop.mByTlv = Guid::NewGuid();
            stop.mPrim = 0;
            stop.mFrame = 16;
            then->mStops.push_back(stop);
            then->mTried.push_back({0, false});
            answer.mThenAnswer = then;
        }
        else if (ask.mThen)
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::ePass;
        }
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10, 20};
    view.Add(mud);
    view.Refresh();
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 20 && port.mLineLens.size() < 2; i++)
    {
        runner.Step(view);
        runner.Step(view);
    }
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 200) + "\n";
    }
    SCOPED_TRACE(all);
    ASSERT_GE(port.mLineLens.size(), 2u);
    EXPECT_EQ(port.mLineLens[1], 2u); // the near cell's line again
    EXPECT_TRUE(runner.Barred().empty());
}

// A step that does not move him (a lever pull) is chained too: the next step needs no place, it is asked from where the first ends, and when it fails
// from there the first is not played
TEST(BotCoreRunner, AStepThatStaysWhereHeIsIsNotPlayedWhenTheNextOneFailsFromItsEnd)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u);
        o.Add<FakeAction>("Hello", BotCore::Facts{switched}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
    });
    bool chained = false;
    port.mRespond = [&chained](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        if (ask.mThen)
        {
            chained = true;
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
            answer.mThenAnswer->mTried.push_back({0, false});
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 6; i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(chained);
    EXPECT_EQ(runner.Count().mSteps, 0); // the pull was not played
    bool failed = false;
    for (const std::string& line : port.mLogs)
    {
        failed = failed || line.find("fails from its end (cell 5)") != std::string::npos;
    }
    EXPECT_TRUE(failed);
}

// A parked goal is tried again when the world's facts are other than at the parking (no timer): here a switch changes between two plays of the step
TEST(BotCoreOwner, AParkedGoalIsTriedAgainOnlyWhenTheWorldHasChanged)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        if (view.IsTrue(BotCore::SwitchIs(5, 1)))
        {
            o.Add<FakeAction>("Rescue 8", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8)}, 1);
        }
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    view.Add(mud);
    port.mAnswer.mVerdict = Bot::Verdict::ePass;
    owner.Enter(view, -1, -1, true, 0);
    EXPECT_EQ(owner.Step(view), BotCore::Turn::eDone); // nothing can be done: parked
    EXPECT_NE(owner.Report(1, 0).find("given up: Rescued(8)"), std::string::npos);
    EXPECT_EQ(owner.Step(view), BotCore::Turn::eDone); // the world is the same: not tried again
    view.SetTrue(BotCore::Through(3)); // (he stands somewhere else, under a trap door: that is no other world)
    EXPECT_EQ(owner.Step(view), BotCore::Turn::eDone);
    view.SetTrue(BotCore::SwitchIs(5, 1));              // a switch changed: the goal is tried again, and now has a plan
    EXPECT_NE(owner.Step(view), BotCore::Turn::eDone);
}

// While a Slig is held, what is worth doing with it is done before the goal in hand goes on: two targets, each once, then the goal of the Mudokon
TEST(BotCoreOwner, AHeldSligIsUsedForEveryGoalOfTheListBeforeTheGoalInHandGoesOn)
{
    Bot::NavGraph map;
    TablePort port;
    const BotCore::Fact holds = BotCore::Holds(9);
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Kill one", BotCore::Facts{BotCore::Holds(9)}, BotCore::Facts{BotCore::Dead(1)}, 1);
        o.Add<FakeAction>("Kill two", BotCore::Facts{BotCore::Holds(9)}, BotCore::Facts{BotCore::Dead(2)}, 2);
        o.Add<FakeAction>("Rescue", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8)}, 3);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    view.Add(mud);
    BotCore::Sligger held;
    held.mId = 9;
    held.mHeld = true;
    view.Add(held);
    view.SetTrue(holds);
    owner.AddWorth(BotCore::Dead(1));
    owner.AddWorth(BotCore::Dead(2));
    port.mAnswer.mVerdict = Bot::Verdict::ePass;
    owner.Enter(view, -1, -1, true, 0);
    int puts = 0;
    for (int i = 0; i < 80; i++)
    {
        owner.Step(view);
        if (port.mPuts > puts) // the line just asked is played: its effect is in the game
        {
            puts = port.mPuts;
            view.SetTrue(!view.IsTrue(BotCore::Dead(1)) ? BotCore::Dead(1) : !view.IsTrue(BotCore::Dead(2)) ? BotCore::Dead(2) : BotCore::Rescued(8));
        }
    }
    std::string said;
    for (const std::string& line : port.mLogs)
    {
        if (line.find("with the held Slig") != std::string::npos)
        {
            said += line.substr(line.find("Dead")).substr(0, 7) + "|";
        }
    }
    EXPECT_NE(said.find("Dead(1)"), std::string::npos) << said;
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 110) + "\n";
    }
    EXPECT_NE(said.find("Dead(2)"), std::string::npos) << said << "\n" << all;
    EXPECT_EQ(said.find("Dead(1)"), said.rfind("Dead(1)")) << said; // none twice
}

// A Slig stands before the only Mudokon at every start. Before the way out he goes to take it over
TEST(BotCoreOwner, WithNobodyLeftToGetToHeTakesASligOverThatCanClearTheWay)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Rescue 8", BotCore::Facts{BotCore::HoldsNobody()}, BotCore::Facts{BotCore::Rescued(8)}, 1);
        o.Add<FakeAction>("Take", BotCore::Facts{}, BotCore::Facts{BotCore::Holds(7)}, 2);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    view.Add(mud);
    BotCore::Sligger guard;
    guard.mId = 7;
    guard.mGuid = Guid::NewGuid();
    guard.mFloorCell = 20;
    guard.mCamera = 0;
    view.Add(guard);
    view.PretendAt(BotCore::Who::Abe(), 3);
    port.mRespond = [&guard](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop dead;
        dead.mStart = ask.mStarts.mFirst;
        dead.mKind = Bot::StopKind::eAbeDead;
        dead.mBy = ReliveTypes::eSlig;
        dead.mByTlv = guard.mGuid;
        dead.mPrim = 0;
        answer.mStops.push_back(dead);
        answer.mTried.push_back({ask.mStarts.mFirst, false});
    };
    owner.Enter(view, -1, -1, true, 0);
    for (int i = 0; i < 200 && !Logged(port, "to clear the way"); i++)
    {
        owner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "goal Rescued(8)=1 parked")) << AllOf(port);
    EXPECT_TRUE(Logged(port, "Slig#7 is gone for, to clear the way")) << AllOf(port);
}

// On the way out he comes much nearer to a Mudokon than he ever was when it was given up: he turns to it again, however often that was
TEST(BotCoreOwner, NearerToAMudokonThanItWasEverGivenUpFromHeTurnsBackToIt)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 480, 40, 500, 104);
    way.mDestPath = 20;
    in.mFeatures.push_back(way);
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 1u);
    TablePort port;
    port.mAnswer.mVerdict = Bot::Verdict::eCantAsk;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    mud.mTalkCells = {8};
    view.Add(mud);
    const auto stepsAt = [&](BotCore::Cell cell) {
        view.PretendAt(BotCore::Who::Abe(), cell);
        port.mLogs.clear();
        for (int i = 0; i < 4; i++) // (asked, answered, and then he is between two lines)
        {
            owner.Step(view);
        }
        return Logged(port, "nearer to Rescued(8)");
    };
    view.PretendAt(BotCore::Who::Abe(), 0);
    owner.Enter(view, -1, 20, true, 0);
    EXPECT_FALSE(stepsAt(0));
    EXPECT_FALSE(stepsAt(1)); // (hardly nearer)
    EXPECT_TRUE(stepsAt(4));
    EXPECT_FALSE(stepsAt(4));
    EXPECT_TRUE(stepsAt(6));
    EXPECT_FALSE(stepsAt(2));
    EXPECT_FALSE(stepsAt(6)); // (as near as that it was given up once)
    EXPECT_TRUE(stepsAt(7));
}

// With the Mudokons wanted too, a kennel between him and one of them is worth emptying with the Slig he holds, before it has stopped a single try
TEST(BotCoreOwner, AKennelOnTheWayToAMudokonIsWorthAShotBeforeItHasStoppedAnything)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Rescue 8", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8)}, 1); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    mud.mCell = map.NodeAt(590, 260, false);
    mud.mTalkCells = {mud.mCell};
    view.Add(mud);
    BotCore::Sligger held;
    held.mId = 9;
    held.mHeld = true;
    held.mFloorCell = map.NodeAt(300, 260, false);
    view.Add(held);
    BotCore::Kennel kennel;
    kennel.mId = 81;
    kennel.mGuid = Guid::NewGuid();
    kennel.mCell = map.NodeAt(450, 260, false);
    view.Add(kennel);
    view.SetTrue({BotCore::Holds(9).mKey, 1});
    view.PretendAt(BotCore::Who::Abe(), map.NodeAt(275, 260, false));
    port.mAnswer.mVerdict = Bot::Verdict::eCantAsk;
    owner.Enter(view, -1, -1, true, 0);
    for (int i = 0; i < 5; i++)
    {
        owner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "worth: " + BotCore::FactText(BotCore::Dead(81)))) << AllOf(port);
}

// He stands at the way out with a Mudokon left behind: he looks for a way to it once more before he leaves, and only once
TEST(BotCoreOwner, AtTheWayOutHeGoesOnceMoreForWhoWasLeftBehind)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 230, 40, 250, 104);
    way.mDestPath = 20;
    in.mFeatures.push_back(way);
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 1u);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    view.Add(mud);
    view.PretendAt(BotCore::Who::Abe(), view.CellsOf({BotCore::PlaceKind::eExit, 0})[0]);
    port.mAnswer.mVerdict = Bot::Verdict::eCantAsk; // (he does not leave yet)
    owner.Enter(view, -1, 20, true, 0);
    for (int i = 0; i < 12; i++)
    {
        owner.Step(view);
    }
    const auto looks = std::count_if(port.mLogs.begin(), port.mLogs.end(), [](const std::string& line) { return line.find("goes for them once more") != std::string::npos; });
    EXPECT_EQ(looks, 1);
}

// On the way out with a Mudokon left behind, a Slig he takes over is used for what stood in the way to it, and then that Mudokon is gone for again, not the way out
TEST(BotCoreOwner, ASligTakenOverOnTheWayOutIsUsedForWhoWasLeftBehind)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 230, 40, 250, 104);
    way.mDestPath = 20;
    in.mFeatures.push_back(way);
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 1u);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Shoot", BotCore::Facts{BotCore::Holds(9)}, BotCore::Facts{BotCore::Dead(1)}, 1);
        o.Add<FakeAction>("Rescue 8", BotCore::Facts{BotCore::Dead(1)}, BotCore::Facts{BotCore::Rescued(8)}, 1);
        o.Add<FakeAction>("Out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5);
    });
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 1);
    BotCore::Mudokon mud;
    mud.mId = 8;
    view.Add(mud);
    owner.AddWorth(BotCore::Dead(1));
    port.mAnswer.mVerdict = Bot::Verdict::eCantAsk; // (he goes nowhere yet)
    owner.Enter(view, -1, 20, true, 0);
    for (int i = 0; i < 5; i++)
    {
        owner.Step(view);
    }
    ASSERT_TRUE(Logged(port, "1 Mudokons stay behind"));
    BotCore::WorldView holding = view;
    BotCore::Sligger held;
    held.mId = 9;
    held.mHeld = true;
    holding.Add(held);
    holding.SetTrue({BotCore::Holds(9).mKey, 1});
    for (int i = 0; i < 5; i++)
    {
        owner.Step(holding);
    }
    EXPECT_TRUE(Logged(port, "with the held Slig: Dead(1)=1 first"));
    holding.SetTrue(BotCore::Dead(1));
    port.mLogs.clear();
    for (int i = 0; i < 5; i++)
    {
        owner.Step(holding);
    }
    EXPECT_TRUE(Logged(port, "goal Rescued(8)=1 taken"));
}

// With only the way out wanted, what a Slig was taken over for comes before the shots it is worth, and a kennel of the list before that: its Slogs come as he goes by.
// Not one that the goal's own switch sets going. Once the goal is reached the shots are worth taking
TEST(BotCoreOwner, AKennelComesBeforeWhatASligWasTakenOverForAndASligDoesNot)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 230, 40, 250, 104);
    way.mDestPath = 20;
    in.mFeatures.push_back(way);
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 1u);
    for (const s32 kennel : {0, 81, 46}) // (its switch; 0: there is none)
    {
        TablePort port;
        BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Shoot", BotCore::Facts{BotCore::Holds(9)}, BotCore::Facts{BotCore::Dead(1)}, 1);
            o.Add<FakeAction>("Empty", BotCore::Facts{BotCore::Holds(9)}, BotCore::Facts{BotCore::Dead(2)}, 2);
            o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::Holds(9)}, BotCore::Facts{BotCore::SwitchIs(46, 1)}, 3);
            o.Add<FakeAction>("Take", BotCore::Facts{}, BotCore::Facts{BotCore::Holds(9)}, 4);
            o.Add<FakeAction>("Out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5);
        });
        BotCore::WorldView before(map); // (nobody is held yet: the goal is taken, and a Slig for it)
        BotCore::WorldView view(map);
        before.PretendAt(BotCore::Who::Abe(), 1);
        view.PretendAt(BotCore::Who::Abe(), 1);
        BotCore::Sligger held;
        held.mId = 9;
        held.mHeld = true;
        view.Add(held);
        view.SetTrue(BotCore::Holds(9));
        if (kennel != 0)
        {
            view.Add(BotCore::Kennel{2, Guid::NewGuid(), 0, 8, kennel});
        }
        owner.AddWorth(BotCore::Dead(1));
        owner.AddWorth(BotCore::Dead(2));
        owner.SetOrder({{BotCore::SwitchIs(46, 1)}});
        port.mAnswer.mVerdict = Bot::Verdict::ePass;
        owner.Enter(before, -1, 20, false, 0);
        owner.Step(before);
        for (int i = 0; i < 40 && !Logged(port, "ask Pull"); i++)
        {
            owner.Step(view);
        }
        std::string worth;
        std::string all;
        for (const std::string& line : port.mLogs)
        {
            worth += line.find("with the held Slig: ") != std::string::npos ? line.substr(line.find("Dead"), 7) : "";
            all += line.substr(0, 200) + "\n";
        }
        EXPECT_EQ(worth, kennel == 81 ? "Dead(2)" : "") << all; // (the kennel is not emptied by it, and he goes on with what it was taken over for all the same)
        EXPECT_NE(all.find("ask Pull"), std::string::npos) << all;
        view.SetTrue(BotCore::SwitchIs(46, 1));
        for (int i = 0; i < 20; i++)
        {
            owner.Step(view);
        }
        EXPECT_TRUE(Logged(port, "with the held Slig: Dead(1)=1"));
        EXPECT_NE(all.find("is held: "), std::string::npos) << all;
    }
}

// An exit that is walked through takes him before he stands in it: he goes to the cell before it, and holds the key of the side it lies on until he is out
TEST(BotCoreExit, AWalkedExitIsLeftFromTheCellBeforeIt)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 230, 40, 250, 104); // (over the first cell of the screen, x 240)
    way.mDestPath = 20;
    in.mFeatures.push_back(way);
    Bot::NavGraph map;
    map.Build(in);
    std::string cellsOfMap;
    for (const Bot::NavNode& node : map.Nodes())
    {
        cellsOfMap += std::to_string(node.mX) + "," + std::to_string(node.mY) + " ";
    }
    ASSERT_FALSE(map.Exits().empty()) << cellsOfMap;
    BotCore::WorldView view(map);
    const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eExit, 0});
    ASSERT_EQ(cells.size(), 1u);
    const s32 x = map.Nodes()[static_cast<std::size_t>(cells[0])].mX;
    EXPECT_GT(x, 250);
    EXPECT_LT(x, 250 + 25);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), cells[0]));
    BotCore::PossibleActions offers;
    BotCore::Exit::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0][0].mBits, static_cast<u32>(Bot::Btn::eLeft));
}

// While he falls or walks in he stands in no cell: no goal is given up for that, and once he stands the same goal is planned
TEST(BotCoreOwner, NothingIsGivenUpWhileHeStandsInNoCell)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        if (view.CellOf(BotCore::Who::Abe()) >= 0)
        {
            o.Add<FakeAction>("Rescue 8", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8)}, 1);
        }
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    view.Add(mud);
    owner.Enter(view, -1, -1, true, 0);
    for (int i = 0; i < 5; i++)
    {
        EXPECT_EQ(owner.Step(view), BotCore::Turn::eAsking);
    }
    EXPECT_EQ(port.mPuts, 0);
    EXPECT_EQ(owner.Report(1, 0).find("parked"), std::string::npos);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), 3));
    owner.Step(view);
    EXPECT_EQ(port.mPuts, 1);
}

// What a path's order names is taken first, in its order, however dear; what fails there is put off and the rest goes on, the cheapest first
TEST(BotCoreOwner, TheOrderOfThePathComesFirstAndWhatHasNoPlanIsPutOff)
{
    BotCore::Order order;
    std::string error;
    ASSERT_TRUE(BotCore::Order::Parse("# why\nsome_level/3\nswitch 9 1 # no lever here\ndead 5\nrescue 8\n\nsome_level/4\nrescue 6\n", order, error)) << error;
    Bot::NavGraph map;
    TablePort port;
    const BotCore::Facts goals = {BotCore::Dead(5), BotCore::Rescued(8), BotCore::Rescued(7)}; // (as they must come: 7 is the cheapest and is not named)
    BotCore::Owner owner(port, [&goals](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Shoot 5", BotCore::Facts{}, BotCore::Facts{goals[0]}, 90);
        o.Add<FakeAction>("Rescue 8", BotCore::Facts{}, BotCore::Facts{goals[1]}, 50);
        o.Add<FakeAction>("Rescue 7", BotCore::Facts{}, BotCore::Facts{goals[2]}, 1);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    view.Add(mud);
    mud.mId = 8;
    view.Add(mud);
    port.mAnswer.mVerdict = Bot::Verdict::ePass;
    owner.SetOrder(order.For("some_level/3", true));
    owner.Enter(view, -1, -1, true, 0);
    int puts = 0;
    for (int i = 0; i < 80; i++)
    {
        owner.Step(view);
        if (port.mPuts > puts && puts < static_cast<int>(goals.size()))
        {
            view.SetTrue(goals[static_cast<std::size_t>(puts)]); // the line just asked is played: its effect is in the game
            puts = port.mPuts;
        }
    }
    std::string taken;
    for (const std::string& line : port.mLogs)
    {
        const std::size_t at = line.find("goal ");
        if (at != std::string::npos)
        {
            taken += line.substr(at + 5, line.find(line.find("taken") != std::string::npos ? " taken" : " parked") - at - 5) + "|";
        }
    }
    EXPECT_EQ(taken, "Switch(9)=1|Dead(5)=1|Switch(9)=1|Rescued(8)=1|Switch(9)=1|Rescued(7)=1|"); // (the world is another after each goal: the switch is looked at again)
}

// A door of the hub wants a switch of this path: that is no line of the file, and whoever can be rescued comes before it, however far off (Scrabania's temple, path 8: beside the
// way to the people he ran off to the switch first, and had no way back). A line of the file comes before both, and with nobody to rescue the switch is what there is to do
TEST(BotCoreOwner, WhatAHubsDoorWantsComesAfterThePeople)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    const auto firstTaken = [&map](bool anybody, bool fromTheFile) {
        TablePort port;
        BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Light it", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(208, 1)}, 1);
            o.Add<FakeAction>("Rescue 7", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 90);
        });
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mTalkCells = {20};
        if (anybody)
        {
            view.Add(mud);
        }
        view.PretendAt(BotCore::Who::Abe(), 3);
        BotCore::Order::Wish wish;
        wish.mGoal = BotCore::SwitchIs(208, 1);
        wish.mText = "switch 208 1";
        wish.mAfterPeople = !fromTheFile;
        owner.SetOrder({wish});
        owner.Enter(view, -1, -1, true, 0);
        owner.Step(view);
        return Logged(port, "goal Rescued(7)=1 taken") ? 7 : Logged(port, "goal Switch(208)=1 taken") ? 208 : 0;
    };
    EXPECT_EQ(firstTaken(true, false), 7);
    EXPECT_EQ(firstTaken(true, true), 208);
    EXPECT_EQ(firstTaken(false, false), 208);
}

// A switch the order wants off after a rescue is off already when the path begins: that does not count, its turn comes after the rescue, which turned it on
TEST(BotCoreOwner, AGoalOfTheOrderIsDoneOnlyWhenItsTurnHasCome)
{
    Bot::NavGraph map;
    TablePort port;
    const BotCore::Fact off = BotCore::SwitchIs(5, 0);
    BotCore::Owner owner(port, [&off](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Rescue 8", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8)}, 5);
        o.Add<FakeAction>("Rescue 7", BotCore::Facts{off}, BotCore::Facts{BotCore::Rescued(7)}, 1);
        o.Add<FakeAction>("Lever", BotCore::Facts{}, BotCore::Facts{off}, 1);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    view.Add(mud);
    mud.mId = 8;
    view.Add(mud);
    port.mAnswer.mVerdict = Bot::Verdict::ePass;
    owner.SetOrder({{BotCore::Rescued(8)}, {off}, {BotCore::Rescued(7)}});
    owner.Enter(view, -1, -1, true, 0);
    for (int i = 0; i < 20 && port.mPuts == 0; i++)
    {
        owner.Step(view);
    }
    view.SetTrue(BotCore::Rescued(8)); // the line is played, and it turned the switch on
    view.SetTrue(BotCore::SwitchIs(5, 1));
    for (int i = 0; i < 20 && port.mPuts == 1; i++)
    {
        owner.Step(view);
    }
    std::string taken;
    for (const std::string& line : port.mLogs)
    {
        const std::size_t at = line.find("goal ");
        const std::size_t end = line.find(" taken");
        taken += at != std::string::npos && end != std::string::npos ? line.substr(at + 5, end - at - 5) + "|" : "";
    }
    EXPECT_EQ(taken, "Rescued(8)=1|Switch(5)=0|");
}

TEST(BotCoreOrder, ALineThatIsNoGoalIsAnError)
{
    BotCore::Order order;
    std::string error;
    EXPECT_FALSE(BotCore::Order::Parse("rescue 8\n", order, error)); // (no path yet)
    EXPECT_FALSE(BotCore::Order::Parse("a/1\nrescue\n", order, error));
    EXPECT_FALSE(BotCore::Order::Parse("a/1\nrescue 8 at once\n", order, error));
    EXPECT_FALSE(BotCore::Order::Parse("a/1\nwalk 8\n", order, error));
    EXPECT_TRUE(order.For("a/2", true).empty());
    EXPECT_TRUE(BotCore::Order::Parse("a/1\ntake 5\n", order, error));
    ASSERT_EQ(order.For("a/1", true).size(), 1u);
    EXPECT_EQ(order.For("a/1", true)[0].mGoal, BotCore::Holds(5));
    EXPECT_TRUE(BotCore::Order::Parse("a/1\ndefuse 5\n", order, error));
    EXPECT_EQ(order.For("a/1", true)[0].mHow, BotCore::How::eDefuse);
    EXPECT_FALSE(BotCore::Order::Parse("a/1\ncarry 5 6\n", order, error));
    EXPECT_TRUE(BotCore::Order::Parse("a/1\ncarry 3\n", order, error));
    EXPECT_EQ(order.For("a/1", true)[0].mGoal, BotCore::CarriesSoMany(3));
    EXPECT_EQ(order.For("a/1", true)[0].mText, "carry 3");
    EXPECT_TRUE(BotCore::Order::Parse("a/1\ncarry\n", order, error));
    EXPECT_EQ(order.For("a/1", true)[0].mGoal, BotCore::Thrown(BotCore::Throwing::eCarries));
    EXPECT_FALSE(BotCore::Order::Parse("a/1\nbring 5\n", order, error));
    EXPECT_TRUE(BotCore::Order::Parse("a/1\nbring 5 9\n", order, error));
    EXPECT_EQ(order.For("a/1", true)[0].mGoal, BotCore::WaitsBy(5, 9));
    EXPECT_TRUE(BotCore::Order::Parse("a/1\nthrow 5\n", order, error));
    EXPECT_EQ(order.For("a/1", true)[0].mGoal, BotCore::Dead(5));
    EXPECT_EQ(order.For("a/1", true)[0].mHow, BotCore::How::eThrow);
}

// A jump, and a fall that is caught, may end with his hands on a ledge: up is held until he stands there (the fact is looked at first: nothing is pressed when
// he has landed on his feet). A walk holds nothing
TEST(BotCoreLine, AfterAJumpUpIsHeldUntilHeStandsAndNotWhenHeStandsAlready)
{
    bool there = false;
    Bot::NavEdge hung;
    hung.mKind = Bot::EdgeKind::eFall;
    hung.mHung = true;
    Bot::NavEdge hop;
    hop.mKind = Bot::EdgeKind::eHop;
    Bot::NavEdge run;
    run.mKind = Bot::EdgeKind::eRunJump;
    Bot::NavEdge walk;
    walk.mKind = Bot::EdgeKind::eWalk;
    for (const Bot::NavEdge& edge : {hung, hop, run, walk})
    {
        const std::vector<Bot::LineStep> steps = BotCore::EdgeSteps(edge, Bot::NavNode(), [&there](const BotCore::Fact&) { return [&there]() { return there; }; });
        for (const bool stands : {false, true})
        {
            there = stands;
            Bot::LinePlayer player;
            // (the step that waits for him to be there: a jump's has the key, and the walk to the very cell comes after it)
            const auto held = std::find_if(steps.begin(), steps.end(), [](const Bot::LineStep& step) { return step.mUntilBits != 0; });
            player.Begin({held != steps.end() ? *held : steps.back()});
            Bot::AbeState abe;
            abe.mValid = true;
            abe.mMove = stands ? Bot::Move::eIdle : Bot::Move::eHang;
            u32 bits = 0;
            player.Turn(abe, bits);
            EXPECT_EQ(bits, stands || edge.mKind == Bot::EdgeKind::eWalk ? 0u : static_cast<u32>(Bot::Btn::eUp));
        }
    }
}

// The game gives a hanging Abe the floor line of the ledge he hangs by: he is in its cell only when he stands on it
TEST(BotCoreView, HangingByALedgeIsNotStandingOnIt)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    const Bot::World world;
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = map.Nodes()[2].mX;
    abe.mY = map.Nodes()[2].mY;
    abe.mMove = Bot::Move::eIdle;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::At(BotCore::Who::Abe(), 2)));
    abe.mMove = Bot::Move::eHang;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::At(BotCore::Who::Abe(), 2)));
}

// A Slig walks to the next screen while he is on his way to it: he is on its screen when he is on the one it is on then, not on the one it was on
TEST(BotCoreView, HeIsOnTheScreenOfASligOnlyWhereItIsNow)
{
    Bot::NavInput in;
    in.mCamW = 200;
    in.mCamH = 200;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = map.Nodes()[2].mX;
    abe.mY = map.Nodes()[2].mY;
    abe.mMove = Bot::Move::eIdle;
    Bot::World world;
    Bot::Entity slig;
    slig.mKind = Bot::EntityKind::eSlig;
    slig.mId = 5;
    slig.mX1 = slig.mX2 = abe.mX;
    slig.mY1 = slig.mY2 = abe.mY;
    world.mEntities.push_back(slig);
    const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 5});
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, there)); // (not made yet: where the path's data has it)
    Bot::SligAt now;
    now.mId = 5;
    now.mX = abe.mX + in.mCamW;
    now.mY = abe.mY;
    world.mSligs.push_back(now);
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, there));
    world.mSligs[0].mX = abe.mX;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, there));
}

// Two ways down, by the left end of the floor and by the right one: every start by the nearer dies in the fall, so the other is asked, from the narrowest width
TEST(BotCoreRunner, AWayNoStartGetsPastGivesWayToTheOtherOne)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(325, 110, 500, 110, 0));
    in.mLines.push_back(Line(250, 210, 610, 210, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(450, 110, false);
    const BotCore::Cell to = map.NodeAt(590, 210, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [&place](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<BotCore::Go>(BotCore::Who::Abe(), place); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
    view.Refresh();
    const auto falls = [&]() {
        for (const s32 edge : view.WayEdges(from, to))
        {
            if (map.Edges()[static_cast<std::size_t>(edge)].mKind != Bot::EdgeKind::eWalk)
            {
                return map.Edges()[static_cast<std::size_t>(edge)].mLeft ? std::string("left") : std::string("right");
            }
        }
        return std::string("none");
    };
    ASSERT_EQ(falls(), "right");
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMeatSaw;
            stop.mPrim = 2; // (after the walk to the edge: in the fall)
            stop.mFrame = 40 + i * i;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 60 && falls() == "right"; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(falls(), "left");
    EXPECT_EQ(runner.Count().mNevers, 0);
}

// The same two ways, and by the other one he is dead before he has set out, at every start: nothing of that way is to blame. The first was asked at the first widths only:
// before the never it is asked at the later ones
TEST(BotCoreRunner, WhereTheOtherWayFailsTooTheFirstOneHasItsLaterStarts)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(440, 110, 465, 110, 0)); // (too short to stop anywhere on it)
    in.mLines.push_back(Line(250, 210, 610, 210, 0));
    Bot::NavGraph map;
    map.Build(in);
    const auto above = std::find_if(map.Nodes().begin(), map.Nodes().end(), [](const Bot::NavNode& node) { return node.mY == 110; });
    ASSERT_NE(above, map.Nodes().end());
    const BotCore::Cell from = static_cast<BotCore::Cell>(above - map.Nodes().begin());
    const BotCore::Cell to = map.NodeAt(590, 210, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& now, BotCore::PossibleActions& o) { BotCore::Go::Find(now, o); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
    view.Refresh();
    const auto falls = [&]() {
        for (const s32 edge : view.WayEdges(from, to))
        {
            if (map.Edges()[static_cast<std::size_t>(edge)].mKind != Bot::EdgeKind::eWalk)
            {
                return map.Edges()[static_cast<std::size_t>(edge)].mLeft ? std::string("left") : std::string("right");
            }
        }
        return std::string("none");
    };
    ASSERT_EQ(falls(), "right");
    bool passed = false;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        if (falls() == "right" && ask.mStarts.mFirst > 80)
        {
            passed = true; // (what hung over the way is gone by then)
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            return;
        }
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMeatSaw;
            stop.mPrim = falls() == "left" ? -1 : 2; // (in the fall; by the other way before the line has begun)
            stop.mFrame = stop.mStart + 40 + i * 25; // (neither at one moment nor so long after each start)
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 2000 && !passed; i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(passed);
    EXPECT_TRUE(std::any_of(port.mLogs.begin(), port.mLogs.end(), [](const std::string& line) { return line.find("the other way fails at every start too") != std::string::npos; }));
    EXPECT_EQ(runner.Count().mNevers, 0);
}

// A Slog holds the floor between him and where he goes, and a door leads round it. Open, he is asked by the door; shut, what opens it is asked before the wide starts
// past the Slog; and shut with nothing that opens it, the way past the Slog is asked at every width as ever
TEST(BotCoreRunner, TheWayRoundAFloorAHunterHoldsComesBeforeTheNever)
{
    enum class Case : u8 { eOpen, eLever, eShut };
    for (const Case now : {Case::eOpen, Case::eLever, Case::eShut})
    {
        Bot::NavInput in;
        in.mCamW = 200;
        in.mCamH = 200;
        in.mLines.push_back(Line(0, 100, 610, 100, 0));
        Bot::NavGraph map;
        map.Build(in); // (once without the doors: each has to stand on a cell)
        const auto near = [&map](s32 x) {
            const auto it = std::min_element(map.Nodes().begin(), map.Nodes().end(), [x](const Bot::NavNode& l, const Bot::NavNode& r) { return std::abs(l.mX - x) < std::abs(r.mX - x); });
            return static_cast<BotCore::Cell>(it - map.Nodes().begin());
        };
        const auto at = [&](s32 x) {
            const Bot::NavNode& node = map.Nodes()[static_cast<std::size_t>(near(x))];
            return Feature(Bot::FeatureKind::eDoor, node.mX - 12, node.mY - 20, node.mX + 12, node.mY + 4);
        };
        Bot::NavFeature door = at(100);
        door.mA = 1;
        door.mB = 2;
        door.mDestPath = -1;
        door.mCamera = 3;
        door.mDestCamera = 7;
        door.mSwitch = 152;
        door.mStartClosed = true;
        door.mGuid = Guid::NewGuid();
        Bot::NavFeature out = at(500);
        out.mA = 2;
        out.mB = 1;
        out.mDestPath = -1;
        out.mCamera = 7;
        out.mDestCamera = 3;
        in.mFeatures = {door, out};
        map.Build(in);
        ASSERT_TRUE(std::any_of(map.Edges().begin(), map.Edges().end(), [](const Bot::NavEdge& edge) { return edge.mKind == Bot::EdgeKind::eDoor; }));
        const BotCore::Cell from = near(240);
        const BotCore::Cell to = near(590);
        Bot::World world;
        world.mSwitches[152] = now == Case::eOpen ? 1 : 0;
        const Bot::AbeState abe;
        BotCore::WorldView view(world, abe, map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = to;
        mud.mTalkCells = {to};
        view.Add(mud);
        BotCore::Hunter slog;
        slog.mId = 9;
        slog.mGuid = Guid::NewGuid();
        slog.mCell = near(375);
        view.Add(slog);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
        view.Refresh();
        TablePort port;
        BotCore::PossibleActions offers;
        const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
        const std::size_t kLever = 19; // (a line of a length no way has)
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<BotCore::Go>(BotCore::Who::Abe(), place);
            if (now == Case::eLever)
            {
                o.Add<FakeAction>("Lever", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(152, 1), BotCore::Changed(BotCore::NumberOfGuid(door.mGuid))}, kLever);
            }
        });
        const auto byTheDoor = [&]() {
            const std::vector<s32> way = view.WayEdges(from, to);
            return std::any_of(way.begin(), way.end(), [&map](s32 edge) { return map.Edges()[static_cast<std::size_t>(edge)].mKind == Bot::EdgeKind::eDoor; });
        };
        ASSERT_NE(map.Nodes()[static_cast<std::size_t>(from)].mX, map.Nodes()[static_cast<std::size_t>(to)].mX);
        ASSERT_FALSE(byTheDoor()); // (along the floor is nearer)
        bool lever = false;
        s32 widest = 0;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            lever = lever || ask.mLine.size() == kLever;
            widest = std::max(widest, ask.mStarts.mLast);
            answer = {};
            answer.mVerdict = Bot::Verdict::eNoWay;
            for (int i = 0; i < 3; i++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + i * 8;
                stop.mKind = Bot::StopKind::eAbeDead;
                stop.mBy = ReliveTypes::eSlog;
                stop.mByTlv = slog.mGuid;
                stop.mPrim = 0;
                stop.mFrame = 40 + i * i;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
        };
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        for (int i = 0; i < 400 && !lever && !byTheDoor() && runner.Step(view) == BotCore::Turn::eAsking; i++)
        {
        }
        EXPECT_EQ(byTheDoor(), now == Case::eOpen);
        EXPECT_EQ(lever, now == Case::eLever);
        EXPECT_EQ(widest > 80, now == Case::eShut) << widest; // (past the first two widths)
    }
}

// He stands where the nearer way down begins with a drop that scares the birds the next action needs: every gait begins with it, so one is asked for all of them. The
// way round it is asked before the birds are given up
TEST(BotCoreRunner, AWayThatScaresTheBirdsGivesWayToTheOtherOneAlsoWhereEveryGaitBeginsAlike)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(325, 110, 500, 110, 0));
    in.mLines.push_back(Line(250, 210, 610, 210, 0));
    Bot::NavGraph map;
    map.Build(in);
    const auto drop = std::find_if(map.Edges().begin(), map.Edges().end(), [](const Bot::NavEdge& e) { return e.mKind == Bot::EdgeKind::eFall && !e.mLeft; });
    ASSERT_NE(drop, map.Edges().end());
    const BotCore::Cell to = map.NodeAt(590, 210, false);
    const BotCore::Who abe = BotCore::Who::Abe();
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<BotCore::Go>(abe, place);
        o.Add<FakeAction>("Last", BotCore::Facts{BotCore::In(abe, place), BotCore::BirdsAt(9)}, BotCore::Facts{BotCore::Rescued(7)}, 1);
    });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::At(abe, drop->mFrom));
    view.SetTrue(BotCore::BirdsAt(9));
    view.Refresh();
    const auto drops = [&]() { return map.Edges()[static_cast<std::size_t>(view.WayEdges(drop->mFrom, to)[0])].mKind != Bot::EdgeKind::eWalk; }; // (else he walks to the other end)
    ASSERT_TRUE(drops());
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eKeepBroken;
            stop.mKeep = 0;
            stop.mPrim = 1;
            stop.mFrame = 40 + i * i;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 60 && drops(); i++)
    {
        runner.Step(view);
    }
    EXPECT_FALSE(drops());
    ASSERT_FALSE(port.mKeepCounts.empty());
    EXPECT_GT(port.mKeepCounts.back(), 0u); // (the birds are kept still)
}

// The same two ways down, and by the nearer a wait runs out the same number of turns after every start (the fall ends somewhere else than the map has it):
// that is a fault of the way, not of the action: before its never the other way is asked
TEST(BotCoreRunner, AWayThatFailsAlikeAtEveryStartGivesWayToTheOtherOneBeforeTheNever)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(325, 110, 500, 110, 0));
    in.mLines.push_back(Line(250, 210, 610, 210, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(450, 110, false);
    const BotCore::Cell to = map.NodeAt(590, 210, false);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [&place](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<BotCore::Go>(BotCore::Who::Abe(), place); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
    view.Refresh();
    const auto fallsLeft = [&]() {
        const std::vector<s32> way = view.WayEdges(from, to);
        return std::any_of(way.begin(), way.end(), [&map](s32 edge) { return map.Edges()[static_cast<std::size_t>(edge)].mKind != Bot::EdgeKind::eWalk && map.Edges()[static_cast<std::size_t>(edge)].mLeft; });
    };
    ASSERT_FALSE(fallsLeft());
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 4; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eFactNotTrue;
            stop.mPrim = 2; // (after the walk to the edge: in the fall)
            stop.mFrame = stop.mStart + 600;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 60 && !fallsLeft(); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(fallsLeft());
    EXPECT_EQ(runner.Count().mNevers, 0);
    EXPECT_EQ(runner.Count().mFaults, 0);
}

// A lever pulled from the trap door its own switch opens: he falls with the pull, so the ask has no tail to stay in (what comes after is asked as the way on);
// pulled from beside the door the tail is as ever
TEST(BotCoreRunner, APullThatOpensTheTrapDoorUnderHimIsNotAskedToStayThere)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 160, 300, 160, 0)); // (the door's own floor goes on from there)
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    Bot::NavFeature door = Feature(Bot::FeatureKind::eTrapDoor, 300, 160, 350, 180);
    door.mSwitch = 15;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell onIt = map.NodeAt(325, 160, false);
    const BotCore::Cell beside = map.NodeAt(275, 160, false);
    ASSERT_GE(map.Nodes()[static_cast<std::size_t>(onIt)].mTrapDoor, 0);
    ASSERT_LT(map.Nodes()[static_cast<std::size_t>(beside)].mTrapDoor, 0);
    for (const BotCore::Cell stand : {onIt, beside})
    {
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Lever lever;
        lever.mId = 1;
        lever.mSwitch = 15;
        lever.mValueAfterPull = 1;
        lever.mStands.push_back({stand, true});
        BotCore::Runner runner(port, offers, [&lever](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<BotCore::PullLever>(BotCore::Who::Abe(), lever); });
        BotCore::WorldView view(map);
        view.Add(lever);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), stand));
        view.Refresh();
        s32 safeAfter = -2;
        port.mRespond = [&safeAfter](const Bot::Ask& ask, Bot::Answer&) { safeAfter = ask.mSafeAfter; };
        runner.Begin(view, {BotCore::SwitchIs(15, 1)});
        runner.Step(view);
        ASSERT_NE(safeAfter, -2);
        EXPECT_EQ(safeAfter == 0, stand == onIt);
    }
}

// He lands a cell short of where the map puts the jump: he stands on that floor, which is enough to walk the rest; on another floor it is not
TEST(BotCoreView, OnTheFloorOfACellIsAnywhereOnItsStretch)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 400, 110, 0));
    in.mLines.push_back(Line(250, 210, 610, 210, 0));
    Bot::NavGraph map;
    map.Build(in);
    const Bot::World world;
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Bot::Move::eIdle;
    const BotCore::Cell shortOfIt = map.NodeAt(450, 210, false);
    abe.mX = map.Nodes()[static_cast<std::size_t>(shortOfIt)].mX;
    abe.mY = map.Nodes()[static_cast<std::size_t>(shortOfIt)].mY;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::OnFloorOf(map.NodeAt(500, 210, false))));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::OnFloorOf(map.NodeAt(300, 110, false))));
    abe.mMove = Bot::Move::eHang;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::OnFloorOf(map.NodeAt(500, 210, false))));
}

// A chant wakes a sleeping Slig and takes it over: it is offered as an awake one is, a dead or held one is not
TEST(BotCoreTakeOver, ASleepingSligCanBeTakenOver)
{
    Bot::NavGraph map;
    BotCore::WorldView view(map);
    BotCore::Sligger sleeper;
    sleeper.mId = 1;
    sleeper.mAwake = false;
    view.Add(sleeper);
    BotCore::Sligger dead;
    dead.mId = 2;
    dead.mAlive = false;
    view.Add(dead);
    BotCore::PossibleActions offers;
    BotCore::TakeOver::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Take over Slig#1");
}

// He rides a lift with a Mudokon that follows him only when it stands on the lift too
TEST(BotCoreLead, HeRidesWhenTheMudokonHasComeOntoTheLift)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    in.mLines.push_back(Line(240, 400, 600, 400, 0));
    for (const s32 y : {100, 400})
    {
        Bot::NavFeature stop = Feature(Bot::FeatureKind::eLiftStop, 400, y - 20, 474, y);
        in.mFeatures.push_back(stop);
    }
    Bot::NavGraph map;
    map.Build(in);
    std::string kinds;
    s32 lift = -1;
    for (std::size_t i = 0; i < map.Edges().size(); i++)
    {
        lift = lift < 0 && map.Edges()[i].mKind == Bot::EdgeKind::eLift ? static_cast<s32>(i) : lift;
    }
    ASSERT_GE(lift, 0);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.Edges()[static_cast<std::size_t>(lift)].mFrom));
    const BotCore::Line line = BotCore::Lead::LeadLine(view, 7, 9, map.Edges()[static_cast<std::size_t>(lift)].mTo, Bot::Gait::eWalk, false);
    std::size_t at = 0;
    while (at < line.size() && line[at].mKind != BotCore::Step::Kind::eEdge)
    {
        at++;
    }
    ASSERT_LT(at, line.size());
    ASSERT_GT(at, 0u);
    EXPECT_EQ(line[at - 1].mFact.mKey, BotCore::RidesWith(7).mKey);
    // (one that can not see walks on off the lift: it is told to wait, and he rides when it does)
    const BotCore::Line walked = BotCore::WalkIn::WithWaitsOnLifts(line, 7);
    ASSERT_EQ(walked.size(), line.size() + 2);
    EXPECT_EQ(walked[at - 1].mFact.mKey, BotCore::RidesWith(7).mKey);
    EXPECT_EQ(walked[at].mKind, BotCore::Step::Kind::eSay);
    EXPECT_EQ(walked[at + 1].mFact.mKey, BotCore::WaitsForAWord(7).mKey);
    EXPECT_EQ(walked[at + 2].mKind, BotCore::Step::Kind::eEdge);
}

// One that can not see is never led to a portal and left there (it walks on): the lead and the chant are one action for it
TEST(BotCoreLead, OneThatWalksOnIsWalkedIntoThePortalInOneLine)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Mudokon blind;
    blind.mId = 7;
    blind.mCell = map.NodeAt(300, 100, false);
    blind.mWalksOn = true;
    blind.mRescueSwitch = 12;
    view.Add(blind);
    BotCore::Mudokon seeing = blind;
    seeing.mId = 8;
    seeing.mWalksOn = false;
    view.Add(seeing);
    BotCore::Portal portal;
    portal.mId = 9;
    portal.mChantCells = {map.NodeAt(500, 100, false)};
    view.Add(portal);
    BotCore::PossibleActions leads;
    BotCore::Lead::Find(view, leads);
    for (const auto& lead : leads.All())
    {
        EXPECT_EQ(lead->Text().find("Mudokon#7"), std::string::npos) << lead->Text();
    }
    EXPECT_FALSE(leads.All().empty());
    BotCore::PossibleActions walks;
    BotCore::WalkIn::Find(view, walks);
    ASSERT_EQ(walks.All().size(), 1u);
    const BotCore::Action& walk = *walks.All()[0];
    EXPECT_EQ(walk.Text(), "Walk Mudokon#7 into portal#9");
    const BotCore::Facts changes = walk.ExpectedResult();
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Rescued(7)), changes.end());
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::SwitchIs(12, 1)), changes.end());
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), blind.mCell));
    const BotCore::Lines lines = walk.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines[0].back().mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(lines[0].back().mFact.mKey, BotCore::Rescued(7).mKey);
    EXPECT_EQ(lines[0][lines[0].size() - 2].mFact.mKey, BotCore::StandsBy(7, 9).mKey);
}

// A port that can look at a game: he stands in cell 5 of it
class LookingPort : public TablePort
{
public:
    explicit LookingPort(const Bot::NavGraph& map) : mMap(map) {}
    std::unique_ptr<BotCore::WorldView> Look() override
    {
        auto view = std::make_unique<BotCore::WorldView>(mMap);
        view->PretendAt(BotCore::Who::Abe(), 5);
        std::for_each(mTrue.begin(), mTrue.end(), [&view](const BotCore::Fact& fact) { view->SetTrue(fact); });
        return view;
    }
    BotCore::Facts mTrue; // what the look-ahead's world has besides

private:
    const Bot::NavGraph& mMap;
};

// A lever that turns back would always be a way on from itself: what he did there is not asked over again, nor is another action whose work it did as well
TEST(BotCoreWayOn, WhatWasJustDoneIsNoWayOn)
{
    Bot::NavGraph map;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    for (const std::vector<std::string>& done : {std::vector<std::string>{"Throw"}, std::vector<std::string>{"Pull"}, std::vector<std::string>{"Put away", "Pull"}})
    {
        LookingPort port(map);
        BotCore::PossibleActions offers;
        const auto pull = [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u); };
        const BotCore::Runner learned(port, offers, pull);
        BotCore::WayOn wayOn(port, {{switched, pull}}, learned, done);
        EXPECT_EQ(wayOn.Next(nullptr) == nullptr, done.back() == "Pull") << done.front();
    }
}

// A game with a hunter beside him where one step after the other can be done and none leaves him where he can stay: Step 1, from its end Step 2, and so on
class StepsWithAHunter
{
public:
    StepsWithAHunter()
    {
        Bot::NavInput in;
        in.mLines.push_back(Line(250, 110, 350, 110, 0));
        mMap.Build(in);
        mPort.mLook = [this]() {
            auto now = std::make_unique<BotCore::WorldView>(mMap);
            BotCore::Hunter hunter;
            hunter.mId = 9;
            hunter.mCell = 2;
            now->Add(hunter);
            now->PretendAt(BotCore::Who::Abe(), 1);
            return now;
        };
    }
    // As the Oracle does it: asked until one passes or there is no more to ask; one that goes on passes when something passes from its end
    bool Passes(const std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)>& next, s32 link)
    {
        Bot::Answer answer;
        for (std::shared_ptr<Bot::Ask> ask = next(nullptr); ask; ask = next(&answer))
        {
            mDone = link - 1;
            mDeepest = std::max(mDeepest, link);
            mAsks.push_back(*ask);
            answer = Bot::Answer();
            answer.mVerdict = mVerdict(link, ask->mSafeAfter > 0);
            answer.mTried.push_back({0, answer.mVerdict == Bot::Verdict::ePass});
            if (answer.mVerdict != Bot::Verdict::ePass)
            {
                Bot::Answer::Stop died;
                died.mKind = Bot::StopKind::eAbeDead;
                died.mFrame = 100 * link;
                answer.mStops.push_back(died);
                continue;
            }
            if (!ask->mOnlyWithThen)
            {
                return true;
            }
            mDone = link;
            if (Passes(ask->mMakeThen, link + 1))
            {
                return true;
            }
            mDone = link - 1;
            answer.mVerdict = Bot::Verdict::eCantStay;
        }
        return false;
    }
    bool Look()
    {
        const BotCore::Fact wanted = BotCore::Rescued(7);
        const auto step = [this, wanted](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Step " + std::to_string(mDone + 1), BotCore::Facts{}, BotCore::Facts{wanted}, 4u); };
        const BotCore::Runner learned(mPort, mOffers, step);
        mLook = std::make_unique<BotCore::WayOn>(mPort, std::vector<BotCore::Runner::Wanted>{{wanted, step}}, learned, std::vector<std::string>{}, true, -1, mFrom);
        return Passes([this](const Bot::Answer* answer) { return mLook->Next(answer); }, 1);
    }
    std::function<Bot::Verdict(s32 link, bool watched)> mVerdict;
    s32 mFrom = 1;
    Bot::NavGraph mMap;
    TablePort mPort;
    BotCore::PossibleActions mOffers;
    std::unique_ptr<BotCore::WayOn> mLook;
    std::vector<Bot::Ask> mAsks;
    s32 mDone = 0;
    s32 mDeepest = 0;
};

// He can not stay at the door, and the door is open to him from there: that is a way on, and it is played to the door without the stay
TEST(BotCoreWayOn, AStepHeCanNotStayAtTheEndOfIsAWayOnWhenTheNextOneLeaves)
{
    StepsWithAHunter game;
    game.mVerdict = [](s32 link, bool watched) { return link == 1 && watched ? Bot::Verdict::eCantStay : Bot::Verdict::ePass; };
    EXPECT_TRUE(game.Look()) << game.mPort.Said();
    ASSERT_GE(game.mAsks.size(), 3u);
    const Bot::Ask& door = game.mAsks[game.mAsks.size() - 2];
    EXPECT_EQ(door.mSafeAfter, 0);
    EXPECT_TRUE(door.mThenAtGoal);
    EXPECT_TRUE(door.mPlayOn);
    EXPECT_TRUE(Logged(game.mPort, "by Step 2"));
}

// One gait got him where the way on ends and the hunter there was the end of him at every start: with something on offer that kills it no other gait of that way is
// tried, he does not go there while it lives. With nothing to kill it by the next gait is asked as before
TEST(BotCoreWayOn, HeDoesNotGoWhereHeDiedAtEveryStartWhileWhoDidItCanBeKilled)
{
    for (const bool killable : {true, false})
    {
        StepsWithAHunter game;
        const BotCore::Fact wanted = BotCore::Rescued(7);
        const auto find = [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Go down", BotCore::Facts{}, BotCore::Facts{wanted}, 4u, 2u);
            killable ? void(o.Add<FakeAction>("Have it killed", BotCore::Facts{BotCore::SwitchIs(3, 1)}, BotCore::Facts{BotCore::Dead(9)}, 4u)) : void();
        };
        const BotCore::Runner learned(game.mPort, game.mOffers, find);
        BotCore::WayOn look(game.mPort, {{wanted, find}}, learned, {}, true);
        ASSERT_NE(look.Next(nullptr), nullptr);
        Bot::Answer answer;
        answer.mVerdict = Bot::Verdict::eCantStay;
        answer.mTried.push_back({0, false});
        Bot::Answer::Stop died;
        died.mKind = Bot::StopKind::eAbeDead;
        died.mInTail = true;
        answer.mStops.push_back(died); // (by the hunter of the fixture: its TLV is the one a stop names when none is set)
        EXPECT_EQ(look.Next(&answer) == nullptr, killable) << game.mPort.Said();
    }
}

// Nothing passes from the door: it is no way on, and what is said of it is how the ones he was to stay after had ended
TEST(BotCoreWayOn, AStepHeCanNotStayAtTheEndOfIsNoWayOnWhenNothingComesAfterIt)
{
    StepsWithAHunter game;
    game.mVerdict = [](s32 link, bool watched) { return link == 2 ? Bot::Verdict::eNoWay : watched ? Bot::Verdict::eCantStay : Bot::Verdict::ePass; };
    EXPECT_FALSE(game.Look()) << game.mPort.Said();
    const Bot::Answer last;
    ASSERT_EQ(game.mLook->Ended(last).mStops.size(), 1u);
    EXPECT_EQ(game.mLook->Ended(last).mStops[0].mFrame, 100);
}

// And where the look was not asked to go on past such a step, it is none (the first look at a switch: later moments and other ways come first)
TEST(BotCoreWayOn, ALookThatDoesNotGoOnTakesNoStepHeCanNotStayAtTheEndOf)
{
    StepsWithAHunter game;
    game.mFrom = BotCore::WayOn::kLastLinkThatGoesOn;
    game.mVerdict = [](s32, bool watched) { return watched ? Bot::Verdict::eCantStay : Bot::Verdict::ePass; };
    EXPECT_FALSE(game.Look());
    EXPECT_TRUE(std::none_of(game.mAsks.begin(), game.mAsks.end(), [](const Bot::Ask& ask) { return ask.mOnlyWithThen; }));
}

// A step that is stopped on its way, or one that leaves him where he can stay, asks nothing more than before
TEST(BotCoreWayOn, NothingIsAskedWithoutTheStayWhereTheStayIsNotWhatFails)
{
    for (const Bot::Verdict verdict : {Bot::Verdict::eNoWay, Bot::Verdict::ePass})
    {
        StepsWithAHunter game;
        game.mVerdict = [verdict](s32, bool) { return verdict; };
        EXPECT_EQ(game.Look(), verdict == Bot::Verdict::ePass);
        EXPECT_TRUE(std::none_of(game.mAsks.begin(), game.mAsks.end(), [](const Bot::Ask& ask) { return ask.mOnlyWithThen; }));
    }
}

// Every step can be done and he can stay after none: it is looked no further than the Oracle's chain is long
TEST(BotCoreWayOn, TheStepsWithoutAStayAreLookedAtNoDeeperThanTheChainOfTheOracle)
{
    StepsWithAHunter game;
    game.mVerdict = [](s32, bool watched) { return watched ? Bot::Verdict::eCantStay : Bot::Verdict::ePass; };
    EXPECT_FALSE(game.Look());
    EXPECT_EQ(game.mDeepest, static_cast<s32>(Bot::Oracle::kChainDeep));
}

// What stopped a look for the way on, and in which world and when, is in the log: the ones who read it see whether he had a chance there at all
TEST(BotCoreWayOn, WhatStopsALookIsInTheLog)
{
    Bot::NavGraph map;
    LookingPort port(map);
    BotCore::PossibleActions offers;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    const auto pull = [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u); };
    const BotCore::Runner learned(port, offers, pull);
    BotCore::WayOn wayOn(port, {{switched, pull}}, learned, {});
    ASSERT_NE(wayOn.Next(nullptr), nullptr);
    Bot::Answer answer;
    answer.mVerdict = Bot::Verdict::eNoWay;
    for (const s32 start : {8, 0})
    {
        Bot::Answer::Stop died;
        died.mStart = start;
        died.mKind = Bot::StopKind::eAbeDead;
        died.mFrame = 10 + start / 8;
        died.mPrim = 0;
        died.mX = 212;
        died.mY = 101;
        answer.mStops.push_back(died);
        answer.mTried.push_back({start, false});
    }
    port.mFrame = 865;
    wayOn.Next(&answer);
    const std::string expected = "looked from f=865: verdict 1, 2 tried, start 8 kind 2 " + std::string(ReliveTypeName(ReliveTypes::eNone)) + " step 0 frame 11 at 212,101, the last at frame 11";
    EXPECT_TRUE(Logged(port, expected)) << port.Said();
}

// The body he holds is in danger where it stands when it dies there before a line of it has begun (a drill over it). One that walks into its end says nothing against that place, nor against what
// brought it there: a Slig that is called harms nobody. He himself is another matter: whoever ends him was there
TEST(BotCoreWayOn, TheBodyHeHoldsIsInDangerOnlyWhereItDiesStandingStill)
{
    struct Death final
    {
        Bot::StopKind mKind;
        s32 mPrim;
        bool mHarmed;
    };
    for (const Death& death : {Death{Bot::StopKind::eDrivenDead, -1, true}, Death{Bot::StopKind::eDrivenDead, 2, false}, Death{Bot::StopKind::eAbeDead, 2, true}})
    {
        Bot::NavGraph map;
        LookingPort port(map);
        BotCore::PossibleActions offers;
        const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
        const auto pull = [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u); };
        const BotCore::Runner learned(port, offers, pull);
        BotCore::WayOn wayOn(port, {{switched, pull}}, learned, {});
        ASSERT_NE(wayOn.Next(nullptr), nullptr);
        Bot::Answer answer;
        answer.mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop died;
        died.mKind = death.mKind;
        died.mPrim = death.mPrim;
        answer.mStops.push_back(died);
        answer.mTried.push_back({0, false});
        wayOn.Next(&answer);
        EXPECT_EQ(wayOn.Harmed(), death.mHarmed) << static_cast<s32>(death.mKind) << " " << death.mPrim;
    }
}

// It goes along one edge of the map
class FakeWay final : public FakeAction
{
public:
    FakeWay(std::string text, BotCore::Facts changes, s32 edge) : FakeAction(std::move(text), {}, std::move(changes), 1), mEdge(edge) {}
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {{BotCore::Step::Edge(mEdge)}}; }

private:
    s32 mEdge;
};

// A lever wakes a Slog, and the way on from there hops over a mine: the Slog has him at every start, nobody dies on the mine. With nothing else to do about the Slog the
// mine is what the never is about too, and the plan begins with it; when something draws the Slog off, that is the plan, and the mine is not named
TEST(BotCoreRunner, ANeverNamesTheMineItsWayHopsOver)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavFeature mine = Feature(Bot::FeatureKind::eHazard, 400, 90, 424, 114);
    mine.mSwitch = Bot::World::HazardSwitch(400u);
    mine.mGuid = Guid::NewGuid();
    in.mFeatures.push_back(mine);
    Bot::NavGraph map;
    map.Build(in);
    const auto x = [&map](s32 cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mX; };
    const auto over = std::find_if(map.Edges().begin(), map.Edges().end(), [&x](const Bot::NavEdge& e) { return e.mKind == Bot::EdgeKind::eHop && x(e.mFrom) < 390 && x(e.mTo) > 425; });
    ASSERT_NE(over, map.Edges().end());
    const s32 edge = static_cast<s32>(over - map.Edges().begin());
    const Guid slog = Guid::NewGuid();
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    for (const bool drawnOff : {false, true})
    {
        LookingPort port(map);
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u);
            o.Add<FakeAction>("Defuse", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(mine.mGuid))}, 3u);
            drawnOff ? o.Add<FakeAction>("Draw off", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slog))}, 3u) : void();
        });
        runner.SetAfterwards([edge](const BotCore::WorldView&) {
            return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [edge](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeWay>("On", BotCore::Facts{BotCore::Rescued(7)}, edge); }}};
        });
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eSlog;
            stop.mById = slog;
            stop.mByTlv = slog;
            std::shared_ptr<Bot::Ask> then = ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr;
            answer.mThenAnswer = then ? std::make_shared<Bot::Answer>() : nullptr;
            for (int asks = 0; then && asks < 400; asks++)
            {
                answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
                answer.mThenAnswer->mStops = {stop};
                answer.mThenAnswer->mTried = {{0, false}};
                answer.mThenAnswer->mNever.mKey = port.mKey;
                then = ask.mMakeThen(answer.mThenAnswer.get());
            }
        };
        BotCore::WorldView view(map);
        view.PretendAt(BotCore::Who::Abe(), 5);
        runner.Begin(view, {switched});
        const auto planned = [&port](const std::string& first) { return Logged(port, "plan: " + first + " > Pull"); };
        for (int i = 0; i < 60 && !planned("Defuse") && !planned("Draw off"); i++)
        {
            runner.Step(view);
        }
        EXPECT_EQ(planned("Defuse"), !drawnOff) << port.Said();
        EXPECT_EQ(planned("Draw off"), drawnOff) << port.Said();
        ASSERT_EQ(runner.Nevers().size(), 1u);
        EXPECT_EQ(runner.Nevers()[0].mStoppers.size(), drawnOff ? 1u : 2u);
    }
}

// He is stranded after a switch and no answer names who it was: the game may have something dead without an id, and that is not him. The never holds, he does not
// plan the same pull again without end
TEST(BotCoreRunner, ANeverThatNamesNobodyIsNotOverForADeadThingWithoutAnId)
{
    Bot::NavGraph map;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    LookingPort port(map);
    port.mKeyOf = [](const Guid& tlv) { return tlv == Guid{} ? BotCore::AskPort::kGoneForGood : 7u; };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u); });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        std::shared_ptr<Bot::Ask> then = ask.mMakeThen(nullptr);
        ASSERT_TRUE(then);
        answer.mThenAnswer = std::make_shared<Bot::Answer>();
        answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        answer.mThenAnswer->mStops.push_back(stop);
        answer.mThenAnswer->mTried.push_back({0, false});
        for (int asks = 0; then; asks++)
        {
            ASSERT_LT(asks, 100);
            then = ask.mMakeThen(answer.mThenAnswer.get());
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {switched});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 60 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "STRANDED"));
    EXPECT_FALSE(Logged(port, "is over"));
    EXPECT_NE(runner.Why().find("no plan"), std::string::npos) << runner.Why();
}

// A lever turns a saw's switch to and fro, and he gets past it neither way: it is pulled once and back, and then that is no plan any more. What does away with the saw still is
TEST(BotCoreRunner, ALeverWhoseTwoWaysBothFailIsNotPulledForEver)
{
    for (const bool canThrow : {false, true})
    {
        Bot::NavGraph map;
        TablePort port;
        const Guid saw = Guid::NewGuid();
        BotCore::PossibleActions offers;
        BotCore::WorldView view(map);
        s32 pulls = 0;
        bool sawIsGone = false;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Go past", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 1u);
            o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(37, 1 - pulls % 2), BotCore::Changed(BotCore::NumberOfGuid(saw))}, 3u);
            pulls > 1 && canThrow ? o.Add<FakeAction>("Throw", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(saw))}, 5u) : void();
        });
        port.mKeyOf = [&](const Guid&) { return sawIsGone ? 9ull : 5ull; };
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            const bool fails = ask.mLine.size() == 1 && !sawIsGone;
            answer.mVerdict = fails ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            pulls += ask.mLine.size() == 3 ? 1 : 0;
            port.mSwitches[37] = pulls % 2;
            view.SetTrue(BotCore::SwitchIs(37, pulls % 2));
            sawIsGone = sawIsGone || ask.mLine.size() == 5;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMeatSaw;
            stop.mById = stop.mByTlv = saw;
            fails ? answer.mStops.push_back(stop) : void();
            answer.mTried.push_back({0, !fails});
        };
        BotCore::Lever lever;
        lever.mId = 1003;
        lever.mSwitch = 37;
        lever.mHangs.push_back(BotCore::NumberOfGuid(saw));
        view.Add(lever);
        view.PretendAt(BotCore::Who::Abe(), 5);
        view.SetTrue(BotCore::SwitchIs(37, 0));
        runner.Begin(view, {BotCore::Rescued(7)});
        BotCore::Turn turn = BotCore::Turn::eAsking;
        for (int i = 0; i < 400 && turn == BotCore::Turn::eAsking && pulls < 6; i++)
        {
            turn = runner.Step(view);
        }
        EXPECT_EQ(pulls, 2) << port.Said();
        EXPECT_TRUE(Logged(port, "holds again")) << port.Said();
        EXPECT_EQ(sawIsGone, canThrow) << port.Said();
        EXPECT_EQ(Logged(port, "plan: Throw > Go past"), canThrow) << port.Said();
    }
}

// What bars the way untried is no failure: he has turned the switch, and what hangs on it (a lift, a portal) is some turns in coming. The way is asked again, and not given up as
// one that failed both ways (Paramonia, path 7: he sang the lift up, it was still on its way, and he walked out without his beast)
TEST(BotCoreRunner, AWayStillBarredJustAfterTheSwitchWasTurnedHasNotFailedTheOtherWay)
{
    const auto widthBefore = gPsxDisplay.mWidth;
    gPsxDisplay.mWidth = 640; // (who runs into a portal is told by the display's width)
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    in.mLines.push_back(Line(1350, 260, 1600, 260, 0));
    Bot::NavFeature portal = Feature(Bot::FeatureKind::ePortal, 500, 250, 524, 274);
    portal.mId = 4015;
    portal.mDestPath = -1;
    portal.mDestCamera = 7;
    portal.mSwitch = 198;
    portal.mGuid = Guid::NewGuid();
    in.mFeatures.push_back(portal);
    Bot::NavFeature exit = Feature(Bot::FeatureKind::ePortalExit, 1400, 250, 1424, 274);
    exit.mCamera = 7;
    in.mFeatures.push_back(exit);
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    s32 pulls = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        pulls += ask.mLine.size() == 3 ? 1 : 0;
        port.mSwitches[198] = pulls % 2;
    };
    const BotCore::Place far{BotCore::PlaceKind::eLeverStand, 3};
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(77, 1 - pulls % 2), BotCore::Changed(BotCore::NumberOfGuid(portal.mGuid))}, 3u);
        o.Add<BotCore::Go>(BotCore::Who::Abe(), far, 0, view.GoesByAKennel(far));
    });
    const auto world = [&]() {
        BotCore::WorldView view(Bot::World(), Bot::AbeState(), map); // (the portal is not made yet, though the switch is on)
        BotCore::Lever lever;
        lever.mId = 3;
        lever.mStands.push_back({map.NodeAt(1500, 260, false), true});
        view.Add(lever);
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(275, 260, false));
        view.SetTrue(BotCore::SwitchIs(77, pulls % 2));
        return view;
    };
    runner.Begin(world(), {BotCore::In(BotCore::Who::Abe(), far)});
    for (int i = 0; i < 40 && !(pulls == 1 && Logged(port, "is over") && !runner.Nevers().empty()); i++)
    {
        runner.Step(world());
    }
    EXPECT_EQ(pulls, 1) << port.Said();
    ASSERT_EQ(runner.Nevers().size(), 1u) << port.Said();
    EXPECT_FALSE(runner.Nevers()[0].mFailedBothWays) << port.Said();
    EXPECT_FALSE(Logged(port, "no plan")) << port.Said();
    gPsxDisplay.mWidth = widthBefore;
}

// A lever has opened the gate on his way, and a hunter it can shut in stops him beyond it. The lever once more would change the hunter, and shut the gate on that same way: that is no
// plan. What draws the hunter off is, though it costs more (Mudanchee's vault, path 4)
TEST(BotCoreRunner, AGateOpenedForAWayIsNotShutAgainOnTheWayThere)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 260, 610, 260, 0)};
    Bot::NavFeature gate = Feature(Bot::FeatureKind::eBarrier, 450, 230, 474, 260);
    gate.mSwitch = 121;
    gate.mStartClosed = true;
    gate.mSolid = true;
    gate.mGuid = Guid::NewGuid();
    in.mFeatures = {gate};
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    const Guid hunter = Guid::NewGuid();
    s32 pulls = 0;
    bool drawnOff = false;
    port.mKeyOf = [&](const Guid& id) { return id == hunter ? (drawnOff ? 9ull : 5ull) : 0ull; };
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        const bool fails = ask.mLine.size() != 3 && ask.mLine.size() != 5 && !drawnOff;
        answer.mVerdict = fails ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        pulls += ask.mLine.size() == 3 ? 1 : 0;
        port.mSwitches[121] = pulls % 2;
        drawnOff = drawnOff || ask.mLine.size() == 5;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eScrab;
        stop.mById = stop.mByTlv = hunter;
        fails ? answer.mStops.push_back(stop) : void();
        answer.mTried.push_back({0, !fails});
    };
    const BotCore::Place far{BotCore::PlaceKind::eLeverStand, 3};
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(121, 1 - pulls % 2), BotCore::Changed(BotCore::NumberOfGuid(gate.mGuid)), BotCore::Changed(BotCore::NumberOfGuid(hunter))}, 3u);
        pulls > 0 ? o.Add<FakeAction>("Draw it off", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(hunter))}, 5u) : void();
        o.Add<BotCore::Go>(BotCore::Who::Abe(), far, 0, view.GoesByAKennel(far));
    });
    const auto world = [&]() {
        BotCore::WorldView view(Bot::World(), Bot::AbeState(), map);
        BotCore::Lever lever;
        lever.mId = 3;
        lever.mStands.push_back({map.NodeAt(575, 260, false), true});
        view.Add(lever);
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(275, 260, false));
        view.SetTrue(BotCore::SwitchIs(121, pulls % 2));
        return view;
    };
    runner.Begin(world(), {BotCore::In(BotCore::Who::Abe(), far)});
    for (int i = 0; i < 400 && !drawnOff && pulls < 3; i++)
    {
        runner.Step(world());
    }
    EXPECT_EQ(pulls, 1) << port.Said();
    EXPECT_TRUE(drawnOff) << port.Said();
}

// The last action of a goal turns a switch, and what is wanted after it kills him from there at every start: the lever is not pulled
TEST(BotCoreRunner, ASwitchIsNotTurnedWhenItLeavesHimNoWayOn)
{
    Bot::NavGraph map;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    for (const bool wayOn : {false, true})
    {
        LookingPort port(map);
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u); });
        runner.SetAfterwards([](const BotCore::WorldView&) {
            return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
        });
        port.mRespond = [wayOn, &port](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            // (as the Oracle does it, in the world the lever has made: asked until one passes or there is no more to ask)
            ASSERT_TRUE(ask.mMakeThen);
            std::shared_ptr<Bot::Ask> then = ask.mMakeThen(nullptr);
            ASSERT_TRUE(then);
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = wayOn ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            answer.mThenAnswer->mStops.push_back(stop);
            answer.mThenAnswer->mTried.push_back({0, false});
            answer.mThenAnswer->mNever.mKey = port.mKey; // (nothing changes what stopped him)
            for (int asks = 0; !wayOn && then; asks++)
            {
                ASSERT_LT(asks, 100);
                then = ask.mMakeThen(answer.mThenAnswer.get());
            }
        };
        BotCore::WorldView view(map);
        view.PretendAt(BotCore::Who::Abe(), 5);
        runner.Begin(view, {switched});
        BotCore::Turn turn = BotCore::Turn::eAsking;
        for (int i = 0; i < 60 && turn == BotCore::Turn::eAsking; i++) // (he sets out later some times first: nothing is played, so nothing is turned)
        {
            turn = runner.Step(view);
        }
        EXPECT_EQ(Logged(port, "STRANDED"), !wayOn);
        // (a never like any other: nothing was played, and he is stuck only for want of another plan)
        EXPECT_EQ(Logged(port, "never: Pull"), !wayOn);
        EXPECT_EQ(runner.Why().find("no plan") != std::string::npos, !wayOn) << runner.Why();
        if (!wayOn)
        {
            EXPECT_EQ(runner.Count().mSteps, 0);
        }
    }
}

// The lines of a pull that is asked whole and passes, with every way on from there stopped at one frame by what kills him: how the asks after the first went
static std::vector<Bot::Ask> PullsWhereEveryWayOnEndsAt(s32 frame, std::string& said, const Bot::NavGraph& map = Bot::NavGraph(), BotCore::Cell at = 5, const BotCore::Facts& andMore = {})
{
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    BotCore::Facts changes = {switched};
    changes.insert(changes.end(), andMore.begin(), andMore.end());
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Pull", BotCore::Facts{}, changes, 4u); });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    std::vector<Bot::Ask> asks;
    port.mRespond = [frame, &asks](const Bot::Ask& ask, Bot::Answer& answer) {
        asks.push_back(ask);
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        for (std::shared_ptr<Bot::Ask> then = ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr; then; then = ask.mMakeThen(answer.mThenAnswer.get()))
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mFrame = frame;
            answer.mThenAnswer->mStops.push_back(stop);
            answer.mThenAnswer->mTried.push_back({0, false});
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), at);
    runner.Begin(view, {switched});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 60 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_EQ(runner.Count().mSteps, 0); // (nothing of it is played)
    said = port.Said();
    return asks;
}

// He is watched for forty turns after the pull and has ten left to live then: those turns were his to go in, so the way on is looked for from the moment of the pull. When he
// dies later than he was watched for, the turns are not what he lacks: it is a never
TEST(BotCoreRunner, ASwitchAfterWhoseWatchHeIsAsGoodAsDeadIsAskedAgainWithoutTheWatch)
{
    std::string said;
    const std::vector<Bot::Ask> soon = PullsWhereEveryWayOnEndsAt(BotCore::Widen::Tail() - 1, said);
    const auto without = std::find_if(soon.begin(), soon.end(), [](const Bot::Ask& ask) { return ask.mThenAtGoal; });
    ASSERT_NE(without, soon.end()) << said;
    EXPECT_NE(without, soon.begin());
    EXPECT_EQ(without->mSafeAfter, 0);
    EXPECT_TRUE(without->mOnlyWithThen);
    EXPECT_EQ(without->mStarts.mFirst, 0); // (from the first moment on again)
    EXPECT_TRUE(std::all_of(without, soon.end(), [](const Bot::Ask& ask) { return ask.mThenAtGoal; })); // (once: it does not go back to the other)
    EXPECT_NE(said.find("STRANDED"), std::string::npos) << said;
    const std::vector<Bot::Ask> late = PullsWhereEveryWayOnEndsAt(BotCore::Widen::Tail(), said);
    EXPECT_TRUE(std::none_of(late.begin(), late.end(), [](const Bot::Ask& ask) { return ask.mThenAtGoal; })) << said;
    EXPECT_NE(said.find("STRANDED"), std::string::npos) << said;
}

// The pull opens the trap door under him and whoever hunts below has him at every moment of every way on, however long that takes: it is asked once more as far as the moment his feet
// touch, and the way on is looked for from there, not from where he stands
TEST(BotCoreRunner, APullThatDropsHimAmongHuntersIsGoneOnFromAsHeLands)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(256, 100, 400, 100, 0), Line(450, 100, 624, 100, 0), Line(256, 200, 624, 200, 0)};
    Bot::NavFeature door = Feature(Bot::FeatureKind::eTrapDoor, 400, 100, 450, 120);
    door.mSwitch = 200;
    door.mStartClosed = true;
    in.mFeatures = {door};
    Bot::NavGraph map;
    map.Build(in);
    const s32 on = map.NodeAt(425, 100, false);
    ASSERT_GE(on, 0);
    std::string said;
    const std::vector<Bot::Ask> asks = PullsWhereEveryWayOnEndsAt(3 * BotCore::Widen::Tail(), said, map, on, {BotCore::SwitchIs(200, 1)});
    const auto lands = std::find_if(asks.begin(), asks.end(), [](const Bot::Ask& ask) { return ask.mThenAtGoal; });
    ASSERT_NE(lands, asks.end()) << said;
    EXPECT_NE(lands, asks.begin());
    EXPECT_TRUE(static_cast<bool>(asks.begin()->mComesDown));
    EXPECT_FALSE(static_cast<bool>(lands->mComesDown));
    EXPECT_EQ(lands->mSafeAfter, 0);
    EXPECT_EQ(lands->mLine.size(), asks.begin()->mLine.size()); // (the line is the same: it ends as he is down)
}

// The lever can be pulled from two cells, and from the one he is in the pull is the end of him: a rock comes down there. The other side is tried before the lever is given up
TEST(BotCoreRunner, ASwitchThatIsHisEndFromOneCellIsTriedFromTheOthers)
{
    Bot::NavGraph map;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{switched}, 4u);
    });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        std::shared_ptr<Bot::Ask> then = ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr;
        if (!then)
        {
            return;
        }
        answer.mThenAnswer = std::make_shared<Bot::Answer>();
        answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        answer.mThenAnswer->mStops.push_back(stop);
        answer.mThenAnswer->mTried.push_back({0, false});
        for (int asks = 0; then && asks < 100; asks++)
        {
            then = ask.mMakeThen(answer.mThenAnswer.get());
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {5, 12};
    view.Add(mud);
    view.Refresh();
    runner.Begin(view, {switched});
    for (int i = 0; i < 60 && !Logged(port, "never from cell 5: Pull fails from there") && !Logged(port, "never: Pull"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "never from cell 5: Pull fails from there"));
    EXPECT_FALSE(Logged(port, "never: Pull"));
    EXPECT_FALSE(Logged(port, "STRANDED"));
    EXPECT_EQ(runner.Count().mSteps, 0); // nothing was played
}

// Put back from his end by a thing that is on no screen (a rock out of its spawner): the never holds under the thing's state and its switch's in the world he was put back
// to, once and for all, and is over when either has changed
TEST(BotCoreRunner, WhatIsOwedToAThingOnNoScreenHoldsUnderItsStateInTheWorldHeWasPutBackTo)
{
    Bot::NavGraph map;
    TablePort port;
    port.mKey = 77;
    const BotCore::WorldView view(map);
    BotCore::WayBack back;
    Bot::Answer::Stop by;
    by.mBy = ReliveTypes::eRockSpawner;
    by.mById = Guid::NewGuid();
    by.mByTlv = Guid::NewGuid();
    std::string what;
    back.Keep(Bot::Checkpoint(), "Pull lever#5001", -1);
    ASSERT_TRUE(back.ChooseAfterHisEnd(view, by, what));
    ASSERT_LT(back.Owed(view)[0].mStoppers[0].mScreen, 0);
    back.KeyTheThings(port);
    const BotCore::Never::Stopper owed = back.Owed(view)[0].mStoppers[0];
    EXPECT_EQ(port.mKeyTlv, by.mByTlv);
    EXPECT_EQ(owed.mObject, 77u);
    EXPECT_EQ(owed.mKey, BotCore::Runner::KeyOf(port, owed));
    port.mKey = 78;
    EXPECT_NE(owed.mKey, BotCore::Runner::KeyOf(port, owed));
    back.KeyTheThings(port); // (he comes into the path again: the debt is as old as it was)
    EXPECT_EQ(back.Owed(view)[0].mStoppers[0].mKey, owed.mKey);
}

// Put back from his end by a hunter with a gate on its floor that a lever turns, whichever way: owed is that the gate's switch is turned, for it stays on its screen. With the
// gates of two levers on its floor each of the two ends it
TEST(BotCoreRunner, WhatIsOwedToAHunterByAGateHangsOnTheGatesSwitch)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    enum class Gate : u8 { eNone, eLetsItOut, eShutsItIn };
    for (const Gate gate : {Gate::eNone, Gate::eLetsItOut, Gate::eShutsItIn})
    {
        BotCore::Hunter scrab;
        scrab.mId = 9;
        scrab.mGuid = Guid::NewGuid();
        scrab.mCell = map.NodeAt(300, 110, false);
        BotCore::Lever lever;
        lever.mId = 4;
        lever.mSwitch = 162;
        std::vector<u32>& list = gate == Gate::eLetsItOut ? lever.mLetsOut : lever.mShutsIn;
        list.insert(list.end(), gate == Gate::eNone ? 0 : 1, BotCore::NumberOfGuid(scrab.mGuid));
        BotCore::WorldView view(map);
        view.Add(scrab);
        BotCore::Lever other = lever; // (it comes first)
        other.mId = 3;
        other.mSwitch = 161;
        view.Add(other);
        view.Add(lever);
        Bot::Answer::Stop by;
        by.mBy = ReliveTypes::eScrab;
        by.mById = scrab.mGuid;
        by.mByTlv = scrab.mGuid;
        std::string what;
        BotCore::WayBack back;
        back.Keep(Bot::Checkpoint(), "Go", -1);
        ASSERT_TRUE(back.ChooseAfterHisEnd(view, by, what));
        const BotCore::Never::Stopper owed = back.Owed(view)[0].mStoppers[0];
        EXPECT_GE(owed.mScreen, 0);
        using Gates = std::vector<std::pair<s32, bool>>;
        EXPECT_EQ(owed.mGates, gate == Gate::eNone ? Gates{} : (Gates{{161, false}, {162, false}})) << static_cast<s32>(gate);
    }
}

// He does not go through the bites of what he can have killed first: the ask of an action names those that another action on offer kills, not the others, and the
// action that kills them is asked without that
TEST(BotCoreRunner, AnAskMindsTheBitesOfThoseAnotherActionOnOfferKills)
{
    Bot::NavGraph map;
    const BotCore::Fact there = BotCore::SwitchIs(5, 1);
    LookingPort port(map);
    BotCore::Hunter fleech;
    fleech.mId = 8;
    fleech.mGuid = Guid::NewGuid();
    BotCore::Hunter other;
    other.mId = 9;
    other.mGuid = Guid::NewGuid();
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{there}, 4u);
        o.Add<FakeAction>("Kill", BotCore::Facts{}, BotCore::Facts{BotCore::Dead(8)}, 4u);
    });
    std::vector<Guid> minded;
    bool asked = false;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        minded = asked ? minded : ask.mMindsBitesOf;
        asked = true;
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
    };
    BotCore::WorldView view(map);
    view.Add(fleech);
    view.Add(other);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {there});
    for (int i = 0; i < 20 && !asked; i++)
    {
        runner.Step(view);
    }
    ASSERT_TRUE(asked);
    EXPECT_EQ(minded, std::vector<Guid>{fleech.mGuid});
    BotCore::PossibleActions kills;
    BotCore::Runner killer(port, kills, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Kill", BotCore::Facts{}, BotCore::Facts{BotCore::Dead(8)}, 4u); });
    asked = false;
    minded = {fleech.mGuid};
    killer.Begin(view, {BotCore::Dead(8)});
    for (int i = 0; i < 20 && !asked; i++)
    {
        killer.Step(view);
    }
    ASSERT_TRUE(asked);
    EXPECT_TRUE(minded.empty());
    // (a kill that cannot begin where he stands, here for a switch: he goes through the bites as before)
    BotCore::PossibleActions shut;
    BotCore::Runner waits(port, shut, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{there}, 4u);
        o.Add<FakeAction>("Kill", BotCore::Facts{BotCore::SwitchIs(7, 1)}, BotCore::Facts{BotCore::Dead(8)}, 4u);
    });
    asked = false;
    minded = {fleech.mGuid};
    waits.Begin(view, {there});
    for (int i = 0; i < 20 && !asked; i++)
    {
        waits.Step(view);
    }
    ASSERT_TRUE(asked);
    EXPECT_TRUE(minded.empty());
    // (a kill by a beast that is taken from a screen he is not on: no way to it is made for the bites)
    BotCore::PossibleActions far;
    BotCore::Runner away(port, far, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{there}, 4u);
        o.Add<FakeAction>("Kill", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 9})}, BotCore::Facts{BotCore::Dead(8)}, 4u);
    });
    asked = false;
    minded = {fleech.mGuid};
    away.Begin(view, {there});
    for (int i = 0; i < 20 && !asked; i++)
    {
        away.Step(view);
    }
    ASSERT_TRUE(asked);
    EXPECT_TRUE(minded.empty());
}

// Two ways of the pull, and only from where the second ends is there a way on: when the first has none at any moment the second is asked, and no never is said
TEST(BotCoreRunner, ASwitchWithNoWayOnFromWhereOneWayEndsIsTurnedByAnother)
{
    Bot::NavGraph map;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Sing", BotCore::Facts{}, BotCore::Facts{switched}, 4u, 2u); });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    port.mRespond = [&port](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        ASSERT_TRUE(ask.mMakeThen);
        std::shared_ptr<Bot::Ask> then = ask.mMakeThen(nullptr);
        ASSERT_TRUE(then);
        const bool wayOn = ask.mLine.size() == 5u;
        answer.mThenAnswer = std::make_shared<Bot::Answer>();
        answer.mThenAnswer->mVerdict = wayOn ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        answer.mThenAnswer->mStops.push_back(stop);
        answer.mThenAnswer->mTried.push_back({0, false});
        answer.mThenAnswer->mNever.mKey = port.mKey;
        while (!wayOn && then)
        {
            then = ask.mMakeThen(answer.mThenAnswer.get());
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {switched});
    for (int i = 0; i < 60 && !Logged(port, "the next action passes"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "Sing: another way of it"));
    EXPECT_TRUE(Logged(port, "the next action passes"));
    EXPECT_FALSE(Logged(port, "never"));
}

// He gets there, and every way on from there is the end of him at every moment looked at. Its ways from later starts come first; one of them leaves him a way on
// (laterIsGood). When none does, the way that was put off is played after all: the look asks few starts and may be wrong
static std::string SaysWhereEveryWayOnIsTheEndOfHim(bool laterIsGood)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 350, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
    TablePort port;
    port.mLook = [&map]() {
        auto now = std::make_unique<BotCore::WorldView>(map);
        BotCore::Sligger slig; // (it is after him there)
        slig.mId = 9;
        slig.mCell = 2;
        slig.mCamera = map.CameraOf(map.Nodes()[2].mX, map.Nodes()[2].mY);
        now->Add(slig);
        now->PretendAt(BotCore::Who::Abe(), 1);
        return now;
    };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{there}, 4u, 2u); });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    std::string says;
    s32 asks = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        const bool wide = ask.mStarts.mCoarse != BotCore::Widen::StartsOf(0).mCoarse;
        if (!ask.mMakeThen)
        {
            answer.mVerdict = Bot::Verdict::ePass; // (nothing is looked for after it: it is the last resort)
            says += "played unasked;";
            return;
        }
        // (both ways get there from the narrow starts; from later ones only when that is good for something, else he is hit on the way)
        answer.mVerdict = !wide || laterIsGood ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        stop.mPrim = 2;
        stop.mStart = ask.mStarts.mFirst;
        stop.mFrame = ask.mStarts.mFirst + 30 + asks;
        stop.mX = 100 + asks++;
        answer.mStops.push_back(stop);
        answer.mTried.push_back({0, false});
        answer.mNever.mKey = port.mKey;
        if (answer.mVerdict != Bot::Verdict::ePass)
        {
            return;
        }
        const bool wayOn = laterIsGood && wide;
        std::shared_ptr<Bot::Ask> then = ask.mMakeThen(nullptr);
        answer.mThenAnswer = std::make_shared<Bot::Answer>();
        answer.mThenAnswer->mVerdict = wayOn ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        answer.mThenAnswer->mStops.push_back(stop);
        answer.mThenAnswer->mTried.push_back({0, false});
        answer.mThenAnswer->mNever.mKey = port.mKey;
        while (!wayOn && then)
        {
            then = ask.mMakeThen(answer.mThenAnswer.get());
        }
        says += wayOn ? "later;" : "";
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 1);
    runner.Begin(view, {there});
    for (int i = 0; i < 400 && says.empty(); i++)
    {
        runner.Step(view);
    }
    says += Logged(port, "put off, its ways from later starts first") ? "put off;" : "";
    says += Logged(port, "the way that was put off is played") ? "last resort;" : "";
    return says;
}

TEST(BotCoreRunner, AWayThatEndsWhereEveryWayOnIsTheEndOfHimComesAfterAllOthers)
{
    EXPECT_EQ(SaysWhereEveryWayOnIsTheEndOfHim(true), "later;put off;");
    EXPECT_EQ(SaysWhereEveryWayOnIsTheEndOfHim(false), "played unasked;put off;last resort;");
}

// A way down from a ledge with no way back up, and nobody near him as he comes down
class DropsTo final : public FakeAction
{
public:
    DropsTo(BotCore::Cell end, const BotCore::Fact& there, bool round, bool softer) : FakeAction("Drop", BotCore::Facts{}, BotCore::Facts{there}, 4u), mEnd(end), mRound(round), mSofter(softer) {}
    // (with an edge of that way dear there is a way round it)
    BotCore::Lines InputToPerform(const BotCore::WorldView& view) const override
    {
        BotCore::Lines lines = FakeAction::InputToPerform(view);
        lines[0].resize(mRound && !view.DearEdges().empty() ? kRound : lines[0].size(), lines[0].back());
        mSofter ? lines.push_back(lines[0]) : void();
        mSofter ? lines[1].resize(kSofter, lines[0].back()) : void();
        return lines;
    }
    static const std::size_t kRound = 6;
    static const std::size_t kSofter = 7; // the same way with softer steps
    bool Destination(BotCore::Place& place) const override
    {
        place = {BotCore::PlaceKind::eHello, 7};
        return true;
    }
    BotCore::Cell EndCell(const BotCore::WorldView&, std::size_t) const override { return mEnd; }

private:
    BotCore::Cell mEnd;
    bool mRound;
    bool mSofter;
};

enum class WhoIsBelow : u8
{
    eSomebody,
    eOneAsleep, // as he sets out
    eOneAwake
};

// Which lines were asked, and whether what comes after them was looked for: every way on from below is the end of him
static std::string AsksOfADropIntoATrap(bool another, bool round, WhoIsBelow below = WhoIsBelow::eSomebody)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 160, 350, 160, 0));
    in.mLines.push_back(Line(300, 260, 610, 260, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell up = map.NodeAt(275, 160, false);
    const BotCore::Cell down = map.NodeAt(475, 260, false);
    const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
    TablePort port;
    port.mLook = [&map, down]() {
        auto now = std::make_unique<BotCore::WorldView>(map);
        now->PretendAt(BotCore::Who::Abe(), down);
        return now;
    };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<DropsTo>(down, there, round, below != WhoIsBelow::eSomebody);
        another ? o.Add<FakeAction>("Other", BotCore::Facts{BotCore::SwitchIs(5, 1)}, BotCore::Facts{there}, 3u) : void();
        another ? o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(5, 1)}, 2u) : void();
    });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 5u); }}};
    });
    BotCore::Hunter fleech;
    fleech.mGuid = Guid::NewGuid();
    fleech.mCell = down;
    fleech.mAsleep = below == WhoIsBelow::eOneAsleep;
    std::string says;
    bool done = false;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        const bool goesRound = ask.mLine.size() == DropsTo::kRound;
        answer = Bot::Answer();
        answer.mVerdict = goesRound ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
        done = !goesRound && (ask.mLine.size() != 4u || !ask.mMakeThen);
        const std::string name = goesRound ? "way round" : ask.mLine.size() == DropsTo::kSofter ? "softer" : ask.mLine.size() == 4u ? "drop" : "pull";
        const std::string said = name + (ask.mMakeThen ? " looked beyond;" : " played;");
        says += says.size() >= said.size() && says.compare(says.size() - said.size(), said.size(), said) == 0 ? "" : said;
        for (std::shared_ptr<Bot::Ask> then = ask.mLine.size() == 4u && ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr; then; then = ask.mMakeThen(answer.mThenAnswer.get()))
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mFrame = 78;
            stop.mByTlv = fleech.mGuid;
            answer.mThenAnswer->mStops.push_back(stop);
            answer.mThenAnswer->mTried.push_back({0, false});
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), up);
    below != WhoIsBelow::eSomebody ? view.Add(fleech) : void();
    runner.Begin(view, {there});
    for (int i = 0; i < 400 && !done; i++)
    {
        runner.Step(view);
    }
    return says;
}

// Beyond a drop he can not go back over he is for good, as after a switch: what comes after it is looked for before it is played. Where that is the end of him, the longer plan comes
// first; with no other he goes all the same, for the look asks few starts and may be wrong
TEST(BotCoreRunner, ADropWithNoWayBackIsLookedBeyondBeforeItIsPlayed)
{
    EXPECT_EQ(AsksOfADropIntoATrap(false, false), "drop looked beyond;drop played;");
    EXPECT_EQ(AsksOfADropIntoATrap(true, false).substr(0, 24), "drop looked beyond;pull ");
    // (no start gets by the way round: the drop from later starts, and then it is the drop that is played, not the way round once more)
    EXPECT_EQ(AsksOfADropIntoATrap(false, true), "drop looked beyond;way round looked beyond;drop looked beyond;drop played;");
}

// Who has him below slept as he set out: his steps woke it, and the same way is asked with softer ones before any other (Mudomo's vault, path 4: he ran down to the lever among three Fleeches)
TEST(BotCoreRunner, WhereASleeperWokeTheSameWayIsGoneWithSofterSteps)
{
    EXPECT_EQ(AsksOfADropIntoATrap(true, false, WhoIsBelow::eOneAsleep), "drop looked beyond;softer looked beyond;");
    EXPECT_EQ(AsksOfADropIntoATrap(true, false, WhoIsBelow::eOneAwake).substr(0, 24), "drop looked beyond;pull ");
}

// To where a thing lies that is still falling: there is a way only to the one cell of it
class FetchesIt final : public FakeAction
{
public:
    explicit FetchesIt(BotCore::Cell with) : FakeAction("Fetch", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 1u), mWith(with) {}
    bool Destination(BotCore::Place& place) const override
    {
        place = {BotCore::PlaceKind::eGiver, 0};
        return true;
    }
    BotCore::Lines InputToPerform(const BotCore::WorldView& view) const override
    {
        const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eGiver, 0});
        return cells == std::vector<BotCore::Cell>{mWith} ? FakeAction::InputToPerform(view) : BotCore::Lines();
    }

private:
    BotCore::Cell mWith;
};

// No way to where it fell past him; once it lies elsewhere there is one, from the very cell he stands in: that there was none is not held against it
TEST(BotCoreRunner, NoWayToAPlaceIsForgottenWhenThePlaceIsElsewhere)
{
    Bot::NavInput in;
    in.mLines = {Line(250, 260, 610, 260, 0)};
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell past = map.NodeAt(300, 260, false);
    const BotCore::Cell there = map.NodeAt(500, 260, false);
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner{port, offers, [there](const BotCore::WorldView&, BotCore::PossibleActions& all) { all.Add<FetchesIt>(there); }};
    const auto with = [&map](BotCore::Cell lies) {
        BotCore::WorldView view(map);
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(400, 260, false));
        BotCore::Giver piece;
        piece.mLies = true;
        piece.mStands = {lies};
        view.Add(piece);
        return view;
    };
    const BotCore::WorldView falls = with(past);
    runner.Begin(falls, {BotCore::Rescued(7)});
    runner.Step(falls);
    runner.Step(falls);
    EXPECT_EQ(port.mPuts, 0);
    const BotCore::WorldView lies = with(there);
    runner.Begin(lies, {BotCore::Rescued(7)});
    runner.Step(lies);
    runner.Step(lies);
    EXPECT_GE(port.mPuts, 1);
}

// As the other, but as dear as nothing else
class DearAction final : public FakeAction
{
public:
    using FakeAction::FakeAction;
    s32 Cost(const Bot::NavGraph&) const override { return 100000; }
};

// Thirteen switches that each look as if they led there, and none does: more states than the first search looks at. Where it gives up it goes on further before it says that there is no plan,
// for the plan that is there is the dear one (Bonewerkz 2: take the far Slig, send it through the teleporter, have it pull the lever)
TEST(BotCorePlan, WhereTheSearchGivesUpItGoesOnFurther)
{
    const Bot::NavGraph map;
    BotCore::WorldView view(map);
    const BotCore::Fact one = BotCore::SwitchIs(50, 1);
    const BotCore::Fact other = BotCore::SwitchIs(51, 1);
    const BotCore::Fact goal = BotCore::Rescued(7);
    BotCore::PossibleActions offers;
    // (each of the two turns the other off, so whoever needs both never has them)
    offers.Add<FakeAction>("One", BotCore::Facts{}, BotCore::Facts{one, BotCore::SwitchIs(51, 0)}, 1u);
    offers.Add<FakeAction>("Other", BotCore::Facts{}, BotCore::Facts{other, BotCore::SwitchIs(50, 0)}, 1u);
    for (s32 i = 0; i < 13; i++)
    {
        offers.Add<FakeAction>("Turn " + std::to_string(i), BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(100 + i, 1)}, 1u);
        offers.Add<FakeAction>("Win " + std::to_string(i), BotCore::Facts{one, other, BotCore::SwitchIs(100 + i, 1)}, BotCore::Facts{goal}, 1u);
    }
    offers.Add<DearAction>("Dear", BotCore::Facts{}, BotCore::Facts{goal}, 1u);
    const Bot::Goap::Plan plan = BotCore::Plan().Make(view, {goal}, offers, {});
    ASSERT_TRUE(plan.mFound);
    ASSERT_EQ(plan.mSteps.size(), 1u);
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[0])]->Text(), "Dear");
    EXPECT_GT(plan.mExpanded, 5000);
}

// What was seen to pass from the end of the line before at one start alone: he is two frames later there, so the starts around it are asked frame by frame
TEST(BotCoreRunner, AStartSeenToPassIsLookedForFrameByFrame)
{
    Bot::NavGraph map;
    const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{there}, 3u);
        o.Add<FakeAction>("Say", BotCore::Facts{there}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
    });
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    const s32 seenAt = 301;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        if (ask.mLine.size() == 3u)
        {
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::ePass;
            answer.mThenAnswer->mStart = seenAt;
            view.SetTrue(there);
            return;
        }
        const s32 gap = seenAt - 2;
        const bool passes = ask.mStarts.mFirst <= gap && gap <= ask.mStarts.mLast && (gap - ask.mStarts.mFirst) % ask.mStarts.mCoarse == 0;
        answer.mVerdict = passes ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
    };
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 10 && port.mAsked.size() < 3; i++)
    {
        runner.Step(view);
    }
    ASSERT_EQ(port.mAsked.size(), 3u);
    EXPECT_EQ(port.mAsked[1].mCoarse, 8);
    EXPECT_EQ(port.mAsked[2].mCoarse, 1);
    EXPECT_EQ(port.mAnswer.mVerdict, Bot::Verdict::ePass);
}

// The same switch at hand, but an action changes who ends him after it (a Paramite he can feed): no fault, the pull's never, and that action is planned first
TEST(BotCoreRunner, ASwitchAtHandWaitsForWhatChangesWhoEndsHimAfterIt)
{
    Bot::NavGraph map;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    const Guid paramite = Guid::NewGuid();
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{switched}, 4u);
        o.Add<FakeAction>("Feed", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(paramite))}, 2u);
    });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        if (!ask.mMakeThen)
        {
            return;
        }
        std::shared_ptr<Bot::Ask> then = ask.mMakeThen(nullptr);
        ASSERT_TRUE(then);
        answer.mThenAnswer = std::make_shared<Bot::Answer>();
        answer.mThenAnswer->mVerdict = Bot::Verdict::eNoWay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eParamite;
        stop.mById = paramite;
        stop.mByTlv = paramite;
        answer.mThenAnswer->mStops.push_back(stop);
        answer.mThenAnswer->mTried.push_back({0, false});
        for (int asks = 0; then; asks++)
        {
            ASSERT_LT(asks, 100);
            then = ask.mMakeThen(answer.mThenAnswer.get());
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {switched});
    for (int i = 0; i < 80 && !Logged(port, "plan: Feed > Pull"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "never: Pull"));
    EXPECT_TRUE(Logged(port, "plan: Feed > Pull"));
    EXPECT_FALSE(Logged(port, "STRANDED"));
}

// A round is the same whatever others do meanwhile, and another one as soon as he has done something that lasts
TEST(BotCoreRounds, ARoundIsTheSameUntilHeHasDoneSomethingThatLasts)
{
    Bot::NavGraph map;
    const BotCore::Facts goal = {BotCore::Left(0)};
    const auto key = [&](const BotCore::Facts& also, BotCore::Cell cell = 5, const std::string& plan = "Go > Exit 0", const BotCore::Fact& wanted = BotCore::Left(0)) {
        BotCore::WorldView view(map);
        view.PretendAt(BotCore::Who::Abe(), cell);
        std::for_each(also.begin(), also.end(), [&view](const BotCore::Fact& fact) { view.SetTrue(fact); });
        return BotCore::Rounds::KeyOf(view, {wanted}, plan);
    };
    const u64 round = key({});
    EXPECT_EQ(key({BotCore::At(BotCore::Who::Slig(7), 9)}), round);
    EXPECT_EQ(key({BotCore::Hunts(3), BotCore::PortalOpen(4), BotCore::BirdsAt(4)}), round);
    EXPECT_EQ(key({BotCore::Thrown(BotCore::Throwing::eLies), BotCore::Thrown(BotCore::Throwing::eBusy)}), round);
    EXPECT_EQ(key({BotCore::BeastBy()}), round);
    const u64 others[] = {key({BotCore::SwitchIs(5, 1)}), key({BotCore::Dead(7)}), key({BotCore::Rescued(7)}), key({BotCore::Holds(7)}), key({BotCore::CarriesSoMany(2)}), key({}, 6), key({}, 5, "Exit 0"), key({}, 5, "Go > Exit 0", BotCore::Left(1))};
    for (const u64 other : others)
    {
        EXPECT_NE(other, round);
        EXPECT_EQ(std::count(std::begin(others), std::end(others), other), 1);
    }
    EXPECT_EQ(key({BotCore::Dead(7), BotCore::SwitchIs(5, 1)}), key({BotCore::SwitchIs(5, 1), BotCore::Dead(7)}));
}

TEST(BotCoreRounds, TheOwnerCountsALineThatIsPlayedAndNotOneThatIsOnlyAsked)
{
    for (const bool passes : {true, false})
    {
        Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Rounds rounds;
        for (int again = 0; again < 3; again++) // (a new Runner for the same goal, as the Owner makes one)
        {
            BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); });
            runner.SetRounds(&rounds);
            port.mRespond = [passes](const Bot::Ask& ask, Bot::Answer& answer) {
                answer = Bot::Answer();
                answer.mVerdict = passes ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
                answer.mStart = ask.mStarts.mFirst;
            };
            BotCore::WorldView view(map);
            view.PretendAt(BotCore::Who::Abe(), 5);
            runner.Begin(view, {BotCore::Rescued(7)});
            const int before = port.mPuts;
            for (int i = 0; i < 6 && port.mPuts == before; i++)
            {
                runner.Step(view);
            }
            view.PretendAt(BotCore::Who::Abe(), 9); // (he is where the line ends when its answer comes: the round is from where it began)
            runner.Step(view);
        }
        EXPECT_EQ(Logged(port, "round 3 from cell 5 for Rescued(7)=1: Go"), passes) << port.Said();
        EXPECT_EQ(Logged(port, "round 2"), passes) << port.Said();
    }
}

// The same line from the same cell for the eighth time, and nothing has come of it: he does not begin it again, whichever Runner has the goal now. As soon as something that lasts is
// another he does, and a look has no rounds.
// (Eight: in Paramonia's path 8 a game that won rode the same lift up six times before it got out by another way, and ten rounds and more were left by a bound alone:
// build-bot/nc/rounds_table.txt)
TEST(BotCoreRounds, HeDoesNotGoTheSameRoundForEver)
{
    enum class Case { eNothingChanges, eASwitchTurns, eALook };
    for (const Case now : {Case::eNothingChanges, Case::eASwitchTurns, Case::eALook})
    {
        Bot::NavGraph map;
        TablePort port;
        port.mOnlyLooks = now == Case::eALook;
        BotCore::PossibleActions offers;
        BotCore::Rounds rounds;
        s32 played = 0;
        std::string why;
        for (s32 goal = 0; goal < 20 && why.empty(); goal++)
        {
            BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); });
            runner.SetRounds(&rounds);
            port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
                answer = Bot::Answer();
                answer.mVerdict = Bot::Verdict::ePass;
                answer.mStart = ask.mStarts.mFirst;
            };
            BotCore::WorldView view(map);
            view.PretendAt(BotCore::Who::Abe(), 5);
            view.SetTrue(BotCore::SwitchIs(3, now == Case::eASwitchTurns ? goal : 0));
            runner.Begin(view, {BotCore::Rescued(7)});
            const int before = port.mPuts;
            BotCore::Turn turn = BotCore::Turn::eAsking;
            for (int i = 0; i < 6 && port.mPuts == before && turn == BotCore::Turn::eAsking; i++)
            {
                turn = runner.Step(view);
            }
            why = turn == BotCore::Turn::eStuck ? runner.WhyShort() : "";
            played += port.mPuts != before ? 1 : 0;
            view.PretendAt(BotCore::Who::Abe(), 9); // (the answer comes when the line has been played: he is where it ends then)
            turn == BotCore::Turn::eAsking ? static_cast<void>(runner.Step(view)) : void();
        }
        EXPECT_EQ(played, now == Case::eNothingChanges ? 8 : 20) << port.Said();
        EXPECT_EQ(why.find("to and fro") == 0, now == Case::eNothingChanges) << why;
    }
}

// He takes a body over, does something with it, or lets it go
class FakeHold final : public FakeAction
{
public:
    enum class Part { eTakes, eUses, eLeaves };
    FakeHold(const std::string& text, Part part, const BotCore::Facts& needs, const BotCore::Facts& changes, std::size_t length) : FakeAction(text, needs, changes, length), mPart(part) {}
    BotCore::Who WhoDoes() const override { return mPart == Part::eTakes ? BotCore::Who::Abe() : BotCore::Who::Slig(5); }
    u32 TakesSlig() const override { return mPart == Part::eTakes ? 5 : 0; }
    bool EndsPossession() const override { return mPart == Part::eLeaves; }

private:
    Part mPart;
};

// The look-ahead's world after the take: the body is held
class HoldingPort final : public TablePort
{
public:
    explicit HoldingPort(const Bot::NavGraph& map) : mMap(map) {}
    std::unique_ptr<BotCore::WorldView> Look() override
    {
        auto view = std::make_unique<BotCore::WorldView>(mMap);
        view->PretendAt(BotCore::Who::Abe(), 5);
        view->SetTrue(BotCore::Holds(5));
        view->SetTrue(BotCore::Fact{BotCore::HoldsNobody().mKey, 0});
        return view;
    }

private:
    const Bot::NavGraph& mMap;
};

// Rupture Farms, path 8: the body he takes over is lost when he lets it go, and two Slogs are alive that hold back the kennel it is to empty. That is seen before the take, and
// one of them is thrown at first; then the take is asked again. With nothing to throw he takes it all the same, and a body that lives on is no matter of this. To let it go and walk
// is no way on, though the game would let him; and a body taken only to be let go, dead, is not looked at so
TEST(BotCoreRunner, WhatHuntsIsThrownAtBeforeABodyIsTakenThatLettingGoLoses)
{
    enum class Case { eThrows, eNothingToThrow, eLivesOn, eToBeDead };
    for (const Case now : {Case::eThrows, Case::eNothingToThrow, Case::eLivesOn, Case::eToBeDead})
    {
        Bot::NavGraph map;
        const BotCore::Fact goal = BotCore::SwitchIs(5, 1);
        const Guid slogs[] = {Guid::NewGuid(), Guid::NewGuid()};
        bool dead = false;
        s32 takesAsked = 0;
        HoldingPort port(map);
        port.mKeyOf = [&](const Guid& tlv) { return dead && tlv == slogs[0] ? 7ull : 5ull; };
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeHold>("Take", FakeHold::Part::eTakes, BotCore::Facts{}, BotCore::Facts{BotCore::Holds(5), BotCore::Fact{BotCore::HoldsNobody().mKey, 0}}, 4u);
            o.Add<FakeHold>("Leave", FakeHold::Part::eLeaves, BotCore::Facts{BotCore::Holds(5)}, now == Case::eLivesOn ? BotCore::Facts{BotCore::HoldsNobody()} : BotCore::Facts{BotCore::HoldsNobody(), BotCore::Dead(5)}, 6u);
            now == Case::eToBeDead ? void() : o.Add<FakeHold>("On", FakeHold::Part::eUses, BotCore::Facts{BotCore::Holds(5)}, BotCore::Facts{goal}, 3u);
            o.Add<FakeAction>("Walk", BotCore::Facts{BotCore::Dead(5)}, BotCore::Facts{goal}, 8u);
            for (const Guid& slog : slogs)
            {
                dead && slog == slogs[0] ? void() : o.Add<FakeAction>(slog == slogs[0] ? "Throw one" : "Throw two", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slog))}, slog == slogs[0] ? 2u : 7u);
            }
        });
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            dead = dead || ask.mLine.size() == 2;
            takesAsked += ask.mLine.size() == 4 ? 1 : 0;
            std::shared_ptr<Bot::Ask> then = ask.mLine.size() == 4 && ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr;
            if (!then)
            {
                return;
            }
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = dead ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eDrivenDead;
            stop.mBy = ReliveTypes::eSlog; // (one the kennel has made: nothing he has changes that one)
            stop.mById = stop.mByTlv = Guid::NewGuid();
            answer.mThenAnswer->mStops.push_back(stop);
            answer.mThenAnswer->mTried.push_back({0, false});
            for (int asks = 0; !dead && then; asks++)
            {
                ASSERT_LT(asks, 100);
                if (then->mLine.size() == 6)
                {
                    answer.mThenAnswer->mVerdict = Bot::Verdict::ePass; // (to let it go is always done)
                    break;
                }
                then = ask.mMakeThen(answer.mThenAnswer.get());
            }
        };
        const auto world = [&]() {
            BotCore::WorldView view(map);
            view.PretendAt(BotCore::Who::Abe(), 5);
            for (const Guid& slog : slogs)
            {
                BotCore::Hunter hunter;
                hunter.mGuid = slog;
                BotCore::Target target;
                target.mStopKey = BotCore::NumberOfGuid(slog);
                const bool gone = dead && slog == slogs[0];
                gone ? void() : view.Add(hunter);
                gone || now == Case::eNothingToThrow ? void() : view.Add(target);
            }
            return view;
        };
        runner.Begin(world(), {goal});
        for (int i = 0; i < 60 && !Logged(port, "plan: On"); i++)
        {
            const BotCore::WorldView view = world();
            const BotCore::Turn turn = runner.Step(view);
            if (turn != BotCore::Turn::eAsking || takesAsked > 6 || (takesAsked > 1 && now != Case::eThrows))
            {
                break;
            }
        }
        EXPECT_EQ(Logged(port, "2 that hunt can be thrown at before"), now == Case::eThrows) << port.Said();
        EXPECT_EQ(Logged(port, "plan: Throw"), now == Case::eThrows) << port.Said();
        EXPECT_EQ(dead, now == Case::eThrows) << port.Said();
        EXPECT_FALSE(Logged(port, "plan: Throw two > Take") && Logged(port, "plan: Throw one > Take")) << port.Said(); // (one is enough: it is asked again after each)
        EXPECT_EQ(Logged(port, "no way on from there"), now == Case::eThrows || now == Case::eNothingToThrow) << port.Said();
    }
}

// A lever he has to go to: the way there, the pull and a way on from it are asked as one chain before he sets out. Where every way on from the pulled lever is
// the end of him, nothing is played: he sets out later, some times over, and then the never is the pull's (the link that can not be gone on from). Two ends that are alike
// are every moment's when who ended him began with him; not when it is a hunter on its own round (Scrabania's temple, path 9: a Scrab that stands by the lever for a while), or a Slig
TEST(BotCoreRunner, AWayOnFromALeverHeGoesToIsAskedBeforeHeSetsOutAndWhenThereIsNoneHeSetsOutLater)
{
    enum class Ends : u8 { eEachAnother, eAlike, eAlikeByOneOnItsRound, eAlikeByOneThatHuntsHim, eAlikeByOneAsleep, eAlikeByASlig };
    for (const Ends ends : {Ends::eEachAnother, Ends::eAlike, Ends::eAlikeByOneOnItsRound, Ends::eAlikeByOneThatHuntsHim, Ends::eAlikeByOneAsleep, Ends::eAlikeByASlig})
    {
        const bool alike = ends != Ends::eEachAnother;
        BotCore::Hunter scrab;
        scrab.mId = 1010;
        scrab.mGuid = Guid::NewGuid();
        scrab.mAsleep = ends == Ends::eAlikeByOneAsleep;
        Bot::NavGraph map;
        const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
        const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
        LookingPort port(map);
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeGo>(place);
            o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{switched}, 4u);
        });
        runner.SetAfterwards([](const BotCore::WorldView&) {
            return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
        });
        int chains = 0;
        port.mRespond = [&chains, &scrab, alike, ends](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            if (!ask.mThen)
            {
                return;
            }
            // (as the Oracle does it: the pull passes from the end of the way, and from the world it leaves every way on is asked until there is no more)
            ASSERT_TRUE(ask.mThen->mMakeThen);
            EXPECT_TRUE(ask.mThen->mThenAtGoal);
            chains++;
            auto pull = std::make_shared<Bot::Answer>();
            pull->mVerdict = Bot::Verdict::ePass;
            auto on = std::make_shared<Bot::Answer>();
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mFrame = alike ? 40 : 40 + chains;
            stop.mByTlv = scrab.mGuid;
            stop.mBy = ends == Ends::eAlikeByASlig ? ReliveTypes::eSlig : ReliveTypes::eNone;
            on->mStops.push_back(stop);
            on->mTried.push_back({0, false});
            std::shared_ptr<Bot::Ask> then = ask.mThen->mMakeThen(nullptr);
            ASSERT_TRUE(then);
            for (int asks = 0; then; asks++)
            {
                ASSERT_LT(asks, 100);
                then = ask.mThen->mMakeThen(on.get());
            }
            pull->mThenAnswer = on;
            answer.mThenAnswer = pull;
        };
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 3001;
        mud.mTalkCells = {10};
        view.Add(mud);
        if (ends != Ends::eAlike)
        {
            view.Add(scrab);
        }
        view.Refresh();
        if (ends == Ends::eAlikeByOneThatHuntsHim)
        {
            view.SetTrue(BotCore::Hunts(scrab.mId));
        }
        runner.Begin(view, {switched});
        for (int i = 0; i < 80 && !Logged(port, "never: Pull"); i++)
        {
            runner.Step(view);
        }
        EXPECT_EQ(chains <= 3, alike && ends != Ends::eAlikeByOneOnItsRound && ends != Ends::eAlikeByASlig) << static_cast<s32>(ends) << ": " << chains; // (the same end after the same number of turns: what ends him begins with him, no moment is another)
        EXPECT_TRUE(Logged(port, "after Pull every way on is the end of him: begun later, after 24"));
        EXPECT_TRUE(Logged(port, "never: Pull"));
        EXPECT_FALSE(Logged(port, "STRANDED"));
        EXPECT_EQ(runner.Count().mSteps, 0); // nothing was played
    }
}

// The lever opens a trap door that shuts by itself: the way on that was seen through it is played on with the pull, for it is gone while he plans anew (FeeCo Depot, path 7: over a flying Slig).
// One that stays open leaves him the time
TEST(BotCoreRunner, TheWayThroughATrapDoorThatShutsByItselfIsPlayedOnWithThePull)
{
    for (const s32 openFor : {40, 0})
    {
        Bot::NavInput in;
        in.mLines.push_back(Line(250, 260, 610, 260, 0));
        Bot::NavFeature door = Feature(Bot::FeatureKind::eTrapDoor, 500, 250, 550, 264);
        door.mSwitch = 5;
        door.mB = openFor;
        in.mFeatures.push_back(door);
        Bot::NavGraph map;
        map.Build(in);
        const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
        const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
        LookingPort port(map);
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeGo>(place);
            o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{switched}, 4u);
        });
        runner.SetAfterwards([](const BotCore::WorldView&) {
            return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
        });
        bool asked = false;
        port.mRespond = [&asked, openFor](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::eNoWay;
            if (ask.mThen && !asked)
            {
                asked = true;
                ASSERT_TRUE(ask.mThen->mMakeThen);
                const std::shared_ptr<Bot::Ask> on = ask.mThen->mMakeThen(nullptr);
                ASSERT_TRUE(on);
                EXPECT_EQ(on->mPlayOn, openFor > 0);
            }
        };
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 3001;
        mud.mTalkCells = {10};
        view.Add(mud);
        view.Refresh();
        runner.Begin(view, {switched});
        for (int i = 0; i < 20 && !asked; i++)
        {
            runner.Step(view);
        }
        EXPECT_TRUE(asked);
    }
}

class StandThere final : public FakeAction
{
public:
    explicit StandThere(const BotCore::Place& place) : FakeAction("Stand there", BotCore::Facts{}, BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, 3u), mPlace(place) {}
    bool Destination(BotCore::Place& place) const override
    {
        place = mPlace;
        return true;
    }

private:
    BotCore::Place mPlace;
};

class TwoWaysOfIt final : public FakeAction
{
public:
    using FakeAction::FakeAction;
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        return {{BotCore::Step::Press(Bot::Btn::eAction)}, {BotCore::Step::Press(Bot::Btn::eUp), BotCore::Step::Press(Bot::Btn::eAction)}};
    }
};

// Sixty things could do it, and the game says no to each but the last: that is sixty plans, and no circle (FeeCo, path 5: a row of mines and a brew, a plan for each mine)
TEST(BotCoreRunner, AsManyPlansAsThereAreThingsToTryAreNoCircle)
{
    const Bot::NavGraph map;
    BotCore::WorldView view(map);
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        for (s32 thing = 0; thing < 60; thing++)
        {
            o.Add<FakeAction>("Try " + std::to_string(thing), BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u);
        }
    });
    std::set<std::string> tried;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        tried.insert(runner.InHand());
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (s32 n = 0; n < 3; n++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + n * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMine;
            stop.mPrim = 0;
            stop.mFrame = 40 + n * n * 9;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 20000 && tried.size() < 60 && runner.Step(view) != BotCore::Turn::eStuck; i++)
    {
    }
    EXPECT_EQ(tried.size(), 60u) << runner.Why();
}

// A Slig sees him do it at every start from where he stands. The next time he goes there the two are asked as one line, begun later and later: he has to come as it turns away (Barracks,
// path 7: a machine's button in the light). What nobody saw is not asked so
TEST(BotCoreRunner, WhatASligSawAtEveryStartIsAskedTogetherWithTheWayThere)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    for (const ReliveTypes by : {ReliveTypes::eSlig, ReliveTypes::eMeatSaw})
    {
        LookingPort port(map);
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&place](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<StandThere>(place);
            o.Add<TwoWaysOfIt>("Press", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{BotCore::Thrown(BotCore::Throwing::eCarries)}, 4u);
        });
        s32 together = 0;
        s32 latest = 0;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            const bool goes = runner.InHand() == "Stand there";
            together += goes && ask.mOnlyWithThen && ask.mMakeThen ? 1 : 0;
            latest = std::max(latest, goes ? ask.mStarts.mFirst : 0);
            answer = Bot::Answer();
            answer.mVerdict = goes ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
            answer.mStart = ask.mStarts.mFirst;
            auto seen = std::make_shared<Bot::Answer>();
            seen->mVerdict = Bot::Verdict::eNoWay;
            for (s32 n = 0; n < 3; n++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + n * 8;
                stop.mKind = Bot::StopKind::eAbeDead;
                stop.mBy = by;
                stop.mPrim = 0;
                stop.mFrame = 40 + n * n * 9;
                seen->mStops.push_back(stop);
                seen->mTried.push_back({stop.mStart, false});
            }
            goes ? void(answer.mThenAnswer = ask.mMakeThen ? seen : nullptr) : void(answer = *seen);
            for (std::shared_ptr<Bot::Ask> then = goes && ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr; then; then = ask.mMakeThen(seen.get()))
            {
            }
        };
        BotCore::WorldView there(map);
        there.PretendAt(BotCore::Who::Abe(), 5);
        there.SetTrue(BotCore::In(BotCore::Who::Abe(), place));
        const BotCore::Facts goal = {BotCore::Thrown(BotCore::Throwing::eCarries)};
        runner.Begin(there, goal);
        for (int i = 0; i < 400 && !Logged(port, "never: Press"); i++)
        {
            runner.Step(there);
        }
        ASSERT_TRUE(Logged(port, "never: Press")) << AllOf(port);
        BotCore::WorldView away(map);
        away.PretendAt(BotCore::Who::Abe(), 2);
        runner.Begin(away, goal);
        for (int i = 0; i < 40 && runner.Step(away) != BotCore::Turn::eStuck; i++)
        {
        }
        EXPECT_EQ(together > 1, by == ReliveTypes::eSlig) << together << AllOf(port);
        EXPECT_EQ(latest >= 48, by == ReliveTypes::eSlig) << latest;
    }
}

// The way on gets him to a well and he can not stay before it (a drill comes down there): it is asked once more as far as that, with the step into the well from that very moment.
// Not where he was only to stand (Bonewerkz' last path, where he stood before the well with 40 frames to live and it was no way on)
TEST(BotCoreRunner, AWellHeCanNotStayBeforeIsAWayOn)
{
    for (const BotCore::PlaceKind kind : {BotCore::PlaceKind::eExit, BotCore::PlaceKind::eHello})
    {
        Bot::NavInput in;
        in.mLines.push_back(Line(250, 110, 610, 110, 0));
        Bot::NavGraph map;
        map.Build(in);
        LookingPort port(map);
        const BotCore::Place place{kind, 0};
        const auto find = [&place](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<StandThere>(place);
            o.Add<FakeAction>("Leave", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{BotCore::Left(0)}, 4u);
        };
        BotCore::PossibleActions offers;
        const BotCore::Runner learned(port, offers, find);
        BotCore::WayOn on(port, {{BotCore::Left(0), find}}, learned, {}, false, -1, 1);
        on.SetOnlyPastExits(true);
        Bot::Answer answer;
        answer.mVerdict = Bot::Verdict::eCantStay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eDrill;
        stop.mInTail = true;
        stop.mFrame = 60;
        answer.mStops = {stop};
        answer.mTried = {{0, false}};
        std::shared_ptr<Bot::Ask> ask = on.Next(nullptr);
        ASSERT_TRUE(ask);
        for (int asks = 0; ask && !ask->mOnlyWithThen; asks++)
        {
            ASSERT_LT(asks, 200);
            ask = on.Next(&answer);
        }
        EXPECT_EQ(ask != nullptr, kind == BotCore::PlaceKind::eExit);
        EXPECT_TRUE(!ask || (ask->mSafeAfter == 0 && ask->mThenAtGoal && ask->mMakeThen));
    }
}

// The pull at the end of his way opens the trap door under him, and every way on from where he stands below is the end of him: the chain is asked again from the moment his feet
// touch the floor. With nothing to ask from there the pull counts only with a way on (as the Oracle has it: he can not stay), so nothing is played and the pull is a never
TEST(BotCoreRunner, ADropAmongHuntersWithNothingToAskFromWhereHeLandsIsNotPlayed)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(256, 100, 400, 100, 0));
    in.mLines.push_back(Line(450, 100, 624, 100, 0));
    in.mLines.push_back(Line(256, 200, 624, 200, 0));
    Bot::NavFeature door;
    door.mKind = Bot::FeatureKind::eTrapDoor;
    door.mX1 = 400;
    door.mY1 = 100;
    door.mX2 = 450;
    door.mY2 = 120;
    door.mSwitch = 200;
    door.mStartClosed = true;
    in.mFeatures = {door};
    Bot::NavGraph map;
    map.Build(in);
    const s32 on = map.NodeAt(425, 100, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(map.Nodes()[static_cast<std::size_t>(on)].mTrapDoor, 0);
    const BotCore::Fact opened = BotCore::SwitchIs(200, 1);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    BotCore::Hunter fleech;
    fleech.mId = 1010;
    fleech.mGuid = Guid::NewGuid();
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{opened}, 4u);
    });
    bool somethingToAsk = true;
    runner.SetAfterwards([&somethingToAsk](const BotCore::WorldView&) {
        const BotCore::Runner::Wanted on{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }};
        return somethingToAsk ? std::vector<BotCore::Runner::Wanted>{on} : std::vector<BotCore::Runner::Wanted>();
    });
    int fromTheLanding = 0;
    int chains = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        if (!ask.mThen)
        {
            return;
        }
        ASSERT_TRUE(ask.mThen->mMakeThen);
        auto pull = std::make_shared<Bot::Answer>();
        pull->mVerdict = Bot::Verdict::ePass;
        answer.mThenAnswer = pull;
        chains++;
        if (Logged(port, "asked from the moment he comes down"))
        {
            // (from the moment his feet touch: the look at the world there finds nothing to do. As the Oracle has it, the pull passes only if it counts without a way on)
            fromTheLanding++;
            somethingToAsk = false;
            EXPECT_TRUE(ask.mThen->mOnlyWithThen);
            EXPECT_TRUE(ask.mThen->mPlayOn);
            EXPECT_EQ(ask.mThen->mMakeThen(nullptr), nullptr);
            pull->mVerdict = ask.mThen->mOnlyWithThen ? Bot::Verdict::eCantStay : Bot::Verdict::ePass;
            return;
        }
        EXPECT_FALSE(ask.mThen->mOnlyWithThen);
        auto ended = std::make_shared<Bot::Answer>();
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mFrame = 40;
        stop.mByTlv = fleech.mGuid;
        ended->mStops.push_back(stop);
        ended->mTried.push_back({0, false});
        std::shared_ptr<Bot::Ask> then = ask.mThen->mMakeThen(nullptr);
        ASSERT_TRUE(then);
        for (int asks = 0; then; asks++)
        {
            ASSERT_LT(asks, 100);
            then = ask.mThen->mMakeThen(ended.get());
        }
        pull->mThenAnswer = ended;
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {on};
    view.Add(mud);
    view.Add(fleech);
    view.Refresh();
    runner.Begin(view, {opened});
    for (int i = 0; i < 120 && !Logged(port, "never: Pull") && runner.Count().mSteps == 0; i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "asked from the moment he comes down")) << port.Said();
    EXPECT_GT(fromTheLanding, 0);
    EXPECT_EQ(runner.Count().mSteps, 0) << port.Said(); // nothing was played
    EXPECT_TRUE(Logged(port, "never: Pull")) << port.Said();
}

// Where a hunter is with him at the pulled lever the way on is played on with the pull: the gap it goes through is shut a few turns later. Where there is none, he pulls
// and what comes after is asked from there
TEST(BotCoreRunner, TheWayOnFromALeverIsPlayedOnWithThePullWhenAHunterIsWithHimThere)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 350, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_GE(map.Nodes().size(), 3u);
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    for (const bool hunted : {false, true})
    {
        TablePort port;
        port.mLook = [&]() {
            auto now = std::make_unique<BotCore::WorldView>(map);
            BotCore::Hunter hunter;
            hunter.mId = 9;
            hunter.mCell = 2;
            hunter.mAsleep = !hunted;
            now->Add(hunter);
            now->PretendAt(BotCore::Who::Abe(), 1);
            return now;
        };
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeGo>(place);
            o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{switched}, 4u);
        });
        runner.SetAfterwards([](const BotCore::WorldView&) {
            return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
        });
        std::shared_ptr<Bot::Ask> on;
        port.mRespond = [&on](const Bot::Ask& ask, Bot::Answer&) { on = ask.mThen && ask.mThen->mMakeThen ? ask.mThen->mMakeThen(nullptr) : nullptr; };
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 3001;
        mud.mTalkCells = {1};
        view.Add(mud);
        view.PretendAt(BotCore::Who::Abe(), 0);
        view.Refresh();
        runner.Begin(view, {switched});
        runner.Step(view);
        ASSERT_TRUE(on);
        EXPECT_EQ(on->mPlayOn, hunted);
        EXPECT_EQ(on->mSafeAfter >= BotCore::Widen::Stay(), hunted); // (and he is alive a good while after it)
    }
}

enum class Second : u8 { eNone, eSameSwitch, eAnotherSwitch, eOfASlig };

class FakeActionOf final : public FakeAction
{
public:
    FakeActionOf(BotCore::Who who, std::string text, BotCore::Facts needs, BotCore::Facts changes, std::size_t length) : FakeAction(std::move(text), std::move(needs), std::move(changes), length), mWho(who) {}
    BotCore::Who WhoDoes() const override { return mWho; }

private:
    BotCore::Who mWho;
};

// What a body does that he holds, and whether that may be the end of it: at any time (a chant that lets it go), or by what it does (a boss's film)
class MayEndIt final : public FakeAction
{
public:
    explicit MayEndIt(bool atAnyTime) : FakeAction("Do", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(5, 1)}, 3u), mAtAnyTime(atAnyTime) {}
    BotCore::Who WhoDoes() const override { return BotCore::Who::Slig(9); }
    bool EndsPossession() const override { return mAtAnyTime; }
    bool MayBeItsEnd() const override { return true; }

private:
    bool mAtAnyTime;
};

// A boss dies of the film its lock shows: that is no failure once the switch of that lock is on. Before that it is one like any other (Phleg, under a drill on the way to the lock: the look
// took it for a line that only had no way on, and the lever was pulled)
TEST(BotCoreRunner, WhatMayBeTheEndOfTheBodyIsThatOnlyOnceItIsDone)
{
    for (const bool atAnyTime : {true, false})
    {
        const Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [atAnyTime](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<MayEndIt>(atAnyTime); });
        bool asked = false;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer&) {
            asked = true;
            EXPECT_TRUE(ask.mEndsPossession);
            EXPECT_EQ(static_cast<bool>(ask.mEndsOnlyOnce), !atAnyTime);
        };
        const BotCore::WorldView view(map);
        runner.Begin(view, {BotCore::SwitchIs(5, 1)});
        for (int i = 0; i < 4 && !asked; i++)
        {
            runner.Step(view);
        }
        EXPECT_TRUE(asked);
    }
}

// A lever he can walk back from, and the look sees the end of him beyond it, always; inTheWait: in the pull's own last wait, before any way on is asked. second: another action
// that is on offer beside the pull. What the runner said until he sets out for the lever to ask from there, and at the end "he goes" when he did
// byAWell: the lever is on a floor of its own, a well leads there and another back
static std::string SaysAtALeverHeCanComeBackFrom(Second second, bool inTheWait = false, bool byAWell = false)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(256, 100, 624, 100, 0));
    in.mLines.push_back(Line(256, 300, 624, 300, 0));
    for (const bool down : {true, false})
    {
        Bot::NavFeature well;
        well.mKind = Bot::FeatureKind::eWellLocal;
        well.mX1 = down ? 575 : 275;
        well.mX2 = well.mX1 + 24;
        well.mY2 = down ? 100 : 300;
        well.mY1 = well.mY2 - 24;
        well.mC = down ? 500 : 350;
        well.mD = down ? 280 : 80;
        byAWell ? in.mFeatures.push_back(well) : void();
    }
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{switched}, 4u);
        if (second != Second::eNone)
        {
            const BotCore::Who who = second == Second::eOfASlig ? BotCore::Who::Slig(9) : BotCore::Who::Abe();
            o.Add<FakeActionOf>(who, "Off", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place), BotCore::SwitchIs(6, 0)}, BotCore::Facts{BotCore::SwitchIs(second == Second::eAnotherSwitch ? 8 : 5, 1)}, 5u);
        }
    });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    bool alone = false; // the way there was asked with nothing after it: he goes
    port.mRespond = [&alone, inTheWait](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        alone = alone || !ask.mThen;
        if (ask.mThen && inTheWait)
        {
            auto dies = std::make_shared<Bot::Answer>();
            dies->mVerdict = Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mPrim = static_cast<s32>(ask.mThen->mLine.size()); // (the line is over: in the turns he is to stay unhurt after it)
            dies->mStops.push_back(stop);
            dies->mTried.push_back({0, false});
            answer.mThenAnswer = dies;
            return;
        }
        if (!ask.mThen || !ask.mThen->mMakeThen)
        {
            return;
        }
        auto pull = std::make_shared<Bot::Answer>();
        pull->mVerdict = Bot::Verdict::ePass;
        auto on = std::make_shared<Bot::Answer>();
        Bot::Answer::Stop dead;
        dead.mKind = Bot::StopKind::eAbeDead;
        on->mStops.push_back(dead);
        on->mTried.push_back({0, false});
        std::shared_ptr<Bot::Ask> then = ask.mThen->mMakeThen(nullptr);
        for (int asks = 0; then && asks < 100; asks++)
        {
            then = ask.mThen->mMakeThen(on.get());
        }
        pull->mThenAnswer = on;
        answer.mThenAnswer = pull;
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {byAWell ? map.NodeAt(450, 300, false) : map.NodeAt(500, 100, false)};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(300, 100, false)));
    view.SetTrue(BotCore::SwitchIs(6, 0));
    view.Refresh();
    runner.Begin(view, {switched});
    for (int i = 0; i < 80 && !alone; i++)
    {
        runner.Step(view);
    }
    std::string all;
    std::for_each(port.mLogs.begin(), port.mLogs.end(), [&all](const std::string& line) { all += line.substr(0, 200) + "\n"; });
    return all + (alone ? "he goes" : "");
}

// The same lever, and the map has a way back from it: what ends him beyond it may only begin as he comes there, so he goes, and every moment is asked from there
TEST(BotCoreRunner, WhereHeCanComeBackHeGoesToTheLeverAndAsksEveryMomentFromThere)
{
    const std::string said = SaysAtALeverHeCanComeBackFrom(Second::eNone);
    EXPECT_NE(said.find("Pull: to be asked again from where it is done"), std::string::npos) << said;
    EXPECT_EQ(said.find("never: Pull"), std::string::npos) << said;
    EXPECT_EQ(said.find("first the other action"), std::string::npos) << said;
}

// Not down a well: he can not look before it has him, nor turn round when he sees who waits for him (Mudomo's vault, path 11, two Paramites about the lock below). Whether the end of
// him is on the way on or in the pull's own last wait, the pull has a never from here
TEST(BotCoreRunner, HeIsNotTakenDownAWellToAskFromThereWhatIsTheEndOfHim)
{
    for (const bool inTheWait : {false, true})
    {
        const std::string said = SaysAtALeverHeCanComeBackFrom(Second::eNone, inTheWait, true);
        EXPECT_EQ(said.find("he goes"), std::string::npos) << said;
        EXPECT_EQ(said.find("to be asked again from where it is done"), std::string::npos) << said;
        EXPECT_NE(said.find("never"), std::string::npos) << said;
    }
}

// But when another action of his turns the same switch (a lock slapped and left at once), that one is asked before he walks to where the look saw the end of him: Mudanchee's
// vault, path 5. When it fails too he goes there as before. One that turns another switch, or a Slig's, is no such action
TEST(BotCoreRunner, TheOtherActionThatTurnsTheSwitchIsAskedBeforeHeWalksToHisEnd)
{
    const std::string said = SaysAtALeverHeCanComeBackFrom(Second::eSameSwitch);
    const std::size_t first = said.find("Pull: the look saw his end there: first the other action that turns it");
    ASSERT_NE(first, std::string::npos) << said;
    const std::size_t off = said.find("> Off", first);
    EXPECT_NE(off, std::string::npos) << said;
    const std::size_t goes = said.find("Pull: to be asked again from where it is done");
    EXPECT_TRUE(goes == std::string::npos || goes > off) << said;
    for (const Second other : {Second::eAnotherSwitch, Second::eOfASlig})
    {
        const std::string alone = SaysAtALeverHeCanComeBackFrom(other);
        EXPECT_EQ(alone.find("first the other action"), std::string::npos) << alone;
        EXPECT_NE(alone.find("Pull: to be asked again from where it is done"), std::string::npos) << alone;
    }
}

// The same where he dies in the wait at the end of the pull itself: alone he is sent there without a word, with the other action on offer that one is asked first
TEST(BotCoreRunner, TheOtherActionIsAskedFirstToWhereTheLastWaitIsTheEndOfHim)
{
    const std::string alone = SaysAtALeverHeCanComeBackFrom(Second::eNone, true);
    EXPECT_NE(alone.find("he goes"), std::string::npos) << alone;
    EXPECT_EQ(alone.find("first the other action"), std::string::npos) << alone;
    const std::string said = SaysAtALeverHeCanComeBackFrom(Second::eSameSwitch, true);
    const std::size_t first = said.find("Pull: the look saw his end there: first the other action that turns it");
    ASSERT_NE(first, std::string::npos) << said;
    EXPECT_NE(said.find("> Off", first), std::string::npos) << said;
}

// He stands and hangs as the test says
class FallingPort final : public LookingPort
{
public:
    using LookingPort::LookingPort;
    std::function<bool()> Live(const BotCore::Fact& fact) override
    {
        const bool feet = fact == BotCore::HeStands();
        return [this, feet]() { return feet ? mStands : mOnTheDoor; };
    }
    bool mStands = true;
    bool mOnTheDoor = true;
};

// A lock with a trap door on its own switch before it (Mudanchee's vault, path 5): it is broken before the floor is gone, and as the line ended there the look asked from in the
// air, found nothing to ask and nobody saw him die below. He is watched until he stands on another floor, the line stays as it is. A switch that shuts the door, or an action that has taken him
// elsewhere by its end, has no such wait
TEST(BotCoreRunner, WhoOpensTheTrapDoorUnderHimIsWatchedUntilHeStandsBelow)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(256, 100, 400, 100, 0));
    in.mLines.push_back(Line(450, 100, 624, 100, 0));
    in.mLines.push_back(Line(256, 200, 624, 200, 0));
    Bot::NavFeature door;
    door.mKind = Bot::FeatureKind::eTrapDoor;
    door.mX1 = 400;
    door.mY1 = 100;
    door.mX2 = 450;
    door.mY2 = 120;
    door.mSwitch = 200;
    door.mStartClosed = true;
    in.mFeatures = {door};
    Bot::NavGraph map;
    map.Build(in);
    const s32 on = map.NodeAt(425, 100, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(map.Nodes()[static_cast<std::size_t>(on)].mTrapDoor, 0);
    for (const s32 value : {1, 0})
    {
        FallingPort port(map);
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [value](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Slap", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(5, 1), BotCore::SwitchIs(200, value)}, 4u);
        });
        std::vector<Bot::LineStep> line;
        std::function<bool()> down;
        port.mRespond = [&line, &down](const Bot::Ask& ask, Bot::Answer& answer) {
            line = ask.mLine;
            down = ask.mComesDown;
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::eNoWay;
        };
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), on));
        view.Refresh();
        runner.Begin(view, {BotCore::SwitchIs(5, 1)});
        for (int i = 0; i < 20 && line.empty(); i++)
        {
            runner.Step(view);
        }
        ASSERT_FALSE(line.empty());
        EXPECT_EQ(line.size(), 4u);
        ASSERT_EQ(static_cast<bool>(down), value == 1);
        if (down)
        {
            EXPECT_FALSE(down()); // (the lock is broken, he stands on the door still)
            port.mStands = false;
            port.mOnTheDoor = false;
            EXPECT_FALSE(down()); // (in the air)
            port.mStands = true;
            EXPECT_TRUE(down());
        }
    }
}

// But one who had him there and who can be fed is fed first: he does not go to the lever with nothing in his hands
TEST(BotCoreRunner, WhatCanBeDoneAboutWhoHasHimThereComesBeforeGoingToTheLever)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(256, 100, 624, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    const Guid it = Guid::NewGuid();
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{switched}, 4u);
        o.Add<FakeAction>("Feed", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(it))}, 8u);
    });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    bool alone = false; // the way there was asked with nothing after it
    port.mRespond = [&alone, &it](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        alone = alone || !ask.mThen;
        if (!ask.mThen || !ask.mThen->mMakeThen)
        {
            return;
        }
        auto pull = std::make_shared<Bot::Answer>();
        pull->mVerdict = Bot::Verdict::ePass;
        auto on = std::make_shared<Bot::Answer>();
        Bot::Answer::Stop dead;
        dead.mKind = Bot::StopKind::eAbeDead;
        dead.mBy = ReliveTypes::eParamite;
        dead.mById = it;
        dead.mByTlv = it;
        on->mStops.push_back(dead);
        on->mTried.push_back({0, false});
        std::shared_ptr<Bot::Ask> then = ask.mThen->mMakeThen(nullptr);
        for (int asks = 0; then && asks < 100; asks++)
        {
            then = ask.mThen->mMakeThen(on.get());
        }
        pull->mThenAnswer = on;
        answer.mThenAnswer = pull;
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {map.NodeAt(500, 100, false)};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(300, 100, false)));
    view.Refresh();
    runner.Begin(view, {switched});
    for (int i = 0; i < 80 && !Logged(port, "never (early"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "never (early"));
    EXPECT_FALSE(Logged(port, "Pull: to be asked again from where it is done"));
    EXPECT_FALSE(alone);
}

// The same lever, and what ends him beyond it comes and goes: the way there does not pass at all from the second moment, and from the third there is a way on.
// The moment that failed is not the last one asked: he sets out at the third
TEST(BotCoreRunner, AMomentTheLineFailsAtIsNotTheLastOneAsked)
{
    Bot::NavGraph map;
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    LookingPort port(map);
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeGo>(place);
        o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{switched}, 4u);
    });
    runner.SetAfterwards([](const BotCore::WorldView&) {
        return std::vector<BotCore::Runner::Wanted>{{BotCore::Rescued(7), [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); }}};
    });
    std::vector<s32> moments;
    port.mRespond = [&moments](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        Bot::Answer::Stop dead;
        dead.mKind = Bot::StopKind::eAbeDead;
        if (!ask.mThen)
        {
            answer.mVerdict = Bot::Verdict::ePass;
            return;
        }
        moments.push_back(ask.mStarts.mFirst);
        answer.mStart = ask.mStarts.mFirst;
        if (moments.size() == 2)
        {
            answer.mStops.push_back(dead); // (the way there itself: no start of this moment gets past)
            answer.mTried.push_back({ask.mStarts.mFirst, false});
            return;
        }
        answer.mVerdict = Bot::Verdict::ePass;
        auto pull = std::make_shared<Bot::Answer>();
        pull->mVerdict = Bot::Verdict::ePass;
        auto on = std::make_shared<Bot::Answer>();
        std::shared_ptr<Bot::Ask> then = ask.mThen->mMakeThen(nullptr);
        ASSERT_TRUE(then);
        if (moments.size() >= 3)
        {
            on->mVerdict = Bot::Verdict::ePass;
        }
        else
        {
            on->mStops.push_back(dead);
            on->mTried.push_back({0, false});
            for (int asks = 0; then; asks++)
            {
                ASSERT_LT(asks, 100);
                then = ask.mThen->mMakeThen(on.get());
            }
        }
        pull->mThenAnswer = on;
        answer.mThenAnswer = pull;
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {10};
    view.Add(mud);
    view.Refresh();
    runner.Begin(view, {switched});
    for (int i = 0; i < 80 && !Logged(port, "the line is played") && !Logged(port, "never: Pull"); i++)
    {
        runner.Step(view);
    }
    ASSERT_GE(moments.size(), 3u);
    EXPECT_EQ(moments[0], 0);
    EXPECT_EQ(moments[1], 24);
    EXPECT_EQ(moments[2], 48);
    EXPECT_TRUE(Logged(port, "the line is played"));
    EXPECT_FALSE(Logged(port, "never: Pull"));
}

// What ends him at the end of a way is nothing of the path's data (a swarm out of its hole: its own id is all it is known by): it is not there for ever,
// so he sets out later; a thing of the path that is no hunter is there for good, and he does not
TEST(BotCoreRunner, WhatWasMadeOnTheWayAndEndsHimAtTheEndOfAWayIsAMatterOfTheMoment)
{
    for (const bool swarm : {true, false})
    {
        Bot::NavGraph map;
        const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
        LookingPort port(map);
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeGo>(place);
            o.Add<FakeAction>("Read", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{BotCore::Rescued(7)}, 4u);
        });
        s32 latest = 0;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            latest = std::max(latest, ask.mStarts.mFirst);
            if (!ask.mThen)
            {
                return;
            }
            auto read = std::make_shared<Bot::Answer>();
            read->mVerdict = Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = swarm ? ReliveTypes::eBeeSwarm : ReliveTypes::eMine;
            stop.mById = Guid::NewGuid();
            stop.mByTlv = swarm ? stop.mById : Guid::NewGuid();
            read->mStops.push_back(stop);
            read->mTried.push_back({0, false});
            answer.mThenAnswer = read;
        };
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 3001;
        mud.mTalkCells = {10};
        view.Add(mud);
        view.Refresh();
        runner.Begin(view, {BotCore::Rescued(7)});
        for (int i = 0; i < 12; i++)
        {
            runner.Step(view);
        }
        EXPECT_EQ(latest >= 24, swarm);
    }
}

// No start gets past the middle of a floor at the first widths: he is to stop in a cell before it, the farthest first, and stays there a while in the ask. In a mere
// look at whether there is a way on, a stop on his own floor and screen is none
TEST(BotCoreRunner, AWayNoStartGetsPastIsCutBeforeWhatStopsHim)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(275, 110, false);
    const BotCore::Cell to = map.NodeAt(600, 110, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    for (const bool looks : {false, true})
    {
        TablePort port;
        port.mOnlyLooks = looks;
        BotCore::PossibleActions offers;
        const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
        BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = to;
        mud.mTalkCells = {to};
        view.Add(mud);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
        view.Refresh();
        s32 shortStay = 0;
        s32 longStay = 0;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            shortStay = shortStay == 0 ? ask.mSafeAfter : shortStay;
            longStay = std::max(longStay, ask.mSafeAfter);
            answer = {};
            answer.mVerdict = Bot::Verdict::eNoWay;
            for (int i = 0; i < 3; i++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + i * 8;
                stop.mKind = Bot::StopKind::eAbeDead;
                stop.mBy = ReliveTypes::eSlig;
                stop.mPrim = 0;
                stop.mX = 500;
                stop.mY = 110;
                stop.mFrame = 40 + i * i * 20; // (another time after each start: a Slig on its beat, no clock that begins as he comes)
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
        };
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        for (int i = 0; i < 60 && longStay == shortStay; i++)
        {
            runner.Step(view);
        }
        std::string all;
        for (const std::string& line : port.mLogs)
        {
            all += line.substr(0, 200) + "\n";
        }
        SCOPED_TRACE(all);
        EXPECT_GT(longStay, shortStay);
        const std::vector<BotCore::Cell> stops = view.CellsOf({BotCore::PlaceKind::eNearer, 0});
        ASSERT_GE(stops.size(), 2u);
        const bool here = std::any_of(stops.begin(), stops.end(), [&](BotCore::Cell cell) { return view.ScreenOfCell(cell) == view.ScreenOfCell(from); });
        EXPECT_EQ(here, !looks);
        const auto x = [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mX; };
        EXPECT_LT(x(stops[0]), 500);
        EXPECT_GT(x(stops[0]), x(stops[1]));
    }
}

// A thing whose clock begins as he comes hits him two cells into its screen, the same time after every start: the stop before it is made on that screen, in
// a cell short of the hit, and not in the cell he comes in to the screen by (the game puts him down beyond that one)
TEST(BotCoreRunner, AStopBeforeWhatBeginsAsHeComesIsNotMadeInTheCellHeComesInBy)
{
    Bot::NavInput in;
    in.mCamW = 400;
    in.mCamH = 240;
    in.mLines.push_back(Line(0, 110, 800, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_FALSE(map.Nodes().empty());
    const BotCore::Cell to = static_cast<BotCore::Cell>(std::max_element(map.Nodes().begin(), map.Nodes().end(), [](const Bot::NavNode& a, const Bot::NavNode& b) { return a.mX < b.mX; }) - map.Nodes().begin());
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = std::min_element(map.Nodes().begin(), map.Nodes().end(), [](const Bot::NavNode& a, const Bot::NavNode& b) { return a.mX < b.mX; })->mX + 50;
    abe.mY = 110;
    const Bot::World world;
    BotCore::WorldView view(world, abe, map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.Refresh();
    // (the screen's first cell, and the hit two cells beyond it)
    BotCore::Cell first = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const bool there = view.ScreenOfCell(static_cast<BotCore::Cell>(i)) == view.ScreenOfCell(to);
        first = there && (first < 0 || map.Nodes()[i].mX < map.Nodes()[static_cast<std::size_t>(first)].mX) ? static_cast<BotCore::Cell>(i) : first;
    }
    ASSERT_GE(first, 0);
    const s32 hitX = map.Nodes()[static_cast<std::size_t>(first)].mX + 50;
    const Guid ball = Guid::NewGuid();
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int n = 0; n < 3; n++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + n * ask.mStarts.mCoarse;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eZBall;
            stop.mById = ball;
            stop.mByTlv = ball;
            stop.mPrim = 0;
            stop.mX = hitX;
            stop.mY = 110;
            stop.mFrame = stop.mStart + 90; // (the same time after every start)
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 40 && !Logged(port, "its clock begins as he comes"); i++)
    {
        runner.Step(view);
    }
    ASSERT_TRUE(Logged(port, "its clock begins as he comes"));
    const std::vector<BotCore::Cell> stops = view.CellsOf({BotCore::PlaceKind::eNearer, 0});
    ASSERT_FALSE(stops.empty());
    for (const BotCore::Cell stop : stops)
    {
        EXPECT_NE(stop, first);
        EXPECT_EQ(view.ScreenOfCell(stop), view.ScreenOfCell(to));
        EXPECT_LT(map.Nodes()[static_cast<std::size_t>(stop)].mX, hitX);
    }
    // (no stop is of use either: that is known from then on, and the way is not cut again and again until the plans run out)
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 4000 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    const auto cuts = std::count_if(port.mLogs.begin(), port.mLogs.end(), [](const std::string& line) { return line.find("its clock begins as he comes") != std::string::npos; });
    EXPECT_EQ(cuts, 1);
    EXPECT_EQ(runner.Why().find("replanned too often"), std::string::npos);
}

// He goes from the left of the map to its right end, and something there hits him the same time after every start, so far into the last screen: the cells he stops in first (busyFor: he is
// at the end of another motion for so long)
static std::vector<BotCore::Cell> StopsWhereItBeginsAsHeComes(const Bot::NavGraph& map, s32 farIn, s32 busyFor = 0)
{
    const BotCore::Cell to = static_cast<BotCore::Cell>(std::max_element(map.Nodes().begin(), map.Nodes().end(), [](const Bot::NavNode& a, const Bot::NavNode& b) { return a.mX < b.mX; }) - map.Nodes().begin());
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = std::min_element(map.Nodes().begin(), map.Nodes().end(), [](const Bot::NavNode& a, const Bot::NavNode& b) { return a.mX < b.mX; })->mX + 50;
    abe.mY = 110;
    const Bot::World world;
    BotCore::WorldView view(world, abe, map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.Refresh();
    // (the screen's first cell, and the hit two cells beyond it)
    BotCore::Cell first = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const bool there = view.ScreenOfCell(static_cast<BotCore::Cell>(i)) == view.ScreenOfCell(to);
        first = there && (first < 0 || map.Nodes()[i].mX < map.Nodes()[static_cast<std::size_t>(first)].mX) ? static_cast<BotCore::Cell>(i) : first;
    }
    EXPECT_GE(first, 0);
    const s32 hitX = map.Nodes()[static_cast<std::size_t>(first)].mX + farIn;
    const Guid ball = Guid::NewGuid();
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int n = 0; n < 6; n++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + n * ask.mStarts.mCoarse;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eZBall;
            stop.mById = ball;
            stop.mByTlv = ball;
            stop.mPrim = 0;
            stop.mX = hitX;
            stop.mY = map.Nodes()[static_cast<std::size_t>(to)].mY;
            stop.mFrame = std::max(stop.mStart, busyFor) + 90; // (the same time after every start)
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 40 && !Logged(port, "its clock begins as he comes"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "its clock begins as he comes"));
    return view.CellsOf({BotCore::PlaceKind::eNearer, 0});
}

// ... but it is made where he comes down into it from another floor: there he stands (Bonewerkz' last path: up on a ledge, and a drill two cells further on begins)
TEST(BotCoreRunner, WhereHeComesDownIntoTheScreenHeCanStop)
{
    Bot::NavInput in;
    in.mCamW = 400;
    in.mCamH = 240;
    in.mLines.push_back(Line(0, 110, 380, 110, 0));
    in.mLines.push_back(Line(380, 150, 800, 150, 0));
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_FALSE(map.Nodes().empty());
    const std::vector<BotCore::Cell> stops = StopsWhereItBeginsAsHeComes(map, 100);
    EXPECT_TRUE(std::any_of(map.Edges().begin(), map.Edges().end(), [&](const Bot::NavEdge& edge) {
        const bool down = map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mY < map.Nodes()[static_cast<std::size_t>(edge.mTo)].mY;
        return down && std::find(stops.begin(), stops.end(), edge.mTo) != stops.end();
    })) << stops.size();
}

// ... and, after those, on the floor he comes from on the screen before, not on the one he sets out from (FeeCo's Greeter begins with the screen next to it: on its floor it has him wherever
// he stands, and the landing over that floor is where he waits until it is far)
TEST(BotCoreRunner, TheFloorBeforeIsAStopTooWhereItBeginsAsHeComes)
{
    Bot::NavInput in;
    in.mCamW = 375;
    in.mCamH = 260;
    in.mGrid = {12, 362, 6, 370, 12, 6, 0, 375, 0, 260, 375, 260}; // (Exoddus' screens lie side by side)
    in.mLines.push_back(Line(0, 110, 360, 110, 0));
    in.mLines.push_back(Line(360, 150, 735, 150, 0));
    in.mLines.push_back(Line(735, 190, 1110, 190, 0));
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_FALSE(map.Nodes().empty());
    const auto y = [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mY; };
    const std::vector<BotCore::Cell> stops = StopsWhereItBeginsAsHeComes(map, 100);
    ASSERT_GE(stops.size(), 2u);
    EXPECT_EQ(y(stops.front()), 190);
    EXPECT_EQ(y(stops.back()), 150);
    const auto above = std::count_if(stops.begin(), stops.end(), [&y](BotCore::Cell cell) { return y(cell) != 190; });
    EXPECT_EQ(above, 1);
    // (he comes out of a door as the first starts are tried: they are one and the same, and only the others say anything)
    EXPECT_EQ(StopsWhereItBeginsAsHeComes(map, 100, 28), stops);
}

// What was after him before he went through his portal does not come after him there: where it lets him out is the first place to stop in on a way that no start gets
// through (the Stockyards' path 4: a Slog on this side, another on the way that goes on)
TEST(BotCoreRunner, WhereHisPortalLetsHimOutIsTheFirstStopOnAWayThroughIt)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    in.mLines.push_back(Line(1350, 260, 1600, 260, 0));
    Bot::NavFeature portal = Feature(Bot::FeatureKind::ePortal, 500, 250, 524, 274);
    portal.mId = 4015;
    portal.mDestPath = -1;
    portal.mDir = 0;
    portal.mDestCamera = 7;
    in.mFeatures.push_back(portal);
    Bot::NavFeature exit = Feature(Bot::FeatureKind::ePortalExit, 1400, 250, 1424, 274);
    exit.mCamera = 7;
    in.mFeatures.push_back(exit);
    Bot::NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 260, false)));
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mStands.push_back({map.NodeAt(1590, 260, false), true});
    view.Add(lever);
    view.Refresh();
    TablePort port;
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int n = 0; n < 3; n++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + n * ask.mStarts.mCoarse;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eSlog;
            stop.mPrim = 0;
            stop.mX = 1560;
            stop.mY = 260;
            stop.mFrame = 200; // (whenever he sets out)
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, BotCore::Go::Find);
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 1})});
    for (int turn = 0; turn < 80 && !Logged(port, "no start gets past ("); turn++)
    {
        runner.Step(view);
    }
    ASSERT_TRUE(Logged(port, "no start gets past (")) << AllOf(port);
    const std::vector<BotCore::Cell> stops = view.CellsOf({BotCore::PlaceKind::eNearer, 0});
    ASSERT_GT(stops.size(), 1u);
    const auto through = std::find_if(map.Edges().begin(), map.Edges().end(), [](const Bot::NavEdge& edge) { return edge.mKind == Bot::EdgeKind::ePortal; });
    ASSERT_NE(through, map.Edges().end());
    EXPECT_EQ(stops[0], through->mTo);
}

// A stop was to come before a way no start got through, on this side of a portal. By another plan he is beyond it now, with no way back: the way is asked from where he is, and
// waits no more for a stop he can not come to (Bonewerkz' last path: a cell before four drills, from beyond them)
TEST(BotCoreRunner, AStopThatLiesBehindHimIsNotOwed)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    in.mLines.push_back(Line(1350, 260, 1600, 260, 0));
    Bot::NavFeature portal = Feature(Bot::FeatureKind::ePortal, 500, 250, 524, 274);
    portal.mId = 4015;
    portal.mDestPath = -1;
    portal.mDir = 0;
    portal.mDestCamera = 7;
    in.mFeatures.push_back(portal);
    Bot::NavFeature exit = Feature(Bot::FeatureKind::ePortalExit, 1400, 250, 1424, 274);
    exit.mCamera = 7;
    in.mFeatures.push_back(exit);
    Bot::NavGraph map;
    map.Build(in);
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mStands.push_back({map.NodeAt(1590, 260, false), true});
    const auto standing = [&](s32 x) {
        auto view = std::make_unique<BotCore::WorldView>(map);
        view->SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(x, 260, false)));
        view->Add(lever);
        view->Refresh();
        return view;
    };
    TablePort port;
    bool below = false;
    int fromBelow = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        fromBelow += below ? 1 : 0;
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int n = 0; n < 3; n++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + n * ask.mStarts.mCoarse;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eDrill;
            stop.mPrim = 0;
            stop.mX = 450;
            stop.mY = 260;
            stop.mFrame = 40 + n * n * 20;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, BotCore::Go::Find);
    const auto above = standing(275);
    runner.Begin(*above, {BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 1})});
    for (int turn = 0; turn < 80 && !Logged(port, "cells to stop in first"); turn++)
    {
        runner.Step(*above);
    }
    ASSERT_TRUE(Logged(port, "cells to stop in first")) << AllOf(port);
    below = true;
    const auto there = standing(1500);
    for (int turn = 0; turn < 40 && fromBelow == 0; turn++)
    {
        runner.Step(*there);
    }
    EXPECT_TRUE(Logged(port, "no way to stop there: Go to place 2#1 does without")) << AllOf(port);
    EXPECT_GT(fromBelow, 0) << AllOf(port);
}

// He comes to a stop on a way and is hit while he stands there (a bomb flies over it at the height of his head): the same way is asked once more with a
// duck at its end, and only when he can not stay there ducked either is the next way asked
TEST(BotCoreRunner, AStopHeCanNotStayInOnHisFeetIsAskedAgainDucked)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 110, false)));
    view.Refresh();
    std::vector<Bot::Prim> last;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        last.push_back(ask.mLine.back().mPrim);
        answer = {};
        const bool ducked = last.back().mKind == Bot::Prim::Kind::ePress && last.back().mBits == static_cast<u32>(Bot::Btn::eDown);
        answer.mVerdict = ducked ? Bot::Verdict::eNoWay : Bot::Verdict::eCantStay;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eMovingBomb;
        stop.mInTail = !ducked; // (ducked he is dead before the line begins, alike at every start: by itself that would be the line's own fault)
        answer.mStops.push_back(stop);
        answer.mTried.push_back({0, false});
    };
    runner.Begin(view, {});
    runner.GoAndStandIn(map.NodeAt(500, 110, false));
    for (int i = 0; i < 6 && last.size() < 3; i++)
    {
        runner.Step(view);
    }
    ASSERT_EQ(last.size(), 3u);
    ASSERT_EQ(port.mLineLens[1], port.mLineLens[0] + 1);
    EXPECT_EQ(last[1].mKind, Bot::Prim::Kind::ePress);
    EXPECT_EQ(last[1].mBits, static_cast<u32>(Bot::Btn::eDown));
    EXPECT_FALSE(last[2].mKind == Bot::Prim::Kind::ePress && last[2].mBits == static_cast<u32>(Bot::Btn::eDown)); // (the next gait, on his feet again)
    EXPECT_FALSE(Logged(port, "drops out")); // (the ducked ask that failed too leaves no trace: the stand's answer is the one dealt with)
}

// All he is to do is to stand in a cell, and what he does on the way there is for good: the look for a way on from it knows that cell, else it had nothing to ask (Bonewerkz, path 9: a
// Glukkon died under a drill, four turns after the lever)
TEST(BotCoreRunner, TheWayOnToWhereHeIsToStandIsKnownToTheLook)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    for (const bool stands : {false, true})
    {
        LookingPort port(map);
        const auto find = [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); };
        BotCore::PossibleActions offers;
        BotCore::Runner learned(port, offers, find);
        const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eNearer, 0});
        learned.Begin(*port.Look(), {there});
        stands ? learned.GoAndStandIn(map.NodeAt(500, 110, false)) : void();
        EXPECT_EQ(learned.StandsForAWhile(), stands);
        BotCore::WayOn on(port, {{there, find}}, learned, {}, false, -1, 1);
        EXPECT_EQ(on.Next(nullptr) != nullptr, stands);
    }
}

// He only goes to stand in another cell, and a Paramite has him on the way at every start: no creature is walked off for that. What he came for is planned again from where he is
TEST(BotCoreRunner, ToStandElsewhereNoCreatureIsMovedOutOfTheWay)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    const Guid it = Guid::NewGuid();
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&it](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        BotCore::Go::Find(view, o);
        o.Add<MakesRoom>("Move it", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(it))}, 9u);
    });
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 110, false)));
    view.Refresh();
    port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    for (s32 i = 0; i < 4; i++)
    {
        Bot::Answer::Stop dead;
        dead.mKind = Bot::StopKind::eAbeDead;
        dead.mBy = ReliveTypes::eParamite;
        dead.mById = dead.mByTlv = it;
        dead.mStart = 8 * i;
        dead.mFrame = 9 * i + 20;
        port.mAnswer.mStops.push_back(dead);
        port.mAnswer.mTried.push_back({8 * i, false});
    }
    runner.Begin(view, {});
    runner.GoAndStandIn(map.NodeAt(500, 110, false));
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (s32 i = 0; i < 400 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = runner.Step(view);
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    EXPECT_TRUE(Logged(port, "never"));
    EXPECT_EQ(std::count(port.mLineLens.begin(), port.mLineLens.end(), 9u), 0);
}

// A goal nothing makes true has no plan with the early nevers and none without them: it was not they that left no plan, so they are kept for whoever plans next
// (a goal beside the plan that failed took them from the goal in hand, which then went on as if the bomb of the lever were no matter)
TEST(BotCoreRunner, EarlyNeversLetGoThatLeftNoPlanEitherAreKept)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 110, false)));
    view.Refresh();
    runner.Begin(view, {BotCore::Dead(77)});
    BotCore::Never guess;
    guess.mAction = "Go to place 3#1";
    guess.mEarly = true;
    runner.Owe({guess});
    EXPECT_EQ(runner.Step(view), BotCore::Turn::eStuck);
    EXPECT_TRUE(Logged(port, "leaves no plan"));
    ASSERT_EQ(runner.Nevers().size(), 1u);
    EXPECT_TRUE(runner.Nevers()[0].mEarly);
}

// A row of mines on one floor behind a bomb that is off: the jump he dies in takes off too late. That is no word about the jump that takes off before the
// bomb, on the same floor (there is no gap they both cross): the next way is that one
TEST(BotCoreRunner, AJumpOnOneFloorThatFailedLeavesTheOtherTakeOffsToTry)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::World world;
    for (int i = 0; i < 3; i++)
    {
        Bot::NavFeature mine = Feature(Bot::FeatureKind::eHazard, 400 + 25 * i, 90, 424 + 25 * i, 114);
        mine.mSwitch = Bot::World::HazardSwitch(static_cast<u32>(2000 + i));
        in.mFeatures.push_back(mine);
        Bot::Entity there = MakeEntity(Bot::EntityKind::eMine, static_cast<u32>(2000 + i), 400 + 25 * i, 90, 424 + 25 * i, 114);
        there.mSwitch = mine.mSwitch;
        there.mGone = i == 0; // (the first is the bomb he has turned off)
        world.mEntities.push_back(there);
    }
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell to = map.NodeAt(600, 110, false);
    ASSERT_GE(to, 0);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 275;
    abe.mY = 110;
    BotCore::WorldView view(world, abe, map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.Refresh();
    std::set<s32> takeOffs;
    s32 first = -1;
    const Guid mineId = Guid::NewGuid();
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        // (he gets past only by a running jump that takes off elsewhere than the first one asked; every other line ends on the first mine)
        answer = {};
        s32 jump = static_cast<s32>(ask.mLine.size()) - 1;
        for (std::size_t i = 0; i < ask.mLine.size(); i++)
        {
            if (ask.mLine[i].mPrim.mKind == Bot::Prim::Kind::eRunJump && !ask.mLine[i].mUntil)
            {
                jump = static_cast<s32>(i);
                takeOffs.insert(ask.mLine[i].mPrim.mX);
                first = first < 0 ? ask.mLine[i].mPrim.mX : first;
                answer.mVerdict = ask.mLine[i].mPrim.mX != first ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
                break;
            }
        }
        for (int n = 0; n < 3 && answer.mVerdict != Bot::Verdict::ePass; n++)
        {
            answer.mVerdict = Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + n * ask.mStarts.mCoarse;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMine;
            stop.mById = mineId;
            stop.mByTlv = mineId;
            stop.mPrim = jump;
            stop.mX = 396;
            stop.mY = 110;
            stop.mFrame = 40 + n * n * 20; // (another time after each start: no clock that begins as he comes)
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 200 && takeOffs.size() < 2; i++)
    {
        runner.Step(view);
    }
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 200) + "\n";
    }
    SCOPED_TRACE(all);
    ASSERT_GE(first, 0);
    EXPECT_GE(takeOffs.size(), 2u);
}

// Three mines in a row (one of them a cell off the others) and one apart, and every way over them ends on the first: the never names the row, so whatever takes any of
// the three makes it another jump
TEST(BotCoreRunner, TheMinesOfARowStopHimTogether)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::World world;
    for (const s32 at : {400, 450, 475, 550})
    {
        Bot::NavFeature mine = Feature(Bot::FeatureKind::eHazard, at, 90, at + 24, 114);
        mine.mSwitch = Bot::World::HazardSwitch(static_cast<u32>(at));
        in.mFeatures.push_back(mine);
        Bot::Entity there = MakeEntity(Bot::EntityKind::eMine, static_cast<u32>(at), at, 90, at + 24, 114);
        there.mSwitch = mine.mSwitch;
        there.mGuid = Guid::NewGuid();
        world.mEntities.push_back(there);
    }
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 275;
    abe.mY = 110;
    BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.FloorMines().size(), 4u);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = map.NodeAt(600, 110, false);
    mud.mTalkCells = {mud.mCell};
    view.Add(mud);
    view.Refresh();
    port.mRespond = [&world](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int n = 0; n < 3; n++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + n * ask.mStarts.mCoarse;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMine;
            stop.mById = world.mEntities[0].mGuid;
            stop.mByTlv = world.mEntities[0].mGuid;
            stop.mPrim = static_cast<s32>(ask.mLine.size()) - 1;
            stop.mX = 396;
            stop.mY = 110;
            stop.mFrame = 40 + n * n * 20;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    // (a stop on the way is wished for first: that is a need in the same list, no never)
    const auto never = [&runner]() { return std::find_if(runner.Nevers().begin(), runner.Nevers().end(), [](const BotCore::Never& n) { return n.mNearer < 0; }); };
    for (int i = 0; i < 2000 && never() == runner.Nevers().end(); i++)
    {
        runner.Step(view);
    }
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 220) + "\n";
    }
    SCOPED_TRACE(all);
    ASSERT_NE(never(), runner.Nevers().end());
    const std::vector<BotCore::Never::Stopper>& stoppers = never()->mStoppers;
    ASSERT_EQ(stoppers.size(), 3u);
    for (std::size_t i = 0; i < stoppers.size(); i++)
    {
        EXPECT_EQ(stoppers[i].mTlv, world.mEntities[i].mGuid);
    }
    // (and the way leads over the others of them after the first, and over the one apart: that one gone is not the way free)
    runner.Step(view); // (it is looked at with the next plan)
    ASSERT_FALSE(runner.Nevers().empty());
    EXPECT_EQ(runner.Nevers()[0].mBeyond, (std::vector<Guid>{world.mEntities[1].mGuid, world.mEntities[2].mGuid, world.mEntities[3].mGuid}));
}

// Two mines on the way, and one thing thrown takes one of them: the plan needs both gone. When nothing takes the second he may get over it: then the first is enough
TEST(BotCorePlan, ANeverOfAMineCountsTheMinesBehindIt)
{
    Bot::NavGraph map;
    BotCore::WorldView view(map);
    BotCore::Never never;
    never.mAction = "Go over";
    const Guid first = Guid::FromTlvId(Guid::FromString("{51-0-0-0}"));
    const Guid second = Guid::FromTlvId(Guid::FromString("{52-0-0-0}"));
    never.mStoppers.resize(1);
    never.mStoppers[0].mTlv = first;
    never.mStopperId = BotCore::NumberOfGuids({first});
    never.mBeyond = {second};
    const BotCore::Fact there = BotCore::SwitchIs(5, 1);
    const auto plan = [&](bool takesTheSecond) {
        BotCore::PossibleActions offers;
        offers.Add<FakeAction>("Go over", BotCore::Facts{}, BotCore::Facts{there}, 1u);
        offers.Add<FakeAction>("Throw at the first", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(first))}, 10u);
        takesTheSecond ? offers.Add<FakeAction>("Blast both", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(first)), BotCore::Changed(BotCore::NumberOfGuid(second))}, 15u) : void();
        std::string text;
        for (const s32 step : BotCore::Plan().Make(view, {there}, offers, {never}).mSteps)
        {
            text += offers.All()[static_cast<std::size_t>(step)]->Text() + ";";
        }
        return text;
    };
    EXPECT_EQ(plan(true), "Blast both;Go over;");
    EXPECT_EQ(plan(false), "Throw at the first;Go over;");
}

// The same with a shadow a little further on: that is where he tries to get to first
TEST(BotCoreRunner, AShadowOnTheWayIsTheFirstPlaceToStopIn)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavFeature shadow = Feature(Bot::FeatureKind::eInvisibleZone, 510, 80, 570, 120); // (just past where he is stopped)
    in.mFeatures.push_back(shadow);
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(275, 110, false);
    const BotCore::Cell to = map.NodeAt(600, 110, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
    view.Refresh();
    s32 shortStay = 0;
    s32 longStay = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        shortStay = shortStay == 0 ? ask.mSafeAfter : shortStay;
        longStay = std::max(longStay, ask.mSafeAfter);
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eSlig;
            stop.mPrim = 0;
            stop.mX = 500;
            stop.mY = 110;
            stop.mFrame = 40 + i * i * 20; // (another time after each start: a Slig on its beat, no clock that begins as he comes)
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 60 && longStay == shortStay; i++)
    {
        runner.Step(view);
    }
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 200) + "\n";
    }
    SCOPED_TRACE(all);
    ASSERT_TRUE(Logged(port, "no start gets past"));
    EXPECT_GT(longStay, shortStay);
    const std::vector<BotCore::Cell> stops = view.CellsOf({BotCore::PlaceKind::eNearer, 0});
    ASSERT_GE(stops.size(), 2u);
    const auto x = [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mX; };
    EXPECT_GE(x(stops[0]), 510);
    EXPECT_LE(x(stops[0]), 570);
    EXPECT_LT(x(stops[1]), 500);
}

// The map has a drop off a floor's end to the floor far below and one to a floor between (Bonewerkz 3, rolled off 2128,109: to 2154,209 and to 2154,149). The cheaper one is
// asked, and at every start he stands unharmed on the floor between when the wait for the lower one runs out. Only the drop that the game did not make is dear then: the one
// to where he stood is the other way, and it is asked next
TEST(BotCoreRunner, ADropThatCameDownOnAFloorBetweenIsTheWayFromThenOn)
{
    Bot::NavInput in;
    in.mLines = {Line(250, 110, 400, 110, 0), Line(250, 160, 330, 160, 0), Line(250, 210, 610, 210, 0)}; // (the floor between is under the upper one: no jump the map reckons comes to it)
    in.mMeasured = true; // (as on a path with a table: the ways alike are those of the same order, and those that cover the spot he stopped at)
    Bot::NavGraph map;
    map.Build(in);
    const auto y = [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mY; };
    const auto far = std::find_if(map.Edges().begin(), map.Edges().end(), [&](const Bot::NavEdge& e) { return e.mKind == Bot::EdgeKind::eFall && !e.mLeft && y(e.mFrom) == 110 && y(e.mTo) == 210; });
    ASSERT_NE(far, map.Edges().end());
    const Bot::NavEdge off = *far;
    const BotCore::Cell between = map.NodeAt(300, 160, false);
    const BotCore::Cell to = map.NodeAt(600, 210, false);
    ASSERT_GE(between, 0);
    ASSERT_GE(to, 0);
    Bot::NavEdge near = off;
    near.mTo = between;
    near.mCost = off.mCost + 5;
    ASSERT_TRUE(map.Learn(near));
    const Bot::NavNode& stood = map.Nodes()[static_cast<std::size_t>(between)];
    EXPECT_TRUE(BotCore::WaysAlike::SameOrder(map, near, off));
    EXPECT_TRUE(BotCore::WaysAlike::CameDownOn(map, near, off, stood.mX, stood.mY, false));
    EXPECT_FALSE(BotCore::WaysAlike::CameDownOn(map, off, off, stood.mX, stood.mY, false));
    EXPECT_FALSE(BotCore::WaysAlike::CameDownOn(map, near, near, stood.mX, stood.mY, false)); // (he stands where it was to bring him: something else is the matter)
    EXPECT_FALSE(BotCore::WaysAlike::CameDownOn(map, near, off, map.Nodes()[static_cast<std::size_t>(off.mFrom)].mX, 110, false)); // (he never left the floor)
    EXPECT_FALSE(BotCore::WaysAlike::CameDownOn(map, near, off, stood.mX, 135, false)); // (in no cell)
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 110, false)));
    view.Refresh();
    s32 overTheFloorBetween = 0;
    s32 straightDown = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        const auto waitsFor = [&ask](BotCore::Cell cell) { return std::find_if(ask.mLine.begin(), ask.mLine.end(), [cell](const Bot::LineStep& step) { return step.mUntilName == BotCore::FactText(BotCore::ComesUpOn(cell)); }); };
        answer = {};
        answer.mVerdict = Bot::Verdict::ePass;
        overTheFloorBetween += waitsFor(between) != ask.mLine.end();
        // (whatever takes him off the upper floor, a drop, a hop or a jump, he comes down on the floor between)
        const auto lands = std::find_if(ask.mLine.begin(), ask.mLine.end(), [](const Bot::LineStep& step) { return step.mUntilName.rfind("ComesUpOn", 0) == 0; });
        if (waitsFor(between) != ask.mLine.end() || lands == ask.mLine.end())
        {
            return;
        }
        straightDown++;
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eFactNotTrue;
            stop.mPrim = static_cast<s32>(lands - ask.mLine.begin());
            stop.mX = stood.mX;
            stop.mY = stood.mY;
            stop.mFrame = 840 + i * 8;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), BotCore::Place{BotCore::PlaceKind::eHello, 7})});
    for (int i = 0; i < 60 && overTheFloorBetween == 0; i++)
    {
        runner.Step(view);
    }
    SCOPED_TRACE(port.Said());
    EXPECT_GT(straightDown, 0);
    EXPECT_GT(overTheFloorBetween, 0);
    EXPECT_TRUE(Logged(port, ": another way"));
    EXPECT_FALSE(Logged(port, "there is no other way"));
}

// The first way is his end at every start, in the drop off the upper floor (Bonewerkz 4: the hop down the shaft of drills). The way round it, down a hoist to a floor
// between, gets past that and is his end further on, at a door: there is no way round that, and the drop is let go. The next errand, which need not go through that
// door, is stopped in the drop at every start too: before the never it is asked by the way round, down the hoist
TEST(BotCoreRunner, TheWayRoundStaysWhenItFailsSomewhereElse)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 110, 400, 110, 0), Line(250, 160, 330, 160, 0), Line(250, 210, 610, 210, 0), Line(1300, 40, 1600, 40, 0)}; // (the last on another screen and far above: no jump comes to it)
    in.mMeasured = true;
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(275, 110, false);
    const BotCore::Cell between = map.NodeAt(300, 160, false);
    const BotCore::Cell door = map.NodeAt(600, 210, false);
    const BotCore::Cell to = map.NodeAt(1400, 40, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(between, 0);
    ASSERT_GE(door, 0);
    ASSERT_GE(to, 0);
    Bot::NavEdge down;
    down.mFrom = from;
    down.mTo = between;
    down.mKind = Bot::EdgeKind::eHoistDown;
    down.mCost = 300; // (dearer than the drop off the floor's end)
    ASSERT_TRUE(map.Learn(down));
    Bot::NavEdge through;
    through.mFrom = door;
    through.mTo = to;
    through.mKind = Bot::EdgeKind::eDoor;
    through.mCost = 80;
    ASSERT_TRUE(map.Learn(through));
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    BotCore::Mudokon other;
    other.mId = 8;
    other.mCell = door; // (this side of the door)
    other.mTalkCells = {door};
    view.Add(other);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
    view.Refresh();
    bool second = false;
    std::vector<bool> overTheFloorBetween; // of each ask: whether its line goes down the hoist
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        const auto waitsFor = [&ask](const BotCore::Fact& fact) { return std::find_if(ask.mLine.begin(), ask.mLine.end(), [&fact](const Bot::LineStep& step) { return step.mUntilName == BotCore::FactText(fact); }); };
        const bool hoist = waitsFor(BotCore::At(BotCore::Who::Abe(), between)) != ask.mLine.end();
        // (his end is in the first drop, hop or jump off the upper floor; down the hoist he comes as far as the door, and it is there)
        const auto drop = std::find_if(ask.mLine.begin(), ask.mLine.end(), [](const Bot::LineStep& step) { return step.mUntilName.rfind("ComesUpOn", 0) == 0 || step.mUntilName.rfind("OnFloorOf", 0) == 0; });
        const auto end = hoist ? (second ? ask.mLine.end() : waitsFor(BotCore::At(BotCore::Who::Abe(), to))) : drop;
        overTheFloorBetween.push_back(hoist);
        answer = {};
        answer.mVerdict = end == ask.mLine.end() ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        for (int i = 0; i < 3 && end != ask.mLine.end(); i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mPrim = static_cast<s32>(end - ask.mLine.begin());
            stop.mX = hoist ? 900 : 420;
            stop.mY = hoist ? 100 : 150; // (in the air: no way of the map covers the spot)
            stop.mFrame = 40 + i * i * 20;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), BotCore::Place{BotCore::PlaceKind::eHello, 7})});
    for (int i = 0; i < 200 && !Logged(port, "there is no other way: the first one again"); i++)
    {
        runner.Step(view);
    }
    ASSERT_TRUE(Logged(port, "Go to place 0#7: no start gets past: fall at 390,110, hop at 390,110: another way")) << port.Said();
    ASSERT_TRUE(Logged(port, "there is no other way: the first one again")) << port.Said();
    second = true;
    overTheFloorBetween.clear();
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), BotCore::Place{BotCore::PlaceKind::eHello, 8})});
    for (int i = 0; i < 2000 && !Logged(port, "[core] passed"); i++)
    {
        runner.Step(view);
    }
    SCOPED_TRACE(port.Said());
    EXPECT_TRUE(Logged(port, "Go to place 0#8: the first way fails at every start: the way round that another action went"));
    ASSERT_FALSE(overTheFloorBetween.empty());
    EXPECT_FALSE(overTheFloorBetween.front());
    EXPECT_TRUE(overTheFloorBetween.back());
}

// Who ends him on the way could be dealt with: that comes before a stop on the way, but not where he goes to what he rides, in which nobody gets at him
TEST(BotCoreRunner, HeComesNearerToHisRideBeforeAnythingIsDoneAboutWhoIsInTheWay)
{
    for (const bool ride : {false, true})
    {
        Bot::NavInput in;
        in.mPath = 5;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 110, 610, 110, 0));
        Bot::NavGraph map;
        map.Build(in);
        Bot::World world;
        world.mMount.mLive = true;
        world.mMount.mOnRails = true;
        world.mMount.mIdle = true;
        world.mMount.mPath = 5;
        world.mMount.mX = 575;
        world.mMount.mY = 110;
        Bot::AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mMove = Bot::Move::eIdle;
        abe.mPath = 5;
        abe.mX = 275;
        abe.mY = 110;
        BotCore::WorldView view(world, abe, map);
        ASSERT_FALSE(view.CellsOf({BotCore::PlaceKind::eMount, 0}).empty());
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = map.NodeAt(575, 110, false);
        mud.mTalkCells = {mud.mCell};
        if (!ride) // (the places are made anew by it, without the ride's)
        {
            view.Add(mud);
            view.Refresh();
        }
        const Guid slig = Guid::NewGuid();
        TablePort port;
        BotCore::PossibleActions offers;
        const BotCore::Place place = ride ? BotCore::Place{BotCore::PlaceKind::eMount, 0} : BotCore::Place{BotCore::PlaceKind::eHello, 7};
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView& v, BotCore::PossibleActions& o) {
            BotCore::Go::Find(v, o);
            o.Add<FakeAction>("Deal with it", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slig))}, 9u);
        });
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = {};
            answer.mVerdict = Bot::Verdict::eNoWay;
            for (int i = 0; i < 3; i++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + i * 8;
                stop.mKind = Bot::StopKind::eAbeDead;
                stop.mBy = ReliveTypes::eSlig;
                stop.mByTlv = slig;
                stop.mPrim = 0;
                stop.mX = 500;
                stop.mY = 110;
                stop.mFrame = 40 + i * i * 20;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
        };
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        for (int i = 0; i < 60 && !Logged(port, "no start gets past") && !Logged(port, "never (early"); i++)
        {
            runner.Step(view);
        }
        std::string all;
        for (const std::string& line : port.mLogs)
        {
            all += line.substr(0, 200) + "\n";
        }
        SCOPED_TRACE(all);
        EXPECT_EQ(Logged(port, "no start gets past"), ride);
        EXPECT_EQ(Logged(port, "never (early"), !ride);
    }
}

// A kept fact that breaks in the same frame whatever the start, while he still stands, ends by itself: one ask, he stands that long, then he plans again
TEST(BotCoreRunner, WhatEndsByItselfIsAskedAboutOnce)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Lead", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 4; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + 8 * i;
            stop.mKind = Bot::StopKind::eKeepBroken;
            stop.mFrame = 6;
            stop.mKeep = 0;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 7; i++)
    {
        EXPECT_EQ(runner.Step(view), BotCore::Turn::eAsking);
    }
    EXPECT_EQ(port.mPuts, 1);
    EXPECT_TRUE(Logged(port, "ends by itself in 6 frames"));
    for (int i = 0; i < 4; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(port.mPuts, 2);
}

// The same break, but every start was later than it: he might have left before, so it proves nothing
TEST(BotCoreRunner, AStartLaterThanTheBreakProvesNothing)
{
    Bot::Answer answer;
    for (int i = 0; i < 4; i++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = 41 + 8 * i;
        stop.mKind = Bot::StopKind::eKeepBroken;
        stop.mFrame = 33;
        answer.mStops.push_back(stop);
    }
    EXPECT_EQ(BotCore::Widen::EndsByItself(answer), -1);
    answer.mStops[0].mStart = 0;
    EXPECT_EQ(BotCore::Widen::EndsByItself(answer), 33);
}

// The gap is open at one start only, between two that the wide widths try: it is found by the closer look around the try that got furthest
TEST(BotCoreRunner, AGapNarrowerThanTheStartsIsFoundByACloserLook)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 3u); });
    const s32 gap = 235;
    port.mRespond = [gap](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        answer.mNever.mKey = 5;
        for (s32 start = ask.mStarts.mFirst; start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            if (start == gap)
            {
                answer.mVerdict = Bot::Verdict::ePass;
                return;
            }
            Bot::Answer::Stop stop;
            stop.mStart = start;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eScrab;
            stop.mPrim = std::abs(start - gap) <= 8 ? 2 : 1;
            stop.mFrame = start + 20 + start % 7;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({start, false});
        }
    };
    BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 40 && port.mAnswer.mVerdict != Bot::Verdict::ePass; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(port.mAnswer.mVerdict, Bot::Verdict::ePass);
    EXPECT_TRUE(Logged(port, "a closer look around start"));
}

// A well lets him out at the feet of a Slig, at every start. With its switch on it would let him out elsewhere: the lever of that switch is a plan (Barracks, General Dripik). Not where the
// well has no switch, nor where he was ended before he came to it
TEST(BotCoreRunner, AWellThatLetsHimOutBeforeASligIsTurnedElsewhere)
{
    enum class Case : u8 { eBeyond, eNoSwitch, eBefore };
    for (const Case now : {Case::eBeyond, Case::eNoSwitch, Case::eBefore})
    {
        Bot::NavInput in;
        in.mPath = 5;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(256, 300, 624, 300, 0));
        in.mLines.push_back(Line(256, 100, 624, 100, 0));
        Bot::NavFeature well = Feature(Bot::FeatureKind::eWellLocal, 500, 276, 524, 300);
        well.mGuid = Guid::NewGuid();
        well.mSwitch = now == Case::eNoSwitch ? 1 : 30;
        well.mOnC = 562;
        well.mOnD = 80;
        well.mC = now == Case::eNoSwitch ? 562 : 300;
        well.mD = 80;
        in.mFeatures.push_back(well);
        Bot::NavGraph map;
        map.Build(in);
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 300, false)));
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = map.NodeAt(600, 100, false);
        mud.mTalkCells = {mud.mCell};
        view.Add(mud);
        view.Refresh();
        TablePort port;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = {};
            answer.mVerdict = Bot::Verdict::eNoWay;
            for (int n = 0; n < 3; n++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + n * ask.mStarts.mCoarse;
                stop.mKind = Bot::StopKind::eAbeDead;
                stop.mBy = ReliveTypes::eSlig;
                stop.mPrim = 0;
                stop.mX = now == Case::eBefore ? 350 : 325;
                stop.mY = now == Case::eBefore ? 300 : 100;
                stop.mFrame = 100 + n * n * 20;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
        };
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&well](const BotCore::WorldView& there, BotCore::PossibleActions& o) {
            BotCore::Go::Find(there, o);
            o.Add<FakeAction>("Turn it", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(well.mGuid))}, 5u);
        });
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7})});
        for (int i = 0; i < 300 && !Logged(port, "plan: Turn it") && runner.Step(view) != BotCore::Turn::eStuck; i++)
        {
        }
        EXPECT_EQ(Logged(port, "plan: Turn it"), now == Case::eBeyond) << static_cast<s32>(now) << AllOf(port);
    }
}

// A Slig is about that does not know of him: that it stays so is asked for, but not of an action that does not mind being seen (a ride in the car)
class SeenAction final : public FakeAction
{
public:
    using FakeAction::FakeAction;
    bool IsHeard() const override
    {
        return true;
    }
};

TEST(BotCoreRunner, AnActionThatMayBeHeardAndSeenKeepsNoSligCalm)
{
    Bot::World world;
    Bot::SligAt slig;
    slig.mId = 2005;
    slig.mGuid = Guid::NewGuid();
    world.mSligs = {slig};
    Bot::NavGraph map;
    BotCore::WorldView view(world, Bot::AbeState(), map);
    for (const bool minds : {true, false})
    {
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [minds](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            if (minds)
            {
                o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 3u);
            }
            else
            {
                o.Add<SeenAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 3u);
            }
        });
        runner.Begin(view, {BotCore::Rescued(7)});
        runner.Step(view);
        ASSERT_FALSE(port.mKeepCounts.empty());
        EXPECT_EQ(port.mKeepCounts[0], minds ? 1u : 0u);
    }
}

// The way that got furthest was given up for another one after the first widths, and its gap lay between two of its starts: before the never it is looked at again
TEST(BotCoreRunner, AWayGivenUpForAnotherIsLookedAtCloserBeforeTheNever)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(325, 110, 500, 110, 0));
    in.mLines.push_back(Line(250, 210, 610, 210, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(450, 110, false);
    const BotCore::Cell to = map.NodeAt(590, 210, false);
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [&place](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<BotCore::Go>(BotCore::Who::Abe(), place); });
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
    view.Refresh();
    const auto fallsLeft = [&]() {
        const std::vector<s32> way = view.WayEdges(from, to);
        return std::any_of(way.begin(), way.end(), [&map](s32 edge) { return map.Edges()[static_cast<std::size_t>(edge)].mKind != Bot::EdgeKind::eWalk && map.Edges()[static_cast<std::size_t>(edge)].mLeft; });
    };
    bool wentLeft = false;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        const bool left = fallsLeft();
        wentLeft = wentLeft || left;
        for (s32 start = ask.mStarts.mFirst; start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            if (!left && start == 28)
            {
                answer.mVerdict = Bot::Verdict::ePass;
                return;
            }
            Bot::Answer::Stop stop;
            stop.mStart = start;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMeatSaw;
            stop.mPrim = left ? 1 : 2;
            stop.mFrame = start + 40 + (start * start) % 37 + (!left && std::abs(start - 28) <= 4 ? 100 : 0); // (never alike, and beside the gap he lives longest)
            answer.mStops.push_back(stop);
            answer.mTried.push_back({start, false});
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 300 && port.mAnswer.mVerdict != Bot::Verdict::ePass; i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(wentLeft);
    EXPECT_EQ(port.mAnswer.mVerdict, Bot::Verdict::ePass);
    EXPECT_FALSE(fallsLeft());
    EXPECT_TRUE(Logged(port, "a closer look around start"));
}

// Something kills him in frame 42 where he stands. No later start is worth a try: he leaves before that, and being noticed is no reason to stay
TEST(BotCoreRunner, WithNoTimeToWaitHeLeavesNoticedOrNot)
{
    Bot::World world;
    Bot::SligAt slig;
    slig.mId = 2005;
    slig.mGuid = Guid::NewGuid();
    world.mSligs = {slig};
    Bot::NavGraph map;
    BotCore::WorldView view(world, Bot::AbeState(), map);
    ASSERT_EQ(view.CalmSligs().size(), 1u);
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Go", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 3u); });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mNever.mKey = 5;
        if (ask.mStarts.mFirst < 42 && ask.mKeeps.empty())
        {
            answer.mVerdict = Bot::Verdict::ePass;
            return;
        }
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (s32 start = ask.mStarts.mFirst; start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            Bot::Answer::Stop stop;
            stop.mStart = start;
            const bool waits = start >= 42;
            stop.mKind = waits ? Bot::StopKind::eAbeDead : Bot::StopKind::eKeepBroken;
            stop.mBy = waits ? ReliveTypes::eSlig : ReliveTypes::eNone;
            stop.mPrim = waits ? -1 : 2;
            stop.mKeep = waits ? -1 : 0;
            stop.mFrame = waits ? 42 : start + 20 + start % 7;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({start, false});
        }
    };
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 20 && port.mAnswer.mVerdict != Bot::Verdict::ePass; i++)
    {
        runner.Step(view);
    }
    EXPECT_EQ(port.mAnswer.mVerdict, Bot::Verdict::ePass);
    for (const Bot::Starts& starts : port.mAsked)
    {
        EXPECT_LE(starts.mFirst, 80);
    }
}

// A stop passes by itself, but from it he gets no farther than without it: he does not go there. From one that leads on he goes, and from one from where every try comes as
// far as only the best did without it: what came and went on the way (a saw) lies behind him
TEST(BotCoreRunner, AStopThatLeadsNowhereIsNotPlayed)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(275, 110, false);
    const BotCore::Cell to = map.NodeAt(600, 110, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    struct Case final
    {
        s32 mFirst; // where the first try ends without the stop, by a saw (the others at 450, by the Slig)
        s32 mFirstFromIt;
        s32 mFromIt;
        bool mLeads;
        bool mSawAgain = false; // from the stop too it is the saw that ends the first try
        bool mWall = false;     // what ends the others is a wall that hangs on a switch
    };
    const Guid wall = Guid::NewGuid();
    BotCore::Lever lever;
    lever.mId = 3;
    lever.mSwitch = 21;
    lever.mHangs = {BotCore::NumberOfGuid(wall)};
    for (const Case& c : {Case{450, 450, 450, false}, Case{450, 590, 590, true}, Case{300, 450, 450, true}, Case{300, 375, 450, false}, Case{300, 450, 450, false, true}, Case{300, 450, 450, false, false, true}})
    {
        const bool leads = c.mLeads;
        SCOPED_TRACE(std::to_string(c.mFirst) + " " + std::to_string(c.mFirstFromIt));
        TablePort port;
        port.mLook = [&]() {
            // (the look-ahead's world at the end of the stop: he stands a little further on)
            auto there = std::make_unique<BotCore::WorldView>(map);
            BotCore::Mudokon mud;
            mud.mId = 7;
            mud.mCell = to;
            mud.mTalkCells = {to};
            there->Add(mud);
            there->Add(lever);
            there->PretendAt(BotCore::Who::Abe(), map.NodeAt(350, 110, false));
            return there;
        };
        BotCore::PossibleActions offers;
        const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
        BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = to;
        mud.mTalkCells = {to};
        view.Add(mud);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), from));
        view.Refresh();
        const Guid saw = Guid::NewGuid();
        const auto dies = [&](const Bot::Ask& ask, s32 first, s32 x, bool bySaw) {
            Bot::Answer answer;
            answer.mVerdict = Bot::Verdict::eNoWay;
            answer.mNever.mKey = 5;
            for (int i = 0; i < 3; i++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + i * 8;
                stop.mKind = Bot::StopKind::eAbeDead;
                stop.mBy = i == 0 && bySaw ? ReliveTypes::eMeatSaw : ReliveTypes::eSlig;
                stop.mByTlv = i == 0 && bySaw ? saw : c.mWall ? wall : Guid();
                stop.mPrim = 0;
                stop.mX = i == 0 ? first : x;
                stop.mY = 110;
                stop.mFrame = 40 + i * i * 20;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
            return answer;
        };
        int played = 0;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            if (ask.mSafeAfter <= BotCore::Widen::Tail())
            {
                answer = dies(ask, c.mFirst, 450, true);
                return;
            }
            // (a stop: it is safe there; what it was for is asked from its end)
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            if (!ask.mMakeThen)
            {
                played++;
                return;
            }
            std::shared_ptr<Bot::Ask> then = ask.mMakeThen(nullptr);
            ASSERT_TRUE(then);
            for (int asks = 0; then; asks++)
            {
                ASSERT_LT(asks, 100);
                answer.mThenAnswer = std::make_shared<Bot::Answer>(dies(*then, c.mFirstFromIt, c.mFromIt, c.mSawAgain));
                then = ask.mMakeThen(answer.mThenAnswer.get());
            }
        };
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        for (int i = 0; i < 120 && played == 0; i++)
        {
            runner.Step(view);
        }
        std::string all;
        for (const std::string& line : port.mLogs)
        {
            all += line.substr(0, 200) + "\n";
        }
        SCOPED_TRACE(all);
        EXPECT_EQ(played > 0, leads);
        EXPECT_EQ(Logged(port, "gets farther: he goes there"), leads);
        EXPECT_EQ(Logged(port, "gets no farther: not there"), !leads);
    }
}

// He dies in the jump over a gap and there is no way round it. Once he stands elsewhere that is looked at anew: a jump that ended him there has the next one tried
TEST(BotCoreRunner, WhetherThereIsAWayRoundIsAskedAnewFromAnotherPlace)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 410, 110, 0));
    in.mLines.push_back(Line(485, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(275, 110, false);
    const BotCore::Cell to = map.NodeAt(600, 110, false);
    const auto worldAt = [&](BotCore::Cell cell) {
        auto view = std::make_unique<BotCore::WorldView>(map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = to;
        mud.mTalkCells = {to};
        view->Add(mud);
        view->SetTrue(BotCore::At(BotCore::Who::Abe(), cell));
        view->Refresh();
        return view;
    };
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    const std::unique_ptr<BotCore::WorldView> first = worldAt(from);
    std::unique_ptr<BotCore::WorldView> second; // (where the stop is)
    const auto atTheStop = [&]() {
        const std::vector<BotCore::Cell> stops = first->CellsOf({BotCore::PlaceKind::eNearer, 0});
        return worldAt(stops.empty() ? from : stops[0]);
    };
    port.mLook = atTheStop;
    ASSERT_FALSE(first->WayEdges(from, to).empty());
    const auto dies = [](const Bot::Ask& ask, s32 x) {
        Bot::Answer answer;
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMine;
            stop.mPrim = 0;
            stop.mX = x;
            stop.mY = 110;
            stop.mFrame = 40 + i * i * 20;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
        return answer;
    };
    int played = 0;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        if (ask.mSafeAfter <= BotCore::Widen::Tail())
        {
            answer = dies(ask, 435);
            return;
        }
        // (a stop: from there one try gets over the gap, so he goes there)
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        played += ask.mMakeThen ? 0 : 1;
        for (std::shared_ptr<Bot::Ask> then = ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr; then; then = ask.mMakeThen(answer.mThenAnswer.get()))
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>(dies(*then, 590));
        }
    };
    const auto noOther = [&port]() { return std::count_if(port.mLogs.begin(), port.mLogs.end(), [](const std::string& line) { return line.find("there is no other way") != std::string::npos; }); };
    runner.Begin(*first, {BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7})});
    std::string all;
    for (int i = 0; i < 160 && noOther() < 2; i++)
    {
        second = played > 0 && !second ? atTheStop() : std::move(second);
        runner.Step(second ? *second : *first);
    }
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 200) + "\n";
    }
    EXPECT_GT(played, 0) << all;
    EXPECT_EQ(noOther(), 2) << all;
}

// From the stop there is a gap at one start only, between two of those that are asked: every start around the try that got furthest is asked before the stop is no use
TEST(BotCoreRunner, AGapBetweenTheStartsFromAStopIsFoundFrameByFrame)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell to = map.NodeAt(600, 110, false);
    const auto standsAt = [&](BotCore::WorldView& view, s32 x) {
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = to;
        mud.mTalkCells = {to};
        view.Add(mud);
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(x, 110, false));
    };
    TablePort port;
    port.mLook = [&]() {
        auto there = std::make_unique<BotCore::WorldView>(map);
        standsAt(*there, 350);
        return there;
    };
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) { BotCore::Go::Find(view, o); });
    BotCore::WorldView view(map);
    standsAt(view, 275);
    view.Refresh();
    const s32 gap = 303;
    const auto asked = [gap](const Bot::Ask& ask, bool fromTheStop) {
        Bot::Answer answer;
        answer.mNever.mKey = 5;
        for (s32 start = ask.mStarts.mFirst; start <= ask.mStarts.mLast; start += ask.mStarts.mCoarse)
        {
            if (fromTheStop && start == gap)
            {
                answer.mVerdict = Bot::Verdict::ePass;
                answer.mStart = start;
                return answer;
            }
            Bot::Answer::Stop stop;
            stop.mStart = start;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eMovingBomb;
            stop.mPrim = fromTheStop && std::abs(start - gap) < 17 ? 2 : 1;
            stop.mX = 450;
            stop.mY = 110;
            stop.mFrame = start + 40 + (start * start) % 37;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({start, false});
        }
        answer.mVerdict = Bot::Verdict::eNoWay;
        return answer;
    };
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        if (!ask.mMakeThen || ask.mSafeAfter <= BotCore::Widen::Tail())
        {
            answer = asked(ask, false);
            return;
        }
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        for (std::shared_ptr<Bot::Ask> then = ask.mMakeThen(nullptr); then; then = ask.mMakeThen(answer.mThenAnswer.get()))
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>(asked(*then, true));
            if (answer.mThenAnswer->mVerdict == Bot::Verdict::ePass)
            {
                return;
            }
        }
    };
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 120 && !Logged(port, "the next action passes"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "the next action passes"));
    EXPECT_FALSE(Logged(port, "gets no farther"));
}

// Somebody stands by the portal and scares its doves off each time its screen is loaded: to go there without them is no use, they come back only when he leaves it, and then it is
// the same way again (Stockyards 3: to and fro between two screens for ever). That one has to change. Doves that he scares off himself are given up as before: he may come back to
// them from another side
TEST(BotCoreRunner, DovesThatSomebodyByThePortalScaresAreNotGivenUp)
{
    for (const ReliveTypes scarer : {ReliveTypes::eSlig, ReliveTypes::eNone})
    {
        Bot::NavInput in;
        in.mLines.push_back(Line(250, 110, 610, 110, 0));
        Bot::NavGraph map;
        map.Build(in);
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = map.NodeAt(600, 110, false);
        mud.mTalkCells = {mud.mCell};
        view.Add(mud);
        view.SetTrue(BotCore::BirdsAt(5));
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 110, false)));
        view.Refresh();
        TablePort port;
        BotCore::PossibleActions offers;
        const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
        BotCore::Runner runner(port, offers, [&there](const BotCore::WorldView& now, BotCore::PossibleActions& o) {
            BotCore::Go::Find(now, o);
            o.Add<FakeAction>("Sing", BotCore::Facts{there, BotCore::BirdsAt(5)}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
        });
        port.mRespond = [scarer](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::eNoWay;
            for (int i = 0; i < 3; i++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + i * 8;
                stop.mKind = Bot::StopKind::eKeepBroken;
                stop.mBy = scarer;
                stop.mKeep = 0;
                stop.mPrim = 0;
                stop.mX = 435;
                stop.mY = 110;
                stop.mFrame = 40 + i * i * 20;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
        };
        runner.Begin(view, {BotCore::Rescued(7)});
        for (int i = 0; i < 200 && runner.Step(view) != BotCore::Turn::eStuck; i++)
        {
        }
        EXPECT_EQ(Logged(port, "asked again without it"), scarer == ReliveTypes::eNone);
        EXPECT_EQ(Logged(port, "cells to stop in first") && scarer != ReliveTypes::eNone, false); // (nor to a stop on the way: from there nothing would keep them)
        EXPECT_TRUE(Logged(port, "never: Go to place 0#7") || scarer == ReliveTypes::eNone);
    }
}

// A Slig that does not know of him sees him on every way to a stop, and the way without a stop is his end at every start. Then, last of all, the stops are asked without that wish: seen he
// may still get to one and be out of its sight (FeeCo's path 4: behind the last crate he waited for a moment at which two Sligs look away, for ever)
TEST(BotCoreRunner, StopsWhereASligSeesHimAreAskedForLastOfAll)
{
    Bot::NavInput in;
    in.mPath = 5;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    Bot::World world;
    Bot::SligAt slig;
    slig.mId = 5002;
    slig.mGuid = Guid::NewGuid();
    world.mSligs = {slig};
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Bot::Move::eIdle;
    abe.mPath = in.mPath;
    abe.mX = 275;
    abe.mY = 110;
    BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.CalmSligs().size(), 1u);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = map.NodeAt(600, 110, false);
    ASSERT_GE(mud.mCell, 0);
    mud.mTalkCells = {mud.mCell};
    view.Add(mud);
    view.Refresh();
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView& now, BotCore::PossibleActions& o) {
        BotCore::Go::Find(now, o);
        o.Add<FakeAction>("Blind it", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slig.mGuid))}, 5u);
    });
    bool seenAtAStop = false;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        seenAtAStop = seenAtAStop || (ask.mKeeps.empty() && runner.InHand().find("Go to place 7#") != std::string::npos);
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = ask.mKeeps.empty() ? Bot::StopKind::eAbeDead : Bot::StopKind::eKeepBroken;
            stop.mBy = ReliveTypes::eSlig;
            stop.mByTlv = slig.mGuid;
            stop.mById = slig.mGuid;
            stop.mKeep = ask.mKeeps.empty() ? -1 : 0;
            stop.mPrim = 0;
            stop.mX = 485;
            stop.mY = 110;
            stop.mFrame = 40 + i * i * 20;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {there});
    for (int i = 0; i < 1500 && !Logged(port, "never: Go to place 0#7") && runner.Step(view) != BotCore::Turn::eStuck; i++)
    {
    }
    ASSERT_TRUE(Logged(port, "never: Go to place 0#7"));
    // (once with the wish, given up; then once more, and those asks have none to keep)
    const auto cuts = std::count_if(port.mLogs.begin(), port.mLogs.end(), [](const std::string& log) { return log.find("cells to stop in first") != std::string::npos; });
    EXPECT_EQ(cuts, 2);
    EXPECT_TRUE(seenAtAStop);
}

// A Slig sees him where he stands already: that it shall not know of him is given up at once, not after every width of every way (the Slig that a lever of the Barracks'
// path 7 lets out: he has a second to be gone from its ledge)
TEST(BotCoreRunner, ASligThatSeesHimAlreadyIsNoReasonToStay)
{
    Bot::NavInput in;
    in.mPath = 5;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    Bot::World world;
    Bot::SligAt slig;
    slig.mId = 5002;
    slig.mGuid = Guid::NewGuid();
    world.mSligs = {slig};
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Bot::Move::eIdle;
    abe.mPath = in.mPath;
    abe.mX = 275;
    abe.mY = 110;
    BotCore::WorldView view(world, abe, map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = map.NodeAt(600, 110, false);
    ASSERT_GE(mud.mCell, 0);
    mud.mTalkCells = {mud.mCell};
    view.Add(mud);
    view.Refresh();
    for (const s32 frame : {1, 30})
    {
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [](const BotCore::WorldView& now, BotCore::PossibleActions& o) { BotCore::Go::Find(now, o); });
        s32 asks = 0;
        s32 without = 0;
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            asks++;
            without = without == 0 && ask.mKeeps.empty() ? asks : without;
            answer = Bot::Answer();
            answer.mVerdict = ask.mKeeps.empty() ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eKeepBroken;
            stop.mBy = ReliveTypes::eSlig;
            stop.mByTlv = stop.mById = slig.mGuid;
            stop.mKeep = 0;
            stop.mPrim = 0;
            stop.mFrame = frame;
            answer.mStops.assign(ask.mKeeps.empty() ? 0 : 3, stop);
            answer.mTried.push_back({0, ask.mKeeps.empty()});
        };
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7})});
        for (int i = 0; i < 400 && without == 0 && runner.Step(view) != BotCore::Turn::eStuck; i++)
        {
        }
        EXPECT_EQ(without == 2, frame == 1);
    }
}

// He dies in the jump of the nearest way, so another way is asked, and what the next action needs breaks on that one. When that wish is given up the nearest way is asked
// again first: with the wish it may not have been seen how far it leads
TEST(BotCoreRunner, WithTheWishGivenUpTheFirstWayIsAskedAgain)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 410, 110, 0));
    in.mLines.push_back(Line(460, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell to = map.NodeAt(600, 110, false);
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = to;
    mud.mTalkCells = {to};
    view.Add(mud);
    view.SetTrue(BotCore::SwitchIs(5, 1));
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(275, 110, false)));
    view.Refresh();
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Fact there = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 7});
    BotCore::Runner runner(port, offers, [&there](const BotCore::WorldView& now, BotCore::PossibleActions& o) {
        BotCore::Go::Find(now, o);
        o.Add<FakeAction>("Talk", BotCore::Facts{there, BotCore::SwitchIs(5, 1)}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
    });
    std::vector<std::size_t> lines; // (how long each line asked is: the two ways differ in that)
    std::size_t other = 0;          // which ask was the first by the other way
    std::size_t again = 0;          // and which without the wish
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        other = other == 0 && Logged(port, ": another way") ? lines.size() : other;
        again = again == 0 && Logged(port, "asked again without it") ? lines.size() : again;
        lines.push_back(ask.mLine.size());
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            const bool breaks = !ask.mKeeps.empty() && other != 0;
            stop.mKind = breaks ? Bot::StopKind::eKeepBroken : Bot::StopKind::eAbeDead;
            stop.mBy = breaks ? ReliveTypes::eNone : ReliveTypes::eMine;
            stop.mKeep = breaks ? 0 : -1;
            stop.mPrim = 0;
            stop.mX = 435;
            stop.mY = 110;
            stop.mFrame = 40 + i * i * 20;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 200 && again == 0; i++)
    {
        runner.Step(view);
    }
    std::string all;
    for (const std::string& line : port.mLogs)
    {
        all += line.substr(0, 160) + "\n";
    }
    ASSERT_GT(other, 0u) << all;
    ASSERT_GT(again, other) << all;
    EXPECT_NE(lines[other], lines[0]) << all;
    EXPECT_EQ(lines[again], lines[0]) << all;
}

// A chant takes a Slig over only while the others are off the screen: every moment is asked for before anything is done about them
TEST(BotCoreTakeOver, IsAMatterOfWhen)
{
    EXPECT_TRUE(BotCore::TakeOver(5, 0, {}).IsAMatterOfWhen());
}

// The Slig he takes over has to be his still when the frames after the line are over (another may shoot it at once); what is over by itself has not to stay
TEST(BotCoreTakeOver, TheSligHasToStayHis)
{
    for (const BotCore::Fact& fact : {BotCore::Holds(5), BotCore::Rescued(7)})
    {
        Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&fact](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Do it", BotCore::Facts{}, BotCore::Facts{fact}, 5u); });
        bool stays = false;
        port.mRespond = [&stays](const Bot::Ask& ask, Bot::Answer&) { stays = static_cast<bool>(ask.mStays); };
        const BotCore::WorldView view(map);
        runner.Begin(view, {fact});
        runner.Step(view);
        ASSERT_GE(port.mPuts, 1);
        EXPECT_EQ(stays, fact == BotCore::Holds(5));
    }
}

// A Slig is owed (it ended him beyond a passage he was put back before): taken over it is his, and that is a change of it though it stands where it stood
TEST(BotCoreTakeOver, ASligThatIsOwedAndHisNowIsChanged)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Sligger slig;
    slig.mId = 5;
    slig.mAlive = true;
    slig.mCamera = 1;
    slig.mGuid = Guid::NewGuid();
    bool his = false;
    port.mLook = [&]() {
        auto now = std::make_unique<BotCore::WorldView>(map);
        BotCore::Sligger there = slig;
        there.mHeld = his;
        now->Add(there);
        return now;
    };
    const BotCore::Fact changed = BotCore::Changed(slig.StopperKey());
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<FakeAction>("Do it", BotCore::Facts{}, BotCore::Facts{BotCore::Holds(5), changed}, 5u); });
    BotCore::Never owed;
    owed.mAction = "Go";
    owed.mStoppers.emplace_back();
    owed.mStoppers[0].mTlv = slig.mGuid;
    owed.mStoppers[0].mScreen = slig.mCamera;
    std::function<bool(bool)> done;
    port.mRespond = [&done](const Bot::Ask& ask, Bot::Answer&) { done = ask.mDone.mFact; };
    BotCore::WorldView view(map);
    view.Add(slig);
    runner.Begin(view, {BotCore::Holds(5)});
    runner.Owe({owed});
    runner.Step(view);
    ASSERT_TRUE(done);
    EXPECT_FALSE(done(true));
    his = true;
    EXPECT_TRUE(done(true));
}

// The same with a hunter that is owed: an action that says it changes that one only later (a chant that makes him unseen moves nobody) has done its work with its own goal, one
// that says it changes it now has not while the hunter is on its screen
TEST(BotCoreRunner, WhatIsOwedIsNotAskedOfAnActionThatChangesItOnlyLater)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    Bot::NavGraph map;
    map.Build(in);
    BotCore::Hunter hunter;
    hunter.mId = 9;
    hunter.mGuid = Guid::NewGuid();
    hunter.mCell = map.NodeAt(300, 110, false);
    const BotCore::Fact changed = BotCore::Changed(BotCore::NumberOfGuid(hunter.mGuid));
    class Later final : public FakeAction
    {
    public:
        Later(const BotCore::Facts& changes, BotCore::Facts later) : FakeAction("Do it", BotCore::Facts{}, changes, 5u), mLater(std::move(later)) {}
        BotCore::Facts ComesLater() const override { return mLater; }

    private:
        BotCore::Facts mLater;
    };
    for (const bool later : {false, true})
    {
        TablePort port;
        port.mLook = [&]() {
            auto now = std::make_unique<BotCore::WorldView>(map);
            now->Add(hunter);
            return now;
        };
        std::function<bool(bool)> done;
        port.mRespond = [&done](const Bot::Ask& ask, Bot::Answer&) { done = ask.mDone.mFact; };
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<Later>(BotCore::Facts{BotCore::Unseen(), changed}, later ? BotCore::Facts{changed} : BotCore::Facts{}); });
        BotCore::WorldView view(map);
        view.Add(hunter);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(350, 110, false)));
        BotCore::Never owed;
        owed.mAction = "Go";
        owed.mStoppers.emplace_back();
        owed.mStoppers[0].mTlv = hunter.mGuid;
        owed.mStoppers[0].mScreen = view.ScreenOfCreature(hunter.mGuid);
        ASSERT_GE(owed.mStoppers[0].mScreen, 0);
        runner.Begin(view, {BotCore::Unseen()});
        runner.Owe({owed});
        runner.Step(view);
        ASSERT_TRUE(done);
        EXPECT_EQ(done(true), later);
        EXPECT_FALSE(done(false)); // (the line is not over)
    }
}

// A Paramite is owed. Where what he goes for is on its very screen it is dealt with when it eats; when that is on another screen, only when it is gone from its own
TEST(BotCoreRunner, OneThatIsOwedAndEatsIsNoMatterForWhatHeDoesOnItsScreen)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(250, 110, 610, 110, 0)); // (two screens)
    Bot::NavGraph map;
    map.Build(in);
    for (const bool there : {false, true})
    {
        const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
        BotCore::Hunter hunter;
        hunter.mId = 9;
        hunter.mGuid = Guid::NewGuid();
        hunter.mCell = map.NodeAt(500, 110, false);
        hunter.mEatsMeat = true;
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mTalkCells = {map.NodeAt(there ? 590 : 275, 110, false)};
        ASSERT_GE(mud.mTalkCells[0], 0);
        BotCore::WorldView view(map);
        view.Add(hunter);
        view.Add(mud);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(there ? 265 : 390, 110, false)));
        view.Refresh();
        bool eats = false;
        TablePort port;
        port.mLook = [&]() {
            auto now = std::make_unique<BotCore::WorldView>(map);
            now->Add(hunter);
            now->Add(mud);
            now->Refresh();
            now->SetTrue(eats ? BotCore::Eats(9) : BotCore::Hunts(9));
            return now;
        };
        std::function<bool(bool)> done;
        port.mRespond = [&done](const Bot::Ask& ask, Bot::Answer&) { done = ask.mDone.mFact; };
        BotCore::PossibleActions offers;
        const BotCore::Fact changed = BotCore::Changed(BotCore::NumberOfGuid(hunter.mGuid));
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<BotCore::Go>(BotCore::Who::Abe(), place);
            o.Add<FakeAction>("Feed", BotCore::Facts{}, BotCore::Facts{changed}, 2u);
        });
        BotCore::Never owed;
        owed.mAction = BotCore::Go(BotCore::Who::Abe(), place).Text();
        owed.mStoppers.emplace_back();
        owed.mStoppers[0].mTlv = hunter.mGuid;
        owed.mStoppers[0].mScreen = view.ScreenOfCreature(hunter.mGuid);
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        runner.Owe({owed});
        runner.Step(view);
        ASSERT_TRUE(Logged(port, "ask Feed"));
        ASSERT_TRUE(done);
        EXPECT_FALSE(done(true));
        eats = true;
        EXPECT_EQ(done(true), there);
    }
}

// A Fleech behind a gate ended him beyond a passage he was put back before. The lever that opens the gate deals with it, though it is on the screen it was on: let out, it is
// somewhere else before long (Mudanchee 2: he pulled the lever, and still would not go to the lock)
TEST(BotCoreRunner, OneThatIsOwedIsDoneWithOnceItIsLetOut)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    Bot::NavFeature gate = Feature(Bot::FeatureKind::eBarrier, 450, 230, 474, 260);
    gate.mSwitch = 121;
    gate.mStartClosed = true;
    gate.mSolid = true;
    in.mFeatures = {gate};
    Bot::NavGraph map;
    map.Build(in);
    Bot::World world;
    const auto thing = [&world](Bot::EntityKind kind, u32 id, s32 x, s32 switchId) {
        Bot::Entity e;
        e.mKind = kind;
        e.mId = id;
        e.mGuid = Guid::NewGuid();
        e.mX1 = x - 12;
        e.mX2 = x + 12;
        e.mY1 = 240;
        e.mY2 = 260;
        e.mSwitch = switchId;
        world.mEntities.push_back(e);
        return e.mGuid;
    };
    thing(Bot::EntityKind::eLever, 21, map.Nodes()[2].mX, 121);
    const Guid fleech = thing(Bot::EntityKind::eFleech, 22, 500, 0);
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = map.Nodes()[1].mX;
    abe.mY = 260;
    BotCore::WayBack back;
    Bot::Answer::Stop by;
    by.mBy = ReliveTypes::eFleech;
    by.mById = Guid::NewGuid();
    by.mByTlv = fleech;
    std::string what;
    back.Keep(Bot::Checkpoint(), "Go on", -1);
    ASSERT_TRUE(back.ChooseAfterHisEnd(BotCore::WorldView(world, abe, map), by, what));
    const std::vector<BotCore::Never> owed = back.Owed(BotCore::WorldView(world, abe, map));
    ASSERT_EQ(owed.size(), 1u);
    ASSERT_GE(owed[0].mStoppers[0].mScreen, 0);
    for (const bool open : {false, true})
    {
        world.mSwitches[121] = open ? 1 : 0;
        const BotCore::WorldView view(world, abe, map);
        TablePort port;
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Go on", BotCore::Facts{}, BotCore::Facts{BotCore::Holds(5)}, 1u);
            o.Add<FakeAction>("Let it out", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(fleech))}, 2u);
        });
        runner.Begin(view, {BotCore::Holds(5)});
        runner.Owe(owed);
        runner.Step(view);
        EXPECT_EQ(Logged(port, "ask Let it out"), !open);
        EXPECT_EQ(Logged(port, "ask Go on"), open);
    }
}

// Meat thrown from a floor it is never eaten from: when the budget of the step is used up it is that floor that is out, not the feeding, while another floor is there
TEST(BotCoreRunner, AFloorThatUsedUpTheBudgetIsOutNotTheAction)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(256, 100, 624, 100, 0), Line(256, 300, 624, 300, 0)};
    Bot::NavGraph map;
    map.Build(in);
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 300;
    abe.mY = 100;
    BotCore::WorldView view(Bot::World(), abe, map);
    BotCore::Target eater;
    eater.mId = 4001;
    eater.mStopKey = 4002;
    eater.mX = 500;
    eater.mY = 300;
    eater.mEats = true;
    view.Add(eater);
    view.SetTrue(BotCore::Thrown(BotCore::Throwing::eCarries));
    view.Refresh();
    TablePort port;
    port.mRespond = [](const Bot::Ask&, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        answer.mFrames = 1000000;
        Bot::Answer::Stop stop;
        stop.mKind = Bot::StopKind::eFactNotTrue;
        stop.mPrim = 2;
        answer.mStops.push_back(stop);
        answer.mTried.push_back({0, false});
    };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView& v, BotCore::PossibleActions& o) { BotCore::Throw::Find(v, o); });
    runner.Begin(view, {BotCore::Changed(eater.mStopKey)});
    for (int i = 0; i < 4 && !Logged(port, "BUDGET"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "BUDGET"));
    EXPECT_TRUE(Logged(port, "never from this floor"));
    EXPECT_FALSE(Logged(port, "never: Feed"));
}

// An action that tried the floor about where he stands: the cells of that floor on his screen are of no use, the ones of the next screen were not tried (the Stockyards' path 2:
// a bomb was never thrown at from the only cell a throw reaches it from, for he had tried it from the other end of that floor)
TEST(BotCoreRunner, WhatFailsFromAFloorIsStillTriedWhereThatFloorGoesOnOverTheNextScreen)
{
    struct FromAFloor final : public BotCore::Action
    {
        BotCore::Place mPlace;
        BotCore::Cell mWalksTo;
        FromAFloor(BotCore::Place place, BotCore::Cell walksTo) : mPlace(place), mWalksTo(walksTo) {}
        BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
        BotCore::Facts Preconditions() const override { return {BotCore::In(BotCore::Who::Abe(), mPlace)}; }
        BotCore::Facts ExpectedResult() const override { return {BotCore::Dead(7005)}; }
        BotCore::Lines InputToPerform(const BotCore::WorldView&) const override { return {mWalksTo < 0 ? BotCore::Line{BotCore::Step::Until(BotCore::Dead(7005))} : BotCore::Line{BotCore::Step::MoveTo(mWalksTo, Bot::Gait::eRun), BotCore::Step::Until(BotCore::Dead(7005))}}; }
        s32 Cost(const Bot::NavGraph&) const override { return 1; }
        std::string Text() const override { return "Throw it"; }
        Tried WhatItTries() const override { return Tried::eFloor; }
    };
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 210, 1640, 210, 0));
    Bot::NavGraph map;
    map.Build(in);
    const std::vector<BotCore::Cell> cells = {map.NodeAt(1564, 210, false), map.NodeAt(1489, 210, false), map.NodeAt(464, 210, false), map.NodeAt(1314, 210, false)};
    ASSERT_TRUE(std::all_of(cells.begin(), cells.end(), [](BotCore::Cell cell) { return cell >= 0; }));
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mTalkCells = cells;
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), cells[0]));
    view.Refresh();
    ASSERT_NE(view.ScreenOfCell(cells[0]), view.ScreenOfCell(cells[2]));
    for (const bool walks : {false, true})
    {
        TablePort port;
        port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = {};
            answer.mVerdict = Bot::Verdict::eNoWay;
            for (int i = 0; i < 3; i++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + i * 8;
                stop.mKind = Bot::StopKind::eFactNotTrue;
                stop.mPrim = 0;
                stop.mFrame = stop.mStart + 600;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
        };
        BotCore::PossibleActions offers;
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FromAFloor>(place, walks ? cells[1] : -1);
            o.Add<BotCore::Go>(BotCore::Who::Abe(), place);
        });
        runner.Begin(view, {BotCore::Dead(7005)});
        for (int i = 0; i < 30 && !Logged(port, "never from this floor"); i++)
        {
            runner.Step(view);
        }
        ASSERT_TRUE(Logged(port, "never from this floor")) << AllOf(port);
        std::set<BotCore::Cell> barred;
        for (const auto& bar : runner.Barred())
        {
            barred.insert(bar.mCell);
        }
        EXPECT_EQ(barred, walks ? (std::set<BotCore::Cell>{cells[0], cells[1]}) : (std::set<BotCore::Cell>{cells[0], cells[1], cells[3]}));
    }
}

// Hunters are the end of him where he stands, and the place has a cell on another level, where they do not follow him: that comes before anything is done about
// them. When there is no plan with it the floor he is on is good again, and they are fed
TEST(BotCoreRunner, AnotherLevelOfThePlaceComesBeforeWhatIsDoneAboutTheHunters)
{
    Bot::NavInput in;
    in.mLines = {Line(250, 110, 610, 110, 0), Line(250, 210, 610, 210, 0)};
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell here = map.NodeAt(300, 210, false);
    const BotCore::Cell above = map.NodeAt(300, 110, false);
    ASSERT_GE(here, 0);
    ASSERT_GE(above, 0);
    const BotCore::Place place{BotCore::PlaceKind::eHello, 7};
    BotCore::Hunter hunter;
    hunter.mId = 9;
    hunter.mGuid = Guid::NewGuid();
    hunter.mCell = here;
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mTalkCells = {here, above};
    view.Add(mud);
    view.Add(hunter);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    view.Refresh();
    TablePort port;
    port.mRespond = [&hunter](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = {};
        answer.mVerdict = Bot::Verdict::eNoWay;
        for (int i = 0; i < 3; i++)
        {
            Bot::Answer::Stop stop;
            stop.mStart = ask.mStarts.mFirst + i * 8;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eParamite;
            stop.mById = hunter.mGuid;
            stop.mByTlv = hunter.mGuid;
            stop.mPrim = 1;
            stop.mFrame = 40 + i * i * 20;
            answer.mStops.push_back(stop);
            answer.mTried.push_back({stop.mStart, false});
        }
    };
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Ring", BotCore::Facts{BotCore::In(BotCore::Who::Abe(), place)}, BotCore::Facts{BotCore::SwitchIs(5, 1)}, 4u);
        o.Add<FakeAction>("Feed", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(hunter.mGuid))}, 2u);
    });
    runner.Begin(view, {BotCore::SwitchIs(5, 1)});
    for (int i = 0; i < 40 && !Logged(port, "plan: Feed > Ring"); i++)
    {
        EXPECT_FALSE(Logged(port, "never (early") && !Logged(port, "never from this floor"));
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "never from this floor"));
    EXPECT_TRUE(Logged(port, "plan: Feed > Ring"));
    EXPECT_TRUE(runner.Barred().empty());
}

// What was seen to pass from the end of a line is what he does there, also when a plan made anew would begin with something else
TEST(BotCoreRunner, WhatWasSeenToPassIsDoneNext)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    const BotCore::Fact there = BotCore::SwitchIs(5, 1);
    bool arrived = false;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Go there", BotCore::Facts{}, BotCore::Facts{there}, 4u);
        o.Add<FakeAction>("Seen to pass", BotCore::Facts{there}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
        if (arrived)
        {
            o.Add<DoIt>(); // (cheaper)
        }
    });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        if (ask.mThen)
        {
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::ePass;
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {BotCore::Rescued(7)});
    runner.Step(view);
    ASSERT_TRUE(Logged(port, "ask Go there"));
    arrived = true;
    view.SetTrue(there);
    for (int i = 0; i < 4 && !Logged(port, "ask Seen to pass"); i++)
    {
        EXPECT_FALSE(Logged(port, "ask Do it"));
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "ask Seen to pass"));
}

// The same after a switch that is turned for good, where the next action has more than one way: the way on is found by a look at large, and it is the next step of the plan. (Mudanchee,
// vault 5: the lever opened the gates and the Scrab was seen to kill the Fleeches behind them; the plan made anew was cheaper by turning the lever back)
TEST(BotCoreRunner, TheWayOnFromASwitchThatIsTheNextStepOfThePlanIsDoneNext)
{
    Bot::NavGraph map;
    LookingPort port(map);
    BotCore::PossibleActions offers;
    const BotCore::Fact open = BotCore::SwitchIs(5, 1);
    bool pulled = false;
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Pull", BotCore::Facts{}, BotCore::Facts{open}, 4u);
        o.Add<FakeAction>("Seen to pass", BotCore::Facts{open}, BotCore::Facts{BotCore::Rescued(7)}, 5u, 2u);
        if (pulled)
        {
            o.Add<DoIt>(); // (cheaper)
        }
    });
    port.mRespond = [&port, &open](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        port.mTrue = {open};
        if (ask.mMakeThen && ask.mMakeThen(nullptr)) // (after the last step there is nothing more to ask)
        {
            Bot::Answer no;
            no.mVerdict = Bot::Verdict::eNoWay;
            no.mTried.push_back({0, false});
            no.mStops.push_back({});
            ASSERT_TRUE(ask.mMakeThen(&no)); // (the second way is the one that passes)
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::ePass;
        }
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 5);
    runner.Begin(view, {BotCore::Rescued(7)});
    for (int i = 0; i < 4 && !Logged(port, "the next action passes from the end of this line"); i++)
    {
        runner.Step(view);
    }
    ASSERT_TRUE(Logged(port, "the next action passes from the end of this line")) << port.Said();
    pulled = true;
    view.SetTrue(open);
    for (int i = 0; i < 4 && !Logged(port, "ask Seen to pass"); i++)
    {
        runner.Step(view);
        EXPECT_FALSE(Logged(port, "ask Do it"));
    }
    EXPECT_TRUE(Logged(port, "ask Seen to pass way 1 "));
}

// Two variants with the same steps, and one with other ones: when the first fails in its first step, the second is not asked (it would fail alike), the third is
class ThreeWays final : public BotCore::Action
{
public:
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override { return {}; }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Rescued(7)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        const BotCore::Step chant = BotCore::Step::Press(Bot::Btn::eChant);
        const BotCore::Step hop = BotCore::Step::Press(Bot::Btn::eHop);
        return {{chant, chant, hop}, {chant, chant, chant}, {hop, chant}};
    }
    s32 Cost(const Bot::NavGraph&) const override { return 10; }
    std::string Text() const override { return "Three ways"; }
};

TEST(BotCoreRunner, AVariantThatBeginsAsAFailedOneIsNotAsked)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<ThreeWays>(); });
    port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    port.mAnswer.mNever.mKey = 5;
    for (int i = 0; i < 4; i++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = i * 8;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eSlig;
        stop.mPrim = 0;
        stop.mFrame = 40 + i * i * 20;
        port.mAnswer.mStops.push_back(stop);
        port.mAnswer.mTried.push_back({i * 8, false});
    }
    const BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::Rescued(7)});
    runner.Step(view);
    runner.Step(view);
    ASSERT_GE(port.mLineLens.size(), 2u);
    EXPECT_EQ(port.mLineLens[0], 3u);
    EXPECT_EQ(port.mLineLens[1], 2u); // (the third: the second is as good as asked)
    EXPECT_EQ(runner.Count().mSame, 1);
}

// Three ways while the answers are read, and one once the next ask is made: what was learned of the last way takes the others out of the map
class LosesItsWays final : public BotCore::Action
{
public:
    explicit LosesItsWays(const TablePort& port) : mPort(port) {}
    BotCore::Who WhoDoes() const override { return BotCore::Who::Abe(); }
    BotCore::Facts Preconditions() const override
    {
        mLost = mPort.mPuts >= 2; // (read just before the ask)
        return {};
    }
    BotCore::Facts ExpectedResult() const override { return {BotCore::Rescued(7)}; }
    BotCore::Lines InputToPerform(const BotCore::WorldView&) const override
    {
        const BotCore::Step chant = BotCore::Step::Press(Bot::Btn::eChant);
        const BotCore::Step hop = BotCore::Step::Press(Bot::Btn::eHop);
        return mLost ? BotCore::Lines{{chant}} : BotCore::Lines{{chant}, {hop, chant}, {hop, hop, chant}};
    }
    s32 Cost(const Bot::NavGraph&) const override { return 10; }
    std::string Text() const override { return "Lose its ways"; }

private:
    const TablePort& mPort;
    mutable bool mLost = false;
};

TEST(BotCoreRunner, AWayThatIsGoneWhenItsTurnComesIsNotAsked)
{
    Bot::NavGraph map;
    TablePort port;
    BotCore::PossibleActions offers;
    BotCore::Runner runner(port, offers, [&port](const BotCore::WorldView&, BotCore::PossibleActions& o) { o.Add<LosesItsWays>(port); });
    port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
    port.mAnswer.mNever.mKey = 5;
    for (int i = 0; i < 4; i++)
    {
        Bot::Answer::Stop stop;
        stop.mStart = i * 8;
        stop.mKind = Bot::StopKind::eAbeDead;
        stop.mBy = ReliveTypes::eSlig;
        stop.mPrim = 0;
        stop.mFrame = 40 + i * i * 20;
        port.mAnswer.mStops.push_back(stop);
        port.mAnswer.mTried.push_back({i * 8, false});
    }
    const BotCore::WorldView view(map);
    runner.Begin(view, {BotCore::Rescued(7)});
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 2000 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = runner.Step(view);
    }
    ASSERT_GE(port.mLineLens.size(), 3u);
    EXPECT_EQ(port.mLineLens[1], 2u);
    EXPECT_EQ(port.mLineLens[2], 1u) << AllOf(port);
    EXPECT_TRUE(Logged(port, "is not there any more"));
    EXPECT_NE(turn, BotCore::Turn::eAsking) << "it comes to an end";
}

TEST(BotCoreRoute, GoesOnToTheNextOfThePathsHeComesThroughTwice)
{
    BotCore::Route route;
    route.Set({}, {"a/1", "a/8", "a/2", "a/8", "b/3"});
    EXPECT_EQ(route.In("a", 1).mNextPath, 8);
    EXPECT_EQ(route.In("a", 1).mAfterPath, 2);
    EXPECT_EQ(route.In("a", 8).mNextPath, 2);
    EXPECT_EQ(route.In("a", 8).mNextPath, 2) << "asked again on the same path";
    EXPECT_EQ(route.In("a", 2).mNextPath, 8);
    const BotCore::Route::Stop hall = route.In("a", 8);
    EXPECT_EQ(hall.mNextPath, 3);
    EXPECT_EQ(hall.mNextLevel, "b");
    EXPECT_TRUE(route.In("b", 3).mPlays);
    EXPECT_EQ(route.In("b", 3).mNextPath, -1) << "the last one";
    EXPECT_FALSE(route.In("c", 1).mPlays);
}

// The next path is two floors with no way between them, each with a door he comes in by, and only the upper one has the way out the route goes on by
TEST(BotCoreRoute, TheExitThatComesInWhereTheNextPathGoesOnIsTheOneToTake)
{
    const auto door = [](s32 x, s32 floor, s32 id) {
        Bot::NavFeature f = Feature(Bot::FeatureKind::eDoor, x - 12, floor - 40, x + 12, floor);
        f.mA = id;
        f.mCamera = 3;
        return f;
    };
    Bot::NavInput in;
    in.mPath = 9;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    in.mLines.push_back(Line(250, 900, 610, 900, 0));
    in.mFeatures = {door(300, 110, 1), door(300, 900, 2), door(550, 110, 5)};
    in.mFeatures[2].mDestLevel = 6;
    in.mFeatures[2].mDestPath = 4;
    Bot::NavGraph next;
    next.Build(in);
    ASSERT_EQ(BotCore::LeadsOn::ExitsTo(next, 6, 4).size(), 1u);
    Bot::NavFeature out = Feature(Bot::FeatureKind::eDoor, 0, 0, 24, 40);
    out.mDestPath = 9;
    out.mDestCamera = 3;
    out.mB = 1;
    EXPECT_TRUE(BotCore::LeadsOn::By(out, next, 6, 4));
    out.mB = 2;
    EXPECT_FALSE(BotCore::LeadsOn::By(out, next, 6, 4));
    out.mB = 7;
    EXPECT_TRUE(BotCore::LeadsOn::By(out, next, 6, 4)) << "a door the map does not have: nothing says no";
}

// The way on in the next path is barred by a wall whose lever is on its other floor, where only the other door from here comes in: that door first, and the switch is what is wanted
// there. Not when it is off already, nor when the lever can be got to from where he comes in anyway, nor when there is no way back from it (FeeCo Depot, path 9)
TEST(BotCoreRoute, TheLeverBehindAnotherDoorIsPulledFirst)
{
    const auto door = [](s32 x, s32 floor, s32 id, s32 path, s32 other) {
        Bot::NavFeature f = Feature(Bot::FeatureKind::eDoor, x - 12, floor - 40, x + 12, floor);
        f.mA = id;
        f.mB = other;
        f.mCamera = 3;
        f.mDestCamera = 3;
        f.mDestPath = path;
        return f;
    };
    Bot::NavInput in;
    in.mPath = 2;
    in.mLines.push_back(Line(250, 110, 610, 110, 0));
    in.mFeatures = {door(300, 110, 1, 9, 1), door(500, 110, 2, 9, 2)};
    Bot::NavGraph here;
    here.Build(in);
    const std::vector<s32> exits = BotCore::LeadsOn::ExitsTo(here, -1, 9);
    ASSERT_EQ(exits.size(), 2u);
    for (const bool back : {true, false})
    {
        Bot::NavInput there;
        there.mPath = 9;
        there.mLines.push_back(Line(250, 110, 610, 110, 0));
        there.mLines.push_back(Line(250, 300, 610, 300, 0));
        there.mFeatures = {door(300, 110, 1, 2, 1), door(300, 300, 2, back ? 2 : 7, 2), door(550, 110, 5, 4, 1)};
        there.mFeatures.push_back(Feature(Bot::FeatureKind::eBarrier, 420, 60, 432, 110));
        there.mFeatures.back().mSwitch = 50;
        Bot::NavGraph next;
        next.Build(there);
        const s32 below = next.NodeAt(500, 300, false);
        const s32 above = next.NodeAt(350, 110, false);
        const auto on = [](s32) { return 1; };
        const auto off = [](s32) { return 0; };
        const BotCore::RoundAbout::Errand errand = BotCore::RoundAbout::Before(here, exits, next, -1, 4, {{below, 50}}, on);
        EXPECT_EQ(errand.mExit, back ? exits[1] : -1);
        EXPECT_EQ(errand.mSwitch, back ? 50 : 0);
        EXPECT_EQ(errand.mValue, 0);
        EXPECT_EQ(BotCore::RoundAbout::Before(here, exits, next, -1, 4, {{below, 50}}, off).mExit, -1);
        EXPECT_EQ(BotCore::RoundAbout::Before(here, exits, next, -1, 4, {{below, 50}, {above, 50}}, on).mExit, -1);
    }
    BotCore::Route route;
    route.Set({}, {"a/2", "a/9", "a/4"});
    EXPECT_EQ(route.In("a", 2).mNextPath, 9);
    ASSERT_TRUE(route.GoesRoundBy("a", 9, 2));
    EXPECT_EQ(route.In("a", 2).mAfterPath, 2);
    EXPECT_EQ(route.In("a", 9).mNextPath, 2);
    EXPECT_EQ(route.In("a", 2).mAfterPath, 4);
    EXPECT_EQ(route.In("a", 9).mNextPath, 4);
}

// A torch was left out: from the hall the way leads through the same door again, a few times at most, and then on
TEST(BotCoreRoute, FromTheHallItLeadsToTheSamePathAgainWhileTheHubWantsSomethingOfIt)
{
    BotCore::Route route;
    route.Set({}, {"a/8", "a/2", "a/8", "a/3", "a/8", "b/3"});
    EXPECT_EQ(route.In("a", 8).mNextPath, 2);
    int again = 0;
    EXPECT_EQ(route.In("a", 2).mNextPath, 8);
    while (again < 10 && route.Again())
    {
        again++;
        EXPECT_EQ(route.In("a", 8).mNextPath, 2);
        EXPECT_EQ(route.In("a", 2).mNextPath, 8);
    }
    EXPECT_EQ(again, 3);
    EXPECT_EQ(route.In("a", 8).mNextPath, 3);
    EXPECT_EQ(route.In("a", 3).mNextPath, 8);
    EXPECT_TRUE(route.Again()) << "each door has its own times";
}

TEST(BotCoreRoute, APartOfTheGameFromTheProfile)
{
    BotCore::Route route;
    route.Set({"a/1>2", "a/2+1007", "a/9>b/4"}, {"a/1", "a/5"});
    EXPECT_EQ(route.In("a", 1).mNextPath, 2);
    EXPECT_EQ(route.In("a", 2).mOnlyMud, 1007u);
    EXPECT_EQ(route.In("a", 9).mNextLevel, "b");
    EXPECT_FALSE(route.In("a", 5).mPlays) << "only the parts";
}

TEST(BotCoreOrder, WhenNobodyIsRescuedOnlyWhatStandsAfterTheLastRescueIsDone)
{
    BotCore::Order order;
    std::string error;
    ASSERT_TRUE(BotCore::Order::Parse("route a/1 a/2\nroute b/3\na/1\ndead 5\nrescue 7\ncarry\n", order, error)) << error;
    EXPECT_EQ(order.TheRoute().size(), 3u);
    EXPECT_EQ(order.For("a/1", true).size(), 3u);
    ASSERT_EQ(order.For("a/1", false).size(), 1u);
    EXPECT_EQ(order.For("a/1", false)[0].mText, "carry");
}

// The look-ahead's world after a rescue that set switch 5: the Mudokon is through and the switch is on
class AfterTheSwitchPort final : public TablePort
{
public:
    explicit AfterTheSwitchPort(const Bot::NavGraph& map) : mMap(map) {}
    std::unique_ptr<BotCore::WorldView> Look() override
    {
        auto view = std::make_unique<BotCore::WorldView>(mMap);
        view->PretendAt(BotCore::Who::Abe(), 5);
        view->SetTrue(BotCore::SwitchIs(5, 1));
        view->SetTrue(BotCore::Rescued(8));
        return view;
    }

private:
    const Bot::NavGraph& mMap;
};

// What the goal in hand does is for good (its rescue sets a switch) and shuts the first way out: the way on that is asked for before it is done is the second
// way out. Every way out that leads on is wanted afterwards, not the first alone
TEST(BotCoreOwner, EveryWayOutIsWantedAfterWhatIsForGood)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    for (const s32 x : {230, 480})
    {
        Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, x, 40, x + 20, 104);
        way.mDestPath = 20;
        in.mFeatures.push_back(way);
    }
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    AfterTheSwitchPort port(map);
    const BotCore::Fact switched = BotCore::SwitchIs(5, 1);
    BotCore::Owner owner(port, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Rescue", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8), switched}, 4u);
        o.Add<FakeAction>("Out 0", BotCore::Facts{BotCore::Fact{switched.mKey, 0}}, BotCore::Facts{BotCore::Left(0)}, 5u); // (the door that switch shuts)
        o.Add<FakeAction>("Out 1", BotCore::Facts{}, BotCore::Facts{BotCore::Left(1)}, 6u);
    });
    std::vector<std::size_t> waysOn;
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = Bot::Verdict::ePass;
        answer.mStart = ask.mStarts.mFirst;
        const std::shared_ptr<Bot::Ask> then = ask.mMakeThen ? ask.mMakeThen(nullptr) : nullptr;
        if (then)
        {
            waysOn.push_back(then->mLine.size());
            answer.mThenAnswer = std::make_shared<Bot::Answer>();
            answer.mThenAnswer->mVerdict = Bot::Verdict::ePass;
        }
    };
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 8;
    view.Add(mud);
    view.PretendAt(BotCore::Who::Abe(), 5);
    owner.Enter(view, -1, 20, true, 0);
    for (int i = 0; i < 6 && waysOn.empty(); i++)
    {
        owner.Step(view);
    }
    ASSERT_EQ(waysOn.size(), 1u);
    EXPECT_EQ(waysOn[0], 6u); // the line of the second way out: the first has no plan in that world
}

// The way out is open and he has nothing to throw, and the path has a sack: he takes what it gives before he leaves, once. So he does with one on him where the sack gives
// three (Rupture Farms, path 7: he left with one, and the next path took two). With as many on him as it gives, with two or more, with nothing that gives, or while a hunter is after him, he leaves at once; and what the sack gives may be out of reach
TEST(BotCoreOwner, HeFillsUpBeforeHeLeaves)
{
    Bot::NavInput in;
    in.mCamW = 1000;
    in.mCamH = 1000;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 480, 40, 500, 104);
    way.mDestPath = 20;
    way.mDestLevel = 4;
    in.mFeatures.push_back(way);
    const BotCore::Fact carries = BotCore::Thrown(BotCore::Throwing::eCarries);
    enum class Case : u8 { eEmpty, eCarries, eCarriesLess, eCarriesTwo, eNoSack, eHunted, eOutOfReach, eToAnotherLevel };
    for (const Case now : {Case::eEmpty, Case::eCarries, Case::eCarriesLess, Case::eCarriesTwo, Case::eNoSack, Case::eHunted, Case::eOutOfReach, Case::eToAnotherLevel})
    {
        in.mLevel = now == Case::eToAnotherLevel ? 3 : 4; // (his pockets are emptied at the door of another level)
        Bot::NavGraph map;
        map.Build(in);
        ASSERT_EQ(map.Exits().size(), 1u);
        TablePort port;
        BotCore::Owner owner(port, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            if (now != Case::eOutOfReach)
            {
                o.Add<FakeAction>("Take", BotCore::Facts{}, BotCore::Facts{carries, BotCore::CarriesSoMany(2)}, 4u);
            }
            o.Add<FakeAction>("Out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5u);
        });
        BotCore::WorldView view(map);
        BotCore::Giver sack;
        sack.mId = 3;
        sack.mSack = true;
        sack.mGives = now == Case::eCarriesLess || now == Case::eCarriesTwo ? 3 : 1;
        if (now != Case::eNoSack)
        {
            view.Add(sack);
        }
        BotCore::Hunter slog;
        slog.mId = 9;
        slog.mCell = 6;
        view.Add(slog);
        if (now == Case::eHunted)
        {
            view.SetTrue(BotCore::Hunts(9));
        }
        if (now == Case::eCarries || now == Case::eCarriesLess || now == Case::eCarriesTwo)
        {
            view.SetTrue(carries);
        }
        now == Case::eCarriesTwo ? view.SetTrue(BotCore::CarriesSoMany(2)) : void();
        view.PretendAt(BotCore::Who::Abe(), 5);
        std::vector<std::size_t> played; // the lines, by their length
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            played.push_back(ask.mLine.size());
            view.SetTrue(ask.mLine.size() == 4u ? carries : BotCore::Left(0));
            ask.mLine.size() == 4u && sack.mGives > 1 ? view.SetTrue(BotCore::CarriesSoMany(2)) : void();
        };
        owner.Enter(view, -1, 20, false, 0);
        for (int i = 0; i < 12 && owner.Step(view) == BotCore::Turn::eAsking; i++)
        {
        }
        EXPECT_EQ(played, now == Case::eEmpty || now == Case::eCarriesLess ? (std::vector<std::size_t>{4u, 5u}) : (std::vector<std::size_t>{5u})) << static_cast<s32>(now);
    }
}

// How many he wants with him is a matter of what the sack gives: with less than two of three of that he fills up (Rupture Farms on the way back: with one, two and five left he went by a
// sack that gives nine, and the next path took three to six)
TEST(BotCoreOwner, WithLessThanTwoOfThreeOfWhatTheSackGivesHeFillsUp)
{
    for (const s32 carried : {1, 2, 5, 6, 8})
    {
        Bot::NavInput in;
        in.mCamW = 1000;
        in.mCamH = 1000;
        in.mLines.push_back(Line(0, 100, 700, 100, 0));
        Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 480, 40, 500, 104);
        way.mDestPath = 20;
        in.mFeatures.push_back(way);
        Bot::NavGraph map;
        map.Build(in);
        TablePort port;
        BotCore::Facts nine = {BotCore::Thrown(BotCore::Throwing::eCarries)};
        for (u32 number = 1; number <= 9; number++)
        {
            nine.push_back(BotCore::CarriesSoMany(number));
        }
        BotCore::Owner owner(port, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Take", BotCore::Facts{}, nine, 4u);
            o.Add<FakeAction>("Out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5u);
        });
        BotCore::WorldView view(map);
        BotCore::Giver sack;
        sack.mId = 3;
        sack.mSack = true;
        sack.mGives = 9;
        view.Add(sack);
        view.PretendAt(BotCore::Who::Abe(), 5);
        view.SetTrue(nine[0]);
        for (s32 number = 1; number <= carried; number++)
        {
            view.SetTrue(BotCore::CarriesSoMany(static_cast<u32>(number)));
        }
        std::vector<std::size_t> played; // the lines, by their length
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            played.push_back(ask.mLine.size());
            for (const BotCore::Fact& fact : ask.mLine.size() == 4u ? nine : BotCore::Facts{BotCore::Left(0)})
            {
                view.SetTrue(fact);
            }
        };
        owner.Enter(view, -1, 20, false, 0);
        for (int i = 0; i < 12 && owner.Step(view) == BotCore::Turn::eAsking; i++)
        {
        }
        EXPECT_EQ(played, carried < 6 ? (std::vector<std::size_t>{4u, 5u}) : (std::vector<std::size_t>{5u})) << carried;
    }
}

// It is only a wish: what is in the way of it is not fed or drawn off for it, he leaves (Paramonia's temple, path 9 of the escape: the way out was open, he went back for what a sack gives,
// past Paramites that he meant to feed, and had no way from there any more). With nothing on him he goes round what is in the way, as ever.
// So he does for the wish where a lever turns it off (Rupture Farms on the way back, path 14: a mine, and its lever on his way)
TEST(BotCoreOwner, WithOneOnHimHeLetsTheFillUpGoAtTheFirstNever)
{
    enum class Case : u8 { eOne, eNone, eOneAndALever };
    for (const Case now : {Case::eOne, Case::eNone, Case::eOneAndALever})
    {
        const bool hasOne = now != Case::eNone;
        Bot::NavInput in;
        in.mCamW = 1000;
        in.mCamH = 1000;
        in.mLines.push_back(Line(0, 100, 700, 100, 0));
        Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 480, 40, 500, 104);
        way.mDestPath = 20;
        in.mFeatures.push_back(way);
        Bot::NavGraph map;
        map.Build(in);
        const BotCore::Fact carries = BotCore::Thrown(BotCore::Throwing::eCarries);
        const Guid paramite = Guid::NewGuid();
        TablePort port;
        BotCore::Owner owner(port, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Take", BotCore::Facts{}, BotCore::Facts{carries, BotCore::CarriesSoMany(2)}, 4u);
            BotCore::Facts changes = {BotCore::Changed(BotCore::NumberOfGuid(paramite))};
            now == Case::eOneAndALever ? changes.push_back(BotCore::SwitchIs(140, 1)) : void();
            o.Add<FakeAction>(now == Case::eOneAndALever ? "Lever" : "Feed", BotCore::Facts{}, changes, 6u);
            o.Add<FakeAction>("Out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5u);
        });
        BotCore::WorldView view(map);
        BotCore::Giver sack;
        sack.mId = 3;
        sack.mSack = true;
        sack.mGives = 3;
        view.Add(sack);
        view.PretendAt(BotCore::Who::Abe(), 5);
        hasOne ? view.SetTrue(carries) : void();
        std::vector<std::size_t> asked; // the lines, by their length
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            asked.push_back(ask.mLine.size());
            const bool fails = ask.mLine.size() == 4u;
            answer.mVerdict = fails ? Bot::Verdict::eNoWay : Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            Bot::Answer::Stop stop;
            stop.mKind = Bot::StopKind::eAbeDead;
            stop.mBy = ReliveTypes::eParamite;
            stop.mById = stop.mByTlv = paramite;
            fails ? answer.mStops.push_back(stop) : ask.mLine.size() == 5u ? view.SetTrue(BotCore::Left(0)) : void();
            answer.mTried.push_back({0, !fails});
        };
        owner.Enter(view, -1, 20, false, 0);
        for (int i = 0; i < 80 && owner.Step(view) == BotCore::Turn::eAsking; i++)
        {
        }
        EXPECT_NE(std::find(asked.begin(), asked.end(), 4u), asked.end()) << port.Said();
        EXPECT_EQ(std::find(asked.begin(), asked.end(), 6u) == asked.end(), now == Case::eOne) << port.Said();
        ASSERT_FALSE(asked.empty());
        EXPECT_TRUE(now != Case::eOne || asked.back() == 5u) << port.Said();
    }
}

// Out on the beast is barred, so he goes on foot, and clears the bar on his way: before he walks out the way on the beast is asked again. Once: barred still, he walks
TEST(BotCoreOwner, BeforeHeWalksOutWithoutTheBeastTheWayOutOnItIsAskedOnceMore)
{
    Bot::NavInput in;
    in.mCamW = 1000;
    in.mCamH = 1000;
    in.mPath = 3;
    in.mRide = true;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 480, 40, 500, 104);
    way.mDestPath = 20;
    in.mFeatures.push_back(way);
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    Bot::World world;
    world.mMount.mLive = true;
    world.mMount.mPath = 3;
    world.mMount.mX = 300;
    world.mMount.mY = 100;
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Bot::Move::eIdle;
    abe.mX = 100;
    abe.mY = 100;
    const BotCore::Fact cleared = BotCore::SwitchIs(5, 1);
    for (const bool barredStill : {false, true})
    {
        BotCore::WorldView view(world, abe, map);
        view.PretendAt(BotCore::Who::Abe(), 3);
        ASSERT_TRUE(view.IsTrue(BotCore::BeastCame()));
        const s32 ridden = static_cast<s32>(BotCore::Owner::FirstOf(view, {0, 1}));
        TablePort port;
        BotCore::Owner owner(port, [&](const BotCore::WorldView& now, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Clear", BotCore::Facts{}, BotCore::Facts{cleared}, 3u);
            o.Add<FakeAction>("Walk out", BotCore::Facts{cleared}, BotCore::Facts{BotCore::Left(1 - ridden)}, 4u);
            if (now.IsTrue(cleared) && !barredStill)
            {
                o.Add<FakeAction>("Ride out", BotCore::Facts{}, BotCore::Facts{BotCore::Left(ridden)}, 5u);
            }
        });
        std::vector<std::size_t> played; // the lines, by their length
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            const std::size_t line = ask.mLine.size();
            played.push_back(line);
            view.SetTrue(line == 3u ? cleared : BotCore::Left(line == 5u ? ridden : 1 - ridden));
        };
        owner.Enter(view, -1, 20, false, 0);
        for (int i = 0; i < 20 && owner.Step(view) == BotCore::Turn::eAsking; i++)
        {
        }
        EXPECT_EQ(played, (std::vector<std::size_t>{3u, barredStill ? 4u : 5u})) << barredStill << port.Said();
    }
}

// The path after this one is known to let only who rides cross it and to give no beast. While a beast lives here the way out on foot is none: he rides out, and where he can
// not, he is stuck in this path (a trap like the others) instead of walking out. With no beast here, or with nothing known of the next path, he walks out as ever
TEST(BotCoreOwner, HeDoesNotWalkOutIntoAPathOnlyTheBeastCrossesWhileOneLivesHere)
{
    Bot::NavInput in;
    in.mCamW = 1000;
    in.mCamH = 1000;
    in.mPath = 3;
    in.mRide = true;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, 480, 40, 500, 104);
    way.mDestPath = 20;
    in.mFeatures.push_back(way);
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    const s32 ridden = map.Nodes()[static_cast<std::size_t>(map.Exits()[0].mNode)].mRide ? 0 : 1;
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Bot::Move::eIdle;
    abe.mX = 100;
    abe.mY = 100;
    const BotCore::Fact rung = BotCore::SwitchIs(5, 1);
    struct Case final
    {
        bool mBeast; // one lives here from the start
        bool mComes; // the bell he rings on his way brings one
        bool mKnown; // the next path is known to want it
        bool mRides; // the way out on it can be had
        std::vector<std::size_t> mPlayed;
        bool mStuck;
    };
    const Case cases[] = {{true, false, true, true, {3u, 5u}, false}, {true, false, true, false, {}, true}, {true, false, false, false, {3u, 4u}, false}, {false, false, true, false, {3u, 4u}, false},
                          {false, true, true, true, {3u, 5u}, false}, {false, true, true, false, {3u}, true}};
    for (const Case& now : cases)
    {
        Bot::World world;
        world.mMount.mLive = now.mBeast;
        world.mMount.mPath = 3;
        world.mMount.mX = 300;
        world.mMount.mY = 100;
        BotCore::WorldView view(world, abe, map);
        view.PretendAt(BotCore::Who::Abe(), 3);
        ASSERT_EQ(view.TheBeast().mLives, now.mBeast);
        TablePort port;
        BotCore::Owner owner(port, [&](const BotCore::WorldView& there, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("Ring", BotCore::Facts{}, BotCore::Facts{rung}, 3u);
            o.Add<FakeAction>("Walk out", BotCore::Facts{rung}, BotCore::Facts{BotCore::Left(1 - ridden)}, 4u);
            if (now.mRides && there.IsTrue(BotCore::BeastCame()))
            {
                o.Add<FakeAction>("Ride out", BotCore::Facts{rung}, BotCore::Facts{BotCore::Left(ridden)}, 5u);
            }
        });
        std::vector<std::size_t> played; // the lines, by their length
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mVerdict = Bot::Verdict::ePass;
            answer.mStart = ask.mStarts.mFirst;
            const std::size_t line = ask.mLine.size();
            played.push_back(line);
            view.SetTrue(line == 3u ? rung : BotCore::Left(line == 5u ? ridden : 1 - ridden));
            if (line == 3u && now.mComes)
            {
                view.TheBeast().mLives = true;
                view.SetTrue(BotCore::BeastCame());
            }
        };
        owner.Enter(view, -1, 20, false, 0);
        owner.SetOnlyRiddenBeyond(now.mKnown ? std::vector<s32>{1 - ridden} : std::vector<s32>());
        BotCore::Turn turn = BotCore::Turn::eAsking;
        for (int i = 0; i < 40 && turn == BotCore::Turn::eAsking; i++)
        {
            turn = owner.Step(view);
        }
        const std::size_t at = static_cast<std::size_t>(&now - cases);
        EXPECT_EQ(played, now.mPlayed) << at << port.Said();
        EXPECT_EQ(turn == BotCore::Turn::eStuck, now.mStuck) << at << port.Said();
    }
}

// What the next path's map says of a way into it that is walked through: he comes in on the left screen, the way on is beyond a gap on the right one
TEST(BotCoreRoute, TheNextPathIsOnlyForWhoRidesWhereItsMapSaysSoAndItGivesNoBeast)
{
    const auto nextPath = [](bool gap, bool gives) {
        Bot::NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mPath = 9;
        in.mRide = true;
        in.mGivesABeast = gives;
        in.mScreens = {0, 1};
        in.mScreenNumbers = {7, 8};
        in.mLines.push_back(Line(250, 260, 1400, 260, 0));
        in.mLines.push_back(Line(gap ? 1510 : 1400, 260, 1690, 260, 0)); // (a gap that only the beast's run jump gets him over)
        Bot::NavFeature on = Feature(Bot::FeatureKind::ePathExit, 1630, 196, 1662, 260);
        on.mDestLevel = 6;
        on.mDestPath = 4;
        in.mFeatures.push_back(on);
        return in;
    };
    Bot::NavFeature out = Feature(Bot::FeatureKind::ePathExit, 0, 0, 24, 40);
    out.mDestPath = 9;
    out.mDestCamera = 7;
    Bot::NavGraph wants;
    wants.Build(nextPath(true, false));
    ASSERT_FALSE(BotCore::LeadsOn::ExitsTo(wants, 6, 4).empty());
    EXPECT_TRUE(BotCore::LeadsOn::OnlyRidden(out, wants, 6, 4));
    EXPECT_FALSE(BotCore::LeadsOn::OnlyRidden(out, wants, 6, 5)) << "no way on for who rides either: the map can not say";
    Bot::NavGraph walked;
    walked.Build(nextPath(false, false));
    EXPECT_FALSE(BotCore::LeadsOn::OnlyRidden(out, walked, 6, 4)) << "it can be crossed on foot";
    Bot::NavGraph gives;
    gives.Build(nextPath(true, true));
    EXPECT_FALSE(BotCore::LeadsOn::OnlyRidden(out, gives, 6, 4)) << "a bell or a beast of its own";
    out.mDestCamera = 8;
    EXPECT_FALSE(BotCore::LeadsOn::OnlyRidden(out, wants, 6, 4)) << "he comes in beyond the gap";
    out.mDestCamera = 5;
    EXPECT_FALSE(BotCore::LeadsOn::OnlyRidden(out, wants, 6, 4)) << "a screen the map does not have: nothing says no";
    Bot::NavFeature door = Feature(Bot::FeatureKind::eDoor, 0, 0, 24, 40);
    door.mDestPath = 9;
    door.mDestCamera = 7;
    door.mB = 3;
    EXPECT_FALSE(BotCore::LeadsOn::OnlyRidden(door, wants, 6, 4)) << "a door the map does not have: nothing says no";
}

// A throw that takes his last stone
class FakeThrow final : public FakeAction
{
public:
    FakeThrow(const std::string& text, bool last, const BotCore::Facts& needs, const BotCore::Facts& changes, std::size_t length) : FakeAction(text, needs, changes, length), mLast(last) {}
    bool SpendsTheLast() const override { return mLast; }

private:
    bool mLast;
};

// The yards' path 2: a mine lies before the lever and one behind it, and he has one stone. Before the lever there is a moment to get past without it, behind it none:
// so the stone is still his when he needs it. Where the path gives more stones the throw comes at once, as ever
TEST(BotCoreRunner, TheLastStoneIsThrownOnlyWhereNothingElseGetsThere)
{
    for (const bool last : {true, false})
    {
        Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        const Guid before = Guid::NewGuid();
        const Guid behind = Guid::NewGuid();
        const BotCore::Fact carries = BotCore::Thrown(BotCore::Throwing::eCarries);
        const BotCore::Fact there = BotCore::SwitchIs(5, 1);
        const BotCore::Fact pulled = BotCore::SwitchIs(6, 1);
        const auto blast = [&](const Guid& mine) {
            BotCore::Facts changes = {BotCore::Changed(BotCore::NumberOfGuid(mine))};
            changes.insert(changes.end(), last ? 1 : 0, BotCore::Fact{carries.mKey, 0});
            return changes;
        };
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("To the lever", BotCore::Facts{}, BotCore::Facts{there}, 2u);
            o.Add<FakeAction>("Pull", BotCore::Facts{there}, BotCore::Facts{pulled}, 3u);
            o.Add<FakeAction>("Out", BotCore::Facts{pulled}, BotCore::Facts{BotCore::Rescued(7)}, 4u);
            o.Add<FakeThrow>("Throw before", last, BotCore::Facts{carries}, blast(before), 5u);
            o.Add<FakeThrow>("Throw behind", last, BotCore::Facts{carries}, blast(behind), 6u);
        });
        BotCore::WorldView view(map);
        view.PretendAt(BotCore::Who::Abe(), 5);
        view.SetTrue(carries);
        std::vector<std::size_t> played; // the lines that passed, by their length
        std::map<Guid, u64> state = {{before, 1}, {behind, 1}};
        port.mKeyOf = [&state](const Guid& id) { return state[id]; };
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            const std::size_t line = ask.mLine.size();
            const bool atTheFirst = line == 2 && state[before] == 1 && ask.mStarts.mFirst <= 80;
            const bool atTheSecond = line == 4 && state[behind] == 1;
            answer.mStart = ask.mStarts.mFirst;
            if (!atTheFirst && !atTheSecond)
            {
                answer.mVerdict = Bot::Verdict::ePass;
                played.push_back(line);
                state[before] += line == 5 ? 1 : 0;
                state[behind] += line == 6 ? 1 : 0;
                view.SetTrue(line == 2 ? there : line == 3 ? pulled : line == 4 ? BotCore::Rescued(7) : BotCore::Fact{carries.mKey, last ? 0 : 1});
                return;
            }
            answer.mVerdict = Bot::Verdict::eNoWay;
            for (int i = 0; i < 3; i++)
            {
                Bot::Answer::Stop stop;
                stop.mStart = ask.mStarts.mFirst + i * 8;
                stop.mKind = Bot::StopKind::eAbeDead;
                stop.mBy = ReliveTypes::eMine;
                stop.mById = atTheFirst ? before : behind;
                stop.mByTlv = stop.mById;
                stop.mPrim = 1;
                stop.mFrame = stop.mStart + 40 + i * 25;
                answer.mStops.push_back(stop);
                answer.mTried.push_back({stop.mStart, false});
            }
        };
        runner.Begin(view, {BotCore::Rescued(7)});
        BotCore::Turn turn = BotCore::Turn::eAsking;
        for (int i = 0; i < 600 && turn == BotCore::Turn::eAsking; i++)
        {
            turn = runner.Step(view);
        }
        EXPECT_EQ(turn, BotCore::Turn::eDone) << last << port.Said();
        EXPECT_EQ(played, last ? (std::vector<std::size_t>{2u, 3u, 6u, 4u}) : (std::vector<std::size_t>{5u, 2u, 3u, 6u, 4u})) << last;
    }
}

// From where he was nothing got there without his last stone, so he set out to throw it. Where he throws it from another way is on offer, a dearer one that does without: it may only lead back
// (Rupture Farms' path 13: to and fro eight times, and stuck). He throws. One who has not set out for it takes the other way and keeps the stone
TEST(BotCoreRunner, WhoHasSetOutToThrowHisLastStoneThrowsIt)
{
    for (const bool setsOut : {true, false})
    {
        Bot::NavGraph map;
        TablePort port;
        BotCore::PossibleActions offers;
        const BotCore::Fact carries = BotCore::Thrown(BotCore::Throwing::eCarries);
        const BotCore::Fact there = BotCore::SwitchIs(5, 1);
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView& now, BotCore::PossibleActions& o) {
            o.Add<FakeAction>("To the ledge", BotCore::Facts{}, BotCore::Facts{there}, 2u);
            o.Add<FakeThrow>("Throw", true, BotCore::Facts{carries, there}, BotCore::Facts{BotCore::Rescued(7), BotCore::Fact{carries.mKey, 0}}, 5u);
            if (now.IsTrue(there))
            {
                o.Add<FakeAction>("The long way", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(6, 1)}, 3u);
                o.Add<FakeAction>("Out", BotCore::Facts{BotCore::SwitchIs(6, 1)}, BotCore::Facts{BotCore::Rescued(7)}, 4u);
            }
        });
        BotCore::WorldView view(map);
        view.PretendAt(BotCore::Who::Abe(), 5);
        view.SetTrue(carries);
        setsOut ? void() : view.SetTrue(there);
        std::vector<std::size_t> played; // the lines that passed, by their length
        port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
            answer = Bot::Answer();
            answer.mStart = ask.mStarts.mFirst;
            answer.mVerdict = Bot::Verdict::ePass;
            played.push_back(ask.mLine.size());
            view.SetTrue(ask.mLine.size() == 2 ? there : ask.mLine.size() == 3 ? BotCore::SwitchIs(6, 1) : BotCore::Rescued(7));
        };
        runner.Begin(view, {BotCore::Rescued(7)});
        BotCore::Turn turn = BotCore::Turn::eAsking;
        for (int i = 0; i < 100 && turn == BotCore::Turn::eAsking; i++)
        {
            turn = runner.Step(view);
        }
        EXPECT_EQ(turn, BotCore::Turn::eDone) << setsOut << port.Said();
        EXPECT_EQ(played, setsOut ? (std::vector<std::size_t>{2u, 5u}) : (std::vector<std::size_t>{3u, 4u})) << setsOut << port.Said();
    }
}

// All plans cost the same: the Mudokon that is nearest by the map's way is gone for first, wherever it stands in the list
TEST(BotCoreOwner, OfTheMudokonsTheNearestIsGoneForFirst)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Rescue 7", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 1);
        o.Add<FakeAction>("Rescue 8", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8)}, 1);
    });
    BotCore::WorldView view(map);
    for (const u32 id : {7u, 8u})
    {
        BotCore::Mudokon mud;
        mud.mId = id;
        mud.mTalkCells = {id == 7 ? 15 : 5};
        view.Add(mud);
    }
    view.PretendAt(BotCore::Who::Abe(), 3);
    owner.Enter(view, -1, -1, true, 0);
    owner.Step(view);
    EXPECT_TRUE(Logged(port, "goal Rescued(8)=1 taken"));
    EXPECT_FALSE(Logged(port, "goal Rescued(7)=1 taken"));
}

// The near one's plan is dear (it has to be led), the far one's is cheap (it stands by its portal): the near one is gone for first all the same (the way back through Rupture Farms,
// path 15, where he walked past twelve for the thirteenth and met what lies on the way to it)
TEST(BotCoreOwner, TheNearestIsGoneForFirstWhateverItsPlanCosts)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Rescue 7", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 1);
        // (two steps: twice the price)
        o.Add<FakeAction>("Fetch 8", BotCore::Facts{}, BotCore::Facts{BotCore::Following(8)}, 1);
        o.Add<FakeAction>("Rescue 8", BotCore::Facts{BotCore::Following(8)}, BotCore::Facts{BotCore::Rescued(8)}, 1);
    });
    BotCore::WorldView view(map);
    for (const u32 id : {7u, 8u})
    {
        BotCore::Mudokon mud;
        mud.mId = id;
        mud.mTalkCells = {id == 7 ? 4 : 5}; // (a cell apart: less than the second step of the plan costs)
        view.Add(mud);
    }
    view.PretendAt(BotCore::Who::Abe(), 7);
    owner.Enter(view, -1, -1, true, 0);
    owner.Step(view);
    EXPECT_TRUE(Logged(port, "goal Rescued(8)=1 taken"));
    EXPECT_FALSE(Logged(port, "goal Rescued(7)=1 taken"));
}

// The nearest one's rescue sets off a rain of rocks between the others and the way in: it is gone for last, after one that has no way to it yet as well (the temple of Paramonia's
// path 2, where the first rescue shut the way to the two others)
TEST(BotCoreOwner, WhoSetsOffTheRocksIsRescuedLast)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    in.mLines.push_back(Line(0, 400, 200, 400, 0));
    Bot::NavGraph map;
    map.Build(in);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Rescue 7", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 1);
        o.Add<FakeAction>("Rescue 8", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(8)}, 1);
    });
    BotCore::WorldView view(map);
    for (const u32 id : {7u, 8u})
    {
        BotCore::Mudokon mud;
        mud.mId = id;
        mud.mTalkCells = {id == 7 ? 5 : map.NodeAt(100, 400, false)};
        mud.mSetsOffRocks = id == 7;
        view.Add(mud);
    }
    view.PretendAt(BotCore::Who::Abe(), 3);
    owner.Enter(view, -1, -1, true, 0);
    owner.Step(view);
    EXPECT_TRUE(Logged(port, "goal Rescued(8)=1 taken"));
    EXPECT_FALSE(Logged(port, "goal Rescued(7)=1 taken"));

    // (what falls hangs on the switch the game sets when that Mudokon is through; another thing on it is no such rain)
    for (const EntityKind kind : {EntityKind::eDropper, EntityKind::eSecurityOrb})
    {
        World world;
        world.mEntities = {MakeEntity(EntityKind::eMudokon, 7, 90, 80, 110, 100), MakeEntity(kind, 9, 300, 40, 320, 60)};
        world.mEntities[0].mSwitch = world.mEntities[1].mSwitch = 99;
        const BotCore::WorldView seen(world, AbeState(), map);
        ASSERT_EQ(seen.Mudokons().size(), 1u);
        EXPECT_EQ(seen.Mudokons()[0].mSetsOffRocks, kind == EntityKind::eDropper);
    }
}

// Two ways out, each behind the same action that the game says no to. framesPass: the game goes on while he asks. How often that action was asked for the second way out
static std::ptrdiff_t AskedAgainForTheSecondWayOut(bool framesPass)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    for (const s32 x : {230, 480})
    {
        Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, x, 40, x + 20, 104);
        way.mDestPath = 20;
        in.mFeatures.push_back(way);
    }
    Bot::NavGraph map;
    map.Build(in);
    EXPECT_EQ(map.Exits().size(), 2u);
    TablePort port;
    BotCore::Owner owner(port, [](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<FakeAction>("Open", BotCore::Facts{}, BotCore::Facts{BotCore::SwitchIs(9, 1)}, 3u);
        o.Add<FakeAction>("Out 0", BotCore::Facts{BotCore::SwitchIs(9, 1)}, BotCore::Facts{BotCore::Left(0)}, 5u);
        o.Add<FakeAction>("Out 1", BotCore::Facts{BotCore::SwitchIs(9, 1)}, BotCore::Facts{BotCore::Left(1)}, 5u);
    });
    port.mRespond = [](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        Bot::Answer::Stop dead;
        dead.mKind = Bot::StopKind::eAbeDead;
        dead.mPrim = 1;
        answer.mStops.push_back(dead);
        answer.mTried.push_back({ask.mStarts.mFirst, false});
    };
    BotCore::WorldView view(map);
    view.PretendAt(BotCore::Who::Abe(), 3);
    owner.Enter(view, -1, 20, false, 0);
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 400 && turn == BotCore::Turn::eAsking; i++)
    {
        turn = owner.Step(view);
        port.mFrame += framesPass ? 1 : 0;
    }
    EXPECT_EQ(turn, BotCore::Turn::eStuck);
    const auto second = std::find_if(port.mLogs.begin(), port.mLogs.end(), [](const std::string& line) { return line.find("that way out failed") != std::string::npos; });
    EXPECT_NE(second, port.mLogs.end()) << AllOf(port);
    const auto asks = [](const std::string& line) { return line.find("ask Open") != std::string::npos; };
    EXPECT_GT(std::count_if(port.mLogs.begin(), second, asks), 0);
    return std::count_if(second, port.mLogs.end(), asks);
}

// What the game has said no to in this frame it says no to for the next goal too: nothing is asked twice in one frame
TEST(BotCoreOwner, TheSameFrameAsksNothingTwice)
{
    EXPECT_EQ(AskedAgainForTheSecondWayOut(false), 0);
}

// A frame later the world is another: it is asked again
TEST(BotCoreOwner, AFrameLaterItIsAskedAgain)
{
    EXPECT_GT(AskedAgainForTheSecondWayOut(true), 0);
}

// Neither way out has a plan where he stands: he goes back to where he stood before, and there every way out is tried again, not the last one alone. The first of
// them is open by then. With Mudokons left behind, those come first there
class BotCoreFromAnotherPlace : public ::testing::TestWithParam<bool>
{
};
INSTANTIATE_TEST_CASE_P(BotCoreOwner, BotCoreFromAnotherPlace, ::testing::Bool());

TEST_P(BotCoreFromAnotherPlace, EverythingIsTriedAgain)
{
    const bool saves = GetParam();
    Bot::NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    for (const s32 x : {230, 480})
    {
        Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, x, 40, x + 20, 104);
        way.mDestPath = 20;
        in.mFeatures.push_back(way);
    }
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    AfterTheSwitchPort port(map);
    BotCore::Owner owner(port, [](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        if (view.CellOf(BotCore::Who::Abe()) == 3)
        {
            o.Add<FakeAction>("Out 0", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5u);
            o.Add<FakeAction>("Rescue 7", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 5u);
        }
        o.Add<FakeAction>("Back", BotCore::Facts{}, BotCore::Facts{BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eNearer, 0})}, 5u);
    });
    bool passes = false;
    port.mRespond = [&passes](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        answer.mVerdict = passes ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        answer.mStart = ask.mStarts.mFirst;
        Bot::Answer::Stop dead;
        dead.mKind = Bot::StopKind::eAbeDead;
        dead.mPrim = 1;
        answer.mStops.insert(answer.mStops.end(), passes ? 0 : 1, dead);
        answer.mTried.push_back({ask.mStarts.mFirst, passes});
    };
    BotCore::WorldView first(map);
    first.PretendAt(BotCore::Who::Abe(), 3);
    BotCore::WorldView there(map);
    there.PretendAt(BotCore::Who::Abe(), 8);
    BotCore::Mudokon mud;
    mud.mId = 7;
    first.Add(mud);
    there.Add(mud);
    owner.Enter(first, -1, 20, saves, 0);
    owner.Step(first);
    for (int i = 0; i < 200 && !Logged(port, "back to cell 3"); i++)
    {
        owner.Step(there);
    }
    ASSERT_TRUE(Logged(port, "back to cell 3")) << (port.mLogs.empty() ? std::string() : port.mLogs.back());
    passes = true;
    port.mFrame++; // (he has walked there)
    const std::size_t before = port.mLogs.size();
    for (int i = 0; i < 6; i++)
    {
        owner.Step(first);
    }
    EXPECT_TRUE(std::any_of(port.mLogs.begin() + static_cast<std::ptrdiff_t>(before), port.mLogs.end(), [saves](const std::string& line) { return line.find(saves ? "ask Rescue 7" : "ask Out 0") != std::string::npos; })) << AllOf(port);
}

// It moves somebody out of his way, and he stands where he stood
class FakeRoom final : public FakeAction
{
public:
    explicit FakeRoom(BotCore::Facts changes) : FakeAction("Walk it off", {}, std::move(changes), 3u) {}
    bool OnlyMakesRoom() const override { return true; }
};

// A lever is pulled where a way on from it was seen: that a creature could be walked off from there is none (Mudanchee's sixth vault: he shut a gate again for that, and the Scrab
// that was to clear the way behind it was beyond it)
TEST(BotCoreRunner, WhatOnlyMakesRoomIsNoWayOn)
{
    Bot::NavGraph map;
    LookingPort port(map);
    BotCore::PossibleActions offers;
    const BotCore::Runner::Finder none = [](const BotCore::WorldView&, BotCore::PossibleActions&) {};
    BotCore::Runner runner(port, offers, none);
    for (const bool room : {true, false})
    {
        const BotCore::Runner::Finder find = [room](const BotCore::WorldView&, BotCore::PossibleActions& o) { room ? o.Add<FakeRoom>(BotCore::Facts{BotCore::Rescued(7)}) : o.Add<FakeAction>("On", BotCore::Facts{}, BotCore::Facts{BotCore::Rescued(7)}, 2u); };
        BotCore::WayOn on(port, {{BotCore::Rescued(7), find}}, runner, {"Pull"}, false, -1);
        EXPECT_EQ(on.Next(nullptr) == nullptr, room);
    }
}

// The first way out has no plan where he comes in. On the way to the second he comes down where there is no way back from, and it fails there: the first is tried from there
// before he is stuck (Mudanchee's fourth vault: through the door of the first half, given up for the second half's lever that he had no way to before it)
TEST(BotCoreOwner, AWayOutGivenUpWhereHeCanNotGetBackToIsTriedAgain)
{
    Bot::NavInput in;
    in.mCamW = 1000;
    in.mCamH = 1000;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(380, 260, 620, 260, 0)); // (nothing to climb up by)
    for (const s32 x : {430, 580})
    {
        Bot::NavFeature way = Feature(Bot::FeatureKind::ePathExit, x, 200, x + 20, 264);
        way.mDestPath = 20;
        in.mFeatures.push_back(way);
    }
    Bot::NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    const s32 up = map.NodeAt(300, 100, false);
    const s32 down = map.NodeAt(500, 260, false);
    ASSERT_GE(up, 0);
    ASSERT_GE(down, 0);
    TablePort port;
    BotCore::Owner owner(port, [&](const BotCore::WorldView& view, BotCore::PossibleActions& o) {
        if (view.CellOf(BotCore::Who::Abe()) == down)
        {
            o.Add<FakeAction>("Out A", BotCore::Facts{}, BotCore::Facts{BotCore::Left(1)}, 4u);
        }
        o.Add<FakeAction>("Out B", BotCore::Facts{}, BotCore::Facts{BotCore::Left(0)}, 5u);
    });
    BotCore::WorldView above(map);
    above.PretendAt(BotCore::Who::Abe(), up);
    BotCore::WorldView below(map);
    below.PretendAt(BotCore::Who::Abe(), down);
    port.mRespond = [&](const Bot::Ask& ask, Bot::Answer& answer) {
        answer = Bot::Answer();
        const bool passes = ask.mLine.size() == 4u;
        answer.mVerdict = passes ? Bot::Verdict::ePass : Bot::Verdict::eNoWay;
        answer.mStart = ask.mStarts.mFirst;
        Bot::Answer::Stop dead;
        dead.mKind = Bot::StopKind::eAbeDead;
        dead.mPrim = 1;
        answer.mStops.insert(answer.mStops.end(), passes ? 0 : 1, dead);
        answer.mTried.push_back({ask.mStarts.mFirst, passes});
        passes ? below.SetTrue(BotCore::Left(1)) : void();
    };
    owner.Enter(above, -1, 20, false, 0);
    for (int i = 0; i < 20 && !Logged(port, "that way out failed, the next one is tried"); i++)
    {
        owner.Step(above);
    }
    ASSERT_TRUE(Logged(port, "that way out failed, the next one is tried")) << port.Said();
    BotCore::Turn turn = BotCore::Turn::eAsking;
    for (int i = 0; i < 300 && turn != BotCore::Turn::eDone && turn != BotCore::Turn::eStuck; i++)
    {
        turn = owner.Step(below);
    }
    EXPECT_TRUE(Logged(port, "all of them once more from here")) << port.Said();
    EXPECT_EQ(turn, BotCore::Turn::eDone) << port.Said();
}

// A lift he calls comes with a Slig on it: who ended him where he waits is wanted to be another, a saw or who only noticed him is not
TEST(BotCoreRunner, WhoEndsHimWhereHeWaitsIsToBeDealtWith)
{
    Bot::NavGraph map;
    BotCore::WorldView view(map);
    BotCore::Sligger rider;
    rider.mId = 9008;
    rider.mGuid = Guid::NewGuid();
    rider.mAlive = true;
    BotCore::Hunter slog;
    slog.mId = 5;
    slog.mGuid = Guid::NewGuid();
    view.Add(rider);
    view.Add(slog);
    BotCore::Never::Stopper byRider;
    byRider.mTlv = rider.mGuid;
    byRider.mHurts = 6;
    BotCore::Never::Stopper noticed;
    noticed.mTlv = slog.mGuid;
    BotCore::Never::Stopper saw;
    saw.mTlv = Guid::NewGuid();
    saw.mHurts = 6;
    EXPECT_EQ(BotCore::Runner::WhoIsToBeDealtWith(view, {noticed, saw, byRider}), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(rider.mGuid))});
    noticed.mHurts = 1;
    EXPECT_EQ(BotCore::Runner::WhoIsToBeDealtWith(view, {noticed}), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slog.mGuid))});
}

// The switch the game's end waits for is wanted where a lever turns it on, by itself or by what follows on it; nowhere else, and not when the lever turns it off
TEST(BotCoreHubDoors, TheSwitchOfTheEndIsWantedWhereALeverTurnsItOn)
{
    Bot::NavGraph map;
    BotCore::WorldView none(map);
    EXPECT_TRUE(BotCore::HubDoors::WishFor(70, none, "the game ends").mText.empty());
    BotCore::Lever lever;
    lever.mId = 8013;
    lever.mSwitch = 70;
    lever.mValueAfterPull = 1;
    BotCore::WorldView there(map);
    there.Add(lever);
    EXPECT_EQ(BotCore::HubDoors::WishFor(70, there, "the game ends").mGoal, BotCore::SwitchIs(70, 1));
    EXPECT_TRUE(BotCore::HubDoors::WishFor(-1, there, "the game ends").mText.empty());
    lever.mValueAfterPull = 0;
    BotCore::WorldView off(map);
    off.Add(lever);
    EXPECT_TRUE(BotCore::HubDoors::WishFor(70, off, "the game ends").mText.empty());
}

// A mine ends him on the way, and every way to the place goes through an electric wall that is on besides: once the first tries have failed the wall's lever comes first,
// and the mine is not what the never is about. Not with the wall off, nor with nothing that turns it off
TEST(BotCoreRunner, AWallThatIsOnIsTurnedOffBeforeWhatElseLiesOnTheWay)
{
    for (const s32 which : {0, 1, 2})
    {
        Bot::NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 160, 610, 160, 0));
        Bot::NavFeature wall;
        wall.mKind = Bot::FeatureKind::eBarrier;
        wall.mX1 = 450;
        wall.mX2 = 474;
        wall.mY1 = 120;
        wall.mY2 = 160;
        wall.mSwitch = 26;
        wall.mBeam = true;
        wall.mStartClosed = true;
        wall.mGuid = Guid::NewGuid();
        in.mFeatures.push_back(wall);
        Bot::NavGraph map;
        map.Build(in);
        const Guid mine = Guid::NewGuid();
        TablePort port;
        port.mAnswer = EveryStartAlike(Bot::StopKind::eAbeDead, 0);
        for (Bot::Answer::Stop& stop : port.mAnswer.mStops)
        {
            stop.mBy = ReliveTypes::eMine;
            stop.mById = mine;
            stop.mByTlv = mine;
        }
        BotCore::PossibleActions offers;
        const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<BotCore::Go>(BotCore::Who::Abe(), place);
            o.Add<FakeAction>("Pull", BotCore::Facts{}, which == 2 ? BotCore::Facts{BotCore::BirdsAt(9)} : BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(wall.mGuid)), BotCore::SwitchIs(26, 1)}, 1u);
        });
        BotCore::Mudokon mud;
        mud.mId = 3001;
        mud.mTalkCells = {map.NodeAt(560, 160, false)};
        BotCore::WorldView view(map);
        view.Add(mud);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(300, 160, false)));
        if (which == 1)
        {
            view.SetTrue(BotCore::SwitchIs(26, 1));
        }
        view.Refresh();
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        EXPECT_EQ(port.mPuts, 0);
        for (int i = 0; i < 60 && !Logged(port, "plan: Pull > Go to place"); i++)
        {
            runner.Step(view);
        }
        EXPECT_GT(port.mPuts, 1); // (the game was asked first)
        EXPECT_EQ(Logged(port, "plan: Pull > Go to place"), which == 0) << which;
    }
}

// Two floors lead to the place, the one he stands on and the one under it (he falls off either end of his), each through an electric wall
struct TwoFloorsWithWalls final
{
    TwoFloorsWithWalls()
    {
        Bot::NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines = {Line(320, 160, 500, 160, 0), Line(250, 260, 610, 260, 0)};
        Bot::NavFeature wall;
        wall.mKind = Bot::FeatureKind::eBarrier;
        wall.mX1 = 450;
        wall.mX2 = 474;
        wall.mBeam = true;
        wall.mStartClosed = true;
        for (const s32 floor : {160, 260})
        {
            wall.mY1 = floor - 40;
            wall.mY2 = floor;
            wall.mSwitch = floor == 160 ? kUpper : kLower;
            wall.mGuid = Guid::NewGuid();
            in.mFeatures.push_back(wall);
        }
        mMap.Build(in);
        mFrom = mMap.NodeAt(415, 160, false);
        mTo = mMap.NodeAt(590, 260, false);
    }
    u32 Wall(std::size_t which) const
    {
        return BotCore::NumberOfGuid(mMap.Input().mFeatures[which].mGuid);
    }
    static const s32 kUpper = 26;
    static const s32 kLower = 27;
    Bot::NavGraph mMap;
    s32 mFrom = -1;
    s32 mTo = -1;
};

// The walls of both ways are named, the cheaper way's first; none while one of the ways is free
TEST(BotCoreView, AWallOnOneWayOfTwoIsNotNamed)
{
    const TwoFloorsWithWalls floors;
    BotCore::WorldView view(floors.mMap);
    ASSERT_TRUE(floors.mFrom >= 0 && floors.mTo >= 0);
    EXPECT_EQ(view.WallsOnEveryWay(floors.mFrom, {floors.mTo}), (std::vector<s32>{0, 1}));
    EXPECT_TRUE(view.WallsOnEveryWay(-1, {floors.mTo}).empty());
    for (const s32 off : {TwoFloorsWithWalls::kUpper, TwoFloorsWithWalls::kLower})
    {
        BotCore::WorldView free(floors.mMap);
        free.SetTrue(BotCore::SwitchIs(off, 1));
        EXPECT_TRUE(free.WallsOnEveryWay(floors.mFrom, {floors.mTo}).empty()) << off;
    }
}

// The lever of the cheaper way's wall is out of reach (it lies behind that wall): the lever of the other way's is pulled, for the never is about both walls
TEST(BotCoreRunner, TwoWallsOnTwoWaysAreBothWhatTheNeverIsAbout)
{
    const TwoFloorsWithWalls floors;
    ASSERT_TRUE(floors.mFrom >= 0 && floors.mTo >= 0);
    const Guid mine = Guid::NewGuid();
    TablePort port;
    port.mAnswer = EveryStartAlike(Bot::StopKind::eAbeDead, 0);
    for (Bot::Answer::Stop& stop : port.mAnswer.mStops)
    {
        stop.mBy = ReliveTypes::eMine;
        stop.mById = mine;
        stop.mByTlv = mine;
    }
    BotCore::PossibleActions offers;
    const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
    BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
        o.Add<BotCore::Go>(BotCore::Who::Abe(), place);
        o.Add<FakeAction>("Pull the one behind", BotCore::Facts{BotCore::BirdsAt(9)}, BotCore::Facts{BotCore::Changed(floors.Wall(0)), BotCore::SwitchIs(TwoFloorsWithWalls::kUpper, 1)}, 1u);
        o.Add<FakeAction>("Pull the one here", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(floors.Wall(1)), BotCore::SwitchIs(TwoFloorsWithWalls::kLower, 1)}, 1u);
    });
    BotCore::Mudokon mud;
    mud.mId = 3001;
    mud.mTalkCells = {floors.mTo};
    BotCore::WorldView view(floors.mMap);
    view.Add(mud);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), floors.mFrom));
    view.Refresh();
    runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
    for (int i = 0; i < 60 && !Logged(port, "plan: Pull the one here > Go to place"); i++)
    {
        runner.Step(view);
    }
    EXPECT_TRUE(Logged(port, "plan: Pull the one here > Go to place")) << port.Said();
}

// Some tries end at a Slig on the way, and those that get past it at a wall that is on, at every width; nothing gets to the wall's lever. To do away with the Slig is no use then:
// he would only come as far as the wall. It is where the wall never ended him (he was not seen to get that far) or is off
TEST(BotCoreRunner, NobodyBeforeAWallThatIsOnIsDoneAwayWith)
{
    enum class Case : u8 { eWallEndsHim, eOnlyTheSlig, eWallIsOff };
    for (const Case which : {Case::eWallEndsHim, Case::eOnlyTheSlig, Case::eWallIsOff})
    {
        Bot::NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 160, 610, 160, 0));
        Bot::NavFeature wall;
        wall.mKind = Bot::FeatureKind::eBarrier;
        wall.mX1 = 450;
        wall.mX2 = 474;
        wall.mY1 = 120;
        wall.mY2 = 160;
        wall.mSwitch = 26;
        wall.mBeam = true;
        wall.mStartClosed = true;
        wall.mGuid = Guid::NewGuid();
        in.mFeatures.push_back(wall);
        Bot::NavGraph map;
        map.Build(in);
        const Guid slig = Guid::NewGuid();
        TablePort port;
        port.mAnswer = EveryStartAlike(Bot::StopKind::eAbeDead, 0);
        for (std::size_t i = 0; i < port.mAnswer.mStops.size(); i++)
        {
            Bot::Answer::Stop& stop = port.mAnswer.mStops[i];
            const bool byTheWall = which != Case::eOnlyTheSlig && i % 2 == 1;
            stop.mFrame += byTheWall ? 40 : 0;
            stop.mBy = byTheWall ? ReliveTypes::eElectricWall : ReliveTypes::eSlig;
            stop.mById = byTheWall ? wall.mGuid : slig;
            stop.mByTlv = stop.mById;
        }
        BotCore::PossibleActions offers;
        const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<BotCore::Go>(BotCore::Who::Abe(), place);
            o.Add<FakeAction>("Pull", BotCore::Facts{BotCore::BirdsAt(9)}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(wall.mGuid)), BotCore::SwitchIs(26, 1)}, 1u);
            o.Add<FakeAction>("Shoot", BotCore::Facts{}, BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slig))}, 1u);
        });
        BotCore::Mudokon mud;
        mud.mId = 3001;
        mud.mTalkCells = {map.NodeAt(560, 160, false)};
        BotCore::WorldView view(map);
        view.Add(mud);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(300, 160, false)));
        if (which == Case::eWallIsOff)
        {
            view.SetTrue(BotCore::SwitchIs(26, 1));
        }
        view.Refresh();
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        BotCore::Turn turn = BotCore::Turn::eAsking;
        for (int i = 0; i < 400 && turn != BotCore::Turn::eStuck && !Logged(port, "plan: Shoot > Go to place"); i++)
        {
            turn = runner.Step(view);
        }
        EXPECT_EQ(Logged(port, "plan: Shoot > Go to place"), which != Case::eWallEndsHim) << static_cast<s32>(which);
        EXPECT_EQ(turn == BotCore::Turn::eStuck, which == Case::eWallEndsHim) << static_cast<s32>(which);
    }
}

// The Slig has ridden the lift up and he stands below: before it is let go the way he is to go then is looked at, and the lift that is away is what the never is about
TEST(BotCoreRunner, TheSligIsNotLetGoWhileTheLiftHeNeedsIsAway)
{
    for (const bool away : {false, true})
    {
        Bot::NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 260, 450, 260, 0));
        in.mLines.push_back(Line(524, 440, 640, 440, 0));
        Bot::NavFeature above;
        above.mKind = Bot::FeatureKind::eLiftStop;
        above.mX1 = 450;
        above.mX2 = 524;
        above.mY1 = 260;
        above.mY2 = 280;
        above.mA = away ? 1 : 0; // (where the lift starts)
        above.mGuid = Guid::NewGuid();
        Bot::NavFeature below = above;
        below.mY1 = 440;
        below.mY2 = 460;
        below.mA = away ? 0 : 1;
        below.mGuid = Guid::NewGuid();
        in.mFeatures = {above, below};
        Bot::NavGraph map;
        map.Build(in);
        Bot::World world;
        Bot::AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mX = 600;
        abe.mY = 440;
        abe.mMove = Bot::Move::eIdle;
        BotCore::WorldView view(world, abe, map);
        BotCore::Mudokon mud;
        mud.mId = 3001;
        mud.mTalkCells = {map.NodeAt(300, 260, false)};
        view.Add(mud);
        view.SetTrue(BotCore::Holds(8002));
        view.SetTrue(BotCore::Fact{BotCore::HoldsNobody().mKey, 0});
        view.Refresh();
        TablePort port;
        port.mAnswer.mVerdict = Bot::Verdict::eNoWay;
        BotCore::PossibleActions offers;
        const BotCore::Place place{BotCore::PlaceKind::eHello, 3001};
        BotCore::Runner runner(port, offers, [&](const BotCore::WorldView&, BotCore::PossibleActions& o) {
            o.Add<BotCore::Leave>(8002u, 1u, std::vector<u32>{});
            o.Add<BotCore::Go>(BotCore::Who::Abe(), place);
        });
        runner.Begin(view, {BotCore::In(BotCore::Who::Abe(), place)});
        runner.Step(view);
        EXPECT_EQ(Logged(port, "never: Go to place"), away);
        EXPECT_EQ(port.mPuts, away ? 0 : 1);
    }
}
