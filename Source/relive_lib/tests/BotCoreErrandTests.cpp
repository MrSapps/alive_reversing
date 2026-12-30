#include "BotTestsShared.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Actions/Use/Go.hpp"
#include "Bot/Actions/Use/PullLever.hpp"
#include "Bot/Actions/Items/Throw.hpp"
#include "Bot/Actions/Slogs/DrawOnPlate.hpp"
#include "Bot/Planner/Crew.hpp"
#include "Bot/Actions/Slogs/FedDash.hpp"
#include "Bot/Actions/Mudokons/Heal.hpp"
#include "Bot/Actions/Mudokons/SetToWork.hpp"
#include "Bot/Actions/Use/StepOn.hpp"
#include "Bot/Actions/Mudokons/TurnWith.hpp"
#include "Bot/Planner/Plan.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/AbeState.hpp"
#include "Bot/World/World.hpp"
#include "Bot/World/Ae/AeSide.hpp"
#include "Bot/World/GameSide.hpp"
#include "../../AliveLibAE/SecurityDoor.hpp"
#include "GameType.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include <algorithm>

// What Exoddus asks of him besides walking: bones for its Slogs, crews at wheels, moods, plates, a clock. What is offered, in which order it is planned, and what
// the lines hold; what comes of a line only the game says.

class ErrandGame final
{
public:
    explicit ErrandGame(GameType game) : mBefore(GetGameType()) { SetGameType(game); }
    ~ErrandGame() { SetGameType(mBefore); }

private:
    GameType mBefore;
};

// A ledge of 250..400 at 160 over a floor of 250..610 at 260, on one screen
static NavInput LedgeOverAFloor()
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    return in;
}

static AbeState AbeStandsAt(s32 x, s32 y)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = x;
    abe.mY = y;
    return abe;
}

static bool Has(const BotCore::Facts& facts, const BotCore::Fact& fact)
{
    return std::find(facts.begin(), facts.end(), fact) != facts.end();
}

// The way the search takes to a fact, by the texts of its actions
static std::string WayTo(const BotCore::WorldView& view, const BotCore::Fact& goal, const BotCore::PossibleActions& offers)
{
    std::string text;
    for (const s32 step : BotCore::Plan().Make(view, {goal}, offers, {}).mSteps)
    {
        text += offers.All()[static_cast<std::size_t>(step)]->Text() + ";";
    }
    return text;
}

// The same with a hoist from the floor up to the ledge's end
static NavInput LedgeWithAHoist()
{
    NavInput in = LedgeOverAFloor();
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    return in;
}

// ---- Bones ----

TEST(BotCoreErrands, ABoneBagIsASackOfExoddusOnly)
{
    relive::Path_BoneBag bag;
    bag.mBoneAmount = 9;
    bag.mScale = relive::reliveScale::eHalf;
    Entity thing;
    {
        const ErrandGame game(GameType::eAo);
        EXPECT_FALSE(GameSide::Now().ThingOf(bag, thing));
    }
    const ErrandGame game(GameType::eAe);
    ASSERT_TRUE(GameSide::Now().ThingOf(bag, thing));
    EXPECT_EQ(thing.mKind, EntityKind::eRockSack);
    EXPECT_EQ(thing.mInputs[0], 9);
    EXPECT_TRUE(thing.mHalf);
}

// A Slog that is awake is fed where the sacks give bones, and nowhere else; one that sleeps goes for none. That any of them eats is the end of the throw
TEST(BotCoreErrands, ASlogIsFedWhereTheSacksGiveBones)
{
    NavGraph map;
    map.Build(LedgeOverAFloor());
    relive::Path_BoneBag bagTlv;
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 8000, 500, 240, 524, 260);
    slog.mGuid = Guid::NewGuid();
    world.mEntities = {slog, MakeEntity(EntityKind::eRockSack, 2004, 300, 110, 350, 160)};
    world.mTlvs = {&bagTlv, &bagTlv};
    world.mRealRocks = true;
    const AbeState abe = AbeStandsAt(325, 160);
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).Targets().empty()); // (a rock is nothing to it)
    world.mGivesBones = true;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Targets().size(), 1u);
    EXPECT_TRUE(view.Targets()[0].mEats);
    EXPECT_TRUE(view.Targets()[0].mAnyEats);
    EXPECT_FALSE(view.Hunters()[0].mEatsMeat); // (it is no Paramite: it is shot, drawn off and fried as ever)
    const BotCore::Throw feed(view.Targets()[0], false);
    EXPECT_EQ(feed.Text(), "Feed Slog#8000");
    for (const BotCore::Line& line : feed.InputToPerform(view))
    {
        EXPECT_TRUE(std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mFact == BotCore::Eats(BotCore::kAnyHunter); }));
    }
    world.mEntities[0].mAsleep = true;
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).Targets().empty());
}

TEST(BotCoreErrands, WhicheverSlogEatsIsSeenAtItsMeal)
{
    NavGraph map;
    World world;
    world.mEntities = {MakeEntity(EntityKind::eSlog, 8000, 0, 0, 10, 10), MakeEntity(EntityKind::eSlog, 8001, 0, 0, 10, 10)};
    const AbeState abe;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Eats(BotCore::kAnyHunter)));
    world.mEntities[1].mLive = true;
    world.mEntities[1].mEats = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Eats(BotCore::kAnyHunter)));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Eats(8001)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Eats(8000)));
}

// A door that takes away what he carries: a Go whose way leads through it leaves him with nothing to throw, one that does not leaves him what he has
TEST(BotCoreErrands, ADoorThatTakesWhatHeCarriesIsReckonedWith)
{
    NavInput in = LedgeOverAFloor();
    NavFeature up = Feature(FeatureKind::eDoor, 340, 100, 360, 160);
    up.mA = 1, up.mB = 2, up.mDestCamera = 1, up.mCamera = 1, up.mTakesThrowables = true;
    NavFeature down = Feature(FeatureKind::eDoor, 540, 200, 560, 260);
    down.mA = 2, down.mB = 1, down.mDestCamera = 1, down.mCamera = 1;
    in.mFeatures = {up, down};
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    for (const s32 x : {600, 300})
    {
        BotCore::Lever lever;
        lever.mId = static_cast<u32>(x);
        lever.mStands.push_back({map.NodeAt(x, x == 600 ? 260 : 160, false), false});
        view.Add(lever);
    }
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(400, 160, false)));
    view.Refresh();
    const auto loses = [&view](u32 lever) { return Has(BotCore::Go(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, lever}).Leaves(view), BotCore::CarriesSoMany(1)); };
    EXPECT_FALSE(loses(300));
    // (walked off the ledge's end he is down there too: whichever way the map takes, the fact goes with it)
    const std::vector<s32> way = view.WayEdges(map.NodeAt(400, 160, false), map.NodeAt(600, 260, false));
    const bool byTheDoor = std::any_of(way.begin(), way.end(), [&map](s32 at) { return map.Edges()[static_cast<std::size_t>(at)].mKind == EdgeKind::eDoor; });
    EXPECT_EQ(loses(600), byTheDoor);
}

// He on the ledge with bones, a Slog and a lever on the floor under it
static void SlogAtALever(const NavGraph& map, BotCore::WorldView& view, u32 bones)
{
    BotCore::Hunter slog;
    slog.mId = 8000;
    slog.mCell = map.NodeAt(550, 260, false);
    slog.mEatsBones = true;
    view.Add(slog);
    BotCore::Target target;
    target.mId = 8000;
    target.mStopKey = 77;
    target.mX = 550;
    target.mY = 260;
    target.mEats = true;
    target.mAnyEats = true;
    view.Add(target);
    BotCore::Lever lever;
    lever.mId = 15004;
    lever.mSwitch = 181;
    lever.mValueAfterPull = 1;
    lever.mStands.push_back({map.NodeAt(500, 260, false), false});
    view.Add(lever);
    for (u32 number = 1; number <= bones; number++)
    {
        view.SetTrue(BotCore::CarriesSoMany(number));
    }
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(350, 160, false)));
    view.NoteDrops();
    view.Refresh();
}

// The lever among the Slogs: bones first, then down, the pull, and up again to where he threw from, all in one line
TEST(BotCoreErrands, ALeverAmongSlogsIsPulledWhileOneOfThemEats)
{
    NavGraph map;
    map.Build(LedgeWithAHoist());
    BotCore::WorldView view(map);
    SlogAtALever(map, view, 2);
    BotCore::PossibleActions offers;
    BotCore::FedDash::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& dash = *offers.All()[0];
    EXPECT_EQ(dash.Text(), "Feed Slog#8000 and pull lever#15004 and back");
    EXPECT_TRUE(Has(dash.ExpectedResult(), BotCore::SwitchIs(181, 1)));
    EXPECT_TRUE(Has(dash.Preconditions(), BotCore::CarriesSoMany(1)));
    const BotCore::Lines lines = dash.InputToPerform(view);
    // (one bone or two with each of three aims, and after one another one at the lever or not)
    ASSERT_EQ(lines.size(), 9u);
    for (const BotCore::Line& line : lines)
    {
        const auto eats = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mFact == BotCore::Eats(BotCore::kAnyHunter); });
        const auto pulled = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mFact == BotCore::SwitchIs(181, 1); });
        ASSERT_NE(eats, line.end());
        ASSERT_NE(pulled, line.end());
        EXPECT_LT(eats - line.begin(), pulled - line.begin());
        EXPECT_GT(line.end() - pulled, 1); // (and there is a way back after it)
    }
    EXPECT_EQ(dash.EndCell(view, 0), view.CellOf(BotCore::Who::Abe()));
}

// A trap door hangs on the lever: on through it comes before back to where he was, for it may shut by itself, and there are no more bones then. He runs over the floor before it and
// through it in one, with no stop at its edge. And a way out on the Slogs' own floor is run to while one of them eats: he is gone before they are done (FeeCo's path 9)
TEST(BotCoreErrands, WhileOneOfThemEatsHeRunsThroughTheTrapDoorOrOut)
{
    NavInput in = LedgeWithAHoist();
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 250, 160, 300, 180);
    trap.mSwitch = 181;
    in.mFeatures.push_back(trap);
    NavFeature out = Feature(FeatureKind::eDoor, 580, 236, 604, 260);
    out.mDestLevel = 2;
    out.mDestPath = 5;
    in.mFeatures.push_back(out);
    NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 1u);
    BotCore::WorldView view(map);
    SlogAtALever(map, view, 2);
    BotCore::PossibleActions offers;
    BotCore::FedDash::Find(view, offers);
    std::vector<std::string> texts;
    s32 through = 0;
    s32 back = 0;
    for (const auto& offer : offers.All())
    {
        texts.push_back(offer->Text());
        through = offer->Text() == "Feed Slog#8000 and pull lever#15004 and run in" ? offer->Cost(map) : through;
        back = offer->Text() == "Feed Slog#8000 and pull lever#15004 and back" ? offer->Cost(map) : back;
    }
    EXPECT_NE(std::find(texts.begin(), texts.end(), "Feed Slog#8000 and run to place 3#0"), texts.end());
    EXPECT_GT(through, 0);
    EXPECT_LT(through, back);
}

// The Slogs are shut in on his own floor behind a gate that the plate on his way opens (Bonewerkz): he is on their floor and not among them, so the bone is thrown over to them from
// there and he runs on to the way out beyond them. With the gate open he is among them, and that is no dash
TEST(BotCoreErrands, ShutInBehindAGateOnHisFloorTheyAreFedFromIt)
{
    NavInput in = LedgeOverAFloor();
    NavFeature gate = Feature(FeatureKind::eBarrier, 450, 200, 474, 260);
    gate.mSwitch = 110;
    gate.mStartClosed = true;
    gate.mSolid = true;
    in.mFeatures.push_back(gate);
    NavFeature plate = Feature(FeatureKind::ePlate, 400, 250, 424, 260); // (it turns the gate's switch the other way: the way over it is open while the gate is shut)
    plate.mSwitch = 110;
    plate.mA = 2;
    in.mFeatures.push_back(plate);
    NavFeature out = Feature(FeatureKind::eDoor, 580, 236, 604, 260);
    out.mDestLevel = 2;
    out.mDestPath = 5;
    in.mFeatures.push_back(out);
    NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 1u);
    for (const s32 open : {0, 1})
    {
        BotCore::WorldView view(map);
        SlogAtALever(map, view, 1);
        view.SetTrue(BotCore::SwitchIs(110, open));
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(300, 260, false)));
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(300, 260, false));
        ASSERT_EQ(view.FloorOf(view.CellOf(BotCore::Who::Abe())), view.FloorOf(map.NodeAt(550, 260, false)));
        BotCore::PossibleActions offers;
        BotCore::FedDash::Find(view, offers);
        const bool offered = std::any_of(offers.All().begin(), offers.All().end(), [](const std::unique_ptr<BotCore::Action>& offer) { return offer->Text() == "Feed Slog#8000 and run to place 3#0"; });
        EXPECT_EQ(offered, open == 0);
        // And he goes to throw to the cell nearest the gate that is before the plate: from farther off the bone does not come down by them
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(275, 260, false));
        const BotCore::Cell first = BotCore::Go(BotCore::Who::Abe(), {BotCore::PlaceKind::eThrowFrom, 8000}).EndCell(view, 0);
        ASSERT_GE(first, 0);
        const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(first)];
        EXPECT_EQ(from.mY == 260 && from.mX > 350 && from.mX < 412, open == 0) << from.mX << "," << from.mY;
    }
}

// With no way up again there is no line that comes back; with no bone there is none at all, and the plan fetches bones first
TEST(BotCoreErrands, WithNoWayBackTheLeverIsNoDash)
{
    NavGraph map;
    map.Build(LedgeOverAFloor());
    BotCore::WorldView view(map);
    SlogAtALever(map, view, 1);
    BotCore::PossibleActions offers;
    BotCore::FedDash::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    for (const BotCore::Line& line : offers.All()[0]->InputToPerform(view))
    {
        EXPECT_TRUE(line.empty());
    }
    BotCore::WorldView without(map);
    SlogAtALever(map, without, 0);
    BotCore::Giver bag{2004, {map.NodeAt(300, 160, false)}, true};
    bag.mGives = 3;
    without.Add(bag);
    without.Refresh();
    BotCore::PossibleActions all;
    BotCore::FindAll(without, all);
    EXPECT_NE(WayTo(without, BotCore::SwitchIs(181, 1), all), "");
    const BotCore::FedDash dash(without.Targets()[0], BotCore::FedDash::End::eBack, without.Levers()[0], {});
    EXPECT_TRUE(dash.InputToPerform(without).empty());
}

// The keys of two throws: the second only as the first has come down, and he waits for the meal after the last
TEST(BotCoreErrands, TheNextBoneIsThrownAsTheLastHasComeDown)
{
    const BotCore::Line line = BotCore::FedDash::Feeds(2, true, Btn::eLeft);
    ASSERT_EQ(line.size(), 7u);
    EXPECT_EQ(line[0].mKind, BotCore::Step::Kind::eFace);
    EXPECT_EQ(line[2].mFact, BotCore::Thrown(BotCore::Throwing::eLetsGo));
    EXPECT_EQ(line[2].mBits, static_cast<u32>(Btn::eThrow | Btn::eLeft));
    EXPECT_EQ(line[3].mFact, BotCore::Thrown(BotCore::Throwing::eBusy, false));
    EXPECT_EQ(line[6].mFact, BotCore::Eats(BotCore::kAnyHunter));
}

// ---- Plates and zones ----

// A zone of Exoddus is a thing of the path, unless it calls the alarm; Oddysee's are none. In the view it is a step, with what a timer turns after it
// A low stretch right before a gap: in Exoddus he can not jump out of a roll, so the jump's own step rolls on its way and comes up into the run at the take-off, with no stop. In
// Oddysee the roll is a step of its own and runs out into the jump
TEST(BotCoreErrands, ARunJumpsAfterARollWithNoStop)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    for (const bool even : {false, true})
    {
        NavGraph map;
        map.Build(in);
        const BotCore::Cell first = map.NodeAt(275, 160, false);
        const s32 rolled = even ? 4 : 5; // (cells from the one the roll is run up to as far as the take-off)
        std::vector<NavEdge> edges(3);
        edges[0].mKind = EdgeKind::eWalk;
        edges[0].mFrom = first;
        edges[0].mTo = first + 3;
        edges[1].mKind = EdgeKind::eRoll;
        edges[1].mFrom = first + 3;
        edges[1].mTo = first + 2 + rolled;
        edges[2].mKind = EdgeKind::eRunJump;
        edges[2].mFrom = first + 2 + rolled;
        edges[2].mTo = first + 5 + rolled;
        edges[2].mX = map.Nodes()[static_cast<std::size_t>(first + 3 + rolled)].mX;
        const_cast<std::vector<NavEdge>&>(map.Edges()) = edges; // (the test's own map: only the three)
        for (const GameType type : {GameType::eAe, GameType::eAo})
        {
            const ErrandGame game(type);
            const BotCore::Line line = BotCore::WayLine(map, {0, 1, 2}, Gait::eRun);
            ASSERT_EQ(line.size(), type == GameType::eAe ? 1u : 2u);
            EXPECT_EQ(line.back().mKind, BotCore::Step::Kind::eEdge);
            EXPECT_EQ(line.back().mRunUp, type == GameType::eAo ? -1 : even ? first + 2 : first + 3); // (it begins a cell before that one, and goes two at a time)
        }
    }
}

// The game made the jump from a stand right before a low ceiling, where he ducks by himself (the Mudomo trial, 2362 to the ledge at 2537): the map has no roll there. Who comes to it at a
// run goes down into one, or he knocks his head on it; who begins there does as he did then, and so does anyone with nothing low before him
TEST(BotCoreErrands, WhoComesRunningRollsUnderWhatIsOnTheRunUpOfAMeasuredJump)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    for (const bool low : {true, false})
    {
        NavGraph map;
        map.Build(in);
        const BotCore::Cell first = map.NodeAt(275, 160, false);
        const BotCore::Cell stands = first + 3;
        std::vector<NavEdge> edges(2);
        edges[0].mKind = EdgeKind::eWalk;
        edges[0].mFrom = first;
        edges[0].mTo = stands;
        edges[1].mKind = EdgeKind::eRunJump;
        edges[1].mFrom = stands;
        edges[1].mTo = stands + 6;
        edges[1].mX = map.Nodes()[static_cast<std::size_t>(stands + 3)].mX;
        const_cast<std::vector<NavEdge>&>(map.Edges()) = edges; // (the test's own map: only the two)
        const_cast<std::vector<NavNode>&>(map.Nodes())[static_cast<std::size_t>(stands + 1)].mLow = low;
        for (const GameType type : {GameType::eAe, GameType::eAo})
        {
            const ErrandGame game(type);
            EXPECT_EQ(BotCore::WayLine(map, {0, 1}, Gait::eRun).back().mRunUp, low && type == GameType::eAe ? stands : -1);
            EXPECT_EQ(BotCore::WayLine(map, {1}, Gait::eRun).back().mRunUp, -1);
        }
    }
}

TEST(BotCoreErrands, AZoneIsSomethingToStepInto)
{
    relive::Path_InvisibleSwitch zoneTlv;
    zoneTlv.mSwitchId = 124;
    zoneTlv.mScale = relive::Path_InvisibleSwitch::InvisibleSwitchScale::eAny;
    Entity thing;
    {
        const ErrandGame game(GameType::eAo);
        EXPECT_FALSE(GameSide::Now().ThingOf(zoneTlv, thing));
    }
    {
        const ErrandGame game(GameType::eAe);
        ASSERT_TRUE(GameSide::Now().ThingOf(zoneTlv, thing));
        EXPECT_EQ(thing.mKind, EntityKind::eSwitchZone);
        EXPECT_EQ(thing.mSwitch, 124);
        EXPECT_EQ(thing.mOp, 0);
        zoneTlv.mSetOffAlarm = true;
        Entity alarm;
        EXPECT_FALSE(GameSide::Now().ThingOf(zoneTlv, alarm));
    }
    NavGraph map;
    map.Build(LedgeOverAFloor());
    World world;
    Entity zone = MakeEntity(EntityKind::eSwitchZone, 10006, 490, 200, 530, 260);
    zone.mSwitch = 124;
    Entity timer = MakeEntity(EntityKind::eSwitchLogic, 10007, 0, 0, 10, 10);
    timer.mHoldOnly = true;
    timer.mInputs[0] = 124;
    timer.mSwitch = 125;
    world.mEntities = {zone, timer};
    const BotCore::WorldView view(world, AbeStandsAt(300, 260), map);
    ASSERT_EQ(view.Steps().size(), 1u);
    EXPECT_TRUE(view.Levers().empty()); // (nobody pulls it)
    BotCore::PossibleActions offers;
    BotCore::StepOn::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& step = *offers.All()[0];
    EXPECT_TRUE(Has(step.ExpectedResult(), BotCore::SwitchIs(124, 1)));
    EXPECT_TRUE(Has(step.ExpectedResult(), BotCore::SwitchIs(125, 1)));
    const BotCore::Lines lines = step.InputToPerform(view);
    ASSERT_GE(lines.size(), step.GaitsPerWay());
    EXPECT_EQ(lines[0].back().mFact, BotCore::SwitchIs(125, 1));
    EXPECT_EQ((lines[0].end() - 2)->mFact, BotCore::SwitchIs(124, 1));
    EXPECT_GE(step.EndCell(view, 0), 0);
    world.mSwitches[124] = 1;
    BotCore::PossibleActions done;
    BotCore::StepOn::Find(BotCore::WorldView(world, AbeStandsAt(300, 260), map), done);
    EXPECT_TRUE(done.All().empty());
}

// On the plate already he goes a cell off and comes back: to stand on it sets nothing
TEST(BotCoreErrands, WhoStandsOnThePlateStepsOffAndBack)
{
    NavGraph map;
    map.Build(LedgeOverAFloor());
    BotCore::WorldView view(map);
    BotCore::Lever plate;
    plate.mId = 14006;
    plate.mKind = BotCore::Lever::Kind::eStep;
    plate.mSwitch = 110;
    plate.mValueAfterPull = 0;
    const BotCore::Cell on = map.NodeAt(500, 260, false);
    plate.mStands.push_back({on, false});
    view.AddStep(plate);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), on));
    view.Refresh();
    const BotCore::Line line = BotCore::StepOn(plate).InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 3u);
    EXPECT_NE(line[0].mCell, on);
    EXPECT_EQ(line[1].mCell, on);
    EXPECT_EQ(line[2].mFact, BotCore::SwitchIs(110, 0));
}

// A plate that anyone sets, on the floor of a Slog that eats: a bone draws it over; one that only he sets draws nobody
TEST(BotCoreErrands, ASlogIsDrawnOverAPlateThatAnyoneSets)
{
    NavGraph map;
    map.Build(LedgeOverAFloor());
    for (const bool anyone : {true, false})
    {
        BotCore::WorldView view(map);
        SlogAtALever(map, view, 1);
        BotCore::Lever plate;
        plate.mId = 12012;
        plate.mKind = BotCore::Lever::Kind::eStep;
        plate.mByAnyone = anyone;
        plate.mSwitch = 7;
        plate.mValueAfterPull = 1;
        plate.mHangs = {99};
        plate.mX = 600;
        plate.mStands.push_back({map.NodeAt(600, 260, false), false});
        view.AddStep(plate);
        view.Refresh();
        BotCore::PossibleActions offers;
        BotCore::DrawOnPlate::Find(view, offers);
        ASSERT_EQ(offers.All().size(), anyone ? 1u : 0u);
        if (anyone)
        {
            const BotCore::Action& draw = *offers.All()[0];
            EXPECT_TRUE(Has(draw.ExpectedResult(), BotCore::Changed(99))); // (the wall that hangs on the plate)
            for (const BotCore::Line& line : draw.InputToPerform(view))
            {
                EXPECT_EQ(line.back().mFact, BotCore::SwitchIs(7, 1));
            }
        }
    }
}

// ---- Crews ----

static BotCore::Mudokon CrewMud(u32 id, BotCore::Cell cell, bool takesOrders = true)
{
    BotCore::Mudokon mud;
    mud.mId = id;
    mud.mCell = cell;
    mud.mTakesOrders = takesOrders;
    return mud;
}

static BotCore::Lever WheelAt(const NavGraph& map, u32 id, s32 switchId, s32 x, s32 y)
{
    BotCore::Lever wheel;
    wheel.mId = id;
    wheel.mKind = BotCore::Lever::Kind::eWheel;
    wheel.mSwitch = switchId;
    wheel.mValueAfterPull = 1;
    wheel.mX = x;
    wheel.mStands.push_back({map.NodeAt(x, y, false), false});
    return wheel;
}

// Three wheels on the floor, a calm Mudokon by the first, a sad one by the second and a calm one far off; he at the ledge's hoist
static void ThreeWheels(const NavGraph& map, BotCore::WorldView& view)
{
    view.Add(CrewMud(5, map.NodeAt(300, 260, false)));
    view.Add(CrewMud(6, map.NodeAt(400, 260, false), false));
    view.Add(CrewMud(7, map.NodeAt(350, 160, false)));
    view.Add(WheelAt(map, 20, 40, 325, 260));
    view.Add(WheelAt(map, 21, 41, 425, 260));
    view.Add(WheelAt(map, 22, 42, 550, 260));
    view.Add(BotCore::Works{43, {20, 21, 22}, {40, 41, 42}, {99}, true});
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(500, 260, false)));
    view.NoteDrops();
    view.Refresh();
}

// Who is nearest takes a wheel, one on its floor before one that has to come down; the wheel that is left is his
TEST(BotCoreErrands, EachTakesTheWheelItIsNearestTo)
{
    const ErrandGame game(GameType::eAe);
    NavGraph map;
    map.Build(LedgeWithAHoist());
    BotCore::WorldView view(map);
    ThreeWheels(map, view);
    const BotCore::Lever* own = nullptr;
    std::vector<BotCore::Post> posts = BotCore::Crew::PostsOf(view, view.AllWorks()[0], own);
    ASSERT_EQ(posts.size(), 2u);
    EXPECT_EQ(posts[0].mMud.mId, 5u);
    EXPECT_EQ(posts[0].mThing.mId, 20u);
    EXPECT_EQ(posts[1].mMud.mId, 6u);
    EXPECT_EQ(posts[1].mThing.mId, 21u);
    ASSERT_NE(own, nullptr);
    EXPECT_EQ(own->mId, 22u);
    // (the first is turned: that one stays at it, and only the second is still to be manned)
    view.SetTrue(BotCore::Turned(20));
    posts = BotCore::Crew::PostsOf(view, view.AllWorks()[0], own);
    ASSERT_EQ(posts.size(), 1u);
    EXPECT_EQ(posts[0].mThing.mId, 21u);
}

// The whole of it in the search: one after the other is set to its wheel, then he turns his. The sad one needs to be at ease first, and nothing here soothes it
TEST(BotCoreErrands, ACrewIsSetToItsWheelsOneAfterTheOther)
{
    const ErrandGame game(GameType::eAe);
    NavGraph map;
    map.Build(LedgeWithAHoist());
    BotCore::WorldView view(map);
    ThreeWheels(map, view);
    for (const u32 mud : {5u, 6u, 7u})
    {
        view.SetTrue(BotCore::AtEase(mud));
        view.SetTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, mud}));
    }
    BotCore::PossibleActions offers;
    BotCore::SetToWork::Find(view, offers);
    BotCore::Go::Find(view, offers);
    const std::string way = WayTo(view, BotCore::SwitchIs(43, 1), offers);
    const std::size_t first = way.find("Send Mudokon#5 to wheel#20 to work;");
    const std::size_t second = way.find("Send Mudokon#6 to wheel#21 to work;");
    const std::size_t last = way.find("Turn wheel#22 with the others of switch 43;");
    ASSERT_NE(first, std::string::npos) << way;
    ASSERT_NE(second, std::string::npos) << way;
    ASSERT_NE(last, std::string::npos) << way;
    EXPECT_LT(first, second);
    EXPECT_LT(second, last);
    view.SetFalse(BotCore::AtEase(6));
    EXPECT_EQ(WayTo(view, BotCore::SwitchIs(43, 1), offers), "");
}

// Sent to a wheel it is called and stops there by itself; led there he walks on past the wheel; "work" only when it stands at it, and that it turns is the end
TEST(BotCoreErrands, WorkIsSaidToOneThatStandsAtTheWheel)
{
    const ErrandGame game(GameType::eAe);
    NavGraph map;
    map.Build(LedgeWithAHoist());
    BotCore::WorldView view(map);
    ThreeWheels(map, view);
    const BotCore::Post post{view.Mudokons()[0], view.Levers()[0]};
    for (const bool leads : {false, true})
    {
        const BotCore::SetToWork set(post, leads, 0, false);
        EXPECT_TRUE(Has(set.Preconditions(), leads ? BotCore::Following(5) : BotCore::AtEase(5)));
        const BotCore::Lines lines = set.InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        for (const BotCore::Line& line : lines)
        {
            ASSERT_GE(line.size(), 3u);
            EXPECT_EQ((line.end() - 3)->mFact, BotCore::ComesBy(5, 20));
            EXPECT_EQ((line.end() - 2)->mSpeak, BotCore::Speak::eWork);
            EXPECT_EQ(line.back().mFact, BotCore::Turned(20));
        }
        EXPECT_FALSE(Has(set.ExpectedResult(), BotCore::SwitchIs(40, 1))); // (its switch is put back until all are on)
    }
}

// A wheel with a switch of its own behind a shut door, and a Mudokon in there with it: it is sent to it from outside
TEST(BotCoreErrands, AWheelHeHasNoWayToIsTurnedByWhoIsInThere)
{
    const ErrandGame game(GameType::eAe);
    NavInput in = LedgeOverAFloor();
    in.mLines.push_back(Line(1290, 160, 1500, 160, 0)); // (a floor on the next screen, which nothing leads to)
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    view.Add(CrewMud(3002, map.NodeAt(1339, 160, false)));
    view.Add(WheelAt(map, 3000, 151, 1389, 160));
    view.Add(WheelAt(map, 2000, 150, 500, 260));
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(400, 260, false)));
    view.NoteDrops();
    view.Refresh();
    const std::vector<BotCore::Post> posts = BotCore::Crew::BeyondHim(view);
    ASSERT_EQ(posts.size(), 1u);
    EXPECT_EQ(posts[0].mThing.mId, 3000u);
    EXPECT_TRUE(Has(BotCore::SetToWork(posts[0], false, 0, true).ExpectedResult(), BotCore::SwitchIs(151, 1)));
}

// Read from the game: who stands in a wheel's box and turns it; and that wheels which have to come on within so many frames are none to turn one by one
TEST(BotCoreErrands, WhoTurnsAWheelIsSeen)
{
    const ErrandGame game(GameType::eAe);
    NavGraph map;
    map.Build(LedgeOverAFloor());
    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 5, 300, 240, 324, 260);
    mud.mLive = true;
    mud.mLiveX = 412;
    mud.mLiveY = 260;
    mud.mTurnsWheel = 20;
    Entity wheel = MakeEntity(EntityKind::eWorkWheel, 20, 400, 240, 424, 260);
    wheel.mSwitch = 40;
    Entity second = MakeEntity(EntityKind::eWorkWheel, 21, 500, 240, 524, 260);
    second.mSwitch = 41;
    Entity all = MakeEntity(EntityKind::eSwitchLogic, 30, 0, 0, 10, 10);
    all.mSwitch = 43;
    all.mInputs[0] = 40;
    all.mInputs[1] = 41;
    all.mWithin = 60;
    world.mEntities = {mud, wheel, second, all};
    const AbeState abe = AbeStandsAt(300, 160);
    const BotCore::WorldView view(world, abe, map);
    EXPECT_TRUE(view.IsTrue(BotCore::Turned(20)));
    EXPECT_FALSE(view.IsTrue(BotCore::Turned(21)));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Turned(20)));
    EXPECT_EQ(view.Mudokons()[0].mTurns, 20u);
    ASSERT_EQ(view.AllWorks().size(), 1u);
    EXPECT_TRUE(view.AllWorks()[0].mAtOnce);
    EXPECT_TRUE(view.NeedsEveryMudokon()); // (two wheels, he and this one)
    EXPECT_EQ(BotCore::FactText(BotCore::Turned(20)), "Turned(20)=1");
    EXPECT_EQ(BotCore::FactText(BotCore::AtEase(5)), "AtEase(5)=1");
    world.mEntities[0].mWaitsForAWord = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::ComesBy(5, 20)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::ComesBy(5, 21)));
}

TEST(BotCoreErrands, TheTimeOfAControllerIsRead)
{
    relive::Path_MultiSwitchController all;
    all.mAction = relive::reliveSwitchOp::eSetTrue;
    all.mInputSwitchId1 = 40;
    all.mInputSwitchId2 = 41;
    all.mOutputSwitchId = 43;
    all.mOnOffDelay = 20;
    const ErrandGame game(GameType::eAe);
    Entity thing;
    ASSERT_TRUE(GameSide::Now().ThingOf(all, thing));
    EXPECT_EQ(thing.mWithin, 20);
}

// ---- A Slig's code ----

// The lock's own states: it waits for a "Hi", then for its code, word for word; all else is no moment to speak in
TEST(BotCoreErrands, ALockSaysWhenItWantsToHearASlig)
{
    using S = ::SecurityDoorStates;
    EXPECT_EQ(AeSide::HowFar(S::eListeningForHi_3), Talk::eWantsHello);
    EXPECT_EQ(AeSide::HowFar(S::eListeningForPassword_9), Talk::eWantsCode);
    EXPECT_EQ(AeSide::HowFar(S::eCheckingIfPasswordMatches_10), Talk::eWantsCode);
    for (const S quiet : {S::eInactive_0, S::eSayingHi_2, S::eSayingPassword_6, S::ePausing_7, S::eFailure_12, S::eSuccess_11, S::eSuccessChime_1})
    {
        EXPECT_EQ(AeSide::HowFar(quiet), Talk::eNot);
    }
}

// Its code in the keys that say its words, from the path's data, and the line: "Hi" as it wants one, each word of the code once it has said its own
TEST(BotCoreErrands, TheCodeOfALockIsSaidByTheSligHeHolds)
{
    NavGraph map;
    map.Build(LedgeOverAFloor());
    World world;
    Entity lock = MakeEntity(EntityKind::eSligLock, 11000, 450, 200, 550, 260);
    lock.mSwitch = 124;
    lock.mSay = {Btn::eSpeak5, Btn::eSpeak6, Btn::eSpeak8};
    world.mEntities = {lock};
    const BotCore::WorldView view(world, AbeStandsAt(300, 160), map);
    ASSERT_EQ(view.Levers().size(), 1u);
    const BotCore::PullLever open(BotCore::Who::Slig(5), view.Levers()[0]);
    EXPECT_EQ(open.Text(), "Open lock#11000");
    const BotCore::Line line = open.InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 7u);
    EXPECT_EQ(line[0].mFact, BotCore::Talk(11000, BotCore::Talking::eWantsHello));
    EXPECT_EQ(line[1].mBits, static_cast<u32>(Btn::eSpeak1));
    EXPECT_EQ(line[2].mFact, BotCore::Talk(11000, BotCore::Talking::eWantsCode));
    EXPECT_EQ(line[3].mBits, static_cast<u32>(Btn::eSpeak5));
    EXPECT_EQ(line[5].mBits, static_cast<u32>(Btn::eSpeak8));
    EXPECT_EQ(line[6].mFact, BotCore::SwitchIs(124, 1));
}

// ---- The sick ----

// The sick of one screen are healed by one chant, with the power on him; those of another screen are another matter
TEST(BotCoreErrands, TheSickOfAScreenAreHealedByOneChant)
{
    NavInput in = LedgeOverAFloor();
    in.mCamW = 375;
    in.mCamH = 480;
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mTakesOrders = false;
    mud.mSick = true;
    for (const auto& [id, x] : std::vector<std::pair<u32, s32>>{{17001, 400}, {17002, 425}, {18001, 300}})
    {
        mud.mId = id;
        mud.mCell = map.NodeAt(x, 260, false);
        view.Add(mud);
    }
    BotCore::PossibleActions offers;
    BotCore::Heal::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 2u); // (300 is on the screen before)
    const BotCore::Action& heal = *offers.All()[1];
    EXPECT_EQ(heal.ExpectedResult(), (BotCore::Facts{BotCore::AtEase(17001), BotCore::AtEase(17002)}));
    EXPECT_TRUE(Has(heal.Preconditions(), BotCore::Heals()));
    const BotCore::Line line = heal.InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 3u);
    EXPECT_EQ(line[0].mBits, static_cast<u32>(Btn::eChant));
    EXPECT_EQ(line[2].mFact, BotCore::AtEase(17002));
}

// Whether it is at ease is its mood, and the power is his: both read from the world as they are
TEST(BotCoreErrands, TheMoodOfAMudokonAndThePowerToHealAreFacts)
{
    NavGraph map;
    World world;
    world.mEntities = {MakeEntity(EntityKind::eMudokon, 5, 0, 0, 10, 10)};
    const AbeState abe;
    for (const MudMood mood : {MudMood::eNormal, MudMood::eSad, MudMood::eAngry, MudMood::eSick, MudMood::eWired})
    {
        world.mEntities[0].mMood = mood;
        EXPECT_EQ(BotCore::WorldView::Live(world, abe, map, BotCore::AtEase(5)), mood == MudMood::eNormal);
        EXPECT_EQ(BotCore::WorldView::Live(world, abe, map, BotCore::AtEase(5, false)), mood != MudMood::eNormal);
    }
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Heals()));
    world.mHeals = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Heals()));
}
