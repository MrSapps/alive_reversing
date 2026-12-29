#include "BotTestsShared.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Actions/Use/RideTo.hpp"
#include "Bot/Actions/Sligs/SligTeleport.hpp"
#include "Bot/Actions/Use/TeleportThere.hpp"
#include "Bot/Actions/Use/TeleportTo.hpp"
#include "Bot/Ask/TrackSurvey.hpp"
#include "Bot/World/WorldView.hpp"
#include "Collisions.hpp"
#include "Bot/World/World.hpp"

// What goes on rails (Exoddus' mine car): the place he gets in at, the facts of it standing, the rides the game was asked for, and the line of a ride.

// A floor and one over it with no way up to it on foot
static NavInput TwoFloorsApart()
{
    NavInput in;
    in.mPath = 5;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    return in;
}

static World::MountAt CarAt(s32 x, s32 y, bool ridden)
{
    World::MountAt car;
    car.mLive = true;
    car.mOnRails = true;
    car.mPath = 5;
    car.mX = x;
    car.mY = y;
    car.mIdle = true;
    car.mRidden = ridden;
    return car;
}

static AbeState HeAt(s32 x, s32 y)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 5;
    abe.mX = x;
    abe.mY = y;
    return abe;
}

TEST(BotCoreCar, WhereItStandsIsAPlaceAndInItHeIsInNoCell)
{
    NavGraph map;
    map.Build(TwoFloorsApart());
    World world;
    world.mMount = CarAt(300, 260, false);
    AbeState abe = HeAt(350, 260);
    const BotCore::WorldView view(world, abe, map);
    const BotCore::Place car = {BotCore::PlaceKind::eMount, 0};
    // (it has no id of its own: the widest id of another kind, a lift's stop, stays what it was)
    BotCore::Who who;
    BotCore::Place back;
    ASSERT_TRUE(BotCore::AsIn(BotCore::In(BotCore::Who::Abe(), car), who, back));
    EXPECT_EQ(back.mKind, BotCore::PlaceKind::eMount);
    ASSERT_TRUE(BotCore::AsIn(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eBesideLever, 0x20000E}), who, back));
    EXPECT_EQ(back.mKind, BotCore::PlaceKind::eBesideLever);
    EXPECT_EQ(back.mId, 0x20000Eu);
    ASSERT_EQ(view.CellsOf(car).size(), 1u);
    EXPECT_EQ(view.CellsOf(car)[0], map.NodeAt(300, 260, false));
    EXPECT_FALSE(view.IsTrue(BotCore::In(BotCore::Who::Abe(), car)));
    EXPECT_TRUE(BotCore::WorldView(world, HeAt(300, 260), map).IsTrue(BotCore::In(BotCore::Who::Abe(), car)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::RidesStill()));
    // (in it: he is in no cell, it stands on its spot and on no other; while it goes it stands nowhere)
    world.mMount = CarAt(300, 260, true);
    abe.mThrough = Through::eMineCar;
    abe.mMove = Move::eBusy;
    abe.mX = 300;
    EXPECT_LT(BotCore::WorldView(world, abe, map).CellOf(BotCore::Who::Abe()), 0);
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::RidesStill()));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::RidesStillAt(300, 260)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::RidesStillAt(325, 260)));
    world.mMount.mIdle = false;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::RidesStillAt(300, 260)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::RidesStill()));
    // (a beast that comes to a call is no such place)
    world.mMount = CarAt(300, 260, false);
    world.mMount.mOnRails = false;
    EXPECT_TRUE(BotCore::WorldView(world, HeAt(300, 260), map).CellsOf(car).empty());
}

TEST(BotCoreCar, EachSpotFoundIsAskedItsFourKeys)
{
    BotCore::TrackSurvey survey;
    survey.Begin(100, 260);
    const BotCore::TrackSurvey::Spot none;
    // (from the first spot: right goes to 500,260; the other three keys do nothing)
    EXPECT_TRUE(survey.Took({true, 500, 260}));
    EXPECT_TRUE(survey.Took(none));
    EXPECT_TRUE(survey.Took(none));
    EXPECT_TRUE(survey.Took(none));
    // (from 500,260: left goes back, up goes to 500,100)
    EXPECT_TRUE(survey.Took(none));
    EXPECT_TRUE(survey.Took({true, 100, 260}));
    EXPECT_TRUE(survey.Took({true, 500, 100}));
    EXPECT_TRUE(survey.Took(none));
    // (from 500,100: a key that leaves it where it is is no ride)
    EXPECT_TRUE(survey.Took({true, 500, 100}));
    EXPECT_TRUE(survey.Took(none));
    EXPECT_TRUE(survey.Took(none));
    EXPECT_FALSE(survey.Took(none));
    ASSERT_EQ(survey.Found().size(), 3u);
    EXPECT_EQ(survey.Found()[0].mKeys, Bot::Btn::eRight);
    EXPECT_EQ(survey.Found()[1].mKeys, Bot::Btn::eLeft);
    EXPECT_EQ(survey.Found()[2].mKeys, Bot::Btn::eUp);
    EXPECT_EQ(survey.Found()[2].mFromX, 500);
    EXPECT_EQ(survey.Found()[2].mToY, 100);
}

TEST(BotCoreCar, ARideToAPlaceHisFeetDoNotReachIsOfferedAndItsLineHoldsEachKeyToItsSpot)
{
    NavGraph map;
    map.Build(TwoFloorsApart());
    World world;
    world.mMount = CarAt(300, 260, false);
    const BotCore::WorldView view(world, HeAt(300, 260), map);
    // (the far floor's cells: it stands on the first of them after the rides, the place is the last)
    std::vector<BotCore::Cell> far;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        if (map.Nodes()[i].mY < 260 && !map.Nodes()[i].mRide)
        {
            far.push_back(static_cast<BotCore::Cell>(i));
        }
    }
    ASSERT_GE(far.size(), 2u);
    const BotCore::Cell there = far.back();
    const s32 outX = map.Nodes()[static_cast<std::size_t>(far.front())].mX;
    view.SetNearer({{there}});
    const BotCore::Place place = {BotCore::PlaceKind::eNearer, 0};
    const auto offered = [&view]() {
        BotCore::PossibleActions offers;
        BotCore::RideTo::Find(view, offers);
        return offers.All().size();
    };
    // (before the game is asked it is offered and has no line; with the rides known it has one)
    EXPECT_EQ(offered(), 1u);
    EXPECT_TRUE(BotCore::RideTo(place).InputToPerform(view).empty());
    map.NoteRides(300, 260, {{300, 260, Bot::Btn::eRight, 350, 260}, {350, 260, Bot::Btn::eUp, outX, 160}});
    EXPECT_EQ(offered(), 1u);
    const std::vector<BotCore::RideTo::Way> ways = BotCore::RideTo::Ways(view, place);
    ASSERT_EQ(ways.size(), 1u);
    EXPECT_EQ(ways[0].mRides.size(), 2u);
    EXPECT_EQ(ways[0].mOut, far.front());
    EXPECT_EQ(ways[0].mTo, there);
    const BotCore::Lines lines = BotCore::RideTo(place).InputToPerform(view);
    ASSERT_EQ(lines.size(), 2u);
    const BotCore::Line& line = lines[0];
    ASSERT_GE(line.size(), 7u);
    EXPECT_EQ(line[0].mBits, Bot::Btn::eUp);
    EXPECT_EQ(line[2].mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(line[2].mBits, Bot::Btn::eRight);
    EXPECT_TRUE(line[2].mFact == BotCore::RidesStillAt(350, 260));
    EXPECT_TRUE(line[3].mFact == BotCore::RidesStillAt(outX, 160));
    EXPECT_EQ(line[4].mBits, Bot::Btn::eAction);
    EXPECT_TRUE(line[5].mFact == BotCore::At(BotCore::Who::Abe(), ways[0].mOut));
    // (rails that lead to no floor by the place: nothing is offered)
    NavGraph other;
    other.Build(TwoFloorsApart());
    other.NoteRides(300, 260, {{300, 260, Bot::Btn::eRight, 350, 260}});
    const BotCore::WorldView noWay(world, HeAt(300, 260), other);
    noWay.SetNearer({{there}});
    BotCore::PossibleActions offers;
    BotCore::RideTo::Find(noWay, offers);
    EXPECT_TRUE(offers.All().empty());
}

// One search from a cell gives the frames to every cell that a search for each of them gives
TEST(BotCoreCar, TheFramesToAllCellsAreThoseToEach)
{
    NavGraph map;
    map.Build(TwoFloorsApart());
    const BotCore::WorldView view(World(), HeAt(300, 160), map);
    const BotCore::Cell from = map.NodeAt(300, 160, false);
    ASSERT_GE(from, 0);
    const std::vector<s32> all = view.FramesFrom(from);
    ASSERT_EQ(all.size(), map.Nodes().size());
    for (std::size_t i = 0; i < all.size(); i++)
    {
        EXPECT_EQ(all[i], static_cast<BotCore::Cell>(i) == from ? 0 : view.WalkFrames(from, static_cast<BotCore::Cell>(i)));
    }
    EXPECT_GE(all[static_cast<std::size_t>(map.NodeAt(500, 260, false))], 0);
    EXPECT_TRUE(view.FramesFrom(-1).empty());
}

// A slam door across the rails, shut, and its lever: the ride needs it open, and what was measured while it was shut is asked again
TEST(BotCoreCar, AShutGateAcrossTheRailsIsANeedOfTheRideAndItsOpeningMakesTheRidesStale)
{
    NavInput in = TwoFloorsApart();
    in.mLines.push_back(Line(250, 240, 610, 240, static_cast<s32>(eLineTypes::eMineCarFloor_11)));
    NavFeature gate = Feature(FeatureKind::eBarrier, 400, 230, 424, 260);
    gate.mSolid = true;
    gate.mSwitch = 40;
    gate.mStartClosed = true;
    in.mFeatures.push_back(gate);
    NavFeature beside = gate; // (one of the upper floor: no rails go through it)
    beside.mY1 = 130;
    beside.mY2 = 160;
    beside.mSwitch = 41;
    in.mFeatures.push_back(beside);
    NavGraph map;
    map.Build(in);
    World world;
    world.mMount = CarAt(300, 260, false);
    Entity lever = MakeEntity(EntityKind::eLever, 9, 325, 236, 375, 260);
    lever.mSwitch = 40;
    world.mEntities.push_back(lever);
    const BotCore::Cell there = map.NodeAt(300, 160, false);
    const BotCore::Place place = {BotCore::PlaceKind::eNearer, 0};
    const auto needs = [&]() {
        const BotCore::WorldView view(world, HeAt(300, 260), map);
        view.SetNearer({{there}});
        BotCore::PossibleActions offers;
        BotCore::RideTo::Find(view, offers);
        return offers.All().size() == 1 ? offers.All()[0]->Preconditions() : BotCore::Facts();
    };
    ASSERT_EQ(needs().size(), 2u);
    EXPECT_EQ(needs()[0], BotCore::SwitchIs(40, 1));
    // (asked while it is shut: the car comes only as far as the gate)
    map.NoteRides(300, 260, {{300, 260, Bot::Btn::eRight, 375, 260}});
    EXPECT_EQ(needs().size(), 2u);
    EXPECT_TRUE(map.RidesKnownFrom(300, 260));
    world.mSwitches[40] = 1;
    EXPECT_EQ(needs().size(), 1u);
    EXPECT_FALSE(map.RidesKnownFrom(300, 260));
}

// Two gates across the rails, the lever of the one listed first on a floor he comes to only by falling: the other one is opened first
TEST(BotCoreCar, TheGateWhoseLeverLeadsOnToTheOtherIsOpenedFirst)
{
    NavInput in = TwoFloorsApart();
    in.mLines.push_back(Line(250, 240, 610, 240, static_cast<s32>(eLineTypes::eMineCarFloor_11)));
    World world;
    for (const s32 at : {0, 1})
    {
        NavFeature gate = Feature(FeatureKind::eBarrier, 550 + 30 * at, 230, 560 + 30 * at, 260);
        gate.mSolid = true;
        gate.mSwitch = 40 + at;
        gate.mStartClosed = true;
        in.mFeatures.push_back(gate);
        Entity lever = MakeEntity(EntityKind::eLever, static_cast<u32>(9 + at), 325, 236 - 100 * at, 375, 260 - 100 * at);
        lever.mSwitch = 40 + at;
        world.mEntities.push_back(lever);
    }
    NavGraph map;
    map.Build(in);
    const BotCore::WorldView view(world, HeAt(300, 160), map);
    ASSERT_EQ(view.Levers().size(), 2u);
    ASSERT_GE(view.WalkFrames(view.Levers()[1].mStands[0].mCell, view.Levers()[0].mStands[0].mCell), 0);
    ASSERT_LT(view.WalkFrames(view.Levers()[0].mStands[0].mCell, view.Levers()[1].mStands[0].mCell), 0);
    EXPECT_EQ(BotCore::TrackSurvey::ShutGates(view).size(), 2u);
    const BotCore::Facts first = BotCore::TrackSurvey::FirstShutGate(view);
    ASSERT_EQ(first.size(), 1u);
    EXPECT_EQ(first[0], BotCore::SwitchIs(41, 1));
}

// A teleporter on the low floor that leads to one on the floor over it, and the lever in it
TEST(BotCoreCar, ATeleportersLeverTakesHimToAPlaceHisFeetDoNotReach)
{
    NavInput in = TwoFloorsApart();
    const auto teleporter = [](s32 x1, s32 y1, s32 id, s32 to) {
        NavFeature tele;
        tele.mKind = FeatureKind::eTeleporter;
        tele.mX1 = x1;
        tele.mY1 = y1;
        tele.mX2 = x1 + 45;
        tele.mY2 = y1 + 60;
        tele.mA = id;
        tele.mB = to;
        tele.mSwitch = 30;
        tele.mCamera = 0;
        tele.mDestCamera = 0;
        return tele;
    };
    in.mFeatures.push_back(teleporter(475, 200, 1, 2));
    in.mFeatures.push_back(teleporter(275, 100, 2, 1));
    NavGraph map;
    map.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 9, 500, 236, 550, 260);
    lever.mSwitch = 30;
    world.mEntities.push_back(lever);
    const BotCore::WorldView far(world, HeAt(300, 260), map);
    ASSERT_EQ(far.Levers().size(), 1u);
    ASSERT_FALSE(far.Levers()[0].mStands.empty());
    const BotCore::Cell stand = far.Levers()[0].mStands[0].mCell;
    const BotCore::Cell lands = BotCore::TeleportTo::Lands(far, far.Levers()[0], stand);
    ASSERT_GE(lands, 0);
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(lands)].mY, 160);
    far.SetNearer({{lands}});
    const BotCore::Place place = {BotCore::PlaceKind::eNearer, 0};
    BotCore::PossibleActions offers;
    BotCore::TeleportTo::Find(far, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Preconditions()[0], BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 9}));
    // (from another cell there is no line; from the lever's stand: he faces it, pulls, and is there)
    EXPECT_TRUE(BotCore::TeleportTo(9, place).InputToPerform(far).empty());
    const BotCore::WorldView by(world, HeAt(map.Nodes()[static_cast<std::size_t>(stand)].mX, 260), map);
    by.SetNearer({{lands}});
    const BotCore::Lines lines = BotCore::TeleportTo(9, place).InputToPerform(by);
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].size(), 3u);
    // (who is on that side may end him on every way on from there: then he goes there and stops, and what ended him is another matter; with nobody there it is no use)
    BotCore::PossibleActions nobody;
    BotCore::TeleportThere::Find(by, nobody);
    EXPECT_TRUE(nobody.All().empty());
    BotCore::WorldView hunted(world, HeAt(map.Nodes()[static_cast<std::size_t>(stand)].mX, 260), map);
    BotCore::Hunter slog;
    slog.mId = 4;
    slog.mGuid = Guid::NewGuid();
    slog.mCell = lands;
    hunted.Add(slog);
    BotCore::PossibleActions there;
    BotCore::TeleportThere::Find(hunted, there);
    ASSERT_EQ(there.All().size(), 1u);
    EXPECT_EQ(there.All()[0]->ExpectedResult(), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slog.mGuid))});
    ASSERT_EQ(there.All()[0]->InputToPerform(hunted).size(), 1u);
    EXPECT_EQ(there.All()[0]->InputToPerform(hunted)[0].size(), 3u);
    EXPECT_EQ(there.All()[0]->EndCell(hunted, 0), lands);
    // (one that sleeps there is no hunter yet, and ends him all the same)
    BotCore::WorldView asleep(world, HeAt(map.Nodes()[static_cast<std::size_t>(stand)].mX, 260), map);
    asleep.Add(BotCore::Sleeper{77, lands});
    BotCore::PossibleActions past;
    BotCore::TeleportThere::Find(asleep, past);
    ASSERT_EQ(past.All().size(), 1u);
    EXPECT_EQ(past.All()[0]->ExpectedResult(), BotCore::Facts{BotCore::Changed(77)});
    // (a Slig he may hold on the low floor, and a lever on the upper one: it goes by the teleporter too, pulls the lever in it and is there. One that is up there walks)
    for (const bool low : {true, false})
    {
        World both = world;
        Entity upper = MakeEntity(EntityKind::eLever, 11, map.Nodes()[static_cast<std::size_t>(lands)].mX - 20, 136, map.Nodes()[static_cast<std::size_t>(lands)].mX + 20, 160);
        upper.mSwitch = 31;
        both.mEntities.push_back(upper);
        BotCore::WorldView held(both, HeAt(300, 260), map);
        BotCore::Sligger slig;
        slig.mId = 4000;
        slig.mDrivable = true;
        slig.mFloorCell = low ? map.NodeAt(425, 260, false) : lands;
        ASSERT_GE(slig.mFloorCell, 0);
        held.Add(slig);
        held.Refresh();
        BotCore::PossibleActions over;
        BotCore::SligTeleport::Find(held, over);
        const auto up = std::find_if(over.All().begin(), over.All().end(), [](const auto& offer) { return offer->Text() == "Slig teleports by lever#9 to place 2#11"; });
        EXPECT_EQ(up != over.All().end(), low);
        if (low)
        {
            EXPECT_EQ((*up)->Preconditions(), BotCore::Facts{BotCore::Holds(4000)});
            held.PretendAt(BotCore::Who::Slig(4000), slig.mFloorCell);
            const BotCore::Lines sent = (*up)->InputToPerform(held);
            ASSERT_FALSE(sent.empty());
            const auto presses = std::count_if(sent[0].begin(), sent[0].end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::ePress; });
            EXPECT_EQ(presses, 1);
        }
    }
    // (the lever's other side is outside the teleporter: he walks into it first, in the same line)
    const BotCore::Cell outside = far.Levers()[0].mStands.back().mCell;
    ASSERT_EQ(BotCore::TeleportTo::Lands(far, far.Levers()[0], outside), -1);
    const BotCore::WorldView beside(world, HeAt(map.Nodes()[static_cast<std::size_t>(outside)].mX, 260), map);
    beside.SetNearer({{lands}});
    const BotCore::Lines walked = BotCore::TeleportTo(9, place).InputToPerform(beside);
    ASSERT_EQ(walked.size(), 3u);
    ASSERT_EQ(walked[0].size(), 4u);
    EXPECT_EQ(walked[0][0].mKind, BotCore::Step::Kind::eMoveTo);
    EXPECT_EQ(walked[0][0].mCell, stand);
}
