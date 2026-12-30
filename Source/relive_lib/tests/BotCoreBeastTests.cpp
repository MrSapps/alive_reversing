#include "BotTestsShared.hpp"
#include "Bot/Actions/Paramites/BeastErrand.hpp"
#include "Bot/Ask/BeastSurvey.hpp"
#include "Bot/Actions/Scrabs/HangAside.hpp"
#include "Bot/Actions/Scrabs/PutAway.hpp"
#include "Bot/Actions/Scrabs/WalkOff.hpp"
#include "Bot/Actions/Scrabs/SetItOn.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"
#include "Collisions.hpp"
#include <algorithm>
#include <set>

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

// Two facts under one key would be one and the same: a wait for the one ends by the other
TEST(BotCoreBeast, EachOfItsFactsHasAKeyOfItsOwn)
{
    const BotCore::Facts all = {BotCore::BeastBy(), BotCore::BeastCame(), BotCore::BeastLives(), BotCore::RidesStill(), BotCore::BeastEats(), BotCore::BeastFreed(), BotCore::BeastStays(), BotCore::BeastIn(1), BotCore::HoldsBeast(1), BotCore::HeReaches(1, false), BotCore::HeStands(), BotCore::BeastIsCharged(), BotCore::BeastReaches(1, false)};
    std::set<u32> keys;
    std::for_each(all.begin(), all.end(), [&keys](const BotCore::Fact& fact) { keys.insert(fact.mKey); });
    EXPECT_EQ(keys.size(), all.size());
}

TEST(BotCoreBeast, FromWhereItStandsItGoesUnderTheRingToTheWebAndToTheEnds)
{
    const auto legs = BotCore::BeastSurvey::LegsFrom(AFloorWithAWeb(), {RingAt(400, 120, 40)}, 300, 260);
    EXPECT_TRUE(WalksTo(legs, 400));
    EXPECT_TRUE(WalksTo(legs, 512));
    EXPECT_FALSE(WalksTo(BotCore::BeastSurvey::LegsFrom(AFloorWithAWeb(), {RingAt(400, 420, 40)}, 300, 260), 400)); // (a ring under its floor)
    const auto keys = std::count_if(legs.begin(), legs.end(), [](const NavErrand::Leg& leg) { return leg.mTo < 0; });
    EXPECT_EQ(keys, 15); // (five keys, up twice, and near a ring a tap to either side, once and twice, and the hop at five later moments)
    EXPECT_TRUE(std::all_of(legs.begin(), legs.end(), [](const NavErrand::Leg& leg) { return leg.mTo < 0 || leg.mLeft == (leg.mTo < 300); }));
    const BotCore::Line tap = BotCore::BeastErrand::TheLeg(7, {Btn::eLeft, -1, true, false, true});
    ASSERT_EQ(tap.size(), 2u);
    EXPECT_EQ(tap[0].mBits, static_cast<u32>(Btn::eLeft));
    EXPECT_EQ(tap[1].mBits, 0u); // (let go: one step)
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
    const BotCore::WorldView view(world, abe, map);
    const BotCore::Fact onItsScreen = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 7});
    EXPECT_TRUE(view.IsTrue(onItsScreen));
    EXPECT_TRUE(BotCore::WorldView::OnTheSligsScreen(world, abe, map, onItsScreen)); // (and so says the game's turn)
    ASSERT_EQ(view.Hunters().size(), 1u);
    ASSERT_EQ(BotCore::BeastErrand::RingsNotPulled(view).size(), 1u);
    BotCore::PossibleActions offers;
    BotCore::BeastErrand::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_TRUE(offers.All()[0]->InputToPerform(view).empty()); // (the game has not been asked yet)
    EXPECT_EQ(map.ErrandsWanted(), 7u); // (now it is wanted)
    map.NoteErrands(7, BotCore::BeastErrand::SwitchesOf(view), {{7, 40, {{0, 560, false}, {Btn::eUp, -1, false}}}});
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0].front().mBits, Btn::eChant);
    const auto chants = std::count_if(lines[0].begin(), lines[0].end(), [](const BotCore::Step& step) { return step.mBits == Btn::eChant; });
    EXPECT_EQ(chants, 2);
    // (it is his: the chant has done its work, though he stands there chanting; and it is up to a key only while it stands)
    abe.mChanting = true;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::ChantOver()));
    world.mHeldBeast = {7, 500, 260, true};
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::ChantOver()));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::HoldsBeast(7)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::HoldsBeast(0)));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastReaches(490, false)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastReaches(490, true)));
    world.mHeldBeast.mStands = false;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::HoldsBeast(7)));
    // (asked, and it turns another switch only: no offer)
    map.NoteErrands(7, BotCore::BeastErrand::SwitchesOf(view), {});
    BotCore::PossibleActions none;
    BotCore::BeastErrand::Find(view, none);
    EXPECT_TRUE(none.All().empty());
}

// A walk that ends short of a place ends short of every farther one on that side: those are not asked
TEST(BotCoreBeast, WalksPastAnEndThatWasSeenAreNotAsked)
{
    const NavInput map = AFloorWithAWeb();
    const auto asks = [&map](bool ranOut) {
        BotCore::BeastSurvey survey;
        survey.Begin(map, 7, {RingAt(400, 120, 40)});
        BotCore::BeastSurvey::Spot spot;
        spot.mCame = true;
        spot.mX = 300;
        spot.mY = 260;
        EXPECT_TRUE(survey.Took(map, spot));
        BotCore::BeastSurvey::Spot failed;
        failed.mRanOut = ranOut;
        s32 asked = 1;
        while (survey.Took(map, failed))
        {
            asked++;
        }
        return asked;
    };
    EXPECT_LT(asks(true), asks(false));
}

// Two of them on one screen: the chant takes the one nearest to him, so each is asked for from the cells that are nearer to it
TEST(BotCoreBeast, EachIsTakenFromWhereItIsTheNearest)
{
    NavGraph map;
    map.Build(AFloorWithAWeb());
    BotCore::WorldView view(map);
    BotCore::Hunter left;
    left.mId = 7;
    left.mCell = map.NodeAt(300, 260, false);
    left.mCanBeTaken = true;
    BotCore::Hunter right = left;
    right.mId = 8;
    right.mCell = map.NodeAt(500, 260, false);
    ASSERT_GE(left.mCell, 0);
    ASSERT_GE(right.mCell, 0);
    view.Add(left);
    view.Add(right);
    for (const BotCore::Hunter& beast : {left, right})
    {
        const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eSligScreen, beast.mId});
        EXPECT_FALSE(cells.empty());
        EXPECT_TRUE(std::all_of(cells.begin(), cells.end(), [&](BotCore::Cell cell) { return (std::abs(map.Nodes()[static_cast<std::size_t>(cell)].mX - 400) <= NavGraph::GridStep(false)) || (map.Nodes()[static_cast<std::size_t>(cell)].mX < 400) == (beast.mId == 7); }));
    }
}

// Two of them may pull the same ring: the one that is nearer to it is asked first, however they are listed, and it is still less than a step of the plan
TEST(BotCoreBeast, OfTwoTheOneNearestTheRingIsCheaper)
{
    NavGraph map;
    map.Build(AFloorWithAWeb());
    World world;
    world.mBeastsAreTaken = true;
    Entity far = MakeEntity(EntityKind::eScrab, 7, 290, 220, 310, 260);
    far.mGuid = Guid::NewGuid();
    Entity near = MakeEntity(EntityKind::eScrab, 8, 540, 220, 560, 260);
    near.mGuid = Guid::NewGuid();
    Entity ring = MakeEntity(EntityKind::ePullRing, 30, 560, 30, 570, 40);
    ring.mGuid = Guid::NewGuid();
    ring.mSwitch = 40;
    world.mEntities = {far, near, ring};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = map.Nodes()[1].mX;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::BeastErrand::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 2u);
    EXPECT_GT(offers.All()[0]->Cost(map), offers.All()[1]->Cost(map));
    EXPECT_LT(offers.All()[0]->Cost(map), offers.All()[1]->Cost(map) + 100);
}

// The ring hangs over a floor where he has a lock to slap (Mudomo's ninth vault, the lift's ring): the creature is run off that floor before it is let go, one way or the other, and only
// then as it stands there. With nothing for him to do on it there is the one line
TEST(BotCoreBeast, ItIsLedOffAFloorWhereHeHasSomethingToDo)
{
    NavGraph map;
    map.Build(AFloorWithAWeb());
    World world;
    world.mBeastsAreTaken = true;
    Entity beast = MakeEntity(EntityKind::eScrab, 7, 440, 220, 460, 260);
    beast.mGuid = Guid::NewGuid();
    Entity ring = MakeEntity(EntityKind::ePullRing, 30, 360, 130, 370, 140);
    ring.mGuid = Guid::NewGuid();
    ring.mSwitch = 40;
    Entity lock = MakeEntity(EntityKind::eSpiritLock, 31, 540, 240, 564, 260);
    lock.mGuid = Guid::NewGuid();
    lock.mSwitch = 41;
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = map.Nodes()[1].mX;
    abe.mY = 260;
    for (const bool wanted : {true, false})
    {
        world.mEntities = {beast, ring};
        wanted ? world.mEntities.push_back(lock) : void();
        const BotCore::WorldView view(world, abe, map);
        map.NoteErrands(7, BotCore::BeastErrand::SwitchesOf(view), {{7, 40, {{Btn::eUp, -1, false}}}});
        BotCore::PossibleActions offers;
        BotCore::BeastErrand::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
        ASSERT_EQ(lines.size(), wanted ? 3u : 1u);
        const auto runs = [](const BotCore::Line& line) { return std::count_if(line.begin(), line.end(), [](const BotCore::Step& step) { return (step.mBits & Btn::eRun) != 0; }); };
        EXPECT_EQ(runs(lines[0]) > 0, wanted);
        EXPECT_EQ(runs(lines.back()), 0);
    }
}

// A Scrab stands under his ledge and sees him there (Mudanchee's sixth vault, the last lock): he takes it over, runs it to the far end of its floor and lets it go. The way with
// more of its floor comes first, and it is dearer than all that draws it off; no offer where no beast is taken over
TEST(BotCoreBeast, AScrabUnderHisLedgeIsRunToTheFarEndOfItsFloor)
{
    NavInput in = AFloorWithAWeb();
    in.mLines.push_back(Line(250, 160, 610, 160, 0)); // (his ledge, over it)
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = MakeEntity(EntityKind::eScrab, 7, 540, 220, 560, 260);
    scrab.mGuid = Guid::NewGuid();
    world.mEntities = {scrab};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = map.Nodes()[1].mX;
    abe.mY = 160;
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::WalkOff::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& off = *offers.All()[0];
    EXPECT_EQ(off.Text(), "Walk hunter#7 off");
    EXPECT_EQ(off.Preconditions(), BotCore::Facts{BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 7})});
    EXPECT_EQ(off.ExpectedResult(), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid))}); // (nothing that is so already: it would pass for done)
    world.mInvisCharge = true;
    BotCore::PossibleActions withThePower;
    BotCore::WalkOff::Find(BotCore::WorldView(world, abe, map), withThePower);
    ASSERT_EQ(withThePower.All().size(), 1u);
    EXPECT_EQ(withThePower.All()[0]->ExpectedResult(), (BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid)), BotCore::Fact{BotCore::CanVanish().mKey, 0}}));
    const BotCore::Lines lines = off.InputToPerform(view);
    ASSERT_EQ(lines.size(), 2u);
    for (std::size_t way = 0; way < lines.size(); way++)
    {
        const u32 keys = static_cast<u32>(way == 0 ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
        EXPECT_EQ(lines[way].front().mFact, BotCore::HoldsBeast(7));
        EXPECT_TRUE(std::any_of(lines[way].begin(), lines[way].end(), [keys](const BotCore::Step& step) { return step.mBits == keys && step.mFact == BotCore::HoldsBeast(7); }));
        EXPECT_EQ(lines[way].back().mFact, BotCore::ChantOver());
    }
    EXPECT_GT(off.Cost(map), 2000); // (what a lure costs the third time)
    world.mBeastsAreTaken = false;
    BotCore::PossibleActions none;
    BotCore::WalkOff::Find(BotCore::WorldView(world, abe, map), none);
    EXPECT_TRUE(none.All().empty());
}

// A gate that stands open on a Scrab's floor, and its lever (Mudanchee's vault, path 4): he takes it over from the lever, walks it to an end of its floor, lets it go and pulls. A
// line for each way, with nothing between letting go and the pull. The power to be unseen is spent by the chant. No offer where no beast is taken over, nor when the gate is shut
TEST(BotCoreBeast, AScrabIsWalkedToOneSideOfAGateAndShutInThere)
{
    NavInput in = AFloorWithAWeb();
    in.mLines.push_back(Line(250, 160, 610, 160, 0)); // (another floor, over it)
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
        BotCore::PossibleActions offers;
        BotCore::PutAway::Find(BotCore::WorldView(now, abe, map), offers);
        return offers.All().size();
    };
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Levers().size(), 1u);
    BotCore::PossibleActions offers;
    BotCore::PutAway::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& away = *offers.All()[0];
    EXPECT_EQ(away.Text(), "Put hunter#7 away by lever#20");
    const BotCore::PullLever pull(BotCore::Who::Abe(), view.Levers()[0]);
    const auto has = [](const BotCore::Facts& facts, const BotCore::Fact& fact) { return std::find(facts.begin(), facts.end(), fact) != facts.end(); };
    EXPECT_TRUE(has(away.Preconditions(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 20})));
    EXPECT_TRUE(has(away.Preconditions(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 7})));
    for (const BotCore::Fact& fact : pull.ExpectedResult())
    {
        EXPECT_TRUE(has(away.ExpectedResult(), fact));
    }
    EXPECT_TRUE(has(away.ExpectedResult(), BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid))));
    EXPECT_TRUE(has(away.ExpectedResult(), BotCore::Fact{BotCore::CanVanish().mKey, 0}));
    EXPECT_GT(away.Cost(map), pull.Cost(map));
    EXPECT_EQ(away.DoesAlso(), pull.Text());
    const BotCore::Lines lines = away.InputToPerform(view);
    ASSERT_EQ(lines.size(), 2u);
    const BotCore::Line thePull = pull.InputToPerform(view)[0];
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

// A timer turns the gate after the lever's switch (Mudanchee's vault, path 4, behind its first door): the lever keeps the beast to the side it is on then, as if the gate were its own
// (Lever::mShutsIn), so he can put it away by that lever. Shut already it keeps nobody
TEST(BotCoreBeast, AGateATimerTurnsShutsAScrabInToo)
{
    NavInput in = AFloorWithAWeb();
    NavFeature gate = Feature(FeatureKind::eBarrier, 500, 230, 524, 260);
    gate.mSwitch = 168;
    gate.mSolid = true;
    in.mFeatures = {gate};
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = MakeEntity(EntityKind::eScrab, 7, 440, 220, 460, 260);
    scrab.mGuid = Guid::NewGuid();
    Entity lever = MakeEntity(EntityKind::eLever, 20, map.Nodes()[2].mX - 5, 220, map.Nodes()[2].mX + 5, 260);
    lever.mGuid = Guid::NewGuid();
    lever.mSwitch = 166;
    Entity timer = MakeEntity(EntityKind::eSwitchLogic, 21, 0, 0, 10, 10);
    timer.mHoldOnly = true;
    timer.mInputs[0] = 166;
    timer.mSwitch = 168;
    world.mEntities = {scrab, lever, timer};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = 400;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Levers().size(), 1u);
    EXPECT_EQ(view.Levers()[0].mShutsIn, std::vector<u32>{BotCore::NumberOfGuid(scrab.mGuid)});
    BotCore::PossibleActions offers;
    BotCore::PutAway::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Put hunter#7 away by lever#20");
    // (shut already: no offer)
    World shut = world;
    shut.mSwitches[168] = 1;
    BotCore::PossibleActions none;
    BotCore::PutAway::Find(BotCore::WorldView(shut, abe, map), none);
    EXPECT_TRUE(none.All().empty());
}

// He chants for a beast on his feet only: where he can but lie is no place for it
TEST(BotCoreBeast, HeDoesNotChantForABeastLyingInATunnel)
{
    NavInput in = AFloorWithAWeb();
    in.mLines.push_back(Line(250, 220, 330, 220, static_cast<s32>(eLineTypes::eCeiling_3))); // (too low to stand under)
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = MakeEntity(EntityKind::eScrab, 7, 440, 220, 460, 260);
    scrab.mGuid = Guid::NewGuid();
    world.mEntities = {scrab};
    AbeState abe;
    abe.mValid = true;
    abe.mPath = 1;
    abe.mX = 400;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eSligScreen, 7});
    EXPECT_FALSE(cells.empty());
    EXPECT_TRUE(std::none_of(cells.begin(), cells.end(), [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mLow; }));
    EXPECT_TRUE(std::any_of(map.Nodes().begin(), map.Nodes().end(), [](const NavNode& node) { return node.mLow; }));
}

// A Paramite hangs in its web high over the floor of a Fleech, and a switch brings it down: the kill is on offer at once, it needs that switch on, and its line waits
// until the game shows the Paramite on a floor before the chant. One that stands on the floor needs neither
TEST(BotCoreBeast, AParamiteUpItsWebIsPlannedWithOnceItsSwitchBringsItDown)
{
    NavGraph map;
    map.Build(AFloorWithAWeb());
    for (const bool hangs : {true, false})
    {
        World world;
        world.mBeastsAreTaken = true;
        Entity paramite = MakeEntity(EntityKind::eParamite, 7, 540, hangs ? 20 : 220, 560, hangs ? 60 : 260);
        paramite.mInputs[0] = 1;
        paramite.mInputs[1] = 107;
        Entity fleech = MakeEntity(EntityKind::eFleech, 8, 440, 240, 460, 260);
        paramite.mGuid = Guid::NewGuid();
        fleech.mGuid = Guid::NewGuid();
        world.mEntities = {paramite, fleech};
        AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mMove = Move::eIdle;
        abe.mPath = 1;
        abe.mX = 465;
        abe.mY = 260;
        const BotCore::WorldView view(world, abe, map);
        BotCore::PossibleActions offers;
        BotCore::SetItOn::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u) << hangs;
        const BotCore::Action& kill = *offers.All()[0];
        EXPECT_EQ(kill.Text(), "Have hunter#7 kill #8");
        const BotCore::Facts needs = kill.Preconditions();
        EXPECT_EQ(std::find(needs.begin(), needs.end(), BotCore::SwitchIs(107, 1)) != needs.end(), hangs);
        const BotCore::Lines lines = kill.InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        for (const BotCore::Line& line : lines)
        {
            EXPECT_EQ(line[0].mKind == BotCore::Step::Kind::eUntil && line[0].mFact == BotCore::BeastIsDown(7), hangs);
        }
    }
}

// Two Fleeches on a Scrab's floor behind a gate (Mudanchee's vault, path 4): he takes it over, has it howl and go through them in a spin, or run or walk in to the one or the other and
// stamp until both are dead. The gate has to be open. One at half size at the back is not reached, nor is one on another floor; and no offer where no beast is taken over
TEST(BotCoreBeast, AScrabIsSetOnTheFleechesOfItsFloor)
{
    NavInput in = AFloorWithAWeb();
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 400, 230, 424, 260);
    gate.mSwitch = 161;
    gate.mSolid = true;
    gate.mStartClosed = true;
    in.mFeatures.push_back(gate);
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = MakeEntity(EntityKind::eScrab, 7, 540, 220, 560, 260);
    Entity far = MakeEntity(EntityKind::eFleech, 8, 290, 240, 310, 260);
    Entity near = MakeEntity(EntityKind::eFleech, 9, 340, 240, 360, 260);
    Entity above = MakeEntity(EntityKind::eFleech, 10, 340, 140, 360, 160);
    for (Entity* e : {&scrab, &far, &near, &above})
    {
        e->mGuid = Guid::NewGuid();
    }
    world.mEntities = {scrab, near, far, above};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = 465;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::SetItOn::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& kill = *offers.All()[0];
    EXPECT_EQ(kill.Text(), "Have hunter#7 kill #8 #9");
    World passed = world; // (they have gone past each other: it is the same action)
    std::swap(passed.mEntities[1].mX1, passed.mEntities[2].mX1);
    std::swap(passed.mEntities[1].mX2, passed.mEntities[2].mX2);
    BotCore::PossibleActions same;
    BotCore::SetItOn::Find(BotCore::WorldView(passed, abe, map), same);
    ASSERT_EQ(same.All().size(), 1u);
    EXPECT_EQ(same.All()[0]->Text(), kill.Text());
    const auto has = [](const BotCore::Facts& facts, const BotCore::Fact& fact) { return std::find(facts.begin(), facts.end(), fact) != facts.end(); };
    EXPECT_TRUE(has(kill.Preconditions(), BotCore::SwitchIs(161, 1)));
    EXPECT_TRUE(has(kill.Preconditions(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 7})));
    for (const Entity& prey : {far, near})
    {
        EXPECT_TRUE(has(kill.ExpectedResult(), BotCore::Dead(prey.mId)));
        EXPECT_TRUE(has(kill.ExpectedResult(), BotCore::Changed(BotCore::NumberOfGuid(prey.mGuid))));
    }
    EXPECT_FALSE(has(kill.ExpectedResult(), BotCore::Dead(10)));
    EXPECT_TRUE(has(kill.ExpectedResult(), BotCore::Fact{BotCore::CanVanish().mKey, 0}));
    const BotCore::Lines all = kill.InputToPerform(view);
    ASSERT_EQ(all.size(), 12u); // (two spins, then to each of the two by a run and by a walk: first all of them with the way back to where it stood, then as they were)
    const BotCore::Lines lines(all.begin() + 6, all.end());
    for (std::size_t i = 0; i < 6; i++)
    {
        // (after the last of them is dead it runs back the other way, to where it stood, and is let go there)
        const BotCore::Line& back = all[i];
        ASSERT_EQ(back.size(), lines[i].size() + 3) << i;
        const s32 home = map.Nodes()[static_cast<std::size_t>(view.Hunters()[0].mCell)].mX; // (no other of its kind is there: where it stood)
        EXPECT_EQ(back[back.size() - 5].mBits, Btn::eLeft | Btn::eRun) << i;
        EXPECT_EQ(back[back.size() - 5].mFact, BotCore::BeastReaches(home, true)) << i;
        EXPECT_EQ(back[back.size() - 4].mBits, Btn::eRight | Btn::eRun) << i;
        EXPECT_EQ(back[back.size() - 4].mFact, BotCore::BeastReaches(home, false)) << i;
        EXPECT_EQ(back[back.size() - 3].mFact, BotCore::HoldsBeast(7)) << i;
    }
    for (std::size_t i = 0; i < lines.size(); i++)
    {
        const bool spins = i < 2;
        const std::size_t goes = spins ? 4 : 1;
        ASSERT_EQ(lines[i].size(), goes + 6) << i;
        EXPECT_EQ(lines[i][0].mBits, Btn::eChant);
        EXPECT_EQ(lines[i][goes].mBits, i < 4 ? Btn::eLeft | Btn::eRun : static_cast<u32>(Btn::eLeft)) << i;
        EXPECT_EQ(lines[i][goes + 1].mBits, spins ? Btn::eLeft | Btn::eRun | Btn::eAction : static_cast<u32>(Btn::eAction)) << i;
        EXPECT_EQ(lines[i][goes + 1].mFact, BotCore::Dead(8));
        EXPECT_EQ(lines[i][goes + 2].mFact, BotCore::Dead(9));
    }
    EXPECT_EQ(lines[0][1].mBits, Btn::eSpeak1);
    EXPECT_EQ(lines[0][2].mFact, BotCore::BeastIsCharged());
    EXPECT_LT(lines[2][1].mFact.mValue, lines[3][1].mFact.mValue); // (the farther one first)
    EXPECT_LT(lines[0][4].mFact.mValue, lines[1][4].mFact.mValue); // (the spin from nearer first)
    EXPECT_GT(lines[0][4].mFact.mValue, lines[3][1].mFact.mValue); // (before the nearest of them)
    // (the charge is the game's own flag, on the one he holds)
    World held = world;
    held.mHeldBeast = {7, 550, 260, true, false};
    EXPECT_FALSE(BotCore::WorldView::Live(held, abe, map, BotCore::BeastIsCharged()));
    held.mHeldBeast.mCharged = true;
    EXPECT_TRUE(BotCore::WorldView::Live(held, abe, map, BotCore::BeastIsCharged()));
    // (the game's turn knows a dead Fleech)
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Dead(8)));
    World after = world;
    after.mEntities[2].mGone = true;
    EXPECT_TRUE(BotCore::WorldView::Live(after, abe, map, BotCore::Dead(8)));
    BotCore::PossibleActions left;
    BotCore::SetItOn::Find(BotCore::WorldView(after, abe, map), left);
    ASSERT_EQ(left.All().size(), 1u);
    EXPECT_EQ(left.All()[0]->Text(), "Have hunter#7 kill #9");
    // (a Paramite is set on the Fleeches too, but not on another Paramite: its bite does that one nothing)
    World paramites = world;
    paramites.mEntities[0].mKind = EntityKind::eParamite;
    BotCore::PossibleActions theirs;
    BotCore::SetItOn::Find(BotCore::WorldView(paramites, abe, map), theirs);
    EXPECT_EQ(theirs.All().size(), 1u);
    paramites.mEntities[1].mKind = EntityKind::eParamite;
    paramites.mEntities[2].mKind = EntityKind::eParamite;
    BotCore::PossibleActions nobody;
    BotCore::SetItOn::Find(BotCore::WorldView(paramites, abe, map), nobody);
    EXPECT_TRUE(nobody.All().empty());
    world.mBeastsAreTaken = false;
    BotCore::PossibleActions none;
    BotCore::SetItOn::Find(BotCore::WorldView(world, abe, map), none);
    EXPECT_TRUE(none.All().empty());
}

// Mudanchee's vault, path 4: the Scrab that has killed the Fleeches was let go behind its open gate, and stood in his way from then on. Where a lever turns the gate of its pen, by itself or
// by a timer after it, the kill is on offer from that lever with an end of its own: it is walked back in and shut in. That is cheaper than to leave it loose, whether the gate is open yet or not
TEST(BotCoreBeast, AScrabThatHasKilledIsShutInAgainByTheLeverOfItsPen)
{
    NavInput in = AFloorWithAWeb();
    NavFeature gate = Feature(FeatureKind::eBarrier, 400, 230, 424, 260);
    gate.mSwitch = 167;
    gate.mSolid = true;
    gate.mStartClosed = true;
    in.mFeatures.push_back(gate);
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = MakeEntity(EntityKind::eScrab, 7, 540, 220, 560, 260);
    Entity fleech = MakeEntity(EntityKind::eFleech, 8, 290, 240, 310, 260);
    scrab.mGuid = Guid::NewGuid();
    fleech.mGuid = Guid::NewGuid();
    world.mEntities = {scrab, fleech};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = 465;
    abe.mY = 260;
    const auto has = [](const BotCore::Facts& facts, const BotCore::Fact& fact) { return std::find(facts.begin(), facts.end(), fact) != facts.end(); };
    for (const bool open : {true, false})
    {
        BotCore::WorldView view(world, abe, map);
        BotCore::Lever lever;
        lever.mId = 3003;
        lever.mSwitch = 166;
        lever.mValueAfterPull = open ? 0 : 1;
        lever.mFollow = {BotCore::SwitchIs(167, open ? 0 : 1)};
        lever.mStands = {{view.CellOf(BotCore::Who::Abe()), true}};
        view.Add(lever);
        BotCore::PossibleActions offers;
        BotCore::SetItOn::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 2u) << open;
        const BotCore::Action& shuts = *offers.All()[0];
        const BotCore::Action& leaves = *offers.All()[1];
        EXPECT_EQ(shuts.Text(), "Have hunter#7 kill #8 and shut it in by lever#3003");
        EXPECT_EQ(leaves.Text(), "Have hunter#7 kill #8");
        EXPECT_LT(shuts.Cost(map), leaves.Cost(map));
        EXPECT_TRUE(has(shuts.Preconditions(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 3003})));
        EXPECT_TRUE(has(shuts.Preconditions(), BotCore::SwitchIs(167, 1)));
        EXPECT_TRUE(has(shuts.ExpectedResult(), BotCore::SwitchIs(167, 0))) << open;
        EXPECT_TRUE(has(shuts.ExpectedResult(), BotCore::Dead(8)));
        EXPECT_TRUE(has(shuts.ExpectedResult(), BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid))));
        EXPECT_FALSE(has(leaves.ExpectedResult(), BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid)))); // (it has no other of its kind: brought back to where it stood)
        const BotCore::Lines lines = shuts.InputToPerform(view);
        ASSERT_FALSE(lines.empty()) << open;
        for (const BotCore::Line& line : lines)
        {
            const auto at = [&line](const BotCore::Fact& fact) { return std::find_if(line.begin(), line.end(), [&fact](const BotCore::Step& step) { return step.mFact == fact; }) - line.begin(); };
            EXPECT_LT(at(BotCore::Dead(8)), at(BotCore::HoldsBeast(0)));
            EXPECT_LT(at(BotCore::HoldsBeast(0)), at(BotCore::SwitchIs(166, 0)));
            EXPECT_LT(at(BotCore::SwitchIs(166, 0)), static_cast<std::ptrdiff_t>(line.size()));
        }
        // (he is not at that lever: the kill alone, as cheap as where no lever turns the gate. In Mudomo's vault, path 11, he went for a far one and lost his way)
        BotCore::WorldView away(world, abe, map);
        lever.mStands[0].mCell++;
        away.Add(lever);
        BotCore::PossibleActions alone;
        BotCore::SetItOn::Find(away, alone);
        ASSERT_EQ(alone.All().size(), 1u);
        EXPECT_EQ(alone.All()[0]->Text(), "Have hunter#7 kill #8");
        EXPECT_LE(alone.All()[0]->Cost(map), shuts.Cost(map));
    }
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
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::HangAside::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_EQ(lines.size(), 3u); // (seen up there first, by the quickest way up or by the hoist, or hung from below at once)
    for (const BotCore::Line& line : lines)
    {
        EXPECT_TRUE(std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return BotCore::KindOf(step.mFact) == BotCore::FactKind::eHangsBy; }));
        EXPECT_TRUE(std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return BotCore::KindOf(step.mFact) == BotCore::FactKind::eOnFloorOf && BotCore::IdOf(step.mFact) == 7; }));
    }
    // (the quickest way up is a running jump on to that floor; by the hoist from below he tries it all the same)
    const auto byTheHoist = [&map](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [&](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(step.mEdge)].mKind == EdgeKind::eHoistUp; }); };
    EXPECT_FALSE(byTheHoist(lines[0]));
    EXPECT_TRUE(byTheHoist(lines[1]));
    // (Oddysee's do not)
    world.mBeastsAreTaken = false;
    BotCore::PossibleActions none;
    BotCore::HangAside::Find(BotCore::WorldView(world, abe, map), none);
    EXPECT_TRUE(none.All().empty());
}
