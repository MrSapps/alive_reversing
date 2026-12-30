#include "BotTestsShared.hpp"
#include "Bot/Actions/Paramites/KnockDown.hpp"
#include "Bot/Actions/Use/PullLever.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Actions/Use/Go.hpp"
#include "Bot/Actions/Items/TakeThrowable.hpp"
#include "Bot/Moves/BesideIt.hpp"
#include "Bot/Actions/Items/Throw.hpp"
#include "Bot/Planner/Plan.hpp"
#include "Bot/World/ThrowFacts.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/WorldViewPlaces.hpp"
#include "Bot/World/AbeState.hpp"
#include "Bot/World/GameView.hpp"
#include "Bot/World/World.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include "Collisions.hpp"

// Throwing (Bot/Actions/Items/TakeThrowable, Throw): what is offered, in which order it is planned, and what the lines hold.

namespace
{
using BotCore::Thrown;
using BotCore::Throwing;

BotCore::Target Bomb(u32 id)
{
    BotCore::Target target;
    target.mId = id;
    target.mStopKey = id + 1;
    return target;
}

std::string PlanFor(const BotCore::WorldView& view, const BotCore::Fact& goal)
{
    BotCore::PossibleActions offers;
    BotCore::FindAll(view, offers);
    const Bot::Goap::Plan plan = BotCore::Plan().Make(view, {goal}, offers, {});
    std::string text;
    for (const s32 step : plan.mSteps)
    {
        text += offers.All()[static_cast<std::size_t>(step)]->Text() + ";";
    }
    return text;
}

// A floor of cells he walks along, over the part of Oddysee's screen that has floor (256 to 624 of its 1024)
Bot::NavInput Floor()
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(256, 100, 624, 100, 0));
    return in;
}
} // namespace

TEST(BotCoreThrow, ABombIsBlownUpWithWhatTheMachineGives)
{
    Bot::NavGraph map;
    BotCore::WorldView view(map);
    view.Add(BotCore::Giver{2004, {}});
    view.Add(Bomb(4001));
    view.Refresh();
    EXPECT_EQ(PlanFor(view, BotCore::Dead(4001)), "Go to place 8#2004;Take what machine#2004 gives;Go to place 9#4001;Throw at bomb#4001;");
}

TEST(BotCoreThrow, WithOneOnHimTheMachineIsNotAskedAndGivesNone)
{
    Bot::NavGraph map;
    BotCore::WorldView view(map);
    view.Add(BotCore::Giver{2004, {}});
    view.Add(Bomb(4001));
    view.SetTrue(Thrown(Throwing::eCarries));
    view.SetTrue(Thrown(Throwing::eGiven));
    view.Refresh();
    EXPECT_EQ(PlanFor(view, BotCore::Dead(4001)), "Go to place 9#4001;Throw at bomb#4001;");
}

// The last one is gone with the throw: for a second bomb he goes back to the machine
TEST(BotCoreThrow, TwoBombsWithOneInHandNeedTheMachineInBetween)
{
    Bot::NavGraph map;
    BotCore::WorldView view(map);
    view.Add(BotCore::Giver{2004, {}});
    view.Add(Bomb(4001));
    view.SetTrue(Thrown(Throwing::eCarries));
    view.SetTrue(Thrown(Throwing::eGiven));
    view.Refresh();
    const BotCore::Throw last(Bomb(4001), true);
    const BotCore::Throw notLast(Bomb(4001), false);
    const BotCore::Facts after = last.ExpectedResult();
    EXPECT_NE(std::find(after.begin(), after.end(), Thrown(Throwing::eCarries, false)), after.end());
    EXPECT_NE(std::find(after.begin(), after.end(), Thrown(Throwing::eGiven, false)), after.end());
    EXPECT_EQ(notLast.ExpectedResult().size(), 2u); // (dead, and changed as a stopper: he has more)
    const BotCore::TakeThrowable take(view.Givers()[0]);
    const BotCore::Facts needs = take.Preconditions();
    EXPECT_FALSE(view.AreTrue(needs)); // the machine gives none while he has one
    // (with none on him and one still out, a meal or a fuse, it is asked: the line waits for that to be gone)
    BotCore::WorldView thrown(map);
    thrown.Add(BotCore::Giver{2004, {}});
    thrown.SetTrue(Thrown(Throwing::eGiven));
    thrown.Refresh();
    const BotCore::Facts need = BotCore::TakeThrowable(thrown.Givers()[0]).Preconditions();
    EXPECT_NE(std::find(need.begin(), need.end(), Thrown(Throwing::eCarries, false)), need.end());
    EXPECT_EQ(std::find(need.begin(), need.end(), Thrown(Throwing::eGiven, false)), need.end());
}

// He has one and is to have three: the machine gives none to who has some, so that one is thrown away first. With none on him he just takes them
TEST(BotCoreThrow, WhoHasTooFewThrowsThemAwayBeforeTheMachineGivesMore)
{
    Bot::NavGraph map;
    map.Build(Floor());
    for (const bool hasOne : {true, false})
    {
        BotCore::WorldView view(map);
        view.Add(BotCore::Giver{2004, {map.NodeAt(300, 100, false)}, false, false, {}, -1, 9});
        view.SetTrue(Thrown(Throwing::eCarries, hasOne));
        view.SetTrue(Thrown(Throwing::eGiven, hasOne));
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(300, 100, false)));
        view.Refresh();
        BotCore::PossibleActions offers;
        BotCore::FindAll(view, offers);
        offers.Add<BotCore::ThrowAway>(1, 2004);
        const Bot::Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::CarriesSoMany(3)}, offers, {});
        ASSERT_TRUE(plan.mFound);
        ASSERT_EQ(plan.mSteps.size(), hasOne ? 2u : 1u);
        EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[0])]->Text(), hasOne ? "Throw away what he has at giver#2004" : "Take what machine#2004 gives");
        const Bot::Goap::Plan tooMany = BotCore::Plan().Make(view, {BotCore::CarriesSoMany(10)}, offers, {});
        EXPECT_FALSE(tooMany.mFound);
        const BotCore::Lines lines = BotCore::ThrowAway(2, 2004).InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        const auto thrown = std::count_if(lines[0].begin(), lines[0].end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil; });
        EXPECT_EQ(thrown, 2);
        // (the blast of the first knocks him down: the second begins from where he stands and is up again)
        const auto back = std::count_if(lines[0].begin(), lines[0].end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eMoveTo; });
        EXPECT_EQ(back, 2);
    }
}

// The one he has is not given up before he is where he gets more: the way to the machine may be shut
TEST(BotCoreThrow, HeGoesToTheMachineBeforeHeThrowsAwayWhatHeHas)
{
    Bot::NavGraph map;
    map.Build(Floor());
    BotCore::WorldView view(map);
    view.Add(BotCore::Giver{2004, {map.NodeAt(300, 100, false)}, false, false, {}, -1, 3});
    view.SetTrue(Thrown(Throwing::eCarries));
    view.SetTrue(Thrown(Throwing::eGiven));
    view.PretendAt(BotCore::Who::Abe(), map.NodeAt(200, 100, false));
    view.Refresh();
    BotCore::PossibleActions offers;
    BotCore::FindAll(view, offers);
    offers.Add<BotCore::ThrowAway>(1, 2004);
    const Bot::Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::CarriesSoMany(2)}, offers, {});
    ASSERT_TRUE(plan.mFound);
    ASSERT_EQ(plan.mSteps.size(), 3u);
    EXPECT_NE(offers.All()[static_cast<std::size_t>(plan.mSteps[0])]->Text().find("Go to place"), std::string::npos);
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[1])]->Text(), "Throw away what he has at giver#2004");
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[2])]->Text(), "Take what machine#2004 gives");
}

// What stopped a line is done away with by a throw at it: the bomb's never is the throw's change
TEST(BotCoreThrow, AThrowChangesTheStopperTheBombIsKnownBy)
{
    const BotCore::Facts changes = BotCore::Throw(Bomb(4001), true).ExpectedResult();
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Changed(4002)), changes.end());
}

// The key is down from the first turn until he is in the throw itself: let go of before that, the game takes it back
TEST(BotCoreThrow, EveryLineHoldsTheKeyUntilHeLetsGoAndEndsWhenNothingIsInTheAir)
{
    Bot::NavGraph map;
    map.Build(Floor());
    BotCore::WorldView view(map);
    BotCore::Target bomb = Bomb(4001);
    bomb.mX = 600;
    bomb.mY = 100;
    view.Add(BotCore::Giver{2004, {}});
    view.Add(bomb);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(440, 100, false)));
    view.Refresh();
    const BotCore::Lines lines = BotCore::Throw(bomb, true).InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    std::set<u32> aims;
    std::set<BotCore::Cell> cells;
    for (const BotCore::Line& line : lines)
    {
        bool found = false;
        bool quiet = false;
        for (std::size_t i = 0; i < line.size(); i++)
        {
            if (line[i].mKind == BotCore::Step::Kind::eMoveTo)
            {
                cells.insert(line[i].mCell);
            }
            if (line[i].mKind == BotCore::Step::Kind::eHoldUntil)
            {
                found = true;
                ASSERT_GT(i, 0u);
                EXPECT_EQ(line[i - 1].mKind, BotCore::Step::Kind::eHold);
                EXPECT_EQ(line[i - 1].mBits, static_cast<u32>(Bot::Btn::eThrow));
                EXPECT_NE(line[i].mBits & Bot::Btn::eThrow, 0u);
                EXPECT_EQ(line[i].mFact, Thrown(Throwing::eLetsGo));
                aims.insert(line[i].mBits & ~static_cast<u32>(Bot::Btn::eThrow));
            }
            quiet = quiet || (line[i].mKind == BotCore::Step::Kind::eUntil && line[i].mFact == Thrown(Throwing::eBusy, false));
        }
        EXPECT_TRUE(found);
        EXPECT_TRUE(quiet);
    }
    EXPECT_EQ(aims.size(), 4u); // ahead, back, up, down
    EXPECT_GT(cells.size(), 2u); // from other cells of his floor too
    // With no object of it in the game nothing hits it: only his own cell is asked, and no burning in his hand
    bomb.mLive = false;
    EXPECT_EQ(BotCore::Throw(bomb, true).InputToPerform(view).size(), 5u);
}

// A floor of two cells is asked from both: of every other cell alone the second was never asked, and the floor was a no (Bonewerkz' path 4: under the ledge of a mine the
// throw that hits it goes up from the cell beside the one he had come down on)
TEST(BotCoreThrow, AFloorIsAskedToItsLastCell)
{
    Bot::NavInput in = Floor();
    in.mLines[0] = Line(250, 100, 300, 100, 0);
    Bot::NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Target bomb = Bomb(4001);
    bomb.mX = 600;
    bomb.mY = 60;
    view.Add(bomb);
    const BotCore::Cell here = map.NodeAt(262, 100, false);
    ASSERT_GE(here, 0);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    view.Refresh();
    ASSERT_EQ(BotCore::Throw::CellsOfHisFloor(view, 7).size(), 2u);
    std::set<BotCore::Cell> cells;
    for (const BotCore::Line& line : BotCore::Throw(bomb, true).InputToPerform(view))
    {
        std::for_each(line.begin(), line.end(), [&cells](const BotCore::Step& step) { step.mKind == BotCore::Step::Kind::eMoveTo ? void(cells.insert(step.mCell)) : void(); });
    }
    EXPECT_EQ(cells.size(), 1u); // (the other one: his own needs no walk)
}

// What the world has: a mine there is a target and not dead, one blown up is dead and no target; nothing is offered where nothing gives a grenade
TEST(BotCoreThrow, TheViewListsTheBombsAndTheMachine)
{
    Bot::NavGraph map;
    map.Build(Floor());
    const Bot::AbeState abe;
    relive::Path_BoomMachine machineTlv;
    machineTlv.mTlvType = ReliveTypes::eBoomMachine;
    relive::Path_Mine mineTlv;
    mineTlv.mTlvType = ReliveTypes::eMine;
    Bot::World world;
    Bot::Entity mine;
    mine.mKind = Bot::EntityKind::eMine;
    mine.mId = 4001;
    mine.mX1 = 580;
    mine.mX2 = 600;
    mine.mY1 = 80;
    mine.mY2 = 100;
    Bot::Entity gone = mine;
    gone.mId = 4002;
    gone.mGone = true;
    world.mEntities = {mine, gone};
    world.mTlvs = {&mineTlv, &mineTlv};
    {
        const BotCore::WorldView view(world, abe, map);
        EXPECT_TRUE(view.Targets().empty());
        EXPECT_FALSE(view.IsTrue(BotCore::Dead(4001)));
        EXPECT_TRUE(view.IsTrue(BotCore::Dead(4002)));
        EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(4001)));
        EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(4002)));
    }
    Bot::Entity machine;
    machine.mKind = Bot::EntityKind::eRockSack;
    machine.mId = 2004;
    machine.mX1 = 340;
    machine.mX2 = 390;
    machine.mY1 = 60;
    machine.mY2 = 110;
    world.mEntities.push_back(machine);
    world.mTlvs.push_back(&machineTlv);
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Givers().size(), 1u);
    EXPECT_FALSE(view.Givers()[0].mStands.empty());
    ASSERT_EQ(view.Targets().size(), 1u);
    EXPECT_EQ(view.Targets()[0].mId, 4001u);
    EXPECT_FALSE(view.CellsOf({BotCore::PlaceKind::eThrowFrom, 4001}).empty());
    // (two places that share cells: the plan counts him as still in the one when he goes into the other, until the game has shown that no way does both)
    const BotCore::Place from{BotCore::PlaceKind::eThrowFrom, 4001};
    const BotCore::Place giver{BotCore::PlaceKind::eGiver, 2004};
    const auto apart = [&]() {
        const std::vector<BotCore::Place> places = view.PlacesApartFrom(giver);
        return std::any_of(places.begin(), places.end(), [&from](const BotCore::Place& p) { return p.mKind == from.mKind && p.mId == from.mId; });
    };
    ASSERT_TRUE(view.Shares(giver, from));
    EXPECT_FALSE(apart());
    view.SetApart({{giver, from}});
    EXPECT_TRUE(apart());
    EXPECT_TRUE(view.Conflict().empty());
}

// A sack that hangs over a mine (Exoddus' Mines, Tunnel 4): he can not jump up at it from the mine's cell, and the jumps over the mine along that floor pass
// through it: they are ways to take what it gives, their take-offs are stands. With no mine under it a jump from a floor that far below is none
TEST(BotCoreThrow, ASackOverAMineIsTakenByTheJumpsOverTheMine)
{
    for (const bool mined : {false, true})
    {
        Bot::NavInput in = Floor();
        if (mined)
        {
            Bot::NavFeature mine;
            mine.mKind = Bot::FeatureKind::eHazard;
            mine.mX1 = 425;
            mine.mY1 = 80;
            mine.mX2 = 449;
            mine.mY2 = 104;
            in.mFeatures.push_back(mine);
        }
        Bot::NavGraph map;
        map.Build(in);
        relive::Path_RockSack sackTlv;
        sackTlv.mTlvType = ReliveTypes::eRockSack;
        Bot::World world;
        Bot::Entity sack;
        sack.mKind = Bot::EntityKind::eRockSack;
        sack.mId = 2004;
        sack.mX1 = 425;
        sack.mX2 = 449;
        sack.mY1 = 0;
        sack.mY2 = 24;
        world.mEntities.push_back(sack);
        world.mTlvs.push_back(&sackTlv);
        const BotCore::WorldView view(world, Bot::AbeState(), map);
        ASSERT_EQ(view.Givers().size(), 1u);
        const BotCore::Giver& giver = view.Givers()[0];
        EXPECT_EQ(giver.mThrough.empty(), !mined);
        for (const s32 edge : giver.mThrough)
        {
            const Bot::NavEdge& over = map.Edges()[static_cast<std::size_t>(edge)];
            const s32 fromX = map.Nodes()[static_cast<std::size_t>(over.mFrom)].mX;
            const s32 toX = map.Nodes()[static_cast<std::size_t>(over.mTo)].mX;
            EXPECT_TRUE(std::min(fromX, toX) < 437 && std::max(fromX, toX) > 437);
            EXPECT_NE(std::find(giver.mStands.begin(), giver.mStands.end(), over.mFrom), giver.mStands.end());
        }
    }
}

// A flying bomb goes off by what is thrown at it, as a mine does (the game's VTakeDamage of each): he who carries something has it to throw at
TEST(BotCoreThrow, AFlyingBombIsSomethingToThrowAt)
{
    Bot::NavGraph map;
    map.Build(Floor());
    const Bot::AbeState abe;
    Bot::Entity bomb;
    bomb.mKind = Bot::EntityKind::eMovingBomb;
    bomb.mId = 1008;
    bomb.mX1 = 480;
    bomb.mX2 = 500;
    bomb.mY1 = 80;
    bomb.mY2 = 100;
    EXPECT_TRUE(BotCore::CanBeBlownUp(bomb));
    Bot::World world;
    world.mEntities = {bomb};
    world.mTlvs = {nullptr};
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(1008)));
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(1008)));
}

// What a timer turns when a lever has started it hangs on that lever too: the lever's switch goes into the timer, the thing has the timer's
TEST(BotCoreLever, WhatATimerTurnsHangsOnTheLeverThatStartsIt)
{
    Bot::NavGraph map;
    map.Build(Floor());
    Bot::Entity timer;
    timer.mKind = Bot::EntityKind::eSwitchLogic;
    timer.mHoldOnly = true;
    timer.mInputs[0] = 5;
    timer.mSwitch = 7;
    Bot::Entity wall;
    wall.mKind = Bot::EntityKind::eDrill;
    wall.mGuid = Guid::NewGuid();
    wall.mSwitch = 7;
    Bot::Entity other = wall;
    other.mGuid = Guid::NewGuid();
    other.mSwitch = 8;
    Bot::World world;
    world.mEntities = {timer, wall, other};
    const std::vector<u32> hangs = BotCore::HangingOn(world, map, 5);
    EXPECT_NE(std::find(hangs.begin(), hangs.end(), BotCore::NumberOfGuid(wall.mGuid)), hangs.end());
    EXPECT_EQ(std::find(hangs.begin(), hangs.end(), BotCore::NumberOfGuid(other.mGuid)), hangs.end());
    EXPECT_EQ(BotCore::HangingOn(world, map, 5), BotCore::HangingOn(world, map, 7));
}

// A saw that goes by itself takes its pace from its switch (the Rupture Farms' path 15): the lever changes it, and what it stopped is asked again once it is pulled
TEST(BotCoreView, ASawThatGoesByItselfHangsOnTheLeverThatChangesItsPace)
{
    using Saw = relive::Path_MeatSaw;
    Saw saw;
    saw.mSwitchId = 39;
    saw.mType = Saw::Type::eAutomatic;
    EXPECT_EQ(Bot::GameView::SwitchOfSawThatGoes(saw), 39);
    saw.mType = Saw::Type::eAutomaticPersistOffscreen; // (this one never asks for it)
    EXPECT_EQ(Bot::GameView::SwitchOfSawThatGoes(saw), 0);
    saw.mType = Saw::Type::eAutomatic;
    saw.mSwitchId = 1; // (a constant of the game)
    EXPECT_EQ(Bot::GameView::SwitchOfSawThatGoes(saw), 0);

    Bot::NavInput in = Floor();
    Bot::NavFeature sweep;
    sweep.mKind = Bot::FeatureKind::eSweep;
    sweep.mGuid = Guid::NewGuid();
    sweep.mSwitch = 39;
    in.mFeatures.push_back(sweep);
    Bot::NavGraph map;
    map.Build(in);
    const u32 thing = BotCore::NumberOfGuid(sweep.mGuid);
    BotCore::Lever lever;
    lever.mId = 9;
    lever.mSwitch = 39;
    const Bot::World world;
    lever.mHangs = BotCore::HangingOn(world, map, 39);
    ASSERT_EQ(lever.mHangs, std::vector<u32>{thing});
    const BotCore::Facts changes = BotCore::PullLever(BotCore::Who::Abe(), lever, {}, false).ExpectedResult();
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Changed(thing)), changes.end());
    const Bot::AbeState abe;
    const BotCore::WorldView view(world, abe, map);
    EXPECT_EQ(view.SwitchOfThing(thing), 39);
}

// A saw on switch 14, a lever that turns 14, and one that turns 12, which a timer hands on to 14: whichever is noted last, the saw is told by 14
TEST(BotCoreView, AThingIsToldByItsOwnSwitchWhenALeverTurnsIt)
{
    Bot::NavInput in = Floor();
    Bot::NavFeature saw;
    saw.mKind = Bot::FeatureKind::eSweep;
    saw.mGuid = Guid::NewGuid();
    saw.mSwitch = 14;
    in.mFeatures.push_back(saw);
    Bot::NavGraph map;
    map.Build(in);
    Bot::Entity timer;
    timer.mKind = Bot::EntityKind::eSwitchLogic;
    timer.mHoldOnly = true;
    timer.mInputs[0] = 12;
    timer.mSwitch = 14;
    Bot::Entity own;
    own.mKind = Bot::EntityKind::eLever;
    own.mId = 1;
    own.mGuid = Guid::NewGuid();
    own.mSwitch = 14;
    Bot::Entity other = own;
    other.mId = 2;
    other.mGuid = Guid::NewGuid();
    other.mSwitch = 12;
    const Bot::AbeState abe;
    Bot::World world;
    world.mEntities = {timer, own, other};
    EXPECT_EQ(BotCore::WorldView(world, abe, map).SwitchOfThing(BotCore::NumberOfGuid(saw.mGuid)), 14);
    world.mEntities = {timer, other, own};
    EXPECT_EQ(BotCore::WorldView(world, abe, map).SwitchOfThing(BotCore::NumberOfGuid(saw.mGuid)), 14);
    world.mEntities = {timer, other}; // (no lever turns 14 itself: as before, by the lever's)
    EXPECT_EQ(BotCore::WorldView(world, abe, map).SwitchOfThing(BotCore::NumberOfGuid(saw.mGuid)), 12);
}

// Two bombs side by side: the cell the first lies in is nowhere to stand while it blinks; once it is off, it is a stand to turn the second off from
TEST(BotCoreDefuse, TheCellOfABombThatIsOffIsAStandForTheNextBomb)
{
    Bot::NavInput in = Floor();
    relive::Path_UXB tlvs[2];
    Bot::World world;
    for (int i = 0; i < 2; i++)
    {
        Bot::NavFeature there = Feature(Bot::FeatureKind::eHazard, 475 + 25 * i, 80, 499 + 25 * i, 104);
        there.mSwitch = Bot::World::HazardSwitch(static_cast<u32>(6001 + i));
        in.mFeatures.push_back(there);
        Bot::Entity uxb = MakeEntity(Bot::EntityKind::eUxb, static_cast<u32>(6001 + i), 475 + 25 * i, 80, 499 + 25 * i, 100);
        uxb.mSwitch = there.mSwitch;
        world.mEntities.push_back(uxb);
        tlvs[i].mTlvType = ReliveTypes::eUXB;
        world.mTlvs.push_back(&tlvs[i]);
    }
    Bot::NavGraph map;
    map.Build(in);
    const Bot::AbeState abe;
    const auto standsInTheFirst = [&map](const BotCore::WorldView& view) {
        const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eBesideBomb, 6002});
        return std::any_of(cells.begin(), cells.end(), [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mClear == 0; });
    };
    const bool hasCell = std::any_of(map.Nodes().begin(), map.Nodes().end(), [](const Bot::NavNode& n) { return n.mHazard && n.mClear == 0; });
    ASSERT_TRUE(hasCell);
    EXPECT_FALSE(standsInTheFirst(BotCore::WorldView(world, abe, map)));
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(standsInTheFirst(BotCore::WorldView(world, abe, map)));
}

// A blinking bomb is turned off by hand from beside it, with nothing to throw; one that is off is offered no more
TEST(BotCoreDefuse, ABlinkingBombIsTurnedOffFromBesideIt)
{
    Bot::NavGraph map;
    map.Build(Floor());
    const Bot::AbeState abe;
    relive::Path_UXB uxbTlv;
    uxbTlv.mTlvType = ReliveTypes::eUXB;
    Bot::Entity uxb;
    uxb.mKind = Bot::EntityKind::eUxb;
    uxb.mId = 6001;
    uxb.mX1 = 480;
    uxb.mX2 = 500;
    uxb.mY1 = 80;
    uxb.mY2 = 100;
    Bot::World world;
    world.mEntities = {uxb};
    world.mTlvs = {&uxbTlv};
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Bombs().size(), 1u);
    const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eBesideBomb, 6001});
    EXPECT_FALSE(cells.empty());
    for (const BotCore::Cell cell : cells)
    {
        EXPECT_LE(std::abs(map.Nodes()[static_cast<std::size_t>(cell)].mX - 490), 60);
    }
    EXPECT_EQ(PlanFor(view, BotCore::Dead(6001)), "Go to place 12#6001;Defuse bomb#6001;");
    // Off it can hurt nobody: he can turn it on. Blown up it is no bomb any more
    world.mEntities[0].mGone = true;
    const BotCore::WorldView off(world, abe, map);
    ASSERT_EQ(off.Bombs().size(), 1u);
    EXPECT_FALSE(off.Bombs()[0].mOn);
    uxbTlv.mTlvFlags.Set(relive::eBit2_Destroyed);
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).Bombs().empty());
}

// While he pulls himself up the up key has done its work (ComesUpOn), but he does not stand there yet (OnFloorOf)
TEST(BotCoreView, PullingHimselfUpIsNotStandingYet)
{
    Bot::NavGraph map;
    map.Build(Floor());
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mX = 490;
    abe.mY = 100;
    abe.mOnGround = true;
    abe.mPullsUp = true;
    const BotCore::Cell cell = map.NodeAt(490, 100, false);
    ASSERT_GE(cell, 0);
    EXPECT_TRUE(BotCore::WorldView::Live(Bot::World(), abe, map, BotCore::ComesUpOn(cell)));
    EXPECT_FALSE(BotCore::WorldView::Live(Bot::World(), abe, map, BotCore::OnFloorOf(cell)));
    abe.mPullsUp = false;
    EXPECT_TRUE(BotCore::WorldView::Live(Bot::World(), abe, map, BotCore::OnFloorOf(cell)));
    // (letting himself down to hang he stands there no more: nothing is planned from his feet then)
    abe.mLetsDown = true;
    EXPECT_FALSE(BotCore::WorldView::Live(Bot::World(), abe, map, BotCore::OnFloorOf(cell)));
    EXPECT_LT(BotCore::WorldView(Bot::World(), abe, map).CellOf(BotCore::Who::Abe()), 0);
}

// Standing still a step beyond the last cell of a floor (a screen's edge) he is in that cell for the plan, so that there is one; walking there he is in none
TEST(BotCoreView, AStepBeyondTheLastCellIsThatCellForThePlan)
{
    Bot::NavGraph map;
    map.Build(Floor());
    s32 last = 0;
    for (const Bot::NavNode& node : map.Nodes())
    {
        last = std::max(last, node.mX);
    }
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mX = last + Bot::NavGraph::GridStep(false);
    abe.mY = 100;
    abe.mOnGround = true;
    abe.mMove = Bot::Move::eIdle;
    EXPECT_EQ(BotCore::WorldView(Bot::World(), abe, map).CellOf(BotCore::Who::Abe()), map.NodeAt(last, 100, false));
    abe.mMove = Bot::Move::eWalk;
    EXPECT_LT(BotCore::WorldView(Bot::World(), abe, map).CellOf(BotCore::Who::Abe()), 0);
}

// Hung from a ledge he is in the cell above it by his place, but he does not stand there: a step that ends with "he stands in the cell" goes on until he is up.
// The plan counts him as being there, hanging: what he does next begins by pulling himself up
TEST(BotCoreView, HangingFromALedgeIsNotStandingInItsCell)
{
    Bot::NavGraph map;
    map.Build(Floor());
    const Bot::World world;
    const BotCore::Cell cell = map.NodeAt(440, 100, false);
    ASSERT_GE(cell, 0);
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true; // (the game keeps the ledge's line)
    abe.mX = 440;
    abe.mY = 100;
    abe.mMove = Bot::Move::eHang;
    const BotCore::Fact stands = BotCore::At(BotCore::Who::Abe(), cell);
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, stands));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::HangsBy(cell)));
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).IsTrue(stands));
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).Hangs());
    abe.mMove = Bot::Move::eIdle;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, stands));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::HangsBy(cell)));
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).IsTrue(stands));
    EXPECT_FALSE(BotCore::WorldView(world, abe, map).Hangs());
}

// In the air he is in no cell: what the log says of it is the same in every play (it read the map's cell -1, whatever lay in memory there)
TEST(BotCoreGo, WithNoCellUnderHimTheLogSaysSo)
{
    Bot::NavGraph map;
    map.Build(Floor());
    BotCore::WorldView view(map);
    view.Add(BotCore::Giver{2004, {1}});
    view.Refresh();
    const std::string why = BotCore::Go(BotCore::Who::Abe(), {BotCore::PlaceKind::eGiver, 2004}).WhyNoLine(view);
    EXPECT_NE(why.find("he is in no cell of the map"), std::string::npos) << why;
}

// The claw that watches for a chant is a target and gone for good once it is hit; the orb that is made again with its screen is none
TEST(BotCoreThrow, AClawIsGoneForGoodAndAnOrbOnlyWhileHeStaysOnItsScreen)
{
    Bot::NavGraph map;
    map.Build(Floor());
    const Bot::AbeState abe;
    relive::Path_BoomMachine machineTlv;
    machineTlv.mTlvType = ReliveTypes::eBoomMachine;
    Bot::Entity machine;
    machine.mKind = Bot::EntityKind::eRockSack;
    machine.mId = 17003;
    Bot::Entity claw;
    claw.mKind = Bot::EntityKind::eSecurityOrb;
    claw.mId = 17015;
    claw.mInputs[1] = 1;
    Bot::Entity orb = claw;
    orb.mId = 17016;
    orb.mInputs[1] = 0;
    orb.mCamera = 5; // (he is on another screen: it is there, or will be)
    Bot::World world;
    world.mEntities = {machine, claw, orb};
    world.mTlvs = {&machineTlv, &machineTlv, &machineTlv};
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Targets().size(), 2u);
    EXPECT_EQ(view.Targets()[0].mId, 17015u);
    EXPECT_TRUE(view.Targets()[1].mHere);
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(17015)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(17016)));
    world.mEntities[1].mGone = true;
    world.mEntities[2].mCamera = 0; // (he is on its screen and the game has no object of it: blown up)
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(17015)));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(17016)));
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).Targets().empty());
}

// A sack of honey over what his beast eats: hit it falls, the bees drive the beast off, and the way on that the honey was the end of is asked again
TEST(BotCoreThrow, ASackOfHoneyIsThrownAtUntilItIsDown)
{
    Bot::NavGraph map;
    map.Build(Floor());
    const Bot::AbeState abe;
    relive::Path_BoomMachine machineTlv;
    machineTlv.mTlvType = ReliveTypes::eBoomMachine;
    Bot::Entity machine;
    machine.mKind = Bot::EntityKind::eRockSack;
    machine.mId = 17003;
    Bot::Entity honey;
    honey.mKind = Bot::EntityKind::eHoneySack;
    honey.mId = 4003;
    honey.mGuid = Guid::FromTlvId(Guid::FromString("{40-0-0-0}"));
    Bot::World world;
    Bot::Entity drips = honey; // (what it drips on, and what the beast eats)
    drips.mKind = Bot::EntityKind::eHoney;
    drips.mId = 4004;
    drips.mGuid = Guid::FromTlvId(Guid::FromString("{41-0-0-0}"));
    world.mEntities = {machine, honey, drips};
    world.mTlvs = {&machineTlv, &machineTlv, &machineTlv};
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Targets().size(), 1u);
    EXPECT_TRUE(view.Targets()[0].mFalls);
    const BotCore::Throw at(view.Targets()[0], true);
    const BotCore::Facts changes = at.ExpectedResult();
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Changed(BotCore::NumberOfGuid(drips.mGuid))), changes.end()); // (what the never of the ride names)
    EXPECT_EQ(at.Text(), "Throw at honey sack#4003");
    // (and from its bees he runs to where the floor goes on on another screen)
    Bot::NavInput far = Floor();
    far.mLines[0] = Line(256, 100, 1648, 100, 0);
    Bot::NavGraph longer;
    longer.Build(far);
    Bot::AbeState stands;
    stands.mValid = true;
    stands.mOnGround = true;
    stands.mMove = Bot::Move::eIdle;
    stands.mX = 600;
    stands.mY = 100;
    const BotCore::WorldView there(world, stands, longer);
    const BotCore::Lines lines = BotCore::Throw(there.Targets()[0], true).InputToPerform(there);
    ASSERT_GT(lines.size(), 1u);
    EXPECT_EQ(lines[0].back().mFact, BotCore::NoBees()); // (standing there is no end of it while they are after him)
    EXPECT_EQ(lines[0][lines[0].size() - 2].mFact, BotCore::Dead(4003));
    EXPECT_TRUE(std::any_of(lines.begin(), lines.end(), [&longer](const BotCore::Line& line) { return line.size() > 3 && line.back().mFact == BotCore::NoBees() && line[line.size() - 3].mKind == BotCore::Step::Kind::eMoveTo && longer.Nodes()[static_cast<std::size_t>(line[line.size() - 3].mCell)].mX > 1024; }));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(4003)));
    // (the beast goes to that honey: it is there first, for the bees to take)
    world.mMount.mLive = true;
    world.mMount.mPath = map.Input().mPath;
    const BotCore::WorldView withIt(world, abe, map);
    ASSERT_EQ(withIt.Targets().size(), 1u);
    const BotCore::Facts needs = BotCore::Throw(withIt.Targets()[0], true).Preconditions();
    EXPECT_NE(std::find(needs.begin(), needs.end(), BotCore::BeastEats()), needs.end());
    world.mMount.mLive = false;
    world.mEntities[1].mGone = true; // (it lies)
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(4003)));
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).Targets().empty());
}

// A sack hangs over him: he jumps up at it, and then takes what lies there as he does by a machine
TEST(BotCoreThrow, ASackIsJumpedAtAMachineHasAButton)
{
    Bot::NavGraph map;
    map.Build(Floor());
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(440, 100, false)));
    for (const bool sack : {false, true})
    {
        const BotCore::Lines lines = BotCore::TakeThrowable(BotCore::Giver{2004, {}, sack}).InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        EXPECT_EQ(lines[0][0].mFact, Thrown(Throwing::eGiven, false)); // (what is out is gone first: it gives nothing before)
        EXPECT_EQ(lines[0][1].mBits, static_cast<u32>(sack ? Bot::Btn::eUp : Bot::Btn::eAction));
        EXPECT_EQ(lines[0][2].mFact, Thrown(Throwing::eLies));
    }
}

// What a machine gave rolled to the end of the floor, where he would climb down and not crouch (Rupture Farms' return, path 8): the last way of taking it goes to the cell beside
// where it lies when the line comes to that, on his side of it, turns him to it and takes it crouched with the action key
TEST(BotCoreThrow, WhatAMachineGaveIsTakenFromBesideWhereItCameToRest)
{
    Bot::NavGraph map;
    map.Build(Floor());
    BotCore::WorldView view(map);
    const BotCore::Cell here = map.NodeAt(440, 100, false);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    const BotCore::Lines lines = BotCore::TakeThrowable(BotCore::Giver{2004, {}, false}).InputToPerform(view);
    ASSERT_GE(lines.size(), 2u);
    const BotCore::Line& last = lines.back();
    ASSERT_EQ(last.size(), 9u);
    EXPECT_EQ(last[3].mKind, BotCore::Step::Kind::eDriven);
    ASSERT_TRUE(last[3].mDrive);
    EXPECT_EQ(last[4].mBits, static_cast<u32>(Bot::Btn::eDown));
    EXPECT_EQ(last[5].mBits, static_cast<u32>(Bot::Btn::eAction));
    EXPECT_EQ(last[6].mFact, Thrown(Throwing::eCarries));
    EXPECT_EQ(last[8].mCell, here);
    for (std::size_t i = 0; i + 1 < lines.size(); i++)
    {
        EXPECT_NE(lines[i][3].mKind, BotCore::Step::Kind::eDriven); // (what was taken before is taken as before)
    }
    const s32 floor = map.Nodes()[static_cast<std::size_t>(here)].mY;
    const auto keysToward = [&map, floor](s32 lies, s32 stands, bool looksLeft, bool there) {
        BotCore::BesideIt beside(map, [lies, floor, there](s32& x, s32& y, bool& half) { x = lies; y = floor; half = false; return there; });
        Bot::AbeState abe;
        abe.mValid = abe.mOnGround = true;
        abe.mMove = Bot::Move::eIdle;
        abe.mX = stands;
        abe.mY = floor;
        abe.mFacingLeft = looksLeft;
        beside.Start(abe);
        u32 bits = 0;
        Bot::PilotStatus status = Bot::PilotStatus::eRunning;
        for (int turn = 0; turn < 10 && status == Bot::PilotStatus::eRunning && bits == 0; turn++) // (until a key is pressed, or it is over)
        {
            status = beside.Step(abe, bits);
        }
        return std::make_pair(status, bits);
    };
    const s32 its = map.Nodes()[static_cast<std::size_t>(map.NodeAt(540, 100, false))].mX;
    const s32 step = Bot::NavGraph::GridStep(false);
    EXPECT_EQ(keysToward(its, its - 3 * step, false, true), std::make_pair(Bot::PilotStatus::eRunning, static_cast<u32>(Bot::Btn::eRight))); // he goes there
    EXPECT_EQ(keysToward(its, its - step, false, true).first, Bot::PilotStatus::eDone); // he is there and looks at it
    EXPECT_EQ(keysToward(its, its - step, true, true), std::make_pair(Bot::PilotStatus::eRunning, static_cast<u32>(Bot::Btn::eRight))); // he turns to it
    EXPECT_EQ(keysToward(its, its - step, false, false).first, Bot::PilotStatus::eFailed); // nothing lies there
}

// The machine stands in the light, a shadow is near and a Slig is on the screen: its button, back into the shadow, a wait, and out again for what it gave. No such way with nobody there to
// see him, nor where there is no shadow
TEST(BotCoreThrow, BetweenTheButtonAndWhatItGaveHeWaitsInTheShadow)
{
    for (const bool dark : {false, true})
    {
        Bot::NavInput in = Floor();
        Bot::NavFeature zone;
        zone.mKind = Bot::FeatureKind::eInvisibleZone;
        zone.mX1 = 480;
        zone.mX2 = 600;
        zone.mY1 = 0;
        zone.mY2 = 110;
        in.mFeatures.insert(in.mFeatures.end(), dark ? 1 : 0, zone);
        Bot::NavGraph map;
        map.Build(in);
        for (const bool watched : {false, true})
        {
            BotCore::WorldView view(map);
            view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(440, 100, false)));
            BotCore::Sligger slig;
            slig.mId = 3;
            slig.mCamera = view.ScreenOfCell(map.NodeAt(300, 100, false));
            watched ? view.Add(slig) : void();
            const BotCore::Lines lines = BotCore::TakeThrowable(BotCore::Giver{2004, {}, false}).InputToPerform(view);
            const auto waits = std::count_if(lines.begin(), lines.end(), [&map](const BotCore::Line& line) { return line.size() == 11 && map.Nodes()[static_cast<std::size_t>(line[2].mCell)].mHiddenStill && line.back().mCell == line[2].mCell; });
            EXPECT_EQ(waits > 1, dark && watched) << dark << watched;
        }
    }
}

// A sack that hangs where he only flies through it: from the cell the map's drop begins in the line is that drop, and what fell is taken on the floor below
TEST(BotCoreThrow, ASackOverAPitIsFlownThrough)
{
    Bot::NavInput in = Floor();
    in.mLines[0].mX2 = 400;
    in.mLines.push_back(Line(256, 200, 624, 200, 0));
    Bot::NavGraph map;
    map.Build(in);
    const auto fall = std::find_if(map.Edges().begin(), map.Edges().end(), [](const Bot::NavEdge& edge) { return edge.mKind == Bot::EdgeKind::eFall; });
    ASSERT_NE(fall, map.Edges().end());
    const s32 edge = static_cast<s32>(fall - map.Edges().begin());
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), fall->mFrom));
    const BotCore::Lines lines = BotCore::TakeThrowable(BotCore::Giver{2004, {fall->mFrom}, true, false, {edge}}).InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines[0][0].mFact, Thrown(Throwing::eGiven, false));
    EXPECT_EQ(lines[0][1].mKind, BotCore::Step::Kind::eEdge);
    EXPECT_EQ(lines[0][1].mEdge, edge);
    EXPECT_EQ(lines[0][2].mFact, Thrown(Throwing::eLies));
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(lines[0][3].mCell)].mY, map.Nodes()[static_cast<std::size_t>(fall->mTo)].mY);
}

// What lies where he can not crouch down anew (he is crouched there already, under a low ceiling) is taken from the cell beside it: crouched,
// turned to it, with the action key (the game takes what lies one cell ahead of a crouched one)
TEST(BotCoreThrow, WhatLiesThereIsAlsoTakenCrouchedFromBesideIt)
{
    Bot::NavGraph map;
    map.Build(Floor());
    BotCore::WorldView view(map);
    const BotCore::Cell at = map.NodeAt(540, 100, false);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), at));
    BotCore::Giver lies{0, {at}, false, true};
    const std::size_t without = BotCore::TakeThrowable(lies).InputToPerform(view).size();
    lies.mAt = at;
    const BotCore::Lines lines = BotCore::TakeThrowable(lies).InputToPerform(view);
    ASSERT_EQ(lines.size(), without + 2); // (from the left of it and from the right)
    for (std::size_t i = without; i < lines.size(); i++)
    {
        const BotCore::Line& line = lines[i];
        ASSERT_EQ(line.size(), 7u);
        EXPECT_NE(line[1].mCell, at);
        EXPECT_EQ(line[2].mKind, BotCore::Step::Kind::eFace);
        EXPECT_EQ(line[2].mLeft, map.Nodes()[static_cast<std::size_t>(at)].mX < map.Nodes()[static_cast<std::size_t>(line[1].mCell)].mX);
        EXPECT_EQ(line[3].mBits, static_cast<u32>(Bot::Btn::eDown));
        EXPECT_EQ(line[4].mBits, static_cast<u32>(Bot::Btn::eAction));
    }
}

// What lies there already is picked up from near it, with no sack and no button; it is out, so no other is asked for
TEST(BotCoreThrow, WhatLiesOnTheFloorIsPickedUp)
{
    Bot::NavGraph map;
    map.Build(Floor());
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(440, 100, false)));
    const BotCore::TakeThrowable pickUp(BotCore::Giver{0, {map.NodeAt(540, 100, false)}, false, true});
    EXPECT_EQ(pickUp.Preconditions()[1], Thrown(Throwing::eGiven, true));
    const BotCore::Lines lines = pickUp.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines[0][0].mFact, Thrown(Throwing::eLies));
}

// Under a low ceiling he crouches already: the key for it does nothing there, and he can throw no other way
TEST(BotCoreThrow, UnderALowCeilingHeThrowsAsHeCrouches)
{
    for (const bool low : {false, true})
    {
        Bot::NavInput in = Floor();
        if (low)
        {
            in.mLines.push_back(Line(256, 60, 624, 60, static_cast<s32>(eLineTypes::eCeiling_3)));
        }
        Bot::NavGraph map;
        map.Build(in);
        const BotCore::Cell here = map.NodeAt(440, 100, false);
        ASSERT_GE(here, 0);
        ASSERT_EQ(map.Nodes()[static_cast<std::size_t>(here)].mLow, low);
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
        BotCore::Target target = Bomb(4001);
        target.mX = 600;
        const BotCore::Lines lines = BotCore::Throw(target, true).InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        const auto crouches = [](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [](const BotCore::Step& s) { return s.mKind == BotCore::Step::Kind::ePress && s.mBits == static_cast<u32>(Bot::Btn::eDown); }); };
        EXPECT_EQ(std::any_of(lines.begin(), lines.end(), crouches), !low);
    }
}

// In a tunnel too low to stand in a throw is asked from the cells beyond its end too, rolled to: he can only aim where he stands (Exoddus' Mines, Tunnel 3)
TEST(BotCoreThrow, FromALowTunnelTheStandingCellsBeyondItAreAskedByARoll)
{
    Bot::NavInput in = Floor();
    in.mLines.push_back(Line(256, 60, 480, 60, static_cast<s32>(eLineTypes::eCeiling_3)));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell here = map.NodeAt(440, 100, false);
    ASSERT_GE(here, 0);
    ASSERT_TRUE(map.Nodes()[static_cast<std::size_t>(here)].mLow);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    const auto stands = [&map](BotCore::Cell cell) { return !map.Nodes()[static_cast<std::size_t>(cell)].mLow; };
    // (the cells he walks to are what they were: his own; the ones a roll away are those he can stand in, and none from a cell he stands in himself)
    EXPECT_EQ(BotCore::Throw::CellsOfHisFloor(view, 7), std::vector<BotCore::Cell>{here});
    const std::vector<BotCore::Cell> cells = BotCore::Throw::CellsOfFloor(view, here, 7, true);
    ASSERT_FALSE(cells.empty());
    EXPECT_TRUE(std::all_of(cells.begin(), cells.end(), stands));
    EXPECT_TRUE(BotCore::Throw::CellsOfFloor(view, cells[0], 7, true).empty());
    BotCore::Target target = Bomb(4001);
    target.mX = 600;
    const BotCore::Lines lines = BotCore::Throw(target, true).InputToPerform(view);
    // (the way out of the tunnel is the map's: a roll, never a run to a cell he can not run to)
    const auto rolls = [&map](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [&map](const BotCore::Step& s) { return (s.mKind == BotCore::Step::Kind::eMoveTo && s.mGait == Bot::Gait::eRoll) || (s.mKind == BotCore::Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(s.mEdge)].mKind == Bot::EdgeKind::eRoll); }); };
    const auto runsFirst = [](const BotCore::Line& line) { return line[0].mKind == BotCore::Step::Kind::eMoveTo && line[0].mGait == Bot::Gait::eRun; };
    const auto aimsUp = [](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [](const BotCore::Step& s) { return s.mKind == BotCore::Step::Kind::eHoldUntil && (s.mBits & Bot::Btn::eUp) != 0; }); };
    EXPECT_TRUE(std::any_of(lines.begin(), lines.end(), [&](const BotCore::Line& line) { return rolls(line) && aimsUp(line); }));
    EXPECT_TRUE(std::none_of(lines.begin(), lines.end(), [&](const BotCore::Line& line) { return rolls(line) && runsFirst(line); }));
    // (and where the roll ends he gets up before he turns to throw, or comes up out of it at a run)
    for (const BotCore::Line& line : lines)
    {
        for (std::size_t i = 0; i + 1 < line.size(); i++)
        {
            const bool rolledToStand = line[i].mKind == BotCore::Step::Kind::eMoveTo && line[i].mGait == Bot::Gait::eRoll && !line[i].mRunsOn && stands(line[i].mCell);
            EXPECT_TRUE(!rolledToStand || (line[i + 1].mKind == BotCore::Step::Kind::ePress && line[i + 1].mBits == static_cast<u32>(Bot::Btn::eUp)));
        }
    }
}

// In a tunnel too low to stand in a crouched throw is asked from the low cells nearer the thing too, rolled to, after all the others: thrown crouched a
// rock comes down a few cells ahead of him (Exoddus' Mines, Tunnel 4: the mine is hit from five and six cells away, from four he dies, from seven it falls short)
TEST(BotCoreThrow, InALowTunnelTheCellsNearerTheThingAreAskedCrouched)
{
    Bot::NavInput in = Floor();
    in.mLines.push_back(Line(256, 60, 624, 60, static_cast<s32>(eLineTypes::eCeiling_3)));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::Cell here = map.NodeAt(440, 100, false);
    ASSERT_GE(here, 0);
    ASSERT_TRUE(map.Nodes()[static_cast<std::size_t>(here)].mLow);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    const s32 x = map.Nodes()[static_cast<std::size_t>(here)].mX;
    const std::vector<BotCore::Cell> right = BotCore::Throw::CrawledTo(view, here, 600, 3);
    ASSERT_EQ(right.size(), 3u);
    for (std::size_t i = 0; i < right.size(); i++)
    {
        EXPECT_TRUE(map.Nodes()[static_cast<std::size_t>(right[i])].mLow);
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(right[i])].mX, x + static_cast<s32>(i + 1) * Bot::NavGraph::GridStep(false));
    }
    const std::vector<BotCore::Cell> left = BotCore::Throw::CrawledTo(view, here, 300, 3);
    ASSERT_FALSE(left.empty());
    EXPECT_LT(map.Nodes()[static_cast<std::size_t>(left[0])].mX, x);
    BotCore::Target target = Bomb(4001);
    target.mX = 600;
    const BotCore::Lines lines = BotCore::Throw(target, true).InputToPerform(view);
    // (his own cell first, as before; the last lines roll nearer and throw crouched: no aim but ahead, and he is not told to get up)
    ASSERT_GE(lines.size(), 2u);
    EXPECT_NE(lines.front()[0].mKind, BotCore::Step::Kind::eMoveTo);
    const BotCore::Line& last = lines.back();
    EXPECT_TRUE((last[0].mKind == BotCore::Step::Kind::eMoveTo && last[0].mGait == Bot::Gait::eRoll) || (last[0].mKind == BotCore::Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(last[0].mEdge)].mKind == Bot::EdgeKind::eRoll));
    EXPECT_TRUE(std::none_of(last.begin(), last.end(), [](const BotCore::Step& s) { return s.mKind == BotCore::Step::Kind::ePress; }));
    // (from a cell he stands in there are none)
    Bot::NavGraph open;
    open.Build(Floor());
    BotCore::WorldView openView(open);
    EXPECT_TRUE(BotCore::Throw::CrawledTo(openView, open.NodeAt(440, 100, false), 600, 3).empty());
}

// A lever is pulled on his feet (Abe::HandleDoAction is asked from the idle stand): a cell with no room to stand is none of its stands
TEST(BotCoreLever, NoStandUnderALowCeiling)
{
    for (const bool low : {false, true})
    {
        Bot::NavInput in = Floor();
        if (low)
        {
            in.mLines.push_back(Line(256, 60, 624, 60, static_cast<s32>(eLineTypes::eCeiling_3)));
        }
        Bot::NavGraph map;
        map.Build(in);
        const Bot::Entity lever = MakeEntity(Bot::EntityKind::eLever, 9, 420, 80, 470, 104);
        EXPECT_EQ(BotCore::LeverStands(map, lever).empty(), low);
    }
}

// What was said no to about a thing that lay on one screen is no word about what lies on another; a no to a giver is of that giver
TEST(BotCoreThrow, ANoToWhatLayThereIsOfItsScreen)
{
    Bot::NavGraph map;
    Bot::NavInput in = Floor();
    in.mLines = {Line(256, 100, 3824, 100, 0)};
    map.Build(in);
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 3500;
    abe.mY = 100;
    relive::Path_BoomMachine machineTlv;
    machineTlv.mTlvType = ReliveTypes::eBoomMachine;
    Bot::Entity far;
    far.mKind = Bot::EntityKind::eRockSack;
    far.mId = 2004;
    far.mX1 = 340;
    far.mX2 = 390;
    far.mY1 = 60;
    far.mY2 = 110;
    Bot::Entity near = far;
    near.mId = 2009;
    near.mX1 = 3340;
    near.mX2 = 3390;
    Bot::World world;
    world.mEntities = {far, near};
    world.mTlvs = {&machineTlv, &machineTlv};
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Givers().size(), 2u);
    EXPECT_TRUE(BotCore::TakeThrowable(BotCore::Giver{0, {}, false, true}).IsOfHisScreen());
    EXPECT_FALSE(BotCore::TakeThrowable(view.Givers()[0]).IsOfHisScreen());
}

// The cells to throw from come in another order for what eats than for what blows up: a bomb is thrown at from its own screen first, meat from the nearest
// cell by the way, which is the farthest from the eater (it comes to the meat, and he is not in its reach yet)
TEST(BotCoreThrow, MeatIsThrownFromTheNearestCellAndABombFromItsOwnScreen)
{
    Bot::NavGraph map;
    Bot::NavInput in = Floor();
    in.mLines = {Line(256, 100, 1960, 100, 0)};
    map.Build(in);
    Bot::AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 1500;
    abe.mY = 100;
    const auto firstCellFor = [&](bool eats) {
        const Bot::World world;
        BotCore::WorldView view(world, abe, map);
        BotCore::Target target = Bomb(4001);
        target.mX = 400;
        target.mY = 100;
        target.mEats = eats;
        view.Add(target);
        view.Refresh();
        const BotCore::Cell first = BotCore::Go(BotCore::Who::Abe(), {BotCore::PlaceKind::eThrowFrom, 4001}).EndCell(view, 0);
        EXPECT_GE(first, 0) << "he is in cell " << view.CellOf(BotCore::Who::Abe()) << ", the place has " << view.CellsOf({BotCore::PlaceKind::eThrowFrom, 4001}).size() << " cells";
        return first < 0 ? -1 : map.Nodes()[static_cast<std::size_t>(first)].mX;
    };
    EXPECT_LT(firstCellFor(false), 1024);
    EXPECT_GT(firstCellFor(true), 1024);
}

// What a hunter does is one fact with several values: no two of them may be the same one
TEST(BotCoreFacts, WhatAHunterDoesHasAValueOfItsOwnForEach)
{
    const std::vector<BotCore::Fact> all = {BotCore::Hunts(7, false), BotCore::Hunts(7), BotCore::Eats(7), BotCore::Heels(7), BotCore::OnALift(7, 0), BotCore::OnALift(7, 1)};
    for (std::size_t i = 0; i < all.size(); i++)
    {
        for (std::size_t j = i + 1; j < all.size(); j++)
        {
            EXPECT_FALSE(all[i] == all[j]) << i << " and " << j;
        }
    }
}

// A row of mines before the way out: the map lists the farthest first, and he throws at the nearest first, from whichever side he comes
TEST(BotCoreThrow, OfARowOfMinesTheNearestIsThrownAtFirst)
{
    Bot::NavGraph map;
    map.Build(Floor());
    for (const bool fromTheLeft : {true, false})
    {
        BotCore::WorldView view(map);
        const std::vector<Bot::NavNode>& nodes = map.Nodes();
        const auto last = std::max_element(nodes.begin(), nodes.end(), [](const Bot::NavNode& a, const Bot::NavNode& b) { return a.mX < b.mX; });
        const auto first = std::min_element(nodes.begin(), nodes.end(), [](const Bot::NavNode& a, const Bot::NavNode& b) { return a.mX < b.mX; });
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), static_cast<BotCore::Cell>((fromTheLeft ? first : last) - nodes.begin())));
        for (const auto& [id, x] : std::vector<std::pair<u32, s32>>{{2003, 520}, {2004, 490}, {2005, 460}, {2006, 430}})
        {
            BotCore::Target mine = Bomb(id);
            mine.mX = x;
            mine.mY = 100;
            view.Add(mine);
        }
        BotCore::PossibleActions offers;
        BotCore::Throw::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 4u);
        const auto cheapest = std::min_element(offers.All().begin(), offers.All().end(), [&map](const auto& a, const auto& b) { return a->Cost(map) < b->Cost(map); });
        EXPECT_EQ((*cheapest)->Text(), fromTheLeft ? "Throw at bomb#2006" : "Throw at bomb#2003");
    }
}

// Only what the tries ended by is thrown at: a mine that is nearer still and in nobody's way is left alone
TEST(BotCoreThrow, ANearerMineThatIsNotInTheWayIsLeftAlone)
{
    Bot::NavGraph map;
    map.Build(Floor());
    ASSERT_GE(map.Nodes().size(), 8u);
    const BotCore::Cell far = static_cast<BotCore::Cell>(map.Nodes().size() - 1);
    BotCore::WorldView view(map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = far;
    mud.mTalkCells = {far};
    view.Add(mud);
    const BotCore::Place there{BotCore::PlaceKind::eHello, 7};
    BotCore::Never never;
    never.mAction = BotCore::Go(BotCore::Who::Abe(), there).Text();
    never.mStopperId = 77;
    for (const auto& [id, x] : std::vector<std::pair<u32, s32>>{{2003, 520}, {2006, 430}, {1000, 300}})
    {
        const Guid guid = Guid::NewGuid();
        BotCore::Target mine = Bomb(id);
        mine.mStopKey = BotCore::NumberOfGuid(guid);
        mine.mX = x;
        mine.mY = 100;
        view.Add(mine);
        if (id != 1000)
        {
            never.mStoppers.push_back({});
            never.mStoppers.back().mTlv = guid;
        }
    }
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), 0));
    view.SetTrue(BotCore::Thrown(BotCore::Throwing::eCarries));
    view.Refresh();
    BotCore::PossibleActions offers;
    BotCore::FindAll(view, offers);
    const Bot::Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::In(BotCore::Who::Abe(), there)}, offers, {never});
    ASSERT_TRUE(plan.mFound);
    std::vector<std::string> thrown;
    for (const s32 step : plan.mSteps)
    {
        const std::string text = offers.All()[static_cast<std::size_t>(step)]->Text();
        if (text.rfind("Throw at", 0) == 0)
        {
            thrown.push_back(text);
        }
    }
    EXPECT_EQ(thrown, std::vector<std::string>{"Throw at bomb#2006"});
}

// A Slog that is awake is of use to the Slig he could take over: a throw at it is dearer than that. One asleep is of none, and with no Slig alive neither is
TEST(BotCoreThrow, WhatAHeldSligCanSendIsBlownUpLast)
{
    for (const s32 which : {0, 1, 2})
    {
        Bot::NavGraph map;
        BotCore::WorldView view(map);
        view.Add(Bomb(1003));
        BotCore::Hunter slog;
        slog.mId = 1003;
        slog.mAsleep = which == 1;
        view.Add(slog);
        BotCore::Sligger slig;
        slig.mId = 2001;
        slig.mAlive = which != 2;
        view.Add(slig);
        BotCore::PossibleActions offers;
        BotCore::Throw::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        EXPECT_EQ(offers.All()[0]->Cost(map) > 3 * BotCore::Throw(Bomb(1), true).Cost(map), which == 0) << which;
    }
}

// A sack over a ledge, and who eats meat runs about on the floor below: he jumps up at the sack, the meat falls down to it, and he is up there the while. Not for one on his own
// ledge, for one too far off to come, nor for a Slig (the temple of Paramonia's path 2, where he has no meat left for the way back)
TEST(BotCoreKnockDown, TheMeatOfASackOverALedgeFeedsWhoIsBelow)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 315, 3000, 315, 0));
    in.mLines.push_back(Line(480, 217, 560, 217, 0));
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Giver sack;
    sack.mId = 15002;
    sack.mSack = true;
    sack.mStands = {map.NodeAt(520, 217, false)};
    ASSERT_GE(sack.mStands[0], 0);
    view.Add(sack);
    const auto add = [&view](u32 id, s32 x, s32 y, bool eats) {
        BotCore::Target target;
        target.mId = id;
        target.mStopKey = id;
        target.mX = x;
        target.mY = y;
        target.mEats = eats;
        view.Add(target);
    };
    add(1, 300, 314, true);
    add(2, 545, 217, true);
    add(3, 2900, 315, true);
    add(4, 350, 315, false);
    BotCore::PossibleActions offers;
    BotCore::KnockDown::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 2u);
    const BotCore::Action& knock = *offers.All()[1];
    EXPECT_EQ(knock.Text(), "Knock down for Paramite#1 what sack#15002 gives");
    const BotCore::Facts changes = knock.ExpectedResult();
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Changed(1)), changes.end());
    const BotCore::Lines lines = knock.InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0].back().mFact, BotCore::Eats(1)); // (seen to eat: that is what the line waits for)
}

// A sack beside a gap: what it gives falls past the floor he stands on. For himself it is knocked down too, and the line ends when it lies: he has it only once he has gone there, so
// that is not asked of the line. With one on him, or one out, the sack gives none (FeeCo's path 2: he left without bones, and the next path's Slogs are kept busy with them)
TEST(BotCoreKnockDown, WhatASackGivesIsFetchedFromWhereItFell)
{
    const BotCore::KnockDown knock(4000, 4);
    const BotCore::Facts needs = knock.Preconditions();
    const BotCore::Facts later = knock.ComesLater();
    const BotCore::Facts changes = knock.ExpectedResult();
    const auto has = [](const BotCore::Facts& facts, const BotCore::Fact& fact) { return std::find(facts.begin(), facts.end(), fact) != facts.end(); };
    EXPECT_TRUE(has(needs, BotCore::Thrown(BotCore::Throwing::eGiven, false)));
    EXPECT_TRUE(has(changes, BotCore::CarriesSoMany(4)) && has(later, BotCore::CarriesSoMany(4)));
    EXPECT_TRUE(has(changes, BotCore::Thrown(BotCore::Throwing::eLies)) && !has(later, BotCore::Thrown(BotCore::Throwing::eLies)));
    const NavGraph map;
    BotCore::WorldView view(map);
    const BotCore::Lines lines = knock.InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0].back().mFact, BotCore::Thrown(BotCore::Throwing::eLies));
    BotCore::Giver sack;
    sack.mId = 4000;
    sack.mSack = true;
    EXPECT_GT(knock.Cost(map), BotCore::TakeThrowable(sack).Cost(map)); // (from the floor he stands on first)
    // (he flew through it: what falls is waited for, wherever he is; what lies needs no wait)
    for (const BotCore::Cell at : {-1, 3})
    {
        BotCore::WorldView falls(map);
        BotCore::Giver piece;
        piece.mLies = true;
        piece.mAt = at;
        falls.Add(piece);
        BotCore::PossibleActions offers;
        BotCore::KnockDown::Find(falls, offers);
        ASSERT_EQ(offers.All().size(), at < 0 ? 1u : 0u);
        if (at < 0)
        {
            EXPECT_EQ(offers.All()[0]->InputToPerform(falls)[0].size(), 1u);
            EXPECT_EQ(offers.All()[0]->Preconditions().size(), 2u);
        }
    }
}

// What lies is a Paramite's meal only when it is the piece that one eats. One far off that the game has let stand in the middle of its meal keeps no other piece from him (the temple
// of Paramonia's path 2: the piece beside him was not picked up, and while it was out no sack gave another)
TEST(BotCoreThrowing, OnlyThePieceThatIsEatenIsAMeal)
{
    using Piece = BotCore::ThrowFacts::Piece;
    const Guid eaten = Guid::NewGuid();
    const std::vector<Piece> out = {{eaten, 465, 2250, false, true}, {Guid::NewGuid(), 4539, 148, false, false}, {Guid::NewGuid(), 4565, 217, false, true}};
    ASSERT_NE(BotCore::ThrowFacts::ToPickUp(out, {eaten}), nullptr);
    EXPECT_EQ(BotCore::ThrowFacts::ToPickUp(out, {eaten})->mX, 4565); // (one that lies before one in the air)
    EXPECT_EQ(BotCore::ThrowFacts::ToPickUp({out[0], out[1]}, {eaten})->mX, 4539);
    EXPECT_EQ(BotCore::ThrowFacts::ToPickUp({out[0]}, {eaten}), nullptr);
    EXPECT_EQ(BotCore::ThrowFacts::ToPickUp({out[0]}, {Guid{}})->mX, 465); // (one that does not eat has none: whoever is there first has it)
}

// Paramonia's temple: its hub gives meat, path 7 rocks, and what he carries stays what it was. With meat in his hand he went from floor to floor to throw it at the Sligs and at a bomb, and was
// stuck. A throw at who does not eat needs that it is no meat; where rocks are given he throws the meat away first, for he can take none while he has it
TEST(BotCoreThrow, MeatIsThrownAtWhoEatsItAloneAndThrownAwayWhereRocksAreGiven)
{
    const auto has = [](const BotCore::Facts& facts, const BotCore::Fact& fact) { return std::find(facts.begin(), facts.end(), fact) != facts.end(); };
    const BotCore::Fact noMeat = BotCore::Thrown(BotCore::Throwing::eMeat, false);
    BotCore::Target slig;
    slig.mId = 5;
    slig.mSlig = true;
    BotCore::Target paramite;
    paramite.mId = 6;
    paramite.mEats = true;
    EXPECT_TRUE(has(BotCore::Throw(slig, true).Preconditions(), noMeat));
    EXPECT_FALSE(has(BotCore::Throw(paramite, true).Preconditions(), noMeat));
    EXPECT_TRUE(has(BotCore::ThrowAway(1, 8).ExpectedResult(), noMeat));
}
