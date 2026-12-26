#include "BotTestsShared.hpp"
#include "BotCore/Exoddus/BeastErrand.hpp"
#include "BotCore/Exoddus/BeastSurvey.hpp"
#include "BotCore/Exoddus/HangAside.hpp"
#include "BotCore/View.hpp"
#include "Bot/World.hpp"
#include <algorithm>

// Exoddus: a Paramite or a Scrab he takes over with a chant pulls what he does not come to.

static NavInput AFloorWithAWeb()
{
    NavInput in;
    in.mPath = 1;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eWeb, 500, 240, 524, 264));
    return in;
}

static BotCore::Lever RingAt(s32 x, s32 y, s32 switchId)
{
    BotCore::Lever ring;
    ring.mId = 30;
    ring.mSwitch = switchId;
    ring.mKind = BotCore::Lever::Kind::eRing;
    ring.mX = x;
    ring.mY = y;
    return ring;
}

static bool WalksTo(const std::vector<NavErrand::Leg>& legs, s32 x)
{
    return std::any_of(legs.begin(), legs.end(), [x](const NavErrand::Leg& leg) { return leg.mTo == x; });
}

TEST(BotCoreBeast, FromWhereItStandsItGoesUnderTheRingToTheWebAndToTheEnds)
{
    const auto legs = BotCore::BeastSurvey::LegsFrom(AFloorWithAWeb(), {RingAt(400, 120, 40)}, 300, 260);
    EXPECT_TRUE(WalksTo(legs, 400));
    EXPECT_TRUE(WalksTo(legs, 512));
    EXPECT_FALSE(WalksTo(BotCore::BeastSurvey::LegsFrom(AFloorWithAWeb(), {RingAt(400, 420, 40)}, 300, 260), 400)); // (a ring under its floor)
    const auto keys = std::count_if(legs.begin(), legs.end(), [](const NavErrand::Leg& leg) { return leg.mTo < 0; });
    EXPECT_EQ(keys, 6); // (five keys, and up twice)
    EXPECT_TRUE(std::all_of(legs.begin(), legs.end(), [](const NavErrand::Leg& leg) { return leg.mTo < 0 || leg.mLeft == (leg.mTo < 300); }));
}

// It is asked of the game leg by leg: a place it has stood in is not gone on from again, what turned the ring's switch is kept with all its legs
TEST(BotCoreBeast, WhatTurnsTheRingIsKeptWithTheLegsThatDidIt)
{
    const NavInput map = AFloorWithAWeb();
    BotCore::BeastSurvey survey;
    survey.Begin(map, 7, {RingAt(400, 120, 40)});
    const auto stands = [](s32 x) { BotCore::BeastSurvey::Spot spot; spot.mCame = true; spot.mX = x; spot.mY = 260; return spot; };
    ASSERT_TRUE(survey.Took(map, stands(300))); // (taken over)
    const std::size_t legs = BotCore::BeastSurvey::LegsFrom(map, {RingAt(400, 120, 40)}, 300, 260).size();
    ASSERT_TRUE(survey.Took(map, stands(400))); // (the first leg: under the ring)
    for (std::size_t i = 1; i < legs; i++)
    {
        ASSERT_TRUE(survey.Took(map, stands(300))); // (the others lead nowhere new)
    }
    BotCore::BeastSurvey::Spot pulled = stands(400);
    pulled.mPulled = {40};
    EXPECT_FALSE(survey.Took(map, pulled)); // (every ring wanted is pulled)
    ASSERT_EQ(survey.Found().size(), 1u);
    EXPECT_EQ(survey.Found()[0].mBeast, 7u);
    EXPECT_EQ(survey.Found()[0].mSwitch, 40);
    EXPECT_EQ(survey.Found()[0].mLegs.size(), 2u);
    // (one it can not be taken over at all ends the matter)
    survey.Begin(map, 7, {RingAt(400, 120, 40)});
    EXPECT_FALSE(survey.Took(map, BotCore::BeastSurvey::Spot()));
}

TEST(BotCoreBeast, ItIsTakenOverHasTheRingPulledAndIsLetGo)
{
    NavGraph map;
    map.Build(AFloorWithAWeb());
    World world;
    world.mBeastsAreTaken = true;
    Entity beast = MakeEntity(EntityKind::eScrab, 7, 440, 220, 460, 260);
    beast.mGuid = Guid::NewGuid();
    Entity ring = MakeEntity(EntityKind::ePullRing, 30, 560, 30, 570, 40);
    ring.mGuid = Guid::NewGuid();
    ring.mSwitch = 40;
    world.mEntities = {beast, ring};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = map.Nodes()[1].mX;
    abe.mY = 260;
    const BotCore::View view(world, abe, map);
    const BotCore::Fact onItsScreen = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 7});
    EXPECT_TRUE(view.IsTrue(onItsScreen));
    EXPECT_TRUE(BotCore::View::OnTheSligsScreen(world, abe, map, onItsScreen)); // (and so says the game's turn)
    ASSERT_EQ(view.Hunters().size(), 1u);
    ASSERT_EQ(BotCore::BeastErrand::RingsNotPulled(view).size(), 1u);
    BotCore::Offers offers;
    BotCore::BeastErrand::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_TRUE(offers.All()[0]->Do(view).empty()); // (the game has not been asked yet)
    EXPECT_EQ(map.ErrandsWanted(), 7u); // (now it is wanted)
    map.NoteErrands(7, BotCore::BeastErrand::SwitchesOf(view), {{7, 40, {{0, 560, false}, {Btn::eUp, -1, false}}}});
    const BotCore::Lines lines = offers.All()[0]->Do(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0].front().mBits, Btn::eChant);
    const auto chants = std::count_if(lines[0].begin(), lines[0].end(), [](const BotCore::Step& step) { return step.mBits == Btn::eChant; });
    EXPECT_EQ(chants, 2);
    // (it is his: the chant has done its work, though he stands there chanting; and it is up to a key only while it stands)
    abe.mChanting = true;
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::ChantOver()));
    world.mHeldBeast = {7, 500, 260, true};
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::ChantOver()));
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::HoldsBeast(7)));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::HoldsBeast(0)));
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::BeastReaches(490, false)));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::BeastReaches(490, true)));
    world.mHeldBeast.mStands = false;
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::HoldsBeast(7)));
    // (asked, and it turns another switch only: no offer)
    map.NoteErrands(7, BotCore::BeastErrand::SwitchesOf(view), {});
    BotCore::Offers none;
    BotCore::BeastErrand::Find(view, none);
    EXPECT_TRUE(none.All().empty());
}

// Two floors, a Scrab on the upper one, he on the lower: he hangs from the ledge at its end until it is below
TEST(BotCoreBeast, AScrabIsDrawnOverTheLedgeHeHangsFrom)
{
    NavInput in = AFloorWithAWeb();
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = MakeEntity(EntityKind::eScrab, 7, 290, 140, 310, 160);
    scrab.mGuid = Guid::NewGuid();
    world.mEntities = {scrab};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = 465;
    abe.mY = 260;
    const BotCore::View view(world, abe, map);
    BotCore::Offers offers;
    BotCore::HangAside::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->Do(view);
    ASSERT_EQ(lines.size(), 2u); // (seen up there first, or hung from below at once)
    for (const BotCore::Line& line : lines)
    {
        EXPECT_TRUE(std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return BotCore::KindOf(step.mFact) == BotCore::FactKind::eHangsBy; }));
        EXPECT_TRUE(std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return BotCore::KindOf(step.mFact) == BotCore::FactKind::eOnFloorOf && BotCore::IdOf(step.mFact) == 7; }));
    }
    // (Oddysee's do not)
    world.mBeastsAreTaken = false;
    BotCore::Offers none;
    BotCore::HangAside::Find(BotCore::View(world, abe, map), none);
    EXPECT_TRUE(none.All().empty());
}
