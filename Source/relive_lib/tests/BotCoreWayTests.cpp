#include "BotTestsShared.hpp"
#include "Bot/Planner/WaysAlike.hpp"
#include "Bot/Moves/ReckonedWays.hpp"
#include "Bot/Run/WayBack.hpp"
#include "Bot/Run/Film.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Actions/Sligs/Shoot.hpp"
#include "Bot/Actions/Use/Go.hpp"
#include "Bot/Actions/Sligs/EmptyKennel.hpp"
#include "Bot/Actions/Use/Exit.hpp"
#include "Bot/Moves/Hang.hpp"
#include "Bot/Moves/Line.hpp"
#include "Bot/Run/Owner.hpp"
#include "Bot/World/GameSide.hpp"
#include "Bot/Moves/PortalWay.hpp"
#include "Bot/Run/Runner.hpp"
#include "Bot/Actions/Mudokons/CallOff.hpp"
#include "Bot/Actions/Mudokons/LeadOn.hpp"
#include "Bot/Actions/Sligs/TakeOver.hpp"
#include "Bot/Actions/Scrabs/Crush.hpp"
#include "Bot/Actions/Sligs/DropOn.hpp"
#include "Bot/Actions/Mudokons/DropMud.hpp"
#include "Bot/Actions/Mudokons/Lead.hpp"
#include "Bot/Actions/Sligs/Ambush.hpp"
#include "Bot/Actions/Slogs/DrawOver.hpp"
#include "Bot/Actions/Items/Defuse.hpp"
#include "Bot/Actions/Scrabs/Lure.hpp"
#include "Bot/Actions/Slogs/Fry.hpp"
#include "Bot/Actions/Use/RunIn.hpp"
#include "Bot/Actions/Mudokons/Bring.hpp"
#include "Bot/Actions/Use/OpenPortal.hpp"
#include "Bot/Actions/Use/PullLever.hpp"
#include "Bot/Actions/Use/DashPull.hpp"
#include "Bot/Planner/Plan.hpp"
#include "Bot/Actions/Sligs/ShootBelow.hpp"
#include "Bot/World/Drops.hpp"
#include "Bot/Moves/Line.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/WorldViewPlaces.hpp"
#include "Bot/World/World.hpp"
#include "PsxDisplay.hpp"
#include <set>

// The core's ways and places: through Abe's own bird portals, round mines, past a wall, and what is heard from another floor.

namespace
{
const u32 kPortal = 4015;
const u32 kMud = 1007;

// Two floors one over the other on one screen (the upper of 250..400 at 160, the lower of 250..610 at 260; a screen shows 240 to 615 of its 1024)
NavInput TwoFloors()
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    return in;
}

// Abe's portal at 500 on the lower floor, entered from the left, that lets him out on the next screen
NavInput WithAbesPortal()
{
    NavInput in = TwoFloors();
    in.mLines.push_back(Line(1350, 260, 1600, 260, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 500, 250, 524, 274);
    portal.mId = kPortal;
    portal.mDestPath = -1;
    portal.mDir = 0;
    portal.mDestCamera = 7;
    in.mFeatures.push_back(portal);
    NavFeature exit = Feature(FeatureKind::ePortalExit, 1400, 250, 1424, 274);
    exit.mCamera = 7;
    in.mFeatures.push_back(exit);
    return in;
}

// The game's own test of who runs into a portal asks for the display's width, which only a running game has set
class BotCoreWays : public ::testing::Test
{
protected:
    void SetUp() override
    {
        mWidthBefore = gPsxDisplay.mWidth;
        gPsxDisplay.mWidth = 640;
    }
    void TearDown() override
    {
        gPsxDisplay.mWidth = mWidthBefore;
    }

private:
    decltype(gPsxDisplay.mWidth) mWidthBefore = 0;
};

s32 X(const NavGraph& map, BotCore::Cell cell)
{
    return map.Nodes()[static_cast<std::size_t>(cell)].mX;
}

World WithWorker(s32 portalTop)
{
    World world;
    Entity portal = MakeEntity(EntityKind::eBirdPortal, kPortal, 500, portalTop, 524, portalTop + 24);
    portal.mRescuePortal = true;
    portal.mGuid = Guid::NewGuid();
    world.mEntities.push_back(portal);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, kMud, 540, 240, 564, 260));
    return world;
}
} // namespace

TEST_F(BotCoreWays, AbesPortalIsChantedOpenFromWhereItsDovesStayThenHoppedIntoFromNearIt)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    s32 taken = 0;
    for (const NavEdge& edge : map.Edges())
    {
        if (edge.mKind != EdgeKind::ePortal || !BotCore::PortalWay::Taken(map, edge))
        {
            continue;
        }
        taken++;
        EXPECT_LE(X(map, edge.mFrom), 500 - 75); // (the doves mind him nearer: BirdPortal::ScaresDoves)
        std::vector<BotCore::Fact> asked;
        const std::vector<LineStep> steps = BotCore::PortalWay::Steps(map, edge, [&asked](const BotCore::Fact& fact) {
            asked.push_back(fact);
            return std::function<bool()>([]() { return true; });
        });
        ASSERT_EQ(steps.size(), 6u);
        EXPECT_EQ(steps[0].mUntilBits, static_cast<u32>(Btn::eChant));
        EXPECT_EQ(steps[1].mPrim.mKind, Prim::Kind::eMoveTo);
        EXPECT_GE(steps[1].mPrim.mX, 500 - 50); // a hop from here takes him in (Abe::kCellsAHopIntoAPortal)
        EXPECT_LT(steps[1].mPrim.mX, 500);
        EXPECT_EQ(steps[3].mPrim.mBits, static_cast<u32>(Btn::eHop));
        EXPECT_NEAR(X(map, edge.mTo), 1400 + 36, 13); // (its exit's left edge is 1400, he comes out to the right: a cell to the left of that, and a hop on)
        EXPECT_EQ(steps[4].mPrim.mX, X(map, edge.mTo));
        ASSERT_EQ(asked.size(), 2u);
        EXPECT_TRUE(asked[0] == BotCore::PortalOpen(kPortal));
        EXPECT_TRUE(asked[1] == BotCore::At(BotCore::Who::Abe(), edge.mTo));
    }
    EXPECT_GT(taken, 0);
}

TEST_F(BotCoreWays, AWayGoesThroughAbesPortalToAFloorNothingElseLeadsTo)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    const BotCore::WorldView view(map);
    const BotCore::Cell from = map.NodeAt(275, 260, false);
    const BotCore::Cell to = map.NodeAt(1500, 260, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    bool portal = false;
    for (const s32 edge : view.WayEdges(from, to))
    {
        portal = portal || map.Edges()[static_cast<std::size_t>(edge)].mKind == EdgeKind::ePortal;
    }
    EXPECT_TRUE(portal);
}

// A portal that a switch makes (a hand stone's): until it is made no way goes through it, and it is the thing that is named; the stone changes it
TEST_F(BotCoreWays, APortalItsSwitchHasNotMadeIsWhatBarsTheWay)
{
    NavInput in = WithAbesPortal();
    const auto portal = std::find_if(in.mFeatures.begin(), in.mFeatures.end(), [](const NavFeature& f) { return f.mKind == FeatureKind::ePortal; });
    portal->mSwitch = 198;
    portal->mGuid = Guid::NewGuid();
    const s32 index = static_cast<s32>(portal - in.mFeatures.begin());
    NavGraph map;
    map.Build(in);
    World world;
    AbeState abe;
    const BotCore::Cell from = map.NodeAt(275, 260, false);
    const BotCore::Cell to = map.NodeAt(1500, 260, false);
    const BotCore::WorldView before(world, abe, map);
    EXPECT_TRUE(before.WayEdges(from, to).empty());
    EXPECT_EQ(before.ThingsBefore(from, {to}), std::vector<s32>{index});
    const std::vector<u32> hangs = BotCore::HangingOn(world, map, 198);
    EXPECT_NE(std::find(hangs.begin(), hangs.end(), BotCore::NumberOfGuid(portal->mGuid)), hangs.end());
    world.mSwitches[198] = 1;
    const BotCore::WorldView made(world, abe, map);
    EXPECT_FALSE(made.WayEdges(from, to).empty());
    EXPECT_TRUE(made.ThingsBefore(from, {to}).empty());
}

// A mine in the cell his portal lets him out at has a switch of its own, which says nothing of the portal: it is there, no switch makes it, and the way through it is asked of the game
// (Paramonia's temple 2)
TEST_F(BotCoreWays, AMineWhereAPortalLetsHimOutIsNotThePortalsSwitch)
{
    NavInput in = WithAbesPortal();
    NavGraph plain;
    plain.Build(in);
    const auto through = std::find_if(plain.Edges().begin(), plain.Edges().end(), [](const NavEdge& edge) { return edge.mKind == EdgeKind::ePortal; });
    ASSERT_NE(through, plain.Edges().end());
    const s32 out = X(plain, through->mTo);
    NavFeature mine = Feature(FeatureKind::eHazard, out - 12, 240, out + 12, 262);
    mine.mSwitch = World::HazardSwitch(2000);
    in.mFeatures.push_back(mine);
    NavGraph map;
    map.Build(in);
    World world;
    Entity there = MakeEntity(EntityKind::eMine, 2000, out - 12, 240, out + 12, 262);
    there.mSwitch = mine.mSwitch;
    world.mEntities.push_back(there);
    const BotCore::WorldView view(world, AbeState(), map);
    s32 waits = 0;
    for (const NavEdge& edge : map.Edges())
    {
        s32 switchId = 0;
        s32 value = 0;
        if (edge.mKind == EdgeKind::ePortal && map.Condition(edge, &switchId, &value))
        {
            waits++;
            EXPECT_EQ(switchId, mine.mSwitch);
            EXPECT_FALSE(view.PortalIsNotThere(edge));
        }
    }
    EXPECT_GT(waits, 0); // (the way through it does wait for that switch)
}

// He hops out of his portal past the end of a floor that ends before the flight does, down to the one under it (the Stockyards' path 4)
TEST_F(BotCoreWays, OutOfHisPortalHeGoesPastAFloorThatEndsBeforeTheHopDoes)
{
    for (const s32 end : {1439, 1470})
    {
        NavInput in = WithAbesPortal();
        in.mLines[2] = Line(1350, 260, end, 260, 0);
        in.mLines.push_back(Line(1350, 360, 1700, 360, 0));
        NavGraph map;
        map.Build(in);
        const auto through = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& edge) { return edge.mKind == EdgeKind::ePortal; });
        ASSERT_NE(through, map.Edges().end());
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(through->mTo)].mY, end == 1439 ? 360 : 260);
    }
}

// Where the portal does not hear him (its doves mind him there) it is opened from another floor of its screen, where he goes first, before the way that leads through it
// (the Stockyards' path 4: from the ledge over the Slog)
TEST_F(BotCoreWays, HisPortalIsOpenedFromAnotherFloorOfItsScreenWhereItDoesNotHearHim)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, kPortal, 500, 250, 524, 274));
    const auto needsAt = [&](s32 x) {
        BotCore::WorldView view(world, AbeState(), map);
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(x, 260, false));
        EXPECT_EQ(BotCore::OpenPortal::OnTheWay(view, view.WayEdges(map.NodeAt(275, 260, false), map.NodeAt(1500, 260, false))), kPortal);
        BotCore::PossibleActions offers;
        BotCore::OpenPortal::Find(view, offers);
        return offers.All().size() == 1 ? offers.All()[0]->Preconditions() : BotCore::Facts();
    };
    EXPECT_EQ(needsAt(275), (BotCore::Facts{BotCore::BirdsAt(kPortal)}));
    EXPECT_EQ(needsAt(475), (BotCore::Facts{BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eChantFar, kPortal}), BotCore::BirdsAt(kPortal)}));
}

// The floor before it is too short to chant on, its doves mind him everywhere there: no way until it is opened from elsewhere on its screen, and then one
// (the Stockyards' path 1: with nobody to rescue there any more he could not leave the secret area)
TEST_F(BotCoreWays, APortalOnAFloorTooShortToChantOnIsAWayOnceItIsOpenedFromElsewhere)
{
    NavInput in = WithAbesPortal();
    in.mLines[1] = Line(440, 260, 610, 260, 0);
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, kPortal, 500, 250, 524, 274));
    BotCore::WorldView view(world, AbeState(), map);
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mStands.push_back({map.NodeAt(1500, 260, false), true});
    view.Add(lever);
    view.PretendAt(BotCore::Who::Abe(), map.NodeAt(465, 260, false));
    const BotCore::Go go(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 1});
    EXPECT_TRUE(go.InputToPerform(view).empty());
    BotCore::PossibleActions offers;
    BotCore::Go::Find(view, offers);
    EXPECT_TRUE(std::any_of(offers.All().begin(), offers.All().end(), [&go](const auto& offer) { return offer->Text().find(go.Text() + " by portal") == 0; }));
    view.SetTrue(BotCore::PortalOpen(kPortal));
    EXPECT_FALSE(go.InputToPerform(view).empty());
}

// Of a place beyond his portal the first cell is on a ledge he has no way on to, the next one on the floor below it: the way there with the portal opened first is offered all the
// same (the temple of Paramonia's path 2: the Mudokons sit over the tube he rolls through)
TEST_F(BotCoreWays, ThePortalOnTheWayIsSeenAlsoWhenThePlacesFirstCellHasNoWay)
{
    NavInput in = WithAbesPortal();
    in.mLines.push_back(Line(1480, 60, 1560, 60, 0));
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, kPortal, 500, 250, 524, 274));
    BotCore::WorldView view(world, AbeState(), map);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mTalkCells = {map.NodeAt(1500, 60, false), map.NodeAt(1500, 260, false)};
    ASSERT_GE(mud.mTalkCells[0], 0);
    ASSERT_GE(mud.mTalkCells[1], 0);
    view.Add(mud);
    view.PretendAt(BotCore::Who::Abe(), map.NodeAt(275, 260, false));
    ASSERT_LT(view.WalkFrames(map.NodeAt(275, 260, false), mud.mTalkCells[0]), 0);
    BotCore::PossibleActions offers;
    BotCore::Go::Find(view, offers);
    const bool offered = std::any_of(offers.All().begin(), offers.All().end(), [](const auto& action) { return action->Text() == "Go to place 0#7 by portal#" + std::to_string(kPortal) + " opened first"; });
    EXPECT_TRUE(offered);
}

// Into his portal that stands open he runs with no stop before it: who is after him has him at a stop. Shut, he stops to chant
TEST_F(BotCoreWays, IntoAPortalThatStandsOpenHeRunsWithNoStop)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    const BotCore::WorldView view(map);
    const std::vector<s32> way = view.WayEdges(map.NodeAt(275, 260, false), map.NodeAt(1500, 260, false));
    const auto stops = [&](bool open) {
        const BotCore::Line line = BotCore::WayLine(map, way, Gait::eRun, [open](u32) { return open; });
        return line.empty() ? -1 : line[0].mKind == BotCore::Step::Kind::eMoveTo ? 1 : 0;
    };
    EXPECT_EQ(stops(false), 1);
    EXPECT_EQ(stops(true), 0);
}

// Out of the path by a portal he hops in from beside it, or jumps in at a run from one cell farther off (over a mine that lies before it)
TEST_F(BotCoreWays, OutByAPortalHeHopsInOrJumpsInAtARun)
{
    NavInput in = WithAbesPortal();
    in.mFeatures[0].mDestPath = 20; // (it leads out of the path)
    NavGraph map;
    map.Build(in);
    ASSERT_FALSE(map.Exits().empty());
    const BotCore::Lines lines = BotCore::PortalWay::StepsOut(map, 0);
    ASSERT_EQ(lines.size(), 2u);
    ASSERT_EQ(lines[1].size(), 3u);
    EXPECT_EQ(lines[1][1].mKind, BotCore::Step::Kind::eRunJump);
    EXPECT_GE(X(map, lines[1][1].mCell), 500 - 75); // (Abe::kCellsARunJumpIntoAPortal)
    EXPECT_LT(X(map, lines[1][1].mCell), X(map, lines[0][1].mCell));
}

// Its floor is a ledge too short to chant on, all of it in reach of the doves: it is chanted open from the floor below, and then he climbs up and hops in
TEST_F(BotCoreWays, OutByAPortalOnAShortLedgeIsOpenedFromTheFloorBelow)
{
    for (const bool isShort : {false, true})
    {
        NavInput in = WithAbesPortal();
        in.mFeatures[0].mDestPath = 20;
        in.mLines[1] = Line(isShort ? 440 : 250, 260, 610, 260, 0);
        in.mLines.push_back(Line(250, 340, 610, 340, 0));
        NavGraph map;
        map.Build(in);
        ASSERT_FALSE(map.Exits().empty());
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, kPortal, 500, 250, 524, 274));
        BotCore::WorldView view(world, AbeState(), map);
        view.PretendAt(BotCore::Who::Abe(), map.NodeAt(590, 340, false));
        EXPECT_FALSE(view.CellsOf({BotCore::PlaceKind::eExit, 0}).empty());
        BotCore::PossibleActions offers;
        BotCore::Exit::Find(view, offers);
        const BotCore::Facts needs = offers.All()[0]->Preconditions();
        EXPECT_EQ(std::find(needs.begin(), needs.end(), BotCore::PortalOpen(kPortal)) != needs.end(), isShort);
        BotCore::PossibleActions opens;
        BotCore::OpenPortal::Find(view, opens);
        EXPECT_EQ(opens.All().size(), isShort ? 1u : 0u);
    }
}

// A blast or a shot on its screen scatters the doves of a portal that is not open (BirdPortal's idle state); the game makes them anew when its
// screen is loaded again: the exit by it needs them, and the cells off its screen are a place to go to
TEST_F(BotCoreWays, TheExitByAPortalNeedsItsBirdsAndTheCellsOffItsScreenAreAPlace)
{
    NavInput in = WithAbesPortal();
    in.mFeatures[0].mDestPath = 20; // (it leads out of the path)
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, kPortal, 500, 250, 524, 274));
    const BotCore::WorldView view(world, AbeState(), map);
    BotCore::PossibleActions offers;
    BotCore::Exit::Find(view, offers);
    s32 byThePortal = 0;
    for (const auto& offer : offers.All())
    {
        const BotCore::Facts needs = offer->Preconditions();
        byThePortal += std::find(needs.begin(), needs.end(), BotCore::BirdsAt(kPortal)) != needs.end() ? 1 : 0;
    }
    EXPECT_GT(byThePortal, 0);
    EXPECT_EQ(byThePortal, static_cast<s32>(map.Exits().size())); // (each way out of this map is by the portal)
    const std::vector<BotCore::Cell> off = view.CellsOf({BotCore::PlaceKind::eOffScreen, BotCore::OffScreenId(kPortal, true)});
    ASSERT_FALSE(off.empty());
    EXPECT_GT(X(map, off[0]), 1024);
    EXPECT_TRUE(view.CellsOf({BotCore::PlaceKind::eChant, kPortal}).empty()); // (no Mudokon is led to it)
}

TEST_F(BotCoreWays, APortalIsOpenWhenTheGameSaysSoOfThatPortal)
{
    World world = WithWorker(250);
    NavGraph map;
    map.Build(TwoFloors());
    const AbeState abe;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::PortalOpen(kPortal)));
    world.mOpenPortals.push_back(Guid::NewGuid()); // another one
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::PortalOpen(kPortal)));
    world.mOpenPortals.push_back(world.mEntities[0].mGuid);
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::PortalOpen(kPortal)));
}

// The Stock Yards' path 6: the TLV of the portal 1011 begins at its floor and ends 24 under it
TEST_F(BotCoreWays, ThePortalsFloorIsTheOneTheGamesRayMeetsNotTheTlvsBottom)
{
    NavGraph map;
    map.Build(TwoFloors());
    AbeState abe;
    const BotCore::WorldView view(WithWorker(260), abe, map);
    ASSERT_EQ(view.Portals().size(), 1u);
    EXPECT_FALSE(view.Portals()[0].mChantCells.empty());
    ASSERT_EQ(view.Mudokons().size(), 1u);
    EXPECT_TRUE(view.IsTrue(BotCore::StandsBy(kMud, kPortal))); // and a Mudokon the game has not made yet is by it where the data has it
}

TEST_F(BotCoreWays, HeCanChantAndSayHelloFromTheOtherFloorOfTheScreen)
{
    NavGraph map;
    map.Build(TwoFloors());
    AbeState abe;
    const BotCore::WorldView view(WithWorker(250), abe, map);
    const auto onUpper = [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mY == 160; };
    const std::vector<BotCore::Cell> far = view.CellsOf({BotCore::PlaceKind::eChantFar, kPortal});
    ASSERT_FALSE(far.empty());
    EXPECT_TRUE(std::all_of(far.begin(), far.end(), onUpper));
    const auto upper = std::count_if(map.Nodes().begin(), map.Nodes().end(), [](const NavNode& n) { return n.mY == 160; });
    EXPECT_EQ(static_cast<s32>(far.size()), static_cast<s32>(upper)); // every cell of it, not only the ones nearest the portal: the first he comes to is the soonest
    const std::vector<BotCore::Cell> own = view.CellsOf({BotCore::PlaceKind::eChant, kPortal});
    EXPECT_TRUE(std::none_of(own.begin(), own.end(), onUpper));
    const std::vector<BotCore::Cell> hello = view.CellsOf({BotCore::PlaceKind::eHello, kMud});
    ASSERT_FALSE(hello.empty());
    EXPECT_FALSE(onUpper(hello.front())); // its own floor first
    EXPECT_TRUE(onUpper(hello.back()));
}

TEST_F(BotCoreWays, HeSaysHelloFromAnotherFloorOnlyWhenItsOwnHasNoWay)
{
    NavGraph map;
    map.Build(TwoFloors());
    const World world = WithWorker(250);
    const BotCore::Go go(BotCore::Who::Abe(), {BotCore::PlaceKind::eHello, kMud});
    const auto endsAt = [&](s32 x, s32 y) {
        AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mX = x;
        abe.mY = y;
        const BotCore::WorldView view(world, abe, map);
        std::set<s32> floors;
        for (std::size_t variant = 0; variant < go.InputToPerform(view).size(); variant++)
        {
            floors.insert(map.Nodes()[static_cast<std::size_t>(go.EndCell(view, variant))].mY);
        }
        return floors;
    };
    EXPECT_EQ(endsAt(275, 260), (std::set<s32>{260}));  // on its floor: no other floor is tried
}

TEST_F(BotCoreWays, ChantingFromAnotherFloorCostsMoreThanFromThePortalsOwn)
{
    NavGraph map;
    map.Build(TwoFloors());
    AbeState abe;
    BotCore::PossibleActions offers;
    BotCore::FindAll(BotCore::WorldView(WithWorker(250), abe, map), offers);
    const auto cost = [&](const std::string& text) {
        const auto found = std::find_if(offers.All().begin(), offers.All().end(), [&text](const auto& a) { return a->Text() == text; });
        return found == offers.All().end() ? -1 : (*found)->Cost(map);
    };
    const s32 own = cost("Rescue Mudokon#1007 via portal#4015");
    EXPECT_GT(own, 0);
    EXPECT_GT(cost("Rescue Mudokon#1007 via portal#4015 from another floor"), own);
}

TEST_F(BotCoreWays, AWayRoundAMineComesBeforeTheOneThroughItAndIsStraightOnceTheMineIsGone)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    NavFeature mine = Feature(FeatureKind::eHazard, 400, 80, 424, 104);
    mine.mSwitch = World::HazardSwitch(2000);
    in.mFeatures.push_back(mine);
    NavGraph map;
    map.Build(in);
    World world;
    Entity there = MakeEntity(EntityKind::eMine, 2000, 400, 80, 424, 104);
    there.mSwitch = mine.mSwitch;
    world.mEntities.push_back(there);
    const auto through = [&map](const BotCore::WorldView& view) {
        const std::vector<s32> way = view.WayEdges(map.NodeAt(300, 100, false), map.NodeAt(550, 100, false));
        EXPECT_FALSE(way.empty());
        return std::any_of(way.begin(), way.end(), [&map](s32 e) { return map.Edges()[static_cast<std::size_t>(e)].mClear >= 0; });
    };
    AbeState abe;
    EXPECT_FALSE(through(BotCore::WorldView(world, abe, map)));
    world.mEntities[0].mGone = true;
    const BotCore::WorldView gone(world, abe, map);
    const std::vector<s32> way = gone.WayEdges(map.NodeAt(300, 100, false), map.NodeAt(550, 100, false));
    EXPECT_TRUE(std::all_of(way.begin(), way.end(), [&map](s32 e) { return map.Edges()[static_cast<std::size_t>(e)].mKind == EdgeKind::eWalk; }));
}

// A stretch of floor that Slogs walk is theirs while one is after him on that floor. One that is after him on another floor at the same height does not come there
// (Bonewerkz 4: the Slogs of the third and fourth boilers hunted, and the room of the fifth, at their height and two screens on, was shut to him for good)
TEST_F(BotCoreWays, ASlogAfterHimOnAnotherFloorAtThatHeightIsNotOnThisOne)
{
    World world;
    World::SlogFloor stretch;
    stretch.mSwitch = World::SlogFloorSwitch(1240, 6);
    stretch.mX1 = 2250;
    stretch.mX2 = 2624;
    stretch.mFloorX1 = 2175;
    stretch.mFloorX2 = 3000;
    stretch.mFloorY = 1240;
    world.mSlogFloors.push_back(stretch);
    SlogAt slog;
    slog.mX = 1843;
    slog.mY = 1239;
    slog.mChasing = true;
    world.mSlogs.push_back(slog);
    EXPECT_EQ(world.Switch(stretch.mSwitch), 1);
    world.mSlogs[0].mX = 2900; // (on that floor, a screen on from the stretch: it comes along it)
    EXPECT_EQ(world.Switch(stretch.mSwitch), 0);
}

// A door that its switch keeps shut lets him out where a mine lies: the mine and the door both bar the way, and both are named (Bonewerkz 4: the door of the fifth
// boiler opens on a floor where Slogs come, and only that floor was named, so the wheels that open the door were never asked for)
TEST_F(BotCoreWays, AShutDoorIsNamedWithWhatStandsWhereItLetsHimOut)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mLines.push_back(Line(0, 300, 800, 300, 0));
    NavFeature door = Feature(FeatureKind::eDoor, 400, 80, 424, 100);
    door.mA = 1;
    door.mB = 2;
    door.mDestCamera = 0;
    door.mSwitch = 152;
    door.mStartClosed = true;
    door.mGuid = Guid::NewGuid();
    NavFeature out = Feature(FeatureKind::eDoor, 400, 280, 424, 300);
    out.mA = 2;
    out.mB = 1;
    out.mDestCamera = 0;
    NavFeature mine = Feature(FeatureKind::eHazard, 402, 280, 422, 302);
    mine.mSwitch = 88;
    in.mFeatures = {door, out, mine};
    NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(300, 100, false);
    const BotCore::Cell to = map.NodeAt(550, 300, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    const auto through = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eDoor && e.mFeature == 0; });
    ASSERT_NE(through, map.Edges().end());
    ASSERT_EQ(through->mClear, 2);
    BotCore::WorldView view(map);
    std::vector<s32> things = view.ThingsBefore(from, {to});
    std::sort(things.begin(), things.end());
    EXPECT_EQ(things, (std::vector<s32>{0, 2}));
    view.SetTrue(BotCore::SwitchIs(152, 1));
    EXPECT_EQ(view.ThingsBefore(from, {to}), std::vector<s32>{2});
}

// A door of the path that a switch keeps shut is no way while it is: the map names it as what bars the way, and what hangs on the switch two levers set
// between them (a syncer of their two switches) hangs on each of them (Exoddus' Mines, Tunnel 3)
TEST_F(BotCoreWays, AShutDoorOfThePathBarsTheWayAndHangsOnTheLeversThatOpenItTogether)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mLines.push_back(Line(0, 300, 800, 300, 0));
    NavFeature door = Feature(FeatureKind::eDoor, 400, 80, 424, 100);
    door.mA = 1;
    door.mB = 2;
    door.mDestCamera = 0;
    door.mSwitch = 152;
    door.mStartClosed = true;
    door.mGuid = Guid::NewGuid();
    NavFeature out = Feature(FeatureKind::eDoor, 400, 280, 424, 300);
    out.mA = 2;
    out.mB = 1;
    out.mDestCamera = 0;
    in.mFeatures = {door, out};
    NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(300, 100, false);
    const BotCore::Cell to = map.NodeAt(550, 300, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    World world;
    Entity all = MakeEntity(EntityKind::eSwitchLogic, 9, 0, 0, 24, 24);
    all.mSwitch = 152;
    all.mInputs[0] = 150;
    all.mInputs[1] = 151;
    world.mEntities.push_back(all);
    AbeState abe;
    {
        const BotCore::WorldView shut(world, abe, map);
        EXPECT_TRUE(shut.WayEdges(from, to).empty());
        const std::vector<s32> things = shut.ThingsBefore(from, {to});
        ASSERT_EQ(things.size(), 1u);
        EXPECT_EQ(map.Input().mFeatures[static_cast<std::size_t>(things[0])].mKind, FeatureKind::eDoor);
        const std::vector<u32> hangs = BotCore::HangingOn(world, map, 150);
        EXPECT_EQ(hangs, std::vector<u32>{BotCore::NumberOfGuid(door.mGuid)});
        EXPECT_TRUE(BotCore::HangingOn(world, map, 149).empty());
    }
    world.mSwitches[152] = 1;
    const BotCore::WorldView open(world, abe, map);
    EXPECT_FALSE(open.WayEdges(from, to).empty());
}

// The gate on the short way to a lever is the one that lever opens: that is no way. The way round it, over the ledge, has another gate, with its lever on his side: that
// gate is what bars him. Where nothing known turns the first gate it stays the thing before him
TEST_F(BotCoreWays, AGateThatOnlyTheLeverBehindItOpensIsNoWayToThatLever)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    in.mLines.push_back(Line(300, 160, 560, 160, 0));
    NavFeature up = Feature(FeatureKind::eHoist, 300, 160, 324, 260);
    up.mDir = 2;
    NavFeature down = Feature(FeatureKind::eHoist, 536, 160, 560, 260);
    down.mDir = 2;
    NavFeature below = Feature(FeatureKind::eBarrier, 450, 200, 474, 260);
    below.mSwitch = 9;
    NavFeature above = Feature(FeatureKind::eBarrier, 450, 100, 474, 160);
    above.mSwitch = 8;
    for (NavFeature* gate : {&below, &above})
    {
        gate->mStartClosed = true;
        gate->mSolid = true;
        gate->mGuid = Guid::NewGuid();
    }
    in.mFeatures = {up, down, below, above};
    NavGraph map;
    map.Build(in);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 340;
    abe.mY = 260;
    for (const bool known : {true, false})
    {
        World world;
        Entity far = MakeEntity(EntityKind::eLever, 1, 560, 240, 614, 260);
        far.mSwitch = known ? 9 : 7;
        Entity near = MakeEntity(EntityKind::eLever, 2, 250, 240, 299, 260);
        near.mSwitch = 8;
        world.mEntities = {far, near};
        const BotCore::WorldView view(world, abe, map);
        ASSERT_EQ(view.Levers().size(), 2u);
        std::vector<BotCore::Cell> to;
        for (const BotCore::Lever::Stand& stand : view.Levers()[0].mStands)
        {
            to.push_back(stand.mCell);
        }
        ASSERT_FALSE(to.empty());
        EXPECT_EQ(view.ThingsBefore(view.CellOf(BotCore::Who::Abe()), to), std::vector<s32>{known ? 3 : 2});
    }
}

// A mine in the cell of a door that stands open: the mine is what bars the way, and once it is gone nothing does (FeeCo's Terminal 1)
TEST_F(BotCoreWays, AMineInADoorsCellIsWhatBarsTheWay)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mLines.push_back(Line(0, 300, 800, 300, 0));
    NavFeature door = Feature(FeatureKind::eDoor, 400, 80, 424, 100);
    door.mA = 1;
    door.mB = 2;
    door.mDestCamera = 0;
    NavFeature out = Feature(FeatureKind::eDoor, 400, 280, 424, 300);
    out.mA = 2;
    out.mB = 1;
    out.mDestCamera = 0;
    NavFeature mine = Feature(FeatureKind::eHazard, 400, 80, 424, 104);
    mine.mId = 5;
    mine.mSwitch = 4005;
    in.mFeatures = {door, out, mine};
    NavGraph map;
    map.Build(in);
    const BotCore::Cell from = map.NodeAt(300, 100, false);
    const BotCore::Cell to = map.NodeAt(550, 300, false);
    World world;
    AbeState abe;
    const std::vector<s32> things = BotCore::WorldView(world, abe, map).ThingsBefore(from, {to});
    ASSERT_EQ(things.size(), 1u);
    EXPECT_EQ(map.Input().mFeatures[static_cast<std::size_t>(things[0])].mKind, FeatureKind::eHazard);
}

// However many things lie on a way it stays a way (each is blown up in its turn): Exoddus' Mines have forty mines in one tunnel
TEST_F(BotCoreWays, AWayOverFortyMinesIsStillAWay)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 2400, 100, 0));
    World world;
    for (s32 i = 0; i < 40; i++)
    {
        const s32 x = 400 + i * 50;
        NavFeature mine = Feature(FeatureKind::eHazard, x, 80, x + 24, 104);
        mine.mSwitch = World::HazardSwitch(2000 + i);
        in.mFeatures.push_back(mine);
        Entity there = MakeEntity(EntityKind::eMine, static_cast<u32>(2000 + i), x, 80, x + 24, 104);
        there.mSwitch = mine.mSwitch;
        world.mEntities.push_back(there);
    }
    NavGraph map;
    map.Build(in);
    AbeState abe;
    const BotCore::WorldView view(world, abe, map);
    const s32 frames = view.WalkFrames(map.NodeAt(300, 100, false), map.NodeAt(2380, 100, false));
    EXPECT_GE(frames, 0);
    EXPECT_TRUE(BotCore::WorldView::GoesThroughAThing(frames));
}

TEST_F(BotCoreWays, AfterAFallHeWalksToTheCellTheWayGoesOnFrom)
{
    NavEdge edge;
    edge.mKind = EdgeKind::eFall;
    edge.mTo = 5;
    NavNode to;
    to.mX = 5360;
    const auto live = [](const BotCore::Fact&) { return std::function<bool()>([]() { return true; }); };
    const std::vector<LineStep> steps = BotCore::EdgeSteps(edge, to, live);
    ASSERT_GE(steps.size(), 2u);
    EXPECT_EQ(steps[steps.size() - 2].mPrim.mKind, Prim::Kind::eMoveTo);
    EXPECT_EQ(steps[steps.size() - 2].mPrim.mX, 5360);
    EXPECT_EQ(steps[steps.size() - 3].mUntilBits, 0u); // (he stands on that floor)
    EXPECT_EQ(steps[steps.size() - 4].mUntilBits, static_cast<u32>(Btn::eUp)); // (it may end with his hands on a ledge: up is held until he pulls himself up)
}

TEST_F(BotCoreWays, AHopThatEndsHangingOverALowerFloorLetsGoWithDownHeld)
{
    NavInput in;
    in.mLines = {Line(0, 100, 400, 100, 0), Line(500, 240, 900, 240, 0)};
    NavGraph map;
    map.Build(in);
    NavEdge hop;
    hop.mKind = EdgeKind::eHop;
    hop.mHung = true;
    hop.mFeature = -1;
    hop.mFrom = map.NodeAt(300, 100, false);
    hop.mTo = map.NodeAt(600, 240, false);
    ASSERT_GE(hop.mFrom, 0);
    ASSERT_GE(hop.mTo, 0);
    EXPECT_TRUE(BotCore::Hang::LetsGo(map, hop));
    const auto live = [](const BotCore::Fact&) { return std::function<bool()>([]() { return true; }); };
    const std::vector<LineStep> steps = BotCore::Hang::LetGoSteps(hop, live);
    ASSERT_EQ(steps.size(), 4u);
    EXPECT_EQ(steps[1].mPrim.mKind, Prim::Kind::ePress);
    EXPECT_EQ(steps[3].mUntilBits, static_cast<u32>(Btn::eDown));
    hop.mTo = map.NodeAt(300, 100, false);
    EXPECT_FALSE(BotCore::Hang::LetsGo(map, hop)); // (a ledge level with it is pulled up on to)
}

TEST(BotCoreFacts, EveryKindOfPlaceHasANameInTheLog)
{
    for (u32 kind = 0; kind < static_cast<u32>(BotCore::PlaceKind::eCount); kind++)
    {
        const std::string text = BotCore::FactText(BotCore::In(BotCore::Who::Abe(), {static_cast<BotCore::PlaceKind>(kind), 3}));
        // (the mount's place is one: it has no id of its own)
        EXPECT_NE(text.find(static_cast<BotCore::PlaceKind>(kind) == BotCore::PlaceKind::eMount ? "#0)=1" : "#3)=1"), std::string::npos) << text;
    }
}

// A portal beside the left edge of its screen: who comes in from the left is on top of its doves, so only the right side is "off the screen" for it
TEST_F(BotCoreWays, OffTheScreenIsWhereHeComesBackFromWithoutScaringTheBirds)
{
    NavInput in;
    in.mLines.push_back(Line(240, 260, 3000, 260, 0));
    NavGraph map;
    map.Build(in);
    World world;
    Entity portal = MakeEntity(EntityKind::eBirdPortal, kPortal, 1291, 240, 1315, 264);
    portal.mRescuePortal = true;
    portal.mGuid = Guid::NewGuid();
    world.mEntities.push_back(portal);
    const BotCore::WorldView view(world, AbeState(), map);
    ASSERT_EQ(view.Portals().size(), 1u);
    ASSERT_FALSE(view.Portals()[0].mChantCells.empty());
    ASSERT_FALSE(view.Portals()[0].mOffCells.empty());
    s32 leftOfIt = 0;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        leftOfIt += map.Nodes()[i].mX < 1291 && map.CameraOf(map.Nodes()[i].mX, 240) != map.CameraOf(1303, 240) ? 1 : 0;
    }
    ASSERT_GT(leftOfIt, 0); // (there are cells off the screen on the left: they are left out)
    for (const BotCore::Cell cell : view.Portals()[0].mOffCells)
    {
        EXPECT_GT(X(map, cell), 1303);
    }
}

// Two floors with a gap between them; below the gap another, and the portal's floor lower still
TEST(BotCoreDrops, AFollowerIsCalledOffTheEndOfItsFloorFromBeyondTheEdgeUntilItIsOnThePortalsFloor)
{
    NavInput in;
    in.mLines.push_back(Line(250, 110, 350, 110, 0));
    in.mLines.push_back(Line(425, 110, 610, 110, 0));
    in.mLines.push_back(Line(300, 160, 475, 160, 0));
    in.mLines.push_back(Line(450, 210, 610, 210, 0));
    NavGraph map;
    map.Build(in);
    const auto stretch = [&map](s32 x, s32 y) { return BotCore::Drops::StretchOf(map, map.NodeAt(x, y, false)); };
    const s32 high = stretch(300, 110);
    const s32 middle = stretch(400, 160);
    const s32 low = stretch(550, 210);
    ASSERT_NE(high, middle);
    ASSERT_NE(middle, low);
    const std::vector<BotCore::Drop> drops = BotCore::Drops::OnTheWay(BotCore::Drops::Find(map), {high}, {low});
    std::vector<BotCore::Drop> used;
    for (const BotCore::Drop& drop : drops)
    {
        if (drop.mEdge >= 0 && drop.mFrom == high)
        {
            used.push_back(drop);
        }
    }
    ASSERT_EQ(used.size(), 1u);
    EXPECT_FALSE(used[0].mLeft);
    EXPECT_EQ(used[0].mTo, middle);
    for (const BotCore::Cell cell : BotCore::Drops::Beyond(map, used[0]))
    {
        EXPECT_GT(map.Nodes()[static_cast<std::size_t>(cell)].mX, 325);
    }
    // it is called twice: until it waits in the last cell, then off it
    const BotCore::CallOff call(7, 0, used[0], false);
    const BotCore::WorldView view(map);
    const BotCore::Lines lines = call.InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    ASSERT_EQ(lines[0].size(), 3u);
    EXPECT_EQ(lines[0][0].mFact, BotCore::WaitsAt(7, used[0].mEdge));
    EXPECT_EQ(lines[0][2].mFact, BotCore::StandsOn(7, middle));
    EXPECT_EQ(BotCore::Lead(7, 9, true, 1, low).Preconditions().back(), BotCore::StandsOn(7, low));
}

// Its floor goes on to the next screen and ends there: called from beyond the edge it does not hear him, it is on another screen. It is led on to that screen first, and
// called as one that follows; on the screen of the edge it is called by a hello as before
TEST(BotCoreDrops, AMudokonOnAnotherScreenThanTheEndOfItsFloorIsLedOnToItBeforeItIsCalledOff)
{
    NavInput in;
    in.mLines.push_back(Line(240, 110, 1400, 110, 0));
    in.mLines.push_back(Line(1350, 210, 1640, 210, 0));
    NavGraph map;
    map.Build(in);
    const auto offered = [&map](s32 mudX) {
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = map.NodeAt(mudX, 110, false);
        mud.mTalkCells = {mud.mCell};
        view.Add(mud);
        BotCore::Portal portal;
        portal.mId = 9;
        portal.mChantCells = {map.NodeAt(1550, 210, false)};
        view.Add(portal);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), mud.mCell));
        view.NoteDrops();
        view.Refresh();
        BotCore::PossibleActions offers;
        BotCore::CallOff::Find(view, offers);
        BotCore::LeadOn::Find(view, offers);
        std::string texts;
        for (const auto& action : offers.All())
        {
            texts += action->Text().substr(0, action->Text().find('#')) + (action->Text().find("following") != std::string::npos ? " following" : "") + "|";
        }
        const BotCore::Lines lines = offers.All().empty() ? BotCore::Lines() : offers.All().back()->InputToPerform(view);
        EXPECT_FALSE(lines.empty());
        EXPECT_EQ(offers.All().back()->ExpectedResult().back(), BotCore::Following(7));
        EXPECT_TRUE(mudX > 1024 || lines[0].back().mFact == BotCore::WaitsOnScreen(7, map.CameraOf(1350, 110)));
        return texts;
    };
    ASSERT_NE(map.CameraOf(300, 110), map.CameraOf(1350, 110));
    ASSERT_EQ(BotCore::Drops::StretchOf(map, map.NodeAt(300, 110, false)), BotCore::Drops::StretchOf(map, map.NodeAt(1350, 110, false)));
    EXPECT_EQ(offered(300), "Call Mudokon|Call Mudokon following|Lead Mudokon|");
    // (it is there when it waits for a word on that screen, not where it was called)
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 7, 290, 90, 310, 110));
    Entity& mud = world.mEntities.back();
    mud.mLive = true;
    mud.mWaitsForAWord = true;
    mud.mLiveY = 110;
    for (const s32 x : {300, 1350})
    {
        mud.mLiveX = x;
        EXPECT_TRUE(BotCore::WorldView::LiveMudokon(world, map, BotCore::WaitsForAWord(7)));
        EXPECT_EQ(BotCore::WorldView::LiveMudokon(world, map, BotCore::WaitsOnScreen(7, map.CameraOf(1350, 110))), x == 1350);
    }
    EXPECT_EQ(offered(1300), "Call Mudokon|Call Mudokon following|");
}

// From the end of its floor his way to beyond the edge goes round over another screen, and one that follows walks after him meanwhile: it is led on, told to wait there, and
// called off by a new hello. Where he needs not leave its screen it is called as one that follows (the Stockyards' path 2, where he went to and fro for 600,000 turns)
TEST(BotCoreDrops, AMudokonHeHasToLeaveForAWhileIsToldToWaitAtTheEndOfItsFloor)
{
    for (const bool leaves : {true, false})
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = leaves ? 240 : 480;
        in.mLines.push_back(Line(240, 160, 1300, 160, 0));
        if (leaves) // (the floor below is on another screen, and from there he comes up to the ledge beyond the end)
        {
            in.mLines.push_back(Line(1264, 300, 1640, 300, 0));
            in.mLines.push_back(Line(1550, 200, 1640, 200, 0));
            NavFeature hoist = Feature(FeatureKind::eHoist, 1551, 200, 1575, 300);
            hoist.mDir = 2;
            in.mFeatures.push_back(hoist);
        }
        else
        {
            in.mLines.push_back(Line(1264, 260, 1640, 260, 0));
        }
        NavGraph map;
        map.Build(in);
        BotCore::WorldView view(map);
        BotCore::Mudokon mud;
        mud.mId = 7;
        mud.mCell = map.NodeAt(300, 160, false);
        mud.mTalkCells = {mud.mCell};
        view.Add(mud);
        BotCore::Portal portal;
        portal.mId = 9;
        portal.mChantCells = {map.NodeAt(1550, leaves ? 300 : 260, false)};
        view.Add(portal);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), mud.mCell));
        view.NoteDrops();
        view.Refresh();
        BotCore::PossibleActions offers;
        BotCore::CallOff::Find(view, offers);
        BotCore::LeadOn::Find(view, offers);
        BotCore::Halt::Find(view, offers);
        std::string texts;
        for (const auto& action : offers.All())
        {
            texts += action->Text() + "|";
        }
        const std::string led = leaves ? "Lead Mudokon#7 on to edge#0|Tell Mudokon#7 to wait|" : "Call Mudokon#7 off edge#0 (following)|Lead Mudokon#7 on to edge#0|";
        EXPECT_EQ(texts, "Call Mudokon#7 off edge#0|" + led);
    }
    const BotCore::Halt halt(7, 3);
    const BotCore::Line line = halt.InputToPerform(BotCore::WorldView(NavGraph())).at(0);
    EXPECT_EQ(line.back().mFact, BotCore::NobodyListens());
    EXPECT_EQ(line[line.size() - 2].mFact, (BotCore::Fact{BotCore::Following(7).mKey, 0}));
    EXPECT_EQ(BotCore::CallOff(7, 0, BotCore::Drop(), true, 3).Preconditions().back(), BotCore::BidesOn(7, 3)); // (by a hello from there: it has to be on that screen)
    EXPECT_EQ(halt.Preconditions().back(), BotCore::BidesOn(7, 3));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 7, 290, 90, 310, 110));
    world.mEntities.back().mLive = true;
    world.mEntities.back().mLiveX = 300;
    world.mEntities.back().mLiveY = 110;
    NavInput in;
    in.mLines.push_back(Line(240, 110, 1400, 110, 0));
    NavGraph map;
    map.Build(in);
    EXPECT_TRUE(BotCore::WorldView::LiveMudokon(world, map, BotCore::BidesOn(7, map.CameraOf(300, 110)))); // (it listens to nobody, and is there)
    EXPECT_FALSE(BotCore::WorldView::LiveMudokon(world, map, BotCore::BidesOn(7, map.CameraOf(1350, 110))));
    // (each wait of the line comes true in the game: that it follows him no more is a fact too, and it is read)
    for (const bool follows : {true, false})
    {
        world.mEntities.back().mComesWithHim = follows;
        world.mEntities.back().mAlerted = follows;
        EXPECT_EQ(BotCore::WorldView::Live(world, AbeState(), map, line[line.size() - 2].mFact), !follows);
        EXPECT_EQ(BotCore::WorldView::Live(world, AbeState(), map, line.back().mFact), !follows);
        EXPECT_EQ(BotCore::WorldView::Live(world, AbeState(), map, BotCore::Following(7)), follows);
    }
}

// A lever whose switch opens a trap door in the floor a Slig walks on: pulled until the Slig is dead. A lever of another switch, or a Slig of another floor: none
TEST(BotCoreDropOn, ASligIsDroppedThroughTheTrapDoorOfItsOwnFloor)
{
    NavInput in = TwoFloors();
    NavFeature door = Feature(FeatureKind::eTrapDoor, 300, 160, 350, 180);
    door.mSwitch = 15;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mSwitch = 15;
    lever.mStands.push_back({map.NodeAt(275, 160, false), true});
    view.Add(lever);
    lever.mId = 2;
    lever.mSwitch = 16;
    view.Add(lever);
    BotCore::Sligger slig;
    slig.mId = 5;
    slig.mFloorCell = map.NodeAt(375, 160, false);
    ASSERT_GE(slig.mFloorCell, 0);
    view.Add(slig);
    slig.mId = 6;
    slig.mFloorCell = map.NodeAt(500, 260, false);
    view.Add(slig);
    BotCore::PossibleActions offers;
    BotCore::DropOn::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Drop Slig#5 by lever#1");
    EXPECT_EQ(offers.All()[0]->InputToPerform(view)[0].back().mFact, BotCore::Dead(5));
}

// A Mudokon that walks on past him, on the floor a lever's trap door is in: it is called from the lever's stand and dropped to the floor below. One that
// stops by him, or one of another floor, is not
TEST(BotCoreDropMud, AMudokonThatWalksOnIsDroppedThroughTheTrapDoorOfItsFloor)
{
    NavInput in = TwoFloors();
    NavFeature door = Feature(FeatureKind::eTrapDoor, 300, 160, 350, 180);
    door.mSwitch = 15;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mSwitch = 15;
    lever.mStands.push_back({map.NodeAt(275, 160, false), true});
    view.Add(lever);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mCell = map.NodeAt(262, 160, false);
    ASSERT_GE(mud.mCell, 0);
    mud.mWalksOn = true;
    view.Add(mud);
    mud.mId = 8;
    mud.mWalksOn = false;
    view.Add(mud);
    mud.mId = 9;
    mud.mWalksOn = true;
    mud.mCell = map.NodeAt(500, 260, false);
    view.Add(mud);
    BotCore::PossibleActions offers;
    BotCore::DropMud::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 2u);
    EXPECT_EQ(offers.All()[0]->Text(), "Call Mudokon#7 to lever#1");
    EXPECT_EQ(offers.All()[0]->ExpectedResult(), BotCore::Facts{BotCore::Following(7)});
    EXPECT_EQ(offers.All()[1]->Text(), "Drop Mudokon#7 by lever#1");
    const s32 below = BotCore::Drops::StretchOf(map, map.NodeAt(500, 260, false));
    EXPECT_EQ(offers.All()[1]->ExpectedResult(), BotCore::Facts{BotCore::StandsOn(7, below)});
    EXPECT_EQ(offers.All()[1]->Preconditions()[1], BotCore::Following(7));
    EXPECT_EQ(offers.All()[1]->InputToPerform(view)[0].back().mFact, BotCore::StandsOn(7, below));
    EXPECT_TRUE(offers.All()[1]->IsAMatterOfWhen());
    // (with a portal of the floor below in the game's reach of where it lands, the line waits until it stands by it: it is on that floor's cells before it has landed)
    const std::vector<u32> by = {31};
    const BotCore::DropMud toAPortal(lever, 7, BotCore::Drops::StretchOf(map, mud.mCell), below, by);
    EXPECT_EQ(toAPortal.InputToPerform(view)[0].back().mFact, BotCore::StandsBy(7, 31));
    EXPECT_EQ(toAPortal.ExpectedResult(), (BotCore::Facts{BotCore::StandsOn(7, below), BotCore::StandsBy(7, 31)}));
}

// A lever whose switch sets a saw going in the floor a Slig walks on is offered the same way; for a Slig of another floor it is not
TEST(BotCoreDropOn, ASligIsCutUpByTheSawOfItsOwnFloor)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mSwitch = 15;
    lever.mSaws.push_back(map.NodeAt(325, 160, false));
    view.Add(lever);
    BotCore::Sligger slig;
    slig.mId = 5;
    slig.mFloorCell = map.NodeAt(375, 160, false);
    view.Add(slig);
    slig.mId = 6;
    slig.mFloorCell = map.NodeAt(500, 260, false);
    view.Add(slig);
    BotCore::PossibleActions offers;
    BotCore::DropOn::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Drop Slig#5 by lever#1");
}

// The lever's trap door shuts by itself: he pulls and runs to the side of the door, with nothing in between, until he stands under it
TEST(BotCoreRunIn, HePullsAndRunsUntilHeIsUnderTheDoor)
{
    NavInput in = TwoFloors();
    NavFeature door = Feature(FeatureKind::eTrapDoor, 325, 160, 375, 180);
    door.mSwitch = 15;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mSwitch = 15;
    lever.mHangs = {77};
    const BotCore::Cell stand = map.NodeAt(275, 160, false);
    lever.mStands.push_back({stand, true});
    view.Add(lever);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), stand));
    ASSERT_GE(BotCore::Drops::UnderDoor(map, 15), 0);
    EXPECT_GT(map.Nodes()[static_cast<std::size_t>(BotCore::Drops::UnderDoor(map, 15))].mY, 200);
    EXPECT_EQ(BotCore::Drops::UnderDoor(map, 16), -1);
    BotCore::PossibleActions offers;
    BotCore::RunIn::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Line line = offers.All()[0]->InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 3u);
    EXPECT_EQ(line[2].mBits, static_cast<u32>(Btn::eRight | Btn::eRun));
    EXPECT_EQ(line[2].mFact, BotCore::Through(1));
    const BotCore::Facts changes = offers.All()[0]->ExpectedResult(); // (what was no way with the door shut is another from there)
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Changed(77)), changes.end());
}

// A ring is jumped up to, and the run is held as he comes down from it: he lands running
TEST(BotCoreRunIn, ARingIsPulledByHangingFromItAndHeLandsRunning)
{
    NavInput in = TwoFloors();
    in.mLines[0] = Line(250, 160, 325, 160, 0);
    NavFeature door = Feature(FeatureKind::eTrapDoor, 325, 160, 375, 180);
    door.mSwitch = 5;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Lever ring;
    ring.mId = 6000;
    ring.mSwitch = 5;
    ring.mValueAfterPull = 1;
    ring.mKind = BotCore::Lever::Kind::eRing;
    const BotCore::Cell stand = map.NodeAt(275, 160, false);
    ring.mStands.push_back({stand, false});
    view.Add(ring);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), stand));
    const BotCore::Lines pull = BotCore::PullLever(BotCore::Who::Abe(), ring).InputToPerform(view);
    ASSERT_EQ(pull[0].size(), 1u);
    EXPECT_EQ(pull[0][0].mBits, static_cast<u32>(Btn::eUp));
    EXPECT_EQ(pull[0][0].mFact, BotCore::SwitchIs(5, 1));
    const BotCore::Line line = BotCore::RunIn(ring).InputToPerform(view)[0];
    ASSERT_EQ(line.size(), 3u);
    EXPECT_FALSE(line[0].mLeft); // (the door is on his right)
    EXPECT_EQ(line[1].mBits, static_cast<u32>(Btn::eUp));
    EXPECT_EQ(line[2].mBits, static_cast<u32>(Btn::eRight | Btn::eRun));
    EXPECT_EQ(line[2].mFact, BotCore::Through(6000));
    // (from the door itself the pull drops him: it is over when he stands below. Not when the pull shuts it)
    const BotCore::Cell onTheDoor = map.NodeAt(350, 160, false);
    ASSERT_GE(onTheDoor, 0);
    ring.mStands = {{onTheDoor, false}};
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), onTheDoor));
    const BotCore::Lines drop = BotCore::PullLever(BotCore::Who::Abe(), ring).InputToPerform(view);
    ASSERT_EQ(drop[0].size(), 2u);
    EXPECT_EQ(drop[0][1].mFact, BotCore::Through(6000));
    ring.mValueAfterPull = 0;
    EXPECT_EQ(BotCore::PullLever(BotCore::Who::Abe(), ring).InputToPerform(view)[0].size(), 1u);
}

// The held Slig walks off the end of its floor on to that of the other and shoots; one on its own floor or that is dead is no matter for it
TEST(BotCoreShootBelow, TheHeldSligDropsToTheFloorOfTheOtherAndShoots)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Sligger held;
    held.mId = 5;
    held.mDrivable = true;
    held.mHeld = true;
    held.mFloorCell = map.NodeAt(300, 160, false);
    view.Add(held);
    BotCore::Sligger other;
    other.mId = 6;
    other.mFloorCell = map.NodeAt(500, 260, false);
    view.Add(other);
    other.mId = 7;
    other.mAlive = false;
    view.Add(other);
    BotCore::PossibleActions offers;
    BotCore::ShootBelow::Find(view, offers);
    ASSERT_FALSE(offers.All().empty());
    for (const auto& action : offers.All())
    {
        EXPECT_NE(action->Text().find("and shoot Slig#6"), std::string::npos);
        const BotCore::Lines lines = action->InputToPerform(view);
        ASSERT_EQ(lines.size(), 2u); // (it does not know to which side the other will be)
        EXPECT_NE(lines[0][3].mLeft, lines[1][3].mLeft);
        EXPECT_EQ(lines[0][1].mFact, BotCore::SligFalls(5));
        EXPECT_EQ(lines[0][2].mFact, BotCore::SligOnFloorOf(5, map.NodeAt(500, 260, false)));
        EXPECT_EQ(lines[0][lines[0].size() - 2].mFact, BotCore::Dead(6));
        EXPECT_EQ(lines[0].back().mFact, BotCore::SligOnFloorOf(5, map.NodeAt(500, 260, false))); // (the line ends when it stands again: in its shot it is in no cell)
    }
}

// (the way to the end of its floor is the one its Go walks: with a wall across the floor between it and that end there is no drop to offer)
TEST(BotCoreShootBelow, NoDropIsOfferedBeyondAWallTheSligCanNotPass)
{
    NavInput in = TwoFloors();
    in.mLines.push_back(Line(350, 100, 350, 170, 1));
    in.mLines.push_back(Line(350, 100, 350, 170, 2));
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Sligger held;
    held.mId = 5;
    held.mDrivable = true;
    held.mHeld = true;
    held.mFloorCell = map.NodeAt(300, 160, false);
    view.Add(held);
    BotCore::Sligger other;
    other.mId = 6;
    other.mFloorCell = map.NodeAt(500, 260, false);
    view.Add(other);
    BotCore::PossibleActions offers;
    BotCore::ShootBelow::Find(view, offers);
    EXPECT_TRUE(offers.All().empty());
}

// A Slog on a floor the held Slig does not walk to is called ("here boy") and shot as it comes, the shot held on either side; one on its own floor needs
// a cell to shoot from as before
TEST(BotCoreShoot, AHunterOfAnotherFloorIsCalledAndShotAsItComes)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Sligger held;
    held.mId = 5;
    held.mDrivable = true;
    held.mHeld = true;
    held.mFloorCell = map.NodeAt(300, 160, false);
    view.Add(held);
    view.Add(BotCore::Hunter{8, {}, map.NodeAt(500, 260, false), false});
    view.Add(BotCore::Hunter{9, {}, map.NodeAt(325, 160, false), false});
    view.SetTrue(BotCore::At(BotCore::Who::Slig(5), held.mFloorCell));
    view.Refresh();
    BotCore::PossibleActions offers;
    BotCore::Shoot::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 2u);
    const BotCore::Action& called = *offers.All()[0];
    EXPECT_EQ(called.Preconditions(), BotCore::Facts{BotCore::Holds(5)});
    const BotCore::Lines lines = called.InputToPerform(view);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[0][0].mBits, static_cast<u32>(Btn::eSpeak2));
    EXPECT_NE(lines[0][1].mLeft, lines[1][1].mLeft);
    EXPECT_EQ(lines[0][2].mBits, static_cast<u32>(Btn::eThrow));
    EXPECT_EQ(lines[0][2].mFact, BotCore::Dead(8));
    EXPECT_EQ(lines[0].back().mFact, BotCore::SligOnFloorOf(5, held.mFloorCell)); // (and stands again before anything else is planned with it)
    EXPECT_EQ(offers.All()[1]->Preconditions().size(), 2u); // (the one on its floor: Holds and a cell to shoot from)
    const BotCore::Lines near = offers.All()[1]->InputToPerform(view); // (the shot, and where that does not reach it, behind a wall, the call)
    ASSERT_EQ(near.size(), 3u);
    EXPECT_EQ(near[0][1].mBits, static_cast<u32>(Btn::eThrow));
    EXPECT_EQ(near[1][0].mBits, static_cast<u32>(Btn::eSpeak2));
}

// Where the shot does not reach a Slig, a Slog that hears the held one is set on it; with no Slog about there is the shot alone
TEST(BotCoreShoot, ASlogIsSetOnTheSligTheShotDoesNotReach)
{
    NavGraph map;
    map.Build(TwoFloors());
    for (const bool slog : {false, true})
    {
        BotCore::WorldView view(map);
        view.NoteDrops();
        BotCore::Sligger held;
        held.mId = 5;
        held.mDrivable = true;
        held.mHeld = true;
        held.mFloorCell = map.NodeAt(300, 160, false);
        view.Add(held);
        BotCore::Sligger target;
        target.mId = 6;
        target.mAlive = true;
        target.mCell = target.mFloorCell = map.NodeAt(375, 160, false);
        view.Add(target);
        if (slog)
        {
            view.Add(BotCore::Hunter{9, {}, map.NodeAt(325, 160, false), false});
        }
        view.SetTrue(BotCore::At(BotCore::Who::Slig(5), held.mFloorCell));
        view.Refresh();
        const BotCore::Lines lines = BotCore::Shoot(5, 6, 0).InputToPerform(view);
        ASSERT_EQ(lines.size(), slog ? 3u : 2u);
        EXPECT_EQ(lines[0][1].mBits, static_cast<u32>(Btn::eThrow));
        EXPECT_EQ(lines[1][1].mBits, static_cast<u32>(Btn::eThrow)); // (the first shot only wakes one that sleeps)
        EXPECT_EQ(lines[1][1].mFact, BotCore::Dead(6));
        if (slog)
        {
            EXPECT_EQ(lines[2][0].mBits, static_cast<u32>(Btn::eSpeak2));
            EXPECT_EQ(lines[2][2].mFact, BotCore::Heels(9)); // (a word said before it has come finds nobody to go for)
            EXPECT_EQ(lines[2][3].mBits, GameSide::Now().SligGetHimKey());
            EXPECT_EQ(lines[2][4].mFact, BotCore::Dead(6));
        }
    }
}

TEST(BotCoreShoot, AShotFliesOverTheGapToALevelFloor)
{
    NavInput in = TwoFloors();
    in.mLines.push_back(Line(480, 161, 600, 161, 0)); // (a lift's gap away, and a pixel lower as a lift's floor is)
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Sligger target;
    target.mId = 6;
    target.mAlive = true;
    target.mCell = target.mFloorCell = map.NodeAt(550, 161, false);
    view.Add(target);
    view.Refresh();
    const std::vector<BotCore::Cell> from = view.CellsOf({BotCore::PlaceKind::eShootFrom, 6});
    const auto has = [&](s32 x, s32 y) { return std::find(from.begin(), from.end(), map.NodeAt(x, y, false)) != from.end(); };
    EXPECT_TRUE(has(500, 161));
    EXPECT_TRUE(has(300, 160));
    EXPECT_FALSE(has(300, 260)); // (the floor below is no such place)
}

TEST(BotCoreShootBelow, ItGoesDownFloorByFloor)
{
    const BotCore::Drop a{10, false, 1, 2, 20};
    const BotCore::Drop b{25, true, 2, 3, 30};
    const BotCore::Drop back{26, true, 2, 1, 11};
    const std::vector<std::vector<BotCore::Drop>> ways = BotCore::Drops::WaysDown({a, b, back}, 1, 3);
    ASSERT_EQ(ways.size(), 1u);
    ASSERT_EQ(ways[0].size(), 2u);
    BotCore::Sligger target;
    target.mId = 6;
    target.mFloorCell = 33;
    NavGraph map;
    const BotCore::Lines lines = BotCore::ShootBelow(5, target, ways[0]).InputToPerform(BotCore::WorldView(map));
    ASSERT_EQ(lines.size(), 2u);
    ASSERT_EQ(lines[0].size(), 10u); // (the last: it stands again)
    EXPECT_EQ(lines[0][2].mFact, BotCore::SligOnFloorOf(5, 20));
    EXPECT_EQ(lines[0][3].mCell, 25);
    EXPECT_EQ(lines[0][5].mFact, BotCore::SligOnFloorOf(5, 33));
    EXPECT_TRUE(BotCore::Drops::WaysDown({a, back}, 1, 3).empty());
}

// A Mudokon on the floor it comes down to, on the side it shoots to, is told to look out first
TEST(BotCoreShootBelow, WhoIsInTheWayIsWarned)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Sligger target;
    target.mId = 6;
    target.mFloorCell = map.NodeAt(400, 260, false);
    BotCore::Mudokon mud;
    mud.mId = 7;
    mud.mAlive = true;
    mud.mCell = map.NodeAt(450, 260, false);
    view.Add(mud);
    const BotCore::Cell lands = map.NodeAt(550, 260, false);
    const BotCore::Drop drop{map.NodeAt(300, 160, false), false, view.StretchOf(map.NodeAt(300, 160, false)), view.StretchOf(lands), lands};
    const BotCore::Lines lines = BotCore::ShootBelow(5, target, {drop}).InputToPerform(view);
    ASSERT_EQ(lines.size(), 3u);
    const auto warns = [](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mBits == static_cast<u32>(Btn::eSpeak7); }); };
    EXPECT_TRUE(warns(lines[0])); // (to the left, where it is)
    EXPECT_FALSE(warns(lines[1]));
    // (the last way: warned as the first, and the key is held until the target is dead or the Mudokon gets up: another Slig may stand before it)
    EXPECT_TRUE(warns(lines[2]));
    const auto hold = std::find_if(lines[2].begin(), lines[2].end(), [](const BotCore::Step& step) { return !step.mWhile.empty(); });
    ASSERT_NE(hold, lines[2].end());
    EXPECT_EQ(hold->mFact, BotCore::Dead(6));
    EXPECT_EQ(hold->mWhile, (BotCore::Facts{BotCore::Ducks(7)}));
}

// It is called to the lever and told to wait there; which cell he calls it from is what a no is about
TEST(BotCoreBring, AMudokonIsCalledToALeverAndToldToWait)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    BotCore::Lever lever;
    lever.mId = 9;
    lever.mX = 400;
    lever.mStands.push_back({map.NodeAt(400, 260, false), true});
    view.Add(lever);
    BotCore::Mudokon mud;
    mud.mId = 5;
    mud.mAlive = true;
    mud.mCell = map.NodeAt(550, 260, false);
    view.Add(mud);
    BotCore::PossibleActions offers;
    BotCore::Bring::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Bring Mudokon#5 to lever#9");
    EXPECT_EQ(offers.All()[0]->WhatItTries(), BotCore::Action::Tried::eCell);
    EXPECT_EQ(offers.All()[0]->InputToPerform(view)[0].back().mFact, BotCore::WaitsBy(5, 9));
    const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eBesideLever, 9});
    ASSERT_GT(cells.size(), 1u);
    for (const BotCore::Cell cell : cells)
    {
        EXPECT_LE(std::abs(map.Nodes()[static_cast<std::size_t>(cell)].mX - 400), 50);
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(cell)].mLine, map.Nodes()[static_cast<std::size_t>(map.NodeAt(400, 260, false))].mLine);
    }
}

// A well on the lower floor that throws him up to the end of the upper one, where a ledge's edge can be caught
static NavInput WithAWellThatThrowsToTheLedge(bool hangsThere)
{
    NavInput in = TwoFloors();
    in.mThrownAtALedgeHeHangs = hangsThere;
    NavFeature well = Feature(FeatureKind::eWellLocal, 500, 236, 524, 260);
    well.mC = 387;
    well.mD = 156;
    in.mFeatures.push_back(well);
    NavFeature edge = Feature(FeatureKind::eEdge, 376, 160, 400, 180);
    edge.mA = 1;
    in.mFeatures.push_back(edge);
    return in;
}

// Thrown out of a well to a ledge's edge he ends with his hands on it where the game's side says so (Exoddus): the way through the well is a hung one.
// Where it does not (Oddysee, not measured) the map is as it was
TEST(BotCoreWay, AWellThatThrowsHimToALedgesEdgeIsAHungWayByTheGamesRule)
{
    for (const bool hangsThere : {false, true})
    {
        NavGraph map;
        map.Build(WithAWellThatThrowsToTheLedge(hangsThere));
        int through = 0;
        for (const NavEdge& e : map.Edges())
        {
            if (e.mWell >= 0 && map.Nodes()[static_cast<std::size_t>(e.mTo)].mY == 160)
            {
                through++;
                EXPECT_EQ(e.mHung, hangsThere);
            }
        }
        EXPECT_GT(through, 0);
    }
}

// The ledge a well throws him to is a stop to hang at (the War Room: the Slig there hears the well and looks at the ledge for ninety turns). Not while the well's switch sends him elsewhere
TEST_F(BotCoreWays, HeHangsWhereAWellThrowsHimToALedge)
{
    for (const s32 on : {0, 1})
    {
        NavInput in = WithAWellThatThrowsToTheLedge(true);
        for (NavFeature& f : in.mFeatures)
        {
            if (f.mKind == FeatureKind::eWellLocal)
            {
                f.mSwitch = 35;
                f.mOnC = 562; // (on: along the lower floor)
                f.mOnD = 256;
            }
        }
        NavGraph map;
        map.Build(in);
        const auto thrown = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eWell && e.mHung; });
        ASSERT_NE(thrown, map.Edges().end());
        EXPECT_TRUE(BotCore::Hang::HasALedge(map, thrown->mTo));
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(425, 260, false)));
        view.SetTrue(BotCore::SwitchIs(35, on));
        const std::vector<s32> way = BotCore::Hang::WayTo(view, map.NodeAt(425, 260, false), thrown->mTo, false);
        EXPECT_EQ(way.empty(), on == 1);
        const std::vector<LineStep> steps = BotCore::Hang::Steps(*thrown, [](const BotCore::Fact&) { return []() { return false; }; });
        ASSERT_EQ(steps.size(), 2u); // (into the well, and until his hands are on the ledge: up is let go of)
        EXPECT_EQ(steps[1].mHold ? 1 : 0, 0);
    }
}

// A well that shoots him up past the top of its screen: the game puts him low on the screen above only where the path has one (it changes the screen then,
// and sets his height for it). With none he flies on as he is and comes down on the ledge under him; with one he comes down on the floor of the screen above
TEST(BotCoreWay, AWellsThrowIsPutOnTheScreenAboveOnlyWhereThePathHasOne)
{
    for (const bool screenAbove : {false, true})
    {
        NavInput in;
        in.mCamW = in.mGrid.mW;
        in.mCamH = in.mGrid.mH;
        in.mLines.push_back(Line(1100, 700, 1600, 700, 0));
        in.mLines.push_back(Line(1300, 640, 1480, 640, 0));
        in.mLines.push_back(Line(1300, 330, 1500, 330, 0));
        NavFeature well = Feature(FeatureKind::eWellLocal, 1500, 676, 1524, 700);
        well.mThrowSpeed = true;
        well.mC = -300;
        well.mD = -3000;
        in.mFeatures.push_back(well);
        in.mScreens = {1 + 256};
        if (screenAbove)
        {
            in.mScreens.push_back(1);
        }
        NavGraph map;
        map.Build(in);
        int out = 0;
        for (const NavEdge& e : map.Edges())
        {
            if (e.mKind == EdgeKind::eWell)
            {
                EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(e.mTo)].mY, screenAbove ? 330 : 640);
                out++;
            }
        }
        EXPECT_GT(out, 0);
    }
}

// A fall that ends with his hands on a ledge is not run through: the run's keys do nothing for a hanging Abe, up does (the fall's own steps hold it)
TEST(BotCoreWay, AHungFallIsNotRunThrough)
{
    NavGraph map;
    map.Build(TwoFloors());
    const auto fall = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eFall; });
    ASSERT_NE(fall, map.Edges().end());
    const auto on = std::find_if(map.Edges().begin(), map.Edges().end(), [&fall](const NavEdge& e) { return e.mKind == EdgeKind::eWalk && e.mFrom == fall->mTo && e.mLeft == fall->mLeft; });
    ASSERT_NE(on, map.Edges().end());
    const std::vector<s32> way = {static_cast<s32>(fall - map.Edges().begin()), static_cast<s32>(on - map.Edges().begin())};
    EXPECT_TRUE(BotCore::WayLine(map, way, Gait::eRun)[0].mRunsOn);
    const_cast<NavEdge&>(*fall).mHung = true; // (the test's own map: the same fall, were it caught by a ledge)
    EXPECT_FALSE(BotCore::WayLine(map, way, Gait::eRun)[0].mRunsOn);
}

// A way through an electric wall that is on comes after every other one; with its switch the other way it is a floor like any
TEST(BotCoreWay, ALiveElectricWallIsNoOpenFloor)
{
    NavInput in = TwoFloors();
    NavFeature wall = Feature(FeatureKind::eBarrier, 400, 230, 424, 260);
    wall.mSwitch = 26;
    in.mFeatures.push_back(wall);
    NavGraph map;
    map.Build(in);
    const s32 from = map.NodeAt(300, 260, false);
    const s32 to = map.NodeAt(550, 260, false);
    std::vector<s32> edges;
    ASSERT_TRUE(map.FindPath(from, to, nullptr, edges));
    s32 switchId = 0;
    s32 off = -1;
    for (const s32 edge : edges)
    {
        s32 value = 0;
        s32 id = 0;
        if (map.Condition(map.Edges()[static_cast<std::size_t>(edge)], &id, &value))
        {
            switchId = id;
            off = value;
        }
    }
    ASSERT_EQ(switchId, 26);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::SwitchIs(26, off));
    const s32 open = view.WalkFrames(from, to);
    view.SetTrue(BotCore::SwitchIs(26, off == 0 ? 1 : 0));
    EXPECT_GT(view.WalkFrames(from, to), open + 1000);
}

// A slam door that its switch keeps shut between a Mudokon and the portal: it kills nobody, so no try would name it. The map does: the switch that opens it
// is a need of the Lead. Open, or an electric wall (that one kills, and the try names it), it is none
TEST(BotCoreWay, AShutSlamDoorOnAMudokonsWayIsANeedOfItsLead)
{
    for (const bool solid : {true, false})
    {
        NavInput in = TwoFloors();
        NavFeature gate = Feature(FeatureKind::eBarrier, 400, 230, 424, 260);
        gate.mSwitch = 26;
        gate.mSolid = solid;
        in.mFeatures.push_back(gate);
        NavGraph map;
        map.Build(in);
        const s32 from = map.NodeAt(300, 260, false);
        const s32 to = map.NodeAt(550, 260, false);
        s32 open = -1;
        for (const s32 edge : BotCore::WorldView(map).WayEdges(from, to))
        {
            s32 id = 0;
            s32 value = 0;
            open = map.Condition(map.Edges()[static_cast<std::size_t>(edge)], &id, &value) && id == 26 ? value : open;
        }
        ASSERT_GE(open, 0);
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::SwitchIs(26, open == 0 ? 1 : 0));
        const BotCore::Facts shut = view.ShutGatesOn(from, {to});
        ASSERT_EQ(shut.size(), solid ? 1u : 0u);
        EXPECT_TRUE(view.ShutGatesOn(to, {map.NodeAt(575, 260, false)}).empty());
        if (solid)
        {
            EXPECT_EQ(shut[0], BotCore::SwitchIs(26, open));
            EXPECT_EQ(BotCore::Lead(7, 9, true, 1, 0, shut).Preconditions().back(), shut[0]);
            // (and for him it is no way: the map names the gate before any try walks into it)
            EXPECT_LT(view.WalkFrames(from, to), 0);
            EXPECT_EQ(view.ThingsBefore(from, {to}).size(), 1u);
            view.SetTrue(shut[0]);
            EXPECT_TRUE(view.ShutGatesOn(from, {to}).empty());
            EXPECT_GE(view.WalkFrames(from, to), 0);
            EXPECT_TRUE(view.ThingsBefore(from, {to}).empty());
        }
    }
}

// A roll ends crouched: he gets up before what comes next
TEST(BotCoreLine, AfterARollHeStandsUp)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    NavGraph map;
    map.Build(in);
    std::vector<s32> edges;
    ASSERT_TRUE(map.FindPath(map.NodeAt(300, 160, false), map.NodeAt(500, 160, false), nullptr, edges));
    const BotCore::Line roll = BotCore::WayLine(map, edges, Gait::eRoll);
    ASSERT_FALSE(roll.empty());
    EXPECT_EQ(roll.back().mKind, BotCore::Step::Kind::ePress);
    EXPECT_EQ(roll.back().mBits, static_cast<u32>(Btn::eUp));
    EXPECT_NE(BotCore::WayLine(map, edges, Gait::eRun).back().mKind, BotCore::Step::Kind::ePress);
}

// A roll that ends a cell before a running jump: in Oddysee he comes up out of it and jumps, in Exoddus he gets up first (the game: he misses it otherwise)
TEST(BotCoreLine, AJumpRightAfterARollIsRunUpToFromAStandInExoddus)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    NavGraph map;
    map.Build(in);
    const BotCore::Cell cell = map.NodeAt(400, 160, false);
    std::vector<NavEdge> edges(2);
    edges[0].mKind = EdgeKind::eRoll;
    edges[1].mKind = EdgeKind::eRunJump;
    for (NavEdge& edge : edges)
    {
        edge.mFrom = cell;
        edge.mTo = cell + 1;
        edge.mLeft = false;
    }
    const_cast<std::vector<NavEdge>&>(map.Edges()) = edges; // (the test's own map: only the two)
    const GameType was = GetGameType();
    for (const GameType game : {GameType::eAo, GameType::eAe})
    {
        SetGameType(game);
        const BotCore::Line line = BotCore::WayLine(map, {0, 1}, Gait::eRun);
        ASSERT_GE(line.size(), 2u);
        EXPECT_EQ(line[0].mRunsOn, game == GameType::eAo);
        EXPECT_EQ(line[1].mKind, game == GameType::eAo ? BotCore::Step::Kind::eEdge : BotCore::Step::Kind::ePress);
    }
    SetGameType(was);
}

// A run that comes to a low ceiling goes down into the roll with no stop; walked there, he stops and rolls from a stand
TEST(BotCoreLine, ARunGoesIntoARollUnderALowCeilingWithNoStop)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    in.mLines.push_back(Line(400, 120, 475, 120, 3));
    NavGraph map;
    map.Build(in);
    std::vector<s32> edges;
    ASSERT_TRUE(map.FindPath(map.NodeAt(300, 160, false), map.NodeAt(550, 160, false), nullptr, edges));
    s32 firstRoll = -1;
    for (const s32 edge : edges)
    {
        firstRoll = firstRoll < 0 && map.Edges()[static_cast<std::size_t>(edge)].mKind == EdgeKind::eRoll ? edge : firstRoll;
    }
    ASSERT_GE(firstRoll, 0);
    const BotCore::Line run = BotCore::WayLine(map, edges, Gait::eRun);
    ASSERT_FALSE(run.empty());
    EXPECT_EQ(run[0].mKind, BotCore::Step::Kind::eMoveTo);
    EXPECT_EQ(run[0].mGait, Gait::eRoll);
    EXPECT_EQ(run[0].mRunUp, map.Edges()[static_cast<std::size_t>(firstRoll)].mFrom);
    const BotCore::Line walk = BotCore::WayLine(map, edges, Gait::eWalk);
    ASSERT_GE(walk.size(), 2u);
    EXPECT_EQ(walk[0].mGait, Gait::eWalk);
    EXPECT_EQ(walk[1].mGait, Gait::eRoll);
    EXPECT_EQ(walk[1].mRunUp, -1);
}

// A low ceiling over the floor between him and a lever, and a kennel beyond it: a Mudokon that follows stops there, but the Slogs come under it, so the way to the lever is
// the dear one past a kennel (Rupture Farms' return, path 8: he went for the lever on foot, and spent on the way the Slig that was to pull it)
TEST(BotCoreLine, ALowCeilingEndsTheFloorOfAMudokonNotOfAKennel)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    in.mLines.push_back(Line(400, 120, 475, 120, 3));
    NavGraph map;
    map.Build(in);
    const World world;
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mX = 300;
    abe.mY = 160;
    BotCore::WorldView view(world, abe, map);
    const BotCore::Cell near = map.NodeAt(300, 160, false);
    const BotCore::Cell far = map.NodeAt(550, 160, false);
    ASSERT_GE(near, 0);
    ASSERT_GE(far, 0);
    EXPECT_NE(view.StretchOf(near), view.StretchOf(far));
    EXPECT_EQ(view.FloorOf(near), view.FloorOf(far));
    BotCore::Lever lever;
    lever.mId = 3;
    lever.mStands.push_back({map.NodeAt(350, 160, false), true});
    view.Add(lever);
    BotCore::Kennel kennel;
    kennel.mId = 4;
    kennel.mCell = far;
    kennel.mMore = 3;
    view.Add(kennel);
    EXPECT_TRUE(view.GoesByAKennel({BotCore::PlaceKind::eLeverStand, 3}));
}

// Out of a roll into a long enough run, the next roll or a jump he comes up at a run, with no stop; with a cell or two left, or walked there, he gets up and stands
TEST(BotCoreLine, ARunComesOutOfARollWithNoStop)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    in.mLines.push_back(Line(330, 120, 370, 120, 3));
    in.mLines.push_back(Line(430, 120, 470, 120, 3));
    NavGraph map;
    map.Build(in);
    const auto way = [&map](s32 to, Gait gait) {
        std::vector<s32> edges;
        map.FindPath(map.NodeAt(275, 160, false), map.NodeAt(to, 160, false), nullptr, edges);
        return BotCore::WayLine(map, edges, gait);
    };
    const BotCore::Line run = way(600, Gait::eRun);
    ASSERT_EQ(run.size(), 3u); // (the two rolls and the run after them)
    EXPECT_TRUE(run[0].mRunsOn);
    EXPECT_TRUE(run[1].mRunsOn);
    EXPECT_EQ(run[1].mGait, Gait::eRoll);
    EXPECT_FALSE(run[2].mRunsOn);
    const BotCore::Line isShort = way(510, Gait::eRun);
    ASSERT_GE(isShort.size(), 3u);
    EXPECT_TRUE(isShort[0].mRunsOn);
    EXPECT_FALSE(isShort[1].mRunsOn);
    EXPECT_EQ(isShort[2].mKind, BotCore::Step::Kind::ePress);
    for (const BotCore::Step& step : way(600, Gait::eWalk))
    {
        EXPECT_FALSE(step.mRunsOn);
    }
}

// Standing where he is to roll from he crouches by the key that does nothing else there: in Oddysee down on a ledge would climb down from it
TEST(BotCoreLine, ARollFromAStandCrouchesByItsOwnKeyInOddysee)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mX = 300;
    abe.mY = 160;
    const GameType was = GetGameType();
    for (const GameType game : {GameType::eAo, GameType::eAe})
    {
        SetGameType(game);
        Pilot pilot;
        u32 bits = 0;
        pilot.Start(Prim::MoveTo(500, Gait::eRoll), abe);
        pilot.Step(abe, bits);
        EXPECT_EQ(bits, static_cast<u32>(game == GameType::eAo ? Btn::eFartOrRoll : Btn::eDown));
    }
    SetGameType(was);
}

// A fall has put him down on his feet in the cell a roll was to bring him to: he is done, but where he has to go on crouched under a low ceiling
TEST(BotCoreLine, ARollToWhereHeStandsEndsCrouchedWhereItHasTo)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mX = 300;
    abe.mY = 160;
    for (const bool low : {false, true})
    {
        Prim roll = Prim::MoveTo(300, Gait::eRoll);
        roll.mEndsLow = low;
        Pilot pilot;
        u32 bits = 0;
        pilot.Start(roll, abe);
        EXPECT_EQ(pilot.Step(abe, bits), low ? PilotStatus::eRunning : PilotStatus::eDone);
        EXPECT_EQ(bits != 0, low);
    }
}

// In Exoddus who crouches on a ledge climbs down from it: with the roll's first cell a step away he walks there; in Oddysee he crouches where he is
TEST(BotCoreLine, ARollWithARunUpOfOneCellIsWalkedToInExoddus)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mX = 300;
    abe.mY = 160;
    Prim roll = Prim::MoveTo(500, Gait::eRoll);
    roll.mRunUp = 325;
    const GameType was = GetGameType();
    for (const GameType game : {GameType::eAo, GameType::eAe})
    {
        SetGameType(game);
        Pilot pilot;
        u32 bits = 0;
        pilot.Start(roll, abe);
        pilot.Step(abe, bits);
        EXPECT_EQ(bits, static_cast<u32>(game == GameType::eAo ? Btn::eFartOrRoll : Btn::eRight));
    }
    SetGameType(was);
}

// Off the end of a floor on to one exactly 180 below is a way (run or rolled off he comes down alive), a pixel more is none
TEST_F(BotCoreWays, AFallOfExactlyTheDeadlyHeightIsAWay)
{
    const auto falls = [](s32 down) {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 140, 350, 140, 0));
        in.mLines.push_back(Line(250, 140 + down, 600, 140 + down, 0));
        NavGraph map;
        map.Build(in);
        const s32 from = map.NodeAt(340, 140, false);
        return std::any_of(map.Edges().begin(), map.Edges().end(), [&](const NavEdge& e) { return e.mFrom == from && e.mKind == EdgeKind::eFall; });
    };
    EXPECT_TRUE(falls(179));
    EXPECT_TRUE(falls(180));
    EXPECT_FALSE(falls(181));
}

// A Scrab on the lower of two floors with a ledge over it: he goes to it, back to a floor it is not on, and waits until it has lost him; what stopped a line by its
// name is another thing then
TEST_F(BotCoreWays, AHunterIsDrawnAndLeftBelowAnotherFloor)
{
    NavGraph map;
    NavInput floors = TwoFloors();
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260); // (the way back up)
    hoist.mDir = 2;
    floors.mFeatures.push_back(hoist);
    map.Build(floors);
    World world;
    Entity scrab = MakeEntity(EntityKind::eScrab, 8000, 560, 240, 584, 260);
    scrab.mGuid = Guid::NewGuid();
    world.mEntities.push_back(scrab);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 160;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Hunters().size(), 1u);
    EXPECT_FALSE(view.IsTrue(BotCore::Hunts(8000)));
    BotCore::PossibleActions offers;
    BotCore::Lure::Find(view, offers);
    ASSERT_FALSE(offers.All().empty());
    const BotCore::Action& lure = *offers.All()[0];
    EXPECT_EQ(lure.ExpectedResult(), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid))});
    const BotCore::Lines lines = lure.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines[0].back().mFact, BotCore::Hunts(8000, false));
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(lure.EndCell(view, 0))].mY, 160);
}

// A Slog that sleeps is not drawn off (to go to it is to wake it); awake it is. With a machine that gives grenades either is a thing to throw at and is not fed;
// where the path's throwable is a rock it is none
TEST_F(BotCoreWays, ASleepingSlogIsNotDrawnOffAndOnlyWhatBlastsIsThrownAtOne)
{
    NavGraph map;
    NavInput floors = TwoFloors();
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    floors.mFeatures.push_back(hoist);
    map.Build(floors);
    relive::Path_BoomMachine machineTlv;
    machineTlv.mTlvType = ReliveTypes::eBoomMachine;
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 8000, 560, 240, 584, 260);
    slog.mGuid = Guid::NewGuid();
    world.mEntities = {slog, MakeEntity(EntityKind::eRockSack, 2004, 300, 110, 350, 160)};
    world.mTlvs = {&machineTlv, &machineTlv};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 160;
    for (const bool asleep : {false, true})
    {
        world.mEntities[0].mAsleep = asleep;
        world.mRealRocks = false;
        const BotCore::WorldView view(world, abe, map);
        ASSERT_EQ(view.Hunters().size(), 1u);
        EXPECT_EQ(view.Hunters()[0].mAsleep, asleep);
        BotCore::PossibleActions offers;
        BotCore::Lure::Find(view, offers);
        EXPECT_EQ(offers.All().empty(), asleep);
        ASSERT_EQ(view.Targets().size(), 1u);
        EXPECT_EQ(view.Targets()[0].mId, 8000u);
        EXPECT_FALSE(view.Targets()[0].mEats);
        world.mRealRocks = true;
        EXPECT_TRUE(BotCore::WorldView(world, abe, map).Targets().empty());
    }
}

// A Slog with a timed bomb on its floor is blown up with it: he turns the bomb on and goes off along the floor, away from the Slog. A timed bomb is nothing to
// turn off, and a Slog on another floor is not its matter
TEST_F(BotCoreWays, AHunterIsBlownUpByTheTimedBombOfItsFloor)
{
    NavGraph map;
    map.Build(TwoFloors());
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 8000, 260, 240, 284, 260);
    slog.mGuid = Guid::NewGuid();
    world.mEntities = {slog, MakeEntity(EntityKind::eTimedMine, 4002, 388, 240, 412, 260)};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 450;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::Defuse::Find(view, offers);
    EXPECT_TRUE(offers.All().empty());
    BotCore::Ambush::FindTimed(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Blow up hunter#8000 by timed bomb#4002");
    EXPECT_TRUE(offers.All()[0]->Preconditions().empty());
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    for (const BotCore::Line& line : lines)
    {
        // (the last move before the wait is to a cell beyond the bomb, seen from the Slog)
        ASSERT_GE(line.size(), 2u);
        EXPECT_EQ(line[line.size() - 2].mKind, BotCore::Step::Kind::eMoveTo);
        EXPECT_GT(map.Nodes()[static_cast<std::size_t>(line[line.size() - 2].mCell)].mX, 450);
    }
    world.mEntities[0] = MakeEntity(EntityKind::eSlog, 8000, 260, 140, 284, 160);
    world.mEntities[0].mGuid = Guid::NewGuid();
    BotCore::PossibleActions none;
    BotCore::Ambush::FindTimed(BotCore::WorldView(world, abe, map), none);
    EXPECT_TRUE(none.All().empty());
}

// A Slog asleep, two mines on its floor and a wall between it and them: it is drawn over the nearer mine only, once the wall is off. He wakes it from the other
// floor, shows himself beyond the mines and goes up again, all in one line that ends when that mine is gone
TEST_F(BotCoreWays, AHunterIsDrawnOverTheFirstMineOfItsFloor)
{
    NavInput floors = TwoFloors();
    NavFeature hoist = Feature(FeatureKind::eHoist, 276, 160, 300, 260);
    hoist.mDir = 2;
    NavFeature wall = Feature(FeatureKind::eBarrier, 500, 230, 524, 260);
    wall.mSwitch = 26;
    floors.mFeatures = {hoist, wall};
    World world;
    for (const s32 at : {425, 450})
    {
        NavFeature mine = Feature(FeatureKind::eHazard, at, 240, at + 24, 264);
        mine.mSwitch = World::HazardSwitch(static_cast<u32>(at));
        floors.mFeatures.push_back(mine);
        world.mEntities.push_back(MakeEntity(EntityKind::eMine, static_cast<u32>(at), at, 240, at + 24, 264));
        world.mEntities.back().mSwitch = mine.mSwitch;
        world.mEntities.back().mGuid = Guid::NewGuid();
    }
    NavGraph map;
    map.Build(floors);
    Entity slog = MakeEntity(EntityKind::eSlog, 8000, 560, 240, 584, 260);
    slog.mGuid = Guid::NewGuid();
    slog.mAsleep = true;
    world.mEntities.push_back(slog);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 350;
    abe.mY = 160;
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::DrawOver::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& drawn = *offers.All()[0];
    EXPECT_EQ(drawn.Text(), "Draw hunter#8000 over mine#450");
    ASSERT_EQ(drawn.Preconditions().size(), 1u);
    EXPECT_EQ(drawn.Preconditions()[0].mKey, BotCore::SwitchIs(26, 0).mKey);
    const BotCore::Lines lines = drawn.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    for (const BotCore::Line& line : lines)
    {
        const auto calls = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil && step.mBits == Btn::eChant; });
        ASSERT_NE(calls, line.end());
        const auto shows = std::find_if(calls, line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eUntil && step.mFact == BotCore::Hunts(8000); });
        ASSERT_NE(shows, line.end());
        EXPECT_GT(line.end() - shows, 2); // (up again after it)
        EXPECT_EQ(line.back().mFact, BotCore::Dead(450));
    }
}

// A lever three screens along a floor: the Slig and the Slog on the screens between stand on the way to it, the Slig on a screen above does not
TEST_F(BotCoreWays, WhoStandsOnTheScreensOfTheWayToAPlaceIsNamed)
{
    NavInput in = TwoFloors();
    in.mCamW = 100;
    in.mCamH = 120;
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities = {MakeEntity(EntityKind::eLever, 9, 300, 236, 350, 260), MakeEntity(EntityKind::eSlig, 8001, 440, 240, 464, 260), MakeEntity(EntityKind::eSlig, 8002, 300, 140, 324, 160),
                       MakeEntity(EntityKind::eSlog, 8003, 510, 240, 534, 260)};
    world.mEntities[0].mSwitch = 26;
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 575;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Sligs().size(), 2u);
    ASSERT_EQ(view.Levers().size(), 1u);
    ASSERT_FALSE(view.CellsOf({BotCore::PlaceKind::eLeverStand, 9}).empty());
    ASSERT_GE(view.CellOf(BotCore::Who::Abe()), 0);
    ASSERT_FALSE(view.WayEdges(view.CellOf(BotCore::Who::Abe()), view.CellsOf({BotCore::PlaceKind::eLeverStand, 9})[0]).empty());
    ASSERT_GE(view.Sligs()[0].mFloorCell, 0);
    EXPECT_EQ(BotCore::Owner::OnTheWayTo(view, {BotCore::PlaceKind::eLeverStand, 9}), (BotCore::Facts{BotCore::Dead(8001), BotCore::Dead(8003)}));
}

// A roll that would begin on a lift: down takes its rope there, he does not crouch. He runs that stretch; from beside the lift he rolls (FeeCo's path 4: past the Sligs by a roll, down two
// lifts, and there he stood)
TEST_F(BotCoreWays, FromALiftHeRunsWhereHeWouldRoll)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 450, 260, 0));
    in.mLines.push_back(Line(250, 440, 450, 440, 0));
    NavFeature here = Feature(FeatureKind::eLiftStop, 450, 260, 524, 280);
    here.mA = 1;
    NavFeature below = Feature(FeatureKind::eLiftStop, 450, 440, 524, 460);
    in.mFeatures = {here, below};
    NavGraph map;
    map.Build(in);
    const auto lift = std::find_if(map.Edges().begin(), map.Edges().end(), [&map](const NavEdge& e) { return e.mKind == EdgeKind::eLift && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mY >= 440; });
    ASSERT_NE(lift, map.Edges().end());
    const s32 far = map.NodeAt(300, 440, false);
    ASSERT_GE(far, 0);
    const BotCore::WorldView view(map);
    for (const bool onIt : {true, false})
    {
        const s32 from = onIt ? lift->mFrom : map.NodeAt(425, 440, false);
        const std::vector<s32> way = view.WayEdges(from, far);
        ASSERT_FALSE(way.empty());
        const BotCore::Line line = BotCore::WayLine(map, way, Gait::eRoll);
        ASSERT_FALSE(line.empty());
        EXPECT_EQ(line[0].mGait == Gait::eRun, onIt) << from;
    }
}

// One the held Slig gets to only by a lift is not worth it, though it stands on his way: the lift would stay down there, and it is his way too. With no Slig held,
// or with one that is down there already, it is named
TEST_F(BotCoreWays, WhoWouldCostHimTheLiftIsNotWorthTheHeldSlig)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 450, 260, 0));
    in.mLines.push_back(Line(524, 440, 640, 440, 0));
    NavFeature here = Feature(FeatureKind::eLiftStop, 450, 260, 524, 280);
    here.mA = 1;
    NavFeature below = Feature(FeatureKind::eLiftStop, 450, 440, 524, 460);
    in.mFeatures = {here, below};
    NavGraph map;
    map.Build(in);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 300;
    abe.mY = 260;
    World world;
    world.mEntities = {MakeEntity(EntityKind::eLever, 9, 565, 416, 615, 440)};
    world.mEntities[0].mSwitch = 26;
    BotCore::WorldView view(world, abe, map);
    BotCore::Sligger below1;
    below1.mId = 8001;
    below1.mFloorCell = map.NodeAt(540, 440, false);
    view.Add(below1);
    view.Refresh();
    const BotCore::Place lever = {BotCore::PlaceKind::eLeverStand, 9};
    ASSERT_FALSE(view.CellsOf(lever).empty());
    ASSERT_FALSE(view.WayEdges(view.CellOf(BotCore::Who::Abe()), view.CellsOf(lever)[0]).empty());
    EXPECT_EQ(BotCore::Owner::OnTheWayTo(view, lever), BotCore::Facts{BotCore::Dead(8001)});
    BotCore::Sligger held;
    held.mId = 8002;
    held.mHeld = true;
    held.mFloorCell = map.NodeAt(350, 260, false);
    view.Add(held);
    view.Refresh();
    EXPECT_TRUE(BotCore::Owner::OnTheWayTo(view, lever).empty());
    BotCore::WorldView down(world, abe, map);
    down.Add(below1);
    held.mFloorCell = map.NodeAt(615, 440, false);
    down.Add(held);
    down.Refresh();
    EXPECT_EQ(BotCore::Owner::OnTheWayTo(down, lever), BotCore::Facts{BotCore::Dead(8001)});
}

// A lever on the lower floor whose pull puts on a beam across that floor, and a Slog: the Slog can be fried, by going past the beam, back, and the pull. A beam
// that the pull puts off is no trap
TEST_F(BotCoreWays, AHunterIsFriedInTheBeamALeverPutsOn)
{
    for (const bool onAtFirst : {false, true})
    {
        NavInput in = TwoFloors();
        NavFeature wall = Feature(FeatureKind::eBarrier, 450, 230, 474, 260);
        wall.mSwitch = 26;
        wall.mBeam = true;
        wall.mStartClosed = onAtFirst;
        in.mFeatures.push_back(wall);
        NavGraph map;
        map.Build(in);
        World world;
        Entity lever = MakeEntity(EntityKind::eLever, 9, 300, 236, 350, 260);
        lever.mSwitch = 26;
        world.mEntities.push_back(lever);
        Entity slog = MakeEntity(EntityKind::eSlog, 8000, 560, 240, 584, 260);
        slog.mGuid = Guid::NewGuid();
        world.mEntities.push_back(slog);
        AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mX = 325;
        abe.mY = 260;
        const BotCore::WorldView view(world, abe, map);
        BotCore::PossibleActions offers;
        BotCore::Fry::Find(view, offers);
        ASSERT_EQ(offers.All().size(), onAtFirst ? 0u : 1u);
        if (!onAtFirst)
        {
            const BotCore::Action& fry = *offers.All()[0];
            EXPECT_EQ(fry.ExpectedResult(), (BotCore::Facts{BotCore::Dead(8000), BotCore::Changed(BotCore::NumberOfGuid(slog.mGuid))}));
            const BotCore::Lines lines = fry.InputToPerform(view);
            ASSERT_FALSE(lines.empty());
            EXPECT_EQ(lines[0].back().mFact, BotCore::Dead(8000));
            EXPECT_EQ(lines[0][lines[0].size() - 2].mKind, BotCore::Step::Kind::ePress); // (the pull, and at once the wait for its death)
            // (pulled from the stand nearest the beam, wherever he set out from)
            s32 nearest = 0;
            for (const BotCore::Lever::Stand& stand : view.Levers()[0].mStands)
            {
                nearest = std::max(nearest, map.Nodes()[static_cast<std::size_t>(stand.mCell)].mX);
            }
            EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(fry.EndCell(view, 0))].mX, nearest);
        }
    }
}

// Half scale: off the end of a ledge at a run he jumps down on to the floor 50 under it, five cells on (measured in the Scrabanian Temple's path 9); no such
// jump is known for a floor that lies deeper
TEST_F(BotCoreWays, AtHalfScaleARunningJumpOffALedgesEndComesDownOnTheFloorUnderIt)
{
    for (const s32 drop : {50, 80})
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(1419, 716, 1522, 716, 4));
        in.mLines.push_back(Line(1300, 716 + drop, 1650, 716 + drop, 4));
        NavGraph map;
        map.Build(in);
        s32 down = 0;
        for (const NavEdge& edge : map.Edges())
        {
            const NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
            const NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
            if (edge.mKind == EdgeKind::eRunJump && from.mY == 716 && to.mY == 716 + drop)
            {
                down++;
                EXPECT_LE(std::abs(std::abs(to.mX - edge.mX) - 63), 3); // (five cells from the take-off)
            }
        }
        EXPECT_EQ(down > 0, drop == 50);
    }
}

// A shaft of four stops with the lift at the top: the rope there brings the lift to the next stop, and those below hang on that ride too
// (a way that waits for the lift at the bottom is answered by the first of the rides: the rope of the second is there once he stands at the next stop)
// (of four stops each is a ride from every other: each is noted once, and the walk over them ends)
TEST_F(BotCoreWays, ARopeAlsoStandsForTheStopsBeyondTheNextOne)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 720;
    for (const s32 y : {100, 250, 400, 550})
    {
        in.mLines.push_back(Line(250, y, 450, y, 0));
        NavFeature stop = Feature(FeatureKind::eLiftStop, 450, y, 524, y + 20);
        stop.mA = y == 100 ? 1 : 0;
        stop.mGuid = Guid::NewGuid();
        in.mFeatures.push_back(stop);
    }
    NavGraph map;
    map.Build(in);
    World world;
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 100;
    const BotCore::WorldView view(world, abe, map);
    std::vector<BotCore::Lever> ropes;
    for (const BotCore::Lever& lever : view.Levers())
    {
        if (lever.mKind == BotCore::Lever::Kind::eRope)
        {
            ropes.push_back(lever);
        }
    }
    ASSERT_FALSE(ropes.empty());
    std::vector<u32> all = {BotCore::NumberOfGuid(in.mFeatures[1].mGuid), BotCore::NumberOfGuid(in.mFeatures[2].mGuid), BotCore::NumberOfGuid(in.mFeatures[3].mGuid)};
    std::sort(all.begin(), all.end());
    for (BotCore::Lever& rope : ropes)
    {
        std::sort(rope.mHangs.begin(), rope.mHangs.end());
        EXPECT_EQ(rope.mHangs, all);
    }
}

// Off the end of the floor into the shaft, down on the lift: only while the lift is below, and as deep as the game forgives a fall
TEST_F(BotCoreWays, HeWalksOffDownTheShaftOnlyWhileTheLiftIsBelow)
{
    for (const bool below : {false, true})
    {
        for (const s32 forgiven : {0, 240})
        {
            NavInput in;
            in.mCamW = 1024;
            in.mCamH = 720;
            in.mFallForgive = forgiven;
            in.mLines.push_back(Line(250, 100, 450, 100, 0));
            for (const s32 y : {100, 458})
            {
                NavFeature stop = Feature(FeatureKind::eLiftStop, 450, y, 524, y + 20);
                stop.mA = (y == 458) == below ? 1 : 0;
                in.mFeatures.push_back(stop);
            }
            NavGraph map;
            map.Build(in);
            World world;
            AbeState abe;
            abe.mValid = true;
            abe.mOnGround = true;
            abe.mX = 325;
            abe.mY = 100;
            const BotCore::WorldView view(world, abe, map);
            const auto falls = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& edge) { return edge.mKind == EdgeKind::eFall && edge.mShaft == 0; });
            ASSERT_EQ(falls != map.Edges().end(), forgiven == 240);
            if (forgiven == 240)
            {
                EXPECT_EQ(view.LiftIsAway(*falls), !below);
            }
        }
    }
}

// He rides the lift down to its lowest stop and wants to be on the floor under that: the shaft is no way down there, the platform he came on fills it. He goes off the other end
// of the floor. While the lift is up at its top stop and he is on the floor below already, the shaft is open and the shorter way
TEST_F(BotCoreWays, HeDoesNotFallDownTheShaftPastTheStopHeRodeTheLiftTo)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 720;
    in.mLines.push_back(Line(250, 160, 450, 160, 0));
    in.mLines.push_back(Line(525, 260, 575, 260, 0));
    in.mLines.push_back(Line(400, 340, 610, 340, 0));
    in.mLines.push_back(Line(522, 60, 522, 190, 2)); // (no jump over the shaft)
    for (const s32 y : {160, 260})
    {
        NavFeature stop = Feature(FeatureKind::eLiftStop, 450, y, 524, y + 20);
        stop.mA = y == 160 ? 1 : 0;
        in.mFeatures.push_back(stop);
    }
    NavGraph map;
    map.Build(in);
    World world;
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 160;
    const BotCore::WorldView view(world, abe, map);
    const auto down = [&](const std::vector<s32>& way) { return std::any_of(way.begin(), way.end(), [&](s32 at) { return map.Edges()[static_cast<std::size_t>(at)].mShaft >= 0; }); };
    const std::vector<s32> rides = view.WayEdges(map.NodeAt(325, 160, false), map.NodeAt(500, 340, false));
    ASSERT_FALSE(rides.empty()) << map.Text();
    EXPECT_TRUE(std::any_of(rides.begin(), rides.end(), [&](s32 at) { return map.Edges()[static_cast<std::size_t>(at)].mKind == EdgeKind::eLift; }));
    EXPECT_FALSE(down(rides));
    EXPECT_TRUE(down(view.WayEdges(map.NodeAt(540, 260, false), map.NodeAt(500, 340, false))));
    // (nor is it what bars the way: the lift that stands at its top stop is no thing before it)
    EXPECT_TRUE(view.ThingsBefore(map.NodeAt(325, 160, false), {map.NodeAt(500, 340, false)}).empty());
}

// Four stops, from each of which the lift goes to more than one other: followed from stop to stop they lead round, and each is taken once (it had no end before)
TEST_F(BotCoreWays, ARopeStandsOnceForEachStopOfAShaftWhoseRidesLeadRound)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 720;
    for (const s32 y : {100, 250, 400, 550})
    {
        in.mLines.push_back(Line(250, y, 450, y, 0));
        NavFeature stop = Feature(FeatureKind::eLiftStop, 450, y, 524, y + 20);
        stop.mA = y == 100 ? 1 : 0;
        stop.mGuid = Guid::NewGuid();
        in.mFeatures.push_back(stop);
    }
    NavGraph map;
    map.Build(in);
    World world;
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 100;
    const BotCore::WorldView view(world, abe, map);
    std::vector<BotCore::Lever> ropes;
    for (const BotCore::Lever& lever : view.Levers())
    {
        if (lever.mKind == BotCore::Lever::Kind::eRope)
        {
            ropes.push_back(lever);
        }
    }
    ASSERT_FALSE(ropes.empty());
    std::vector<u32> others = {BotCore::NumberOfGuid(in.mFeatures[1].mGuid), BotCore::NumberOfGuid(in.mFeatures[2].mGuid), BotCore::NumberOfGuid(in.mFeatures[3].mGuid)};
    std::sort(others.begin(), others.end());
    for (BotCore::Lever& rope : ropes)
    {
        std::sort(rope.mHangs.begin(), rope.mHangs.end());
        EXPECT_EQ(rope.mHangs, others);
    }
}

// A lever whose switch moves the lift that lies between him and a Scrab: the Scrab can be sent off with the lift. He goes over the platform, comes back to the
// lever, and pulls when the game says it stands on the platform; it is done when the lift rests again and the Scrab has lost him. A lever that moves no lift is none
TEST_F(BotCoreWays, AHunterOnALiftIsSentOffByTheLeverThatMovesIt)
{
    for (const s32 leverSwitch : {27, 26})
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 260, 450, 260, 0));
        in.mLines.push_back(Line(524, 260, 700, 260, 0));
        NavFeature here = Feature(FeatureKind::eLiftStop, 450, 260, 524, 280);
        here.mA = 1;
        NavFeature below = Feature(FeatureKind::eLiftStop, 450, 440, 524, 460);
        below.mSwitch = 27;
        in.mFeatures.push_back(here);
        in.mFeatures.push_back(below);
        NavGraph map;
        map.Build(in);
        World world;
        Entity lever = MakeEntity(EntityKind::eLever, 9, 300, 236, 350, 260);
        lever.mSwitch = leverSwitch;
        world.mEntities.push_back(lever);
        Entity scrab = MakeEntity(EntityKind::eScrab, 8000, 635, 240, 659, 260);
        scrab.mGuid = Guid::NewGuid();
        world.mEntities.push_back(scrab);
        AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mX = 325;
        abe.mY = 260;
        const BotCore::WorldView view(world, abe, map);
        BotCore::PossibleActions offers;
        BotCore::Fry::Find(view, offers);
        ASSERT_EQ(offers.All().size(), leverSwitch == 27 ? 1u : 0u);
        if (leverSwitch == 27)
        {
            const BotCore::Action& send = *offers.All()[0];
            EXPECT_EQ(send.Text(), "Send hunter#8000 off by the lift of lever#9");
            EXPECT_EQ(send.ExpectedResult(), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid))});
            const BotCore::Lines lines = send.InputToPerform(view);
            ASSERT_FALSE(lines.empty());
            const BotCore::Line& line = lines[0];
            EXPECT_EQ(line.back().mFact, BotCore::LiftsRest());
            const auto press = std::find_if(line.begin(), line.end(), [](const BotCore::Step& s) { return s.mKind == BotCore::Step::Kind::ePress && s.mBits == static_cast<u32>(Btn::eAction); });
            ASSERT_NE(press, line.end());
            const s32 stop = map.Nodes()[static_cast<std::size_t>(map.NodeAt(487, 260, false))].mLiftStop;
            ASSERT_GE(stop, 0);
            EXPECT_EQ((press - 1)->mFact, BotCore::OnALift(8000, stop)); // (the pull waits for it to stand on the platform of that lift)
            EXPECT_EQ((press + 1)->mFact, BotCore::LiftsRest(false));
            const s32 below = map.Nodes()[static_cast<std::size_t>(map.NodeAt(487, 440, false))].mLiftStop;
            EXPECT_EQ((press + 2)->mFact, BotCore::OnALift(8000, below)); // (it has gone with the lift: it stands on the platform down there)
            EXPECT_EQ(send.EndCell(view, 0), view.CellOf(BotCore::Who::Abe()));
            // (the game's word: on the platform's cell it is on the lift, on the floor beside it not)
            World there = world;
            Bot::ScrabAt at;
            at.mId = 8000;
            at.mX = 487;
            at.mY = 260;
            there.mScrabs.push_back(at);
            EXPECT_TRUE(BotCore::WorldView::Live(there, abe, map, BotCore::OnALift(8000, stop)));
            EXPECT_FALSE(BotCore::WorldView::Live(there, abe, map, BotCore::OnALift(8000, stop + 1))); // (another lift's)
            there.mScrabs[0].mX = 635;
            EXPECT_FALSE(BotCore::WorldView::Live(there, abe, map, BotCore::OnALift(8000, stop)));
        }
    }
}

// The hunter stands where its screen begins, next door: one way more goes on to its screen only until it is after him, and back to the lever
TEST_F(BotCoreWays, AHunterNextDoorIsCalledOnToTheLiftFromTheEdgeOfItsScreen)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 450, 260, 0));
    in.mLines.push_back(Line(524, 260, 1600, 260, 0));
    NavFeature here = Feature(FeatureKind::eLiftStop, 450, 260, 524, 280);
    here.mA = 1;
    NavFeature below = Feature(FeatureKind::eLiftStop, 450, 440, 524, 460);
    below.mSwitch = 27;
    in.mFeatures.push_back(here);
    in.mFeatures.push_back(below);
    NavGraph map;
    map.Build(in);
    for (const s32 x : {600, 1400})
    {
        World world;
        Entity lever = MakeEntity(EntityKind::eLever, 9, 300, 236, 350, 260);
        lever.mSwitch = 27;
        world.mEntities.push_back(lever);
        Entity scrab = MakeEntity(EntityKind::eScrab, 8000, x - 12, 240, x + 12, 260);
        scrab.mGuid = Guid::NewGuid();
        world.mEntities.push_back(scrab);
        AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mX = 325;
        abe.mY = 260;
        const BotCore::WorldView view(world, abe, map);
        BotCore::PossibleActions offers;
        BotCore::Fry::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        const BotCore::Line& last = lines.back();
        const auto until = std::find_if(last.begin(), last.end(), [](const BotCore::Step& s) { return s.mKind == BotCore::Step::Kind::eHoldUntil && s.mFact == BotCore::Hunts(8000); });
        EXPECT_EQ(until != last.end(), x == 1400);
        EXPECT_EQ(last.back().mFact, BotCore::LiftsRest());
    }
}

// A Slig on the lower floor, on its own screen, that comes after whom it has seen (its data says so): he goes to it, back to a floor of another screen and level,
// and rests until the Slig stands on the screen he is on; its own calm is not kept, and it is another thing then
TEST_F(BotCoreWays, ASligIsDrawnOffItsScreenToWhereHeRests)
{
    NavGraph map;
    NavInput floors = TwoFloors();
    floors.mCamW = 375; // (two screens: the Slig is on the second)
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    floors.mFeatures.push_back(hoist);
    map.Build(floors);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 8002, 550, 240, 574, 260);
    slig.mGuid = Guid::NewGuid();
    world.mEntities.push_back(slig);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 160;
    BotCore::PossibleActions offers;
    BotCore::Lure::Find(BotCore::WorldView(world, abe, map), offers);
    EXPECT_TRUE(offers.All().empty()); // (its data does not say that it comes after whom it has seen)
    world.mEntities[0].mInputs[1] = 1;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Sligs().size(), 1u);
    BotCore::Lure::Find(view, offers);
    ASSERT_FALSE(offers.All().empty());
    const BotCore::Action& lure = *offers.All()[0];
    const BotCore::Fact onItsScreen = BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 8002});
    EXPECT_EQ(lure.ExpectedResult(), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(slig.mGuid))});
    EXPECT_EQ(lure.TakesSlig(), 8002u);
    EXPECT_EQ(lure.TurnsAway(), BotCore::NumberOfGuid(slig.mGuid)); // (it is dearer each time, and comes to an end)
    const BotCore::Lines lines = lure.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines[0].back().mFact, onItsScreen);
    // (he may leave it on a screen between: then the plan is made anew from there, and nothing of the old one is asked from the end of the line)
    for (std::size_t i = 0; i < lines.size(); i++)
    {
        EXPECT_EQ(lure.LeadsToTheNext(view, i), lines[i].back().mFact == onItsScreen) << i;
    }
    EXPECT_FALSE(lure.LeadsToTheNext(view, lines.size() - 1));
    // (its shots go over who rolls: he comes and goes that way too)
    EXPECT_TRUE(std::any_of(lines.begin(), lines.end(), [](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mGait == Gait::eRoll; }); }));
    for (const auto& offer : offers.All())
    {
        const NavNode& rest = map.Nodes()[static_cast<std::size_t>(offer->EndCell(view, 0))];
        EXPECT_EQ(rest.mY, 160);
        EXPECT_NE(map.CameraOf(rest.mX, rest.mY), map.CameraOf(550, 260));
    }
}

// A Paramite that is after him and on another screen looks for no meat and does nothing: he goes to a floor of another level and waits there until it has lost him, or
// goes as far as its screen first. One that is not after him, or is with him on his screen, is left to be fed
TEST_F(BotCoreWays, AParamiteThatIsAfterHimIsLostFromAnotherLevel)
{
    NavGraph map;
    NavInput floors = TwoFloors();
    floors.mCamW = 375; // (two screens: it is on the second)
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    floors.mFeatures.push_back(hoist);
    map.Build(floors);
    World world;
    Entity paramite = MakeEntity(EntityKind::eParamite, 8003, 550, 240, 574, 260);
    paramite.mGuid = Guid::NewGuid();
    world.mEntities.push_back(paramite);
    ParamiteAt at;
    at.mId = 8003;
    at.mX = 562;
    at.mY = 260;
    world.mParamites.push_back(at);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mY = 260;
    for (const auto& [after, x] : std::vector<std::pair<bool, s32>>{{false, 325}, {true, 500}, {true, 325}})
    {
        const bool far = after && x < floors.mCamW;
        world.mParamites[0].mChasing = after;
        abe.mX = x;
        const BotCore::WorldView view(world, abe, map);
        BotCore::PossibleActions offers;
        BotCore::Lure::Find(view, offers);
        ASSERT_EQ(offers.All().empty(), !far);
        for (const auto& offer : offers.All())
        {
            EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(offer->EndCell(view, 0))].mY, 160);
            EXPECT_GT(offer->InputToPerform(view).size(), 2u); // (at once, and by way of its screen)
            for (const BotCore::Line& line : offer->InputToPerform(view))
            {
                EXPECT_EQ(line.back().mFact, BotCore::Hunts(8003, false));
                EXPECT_TRUE(std::none_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mFact == BotCore::Hunts(8003); })); // (it need not be woken first)
            }
        }
    }
}

// A Slog that waits beyond the last cell of its floor (the edge of a screen) is in the nearest cell of it: it can be drawn off like any other
TEST_F(BotCoreWays, AHunterBeyondTheLastCellOfItsFloorIsInTheNearestOne)
{
    NavGraph map;
    map.Build(TwoFloors());
    s32 last = 0;
    for (const NavNode& node : map.Nodes())
    {
        last = node.mY == 260 ? std::max(last, node.mX) : last;
    }
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 8001, last + 50, 240, last + 70, 260);
    slog.mGuid = Guid::NewGuid();
    world.mEntities.push_back(slog);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 160;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Hunters().size(), 1u);
    ASSERT_LT(map.NodeAt(last + 60, 260, false), 0);
    EXPECT_EQ(view.Hunters()[0].mCell, map.NodeAt(last, 260, false));
    // (a Scrab the game has now, at the end of its floor: without a cell nobody could draw it off)
    world.mEntities.back() = MakeEntity(EntityKind::eScrab, 8002, 400, 240, 420, 260);
    Bot::ScrabAt at;
    at.mId = 8002;
    at.mX = last + 60;
    at.mY = 260;
    world.mScrabs.push_back(at);
    const BotCore::WorldView there(world, abe, map);
    ASSERT_EQ(there.Hunters().size(), 1u);
    EXPECT_EQ(there.Hunters()[0].mCell, map.NodeAt(last, 260, false));
}

// A hunter whose own floor has a well: the first rest offered is where the well throws him, on its own level. He calls it by a chant from where he meets it,
// runs to the well and through it, and the line ends where the well puts him down. With no well a rest is a floor of another level, and here none has a way
TEST_F(BotCoreWays, AHunterIsCalledAndLostThroughAWellOfItsFloor)
{
    for (const bool withWell : {false, true})
    {
        NavInput in = TwoFloors();
        NavFeature well = Feature(FeatureKind::eWellLocal, 275, 236, 299, 260);
        well.mC = 400;
        well.mD = 250;
        in.mFeatures.insert(in.mFeatures.end(), withWell ? 1 : 0, well);
        NavGraph map;
        map.Build(in);
        World world;
        Entity slog = MakeEntity(EntityKind::eSlog, 8001, 560, 240, 584, 260);
        slog.mGuid = Guid::NewGuid();
        world.mEntities.push_back(slog);
        AbeState abe;
        abe.mValid = true;
        abe.mOnGround = true;
        abe.mX = 350;
        abe.mY = 260;
        const BotCore::WorldView view(world, abe, map);
        BotCore::PossibleActions offers;
        BotCore::Lure::Find(view, offers);
        ASSERT_EQ(offers.All().empty(), !withWell); // (the floor above has no way up to it)
        if (!withWell)
        {
            continue;
        }
        const BotCore::Action& first = *offers.All()[0];
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(first.EndCell(view, 0))].mY, 260);
        const BotCore::Lines lines = first.InputToPerform(view);
        ASSERT_EQ(lines.size(), 1u);
        const BotCore::Line& line = lines[0];
        EXPECT_EQ(line.front().mKind, BotCore::Step::Kind::eHoldUntil);
        EXPECT_EQ(line.front().mBits, static_cast<u32>(Btn::eChant));
        EXPECT_EQ(line.front().mFact, BotCore::Hunts(8001));
        const auto isWell = [&map](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(step.mEdge)].mKind == EdgeKind::eWell; };
        EXPECT_EQ(std::count_if(line.begin(), line.end(), isWell), 1);
        EXPECT_TRUE(isWell(line.back()) || line.back().mKind == BotCore::Step::Kind::eMoveTo); // (no wait for it at the end)
        EXPECT_FALSE(first.WaitsThere());
    }
}

// A run goes on into a running jump without a stop at the cell it takes off from; a walk stops there
TEST_F(BotCoreWays, ARunGoesOnIntoTheJump)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(470, 160, 610, 160, 0));
    NavGraph map;
    map.Build(in);
    std::vector<s32> way;
    for (s32 x = 275; x < 400; x += 25)
    {
        const s32 from = map.NodeAt(x, 160, false);
        for (std::size_t i = 0; i < map.Edges().size(); i++)
        {
            const NavEdge& edge = map.Edges()[i];
            if (edge.mFrom == from && !edge.mLeft && edge.mKind == EdgeKind::eRunJump && !way.empty())
            {
                way.push_back(static_cast<s32>(i));
                const BotCore::Line run = BotCore::WayLine(map, way, Gait::eRun);
                const BotCore::Line walk = BotCore::WayLine(map, way, Gait::eWalk);
                ASSERT_FALSE(run.empty());
                EXPECT_EQ(run[0].mKind, BotCore::Step::Kind::eEdge);
                EXPECT_EQ(walk[0].mKind, BotCore::Step::Kind::eMoveTo);
                return;
            }
        }
        for (std::size_t i = 0; i < map.Edges().size(); i++)
        {
            const NavEdge& edge = map.Edges()[i];
            if (edge.mFrom == from && !edge.mLeft && edge.mKind == EdgeKind::eWalk)
            {
                way.push_back(static_cast<s32>(i));
                break;
            }
        }
    }
    FAIL() << "the map has no running jump over the gap";
}

// A stop he comes to with his hands on a ledge is one he hangs in; what he does from there begins with pulling himself up
TEST_F(BotCoreWays, AStopBehindALedgeIsMadeHangingFromIt)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(476, 160, 610, 160, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 477, 160, 501, 184);
    ledge.mDir = 1;
    ledge.mA = 1;
    in.mFeatures.push_back(ledge);
    NavGraph map;
    map.Build(in);
    const auto jump = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eHop && !e.mLeft && e.mFeature >= 0; });
    ASSERT_NE(jump, map.Edges().end());
    ASSERT_TRUE(BotCore::Hang::EndsOnALedge(map, static_cast<s32>(jump - map.Edges().begin())));
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), jump->mFrom));
    view.SetNearer({{jump->mTo}});
    const BotCore::Go stop(BotCore::Who::Abe(), {BotCore::PlaceKind::eNearer, 0});
    const BotCore::Lines lines = stop.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    ASSERT_FALSE(lines[0].empty());
    EXPECT_TRUE(lines[0].back().mHangs);
    EXPECT_TRUE(BotCore::Hang::PullUp(view, BotCore::Who::Abe()).empty());
    view.PretendAt(BotCore::Who::Abe(), jump->mTo);
    view.SetHangs();
    const BotCore::Line up = BotCore::Hang::PullUp(view, BotCore::Who::Abe());
    ASSERT_EQ(up.size(), 2u);
    EXPECT_EQ(up[0].mBits, static_cast<u32>(Btn::eUp));
    EXPECT_TRUE(BotCore::Hang::PullUp(view, BotCore::Who::Slig(5)).empty());
}

// The ledge he would hang from lies in a shadow: he hangs a moment, until who looks there looks away, and pulls himself up to stand where nobody sees him (the War Room's tunnel). By each gait
// he hangs another while. With no shadow there he stays hanging
TEST_F(BotCoreWays, AtALedgeInAShadowHePullsHimselfUpAndStandsInIt)
{
    for (const bool shadow : {true, false})
    {
        NavInput in;
        in.mLines.push_back(Line(250, 160, 400, 160, 0));
        in.mLines.push_back(Line(476, 160, 610, 160, 0));
        NavFeature ledge = Feature(FeatureKind::eEdge, 477, 160, 501, 184);
        ledge.mDir = 1;
        ledge.mA = 1;
        in.mFeatures.push_back(ledge);
        if (shadow)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 440, 80, 600, 161));
        }
        NavGraph map;
        map.Build(in);
        const auto jump = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eHop && !e.mLeft && e.mFeature >= 0; });
        ASSERT_NE(jump, map.Edges().end());
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), jump->mFrom));
        view.SetNearer({{jump->mTo}});
        const BotCore::Lines lines = BotCore::Go(BotCore::Who::Abe(), {BotCore::PlaceKind::eNearer, 0}).InputToPerform(view);
        ASSERT_GE(lines.size(), 2u);
        EXPECT_EQ(lines[0].back().mHangs, !shadow);
        if (shadow)
        {
            EXPECT_EQ(lines[0].back().mFact, BotCore::OnFloorOf(jump->mTo));
            EXPECT_LT(lines[0][lines[0].size() - 3].mFrames, lines[1][lines[1].size() - 3].mFrames);
        }
    }
}

// He waits ducked where he could stand: what he does next begins by getting up. Under a low ceiling the crouch is not his choice, and nothing is pressed
TEST(BotCoreLine, FromADuckHeGetsUpFirstButNotUnderALowCeiling)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    in.mLines.push_back(Line(400, 120, 475, 120, 3));
    NavGraph map;
    map.Build(in);
    const auto low = std::find_if(map.Nodes().begin(), map.Nodes().end(), [](const NavNode& n) { return n.mLow; });
    ASSERT_NE(low, map.Nodes().end());
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(300, 160, false)));
    EXPECT_TRUE(BotCore::Hang::PullUp(view, BotCore::Who::Abe()).empty());
    view.SetDucks();
    const BotCore::Line up = BotCore::Hang::PullUp(view, BotCore::Who::Abe());
    ASSERT_EQ(up.size(), 1u);
    EXPECT_EQ(up[0].mKind, BotCore::Step::Kind::ePress);
    EXPECT_EQ(up[0].mBits, static_cast<u32>(Btn::eUp));
    EXPECT_TRUE(BotCore::Hang::PullUp(view, BotCore::Who::Slig(5)).empty());
    view.PretendAt(BotCore::Who::Abe(), static_cast<BotCore::Cell>(low - map.Nodes().begin()));
    view.SetDucks();
    EXPECT_TRUE(BotCore::Hang::PullUp(view, BotCore::Who::Abe()).empty());
}

// A running jump he runs out of holds up with the way and the run key until he stands on the far floor: one that came down short hangs there and pulls up
TEST_F(BotCoreWays, ARunThroughJumpThatFallsShortPullsUp)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(470, 160, 610, 160, 0));
    NavGraph map;
    map.Build(in);
    const auto jump = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && !e.mLeft; });
    ASSERT_NE(jump, map.Edges().end());
    const auto live = [](const BotCore::Fact&) { return []() { return true; }; };
    const std::vector<Bot::LineStep> steps = BotCore::ToAskLine(BotCore::Who::Abe(), {BotCore::Step::Edge(static_cast<s32>(jump - map.Edges().begin()), true)}, map, live);
    ASSERT_EQ(steps.size(), 2u);
    EXPECT_EQ(steps[1].mUntilBits, static_cast<u32>(Btn::eRun | Btn::eRight | Btn::eUp));
}

// A run off a floor's end that catches a ledge the map has him fall past: the run's keys go until he stands or hangs, and with his hands on it up is held
TEST(BotCoreLine, ARunOffAFloorsEndPullsUpWhereItCatchesALedge)
{
    NavGraph map;
    map.Build(TwoFloors());
    const auto fall = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eFall; });
    ASSERT_NE(fall, map.Edges().end());
    bool hangs = false;
    const auto live = [&hangs](const BotCore::Fact& fact) { return [&hangs, fact]() { return hangs && fact == BotCore::HangsBy(-1); }; };
    const std::vector<Bot::LineStep> steps = BotCore::ToAskLine(BotCore::Who::Abe(), {BotCore::Step::Edge(static_cast<s32>(fall - map.Edges().begin()), true)}, map, live);
    ASSERT_EQ(steps.size(), 3u);
    EXPECT_EQ(steps[0].mUntilBits & Btn::eUp, 0u);
    EXPECT_FALSE(steps[0].mUntil());
    hangs = true;
    EXPECT_TRUE(steps[0].mUntil());
    EXPECT_EQ(steps[1].mUntilBits, static_cast<u32>(Btn::eUp));
    EXPECT_FALSE(steps[1].mUntil());
}

// Down on a floor he goes on from where he landed: only when no walk comes next does he go to the edge's own cell first
TEST_F(BotCoreWays, AWalkAfterALandingBeginsWhereHeLanded)
{
    NavGraph map;
    map.Build(TwoFloors());
    const auto fall = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eFall && !e.mLeft; });
    ASSERT_NE(fall, map.Edges().end());
    const auto walk = std::find_if(map.Edges().begin(), map.Edges().end(), [&fall](const NavEdge& e) { return e.mKind == EdgeKind::eWalk && !e.mLeft && e.mFrom == fall->mTo; });
    ASSERT_NE(walk, map.Edges().end());
    const s32 first = static_cast<s32>(fall - map.Edges().begin());
    const BotCore::Line on = BotCore::WayLine(map, {first, static_cast<s32>(walk - map.Edges().begin())}, Gait::eWalk);
    const BotCore::Line alone = BotCore::WayLine(map, {first}, Gait::eWalk);
    ASSERT_EQ(on.size(), 2u);
    ASSERT_EQ(alone.size(), 1u);
    EXPECT_TRUE(on[0].mWalksOn);
    EXPECT_FALSE(alone[0].mWalksOn);
    const auto live = [](const BotCore::Fact&) { return []() { return true; }; };
    EXPECT_EQ(BotCore::ToAskLine(BotCore::Who::Abe(), {on[0]}, map, live).size() + 1, BotCore::ToAskLine(BotCore::Who::Abe(), {alone[0]}, map, live).size());
}

// A way that was no way from one screen is asked again from another one, and is still none when he is back on the first
TEST_F(BotCoreWays, ANoToAWayHoldsForTheScreenItWasTriedFrom)
{
    NavInput in = TwoFloors();
    in.mLines.push_back(Line(1300, 260, 1600, 260, 0));
    NavGraph map;
    map.Build(in);
    const BotCore::Cell here = map.NodeAt(300, 260, false);
    const BotCore::Cell there = map.NodeAt(1400, 260, false);
    ASSERT_GE(here, 0);
    ASSERT_GE(there, 0);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    BotCore::Never never;
    never.mAction = "Go to place 0#7";
    never.mWayFrom = here;
    BotCore::Never word = never;
    word.mAction = "Rescue Mudokon#7 via portal#1";
    word.mWayFrom = -1;
    EXPECT_EQ(BotCore::Runner::HoldingFrom(view, {never, word}).size(), 2u);
    view.PretendAt(BotCore::Who::Abe(), there);
    EXPECT_EQ(BotCore::Runner::HoldingFrom(view, {never, word}).size(), 1u);
    view.PretendAt(BotCore::Who::Abe(), here);
    EXPECT_EQ(BotCore::Runner::HoldingFrom(view, {never, word}).size(), 2u);
}

// He goes to a bomb because it bars a way: the no to that way comes with him to the bomb's screen, or he would forget there what he came for
TEST_F(BotCoreWays, ANoComesWithHimToWhatEndsIt)
{
    NavInput in = TwoFloors();
    in.mLines.push_back(Line(1300, 260, 1600, 260, 0));
    NavGraph map;
    map.Build(in);
    const BotCore::Cell here = map.NodeAt(300, 260, false);
    const BotCore::Cell there = map.NodeAt(1400, 260, false);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), here));
    const Guid bomb = Guid::NewGuid();
    BotCore::Never::Stopper stopper;
    stopper.mTlv = bomb;
    BotCore::Never never;
    never.mAction = "Go to place 0#7";
    never.mWayFrom = here;
    never.mStoppers.push_back(stopper);
    BotCore::Never other = never;
    other.mAction = "Go to place 0#8";
    other.mStoppers[0].mTlv = Guid::NewGuid();
    std::vector<BotCore::Never> nevers = {never, other};
    view.PretendAt(BotCore::Who::Abe(), there);
    BotCore::Runner::KeepWhatHeCameFor(nevers, {BotCore::Changed(BotCore::NumberOfGuid(bomb))}, there);
    const std::vector<BotCore::Never> holding = BotCore::Runner::HoldingFrom(view, nevers);
    ASSERT_EQ(holding.size(), 1u);
    EXPECT_EQ(holding[0].mAction, never.mAction);
}

// A Slog is shot by the Slig he holds from the floor the Slog is on NOW (the game's place of it, not its TLV's); its death is the proof, and a dead one is no target
TEST_F(BotCoreWays, TheHeldSligShootsAHunterWhereItIsNow)
{
    NavGraph map;
    map.Build(TwoFloors());
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 5, 300, 240, 324, 260));
    SligAt held;
    held.mId = 5;
    held.mX = 300;
    held.mY = 260;
    held.mPossessed = true;
    world.mSligs.push_back(held);
    Entity slog = MakeEntity(EntityKind::eSlog, 9, 300, 140, 324, 160); // (its TLV: on the upper floor)
    slog.mGuid = Guid::NewGuid();
    slog.mLive = true;
    slog.mLiveX = 500;
    slog.mLiveY = 260;
    world.mEntities.push_back(slog);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 160;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Hunters().size(), 1u);
    EXPECT_EQ(view.Hunters()[0].mCell, map.NodeAt(500, 260, false));
    EXPECT_FALSE(view.IsTrue(BotCore::Dead(9)));
    const std::vector<BotCore::Cell> from = view.CellsOf({BotCore::PlaceKind::eShootFrom, 9});
    ASSERT_FALSE(from.empty());
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(from[0])].mY, 260);
    BotCore::PossibleActions offers;
    BotCore::Shoot::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& shoot = *offers.All()[0];
    EXPECT_EQ(shoot.Text(), "Shoot hunter#9 with Slig#5");
    EXPECT_EQ(shoot.ExpectedResult(), (BotCore::Facts{BotCore::Dead(9), BotCore::Changed(BotCore::NumberOfGuid(slog.mGuid))}));
    const BotCore::Lines lines = shoot.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_FALSE(lines[0][0].mLeft); // (it faces where the Slog is)
    EXPECT_EQ(lines[0][lines[0].size() - 2].mFact, BotCore::Dead(9));
    world.mEntities.back().mGone = true;
    const BotCore::WorldView after(world, abe, map);
    EXPECT_TRUE(after.IsTrue(BotCore::Dead(9)));
    BotCore::PossibleActions none;
    BotCore::Shoot::Find(after, none);
    EXPECT_TRUE(none.All().empty());
}

// A kennel is no hunter that is drawn off or shot where it stands: the held Slig goes to just off its screen, runs in, faces it and holds the trigger until it is
// empty
TEST_F(BotCoreWays, TheHeldSligEmptiesAKennelFromTheEdgeOfItsScreen)
{
    NavInput in = TwoFloors();
    in.mLines.push_back(Line(610, 260, 1700, 260, 0)); // (on over the seam to the next screen)
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 5, 1600, 240, 1624, 260));
    SligAt held;
    held.mId = 5;
    held.mX = 1600;
    held.mY = 260;
    held.mPossessed = true;
    world.mSligs.push_back(held);
    Entity kennel = MakeEntity(EntityKind::eSlog, 9, 288, 240, 312, 260);
    kennel.mGuid = Guid::NewGuid();
    kennel.mSpawner = true;
    kennel.mMore = 8;
    world.mEntities.push_back(kennel);
    const BotCore::WorldView view(world, AbeState(), map);
    EXPECT_TRUE(view.Hunters().empty());
    ASSERT_EQ(view.Kennels().size(), 1u);
    EXPECT_EQ(view.Kennels()[0].mMore, 8);
    const std::vector<BotCore::Cell> before = view.CellsOf({BotCore::PlaceKind::eShootFrom, 9});
    EXPECT_TRUE(std::any_of(before.begin(), before.end(), [&](BotCore::Cell cell) { return X(map, cell) > 1024; })); // (off its screen)
    BotCore::PossibleActions offers;
    BotCore::EmptyKennel::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& empty = *offers.All()[0];
    EXPECT_EQ(empty.ExpectedResult(), (BotCore::Facts{BotCore::Dead(9), BotCore::Changed(BotCore::NumberOfGuid(kennel.mGuid))}));
    const BotCore::Lines lines = empty.InputToPerform(view);
    ASSERT_GE(lines.size(), 2u);
    ASSERT_EQ(lines[0].size(), 5u);
    EXPECT_LT(X(map, lines[0][0].mCell), 1024); // (it runs in on to the first cell of the kennel's screen)
    EXPECT_GT(X(map, lines[0][0].mCell), X(map, lines[1][0].mCell));
    EXPECT_TRUE(lines[0][1].mLeft);
    EXPECT_EQ(lines[0][3].mKind, BotCore::Step::Kind::eHoldUntil); // (once its switch has set it going)
    EXPECT_EQ(lines[0][3].mFact, BotCore::Dead(9));
    EXPECT_TRUE(lines[0][0].mWhereItEnds);
    EXPECT_FALSE(lines.back()[0].mWhereItEnds);
    BotCore::PossibleActions all;
    BotCore::Go::Find(view, all);
    EXPECT_TRUE(std::any_of(all.All().begin(), all.All().end(), [](const auto& go) { return go->Text() == "Slig goes to place 6#9"; }));
    world.mEntities.back().mGone = true;
    const BotCore::WorldView after(world, AbeState(), map);
    EXPECT_TRUE(after.IsTrue(BotCore::Dead(9)));
    EXPECT_TRUE(after.Kennels().empty());
}

// The way of a Slig he holds: it walks and drops off a floor's end (and rides a lift), it neither hops nor climbs
TEST_F(BotCoreWays, ASligsWayWalksAndDropsButDoesNotClimb)
{
    NavGraph map;
    map.Build(TwoFloors());
    const BotCore::WorldView view(map);
    const BotCore::Cell up = map.NodeAt(325, 160, false);
    const BotCore::Cell down = map.NodeAt(500, 260, false);
    const BotCore::Cell beside = map.NodeAt(300, 260, false);
    EXPECT_TRUE(view.SligsWay(down, up).empty());
    EXPECT_FALSE(view.SligsWay(beside, down).empty());
    const std::vector<s32> drops = view.SligsWay(up, down);
    ASSERT_FALSE(drops.empty());
    const auto live = [](const BotCore::Fact&) { return std::function<bool()>([]() { return true; }); };
    // (the drop is a step of its own pilot, and a walk to the cell the map lands it in)
    const std::vector<Bot::LineStep> steps = BotCore::ToAskLine(BotCore::Who::Slig(1), BotCore::WayLine(map, drops, Bot::Gait::eWalk), map, live);
    ASSERT_FALSE(steps.empty());
    EXPECT_TRUE(std::all_of(steps.begin(), steps.end(), [](const Bot::LineStep& step) { return step.mDrive != nullptr; }));
}

// The game made a running jump the map reckons none of: it is the map's from then on, after the ways it has; where the map has one of that kind already the game's adds none
TEST_F(BotCoreWays, AMoveOnlyTheGameKnowsFillsAHoleOfTheMap)
{
    NavInput in = TwoFloors();
    in.mLines.push_back(Line(1300, 40, 1600, 40, 0)); // (on another screen and far above: no jump the map reckons goes there)
    NavGraph plain;
    plain.Build(in);
    const auto jumps = [](const NavGraph& map) { return std::count_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump; }); };
    const BotCore::Cell from = plain.NodeAt(575, 260, false);
    const BotCore::Cell to = plain.NodeAt(1400, 40, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    MadeMove move;
    move.mKind = MadeMove::Kind::eRunJump;
    move.mX = plain.Nodes()[static_cast<std::size_t>(from)].mX;
    move.mY = 260;
    move.mToX = plain.Nodes()[static_cast<std::size_t>(to)].mX;
    move.mToY = 40;
    move.mTakeOff = move.mX + 25;
    in.mMeasured = true;
    in.mMade.push_back(move);
    NavGraph filled;
    filled.Build(in);
    EXPECT_EQ(jumps(filled), jumps(plain) + 1);
    const auto jump = std::find_if(filled.Edges().begin(), filled.Edges().end(), [&](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mFrom == from && e.mTo == to; });
    ASSERT_NE(jump, filled.Edges().end());
    EXPECT_EQ(jump->mX, move.mTakeOff);
}

// The key of a chant is let go and the chant goes on: the line is over when he is free again, or when the chant has given him a Slig
TEST_F(BotCoreWays, AChantIsOverWhenHeIsFreeOrASligIsHis)
{
    NavGraph map;
    map.Build(TwoFloors());
    Bot::World world;
    world.mSligs.resize(1);
    Bot::AbeState abe;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::ChantOver()));
    abe.mChanting = true;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::ChantOver()));
    world.mSligs[0].mPossessed = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::ChantOver()));
    const auto live = [](const BotCore::Fact&) { return std::function<bool()>([]() { return true; }); };
    const std::vector<Bot::LineStep> steps = BotCore::ToAskLine(BotCore::Who::Abe(), {BotCore::Step::HoldUntil(Bot::Btn::eChant, BotCore::Rescued(7))}, map, live);
    EXPECT_EQ(steps.size(), 2u);
}

// A held Slig is sent only where its way leads: down to a floor below it, not up to one above (else he goes and takes over one that is no use to him)
TEST_F(BotCoreWays, AHeldSligIsSentOnlyWhereItsWayLeads)
{
    NavGraph map;
    map.Build(TwoFloors());
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Sligger held;
    held.mFloorCell = map.NodeAt(300, 260, false);
    BotCore::Sligger other;
    other.mId = 6;
    other.mFloorCell = map.NodeAt(300, 160, false);
    view.Add(other);
    view.Refresh();
    EXPECT_FALSE(view.WalksTo(held, {BotCore::PlaceKind::eShootFrom, 6}));
    held.mFloorCell = map.NodeAt(300, 160, false);
    EXPECT_TRUE(view.WalksTo(held, {BotCore::PlaceKind::eShootFrom, 6}));
    BotCore::Sligger below;
    below.mId = 7;
    below.mFloorCell = map.NodeAt(500, 260, false);
    view.Add(below);
    view.Refresh();
    EXPECT_TRUE(view.WalksTo(held, {BotCore::PlaceKind::eShootFrom, 7}));
}

// The floor of a Slig whose screen is not loaded is the one the game will stand it on, under the top left of its rectangle, not the one its lower edge is near
TEST_F(BotCoreWays, ASligNotMadeYetStandsWhereTheGameWillPutIt)
{
    NavGraph map;
    map.Build(TwoFloors());
    World world;
    Entity slig;
    slig.mKind = EntityKind::eSlig;
    slig.mId = 5;
    slig.mX1 = 300;
    slig.mX2 = 500;
    slig.mY1 = 150;
    slig.mY2 = 260;
    world.mEntities.push_back(slig);
    const BotCore::WorldView view(world, AbeState(), map);
    ASSERT_EQ(view.Sligs().size(), 1u);
    EXPECT_EQ(view.Sligs()[0].mFloorCell, map.NodeAt(300, 160, false));
}

// Where he can not stay at a lever he runs there and pulls it in one line. It is the last thing planned: to go there first and pull it then comes before it
TEST_F(BotCoreWays, HeRunsToALeverAndPullsItInOneLine)
{
    NavGraph map;
    map.Build(TwoFloors());
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 400, 240, 424, 260);
    lever.mSwitch = 70;
    world.mEntities = {lever};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 500;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::DashPull::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    ASSERT_GE(lines[0].size(), 2u);
    EXPECT_EQ(lines[0].front().mKind, BotCore::Step::Kind::eMoveTo);
    EXPECT_EQ(lines[0].back().mFact, BotCore::SwitchIs(70, 1));
    // (and each line once more with the run back to where he began: where what falls on the lever's place lets nobody stay)
    ASSERT_EQ(lines.size() % 2, 0u);
    const BotCore::Line& out = lines[lines.size() / 2];
    ASSERT_GT(out.size(), lines[0].size());
    EXPECT_EQ(out[lines[0].size() - 1].mFact, BotCore::SwitchIs(70, 1));
    EXPECT_EQ(out.back().mKind, BotCore::Step::Kind::eMoveTo);
    EXPECT_NE(offers.All()[0]->EndCell(view, 0), view.CellOf(BotCore::Who::Abe()));
    EXPECT_EQ(offers.All()[0]->EndCell(view, lines.size() / 2), view.CellOf(BotCore::Who::Abe()));
    BotCore::FindAll(view, offers);
    const Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::SwitchIs(70, 1)}, offers, {});
    ASSERT_EQ(plan.mSteps.size(), 2u);
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[1])]->Text(), "Pull lever#1");
    BotCore::Never never;
    never.mAction = offers.All()[static_cast<std::size_t>(plan.mSteps[0])]->Text();
    const Goap::Plan other = BotCore::Plan().Make(view, {BotCore::SwitchIs(70, 1)}, offers, {never});
    ASSERT_EQ(other.mSteps.size(), 1u);
    EXPECT_EQ(offers.All()[static_cast<std::size_t>(other.mSteps[0])]->Text(), "Run to lever#1 and pull it");
    world.mSwitches[70] = 1;
    BotCore::PossibleActions none;
    BotCore::DashPull::Find(BotCore::WorldView(world, abe, map), none);
    EXPECT_TRUE(none.All().empty());
}

// A Slig that comes out of its spawner with a lever is taken over once that lever is pulled: before that it is not there
TEST_F(BotCoreWays, ASligWhoseLeverIsNotPulledYetIsNotThereToBeTakenOver)
{
    NavGraph map;
    map.Build(TwoFloors());
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 5, 500, 240, 524, 260);
    slig.mSwitch = 25;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 300, 240, 324, 260);
    lever.mSwitch = 25;
    world.mEntities = {slig, lever};
    const auto needsTheLever = [&] {
        const BotCore::WorldView view(world, AbeState(), map);
        BotCore::PossibleActions offers;
        BotCore::TakeOver::Find(view, offers);
        const BotCore::Facts needs = offers.All().size() == 1 ? offers.All()[0]->Preconditions() : BotCore::Facts();
        EXPECT_FALSE(needs.empty());
        return std::find(needs.begin(), needs.end(), BotCore::SwitchIs(25, 1)) != needs.end();
    };
    EXPECT_TRUE(needsTheLever());
    world.mSwitches[25] = 1;
    EXPECT_FALSE(needsTheLever());
    world.mSwitches[25] = 0;
    world.mEntities.pop_back(); // (nothing he can pull lets it out: what does is the game's)
    EXPECT_FALSE(needsTheLever());
}

// A mine lies before his portal: no way goes there and the mine is named; once it is gone the way is free
TEST_F(BotCoreWays, AMineBeforeAPortalIsNamedAndTheWayIsFreeWhenItIsGone)
{
    NavInput in = WithAbesPortal();
    NavFeature mine = Feature(FeatureKind::eHazard, 460, 240, 484, 262);
    mine.mSwitch = World::HazardSwitch(2000);
    in.mFeatures.push_back(mine);
    NavGraph map;
    map.Build(in);
    World world;
    Entity there = MakeEntity(EntityKind::eMine, 2000, 460, 240, 484, 262);
    there.mSwitch = mine.mSwitch;
    world.mEntities.push_back(there);
    const BotCore::Cell from = map.NodeAt(300, 260, false);
    const BotCore::Cell to = map.NodeAt(1424, 260, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    const AbeState abe;
    const BotCore::WorldView barred(world, abe, map);
    EXPECT_TRUE(barred.WayEdges(from, to).empty());
    ASSERT_EQ(barred.ThingsBefore(from, {to}).size(), 1u);
    world.mEntities[0].mGone = true;
    const BotCore::WorldView gone(world, abe, map);
    EXPECT_TRUE(gone.ThingsBefore(from, {to}).empty());
    EXPECT_FALSE(gone.WayEdges(from, to).empty());
}

// A portal lets him out where the map has no way back from: that is the passage of the way; shut, no way goes there any more. A walk on one floor has none
TEST_F(BotCoreWays, APassageWithNoWayBackIsFoundAndCanBeShut)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    const BotCore::Cell from = map.NodeAt(300, 260, false);
    const BotCore::Cell near = map.NodeAt(400, 260, false);
    const BotCore::Cell to = map.NodeAt(1424, 260, false);
    const BotCore::WorldView view(map);
    EXPECT_EQ(BotCore::WayBack::PassageOf(view, from, near), -1);
    const s32 passage = BotCore::WayBack::PassageOf(view, from, to);
    ASSERT_GE(passage, 0);
    EXPECT_EQ(map.Edges()[static_cast<std::size_t>(passage)].mKind, EdgeKind::ePortal);
    map.Shut(passage);
    EXPECT_TRUE(view.WayEdges(from, to).empty());
    EXPECT_FALSE(view.WayEdges(from, near).empty());
    map.Shut(passage); // (twice is once)
    map.OpenAgain();   // (he left the path and comes in anew)
    const BotCore::WorldView anew(map);
    EXPECT_FALSE(anew.WayEdges(from, to).empty());
}

// Beyond a passage with no way back he goes to and fro over a drop he can climb back up from: that drop is one passage however often he takes it, and the one he is shut in
// behind is still the one he is put back before (Bonewerkz' path 4: 38 times down a step between two lots of mines, and the hop that took him in between them was kept no more)
TEST_F(BotCoreWays, ToAndFroOverADropHeCanClimbKeepsThePassageHeIsShutInBehind)
{
    NavInput in = WithAbesPortal();
    in.mLines.push_back(Line(1450, 160, 1550, 160, 0)); // (a ledge beyond the portal: off its right end he falls, at its left end he climbs it)
    NavFeature hoist = Feature(FeatureKind::eHoist, 1450, 160, 1474, 260);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavGraph map;
    map.Build(in);
    const BotCore::Cell near = map.NodeAt(400, 260, false);
    const BotCore::Cell to = map.NodeAt(1424, 260, false);
    const BotCore::Cell up = map.NodeAt(1525, 160, false);
    const BotCore::Cell down = map.NodeAt(1575, 260, false);
    const BotCore::WorldView view(map);
    bool blind = false;
    ASSERT_GE(BotCore::WayBack::PassageOf(view, up, down, &blind, true), 0);
    ASSERT_TRUE(blind); // (a fall, and the ledge takes him up again)
    BotCore::WayBack back;
    u32 frame = 0;
    const auto world = [&frame]() {
        Bot::Checkpoint kept;
        kept.mFrame = ++frame;
        return kept;
    };
    back.Note(view, near, to, "Go through", world);
    for (s32 time = 0; time < 20; time++)
    {
        back.Note(view, down, up, "Go up", world);
        back.Note(view, up, down, "Go down", world);
    }
    std::string what;
    ASSERT_TRUE(back.Choose(map, {}, what));
    EXPECT_NE(what.find("which is shut now"), std::string::npos) << what;
    EXPECT_EQ(back.BackTo(), 1u);
}

// He has been put back before a portal for who stopped him beyond it, as often as that is done, and then the portal is shut. The worlds from before are others now, without that way: each
// door is gone back to once more, the newest first, and not again before another passage is shut. No door is ever shut (the Stockyards' path 3: from the world before the portal he
// gets out, and it was thrown away)
TEST_F(BotCoreWays, ADoorIsGoneBackToOnceMoreWhenAPassageHasBeenShutSince)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    const BotCore::Cell from = map.NodeAt(300, 260, false);
    const BotCore::Cell near = map.NodeAt(400, 260, false);
    const BotCore::Cell to = map.NodeAt(1424, 260, false);
    const BotCore::WorldView view(map);
    BotCore::WayBack back;
    u32 frame = 0;
    const auto world = [&frame]() {
        Bot::Checkpoint kept;
        kept.mFrame = ++frame;
        return kept;
    };
    BotCore::Never::Stopper slig;
    slig.mType = ReliveTypes::eSlig;
    slig.mGuid = slig.mTlv = Guid::NewGuid();
    slig.mSaid = 1000; // (later than any world here)
    std::string what;
    // (he comes in, goes a step and through the portal; each time he is put back, that world is a door)
    const auto goesThrough = [&]() {
        back.Begin(world());
        back.Note(view, from, near, "Go", world);
        back.Note(view, near, to, "Go through", world);
    };
    goesThrough();
    s32 owed = 0;
    while (back.Choose(map, {slig}, what) && what.find("owes") != std::string::npos)
    {
        ASSERT_LT(++owed, 10);
        goesThrough();
    }
    EXPECT_EQ(owed, 3);
    EXPECT_NE(what.find("which is shut now"), std::string::npos) << what;
    EXPECT_TRUE(BotCore::WorldView(map).WayEdges(from, to).empty());
    // (stuck again and again: the four doors, each once)
    const auto doors = [&]() {
        std::vector<u32> frames;
        back.Begin(world());
        while (back.Choose(map, {slig}, what) && what.find("from there never") == std::string::npos)
        {
            EXPECT_NE(what.find("once more"), std::string::npos) << what;
            EXPECT_EQ(what.find("shut now"), std::string::npos) << what;
            frames.push_back(back.BackTo());
            back.Begin(world());
            back.Note(view, from, near, "Go", world);
            if (frames.size() > 20)
            {
                break;
            }
        }
        return frames;
    };
    const std::vector<u32> first = doors();
    EXPECT_EQ(first.size(), 4u);
    EXPECT_TRUE(std::is_sorted(first.rbegin(), first.rend()));
    EXPECT_TRUE(doors().empty());
    // (another passage is shut)
    map.OpenAgain();
    back.Begin(world());
    back.Note(view, from, near, "Go", world);
    back.Note(view, near, to, "Go through", world);
    ASSERT_TRUE(back.Choose(map, {slig}, what));
    EXPECT_NE(what.find("which is shut now"), std::string::npos) << what;
    EXPECT_EQ(doors().size(), 1u);
}

// Who had stopped him before he went through did not stop him beyond it: only who did is owed, and with nobody else the passage is shut (Rupture Farms' path 13: a Slig on the way he did
// not go was owed for the way he went, and with one thing left to throw he could not do away with both)
TEST_F(BotCoreWays, WhoStoppedHimBeforeThePassageIsNotOwedForIt)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    const BotCore::Cell near = map.NodeAt(400, 260, false);
    const BotCore::Cell to = map.NodeAt(1424, 260, false);
    const BotCore::WorldView view(map);
    const auto by = [](u32 said) {
        BotCore::Never::Stopper slig;
        slig.mType = ReliveTypes::eSlig;
        slig.mGuid = slig.mTlv = Guid::NewGuid();
        slig.mSaid = said;
        return slig;
    };
    const auto world = []() {
        Bot::Checkpoint kept;
        kept.mFrame = 10;
        return kept;
    };
    const BotCore::Never::Stopper before = by(10);
    const BotCore::Never::Stopper beyond = by(11);
    BotCore::WayBack back;
    std::string what;
    back.Note(view, near, to, "Go through", world);
    ASSERT_TRUE(back.Choose(map, {before, beyond}, what));
    const std::vector<BotCore::Never> owed = back.Owed(view);
    ASSERT_EQ(owed.size(), 1u) << what;
    EXPECT_EQ(owed[0].mStoppers[0].mTlv, beyond.mTlv);
    back.Note(view, near, to, "Go through", world);
    ASSERT_TRUE(back.Choose(map, {before}, what));
    EXPECT_NE(what.find("which is shut now"), std::string::npos) << what;
    EXPECT_EQ(back.Owed(view).size(), 1u);
}

// He is put back before the portal for a Slig beyond it, and with that debt there is nothing at all he can do there (Mudanchee's path 6: the other way, by the lever and the lock he had
// run past, was never thought of): the portal is shut after all, the debt falls, and it is that same world again. Not once he has done something there: then it is as it always was
TEST_F(BotCoreWays, WhereWhatIsOwedLeavesNothingToDoThePassageIsShut)
{
    for (const bool doesSomething : {false, true})
    {
        NavGraph map;
        map.Build(WithAbesPortal());
        const BotCore::Cell from = map.NodeAt(300, 260, false);
        const BotCore::Cell near = map.NodeAt(400, 260, false);
        const BotCore::Cell to = map.NodeAt(1424, 260, false);
        const BotCore::WorldView view(map);
        const auto world = []() {
            Bot::Checkpoint kept;
            kept.mFrame = 10;
            return kept;
        };
        BotCore::Never::Stopper slig;
        slig.mType = ReliveTypes::eSlig;
        slig.mGuid = slig.mTlv = Guid::NewGuid();
        slig.mSaid = 11;
        BotCore::WayBack back;
        std::string what;
        back.Note(view, near, to, "Go through", world);
        ASSERT_TRUE(back.Choose(map, {slig}, what));
        ASSERT_EQ(back.Owed(view).size(), 1u) << what;
        back.Begin(world());
        back.Note(view, -1, near, "", world); // (as he is put back there)
        doesSomething ? back.Note(view, from, near, "Go", world) : void();
        ASSERT_TRUE(back.Choose(map, {}, what) || doesSomething);
        EXPECT_EQ(what.find("it is shut now") != std::string::npos, !doesSomething) << what;
        EXPECT_EQ(back.Owed(view).empty(), !doesSomething);
        EXPECT_EQ(back.BackTo(), 10u);
    }
}

// What is owed there is what was owed when that door was kept: a debt made later, beyond the portal that is shut now, falls, and one from before stays (the Stockyards' path 3: a Slig that
// was in his way only beyond the portal had to be on another screen before it too, and the lure that had passed from that world did no more)
TEST_F(BotCoreWays, GoneBackToADoorOnceMoreOnlyWhatWasOwedThenIsOwed)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    const BotCore::Cell from = map.NodeAt(300, 260, false);
    const BotCore::Cell near = map.NodeAt(400, 260, false);
    const BotCore::Cell to = map.NodeAt(1424, 260, false);
    const BotCore::WorldView view(map);
    BotCore::WayBack back;
    std::string what;
    const auto by = []() {
        BotCore::Never::Stopper slig;
        slig.mType = ReliveTypes::eSlig;
        slig.mGuid = slig.mTlv = Guid::NewGuid();
        slig.mSaid = 1000; // (later than any world here)
        return slig;
    };
    const auto world = []() { return Bot::Checkpoint(); };
    std::vector<Guid> made; // the debts, in their order
    for (int i = 0; i < 4; i++)
    {
        back.Begin(world());
        back.Note(view, from, near, "Go", world);
        back.Note(view, near, to, "Go through", world);
        const BotCore::Never::Stopper slig = by();
        ASSERT_TRUE(back.Choose(map, {slig}, what)) << i;
        i < 3 ? made.push_back(slig.mTlv) : void();
    }
    ASSERT_NE(what.find("which is shut now"), std::string::npos) << what;
    const auto owed = [&]() {
        std::vector<Guid> now;
        for (const BotCore::Never& never : back.Owed(view))
        {
            now.push_back(never.mStoppers[0].mTlv);
        }
        return now;
    };
    EXPECT_EQ(owed(), made);
    // (the doors were kept with three debts, two, one and none)
    for (std::size_t left = 4; left-- > 0;)
    {
        ASSERT_TRUE(back.Choose(map, {by()}, what)) << left;
        EXPECT_EQ(owed(), std::vector<Guid>(made.begin(), made.begin() + static_cast<std::ptrdiff_t>(left))) << what;
        EXPECT_EQ(what.find("no longer owed: 1") != std::string::npos, left < 3) << what;
    }
    ASSERT_TRUE(back.Choose(map, {by()}, what));
    EXPECT_NE(what.find("from there never Go"), std::string::npos) << what; // (no door is left: the test below)
}

// The passage that is shut was the only way on, and nothing is left: it was not the passage but what he did. All are open again, and that action is a never from where he was before it,
// with nobody to it; so a few times and not for ever (Mudanchee's ender, path 9: every way leads over the drop he was shut in by, and he gets out when the Scrab is drawn off first)
TEST_F(BotCoreWays, WithNoPassageLeftWhatHeDidIsANeverAndEveryPassageIsOpenAgain)
{
    NavGraph map;
    map.Build(WithAbesPortal());
    const BotCore::Cell near = map.NodeAt(400, 260, false);
    const BotCore::Cell to = map.NodeAt(1424, 260, false);
    const BotCore::WorldView view(map);
    BotCore::WayBack back;
    std::string what;
    const auto world = []() {
        Bot::Checkpoint kept;
        kept.mFrame = 77;
        return kept;
    };
    EXPECT_FALSE(back.Choose(map, {}, what)); // (he has done nothing)
    s32 times = 0;
    for (; times < 10; times++)
    {
        const std::string action = "Go through " + std::to_string(times);
        back.Note(view, near, to, action, world);
        ASSERT_TRUE(back.Choose(map, {}, what));
        EXPECT_NE(what.find("which is shut now"), std::string::npos) << what;
        EXPECT_TRUE(BotCore::WorldView(map).WayEdges(near, to).empty());
        if (!back.Choose(map, {}, what))
        {
            break;
        }
        EXPECT_EQ(back.BackTo(), 77u);
        EXPECT_FALSE(BotCore::WorldView(map).WayEdges(near, to).empty());
        const std::vector<BotCore::Never> owed = back.Owed(view);
        ASSERT_EQ(owed.size(), static_cast<std::size_t>(times) + 1);
        EXPECT_EQ(owed.back().mAction, action);
        EXPECT_EQ(owed.back().mWayFrom, near);
        EXPECT_TRUE(owed.back().mStoppers.empty());
    }
    EXPECT_EQ(times, 3);
}

namespace
{
// The lower floor with a foot switch at 300 whose rock hangs right of it, and a Paramite beyond that
World WithAPlateAndAParamite(Guid& paramite)
{
    World world;
    Entity plate = MakeEntity(EntityKind::eFootSwitch, 3000, 288, 250, 312, 285);
    plate.mSwitch = 9;
    world.mAoPlates.push_back(plate);
    Entity rock = MakeEntity(EntityKind::eDropper, 3001, 340, 60, 360, 80);
    rock.mSwitch = 9;
    world.mEntities.push_back(rock);
    Entity hunter = MakeEntity(EntityKind::eParamite, 8000, 548, 240, 572, 260);
    hunter.mGuid = Guid::NewGuid();
    paramite = hunter.mGuid;
    world.mEntities.push_back(hunter);
    return world;
}

AbeState AbeAt(s32 x, s32 y)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = x;
    abe.mY = y;
    return abe;
}
} // namespace

// A foot switch with a rock to one side of it: the cells before and beyond it are known, and a hunter on the rocks' side, on the next screen, can be crushed by
// it: he goes in to it and runs back over the switch, at once or after it is seen to be after him near the edge of its screen, and the line ends when the game
// says it is dead. A switch whose rocks are on the other side of it is no use against that hunter
TEST_F(BotCoreWays, AHunterIsDrawnUnderTheRocksOfAFootSwitch)
{
    NavGraph map;
    NavInput floors = TwoFloors();
    floors.mCamW = 375; // (two screens: the Paramite is on the second)
    map.Build(floors);
    Guid paramite;
    World world = WithAPlateAndAParamite(paramite);
    Entity mate = world.mEntities.back();
    mate.mId = 8001;
    mate.mGuid = Guid::NewGuid();
    world.mEntities.push_back(mate); // (two of them hunt; one alone only follows, below)
    const BotCore::WorldView view(world, AbeAt(262, 260), map);
    ASSERT_EQ(view.Plates().size(), 1u);
    const BotCore::Plate plate = view.Plates()[0];
    EXPECT_EQ(plate.mOn, map.NodeAt(300, 260, false));
    EXPECT_GT(map.Nodes()[static_cast<std::size_t>(plate.mBefore)].mX, 300);
    EXPECT_LT(map.Nodes()[static_cast<std::size_t>(plate.mBeyond)].mX, 300);
    BotCore::PossibleActions offers;
    BotCore::Crush::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 2u);
    const BotCore::Action& crush = *offers.All()[0];
    EXPECT_EQ(crush.ExpectedResult(), (BotCore::Facts{BotCore::Dead(8000), BotCore::Changed(BotCore::NumberOfGuid(paramite))}));
    BotCore::Lines lines = crush.InputToPerform(view);
    ASSERT_GT(lines.size(), 1u);
    EXPECT_EQ(lines.back()[0].mCell, plate.mOn); // (the last way: from where he stands beyond it, the step on to it alone)
    lines.pop_back();
    bool waitsForTheHunt = false;
    bool runsOn = false;
    for (const BotCore::Line& line : lines)
    {
        EXPECT_EQ(line.back().mFact, BotCore::Dead(8000));
        EXPECT_EQ(line[line.size() - 2].mCell, plate.mBeyond);
        const auto hunted = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eUntil && step.mFact == BotCore::Hunts(8000); });
        runsOn = runsOn || hunted == line.end();
        if (hunted != line.end())
        {
            waitsForTheHunt = true;
            const NavNode& edge = map.Nodes()[static_cast<std::size_t>((hunted - 1)->mCell)];
            EXPECT_EQ(map.CameraOf(edge.mX, edge.mY), map.CameraOf(560, 260)); // (on its screen still)
        }
    }
    EXPECT_TRUE(waitsForTheHunt);
    EXPECT_TRUE(runsOn);
    // (one alone: he walks back, on beyond the switch, and waits for nobody to be after him)
    world.mEntities.pop_back();
    const BotCore::WorldView alone(world, AbeAt(262, 260), map);
    BotCore::PossibleActions one;
    BotCore::Crush::Find(alone, one);
    ASSERT_EQ(one.All().size(), 1u);
    const BotCore::Line led = one.All()[0]->InputToPerform(alone)[0];
    ASSERT_GE(led.size(), 3u);
    EXPECT_EQ(led[led.size() - 2].mGait, Gait::eWalk);
    EXPECT_LE(map.Nodes()[static_cast<std::size_t>(led[led.size() - 2].mCell)].mX, map.Nodes()[static_cast<std::size_t>(plate.mBeyond)].mX);
    EXPECT_EQ(led.back().mFact, BotCore::Dead(8000));
    // (the rock on the other side: it would come down on him, not on what follows him)
    world.mEntities[0] = MakeEntity(EntityKind::eDropper, 3001, 240, 60, 260, 80);
    world.mEntities[0].mSwitch = 9;
    BotCore::PossibleActions none;
    BotCore::Crush::Find(BotCore::WorldView(world, AbeAt(262, 260), map), none);
    EXPECT_TRUE(none.All().empty());
}

// One that is after him already while he stands beyond the switch: the first line is the step on to the switch alone (the ask's start is the wait)
TEST_F(BotCoreWays, AHunterThatComesIsCrushedByTheStepOnToTheSwitch)
{
    NavGraph map;
    map.Build(TwoFloors());
    Guid paramite;
    World world = WithAPlateAndAParamite(paramite);
    ParamiteAt after;
    after.mId = 8000;
    after.mX = 560;
    after.mY = 260;
    after.mChasing = true;
    world.mParamites.push_back(after);
    const BotCore::WorldView view(world, AbeAt(262, 260), map);
    ASSERT_TRUE(view.IsTrue(BotCore::Hunts(8000)));
    BotCore::PossibleActions offers;
    BotCore::Crush::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Line first = offers.All()[0]->InputToPerform(view)[0];
    ASSERT_EQ(first.size(), 2u); // (he stands beyond it already)
    EXPECT_EQ(view.CellOf(BotCore::Who::Abe()), view.Plates()[0].mBeyond);
    EXPECT_EQ(first[0].mCell, view.Plates()[0].mOn);
    EXPECT_EQ(first[1].mFact, BotCore::Dead(8000));
}

// A Paramite that hangs in its web over a floor is in the cell under it: that is where it comes down
TEST_F(BotCoreWays, AHunterInItsWebIsOverTheCellItComesDownOn)
{
    NavGraph map;
    map.Build(TwoFloors());
    Guid paramite;
    World world = WithAPlateAndAParamite(paramite);
    ParamiteAt up;
    up.mId = 8000;
    up.mX = 560;
    up.mY = 200;
    world.mParamites.push_back(up);
    const BotCore::WorldView view(world, AbeAt(300, 260), map);
    ASSERT_EQ(view.Hunters().size(), 1u);
    EXPECT_EQ(view.Hunters()[0].mCell, map.NodeAt(560, 260, false));
}

// Nothing goes on beyond the door of a path and creatures ended his tries there: the world from the door is the one he is put back to, and the first action
// after the door owes each of them (it needs it on another screen than it was, or gone). With nobody to owe a door is no trap, and three debts a path are enough
TEST_F(BotCoreWays, WhatEndsHimBeyondTheDoorIsOwedByTheFirstActionAfterIt)
{
    NavGraph map;
    map.Build(TwoFloors());
    Guid paramite;
    const World world = WithAPlateAndAParamite(paramite);
    const BotCore::WorldView view(world, AbeAt(300, 260), map);
    BotCore::WayBack back;
    std::string what;
    back.Begin(Bot::Checkpoint());
    EXPECT_FALSE(back.Choose(map, {}, what));
    BotCore::Never::Stopper stopper;
    stopper.mTlv = paramite;
    stopper.mHurts = 1;
    stopper.mSaid = 1000; // (later than any world here)
    for (s32 time = 0; time < 3; time++)
    {
        back.Begin(Bot::Checkpoint());
        back.Note(view, map.NodeAt(300, 260, false), map.NodeAt(325, 260, false), "Go to place 2#4000", []() { return Bot::Checkpoint(); });
        back.Note(view, map.NodeAt(325, 260, false), map.NodeAt(350, 260, false), "Pull lever#4000", []() { return Bot::Checkpoint(); });
        ASSERT_TRUE(back.Choose(map, {stopper}, what));
        EXPECT_EQ(what.find("shut"), std::string::npos);
    }
    const std::vector<BotCore::Never> owed = back.Owed(view);
    ASSERT_EQ(owed.size(), 3u);
    EXPECT_EQ(owed[0].mAction, "Go to place 2#4000");
    EXPECT_EQ(owed[0].mStopperId, BotCore::NumberOfGuids({paramite}));
    EXPECT_EQ(owed[0].mStoppers[0].mScreen, view.ScreenOfCreature(paramite));
    EXPECT_GE(owed[0].mStoppers[0].mScreen, 0);
    back.Begin(Bot::Checkpoint());
    ASSERT_TRUE(back.Choose(map, {stopper}, what)); // (put back often enough for who ended him: another action)
    EXPECT_NE(what.find("from there never Go to place 2#4000"), std::string::npos) << what;
    EXPECT_FALSE(back.Choose(map, {stopper}, what));
    back.Clear();
    EXPECT_TRUE(back.Owed(view).empty());
}

// The line that was his end was played on into the next action of the plan and took him through two passages: by the second the action in hand is that next one. The world he is put
// back to is still the one from before the line, and the never is the line's
TEST_F(BotCoreWays, TheLineOfHisEndIsTakenBackAlsoWhenItWasPlayedOnIntoTheNextAction)
{
    NavGraph map;
    map.Build(TwoFloors());
    Guid paramite;
    const World world = WithAPlateAndAParamite(paramite);
    const BotCore::WorldView view(world, AbeAt(300, 160), map);
    const BotCore::Cell up = map.NodeAt(300, 160, false);
    const BotCore::Cell down = map.NodeAt(300, 260, false);
    ASSERT_GE(BotCore::WayBack::PassageOf(view, up, map.NodeAt(425, 260, false)), 0); // (off the end of the upper floor: no way back up)
    Bot::Answer::Stop by;
    by.mBy = ReliveTypes::eParamite;
    by.mById = paramite;
    by.mByTlv = paramite;
    for (const bool older : {false, true})
    {
        BotCore::WayBack back;
        std::string what;
        back.Keep(Bot::Checkpoint(), "Go to place 2#9000", up);
        back.Note(view, up, map.NodeAt(425, 260, false), "Go to place 2#9000", [&back]() { return back.TakeLine(); });
        ASSERT_FALSE(back.KeepsALine()); // (the passage has it)
        back.Note(view, up, map.NodeAt(450, 260, false), "Slap lock#9000", []() { return Bot::Checkpoint(); });
        if (older)
        {
            back.Keep(Bot::Checkpoint(), "Wait", down); // (another line since: that one is taken back)
        }
        ASSERT_TRUE(back.ChooseAfterHisEnd(view, by, what));
        EXPECT_EQ(back.Owed(view)[0].mAction, older ? "Wait" : "Go to place 2#9000");
        EXPECT_EQ(back.Owed(view)[0].mWayFrom, older ? down : up);
        EXPECT_FALSE(back.ChooseAfterHisEnd(view, by, what));
    }
}

// He is dead at the end of a line that was played: that line is a never from where he stood, under who ended him, whether it took him through a passage or not;
// nothing is put back that was not kept, and not for ever
TEST_F(BotCoreWays, TheLineThatWasHisEndIsANeverFromWhereHeStoodUnderWhoEndedHim)
{
    NavGraph map;
    map.Build(TwoFloors());
    Guid paramite;
    const World world = WithAPlateAndAParamite(paramite);
    const BotCore::WorldView view(world, AbeAt(300, 260), map);
    BotCore::WayBack back;
    std::string what;
    Bot::Answer::Stop by;
    by.mBy = ReliveTypes::eParamite;
    by.mById = paramite;
    by.mByTlv = paramite;
    EXPECT_FALSE(back.ChooseAfterHisEnd(view, by, what)); // (nothing was played yet)
    const BotCore::Cell from = map.NodeAt(300, 260, false);
    back.Keep(Bot::Checkpoint(), "Pull lever#4000", from);
    ASSERT_TRUE(back.ChooseAfterHisEnd(view, by, what));
    EXPECT_NE(what.find("eParamite"), std::string::npos);
    EXPECT_NE(what.find("Pull lever#4000"), std::string::npos);
    const std::vector<BotCore::Never> owed = back.Owed(view);
    ASSERT_EQ(owed.size(), 1u);
    EXPECT_EQ(owed[0].mAction, "Pull lever#4000");
    EXPECT_EQ(owed[0].mWayFrom, from);
    EXPECT_EQ(owed[0].mStoppers[0].mScreen, view.ScreenOfCreature(paramite));
    EXPECT_FALSE(back.ChooseAfterHisEnd(view, by, what)); // (the same line is not taken back twice)
    s32 times = 1;
    for (; times < 100; times++)
    {
        back.Keep(Bot::Checkpoint(), "Pull lever#4000", from);
        if (!back.ChooseAfterHisEnd(view, Bot::Answer::Stop(), what))
        {
            break;
        }
    }
    EXPECT_LT(times, 10);
    EXPECT_TRUE(back.Owed(view).back().mStoppers.empty()); // (nobody the game names: the never has nothing that ends it)
}

// He is alive where the last line left him, no passage is the trap, and a mine has stopped his tries since that line began: walled in is as dead. That line is taken back
// (its world, a never from where he stood under the mine, keyed anew there), not what he did after the last passage (the Stockyards' return, path 4: the sack was the never, and
// he had nothing to throw for good). What stopped him before the line began walled him in nowhere; and three times a path are enough
TEST_F(BotCoreWays, WalledInByWhatHurtsTheLastLineIsTakenBack)
{
    NavGraph map;
    map.Build(TwoFloors());
    const BotCore::WorldView view(map);
    const BotCore::Cell from = map.NodeAt(300, 260, false);
    const BotCore::Cell near = map.NodeAt(400, 260, false);
    const auto world = [](u32 frame) {
        Bot::Checkpoint kept;
        kept.mFrame = frame;
        return kept;
    };
    BotCore::Never::Stopper mine;
    mine.mType = ReliveTypes::eTimedMine;
    mine.mGuid = Guid::NewGuid();
    mine.mTlv = Guid::NewGuid();
    mine.mHurts = 2;
    mine.mKey = 77;
    std::string what;
    for (const bool since : {true, false})
    {
        BotCore::WayBack back;
        back.Begin(world(1));
        back.Note(view, from, near, "Take what sack#1 gives", [&world]() { return world(10); });
        back.Keep(world(40), "Go to place 3#0", near);
        mine.mSaid = since ? 50 : 30;
        ASSERT_TRUE(back.Choose(map, {}, what, {mine}));
        if (!since)
        {
            EXPECT_NE(what.find("from there never Take what sack#1 gives"), std::string::npos) << what;
            continue;
        }
        EXPECT_NE(what.find("walled in"), std::string::npos) << what;
        EXPECT_NE(what.find("never Go to place 3#0"), std::string::npos) << what;
        EXPECT_EQ(back.BackTo(), 40u);
        const std::vector<BotCore::Never> owed = back.Owed(view);
        ASSERT_EQ(owed.size(), 1u);
        EXPECT_EQ(owed[0].mAction, "Go to place 3#0");
        EXPECT_EQ(owed[0].mWayFrom, near);
        ASSERT_EQ(owed[0].mStoppers.size(), 1u);
        EXPECT_EQ(owed[0].mStoppers[0].mTlv, mine.mTlv);
        EXPECT_EQ(owed[0].mStoppers[0].mKey, 0u);
        // (no line was played since: the old choice)
        ASSERT_TRUE(back.Choose(map, {}, what, {mine}));
        EXPECT_NE(what.find("from there never Take what sack#1 gives"), std::string::npos) << what;
    }
    BotCore::WayBack back;
    back.Begin(world(1));
    mine.mSaid = 1000;
    s32 walledIn = 0;
    for (s32 time = 0; time < 10; time++)
    {
        back.Keep(world(40), "Go to place 3#0", near);
        walledIn += back.Choose(map, {}, what, {mine}) && what.find("walled in") != std::string::npos ? 1 : 0;
    }
    EXPECT_EQ(walledIn, 3);
}

// A lever whose switch a timer passes on to another one, and a well that hangs on that other: the pull changes the well, so that a way the well stopped
// is planned through the lever
TEST_F(BotCoreWays, WhatHangsOnASwitchATimerTurnsAfterALeversIsChangedByItsPull)
{
    NavInput in = TwoFloors();
    NavFeature well = Feature(FeatureKind::eWellLocal, 500, 236, 524, 260);
    well.mSwitch = 35;
    well.mGuid = Guid::NewGuid();
    in.mFeatures.push_back(well);
    NavGraph map;
    map.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 9, 300, 236, 350, 260);
    lever.mSwitch = 37;
    world.mEntities.push_back(lever);
    Entity timer = MakeEntity(EntityKind::eSwitchLogic, 10, 400, 100, 424, 124);
    timer.mSwitch = 35;
    timer.mHoldOnly = true;
    timer.mInputs[0] = 37;
    world.mEntities.push_back(timer);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 325;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Levers().size(), 1u);
    const BotCore::Facts changes = BotCore::PullLever(BotCore::Who::Abe(), view.Levers()[0]).ExpectedResult();
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::SwitchIs(35, 1)), changes.end());
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Changed(BotCore::NumberOfGuid(well.mGuid))), changes.end());
}

// A lever may set going what ends the Slig that pulled it (a bomb let loose where it stands): its death in that line is no failure. A rope is not so
TEST(BotCorePullLever, APulledLeverMayBeTheEndOfTheSligThatPullsIt)
{
    BotCore::Lever lever;
    EXPECT_TRUE(BotCore::PullLever(BotCore::Who::Slig(7), lever).MayBeItsEnd());
    lever.mKind = BotCore::Lever::Kind::eRope;
    EXPECT_FALSE(BotCore::PullLever(BotCore::Who::Slig(7), lever).MayBeItsEnd());
}

// What tells one way from another for him is the order he is given at the place, not where he begins to run or what floors the jump is between
TEST_F(BotCoreWays, TwoRunUpsToOneTakeOffAreOneWayAndAnotherTakeOffIsAnother)
{
    NavGraph map;
    map.Build(TwoFloors());
    NavEdge jump;
    jump.mKind = EdgeKind::eRunJump;
    jump.mFrom = map.NodeAt(390, 260, false);
    jump.mX = 440;
    jump.mTo = map.NodeAt(540, 260, false);
    NavEdge longer = jump;
    longer.mFrom = map.NodeAt(365, 260, false);
    longer.mTo = map.NodeAt(565, 260, false);
    EXPECT_TRUE(BotCore::WaysAlike::SameOrder(map, jump, longer));
    NavEdge later = jump;
    later.mX = 465;
    EXPECT_FALSE(BotCore::WaysAlike::SameOrder(map, jump, later)); // (over the same gap)
    NavEdge back = longer;
    back.mLeft = true;
    EXPECT_FALSE(BotCore::WaysAlike::SameOrder(map, jump, back));
    NavEdge hop = jump;
    hop.mKind = EdgeKind::eHop;
    EXPECT_FALSE(BotCore::WaysAlike::SameOrder(map, jump, hop));
    NavEdge hopFarther = hop;
    hopFarther.mFrom = longer.mFrom;
    EXPECT_FALSE(BotCore::WaysAlike::SameOrder(map, hop, hopFarther));
}

// He ended at a spot of the floor: whoever comes to it, or runs out over it from where he comes down, goes where he ended, whatever way that is
TEST_F(BotCoreWays, WhoLandsWhereHeDiedIsDearToo)
{
    NavGraph map;
    map.Build(TwoFloors());
    NavEdge jump;
    jump.mKind = EdgeKind::eRunJump;
    jump.mTo = map.NodeAt(540, 260, false);
    const s32 to = X(map, jump.mTo);
    EXPECT_TRUE(BotCore::WaysAlike::Covers(map, jump, to + 5, 258));
    EXPECT_FALSE(BotCore::WaysAlike::Covers(map, jump, to - 50, 258)); // (reckoned: where he comes down is not known)
    jump.mMeasured = true;
    jump.mLandX = to - 75;
    EXPECT_TRUE(BotCore::WaysAlike::Covers(map, jump, to - 50, 258));
    EXPECT_FALSE(BotCore::WaysAlike::Covers(map, jump, to - 100, 258)); // (he was in the air over it)
    EXPECT_FALSE(BotCore::WaysAlike::Covers(map, jump, to, 160)); // (on the floor above)
    NavEdge walk;
    walk.mFrom = map.NodeAt(565, 260, false);
    walk.mTo = jump.mTo;
    EXPECT_TRUE(BotCore::WaysAlike::Covers(map, walk, to, 260));
    std::swap(walk.mFrom, walk.mTo);
    EXPECT_FALSE(BotCore::WaysAlike::Covers(map, walk, to, 260)); // (away from it)
}

// He walked along a floor to where he left it and a hunter had him on that floor: the step on to that cell from the side he came by is dear with the way
// off it; the step on to it from the other side is not
TEST_F(BotCoreWays, TheStepAlongAHuntersFloorToWhereHeLeftItIsDearWithTheWayOffIt)
{
    NavGraph map;
    NavInput floors = TwoFloors();
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    floors.mFeatures.push_back(hoist);
    map.Build(floors);
    const auto edgeOf = [&map](EdgeKind kind, s32 fromX, s32 toX) {
        for (const NavEdge& e : map.Edges())
        {
            if (e.mKind == kind && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mY == 260 && X(map, e.mFrom) == fromX && (toX < 0 || X(map, e.mTo) == toX))
            {
                return e;
            }
        }
        ADD_FAILURE() << "no such edge from " << fromX;
        return NavEdge();
    };
    const NavEdge up = edgeOf(EdgeKind::eHoistUp, 390, -1);
    const NavEdge fromTheRight = edgeOf(EdgeKind::eWalk, 415, 390);
    const NavEdge fromTheLeft = edgeOf(EdgeKind::eWalk, 365, 390);
    const BotCore::Cell stoodRight = map.NodeAt(540, 260, false);
    EXPECT_TRUE(BotCore::ReckonedWays::CameAlong(map, fromTheRight, up, stoodRight));
    EXPECT_FALSE(BotCore::ReckonedWays::CameAlong(map, fromTheLeft, up, stoodRight));
    EXPECT_FALSE(BotCore::ReckonedWays::CameAlong(map, fromTheRight, up, up.mFrom)); // (he stood there already: no step came before)
    EXPECT_FALSE(BotCore::ReckonedWays::CameAlong(map, up, up, stoodRight));
}

// A moving bomb that stands in a gap until a switch sets it going hangs on the lever of that switch: pulled, the bomb that stopped him is another
TEST_F(BotCoreWays, ALeverChangesTheMovingBombItsSwitchSetsGoing)
{
    NavInput in;
    in.mLines.push_back(Line(240, 260, 610, 260, 0));
    NavGraph map;
    map.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 9, 300, 236, 350, 260);
    lever.mSwitch = 34;
    world.mEntities.push_back(lever);
    Entity bomb = MakeEntity(EntityKind::eMovingBomb, 10, 500, 236, 524, 260);
    bomb.mGuid = Guid::NewGuid();
    bomb.mSwitch = World::HazardSwitch(bomb.mId);
    bomb.mInputs[0] = 34;
    world.mEntities.push_back(bomb);
    Entity going = bomb; // (one that goes round from the start waits for no switch)
    going.mId = 11;
    going.mGuid = Guid::NewGuid();
    going.mInputs[0] = 0;
    world.mEntities.push_back(going);
    const BotCore::WorldView view(world, AbeState(), map);
    ASSERT_EQ(view.Levers().size(), 1u);
    EXPECT_EQ(view.Levers()[0].mHangs, std::vector<u32>{BotCore::NumberOfGuid(bomb.mGuid)});
    EXPECT_EQ(view.SwitchOfThing(BotCore::NumberOfGuid(bomb.mGuid)), 34);
}

// A well's throw that comes down through the box of another well, in the air beside or over the floor, is thrown on by that one: the game asks the box on
// every frame of the fall. The way through the first well ends where the second puts him
TEST(BotCoreWay, AThrowThatFallsThroughAnotherWellsBoxIsThrownOn)
{
    NavInput in;
    in.mCamW = in.mGrid.mW;
    in.mCamH = in.mGrid.mH;
    in.mLines.push_back(Line(1100, 700, 1600, 700, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 1500, 676, 1524, 700);
    well.mThrowSpeed = true;
    well.mC = -300;
    well.mD = -1500;
    in.mFeatures.push_back(well);
    NavFeature inTheAir = Feature(FeatureKind::eWellLocal, 1440, 640, 1480, 670);
    inTheAir.mC = 1200;
    inTheAir.mD = 690;
    in.mFeatures.push_back(inTheAir);
    in.mScreens = {1 + 256};
    NavGraph map;
    map.Build(in);
    int out = 0;
    for (const NavEdge& e : map.Edges())
    {
        if (e.mKind == EdgeKind::eWell && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mX > 1490)
        {
            EXPECT_LT(map.Nodes()[static_cast<std::size_t>(e.mTo)].mX, 1300);
            out++;
        }
    }
    EXPECT_GT(out, 0);
}

// A foot switch that lets a ball go that lies beyond it: he does not step on it. One that eats is drawn over it by meat: from a floor of another level (the place he
// sets out from) he runs to a cell on the other side of the switch, on its screen, throws it towards the ball each way the game has him throw and runs back
// to where he was, and the line ends when the game
// says the hunter is dead and then that the ball lies still. It needs meat on him, and it stops up the bee hole the ball's own data has it end in. A ball
// that lies in its hole (the game's state of it), or whose switch is on while there is no object of it, rolls no more
TEST_F(BotCoreWays, WhoEatsIsDrawnOverTheSwitchOfABallByMeat)
{
    NavGraph map;
    NavInput floors = TwoFloors();
    floors.mCamW = 375;
    NavFeature hoist = Feature(FeatureKind::eHoist, 251, 160, 275, 260);
    floors.mFeatures.push_back(hoist);
    map.Build(floors);
    Guid paramite;
    World world = WithAPlateAndAParamite(paramite);
    Entity ball = MakeEntity(EntityKind::eRollingBall, 3001, 340, 230, 360, 260);
    ball.mSwitch = 10;
    ball.mInputs[1] = 9;
    world.mEntities[0] = ball;
    Entity hole = MakeEntity(EntityKind::eBeeHole, 5001, 100, 400, 120, 420);
    hole.mGuid = Guid::NewGuid();
    hole.mSwitch = 10;
    world.mEntities.push_back(hole);
    const BotCore::WorldView below(world, AbeAt(262, 260), map);
    ASSERT_EQ(below.Plates().size(), 1u);
    const BotCore::Plate plate = below.Plates()[0];
    EXPECT_EQ(plate.mBall, 3001u);
    EXPECT_EQ(plate.mPlugs, BotCore::NumberOfGuid(hole.mGuid));
    EXPECT_EQ(plate.mFrom, (std::vector<BotCore::Cell>{plate.mBeyond}));
    EXPECT_FALSE(below.IsTrue(BotCore::Dead(3001)));
    const std::vector<BotCore::Cell> rests = below.CellsOf({BotCore::PlaceKind::eThrowFrom, 3001});
    ASSERT_EQ(rests.size(), 1u);
    const NavNode& rest = map.Nodes()[static_cast<std::size_t>(rests[0])];
    EXPECT_EQ(rest.mY, 160);
    const BotCore::WorldView view(world, AbeAt(rest.mX, rest.mY), map);
    BotCore::PossibleActions offers;
    BotCore::Crush::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& crush = *offers.All()[0];
    EXPECT_EQ(crush.Preconditions(), (BotCore::Facts{BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eThrowFrom, 3001}), BotCore::Thrown(BotCore::Throwing::eCarries)}));
    EXPECT_TRUE(view.IsTrue(BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eThrowFrom, 3001})));
    EXPECT_TRUE(crush.InputToPerform(below).empty()); // (from its own floor there is no line: he goes to the place first)
    const BotCore::Lines lines = crush.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines.size(), 3u); // (down, towards the ball, up, from the one cell beyond the switch)
    for (const BotCore::Line& line : lines)
    {
        EXPECT_EQ(line.back().mFact, BotCore::Dead(3001));
        EXPECT_EQ(line[line.size() - 2].mFact, BotCore::Dead(8000));
        const auto thrown = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil; });
        ASSERT_NE(thrown, line.end());
        EXPECT_FALSE((thrown - 2)->mLeft); // (he faces the ball)
        for (auto step = line.begin(); step != line.end(); ++step)
        {
            if (step->mKind == BotCore::Step::Kind::eMoveTo)
            {
                EXPECT_LT(map.Nodes()[static_cast<std::size_t>(step->mCell)].mX, 300); // (never on to the switch, before the throw or after it)
            }
        }
        // (he is on the switch's screen until the game says it is trodden on: it is gone with its screen. Then back up to the floor he came from)
        const auto trodden = std::find_if(thrown, line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eUntil && step.mFact == BotCore::SwitchIs(9, 1); });
        ASSERT_NE(trodden, line.end());
        EXPECT_NE(std::find_if(thrown, line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eEdge; }), line.end()); // (here the floor is on its screen too)
    }
    world.mEntities[0].mLive = true;
    world.mEntities[0].mState = 1;
    EXPECT_TRUE(BotCore::WorldView(world, AbeAt(262, 260), map).IsTrue(BotCore::Dead(3001)));
    world.mEntities[0].mLive = false;
    EXPECT_FALSE(BotCore::WorldView(world, AbeAt(262, 260), map).IsTrue(BotCore::Dead(3001)));
    world.mSwitches[10] = 1;
    EXPECT_TRUE(BotCore::WorldView(world, AbeAt(262, 260), map).IsTrue(BotCore::Dead(3001)));
}

// The ball's Crush is offered only for who can come over its switch at all: one that eats and whose floor is the switch's by walks alone, however far off
// it is. Not one on a floor that only a climb joins to it, and nobody once the ball has rolled
TEST_F(BotCoreWays, TheBallIsOnlyForWhoCanComeOverItsSwitch)
{
    Guid paramite;
    World world = WithAPlateAndAParamite(paramite);
    Entity ball = MakeEntity(EntityKind::eRollingBall, 3001, 340, 230, 360, 260);
    ball.mSwitch = 10;
    ball.mInputs[1] = 9;
    world.mEntities[0] = ball;
    const auto offered = [&world](s32 camW) {
        NavGraph map;
        NavInput floors = TwoFloors();
        floors.mCamW = camW;
        floors.mFeatures.push_back(Feature(FeatureKind::eHoist, 251, 160, 275, 260));
        map.Build(floors);
        BotCore::PossibleActions offers;
        BotCore::Crush::Find(BotCore::WorldView(world, AbeAt(262, 160), map), offers);
        return offers.All().size();
    };
    EXPECT_EQ(offered(375), 1u); // (the Paramite at 560 is on the screen beside the switch's at 300)
    EXPECT_EQ(offered(100), 1u); // (two screens off, on the same floor: the game has no limit of distance for it)
    world.mSwitches[10] = 1;
    EXPECT_EQ(offered(375), 0u); // (the ball has rolled)
    world.mSwitches[10] = 0;
    world.mEntities[1] = MakeEntity(EntityKind::eParamite, 8000, 348, 140, 372, 160); // (on the upper floor: only the hoist joins it)
    EXPECT_EQ(offered(375), 0u);
}

// A door inside the path is no way while its switch has not opened it, and it is named: what turns the switch ends the never
TEST_F(BotCoreWays, AShutDoorIsNamedAndTheWayIsFreeWhenItsSwitchOpensIt)
{
    NavInput in = TwoFloors();
    NavFeature door = Feature(FeatureKind::eDoor, 300, 140, 324, 164);
    door.mA = 1;
    door.mB = 2;
    door.mSwitch = 30;
    door.mStartClosed = true;
    door.mDestPath = -1;
    door.mCamera = 3;
    door.mDestCamera = 7;
    in.mFeatures.push_back(door);
    NavFeature other = Feature(FeatureKind::eDoor, 500, 240, 524, 264);
    other.mA = 2;
    other.mB = 1;
    other.mDestPath = -1;
    other.mCamera = 7;
    other.mDestCamera = 3;
    in.mFeatures.push_back(other);
    NavGraph map;
    map.Build(in);
    ASSERT_TRUE(std::any_of(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eDoor; }));
    World world;
    const AbeState abe;
    const BotCore::Cell from = map.NodeAt(275, 160, false);
    const BotCore::Cell to = map.NodeAt(550, 260, false);
    const auto door1 = [&map](const std::vector<s32>& way) { return std::any_of(way.begin(), way.end(), [&map](s32 e) { return map.Edges()[static_cast<std::size_t>(e)].mKind == EdgeKind::eDoor; }); };
    const BotCore::WorldView shut(world, abe, map);
    EXPECT_FALSE(door1(shut.WayEdges(from, to)));
    for (const s32 thing : shut.ThingsBefore(from, {to}))
    {
        EXPECT_EQ(map.Input().mFeatures[static_cast<std::size_t>(thing)].mKind, FeatureKind::eDoor);
    }
    world.mSwitches[30] = 1;
    const BotCore::WorldView open(world, abe, map);
    EXPECT_TRUE(open.ThingsBefore(from, {to}).empty());
    EXPECT_FALSE(open.WayEdges(from, to).empty());
}

// A stretch he can only roll that comes to the end of its floor: he does not stop in its last cell but rolls on over the end and comes down on the floor below
TEST(BotCoreLine, ARollGoesOnOverTheEndOfItsFloor)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 260, 450, 260, 0), Line(400, 160, 610, 160, 0), Line(390, 120, 540, 120, 3)};
    NavGraph map;
    map.Build(in);
    std::vector<s32> way;
    ASSERT_TRUE(map.FindPath(map.NodeAt(575, 160, false), map.NodeAt(300, 260, false), nullptr, way));
    const auto fall = std::find_if(way.begin(), way.end(), [&map](s32 e) { return map.Edges()[static_cast<std::size_t>(e)].mKind == EdgeKind::eFall; });
    ASSERT_NE(fall, way.end());
    ASSERT_NE(fall, way.begin());
    ASSERT_EQ(map.Edges()[static_cast<std::size_t>(*(fall - 1))].mKind, EdgeKind::eRoll);
    const BotCore::Line line = BotCore::WayLine(map, way, Gait::eWalk);
    const auto over = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil; });
    ASSERT_NE(over, line.end());
    EXPECT_EQ(over->mBits, static_cast<u32>(Btn::eLeft));
    EXPECT_EQ(over->mFact, BotCore::OnFloorOf(map.Edges()[static_cast<std::size_t>(*fall)].mTo));
    EXPECT_EQ((over - 1)->mGait, Gait::eRoll);
    EXPECT_TRUE((over - 1)->mEndsLow);
    ASSERT_NE(over + 1, line.end());
    EXPECT_EQ((over + 1)->mCell, map.NodeAt(300, 260, false)); // (on from where he comes down, with no walk to the map's cell)
    EXPECT_TRUE(std::none_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eEdge; })); // (the drop is in it)
    // (by a run with a run-up to it as well: down into the roll, over the end, and on from where he comes down with no walk to the map's cell between)
    in.mLines[2] = Line(390, 120, 480, 120, 3);
    NavGraph open;
    open.Build(in);
    ASSERT_TRUE(open.FindPath(open.NodeAt(590, 160, false), open.NodeAt(300, 260, false), nullptr, way));
    const BotCore::Line run = BotCore::WayLine(open, way, Gait::eRun);
    ASSERT_EQ(run.size(), 3u);
    EXPECT_EQ(run[0].mGait, Gait::eRoll);
    EXPECT_GE(run[0].mRunUp, 0);
    EXPECT_EQ(run[1].mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(run[2].mGait, Gait::eRun);
    EXPECT_EQ(run[2].mCell, open.NodeAt(300, 260, false));
    // (a stretch of one cell to roll as well: he is down in it by its run-up)
    in.mLines[2] = Line(390, 120, 430, 120, 3);
    NavGraph narrow;
    narrow.Build(in);
    ASSERT_TRUE(narrow.FindPath(narrow.NodeAt(590, 160, false), narrow.NodeAt(300, 260, false), nullptr, way));
    const auto rolls = std::count_if(way.begin(), way.end(), [&narrow](s32 e) { return narrow.Edges()[static_cast<std::size_t>(e)].mKind == EdgeKind::eRoll; });
    ASSERT_EQ(rolls, 1);
    const BotCore::Line once = BotCore::WayLine(narrow, way, Gait::eRun);
    ASSERT_EQ(once.size(), 3u);
    EXPECT_EQ(once[0].mCell, once[0].mRunUp);
    EXPECT_EQ(once[1].mKind, BotCore::Step::Kind::eHoldUntil);
}

// Where the roll begins down is also the way to climb down a hoist (the trial of Mudomo, 1237,320): he walks in under the ceiling, which ducks him
TEST(BotCoreLine, ARollOffAFloorThatBeginsOverAHoistIsWalkedInto)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 260, 610, 260, 0), Line(400, 160, 610, 160, 0), Line(390, 120, 540, 120, 3)};
    for (const bool hoist : {false, true})
    {
        NavGraph map;
        map.Build(in);
        std::vector<s32> way;
        ASSERT_TRUE(map.FindPath(map.NodeAt(575, 160, false), map.NodeAt(300, 260, false), nullptr, way));
        const auto roll = std::find_if(way.begin(), way.end(), [&map](s32 e) { return map.Edges()[static_cast<std::size_t>(e)].mKind == EdgeKind::eRoll; });
        ASSERT_NE(roll, way.end());
        const BotCore::Line line = BotCore::WayLine(map, {roll, way.end()}, Gait::eRun);
        ASSERT_FALSE(line.empty());
        EXPECT_EQ(line[0].mGait, Gait::eRoll);
        EXPECT_EQ(line[0].mWalksIn, hoist);
        const s32 x = map.Nodes()[static_cast<std::size_t>(map.Edges()[static_cast<std::size_t>(*roll)].mFrom)].mX;
        in.mFeatures = {Feature(FeatureKind::eHoist, x - 12, 160, x + 12, 260)};
    }
}

// A Scrab on a floor above sees him at the foot of the way to a rest: he stands there until it is after him and goes on. And each way of a lure is asked again
// without the wait for it to lose him: one that stands below him has come away from its floor all the same
TEST_F(BotCoreWays, AHunterAboveIsAwaitedAtTheFootOfTheWayToTheRest)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 160, 330, 160, 0), Line(250, 360, 610, 360, 0), Line(420, 260, 610, 260, 0)};
    for (const s32 x : {306, 420})
    {
        NavFeature hoist = Feature(FeatureKind::eHoist, x, x == 306 ? 160 : 260, x + 24, 360);
        hoist.mDir = 2;
        in.mFeatures.push_back(hoist);
    }
    NavGraph map;
    map.Build(in);
    World world;
    Entity scrab = MakeEntity(EntityKind::eScrab, 8000, 560, 240, 584, 260);
    scrab.mGuid = Guid::NewGuid();
    world.mEntities.push_back(scrab);
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 525;
    abe.mY = 360;
    BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Hunters().size(), 1u);
    const BotCore::Cell rest = map.NodeAt(300, 160, false);
    ASSERT_GE(rest, 0);
    ASSERT_FALSE(view.WayEdges(view.CellOf(BotCore::Who::Abe()), rest).empty());
    const BotCore::Lines lines = BotCore::Lure(view.Hunters()[0], rest, 0).InputToPerform(view);
    const auto awaits = [](const BotCore::Line& line) { return std::count_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eUntil && step.mFact == BotCore::Hunts(8000); }); };
    const auto loses = [](const BotCore::Line& line) { return !line.empty() && line.back().mFact == BotCore::Hunts(8000, false); };
    EXPECT_GT(std::count_if(lines.begin(), lines.end(), [&](const BotCore::Line& line) { return awaits(line) == 1; }), 0);
    EXPECT_EQ(std::count_if(lines.begin(), lines.end(), loses) * 2, static_cast<std::ptrdiff_t>(lines.size()));
    // (after him already it needs no showing himself: one way more, straight to the rest)
    view.SetTrue(BotCore::Hunts(8000));
    const BotCore::Lines hunted = BotCore::Lure(view.Hunters()[0], rest, 0).InputToPerform(view);
    EXPECT_EQ(std::count_if(hunted.begin(), hunted.end(), loses), std::count_if(lines.begin(), lines.end(), loses) + 1);
    // (and on a ledge over it, it is drawn to the end he does not stand at)
    view.PretendAt(BotCore::Who::Abe(), rest);
    BotCore::PossibleActions offers;
    BotCore::Lure::Find(view, offers);
    std::set<s32> ends;
    for (const auto& offer : offers.All())
    {
        const BotCore::Cell end = offer->EndCell(view, 0);
        if (view.StretchOf(end) == view.StretchOf(rest))
        {
            ends.insert(X(map, end));
        }
    }
    EXPECT_FALSE(ends.empty());
    EXPECT_EQ(ends.count(X(map, rest)), 0u);
}

// A Slig whose beat leads over a UXB, and no ledge on its screen: he goes up from the floor below, turns it on, is off the end of that floor by a roll from his
// crouch, and runs on
TEST_F(BotCoreWays, ASligIsLeftToTheBombOfItsFloorFromTheFloorBelow)
{
    NavInput in = TwoFloors();
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Sligger slig;
    slig.mId = 8006;
    slig.mFloorCell = map.NodeAt(275, 160, false);
    BotCore::Bomb bomb;
    bomb.mId = 6001;
    bomb.mX = 325;
    bomb.mOn = false;
    bomb.mStands = {map.NodeAt(350, 160, false)};
    view.Add(slig);
    view.Add(bomb);
    const BotCore::Cell below = map.NodeAt(375, 260, false);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), below));
    view.NoteDrops();
    view.Refresh();
    const BotCore::Place hide{BotCore::PlaceKind::eHide, 6001};
    for (const BotCore::Cell cell : view.CellsOf(hide))
    {
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(cell)].mY, 260);
    }
    EXPECT_TRUE(view.IsTrue(BotCore::In(BotCore::Who::Abe(), hide))); // (no ledge: he need not hang)
    BotCore::PossibleActions offers;
    BotCore::Ambush::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    const BotCore::Line& line = lines[0];
    ASSERT_GE(line.size(), 5u);
    EXPECT_EQ(line.back().mFact, BotCore::Dead(8006));
    EXPECT_EQ(line[line.size() - 2].mKind, BotCore::Step::Kind::eMoveTo);
    EXPECT_EQ(line[line.size() - 3].mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(line[line.size() - 3].mBits, static_cast<u32>(Btn::eRight));
    EXPECT_EQ(line[line.size() - 4].mFact, BotCore::Armed(6001)); // (he does not get up between)
}

// A trap door is opened under a hunter that comes after him, wherever it is when the plan is made
TEST_F(BotCoreWays, AHunterIsDroppedThroughTheTrapDoorItRunsOnTo)
{
    NavInput in = TwoFloors();
    NavFeature door = Feature(FeatureKind::eTrapDoor, 300, 160, 350, 180);
    door.mSwitch = 15;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    view.NoteDrops();
    BotCore::Lever lever;
    lever.mId = 1;
    lever.mSwitch = 15;
    lever.mStands.push_back({map.NodeAt(275, 160, false), true});
    view.Add(lever);
    lever.mId = 2;
    lever.mSwitch = 16;
    view.Add(lever);
    view.Add(BotCore::Hunter{9, Guid::NewGuid(), map.NodeAt(500, 260, false), false});
    BotCore::PossibleActions offers;
    BotCore::DropOn::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Text(), "Drop hunter#9 by lever#1");
    EXPECT_EQ(offers.All()[0]->InputToPerform(view)[0].back().mFact, BotCore::Dead(9));
}

// The rock a lever lets fall counts for the floor it comes down on, as its saws do
TEST_F(BotCoreWays, ALeversRockFallsOnTheFirstFloorUnderIt)
{
    NavGraph map;
    map.Build(TwoFloors());
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 260, 140, 290, 160);
    lever.mSwitch = 12;
    Entity rock = MakeEntity(EntityKind::eDropper, 2, 338, 60, 362, 84);
    rock.mSwitch = 12;
    Entity low = MakeEntity(EntityKind::eDropper, 3, 488, 60, 512, 84);
    low.mSwitch = 13;
    world.mEntities = {lever, rock, low};
    const AbeState abe;
    const BotCore::WorldView view(world, abe, map);
    ASSERT_EQ(view.Levers().size(), 1u);
    ASSERT_EQ(view.Levers()[0].mSaws.size(), 1u);
    EXPECT_EQ(view.Levers()[0].mSaws[0], map.NodeAt(350, 160, false));
}

// A trap door that its switch keeps shut is in the way of the fall through it, and is not once the switch has opened it
TEST_F(BotCoreWays, AShutTrapDoorIsInTheWayOfTheFallThroughIt)
{
    NavInput in = TwoFloors();
    in.mLines[0] = Line(250, 160, 350, 160, 0);
    NavFeature door = Feature(FeatureKind::eTrapDoor, 350, 160, 400, 180);
    door.mSwitch = 64;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph map;
    map.Build(in);
    const auto through = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& edge) { return edge.mKind == EdgeKind::eFall && edge.mFeature == 0; });
    ASSERT_NE(through, map.Edges().end());
    BotCore::WorldView view(map);
    EXPECT_EQ(view.WallThatIsOn(*through), 0);
    view.SetTrue(BotCore::SwitchIs(64, 1));
    EXPECT_EQ(view.WallThatIsOn(*through), -1);
}

// The Slig he holds rides a lift as he does: the rope of the stop it stands at is for it too, and is no way to call the lift for who is let go
TEST_F(BotCoreWays, TheHeldSligRidesALiftByItsRope)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 450, 260, 0));
    in.mLines.push_back(Line(524, 440, 640, 440, 0));
    NavFeature here = Feature(FeatureKind::eLiftStop, 450, 260, 524, 280);
    here.mA = 1;
    NavFeature below = Feature(FeatureKind::eLiftStop, 450, 440, 524, 460);
    below.mGuid = Guid::NewGuid();
    in.mFeatures = {here, below};
    NavGraph map;
    map.Build(in);
    World world;
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 600;
    abe.mY = 440;
    BotCore::WorldView view(world, abe, map);
    BotCore::Sligger held;
    held.mId = 8002;
    held.mHeld = true;
    held.mDrivable = true;
    held.mAlive = true;
    held.mFloorCell = map.NodeAt(350, 260, false);
    view.Add(held);
    view.Refresh();
    BotCore::PossibleActions offers;
    BotCore::PullLever::Find(view, offers);
    const auto rides = std::find_if(offers.All().begin(), offers.All().end(), [](const auto& offer) { return offer->WhoDoes() == BotCore::Who::Slig(8002); });
    ASSERT_NE(rides, offers.All().end());
    const BotCore::Facts changes = (*rides)->ExpectedResult();
    EXPECT_NE(std::find(changes.begin(), changes.end(), BotCore::Changed(BotCore::NumberOfGuid(below.mGuid))), changes.end());
}

// The film is the game that was kept: a way back cuts it at the frame of the world he is put back to, the turns of a frame that stands (a camera changes) all go with
// it, and a movie's turns before that world stay
// One who jumps or falls stands on no cell: that is no screen, and not whatever lies before the map's cells in memory
TEST(BotCoreScreens, WhoStandsOnNoCellIsOnNoScreen)
{
    Bot::NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    Bot::NavGraph map;
    map.Build(in);
    const BotCore::WorldView view(map);
    EXPECT_EQ(view.ScreenOfCell(-1), -1);
    EXPECT_NE(view.ScreenOfCell(0), -1);
}

TEST(BotCoreFilm, AWayBackCutsTheFilmAtTheFrameOfItsWorld)
{
    BotCore::Film film;
    film.Note(9, 5, true); // (a movie before the first frame is not the film's)
    film.Note(10, 1, false);
    film.Note(11, 2, false);
    film.Note(12, 0x40, true);
    film.Note(12, 0, true);
    film.Note(12, 4, false);
    film.Note(12, 4, false); // (the frame stands)
    film.Note(13, 8, false);
    EXPECT_EQ(film.Text(), "start 10\n1\n2\n80000040\n80000000\n4\n4\n8\n");
    film.CutTo(12);
    EXPECT_EQ(film.Text(), "start 10\n1\n2\n80000040\n80000000\n");
    film.Note(12, 16, false);
    EXPECT_EQ(film.Text(), "start 10\n1\n2\n80000040\n80000000\n10\n");
    film.CutTo(20); // (nothing was played from there on)
    EXPECT_EQ(film.Turns(), 5u);
    film.CutTo(10); // (back to the first world)
    EXPECT_EQ(film.Text(), "start 0\n");
}
