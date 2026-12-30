#include "BotTestsShared.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Actions/Mudokons/Gather.hpp"
#include "Bot/Actions/Use/PullLever.hpp"
#include "Bot/Actions/Mudokons/Work.hpp"
#include "Bot/Planner/Plan.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/GameSide.hpp"
#include "GameType.hpp"
#include "data_conversion/relive_tlvs.hpp"

// Several Mudokons at once and the wheels they turn together: what Exoddus has and Oddysee has not is an answer of the game's side, the actions are the core's.

namespace
{
class SideOf final
{
public:
    explicit SideOf(GameType game) : mBefore(GetGameType())
    {
        SetGameType(game);
    }
    ~SideOf()
    {
        SetGameType(mBefore);
    }

private:
    GameType mBefore;
};

// An upper floor of 250..400 at 160 and a lower one of 250..610 at 260, on one screen
NavInput TwoFloors()
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    return in;
}

BotCore::Mudokon Mud(u32 id, BotCore::Cell cell, s32 screen)
{
    BotCore::Mudokon mud;
    mud.mId = id;
    mud.mCell = cell;
    mud.mHomeScreen = screen;
    return mud;
}

BotCore::Lever Wheel(u32 id, s32 switchId, BotCore::Cell stand)
{
    BotCore::Lever wheel;
    wheel.mId = id;
    wheel.mKind = BotCore::Lever::Kind::eWheel;
    wheel.mSwitch = switchId;
    wheel.mValueAfterPull = 1;
    wheel.mStands.push_back({stand, false});
    return wheel;
}

// Two Mudokons of one screen up on the higher floor, a third elsewhere, and three wheels of one switch on the lower floor
void CrewAndWheels(const NavGraph& map, BotCore::WorldView& view)
{
    view.Add(Mud(5, map.NodeAt(300, 160, false), 1));
    view.Add(Mud(6, map.NodeAt(325, 160, false), 1));
    view.Add(Mud(7, map.NodeAt(300, 260, false), 2));
    view.Add(Wheel(20, 40, map.NodeAt(500, 260, false)));
    view.Add(Wheel(21, 41, map.NodeAt(550, 260, false)));
    view.Add(Wheel(22, 42, map.NodeAt(600, 260, false)));
    view.Add(BotCore::Works{43, {20, 21, 22}, {40, 41, 42}, {}, true});
    view.Refresh();
}
} // namespace

// Oddysee: while one Mudokon listens no other answers, so there is no crew and nothing is offered that calls one
TEST(BotCoreCrew, OnlyAGameWhereSeveralFollowHasACrew)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    CrewAndWheels(map, view);
    {
        const SideOf game(GameType::eAo);
        BotCore::PossibleActions offers;
        BotCore::Gather::Find(view, offers);
        BotCore::Work::Find(view, offers);
        EXPECT_TRUE(view.Crews().empty());
        EXPECT_TRUE(offers.All().empty());
    }
    const SideOf game(GameType::eAe);
    ASSERT_EQ(view.Crews().size(), 1u);
    EXPECT_EQ(view.Crews()[0], (std::vector<u32>{5, 6}));
}

// One that is sad, angry, wired or sick is of no crew: it takes no "follow me"
TEST(BotCoreCrew, OneThatTakesNoOrdersIsOfNoCrew)
{
    const SideOf game(GameType::eAe);
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    BotCore::Mudokon sad = Mud(6, map.NodeAt(325, 160, false), 1);
    sad.mTakesOrders = false;
    view.Add(Mud(5, map.NodeAt(300, 160, false), 1));
    view.Add(sad);
    EXPECT_TRUE(view.Crews().empty());
}

// "All o' ya", each waits for a word, "follow me", each follows
TEST(BotCoreCrew, ACrewIsCalledTogether)
{
    const SideOf game(GameType::eAe);
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    CrewAndWheels(map, view);
    BotCore::PossibleActions offers;
    BotCore::Gather::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& gather = *offers.All()[0];
    EXPECT_EQ(gather.Preconditions(), (BotCore::Facts{BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, 5})}));
    EXPECT_EQ(gather.ExpectedResult(), (BotCore::Facts{BotCore::Following(5), BotCore::Following(6)}));
    const BotCore::Line line = gather.InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 6u);
    EXPECT_EQ(line[0].mSpeak, BotCore::Speak::eAllYa);
    EXPECT_EQ(line[2].mFact, BotCore::WaitsForAWord(6));
    EXPECT_EQ(line[3].mSpeak, BotCore::Speak::eFollowMe);
    EXPECT_EQ(line[5].mFact, BotCore::Following(6));
}

// Wheels that have to be set within a moment. As many Mudokons as they want are on one screen, wherever that is: they are called there and led to the wheels (Mines, path 1). With a
// wheel more they are too few, and whoever else can be brought to the wheels' screen counts too (Barracks, path 13)
TEST(BotCoreCrew, NobodyIsFetchedWhereOneScreenHasEnough)
{
    const SideOf game(GameType::eAe);
    NavGraph map;
    map.Build(TwoFloors());
    for (const bool more : {false, true})
    {
        BotCore::WorldView view(map);
        view.Add(Mud(5, map.NodeAt(300, 160, false), 1));
        view.Add(Mud(6, map.NodeAt(325, 160, false), 1));
        view.Add(Mud(7, map.NodeAt(300, 260, false), 2));
        view.Add(Wheel(20, 40, map.NodeAt(500, 260, false)));
        view.Add(Wheel(21, 41, map.NodeAt(550, 260, false)));
        view.Add(Wheel(22, 42, map.NodeAt(600, 260, false)));
        BotCore::Works works{43, {20, 21, 22}, {40, 41, 42}, {}, true};
        works.mWithin = 60;
        if (more)
        {
            view.Add(Wheel(23, 44, map.NodeAt(450, 260, false)));
            works.mWheels.push_back(23);
            works.mInputs.push_back(44);
        }
        view.Add(works);
        view.Refresh();
        EXPECT_EQ(view.WantsFromElsewhere(works), more);
        BotCore::PossibleActions offers;
        BotCore::Gather::Find(view, offers);
        ASSERT_FALSE(offers.All().empty());
        const BotCore::Facts called = offers.All()[0]->ExpectedResult();
        EXPECT_EQ(std::find(called.begin(), called.end(), BotCore::Following(7)) != called.end(), more);
        // (all of them sick: nobody is called, and the others are offered what is done with those that are healed first; Necrum, path 3)
        BotCore::WorldView sick(map);
        for (const u32 id : {5u, 6u, 7u})
        {
            BotCore::Mudokon mud = Mud(id, map.NodeAt(300, 160, false), 1);
            mud.mTakesOrders = false;
            sick.Add(mud);
        }
        sick.Add(Wheel(20, 40, map.NodeAt(500, 260, false)));
        sick.Add(works);
        sick.Refresh();
        EXPECT_FALSE(sick.WantsFromElsewhere(works));
    }
}

// Three wheels and a crew of two: each wheel may be his; the line waits below the drop until both are down, says "work" and holds up until the switch is set
TEST(BotCoreCrew, TheWheelsAreWorkedWithHimAtOneOfThem)
{
    const SideOf game(GameType::eAe);
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    CrewAndWheels(map, view);
    view.PretendAt(BotCore::Who::Abe(), map.NodeAt(350, 160, false));
    BotCore::PossibleActions offers;
    BotCore::Work::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 3u);
    const BotCore::Action& work = *offers.All()[2];
    EXPECT_EQ(work.Preconditions(), (BotCore::Facts{BotCore::Following(5), BotCore::Following(6)}));
    EXPECT_EQ(work.ExpectedResult()[0], BotCore::SwitchIs(43, 1));
    const BotCore::Lines lines = work.InputToPerform(view);
    ASSERT_EQ(lines.size(), work.GaitsPerWay());
    const BotCore::Line& line = lines[0];
    const s32 below = view.StretchOf(map.NodeAt(450, 260, false));
    const auto down = std::find_if(line.begin(), line.end(), [&](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eUntil && step.mFact == BotCore::StandsOn(5, below); });
    ASSERT_NE(down, line.end());
    ASSERT_NE(down, line.begin());
    // (a cell further from under the upper floor's end at 400 than one that follows stops from him)
    const BotCore::Step& before = *(down - 1);
    EXPECT_EQ(before.mKind, BotCore::Step::Kind::eMoveTo);
    const s32 cells = Bot::GameSide::Now().CellsAFollowerStopsFromHim() + 1;
    EXPECT_EQ(std::abs(map.Nodes()[static_cast<std::size_t>(before.mCell)].mX - map.Nodes()[static_cast<std::size_t>(map.NodeAt(400, 160, false))].mX), cells * NavGraph::GridStep(false));
    EXPECT_EQ((down + 1)->mFact, BotCore::StandsOn(6, below));
    ASSERT_GE(line.size(), 2u);
    EXPECT_EQ(line[line.size() - 2].mSpeak, BotCore::Speak::eWork);
    EXPECT_EQ(line.back().mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(line.back().mBits, static_cast<u32>(Btn::eUp));
    EXPECT_EQ(line.back().mFact, BotCore::SwitchIs(43, 1));
}

// He hops down from before the end of his floor and those that follow walk off its end: he waits as far from under that end as when he had walked off it himself
TEST(BotCoreCrew, WhereHeWaitsForThoseThatFollowIsMeasuredFromTheEndOfTheFloor)
{
    const SideOf game(GameType::eAe);
    NavInput in = TwoFloors();
    NavGraph plain;
    plain.Build(in);
    MadeMove hop;
    hop.mX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(350, 160, false))].mX;
    hop.mY = 160;
    hop.mToX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(450, 260, false))].mX;
    hop.mToY = 260;
    hop.mTurns = 49;
    in.mMade = {hop};
    in.mMeasured = true;
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    CrewAndWheels(map, view);
    const auto edge = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eHop && e.mMeasured; });
    ASSERT_NE(edge, map.Edges().end());
    const BotCore::Line line = BotCore::Work::WayWithACrew(view, {static_cast<s32>(edge - map.Edges().begin())}, Gait::eWalk, {5, 6});
    ASSERT_GE(line.size(), 3u);
    const BotCore::Step& waits = line[line.size() - 3];
    ASSERT_EQ(waits.mKind, BotCore::Step::Kind::eMoveTo);
    const s32 end = map.Nodes()[static_cast<std::size_t>(map.NodeAt(400, 160, false))].mX;
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(waits.mCell)].mX, end + (GameSide::Now().CellsAFollowerStopsFromHim() + 1) * NavGraph::GridStep(false));
}

// A wheel alone is turned like a ring is pulled: up held until its switch is set
TEST(BotCoreCrew, AWheelIsTurnedWithUpHeld)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    const BotCore::PullLever turn(BotCore::Who::Abe(), Wheel(20, 40, map.NodeAt(500, 260, false)));
    EXPECT_EQ(turn.Text(), "Turn wheel#20");
    const BotCore::Line line = turn.InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 1u);
    EXPECT_EQ(line[0].mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(line[0].mFact, BotCore::SwitchIs(40, 1));
}

// A wheel that has set its switch, and stays on, is done: of those that set one between them the next is turned
TEST(BotCoreCrew, AWheelThatIsOnIsNotTurnedAgain)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    view.Add(Wheel(20, 40, map.NodeAt(500, 260, false)));
    view.Add(Wheel(21, 41, map.NodeAt(525, 260, false)));
    view.SetTrue(BotCore::SwitchIs(40, 1));
    BotCore::PossibleActions offers;
    BotCore::PullLever::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Turn wheel#21");
}

// Nor is a stone read again whose switch it has set: where a door waits for several stones the plan goes on to the next
TEST(BotCoreCrew, AStoneThatIsReadIsNotReadAgain)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    BotCore::Lever first = Wheel(20, 40, map.NodeAt(500, 260, false));
    BotCore::Lever second = Wheel(21, 41, map.NodeAt(525, 260, false));
    first.mKind = second.mKind = BotCore::Lever::Kind::eStone;
    view.Add(first);
    view.Add(second);
    view.SetTrue(BotCore::SwitchIs(40, 1));
    BotCore::PossibleActions offers;
    BotCore::PullLever::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Read stone#21");
}

// Exoddus' side reads a wheel and what wants all its wheels turned; Oddysee's has neither
TEST(BotCoreCrew, TheWheelsAreThingsOfExoddusOnly)
{
    relive::Path_WorkWheel wheel;
    wheel.mSwitchId = 40;
    wheel.mTurnOffWhenStopped = true;
    relive::Path_WheelSyncer syncer;
    syncer.mInputSwitchId1 = 40;
    syncer.mInputSwitchId2 = 41;
    syncer.mOutputSwitchId = 43;
    Entity thing;
    {
        const SideOf game(GameType::eAo);
        EXPECT_FALSE(GameSide::Now().ThingOf(wheel, thing));
        EXPECT_EQ(GameSide::Now().FollowAtOnce(), 1);
    }
    const SideOf game(GameType::eAe);
    ASSERT_TRUE(GameSide::Now().ThingOf(wheel, thing));
    EXPECT_EQ(thing.mKind, EntityKind::eWorkWheel);
    EXPECT_EQ(thing.mSwitch, 40);
    EXPECT_TRUE(thing.mHoldOnly);
    Entity logic;
    ASSERT_TRUE(GameSide::Now().ThingOf(syncer, logic));
    EXPECT_EQ(logic.mKind, EntityKind::eSwitchLogic);
    EXPECT_EQ(logic.mSwitch, 43);
    EXPECT_EQ(logic.mInputs[0], 40);
    EXPECT_EQ(logic.mInputs[1], 41);
    EXPECT_EQ(logic.mInputs[2], 0);
    EXPECT_GT(GameSide::Now().FollowAtOnce(), 1);
}

// A lock with a spirit in it sets the switch at its door, an empty one the switch of its own; and a Fleech. Oddysee has neither
TEST(BotCoreCrew, TheLocksAndTheFleechesAreThingsOfExoddusOnly)
{
    relive::Path_SlapLock lock;
    lock.mHasGhost = true;
    lock.mTargetTombSwitchId1 = 6;
    lock.mTargetTombSwitchId2 = 165;
    lock.mSlapOutputSwitchId = 11;
    lock.mGiveInvisibilityPowerup = true;
    relive::Path_Fleech fleech;
    fleech.mAsleep = true;
    Entity thing;
    {
        const SideOf game(GameType::eAo);
        EXPECT_FALSE(GameSide::Now().ThingOf(lock, thing));
        EXPECT_FALSE(GameSide::Now().ThingOf(fleech, thing));
    }
    const SideOf game(GameType::eAe);
    ASSERT_TRUE(GameSide::Now().ThingOf(lock, thing));
    EXPECT_EQ(thing.mKind, EntityKind::eSpiritLock);
    EXPECT_EQ(thing.mSwitch, 165);
    EXPECT_EQ(thing.mInputs[0], 11);
    EXPECT_EQ(thing.mInputs[1], 1);
    lock.mHasGhost = false; // (with no spirit in it, it turns its own switch as it breaks)
    Entity empty;
    ASSERT_TRUE(GameSide::Now().ThingOf(lock, empty));
    EXPECT_EQ(empty.mSwitch, 11);
    EXPECT_TRUE(empty.mHoldOnly);
    Entity sleeper;
    ASSERT_TRUE(GameSide::Now().ThingOf(fleech, sleeper));
    EXPECT_EQ(sleeper.mKind, EntityKind::eFleech);
    EXPECT_TRUE(sleeper.mAsleep);
}

// Both games' sides read a Slog kennel as a hunter like a Slog that has its switch and the count of Slogs it can make. A stopper with a TLV of its own keeps it
TEST(BotCoreCrew, AKennelIsAHunterOfBothGamesAndAStopperKeepsItsOwnTlv)
{
    relive::Path_SlogSpawner kennel;
    kennel.mSpawnerSwitchId = 81;
    kennel.mMaxSlogs = 18;
    kennel.mScale = relive::reliveScale::eHalf;
    for (const GameType type : {GameType::eAe, GameType::eAo})
    {
        const SideOf game(type);
        Entity thing;
        ASSERT_TRUE(GameSide::Now().ThingOf(kennel, thing));
        EXPECT_EQ(thing.mKind, EntityKind::eSlog);
        EXPECT_TRUE(thing.mSpawner);
        EXPECT_TRUE(thing.mHalf);
        EXPECT_EQ(thing.mInputs[1], 18);
        EXPECT_EQ(thing.mInputs[5], 81);
        const Guid own = Guid::NewGuid();
        EXPECT_EQ(GameSide::Now().MakerOf(ReliveTypes::eSlog, Guid::NewGuid(), own), own);
    }
}

// A hand stone in Exoddus: up until its switch is set, then the key at each of its screens until he stands there again; in Oddysee up is all
TEST(BotCoreCrew, AStoneIsLeftByAKeyInExoddus)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    const BotCore::Cell cell = map.NodeAt(500, 260, false);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), cell));
    BotCore::Lever stone = Wheel(20, 198, cell);
    stone.mKind = BotCore::Lever::Kind::eStone;
    const BotCore::PullLever read(BotCore::Who::Abe(), stone);
    {
        const SideOf game(GameType::eAo);
        EXPECT_EQ(read.InputToPerform(view)[0].size(), 2u);
    }
    const SideOf game(GameType::eAe);
    const BotCore::Line line = read.InputToPerform(view)[0];
    ASSERT_GT(line.size(), 3u);
    EXPECT_EQ(line[1].mFact, BotCore::SwitchIs(198, 1));
    EXPECT_EQ(line[2].mBits, static_cast<u32>(Btn::eConfirm));
    EXPECT_EQ(line.back().mFact, BotCore::At(BotCore::Who::Abe(), cell));
}

// A TV that sets a switch as its film is shown is read like a hand stone in Exoddus; one that sets none is nothing to do
TEST(BotCoreCrew, AFilmStoneWithASwitchIsAHandStoneInExoddus)
{
    relive::Path_MovieStone film;
    film.mTriggerSwitchId = 255;
    Entity thing;
    {
        const SideOf game(GameType::eAo);
        EXPECT_FALSE(GameSide::Now().ThingOf(film, thing));
    }
    const SideOf game(GameType::eAe);
    ASSERT_TRUE(GameSide::Now().ThingOf(film, thing));
    EXPECT_EQ(thing.mKind, EntityKind::eHandStone);
    EXPECT_EQ(thing.mSwitch, 255);
    film.mTriggerSwitchId = 0;
    EXPECT_FALSE(GameSide::Now().ThingOf(film, thing));
}

// Bells whose song is known ring it themselves: he chants until he is in them and presses no note (a key after the song would move him)
TEST(BotCoreCrew, BellsAreRungByTheChantAloneAndNoNoteIsPressed)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    BotCore::Lever bells = Wheel(21, 38, map.NodeAt(500, 260, false));
    bells.mKind = BotCore::Lever::Kind::eBells;
    EXPECT_TRUE(BotCore::PullLever(BotCore::Who::Abe(), bells).InputToPerform(view).empty()); // (bells not made yet: their screen is not there)
    bells.mNotes = {Btn::eLeft, Btn::eUp, Btn::eRight};
    const BotCore::Line line = BotCore::PullLever(BotCore::Who::Abe(), bells).InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 3u);
    EXPECT_EQ(line[0].mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(line[0].mBits, static_cast<u32>(Btn::eChant));
    EXPECT_EQ(line[0].mFact, BotCore::InBells());
    EXPECT_EQ(line[1].mFact, BotCore::SwitchIs(38, 1));
    EXPECT_EQ(line[2].mFact, BotCore::InBells(false));
    for (const BotCore::Step& step : line)
    {
        EXPECT_NE(step.mKind, BotCore::Step::Kind::eHold);
    }
}

// While a Mudokon says its code he need not stand where he said hello: after the plain way come the ways that go to each other cell of its place on
// his floor meanwhile, at a run and by a roll, and say the code back from there
TEST(BotCoreCrew, WhileASingerSingsHeMayGoToAnotherCellOfItsPlace)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    const BotCore::Cell here = map.NodeAt(500, 260, false);
    const BotCore::Cell other = map.NodeAt(550, 260, false);
    BotCore::Lever singer = Wheel(22, 44, here);
    singer.mKind = BotCore::Lever::Kind::eSinger;
    singer.mNotes = {Btn::eSpeak1, Btn::eSpeak2};
    singer.mStands.push_back({other, true});
    singer.mStands.push_back({map.NodeAt(300, 160, false), false}); // (on another floor: no way of this kind)
    view.Add(singer);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    const BotCore::Lines lines = BotCore::PullLever(BotCore::Who::Abe(), singer).InputToPerform(view);
    ASSERT_EQ(lines.size(), 3u);
    for (const BotCore::Step& step : lines[0])
    {
        EXPECT_NE(step.mKind, BotCore::Step::Kind::eMoveTo);
    }
    for (const std::size_t way : {std::size_t(1), std::size_t(2)})
    {
        const BotCore::Line& line = lines[way];
        const auto move = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eMoveTo; });
        ASSERT_NE(move, line.end());
        EXPECT_EQ(move->mCell, other);
        EXPECT_EQ(move->mGait, way == 1 ? Gait::eRun : Gait::eRoll);
        EXPECT_EQ((move - 1)->mKind, BotCore::Step::Kind::ePress); // (the hello is said before he goes)
        EXPECT_EQ((move + 1)->mKind == BotCore::Step::Kind::ePress, way == 2); // (a roll ends crouched: he stands up)
        EXPECT_EQ(line.back().mFact, BotCore::SwitchIs(44, 1));
        EXPECT_EQ(line.size(), lines[0].size() + (way == 1 ? 2u : 3u));
    }
}

// A lever that sets a flying mine going, and a Mudokon that gives the ring: the ring is fetched and the mine blown up where it lies. Where he has the ring and is
// at the lever it goes in one breath, the chant begun later and later: off its screen the mine would be made anew
TEST(BotCoreCrew, WhatALeverSetsGoingIsBlownUpInTheSameBreath)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    const BotCore::Cell here = map.NodeAt(500, 260, false);
    const u32 key = 77;
    BotCore::Lever starts = Wheel(22, 44, here);
    starts.mKind = BotCore::Lever::Kind::eLever;
    starts.mHangs = {key};
    BotCore::Lever singer = Wheel(23, 0, here);
    singer.mKind = BotCore::Lever::Kind::eSinger;
    singer.mGivesRing = true;
    view.Add(starts);
    view.Add(singer);
    view.Add(BotCore::RingTarget{6010, key, static_cast<u32>(view.ScreenOfCell(here))});
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    view.Refresh();
    const auto planned = [&view](const BotCore::Fact& goal) {
        BotCore::PossibleActions offers;
        BotCore::FindAll(view, offers);
        std::string text;
        for (const s32 step : BotCore::Plan().Make(view, {goal}, offers, {}).mSteps)
        {
            text += offers.All()[static_cast<std::size_t>(step)]->Text() + ";";
        }
        return text;
    };
    EXPECT_EQ(planned(BotCore::Changed(key)).find("Pull lever#22"), std::string::npos) << planned(BotCore::Changed(key));
    view.SetTrue(BotCore::HasRing());
    const std::string text = "Pull lever#22 and blow up what goes;";
    EXPECT_EQ(planned(BotCore::SwitchIs(44, 1)), text);
    const BotCore::PullLever pull(BotCore::Who::Abe(), starts, view.RingTargets(), true);
    const BotCore::Lines lines = pull.InputToPerform(view);
    ASSERT_GT(lines.size(), 1u);
    s32 waited = 0;
    for (const BotCore::Line& line : lines)
    {
        const auto wait = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHold; });
        ASSERT_NE(wait, line.end());
        EXPECT_EQ((wait - 1)->mFact, BotCore::SwitchIs(44, 1)); // (the switch is turned first)
        EXPECT_GT(wait->mFrames, waited);
        waited = wait->mFrames;
        EXPECT_EQ((wait + 1)->mBits, static_cast<u32>(Btn::eChant));
        EXPECT_TRUE(std::any_of(wait, line.end(), [](const BotCore::Step& step) { return step.mFact == BotCore::Dead(6010); }));
    }
}

// A lever that lets the Slogs of a kennel out is pulled facing the kennel by a Slig he holds. The Slig that pulls it fires that way until no more come, and is asked to pull it alone after
// that; Abe only pulls it
TEST(BotCoreCrew, ASligThatOpensAKennelFiresAtItUntilNoMoreSlogsCome)
{
    NavGraph map;
    map.Build(TwoFloors());
    Bot::World world;
    Bot::Entity lever = MakeEntity(Bot::EntityKind::eLever, 1, 400, 240, 460, 260);
    lever.mSwitch = 20;
    world.mEntities = {lever};
    world.mSlogSpawners.push_back({300, 260, 20, 12});
    world.mSlogSpawnersSpent.push_back(false);
    const Bot::AbeState abe;
    const auto turned = [](const BotCore::Lever& of) { return std::count_if(of.mStands.begin(), of.mStands.end(), [](const BotCore::Lever::Stand& stand) { return !stand.mFaceLeft; }); };
    const BotCore::WorldView alone(world, abe, map); // (with nobody held it is Abe's to pull, from either side)
    ASSERT_EQ(alone.Levers().size(), 1u);
    EXPECT_GT(turned(alone.Levers()[0]), 0);
    Bot::SligAt held;
    held.mId = 5;
    held.mX = 500;
    held.mY = 260;
    held.mPossessed = true;
    world.mSligs.push_back(held);
    BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Levers().size(), 1u);
    const BotCore::Lever& its = view.Levers()[0];
    EXPECT_EQ(its.mKennelX, 300);
    ASSERT_FALSE(its.mStands.empty());
    for (const BotCore::Lever::Stand& stand : its.mStands)
    {
        EXPECT_TRUE(stand.mFaceLeft);
    }
    const auto fires = [](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil && step.mFact == BotCore::KennelsSpent(); }); };
    const BotCore::Lines sligs = BotCore::PullLever(BotCore::Who::Slig(5), its).InputToPerform(view);
    ASSERT_EQ(sligs.size(), 2u);
    EXPECT_TRUE(fires(sligs[0]));
    EXPECT_FALSE(fires(sligs[1]));
    const BotCore::Lines abes = BotCore::PullLever(BotCore::Who::Abe(), its).InputToPerform(view);
    ASSERT_EQ(abes.size(), 1u);
    EXPECT_FALSE(fires(abes[0]));
    // (no more come once it is spent and none is about)
    world.mSwitches[20] = 1;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::KennelsSpent()));
    world.mSlogSpawnersSpent[0] = true;
    world.mSlogs.push_back({});
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::KennelsSpent()));
    world.mSlogs.clear();
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::KennelsSpent()));
}
