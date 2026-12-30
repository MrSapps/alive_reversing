#include "BotTestsShared.hpp"
#include "Bot/Actions/Use/Go.hpp"
#include "Bot/Actions/Sligs/TakeOver.hpp"
#include "Bot/Actions/Glukkons/Answer.hpp"
#include "Bot/Actions/Glukkons/CallGlukkon.hpp"
#include "Bot/Actions/Glukkons/CallHelp.hpp"
#include "Bot/Moves/GlukkonPilot.hpp"
#include "Bot/Moves/GlukkonWays.hpp"
#include "Bot/Actions/Glukkons/OrderFire.hpp"
#include "Bot/Actions/Glukkons/OrderAlong.hpp"
#include "Bot/Actions/Glukkons/OrderLift.hpp"
#include "Bot/Actions/Glukkons/OrderPull.hpp"
#include "Bot/Actions/Glukkons/StepOnMine.hpp"
#include "Bot/Actions/Glukkons/SligOverMine.hpp"
#include "Bot/Actions/Glukkons/TakeGlukkon.hpp"
#include "Bot/Planner/Plan.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"
#include "GameType.hpp"
#include <algorithm>

// Exoddus' Glukkons: taken over, driven, and the Sligs that do what one says.

class InExoddus final
{
public:
    InExoddus() : mBefore(GetGameType())
    {
        SetGameType(GameType::eAe);
    }
    ~InExoddus()
    {
        SetGameType(mBefore);
    }

private:
    GameType mBefore;
};

static const u32 kIt = 7;

// One screen, all of it shown, with a cell every 25 from 15 on
static NavInput OneScreen()
{
    NavInput in;
    in.mPath = 1;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mGrid = {15, 1000, 11, 1000, 15, 11, 0, 1024, 0, 480, 1024, 480};
    return in;
}

static NavInput OneFloor()
{
    NavInput in = OneScreen();
    in.mLines.push_back(Line(250, 260, 900, 260, 0));
    return in;
}

static void AddIt(World& world, s32 x, s32 y)
{
    Entity e = MakeEntity(EntityKind::eGlukkon, kIt, x - 12, y - 20, x + 12, y);
    e.mGuid = Guid::NewGuid();
    e.mLive = true;
    e.mLiveX = x;
    e.mLiveY = y;
    world.mEntities.push_back(e);
    GlukkonAt at;
    at.mId = kIt;
    at.mGuid = Guid::NewGuid();
    at.mX = x;
    at.mY = y;
    world.mGlukkons.push_back(at);
}

static void HeHoldsIt(World& world)
{
    world.mGlukkons[0].mDriven = true;
    world.mGlukkons[0].mTakesKeys = true;
}

static void AddSlig(World& world, u32 id, s32 x, s32 y)
{
    Entity e = MakeEntity(EntityKind::eSlig, id, x - 12, y - 20, x + 12, y);
    e.mGuid = Guid::NewGuid();
    world.mEntities.push_back(e);
    SligAt at;
    at.mId = id;
    at.mX = x;
    at.mY = y;
    world.mSligs.push_back(at);
}

static Entity Thing(EntityKind kind, u32 id, s32 x1, s32 x2, s32 floor, s32 switchId)
{
    Entity e = MakeEntity(kind, id, x1, floor - 20, x2, floor + 4);
    e.mGuid = Guid::NewGuid();
    e.mSwitch = switchId;
    return e;
}

static s32 Jumps(const BotCore::GlukkonWays::Way& way)
{
    return static_cast<s32>(std::count_if(way.mLegs.begin(), way.mLegs.end(), [](const auto& leg) { return leg.mKind == BotCore::GlukkonWays::Leg::Kind::eJump; }));
}

static std::vector<u32> Keys(const BotCore::Line& line)
{
    std::vector<u32> keys;
    for (const BotCore::Step& step : line)
    {
        if (step.mKind == BotCore::Step::Kind::ePress || step.mKind == BotCore::Step::Kind::eByItsPilot)
        {
            keys.push_back(step.mBits);
        }
    }
    return keys;
}

static bool Has(const BotCore::Facts& facts, const BotCore::Fact& fact)
{
    return std::find(facts.begin(), facts.end(), fact) != facts.end();
}

static NavInput WithAMine(World& world, u32 id)
{
    NavInput in = OneFloor();
    Entity mine = Thing(EntityKind::eMine, id, 500, 524, 260, World::HazardSwitch(id));
    NavFeature lies = Feature(FeatureKind::eHazard, 500, 240, 524, 264);
    lies.mSwitch = mine.mSwitch;
    lies.mGuid = mine.mGuid;
    in.mFeatures.push_back(lies);
    world.mEntities.push_back(mine);
    return in;
}

// It jumps over a mine as far as the game has it jump. Where there is no such jump the mine has to be gone first
TEST(BotCoreGlukkon, ItJumpsOverAMineAndWithNoJumpTheMineIsANeed)
{
    World world;
    NavGraph map;
    map.Build(WithAMine(world, 2000));
    AddIt(world, 400, 260);
    for (const bool jumps : {true, false})
    {
        SetGameType(jumps ? GameType::eAe : GameType::eAo); // (Oddysee has no Glukkon, and so no jump of one)
        const BotCore::WorldView view(world, AbeState(), map);
        ASSERT_EQ(view.Glukkons().mAll.size(), 1u);
        const BotCore::GlukkonWays::Way way = BotCore::GlukkonWays(view, kIt, view.Glukkons().mAll[0].mCell).To({map.NodeAt(700, 260, false)});
        ASSERT_GE(way.mEnd, 0);
        EXPECT_EQ(Jumps(way), jumps ? 1 : 0);
        EXPECT_EQ(Has(way.mNeeds, BotCore::Dead(2000)), !jumps);
        const BotCore::Line line = BotCore::GlukkonWays::LineOf(way);
        ASSERT_FALSE(line.empty());
        EXPECT_EQ(line.back().mKind, BotCore::Step::Kind::eMoveTo);
        EXPECT_EQ(line.back().mCell, way.mEnd);
    }
}

// A shut gate is no hole: it is not jumped over, its switch is what the way needs
TEST(BotCoreGlukkon, AShutGateIsANeedAndNoJumpGoesOverIt)
{
    const InExoddus game;
    NavInput in = OneFloor();
    NavFeature gate = Feature(FeatureKind::eBarrier, 500, 230, 524, 260);
    gate.mSwitch = 121;
    gate.mStartClosed = true;
    gate.mSolid = true;
    in.mFeatures = {gate};
    NavGraph map;
    map.Build(in);
    World world;
    AddIt(world, 400, 260);
    for (const s32 open : {0, 1})
    {
        world.mSwitches[121] = static_cast<s8>(open);
        const BotCore::WorldView view(world, AbeState(), map);
        const BotCore::GlukkonWays::Way way = BotCore::GlukkonWays(view, kIt, view.Glukkons().mAll[0].mCell).To({map.NodeAt(700, 260, false)});
        ASSERT_GE(way.mEnd, 0);
        EXPECT_EQ(Jumps(way), 0);
        EXPECT_EQ(Has(way.mNeeds, BotCore::SwitchIs(121, 1)), open == 0);
    }
}

// Two floors and a lift between them, which is down
static NavInput TwoFloorsAndALift()
{
    NavInput in = OneScreen();
    for (const s32 y : {100, 400})
    {
        in.mLines.push_back(Line(250, y, 499, y, 0));
        in.mLines.push_back(Line(576, y, 800, y, 0));
        NavFeature stop = Feature(FeatureKind::eLiftStop, 500, y, 575, y + 20);
        stop.mGuid = Guid::NewGuid();
        stop.mA = y == 400 ? 1 : 0;
        in.mFeatures.push_back(stop);
    }
    return in;
}

// Up there it gets only by a lift, and that a Slig sends for it
TEST(BotCoreGlukkon, ALiftIsForASligToSend)
{
    const InExoddus game;
    NavGraph map;
    map.Build(TwoFloorsAndALift());
    World world;
    world.mLifts = {LiftAt{500, 575, 400}};
    AddIt(world, 350, 400);
    HeHoldsIt(world);
    AddSlig(world, 5, 700, 400);
    const BotCore::WorldView view(world, AbeState(), map);
    const BotCore::Cell up = map.NodeAt(350, 100, false);
    ASSERT_GE(up, 0);
    const BotCore::GlukkonWays::Way way = BotCore::GlukkonWays(view, kIt, view.Glukkons().mAll[0].mCell).To({up});
    ASSERT_GE(way.mEnd, 0);
    const BotCore::Fact there = BotCore::GlukkonOn(kIt, view.Glukkons().FloorOf(up));
    EXPECT_EQ(way.mNeeds, BotCore::Facts{there});
    EXPECT_TRUE(BotCore::GlukkonWays::LineOf(way).empty()); // (it can not go that by itself)
    EXPECT_FALSE(view.IsTrue(there));
    BotCore::PossibleActions offers;
    BotCore::OrderLift::Find(view, offers);
    ASSERT_FALSE(offers.All().empty());
    const auto sends = std::find_if(offers.All().begin(), offers.All().end(), [&there](const auto& offer) { return Has(offer->ExpectedResult(), there); });
    ASSERT_NE(sends, offers.All().end());
    const BotCore::Lines lines = (*sends)->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(Keys(lines[0]), (std::vector<u32>{Btn::eSpeak1, Btn::eSpeak2, Btn::eSpeak4})); // (hey, come here, do it)
}

TEST(BotCoreGlukkon, ALockIsAnsweredWordForWord)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 400, 260);
    HeHoldsIt(world);
    world.mEntities.push_back(Thing(EntityKind::eVoiceLock, 9, 600, 676, 260, 40));
    for (const s32 on : {0, 1})
    {
        world.mSwitches[40] = static_cast<s8>(on);
        const BotCore::WorldView view(world, AbeState(), map);
        BotCore::PossibleActions offers;
        BotCore::Answer::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        const BotCore::Action& answer = *offers.All()[0];
        EXPECT_EQ(answer.WhoDoes(), BotCore::Who::Glukkon(kIt));
        EXPECT_TRUE(Has(answer.Preconditions(), BotCore::Holds(kIt)));
        EXPECT_TRUE(Has(answer.ExpectedResult(), BotCore::SwitchIs(40, 1 - on))); // (a second answer turns it back)
        EXPECT_FALSE(answer.MayBeItsEnd());
        const BotCore::Lines lines = answer.InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        EXPECT_EQ(Keys(lines[0]), (std::vector<u32>{Btn::eSpeak1, Btn::eSpeak4}));
        const auto said = std::find_if(lines[0].begin(), lines[0].end(), [](const BotCore::Step& step) { return step.mBits == Btn::eSpeak4; });
        EXPECT_EQ((said - 1)->mFact, BotCore::Talk(9, BotCore::Talking::eWantsCode)); // (not before it has asked)
        EXPECT_EQ(lines[0].back().mFact, BotCore::SwitchIs(40, 1 - on));
    }
    EXPECT_EQ(BotCore::GlukkonPilot::Steps({BotCore::Step::Say(BotCore::Speak::eHello)}, map, nullptr).size(), 0u); // (Abe's words are none of its)
}

// A boss is spent by his film, and never before it
TEST(BotCoreGlukkon, ABossMayNotDieBeforeHisFilm)
{
    const InExoddus game;
    World world;
    NavGraph map;
    map.Build(WithAMine(world, 2000));
    AddIt(world, 400, 260);
    HeHoldsIt(world);
    world.mEntities.push_back(Thing(EntityKind::eVoiceLock, 9, 700, 776, 260, 40));
    for (const bool boss : {false, true})
    {
        world.mGlukkons[0].mFilm = boss ? 40 : 0;
        const BotCore::WorldView view(world, AbeState(), map);
        BotCore::PossibleActions steps;
        BotCore::StepOnMine::Find(view, steps);
        EXPECT_EQ(steps.All().size(), boss ? 0u : 1u);
        BotCore::PossibleActions leaves;
        BotCore::LeaveGlukkon::Find(view, leaves);
        ASSERT_EQ(leaves.All().size(), 1u);
        EXPECT_EQ(Has(leaves.All()[0]->Preconditions(), BotCore::SwitchIs(40, 1)), boss);
        EXPECT_EQ(leaves.All()[0]->InputToPerform(view)[0][0].mBits, boss ? 0u : static_cast<u32>(Btn::eChant));
        BotCore::PossibleActions answers;
        BotCore::Answer::Find(view, answers);
        ASSERT_EQ(answers.All().size(), 1u);
        EXPECT_EQ(answers.All()[0]->MayBeItsEnd(), boss);
    }
}

TEST(BotCoreGlukkon, AMineIsSteppedOnFromTheCellBesideIt)
{
    const InExoddus game;
    World world;
    NavGraph map;
    map.Build(WithAMine(world, 2000));
    AddIt(world, 400, 260);
    HeHoldsIt(world);
    const BotCore::WorldView view(world, AbeState(), map);
    BotCore::PossibleActions offers;
    BotCore::StepOnMine::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::Dead(2000)));
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::HoldsNobody()));
    EXPECT_FALSE(Has(offers.All()[0]->Preconditions(), BotCore::Dead(2000)));
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    const BotCore::Step& on = lines[0][lines[0].size() - 2];
    EXPECT_EQ(on.mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(on.mBits, static_cast<u32>(Btn::eRight));
    EXPECT_EQ(on.mFact, BotCore::Dead(2000));
}

// A mine between the Slig and the Glukkon: called, the Slig walks on to it. Where both are on one side the Glukkon jumps over it first: it calls from beyond the mine
TEST(BotCoreGlukkon, ItCallsASligOverAMine)
{
    const InExoddus game;
    for (const s32 from : {300, 600})
    {
        World world;
        NavGraph map;
        map.Build(WithAMine(world, 2000));
        AddIt(world, from, 260);
        HeHoldsIt(world);
        AddSlig(world, 5, 325, 260);
        const BotCore::WorldView view(world, AbeState(), map);
        ASSERT_EQ(view.FloorMines().size(), 1u);
        BotCore::PossibleActions offers;
        BotCore::SligOverMine::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        const BotCore::Action& calls = *offers.All()[0];
        EXPECT_TRUE(Has(calls.ExpectedResult(), BotCore::Dead(2000)));
        EXPECT_FALSE(Has(calls.ExpectedResult(), BotCore::HoldsNobody())); // (the Glukkon stays his)
        const BotCore::Lines lines = calls.InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        for (const BotCore::Line& line : lines)
        {
            const auto speaks = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eFace; });
            ASSERT_NE(speaks, line.end());
            EXPECT_TRUE(speaks->mLeft); // (the Slig is to its left, and so is the mine)
            const auto stands = std::find_if(std::make_reverse_iterator(speaks), line.rend(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eMoveTo; });
            EXPECT_TRUE(stands == line.rend() || map.Nodes()[static_cast<std::size_t>(stands->mCell)].mX > 524);
        }
    }
}

// The Slig that is blown up on the mine is one of many: the next can be called when the game has turned the spawner's switch off again, and the errand is over then, not at the bang (General
// Dripik's four mines). One that nothing makes anew is the only one: nothing is waited for
TEST(BotCoreGlukkon, AfterTheMineItWaitsUntilTheNextSligCanBeCalled)
{
    const InExoddus game;
    for (const bool another : {true, false})
    {
        World world;
        NavGraph map;
        map.Build(WithAMine(world, 2000));
        AddIt(world, 600, 260);
        HeHoldsIt(world);
        AddSlig(world, 5, 325, 260);
        const auto slig = std::find_if(world.mEntities.begin(), world.mEntities.end(), [](const Entity& e) { return e.mKind == EntityKind::eSlig; });
        slig->mSpawner = another;
        slig->mSwitch = 33;
        world.mSwitches[33] = 1;
        const BotCore::WorldView view(world, AbeState(), map);
        BotCore::PossibleActions offers;
        BotCore::SligOverMine::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        EXPECT_EQ(lines[0].back().mFact == BotCore::SwitchIs(33, 0), another);
    }
}

// The Slig stops by the lever as it walks towards the Glukkon: so that one stands beyond it
TEST(BotCoreGlukkon, ItCallsASligFromBeyondTheLever)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 400, 260);
    HeHoldsIt(world);
    AddSlig(world, 5, 300, 260);
    world.mEntities.push_back(Thing(EntityKind::eLever, 1, 565, 635, 260, 30));
    const BotCore::WorldView view(world, AbeState(), map);
    ASSERT_EQ(view.Levers().size(), 1u);
    ASSERT_FALSE(view.Levers()[0].mStands.empty());
    BotCore::PossibleActions offers;
    BotCore::OrderPull::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::SwitchIs(30, 1)));
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    for (const BotCore::Line& line : lines)
    {
        ASSERT_EQ(line[0].mKind, BotCore::Step::Kind::eMoveTo);
        // (before the lever itself, or beyond: the Slig stops a cell short of it. From the side it is on first, then for one that is on its way to the other)
        const s32 x = map.Nodes()[static_cast<std::size_t>(line[0].mCell)].mX;
        EXPECT_TRUE(&line - lines.data() < 3 ? x >= 600 - 12 : x <= 600 + 12) << x;
        EXPECT_EQ(line[1].mLeft, x > 300); // (it hears who faces it)
        EXPECT_EQ(Keys(line), (std::vector<u32>{Btn::eSpeak1, Btn::eSpeak2, Btn::eSpeak4}));
    }
}

// The lever opens a kennel beyond it. The Glukkon stands behind the Slig until no Slog comes any more, and then it goes on at once: only when that does not do it waits for the Slig's last
// shot to be over (Phleg's office: the same pull sets a drill going that comes down on the cell where it stands)
TEST(BotCoreGlukkon, AfterTheLastSlogOfTheKennelItGoesOnAtOnce)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 400, 260);
    HeHoldsIt(world);
    AddSlig(world, 5, 450, 260);
    world.mEntities.push_back(Thing(EntityKind::eLever, 1, 565, 635, 260, 30));
    Entity kennel = Thing(EntityKind::eSlog, 9, 780, 804, 260, 30);
    kennel.mInputs[5] = 30; // (its switch, as the reader keeps it)
    kennel.mSpawner = true;
    kennel.mMore = 8;
    world.mEntities.push_back(kennel);
    const BotCore::WorldView view(world, AbeState(), map);
    ASSERT_EQ(view.Kennels().size(), 1u);
    BotCore::PossibleActions offers;
    BotCore::OrderPull::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_EQ(lines.size(), 2u);
    ASSERT_EQ(lines[1].size(), lines[0].size() + 1);
    EXPECT_FALSE(lines[0].back().mFact == BotCore::SligHears(5));
    EXPECT_EQ(lines[1].back().mFact, BotCore::SligHears(5));
}

// A mine between the Slig and the lever: it would walk on to it on its way, so that mine goes first. One beyond the lever is no matter (General Dripik's gate behind a row of four)
TEST(BotCoreGlukkon, TheMinesBeforeALeverAreClearedBeforeASligIsSentToIt)
{
    const InExoddus game;
    for (const s32 lever : {700, 400})
    {
        World world;
        NavGraph map;
        map.Build(WithAMine(world, 2000));
        AddIt(world, 800, 260);
        HeHoldsIt(world);
        AddSlig(world, 5, 325, 260);
        world.mEntities.push_back(Thing(EntityKind::eLever, 1, lever - 35, lever + 35, 260, 30));
        const BotCore::WorldView view(world, AbeState(), map);
        ASSERT_EQ(view.FloorMines().size(), 1u);
        const s32 mine = map.Nodes()[static_cast<std::size_t>(view.FloorMines()[0].mCell)].mX;
        ASSERT_TRUE(400 < mine && mine < 700) << mine;
        BotCore::PossibleActions offers;
        BotCore::OrderPull::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        EXPECT_EQ(Has(offers.All()[0]->Preconditions(), BotCore::Dead(2000)), lever == 700);
    }
}

// Of the two cells a lever is pulled from the first is one the Slig does not get to: it has it pull the lever from the other
TEST(BotCoreGlukkon, ALeverIsWithinTheSligsReachWhenOneSideOfItIs)
{
    const InExoddus game;
    NavInput in = OneFloor();
    for (const s32 side : {1, 2})
    {
        in.mLines.push_back(Line(588, 200, 588, 260, side)); // (a wall between the lever and the cell on its left)
    }
    NavGraph map;
    map.Build(in);
    World world;
    AddIt(world, 800, 260);
    HeHoldsIt(world);
    AddSlig(world, 5, 700, 260);
    world.mEntities.push_back(Thing(EntityKind::eLever, 1, 565, 635, 260, 30));
    const BotCore::WorldView view(world, AbeState(), map);
    ASSERT_EQ(view.Levers().size(), 1u);
    const std::vector<BotCore::Lever::Stand>& stands = view.Levers()[0].mStands;
    ASSERT_EQ(stands.size(), 2u);
    ASSERT_NE(view.Glukkons().FloorOf(stands[0].mCell), view.Glukkons().FloorOf(stands[1].mCell));
    ASSERT_NE(view.Glukkons().FloorOf(stands[0].mCell), view.Glukkons().FloorOf(map.NodeAt(700, 260, false)));
    BotCore::PossibleActions offers;
    BotCore::OrderPull::Find(view, offers);
    EXPECT_EQ(offers.All().size(), 1u);
}

// A floor with the lever on it below the end of another, where the Glukkon and the Slig are: it takes the Slig along over the end first (Bonewerkz' ender, path 9). The Slig is
// on the lower floor for the pull, and the Glukkon too
TEST(BotCoreGlukkon, ItTakesASligAlongOverTheEndToTheLeverBelow)
{
    const InExoddus game;
    NavInput in = OneScreen();
    in.mLines.push_back(Line(250, 160, 500, 160, 0));
    in.mLines.push_back(Line(250, 260, 900, 260, 0));
    NavGraph map;
    map.Build(in);
    World world;
    AddIt(world, 400, 160);
    HeHoldsIt(world);
    AddSlig(world, 5, 300, 160);
    world.mEntities.push_back(Thing(EntityKind::eLever, 1, 665, 735, 260, 30));
    const BotCore::WorldView view(world, AbeState(), map);
    BotCore::PossibleActions offers;
    BotCore::OrderAlong::Find(view, offers);
    ASSERT_FALSE(offers.All().empty());
    const BotCore::Facts brought = offers.All()[0]->ExpectedResult();
    ASSERT_EQ(brought.size(), 2u);
    EXPECT_TRUE(Has(brought, BotCore::GlukkonOn(kIt, view.Glukkons().FloorOf(map.NodeAt(700, 260, false)))));
    EXPECT_FALSE(view.AreTrue(brought));
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(Keys(lines[0]), (std::vector<u32>{Btn::eSpeak1, Btn::eSpeak2}));
    BotCore::PossibleActions pulls;
    BotCore::OrderPull::Find(view, pulls);
    ASSERT_EQ(pulls.All().size(), 1u);
    for (const BotCore::Fact& fact : brought)
    {
        EXPECT_TRUE(Has(pulls.All()[0]->Preconditions(), fact));
    }
}

// Under a drill that hangs over its head it stands: it is still until its switch is turned, and the game says when it is not. Under a ceiling it does not
TEST(BotCoreGlukkon, UnderADrillItStandsAndUnderACeilingItDoesNot)
{
    const InExoddus game;
    for (const bool drill : {true, false})
    {
        NavInput in = OneFloor();
        if (drill)
        {
            NavFeature sweep;
            sweep.mKind = FeatureKind::eSweep;
            sweep.mX1 = 500;
            sweep.mX2 = 650;
            sweep.mY1 = 200;
            sweep.mY2 = 220;
            in.mFeatures.push_back(sweep);
        }
        else
        {
            in.mLines.push_back(Line(650, 220, 500, 220, 3));
        }
        NavGraph map;
        map.Build(in);
        World world;
        AddIt(world, 400, 260);
        HeHoldsIt(world);
        const BotCore::WorldView view(world, AbeState(), map);
        const BotCore::Cell under = map.NodeAt(575, 260, false);
        ASSERT_TRUE(map.Nodes()[static_cast<std::size_t>(under)].mLow);
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(under)].StandsUp(), drill);
        const BotCore::GlukkonWays ways(view, kIt, map.NodeAt(400, 260, false));
        EXPECT_EQ(ways.To({map.NodeAt(800, 260, false)}).mEnd >= 0, drill);
    }
}

// A Slig its spawner lets out in the air comes down on the first floor below
TEST(BotCoreGlukkon, ASligLetOutInTheAirIsHadOnTheFloorBelow)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 400, 260);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 5, 588, 60, 612, 84));
    world.mEntities.back().mGuid = Guid::NewGuid();
    const BotCore::WorldView view(world, AbeState(), map);
    ASSERT_EQ(view.Sligs().size(), 1u);
    EXPECT_EQ(view.Sligs()[0].mFloorCell, map.NodeAt(600, 260, false));
}

// One that waits for its switch is called, taken over and made to answer: the plan finds that by the needs alone. Once it is there it needs no call
TEST(BotCoreGlukkon, ItIsCalledTakenOverAndAnswers)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 500, 260);
    world.mGlukkons[0].mCalledBy = 30;
    world.mEntities.push_back(Thing(EntityKind::eVoiceLock, 9, 700, 776, 260, 40));
    world.mEntities.push_back(Thing(EntityKind::eLever, 1, 265, 335, 260, 30));
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = map.Nodes()[8].mX;
    abe.mY = 260;
    for (const bool there : {false, true})
    {
        world.mGlukkons[0].mState = there ? GlukkonAt::State::eThere : GlukkonAt::State::eWaits;
        world.mSwitches[30] = there ? 1 : 0;
        const BotCore::WorldView view(world, abe, map);
        BotCore::PossibleActions offers;
        BotCore::Go::Find(view, offers);
        BotCore::CallGlukkon::Find(view, offers);
        BotCore::TakeGlukkon::Find(view, offers);
        BotCore::Answer::Find(view, offers);
        const Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::SwitchIs(40, 1)}, offers, {});
        ASSERT_TRUE(plan.mFound) << plan.mMiss;
        std::vector<std::string> steps;
        for (const s32 step : plan.mSteps)
        {
            steps.push_back(offers.All()[static_cast<std::size_t>(step)]->Text());
        }
        ASSERT_GE(steps.size(), 2u);
        EXPECT_EQ(steps[steps.size() - 1], "Glukkon#7 answers lock#9");
        EXPECT_EQ(steps[steps.size() - 2], "Take over Glukkon#7");
        EXPECT_EQ(std::find(steps.begin(), steps.end(), "Call Glukkon#7 by #1") == steps.end(), there);
    }
}

// The game takes a Glukkon before any Slig on the screen: a chant meant for the Slig has failed when it has
TEST(BotCoreGlukkon, AChantForASligMayTakeIt)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 400, 260);
    AddSlig(world, 5, 500, 260);
    const BotCore::WorldView view(world, AbeState(), map);
    BotCore::PossibleActions offers;
    BotCore::TakeOver::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_TRUE(Has(offers.All()[0]->Keeps(view), BotCore::Fact{BotCore::Holds(kIt).mKey, 0}));
}

// Its call for help is what lets a Slig out that waits for that switch
TEST(BotCoreGlukkon, ItCallsTheSligOfItsSwitch)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 400, 260);
    HeHoldsIt(world);
    world.mGlukkons[0].mHelp = 43;
    world.mEntities.push_back(Thing(EntityKind::eSlig, 5, 700, 724, 260, 43));
    const BotCore::WorldView view(world, AbeState(), map);
    BotCore::PossibleActions offers;
    BotCore::CallHelp::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::SwitchIs(43, 1)));
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(Keys(lines[0]), (std::vector<u32>{Btn::eSpeak7}));
}

// The one it has sent on to a mine lies there dead, and the game has turned the spawner's switch off: the next one can be called at once and sent on to the next mine, by one plan (General
// Dripik's row of four). One that is not let out anew is gone for good
TEST(BotCoreGlukkon, ASligLetOutAnewIsCalledAgainWhileTheLastOneLiesThere)
{
    const InExoddus game;
    for (const bool another : {true, false})
    {
        World world;
        NavGraph map;
        map.Build(WithAMine(world, 2000));
        AddIt(world, 600, 260);
        HeHoldsIt(world);
        world.mGlukkons[0].mHelp = 43;
        Entity slig = Thing(EntityKind::eSlig, 5, 313, 337, 260, 43);
        slig.mSpawner = another;
        slig.mGone = true;
        world.mEntities.push_back(slig);
        const BotCore::WorldView view(world, AbeState(), map);
        BotCore::PossibleActions calls;
        BotCore::CallHelp::Find(view, calls);
        ASSERT_EQ(calls.All().size(), another ? 1u : 0u);
        BotCore::PossibleActions sends;
        BotCore::SligOverMine::Find(view, sends);
        ASSERT_EQ(sends.All().size(), another ? 1u : 0u);
        if (another)
        {
            const BotCore::Fact lives{BotCore::Dead(5).mKey, 0};
            EXPECT_FALSE(view.IsTrue(lives));
            EXPECT_TRUE(Has(sends.All()[0]->Preconditions(), lives));
            EXPECT_TRUE(Has(calls.All()[0]->ExpectedResult(), lives));
        }
    }
}

TEST(BotCoreGlukkon, WhatTheGameSaysOfItAndOfTheSligThatHearsIt)
{
    const InExoddus game;
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AddIt(world, 400, 260);
    AddSlig(world, 5, 500, 260);
    world.mEntities.push_back(Thing(EntityKind::eLever, 1, 520, 544, 260, 30));
    AbeState abe;
    abe.mChanting = true;
    const auto live = [&](const BotCore::Fact& fact) { return BotCore::WorldView::Live(world, abe, map, fact); };
    EXPECT_TRUE(live(BotCore::HoldsNobody()));
    EXPECT_FALSE(live(BotCore::ChantOver()));
    EXPECT_TRUE(live(BotCore::ItIsThere(kIt)));
    // (the pad is its, and it shakes yet)
    world.mGlukkons[0].mDriven = true;
    EXPECT_FALSE(live(BotCore::HoldsNobody()));
    EXPECT_TRUE(live(BotCore::ChantOver()));
    EXPECT_FALSE(live(BotCore::Holds(kIt)));
    EXPECT_FALSE(live(BotCore::Fact{BotCore::Holds(kIt).mKey, 0}));
    world.mGlukkons[0].mTakesKeys = true;
    EXPECT_TRUE(live(BotCore::Holds(kIt)));
    EXPECT_TRUE(live(BotCore::At(BotCore::Who::Glukkon(kIt), map.NodeAt(400, 260, false))));
    // (dead, the pad is not Abe's yet)
    world.mGlukkons[0].mTakesKeys = false;
    world.mGlukkons[0].mState = GlukkonAt::State::eDies;
    EXPECT_TRUE(live(BotCore::Fact{BotCore::Holds(kIt).mKey, 0}));
    EXPECT_TRUE(live(BotCore::ItIsThere(kIt, false)));
    EXPECT_FALSE(live(BotCore::HoldsNobody()));
    // The Slig
    EXPECT_FALSE(live(BotCore::SligHears(5)));
    world.mSligs[0].mAwaitsAWord = true;
    EXPECT_TRUE(live(BotCore::SligHears(5)));
    EXPECT_FALSE(live(BotCore::SligComesBy(5, 1)));
    world.mSligs[0].mLeverOnDoIt = world.mEntities.back().mGuid;
    EXPECT_TRUE(live(BotCore::SligComesBy(5, 1)));
    EXPECT_FALSE(live(BotCore::SligOnItsLift(5)));
    EXPECT_FALSE(live(BotCore::WaitsForAWord(5))); // (that is a Mudokon's)
    // (it fires by the Glukkon's word: whether another word is of any use hangs on what still comes along its floor)
    EXPECT_FALSE(live(BotCore::FiresAtTheLast(5)));
    world.mSligs[0].mAwaitsAWord = false;
    world.mSligs[0].mFiresOnAWord = true;
    SlogAt slog;
    slog.mX = world.mSligs[0].mX + 100;
    slog.mY = world.mSligs[0].mY;
    world.mSlogs = {slog};
    EXPECT_TRUE(live(BotCore::FiresAtTheLast(5)));
    EXPECT_FALSE(live(BotCore::SligHears(5)));
    world.mSlogs.push_back(slog);
    EXPECT_FALSE(live(BotCore::FiresAtTheLast(5)));
    world.mSlogs[1].mY += 200; // (another floor's)
    EXPECT_TRUE(live(BotCore::FiresAtTheLast(5)));
    world.mSlogSpawners.push_back({});
    world.mSlogSpawners.back()[2] = 33;
    world.mSlogSpawnersSpent.push_back(false);
    world.mSwitches[33] = 1;
    EXPECT_FALSE(live(BotCore::FiresAtTheLast(5)));
    world.mSlogSpawnersSpent[0] = true;
    EXPECT_TRUE(live(BotCore::FiresAtTheLast(5)));
}

static AbeState Body(s32 x, Move move, bool left = false)
{
    AbeState body;
    body.mValid = true;
    body.mX = x;
    body.mMove = move;
    body.mFacingLeft = left;
    return body;
}

// The same line for each body: he walks it himself, a Slig and a Glukkon have a pilot each, and nobody else is steered as if he were one of them
TEST(BotCoreGlukkonPilot, EachBodyIsSteeredByItsOwnPilotAndNoOther)
{
    using Kind = BotCore::Who::Kind;
    NavInput in;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    NavGraph map;
    map.Build(in);
    const auto live = [](const BotCore::Fact&) { return std::function<bool()>([]() { return true; }); };
    const BotCore::Line line = {BotCore::Step::MoveTo(5)};
    const auto steps = [&](Kind kind) { return BotCore::ToAskLine({kind, 7}, line, map, live); };
    ASSERT_EQ(steps(Kind::eAbe).size(), 1u);
    EXPECT_FALSE(steps(Kind::eAbe)[0].mDrive);
    for (const Kind kind : {Kind::eSlig, Kind::eGlukkon})
    {
        ASSERT_EQ(steps(kind).size(), 1u);
        EXPECT_TRUE(steps(kind)[0].mDrive);
    }
    for (const Kind kind : {Kind::eFlier, Kind::eFart, Kind::eNaked})
    {
        EXPECT_TRUE(steps(kind).empty());
    }
}

TEST(BotCoreGlukkonPilot, ItWalksUntilHalfACellIsLeft)
{
    const auto walk = BotCore::GlukkonPilot::WalkTo(500);
    u32 bits = 0;
    walk->Start(Body(400, Move::eIdle));
    EXPECT_EQ(walk->Step(Body(400, Move::eIdle), bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eRight));
    walk->Step(Body(475, Move::eWalk), bits);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eRight));
    EXPECT_EQ(walk->Step(Body(498, Move::eWalk), bits), PilotStatus::eRunning); // (it plays its stride out)
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(walk->Step(Body(501, Move::eIdle), bits), PilotStatus::eDone);
    // (500 lies between two places of the grid: the nearer is 13 off, and walking on it would only come to stand as far beyond)
    EXPECT_EQ(walk->Step(Body(487, Move::eIdle), bits), PilotStatus::eDone);
    EXPECT_EQ(walk->Step(Body(486, Move::eIdle), bits), PilotStatus::eRunning);
    walk->Start(Body(400, Move::eIdle));
    EXPECT_EQ(walk->Step(Body(420, Move::eAir), bits), PilotStatus::eFailed);
}

TEST(BotCoreGlukkonPilot, AJumpIsTurnedForPressedOnceAndPlayedOut)
{
    const auto jump = BotCore::GlukkonPilot::Jump(true);
    u32 bits = 0;
    jump->Start(Body(400, Move::eIdle));
    jump->Step(Body(400, Move::eIdle), bits);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eLeft));
    jump->Step(Body(400, Move::eWalk), bits); // (it turns)
    EXPECT_EQ(bits, 0u);
    jump->Step(Body(400, Move::eIdle, true), bits);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eHop));
    EXPECT_EQ(jump->Step(Body(390, Move::eWalk, true), bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(jump->Step(Body(306, Move::eIdle, true), bits), PilotStatus::eDone);
}

// Only a key that goes down is a word: one held from before is let go between two tries
TEST(BotCoreGlukkonPilot, AWordIsPressedAnewUntilItIsSaid)
{
    const auto word = BotCore::GlukkonPilot::Press(Btn::eSpeak1);
    u32 bits = 0;
    word->Start(Body(400, Move::eIdle));
    word->Step(Body(400, Move::eIdle), bits);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eSpeak1));
    word->Step(Body(400, Move::eIdle), bits);
    EXPECT_EQ(bits, 0u);
    word->Step(Body(400, Move::eIdle), bits);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eSpeak1));
    EXPECT_EQ(word->Step(Body(400, Move::eBusy), bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(word->Step(Body(400, Move::eIdle), bits), PilotStatus::eDone);
}
