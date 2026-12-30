#include "../Bot/Run/WayOn.hpp"
#include "../Bot/Actions/Use/NakedButton.hpp"
#include "BotTestsShared.hpp"
#include "Bot/World/AirWays.hpp"
#include "Bot/Actions/Items/Drink.hpp"
#include "Bot/Actions/Items/Fly.hpp"
#include "Bot/Moves/FlyerPilot.hpp"
#include "Bot/Actions/Items/LeaveFart.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"
#include "Collisions.hpp"
#include "GameType.hpp"
#include <algorithm>

// Exoddus: a brew, the fart it makes and the flying Sligs he takes over: the air of a path, the pilot in it, and what is offered.

static const s32 kFloor = static_cast<s32>(eLineTypes::eFloor_0);
static const s32 kWall = static_cast<s32>(eLineTypes::eWallLeft_1);

static NavInput OneFloor()
{
    NavInput in;
    in.mPath = 1;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, kFloor));
    return in;
}

static AbeState StandingAt(const NavGraph& map, s32 cell)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = map.Nodes()[static_cast<std::size_t>(cell)].mX;
    abe.mY = map.Nodes()[static_cast<std::size_t>(cell)].mY;
    return abe;
}

static std::vector<std::string> TextsOf(const BotCore::PossibleActions& offers)
{
    std::vector<std::string> texts;
    std::transform(offers.All().begin(), offers.All().end(), std::back_inserter(texts), [](const auto& offer) { return offer->Text(); });
    return texts;
}

static const BotCore::Action* OfferOf(const BotCore::PossibleActions& offers, const std::string& text)
{
    const auto is = std::find_if(offers.All().begin(), offers.All().end(), [&text](const auto& offer) { return offer->Text() == text; });
    return is == offers.All().end() ? nullptr : is->get();
}

static bool Has(const BotCore::Facts& facts, const BotCore::Fact& fact)
{
    return std::find(facts.begin(), facts.end(), fact) != facts.end();
}

// (each test plays as Exoddus: the room a flying Slig needs is its side's)
class BotCoreFlight : public ::testing::Test
{
protected:
    void SetUp() override
    {
        mWas = GetGameType();
        SetGameType(GameType::eAe);
    }
    void TearDown() override { SetGameType(mWas); }

private:
    GameType mWas = GameType::eAe;
};

TEST_F(BotCoreFlight, TheWayGoesRoundAWallAndEndsAtThePoint)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(400, 100, 400, 260, kWall));
    const BotCore::AirMap air(in, {}, 0, false);
    const std::vector<BotCore::AirPoint> way = air.WayFrom({300, 220}, {500, 220});
    ASSERT_GE(way.size(), 3u);
    EXPECT_NEAR(way.back().mX, 500, 12);
    EXPECT_NEAR(way.back().mY, 220, 12);
    EXPECT_TRUE(std::any_of(way.begin(), way.end(), [](const BotCore::AirPoint& at) { return at.mY < 100; }));
    // (a line of the background is nothing to a body of the foreground)
    in.mLines.back().mType = static_cast<s32>(eLineTypes::eBackgroundWallLeft_5);
    EXPECT_LE(BotCore::AirMap(in, {}, 0, false).WayFrom({300, 220}, {500, 220}).size(), 2u);
}

TEST_F(BotCoreFlight, ABodyDoesNotFitThroughAGapSmallerThanItIs)
{
    NavInput in = OneFloor();
    in.mLines = {Line(200, 100, 700, 100, kFloor), Line(200, 300, 700, 300, kFloor), Line(200, 100, 200, 300, kWall), Line(700, 100, 700, 300, kWall), Line(400, 100, 400, 190, kWall), Line(400, 215, 400, 300, kWall)};
    EXPECT_FALSE(BotCore::AirMap(in, {}, 0, false).WayFrom({300, 220}, {500, 220}).empty());
    EXPECT_TRUE(BotCore::AirMap(in, {17, 20, 10}, 0, false).WayFrom({300, 220}, {600, 220}).empty());
}

// Two rooms with a slam door between them: through the shut door there is no way, and its switch is what the way lacks
TEST_F(BotCoreFlight, AShutGateOnTheOnlyWayIsNamed)
{
    NavInput in = OneFloor();
    in.mLines = {Line(200, 100, 700, 100, kFloor), Line(200, 260, 700, 260, kFloor), Line(200, 100, 200, 260, kWall), Line(700, 100, 700, 260, kWall), Line(400, 100, 400, 180, kWall)};
    NavFeature door = Feature(FeatureKind::eBarrier, 388, 180, 412, 260);
    door.mSolid = true;
    door.mStartClosed = true;
    door.mSwitch = 40;
    in.mFeatures.push_back(door);
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Facts gates;
    {
        const BotCore::AirWays air(view, true, false, {300, 220});
        ASSERT_TRUE(air.Leads({600, 220}, gates));
        ASSERT_EQ(gates.size(), 1u);
        EXPECT_TRUE(gates[0] == BotCore::SwitchIs(40, 1));
        EXPECT_EQ(air.MapTo({600, 220}), nullptr);
    }
    view.SetTrue(BotCore::SwitchIs(40, 1));
    const BotCore::AirWays air(view, true, false, {300, 220});
    EXPECT_TRUE(air.Leads({600, 220}, gates));
    EXPECT_TRUE(gates.empty());
    EXPECT_NE(air.MapTo({600, 220}), nullptr);
}

TEST_F(BotCoreFlight, TheKeysSpeedItUpLetItGoAndHoldAgainst)
{
    FlownAt at;
    EXPECT_EQ(BotCore::FlyerPilot::KeysFor(100, 0, at), static_cast<u32>(Btn::eRight));
    EXPECT_EQ(BotCore::FlyerPilot::KeysFor(-100, -100, at), static_cast<u32>(Btn::eLeft | Btn::eUp));
    at.mVelX100 = 400;
    EXPECT_EQ(BotCore::FlyerPilot::KeysFor(100, 0, at), static_cast<u32>(Btn::eRight));
    EXPECT_EQ(BotCore::FlyerPilot::KeysFor(30, 0, at), 0u);
    EXPECT_EQ(BotCore::FlyerPilot::KeysFor(10, 0, at), static_cast<u32>(Btn::eLeft));
}

// A body that speeds up and slows down by a fifth of a pixel a frame, and a wall the pilot's map does not have
struct FakeFart final
{
    s32 mX100 = 30000;
    s32 mY100 = 22000;
    FlownAt mAt;

    static s32 Speed(s32 speed, bool less, bool more)
    {
        return more ? std::min(speed + 20, 400) : less ? std::max(speed - 20, -400) : speed > 0 ? speed - 20 : speed < 0 ? speed + 20 : 0;
    }
    void Turn(u32 bits)
    {
        mAt.mLive = true;
        mAt.mVelX100 = Speed(mAt.mVelX100, (bits & Btn::eLeft) != 0, (bits & Btn::eRight) != 0);
        mAt.mVelY100 = Speed(mAt.mVelY100, (bits & Btn::eUp) != 0, (bits & Btn::eDown) != 0);
        const s32 x = mX100 + mAt.mVelX100;
        const bool hits = (mX100 < 40000) != (x < 40000) && mY100 > 15000;
        mAt.mVelX100 = hits ? 0 : mAt.mVelX100;
        mX100 = hits ? mX100 : x;
        mY100 += mAt.mVelY100;
        mAt.mX = mX100 / 100;
        mAt.mY = mY100 / 100;
        mAt.mStill = mAt.mVelX100 == 0 && mAt.mVelY100 == 0;
    }
};

TEST_F(BotCoreFlight, ThePilotGoesRoundWhatTheMapDoesNotHaveAndComesToRest)
{
    const BotCore::AirMap air(OneFloor(), {}, 0, false);
    FakeFart fart;
    fart.Turn(0);
    s32 heldUp = 0;
    const auto drive = BotCore::FlyerPilot::To(air, []() { return BotCore::AirPoint{500, 220}; }, [&heldUp](const BotCore::AirBox&) { heldUp++; }, [&fart]() { return fart.mAt; });
    const auto flies = [&]() {
        PilotStatus status = PilotStatus::eRunning;
        s32 turns = 0;
        drive->Start(AbeState());
        for (; turns < 2000 && status == PilotStatus::eRunning; turns++)
        {
            u32 bits = 0;
            status = drive->Step(AbeState(), bits);
            fart.Turn(bits);
        }
        EXPECT_EQ(status, PilotStatus::eDone);
        return turns;
    };
    const s32 first = flies();
    EXPECT_GE(heldUp, 1);
    EXPECT_NEAR(fart.mAt.mX, 500, 20);
    EXPECT_NEAR(fart.mAt.mY, 220, 20);
    EXPECT_TRUE(fart.mAt.mStill);
    // (begun anew it knows no more than it did: played again a try is the same)
    fart = FakeFart();
    fart.Turn(0);
    const s32 held = heldUp;
    EXPECT_EQ(flies(), first);
    EXPECT_EQ(heldUp, 2 * held);
    // (what it flies is gone: it has failed)
    fart.mAt.mLive = false;
    u32 bits = 0;
    drive->Start(AbeState());
    EXPECT_EQ(drive->Step(AbeState(), bits), PilotStatus::eFailed);
}

TEST_F(BotCoreFlight, AKeyIsPressedAnewUntilTheFactIsTrue)
{
    FlownAt at;
    at.mLive = true;
    bool done = false;
    const auto drive = BotCore::FlyerPilot::Tap(Btn::eThrow, [&done]() { return done; }, 6, [&at]() { return at; });
    drive->Start(AbeState());
    u32 bits = 0;
    for (const u32 key : {static_cast<u32>(Btn::eThrow), 0u, static_cast<u32>(Btn::eThrow)})
    {
        EXPECT_EQ(drive->Step(AbeState(), bits), PilotStatus::eRunning);
        EXPECT_EQ(bits, key);
    }
    done = true;
    EXPECT_EQ(drive->Step(AbeState(), bits), PilotStatus::eDone);
    EXPECT_EQ(bits, 0u);
}

// A brew machine at the one end of the floor, a mine at the other
static World ABrewAndAMine(s32 left)
{
    World world;
    Entity machine = MakeEntity(EntityKind::eBrewMachine, 1001, 250, 220, 310, 262);
    machine.mGuid = Guid::NewGuid();
    machine.mMore = left;
    Entity mine = MakeEntity(EntityKind::eMine, 1002, 540, 240, 564, 260);
    mine.mGuid = Guid::NewGuid();
    world.mEntities = {machine, mine};
    return world;
}

TEST_F(BotCoreFlight, HeDrinksWhereAMachineHasABrewLeft)
{
    NavGraph map;
    map.Build(OneFloor());
    World world = ABrewAndAMine(2);
    const BotCore::WorldView view(world, StandingAt(map, 0), map);
    EXPECT_TRUE(view.IsTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eGiver, 1001})));
    BotCore::PossibleActions offers;
    BotCore::Drink::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::HasBrew()));
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0][0].mBits, static_cast<u32>(Btn::eUp));
    EXPECT_TRUE(lines[0][0].mFact == BotCore::HasBrew());
    // (one in him, or none left in it: no offer)
    BotCore::PossibleActions none;
    BotCore::Drink::Find(BotCore::WorldView(ABrewAndAMine(0), StandingAt(map, 0), map), none);
    world.mBrew = true;
    BotCore::Drink::Find(BotCore::WorldView(world, StandingAt(map, 0), map), none);
    EXPECT_TRUE(none.All().empty());
}

TEST_F(BotCoreFlight, HisFartBlowsUpTheMineItHasAWayTo)
{
    NavGraph map;
    map.Build(OneFloor());
    World world = ABrewAndAMine(2);
    const BotCore::WorldView view(world, StandingAt(map, 0), map);
    BotCore::PossibleActions offers;
    BotCore::Fly::Find(view, offers);
    ASSERT_EQ(TextsOf(offers), std::vector<std::string>{"His fart blows up #1002"});
    const BotCore::Action& fly = *offers.All()[0];
    EXPECT_TRUE(Has(fly.Preconditions(), BotCore::HasBrew()));
    EXPECT_TRUE(Has(fly.ExpectedResult(), BotCore::Dead(1002)));
    EXPECT_TRUE(Has(fly.ExpectedResult(), BotCore::HasBrew(false)));
    EXPECT_TRUE(Has(fly.ExpectedResult(), BotCore::Changed(BotCore::NumberOfGuid(world.mEntities[1].mGuid))));
    const BotCore::Lines lines = fly.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    for (const BotCore::Line& line : lines)
    {
        EXPECT_EQ(line[0].mBits, static_cast<u32>(Btn::eFartOrRoll));
        EXPECT_TRUE(line[1].mFact == BotCore::Flies(BotCore::kHisFart));
        EXPECT_EQ(line[2].mKind, BotCore::Step::Kind::eByItsPilot);
        EXPECT_TRUE(line[3].mFact == BotCore::FliesNothing());
        EXPECT_TRUE(line.back().mFact == BotCore::Dead(1002));
    }
    const auto live = [](const BotCore::Fact&) { return []() { return true; }; };
    const std::vector<LineStep> steps = BotCore::ToAskLine(BotCore::Who::Abe(), lines[0], map, live);
    const auto drives = [](const LineStep& step) { return step.mDrive != nullptr; };
    EXPECT_EQ(std::count_if(steps.begin(), steps.end(), drives), 1);
    // (no brew machine and none in him: there is nothing to fly)
    world.mEntities.erase(world.mEntities.begin());
    BotCore::PossibleActions none;
    BotCore::Fly::Find(BotCore::WorldView(world, StandingAt(map, 0), map), none);
    EXPECT_TRUE(none.All().empty());
}

// Without a chant (an orb on his screen would end that): he lets it go by the mine, runs back along the floor, short of nothing that kills him, and waits
TEST_F(BotCoreFlight, HeLeavesAFartByTheMineAndRunsBack)
{
    NavGraph map;
    map.Build(OneFloor());
    World world = ABrewAndAMine(2);
    world.mBrew = true;
    const s32 at = map.NodeAt(300, 260, false);
    const BotCore::WorldView view(world, StandingAt(map, at), map);
    BotCore::PossibleActions offers;
    BotCore::LeaveFart::Find(view, offers);
    ASSERT_EQ(TextsOf(offers), std::vector<std::string>{"Leave a fart by #1002"});
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::Dead(1002)));
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    const auto x = [&map](s32 cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mX; };
    for (const BotCore::Line& line : lines)
    {
        ASSERT_GE(line.size(), 3u);
        const BotCore::Step& back = line[line.size() - 2];
        EXPECT_EQ(line[line.size() - 3].mBits, static_cast<u32>(Btn::eFartOrRoll));
        EXPECT_EQ(back.mKind, BotCore::Step::Kind::eMoveTo);
        EXPECT_TRUE(x(back.mCell) < 552 - 100 || x(back.mCell) > 552);
        EXPECT_TRUE(line.back().mFact == BotCore::Dead(1002));
    }
    // (nothing in him and nothing to drink: none)
    BotCore::PossibleActions none;
    BotCore::LeaveFart::Find(BotCore::WorldView(ABrewAndAMine(0), StandingAt(map, at), map), none);
    EXPECT_TRUE(none.All().empty());
}

// A Slig on a ledge over his floor: the cloud goes off a little over his own floor and reaches it from below, but not on a ledge out of its reach
TEST_F(BotCoreFlight, HeLeavesAFartUnderTheLedgeOfASlig)
{
    for (const s32 ledge : {180, 120})
    {
        NavInput in = OneFloor();
        in.mLines.push_back(Line(500, ledge, 600, ledge, kFloor));
        NavGraph map;
        map.Build(in);
        World world = ABrewAndAMine(2);
        world.mBrew = true;
        Entity slig = MakeEntity(EntityKind::eSlig, 1003, 540, ledge - 60, 564, ledge);
        slig.mGuid = Guid::NewGuid();
        world.mEntities[1] = slig;
        const BotCore::WorldView view(world, StandingAt(map, map.NodeAt(300, 260, false)), map);
        BotCore::PossibleActions offers;
        BotCore::LeaveFart::Find(view, offers);
        ASSERT_EQ(TextsOf(offers), std::vector<std::string>{"Leave a fart by #1003"});
        EXPECT_EQ(offers.All()[0]->InputToPerform(view).empty(), ledge == 120) << ledge;
    }
}

// Of two machines he drinks at the one the air leads from to the thing, whichever the path has last (FeeCo's Terminal 1 has two rooms with one each)
TEST_F(BotCoreFlight, HeDrinksAtTheMachineAWayLeadsFrom)
{
    NavInput in = OneFloor();
    for (const NavLine& line : {Line(1290, 160, 1500, 160, kFloor), Line(1290, 60, 1500, 60, kFloor), Line(1290, 60, 1290, 160, kWall), Line(1500, 60, 1500, 160, kWall)})
    {
        in.mLines.push_back(line); // (a room with nothing open)
    }
    NavGraph map;
    map.Build(in);
    World world = ABrewAndAMine(2);
    Entity machine = MakeEntity(EntityKind::eBrewMachine, 3001, 1380, 120, 1404, 162);
    machine.mGuid = Guid::NewGuid();
    machine.mMore = 5;
    world.mEntities.push_back(machine);
    const BotCore::WorldView view(world, StandingAt(map, 0), map);
    ASSERT_FALSE(view.Air().StandsAt(3001).empty());
    BotCore::PossibleActions offers;
    BotCore::Fly::Find(view, offers);
    ASSERT_EQ(TextsOf(offers), std::vector<std::string>{"His fart blows up #1002"});
    EXPECT_TRUE(Has(offers.All()[0]->Preconditions(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eGiver, 1001})));
    // (with a brew in him, in the room it does not lead out of: he takes it to the machine from which it does)
    world.mBrew = true;
    BotCore::PossibleActions carried;
    BotCore::Fly::Find(BotCore::WorldView(world, StandingAt(map, map.NodeAt(1389, 160, false)), map), carried);
    ASSERT_EQ(TextsOf(carried), std::vector<std::string>{"His fart blows up #1002"});
    EXPECT_TRUE(Has(carried.All()[0]->Preconditions(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eGiver, 1001})));
}

// Two Sligs without trousers and the button only such a one can press: the nearer one, once the orb of its screen is gone. No Slig in a cage of its own above
TEST_F(BotCoreFlight, ANakedSligPressesItsButton)
{
    NavInput in = OneFloor();
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities = {MakeEntity(EntityKind::eNakedSlig, 2001, 300, 236, 324, 260), MakeEntity(EntityKind::eNakedSlig, 2002, 400, 236, 424, 260), MakeEntity(EntityKind::eNakedButton, 2003, 450, 236, 474, 260)};
    std::for_each(world.mEntities.begin(), world.mEntities.end(), [](Entity& e) { e.mGuid = Guid::NewGuid(); });
    world.mEntities[2].mSwitch = 30;
    const BotCore::WorldView view(world, StandingAt(map, map.NodeAt(300, 260, false)), map);
    EXPECT_TRUE(view.IsTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 2002})));
    EXPECT_TRUE(view.Levers().empty()); // (it is none of his)
    BotCore::PossibleActions offers;
    BotCore::NakedButton::Find(view, offers);
    ASSERT_EQ(TextsOf(offers), std::vector<std::string>{"Naked Slig#2002 presses button#2003"});
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::SwitchIs(30, 1)));
    EXPECT_EQ(offers.All()[0]->InputToPerform(view).size(), 1u);
    world.mEntities[1].mGone = true;
    world.mEntities[0].mY1 -= 150;
    world.mEntities[0].mY2 -= 150;
    BotCore::PossibleActions none;
    BotCore::NakedButton::Find(BotCore::WorldView(world, StandingAt(map, map.NodeAt(300, 260, false)), map), none);
    EXPECT_TRUE(TextsOf(none).empty());
}

// A flying Slig after him on his screen is with him as a Slog is: he can not wait where a line has brought him (FeeCo, path 7: below the trap door). On its round it is not
TEST_F(BotCoreFlight, AFlyingSligAfterHimIsWithHim)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    Entity flier = MakeEntity(EntityKind::eFlier, 2001, 300, 170, 324, 190);
    flier.mGuid = Guid::NewGuid();
    flier.mLive = true;
    flier.mLiveX = 312;
    flier.mLiveY = 180;
    for (const bool after : {false, true})
    {
        flier.mAfterHim = after;
        world.mEntities = {flier};
        EXPECT_EQ(BotCore::WayOn::AHunterIsWithHim(BotCore::WorldView(world, StandingAt(map, map.NodeAt(300, 260, false)), map)), after);
    }
}

// A lever on a ledge with no way up to it, a flying Slig over the floor
TEST_F(BotCoreFlight, AFlyingSligPullsTheLeverHeHasNoWayTo)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(450, 100, 610, 100, kFloor));
    NavGraph map;
    map.Build(in);
    World world;
    Entity flier = MakeEntity(EntityKind::eFlier, 2001, 300, 170, 324, 190);
    flier.mGuid = Guid::NewGuid();
    flier.mLive = true;
    flier.mLiveX = 312;
    flier.mLiveY = 180;
    Entity lever = MakeEntity(EntityKind::eLever, 2002, 520, 60, 544, 102);
    lever.mGuid = Guid::NewGuid();
    lever.mSwitch = 30;
    world.mEntities = {flier, lever};
    const BotCore::WorldView view(world, StandingAt(map, map.NodeAt(300, 260, false)), map);
    EXPECT_TRUE(view.IsTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 2001})));
    BotCore::PossibleActions offers;
    BotCore::Fly::Find(view, offers);
    const BotCore::Action* pull = OfferOf(offers, "Flier#2001 pulls lever#2002");
    ASSERT_NE(pull, nullptr);
    EXPECT_NE(OfferOf(offers, "Flier#2001 is let go"), nullptr);
    EXPECT_TRUE(Has(pull->ExpectedResult(), BotCore::SwitchIs(30, 1)));
    EXPECT_TRUE(Has(pull->ExpectedResult(), BotCore::Dead(2001)));
    EXPECT_TRUE(Has(pull->Keeps(view), BotCore::FlyerWhole()));
    const BotCore::Lines lines = pull->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_TRUE(lines[0][0].mFact == BotCore::Reached(2001)); // (the chant ends there)
    EXPECT_TRUE(lines[0][1].mFact == BotCore::Flies(2001));
    const auto byItsPilot = [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eByItsPilot; };
    EXPECT_EQ(std::count_if(lines[0].begin(), lines[0].end(), byItsPilot), 3); // (there, round, the key)
    EXPECT_TRUE(lines[0].back().mFact == BotCore::FliesNothing());
    // (one a spawner lets out: its switch first, and its death is no end of it)
    world.mEntities[0].mSpawner = true;
    world.mEntities[0].mSwitch = 31;
    world.mEntities[0].mLive = false;
    world.mEntities[0].mGone = true;
    BotCore::PossibleActions spawned;
    BotCore::Fly::Find(BotCore::WorldView(world, StandingAt(map, map.NodeAt(300, 260, false)), map), spawned);
    const BotCore::Action* called = OfferOf(spawned, "Flier#2001 pulls lever#2002");
    ASSERT_NE(called, nullptr);
    EXPECT_TRUE(Has(called->Preconditions(), BotCore::SwitchIs(31, 1)));
    EXPECT_FALSE(Has(called->ExpectedResult(), BotCore::Dead(2001)));
}

// It flies a round over two screens and is on the other one now: he waits for it where he is, on any screen it comes by again. Not where an orb would end his chant (the Barracks' path 1:
// each time it was a screen higher he climbed up after it, among three Sligs)
TEST_F(BotCoreFlight, AFlyingSligIsWaitedForOnAScreenOfItsRound)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(1274, 260, 1634, 260, kFloor));
    NavGraph map;
    map.Build(in);
    Entity flier = MakeEntity(EntityKind::eFlier, 2001, 1300, 170, 1324, 190);
    flier.mGuid = Guid::NewGuid();
    flier.mLive = true;
    flier.mLiveX = 1312;
    flier.mLiveY = 180;
    Entity orb = MakeEntity(EntityKind::eSecurityOrb, 8, 400, 180, 420, 200);
    orb.mGuid = Guid::NewGuid();
    orb.mCamera = 5;
    ASSERT_NE(map.CameraOf(312, 180), map.CameraOf(1312, 180));
    const auto isTakenFromHere = [&](const std::vector<Entity>& things) {
        World world;
        world.mEntities = things;
        return BotCore::WorldView(world, StandingAt(map, map.NodeAt(300, 260, false)), map).IsTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 2001}));
    };
    EXPECT_FALSE(isTakenFromHere({flier}));
    flier.mRound = {{1312, 180}, {800, 150}, {312, 180}};
    EXPECT_TRUE(isTakenFromHere({flier}));
    EXPECT_FALSE(isTakenFromHere({flier, orb}));
}

// An orb ends every chant on its screen, from whatever cell of it: a flying Slig over that screen is taken only once the orb is gone. An orb of another screen is nothing to it
// (FeeCo's last path: he asked it cell by cell, through a door and back, from 59 cells of one screen)
TEST_F(BotCoreFlight, NoFlyingSligIsTakenFromAScreenWhoseOrbIsStillThere)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    Entity flier = MakeEntity(EntityKind::eFlier, 2001, 300, 170, 324, 190);
    flier.mGuid = Guid::NewGuid();
    flier.mLive = true;
    flier.mLiveX = 312;
    flier.mLiveY = 180;
    Entity orb = MakeEntity(EntityKind::eSecurityOrb, 8, 400, 180, 420, 200);
    orb.mGuid = Guid::NewGuid();
    orb.mCamera = 5; // (no word of its screen: it is there, or will be)
    world.mEntities = {flier, orb};
    const auto needsItGone = [&]() {
        BotCore::PossibleActions offers;
        BotCore::Fly::Find(BotCore::WorldView(world, StandingAt(map, map.NodeAt(300, 260, false)), map), offers);
        const BotCore::Action* letGo = OfferOf(offers, "Flier#2001 is let go");
        return letGo && Has(letGo->Preconditions(), BotCore::Dead(8));
    };
    ASSERT_EQ(map.CameraOf(312, 180), map.CameraOf(410, 200));
    EXPECT_TRUE(needsItGone());
    world.mEntities[1].mGone = true;
    EXPECT_FALSE(needsItGone());
    world.mEntities[1].mGone = false;
    world.mEntities[1].mX1 += 4096; // (some screens further on)
    world.mEntities[1].mX2 += 4096;
    EXPECT_FALSE(needsItGone());
}

TEST_F(BotCoreFlight, WhatHeFliesIsReadAndTheChantIsOverWithIt)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    AbeState abe = StandingAt(map, 0);
    abe.mChanting = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::FliesNothing()));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::ChantOver()));
    world.mFlown.mLive = true;
    world.mFlown.mFart = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Flies(BotCore::kHisFart)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::FliesNothing()));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::ChantOver()));
    world.mFlown.mFart = false;
    world.mFlown.mId = 2001;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Reached(2001)));
    world.mFlown.mLive = false; // (it is being taken over, and takes no key yet)
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Reached(2001)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Flies(2001)));
    world.mFlown.mLive = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::Flies(2001)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::Flies(BotCore::kHisFart)));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::FlyerWhole()));
    world.mFlown.mHurt = true;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::FlyerWhole()));
}
