#include "BotTestsShared.hpp"
#include "BotCore/Action.hpp"
#include "BotCore/Exoddus/RideTo.hpp"
#include "BotCore/Exoddus/TrackSurvey.hpp"
#include "BotCore/View.hpp"
#include "Bot/World.hpp"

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
    const BotCore::View view(world, abe, map);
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
    EXPECT_TRUE(BotCore::View(world, HeAt(300, 260), map).IsTrue(BotCore::In(BotCore::Who::Abe(), car)));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::RidesStill()));
    // (in it: he is in no cell, it stands on its spot and on no other; while it goes it stands nowhere)
    world.mMount = CarAt(300, 260, true);
    abe.mThrough = Through::eMineCar;
    abe.mMove = Move::eBusy;
    abe.mX = 300;
    EXPECT_LT(BotCore::View(world, abe, map).CellOf(BotCore::Who::Abe()), 0);
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::RidesStill()));
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::RidesStillAt(300, 260)));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::RidesStillAt(325, 260)));
    world.mMount.mIdle = false;
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::RidesStillAt(300, 260)));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::RidesStill()));
    // (a beast that comes to a call is no such place)
    world.mMount = CarAt(300, 260, false);
    world.mMount.mOnRails = false;
    EXPECT_TRUE(BotCore::View(world, HeAt(300, 260), map).CellsOf(car).empty());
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
    const BotCore::View view(world, HeAt(300, 260), map);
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
        BotCore::Offers offers;
        BotCore::RideTo::Find(view, offers);
        return offers.All().size();
    };
    // (before the game is asked it is offered and has no line; with the rides known it has one)
    EXPECT_EQ(offered(), 1u);
    EXPECT_TRUE(BotCore::RideTo(place).Do(view).empty());
    map.NoteRides(300, 260, {{300, 260, Bot::Btn::eRight, 350, 260}, {350, 260, Bot::Btn::eUp, outX, 160}});
    EXPECT_EQ(offered(), 1u);
    const std::vector<BotCore::RideTo::Way> ways = BotCore::RideTo::Ways(view, place);
    ASSERT_EQ(ways.size(), 1u);
    EXPECT_EQ(ways[0].mRides.size(), 2u);
    EXPECT_EQ(ways[0].mOut, far.front());
    EXPECT_EQ(ways[0].mTo, there);
    const BotCore::Lines lines = BotCore::RideTo(place).Do(view);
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
    const BotCore::View noWay(world, HeAt(300, 260), other);
    noWay.SetNearer({{there}});
    BotCore::Offers offers;
    BotCore::RideTo::Find(noWay, offers);
    EXPECT_TRUE(offers.All().empty());
}
