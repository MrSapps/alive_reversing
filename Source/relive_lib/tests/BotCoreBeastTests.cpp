#include "BotTestsShared.hpp"
#include "BotCore/Exoddus/BeastErrand.hpp"
#include "BotCore/Exoddus/BeastSurvey.hpp"
#include "BotCore/Exoddus/HangAside.hpp"
#include "BotCore/Exoddus/PutAway.hpp"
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

// A gate that stands open on a Scrab's floor, and its lever (Mudanchee's vault, path 4): he takes it over from the lever, walks it to an end of its floor, lets it go and pulls. A
// line for each way, with nothing between letting go and the pull. The power to be unseen is spent by the chant. No offer where no beast is taken over, nor when the gate is shut
TEST(BotCoreBeast, AScrabIsWalkedToOneSideOfAGateAndShutInThere)
{
    NavInput in = AFloorWithAWeb();
    NavFeature gate = Feature(FeatureKind::eBarrier, 500, 230, 524, 260);
    gate.mSwitch = 162;
    gate.mSolid = true;
    in.mFeatures.push_back(gate);
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = MakeEntity(EntityKind::eScrab, 7, 440, 220, 460, 260);
    scrab.mGuid = Guid::NewGuid();
    Entity lever = MakeEntity(EntityKind::eLever, 20, map.Nodes()[2].mX - 5, 220, map.Nodes()[2].mX + 5, 260);
    lever.mGuid = Guid::NewGuid();
    lever.mSwitch = 162;
    world.mEntities = {scrab, lever};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = map.Nodes()[1].mX;
    abe.mY = 260;
    const auto offered = [&](const World& now) {
        BotCore::Offers offers;
        BotCore::PutAway::Find(BotCore::View(now, abe, map), offers);
        return offers.All().size();
    };
    const BotCore::View view(world, abe, map);
    ASSERT_EQ(view.Levers().size(), 1u);
    BotCore::Offers offers;
    BotCore::PutAway::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& away = *offers.All()[0];
    EXPECT_EQ(away.Text(), "Put hunter#7 away by lever#20");
    const BotCore::PullLever pull(BotCore::Who::Abe(), view.Levers()[0]);
    const auto has = [](const BotCore::Facts& facts, const BotCore::Fact& fact) { return std::find(facts.begin(), facts.end(), fact) != facts.end(); };
    EXPECT_TRUE(has(away.Needs(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 20})));
    EXPECT_TRUE(has(away.Needs(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 7})));
    for (const BotCore::Fact& fact : pull.Changes())
    {
        EXPECT_TRUE(has(away.Changes(), fact));
    }
    EXPECT_TRUE(has(away.Changes(), BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid))));
    EXPECT_TRUE(has(away.Changes(), BotCore::Fact{BotCore::CanVanish().mKey, 0}));
    EXPECT_GT(away.Cost(map), pull.Cost(map));
    EXPECT_EQ(away.DoesAlso(), pull.Text());
    const BotCore::Lines lines = away.Do(view);
    ASSERT_EQ(lines.size(), 2u);
    const BotCore::Line thePull = pull.Do(view)[0];
    // (the shorter side of the gate comes first)
    s32 first = 100000;
    s32 last = 0;
    for (const NavNode& node : map.Nodes())
    {
        first = node.mY == 260 ? std::min(first, node.mX) : first;
        last = node.mY == 260 ? std::max(last, node.mX) : last;
    }
    const bool leftFirst = 500 - first <= last - 524;
    for (std::size_t way = 0; way < 2; way++)
    {
        const u32 key = (way == 0) == leftFirst ? Btn::eLeft : Btn::eRight;
        EXPECT_EQ(lines[way].front().mBits, Btn::eChant);
        EXPECT_TRUE(std::any_of(lines[way].begin(), lines[way].end(), [key](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil && step.mBits == key && step.mFact == BotCore::HoldsBeast(7); }));
        ASSERT_GT(lines[way].size(), thePull.size());
        const std::size_t begins = lines[way].size() - thePull.size();
        EXPECT_EQ(lines[way][begins - 1].mFact, BotCore::ChantOver());
        for (std::size_t i = 0; i < thePull.size(); i++)
        {
            EXPECT_EQ(lines[way][begins + i].mKind, thePull[i].mKind);
            EXPECT_EQ(lines[way][begins + i].mBits, thePull[i].mBits);
        }
    }
    World shut = world;
    shut.mSwitches[162] = 1;
    EXPECT_EQ(offered(shut), 0u);
    World oddysee = world;
    oddysee.mBeastsAreTaken = false;
    EXPECT_EQ(offered(oddysee), 0u);
    World above = world;
    above.mEntities[0].mY1 -= 100;
    above.mEntities[0].mY2 -= 100;
    EXPECT_EQ(offered(above), 0u);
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
