#include "BotTestsShared.hpp"
#include "Bot/Actions/Use/Go.hpp"
#include "Bot/Actions/Elum/Sting.hpp"
#include "Bot/Moves/Line.hpp"
#include "Bot/Run/Owner.hpp"
#include "Bot/Moves/Ride.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"
#include "../AliveLibAO/Elum.hpp"

// The beast he rides: where he is when he is on it, where he can get on, and the keys of getting on and off.

// A floor of 250..610 at 260 and another over it, in a path that has a beast (the map makes the riding twins of its cells)
static NavInput FloorsWithABeast()
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mPath = 3;
    in.mRide = true;
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    return in;
}

static World::MountAt BeastAt(s32 x, s32 y)
{
    World::MountAt beast;
    beast.mLive = true;
    beast.mPath = 3;
    beast.mX = x;
    beast.mY = y;
    beast.mMotion = static_cast<s32>(AO::eElumMotions::Motion_1_Idle);
    beast.mIdle = true;
    return beast;
}

static AbeState AbeAt(s32 x, s32 y)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mX = x;
    abe.mY = y;
    return abe;
}

static const NavEdge* EdgeOf(const NavGraph& map, EdgeKind kind, s32 from)
{
    for (const NavEdge& edge : map.Edges())
    {
        if (edge.mKind == kind && edge.mFrom == from)
        {
            return &edge;
        }
    }
    return nullptr;
}

TEST(BotCoreRide, OnTheBeastHeIsInTheRidingTwinOfItsCell)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    AbeState abe = AbeAt(300, 260);
    const BotCore::Cell foot = map.NodeAt(300, 260, false);
    ASSERT_GE(foot, 0);
    EXPECT_EQ(BotCore::Ride::CellOf(map, abe), foot);
    abe.mRiding = true;
    const BotCore::Cell riding = BotCore::Ride::CellOf(map, abe);
    ASSERT_GE(riding, 0);
    EXPECT_TRUE(map.Nodes()[static_cast<std::size_t>(riding)].mRide);
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(riding)].mTwin, foot);
    // (getting on or off he is in no cell)
    AbeState between = abe;
    between.mThrough = Through::eMount;
    EXPECT_LT(BotCore::Ride::CellOf(map, between), 0);
    World world;
    world.mMount = BeastAt(300, 260);
    EXPECT_EQ(BotCore::WorldView(world, abe, map).CellOf(BotCore::Who::Abe()), riding);
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::At(BotCore::Who::Abe(), riding)));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::At(BotCore::Who::Abe(), foot)));
}

// He gets on it where it can come to him: on the floor it stands on, the nearer the cheaper; with no beast in the path, nowhere
TEST(BotCoreRide, HeGetsOnWhereTheBeastComesByItself)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    const BotCore::Cell foot = map.NodeAt(300, 260, false);
    const BotCore::Cell far = map.NodeAt(500, 260, false);
    const BotCore::Cell above = map.NodeAt(300, 160, false);
    const auto twin = [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mTwin; };
    World world;
    const AbeState abe = AbeAt(300, 260);
    EXPECT_LT(BotCore::WorldView(world, abe, map).WalkFrames(foot, twin(foot)), 0);
    world.mMount = BeastAt(300, 260);
    const BotCore::WorldView view(world, abe, map);
    EXPECT_EQ(view.TheBeast().mCell, foot);
    const s32 here = view.WalkFrames(foot, twin(foot));
    EXPECT_GE(here, 0);
    ASSERT_NE(EdgeOf(map, EdgeKind::eMount, far), nullptr);
    BotCore::WorldView only(map);
    only.TheBeast().mCell = foot;
    // (called from a cell farther off it is longer in coming)
    EXPECT_GT(only.WalkFrames(far, twin(far)), only.WalkFrames(foot, twin(foot)));
    // (from the floor above it comes down off the floor's end when called, the game showed in Paramonia's path 5; up to him it does not come)
    only.TheBeast().mCell = above;
    EXPECT_FALSE(only.WayEdges(foot, twin(foot)).empty());
    only.TheBeast().mCell = foot;
    EXPECT_TRUE(only.WayEdges(above, twin(above)).empty());
    // (on it there is no getting on)
    AbeState riding = abe;
    riding.mRiding = true;
    EXPECT_LT(BotCore::WorldView(world, riding, map).TheBeast().mCell, 0);
}

// (it stands at the very edge of a screen, and a run to it takes him over the edge: no start got on there, and he calls it to the cell beside)
TEST(BotCoreRide, WhereNoStartGetsHimOnHeGetsOnInTheCellBeside)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    const BotCore::Cell its = map.NodeAt(300, 260, false);
    const BotCore::Cell from = map.NodeAt(400, 260, false);
    BotCore::WorldView view(map);
    view.TheBeast().mCell = its;
    const auto mount = [&]() {
        const std::vector<s32> way = view.WayEdges(from, map.Nodes()[static_cast<std::size_t>(its)].mTwin);
        const auto on = std::find_if(way.begin(), way.end(), [&map](s32 edge) { return map.Edges()[static_cast<std::size_t>(edge)].mKind == EdgeKind::eMount; });
        return on == way.end() ? -1 : *on;
    };
    const s32 first = mount();
    ASSERT_GE(first, 0);
    view.SetDearEdges({first});
    const s32 other = mount();
    ASSERT_GE(other, 0);
    EXPECT_NE(other, first);
}

TEST(BotCoreRide, TheBeastHearsHimStandingOnHisScreenAndLetsHimOnOnTheSpot)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    World world;
    world.mMount = BeastAt(400, 260);
    const AbeState abe = AbeAt(300, 260);
    const BotCore::Cell foot = map.NodeAt(300, 260, false);
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastBy()));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastIn(foot)));
    world.mMount = BeastAt(301, 260);
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastIn(foot)));
    // (the keys are taken when they stand: his in his idle, down in the beast's)
    AbeState turning = abe;
    turning.mMove = Move::eTurn;
    EXPECT_FALSE(BotCore::WorldView::Live(world, turning, map, BotCore::BeastIn(foot)));
    AbeState on = abe;
    on.mRiding = true;
    EXPECT_TRUE(BotCore::WorldView::Live(world, on, map, BotCore::RidesStill()));
    on.mMove = Move::eRun;
    EXPECT_FALSE(BotCore::WorldView::Live(world, on, map, BotCore::RidesStill()));
    world.mMount.mMotion = static_cast<s32>(AO::eElumMotions::Motion_3_WalkLoop);
    world.mMount.mIdle = false;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastBy()));
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastIn(foot)));
    world.mMount = BeastAt(301, 260);
    world.mMount.mEating = true;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastIn(foot)));
    world.mMount = BeastAt(1500, 260); // (on the next screen)
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastBy()));
    world.mMount = BeastAt(301, 260);
    world.mMount.mPath = 4;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastBy()));
}

// It lives wherever it is in the path, in the air too, where no cell has it; dead, or left behind in another path, it does not
TEST(BotCoreRide, TheBeastLivesInTheAirToo)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    World world;
    world.mMount = BeastAt(1500, 420);
    world.mMount.mIdle = false;
    const AbeState abe = AbeAt(300, 260);
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastCame()));
    EXPECT_TRUE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastLives()));
    world.mMount.mLive = false;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastLives()));
    world.mMount = BeastAt(400, 260);
    world.mMount.mPath = 4;
    EXPECT_FALSE(BotCore::WorldView::Live(world, abe, map, BotCore::BeastLives()));
}

// On: it is waited for, called while it is not where he stands, and the action key. Off: down, once it stands.
TEST(BotCoreRide, OnIsACallAndTheActionKeyAndOffIsDown)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    const BotCore::Cell foot = map.NodeAt(300, 260, false);
    const NavEdge* on = EdgeOf(map, EdgeKind::eMount, foot);
    ASSERT_NE(on, nullptr);
    const NavEdge* off = EdgeOf(map, EdgeKind::eDismount, on->mTo);
    ASSERT_NE(off, nullptr);
    EXPECT_TRUE(BotCore::EdgeKindInLines(EdgeKind::eMount));
    EXPECT_TRUE(BotCore::EdgeKindInLines(EdgeKind::eDismount));
    EXPECT_TRUE(BotCore::Ride::Takes(map, *on));
    std::vector<BotCore::Fact> asked;
    const auto live = [&asked](const BotCore::Fact& fact) {
        asked.push_back(fact);
        return std::function<bool()>([]() { return true; });
    };
    const std::vector<Bot::LineStep> up = BotCore::ToAskLine(BotCore::Who::Abe(), {BotCore::Step::Edge(static_cast<s32>(on - map.Edges().data()))}, map, live);
    ASSERT_EQ(up.size(), 4u);
    EXPECT_TRUE(up[0].mUntil && up[0].mUntilBits == 0);
    EXPECT_EQ(up[1].mUntilBits, static_cast<u32>(Btn::eSpeak2));
    EXPECT_EQ(up[2].mPrim.mBits, static_cast<u32>(Btn::eAction));
    EXPECT_EQ(asked, (std::vector<BotCore::Fact>{BotCore::BeastBy(), BotCore::BeastIn(foot), BotCore::At(BotCore::Who::Abe(), on->mTo)}));
    asked.clear();
    const std::vector<Bot::LineStep> down = BotCore::ToAskLine(BotCore::Who::Abe(), {BotCore::Step::Edge(static_cast<s32>(off - map.Edges().data()))}, map, live);
    ASSERT_EQ(down.size(), 5u);
    EXPECT_EQ(down[4].mUntilBits, static_cast<u32>(Btn::eSpeak3)); // (it stays there: by itself it comes after him)
    EXPECT_EQ(down[2].mPrim.mBits, static_cast<u32>(Btn::eDown));
    EXPECT_EQ(asked, (std::vector<BotCore::Fact>{BotCore::RidesStill(), BotCore::At(BotCore::Who::Abe(), foot), BotCore::BeastStays()}));
}

// Stood beside the beast, up gets him on it again: under a ledge he is to climb he does not get off, but beside that place he does
TEST(BotCoreRide, HeDoesNotGetOffWhereUpIsForALedge)
{
    NavInput in = FloorsWithABeast();
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavGraph map;
    map.Build(in);
    const auto climb = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& edge) { return edge.mKind == EdgeKind::eHoistUp; });
    ASSERT_NE(climb, map.Edges().end());
    const NavNode& under = map.Nodes()[static_cast<std::size_t>(climb->mFrom)];
    ASSERT_GE(under.mTwin, 0);
    EXPECT_EQ(EdgeOf(map, EdgeKind::eDismount, under.mTwin), nullptr);
    const BotCore::Cell beside = map.NodeAt(under.mX + 25, under.mY, false);
    ASSERT_GE(beside, 0);
    ASSERT_NE(beside, climb->mFrom);
    EXPECT_NE(EdgeOf(map, EdgeKind::eDismount, map.Nodes()[static_cast<std::size_t>(beside)].mTwin), nullptr);
}

// Down from a jump the beast stands with its feet over the floor's end: he is on that floor, on the beast; on foot there is nothing there
TEST(BotCoreRide, OverTheEndOfAFloorTheBeastStandsOnIt)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    s32 last = 0;
    for (const NavNode& node : map.Nodes())
    {
        last = node.mY == 260 ? std::max(last, node.mX) : last;
    }
    AbeState abe = AbeAt(last + 20, 260);
    EXPECT_LT(BotCore::Ride::CellOf(map, abe), 0);
    abe.mRiding = true;
    const BotCore::Cell cell = BotCore::Ride::CellOf(map, abe);
    ASSERT_GE(cell, 0);
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(cell)].mX, last);
    EXPECT_TRUE(map.Nodes()[static_cast<std::size_t>(cell)].mRide);
}

// It hears him on the screen it stands on and on no other, however far its floor goes on
TEST(BotCoreRide, ItComesToHimOnItsOwnScreenOnly)
{
    NavInput in = FloorsWithABeast();
    in.mLines.push_back(Line(610, 260, 1600, 260, 0));
    NavGraph map;
    map.Build(in);
    BotCore::Beast beast;
    beast.mCell = map.NodeAt(300, 260, false);
    ASSERT_GE(beast.mCell, 0);
    EXPECT_TRUE(beast.ComesTo(map, map.NodeAt(500, 260, false)));
    ASSERT_GE(map.NodeAt(1500, 260, false), 0);
    EXPECT_FALSE(beast.ComesTo(map, map.NodeAt(1500, 260, false)));
}

// On a background floor he only gets off, and not past the screen's edge (x 256), where he can not stand: a cell on from there
TEST(BotCoreRide, OnABackgroundFloorHeGetsOffOnTheScreen)
{
    NavInput in = FloorsWithABeast();
    in.mLines.clear();
    in.mLines.push_back(Line(240, 260, 330, 260, 4));
    NavGraph map;
    map.Build(in);
    AbeState abe = AbeAt(246, 260);
    abe.mHalfScale = true;
    abe.mRiding = true;
    const BotCore::Cell riding = BotCore::Ride::CellOf(map, abe);
    ASSERT_GE(riding, 0);
    const NavEdge* off = EdgeOf(map, EdgeKind::eDismount, riding);
    ASSERT_NE(off, nullptr);
    EXPECT_GE(map.Nodes()[static_cast<std::size_t>(off->mTo)].mX, 256);
}

// By a sneak the way is his own: off the beast where he is, and on on foot
TEST(BotCoreRide, ASneakIsOnFoot)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    const BotCore::Cell foot = map.NodeAt(300, 260, false);
    const BotCore::Cell to = map.NodeAt(500, 260, false);
    const BotCore::Cell riding = map.Nodes()[static_cast<std::size_t>(foot)].mTwin;
    const BotCore::WorldView view(map);
    const std::vector<s32> own = view.WayEdges(riding, to, false, true);
    ASSERT_GT(own.size(), 1u);
    EXPECT_EQ(map.Edges()[static_cast<std::size_t>(own.front())].mKind, EdgeKind::eDismount);
    EXPECT_FALSE(map.Nodes()[static_cast<std::size_t>(map.Edges()[static_cast<std::size_t>(own[1])].mFrom)].mRide);
    // (and no way at all to where only the beast goes)
    EXPECT_TRUE(view.WayEdges(riding, map.Nodes()[static_cast<std::size_t>(to)].mTwin, false, true).empty());
}

// Riding, he can also get off and sneak to the place. Where the way out beyond it is a jump only the beast makes, the cells come once more behind all
// the others: ridden to first, and on foot after those, not left out (Paramonia, path 8: it came first, and the beast stayed behind); where he can walk out from there it is asked in its turn
TEST(BotCoreRide, OnFootComesLastWhereTheWayOutWantsTheBeast)
{
    for (const bool wants : {false, true})
    {
        NavInput in = FloorsWithABeast();
        in.mLines.clear();
        in.mLines.push_back(Line(250, 260, 1400, 260, 0));
        in.mLines.push_back(Line(wants ? 1510 : 1400, 260, 1690, 260, 0)); // (a gap that only the beast's run jump gets him over)
        NavFeature out = Feature(FeatureKind::ePathExit, 1630, 196, 1662, 260);
        out.mDestLevel = 1;
        out.mDestPath = 4;
        in.mFeatures.push_back(out);
        NavGraph map;
        map.Build(in);
        AbeState abe = AbeAt(290, 260);
        abe.mRiding = true;
        World world;
        world.mMount = BeastAt(290, 260);
        BotCore::WorldView view(world, abe, map);
        const BotCore::Cell there = map.NodeAt(590, 260, false);
        ASSERT_GE(there, 0);
        std::vector<BotCore::Cell> outs; // (the way out of who walks and that of who rides)
        for (u32 i = 0; i < map.Exits().size(); i++)
        {
            const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eExit, i});
            outs.insert(outs.end(), cells.begin(), cells.end());
        }
        EXPECT_EQ(map.Exits().size(), 2u);
        EXPECT_EQ(view.WayWantsTheBeast(there, outs), wants);
        BotCore::Lever lever;
        lever.mId = 3;
        lever.mStands.push_back({there, true});
        view.Add(lever);
        const BotCore::Go go(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 3});
        const BotCore::Lines lines = go.InputToPerform(view);
        ASSERT_EQ(lines.size(), wants ? 8u : 4u);
        for (std::size_t i = 0; i < lines.size(); i++)
        {
            EXPECT_EQ(go.EndCell(view, i), there); // (what a line has to do is told by its number: the second four are of the same cell)
        }
        const BotCore::Line& sneak = lines[lines.size() - 2];
        EXPECT_TRUE(std::any_of(sneak.begin(), sneak.end(), [&map](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(step.mEdge)].mKind == EdgeKind::eDismount; }));
    }
}

// Out of a path he takes the beast along when it can come, though on foot it is shorter; with no beast here he walks out
TEST(BotCoreRide, HeLeavesAPathOnTheBeast)
{
    NavInput in = FloorsWithABeast();
    in.mLines.erase(in.mLines.begin()); // (the lower floor alone)
    NavFeature out = Feature(FeatureKind::ePathExit, 230, 196, 262, 260);
    out.mDestLevel = 1;
    out.mDestPath = 4;
    in.mFeatures.push_back(out);
    NavGraph map;
    map.Build(in);
    ASSERT_FALSE(map.Exits().empty());
    // (it is two ways out: the one of who rides is asked first while the beast lives here, and the other when that one fails)
    std::vector<s32> exits;
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        exits.push_back(static_cast<s32>(i));
    }
    ASSERT_EQ(exits.size(), 2u);
    World world;
    world.mMount = BeastAt(500, 260);
    const BotCore::WorldView with(world, AbeAt(300, 260), map);
    const std::size_t first = BotCore::Owner::FirstOf(with, exits);
    const BotCore::Go go(BotCore::Who::Abe(), {BotCore::PlaceKind::eExit, static_cast<u32>(first)});
    const BotCore::Cell ridden = go.EndCell(with, 0);
    ASSERT_GE(ridden, 0);
    EXPECT_TRUE(map.Nodes()[static_cast<std::size_t>(ridden)].mRide);
    const World nobody;
    const BotCore::WorldView without(nobody, AbeAt(300, 260), map);
    EXPECT_EQ(BotCore::Owner::FirstOf(without, exits), 0u);
    const BotCore::Go onFoot(BotCore::Who::Abe(), {BotCore::PlaceKind::eExit, static_cast<u32>(1 - first)});
    for (const BotCore::WorldView* view : {&without, &with})
    {
        const BotCore::Cell walked = onFoot.EndCell(*view, 0);
        ASSERT_GE(walked, 0);
        EXPECT_FALSE(map.Nodes()[static_cast<std::size_t>(walked)].mRide);
    }
}

// He set out on foot, and on the way the bell brings the beast: from then on the way out is the one he takes on it. Not the other way round, and not when that one has
// been tried (it is no more in the list)
TEST(BotCoreRide, TheBeastThatHasComeSinceIsTakenAlong)
{
    NavInput in = FloorsWithABeast();
    in.mLines.erase(in.mLines.begin());
    NavFeature out = Feature(FeatureKind::ePathExit, 230, 196, 262, 260);
    out.mDestLevel = 1;
    out.mDestPath = 4;
    in.mFeatures.push_back(out);
    NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    World world;
    const BotCore::WorldView before(world, AbeAt(300, 260), map);
    world.mMount = BeastAt(500, 260);
    const BotCore::WorldView now(world, AbeAt(300, 260), map);
    const s32 ridden = static_cast<s32>(BotCore::Owner::FirstOf(now, {0, 1}));
    EXPECT_FALSE(BotCore::Owner::RidesInstead(before, 1 - ridden, {ridden}));
    EXPECT_TRUE(BotCore::Owner::RidesInstead(now, 1 - ridden, {ridden}));
    EXPECT_FALSE(BotCore::Owner::RidesInstead(now, ridden, {1 - ridden}));
    EXPECT_FALSE(BotCore::Owner::RidesInstead(now, 1 - ridden, {}));
}

// Two ways out lead to the wanted path: a walked-through one on the screen he came in on, and one on another screen. The other is asked first; with nothing said of
// how he came the map's order stands
TEST(BotCoreRide, TheWayOutHeWalkedInByIsAskedLast)
{
    NavInput in = FloorsWithABeast();
    in.mRide = false;
    in.mLines.erase(in.mLines.begin());
    in.mLines.push_back(Line(610, 260, 1600, 260, 0));
    NavFeature back = Feature(FeatureKind::ePathExit, 230, 196, 262, 260);
    NavFeature other = Feature(FeatureKind::ePathExit, 1500, 196, 1532, 260);
    back.mDestLevel = other.mDestLevel = 1;
    back.mDestPath = other.mDestPath = 4;
    in.mFeatures.push_back(back);
    in.mFeatures.push_back(other);
    NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    const World nobody;
    const BotCore::WorldView cameIn(nobody, AbeAt(300, 260), map);
    const s32 by = BotCore::Owner::CameInBy(cameIn, {0, 1});
    ASSERT_GE(by, 0);
    EXPECT_EQ(map.Input().mFeatures[static_cast<std::size_t>(map.Exits()[static_cast<std::size_t>(by)].mFeature)].mX1, 230);
    EXPECT_NE(static_cast<s32>(BotCore::Owner::FirstOf(cameIn, {0, 1}, by)), by);
    EXPECT_EQ(BotCore::Owner::FirstOf(cameIn, {0, 1}), 0u);
    EXPECT_EQ(BotCore::Owner::FirstOf(cameIn, {by}, by), 0u); // (the only way out is taken all the same)
}

// It eats honey: a lever that lets bees out is pulled, and he runs to it with them, until it stands and listens
TEST(BotCoreRide, BeesAreBroughtToTheBeastThatEats)
{
    NavInput in = FloorsWithABeast();
    in.mLines.erase(in.mLines.begin());
    NavGraph map;
    map.Build(in);
    Entity nest;
    nest.mKind = EntityKind::eBeeNest;
    nest.mId = 12002;
    nest.mSwitch = 33;
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 12004;
    lever.mSwitch = 33;
    lever.mX1 = 290;
    lever.mX2 = 310;
    lever.mY1 = 220;
    lever.mY2 = 260;
    Entity honey;
    honey.mKind = EntityKind::eHoney;
    honey.mId = 3005;
    honey.mGuid = Guid::FromTlvId(Guid::FromString("{41-0-0-0}"));
    World world;
    world.mEntities = {nest, lever, honey};
    world.mMount = BeastAt(500, 260);
    world.mMount.mEating = true;
    const auto stings = [&](BotCore::PossibleActions& offers) {
        const BotCore::WorldView view(world, AbeAt(300, 260), map);
        BotCore::Sting::Find(view, offers);
        return offers.All().empty() ? BotCore::Lines() : offers.All()[0]->InputToPerform(view);
    };
    BotCore::PossibleActions offers;
    const BotCore::Lines lines = stings(offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->ExpectedResult(), BotCore::Facts{BotCore::Changed(BotCore::NumberOfGuid(honey.mGuid))});
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines[0].back().mFact, BotCore::NoBees());
    EXPECT_EQ(lines[0][lines[0].size() - 2].mFact, BotCore::BeastFreed());
    EXPECT_TRUE(std::any_of(lines[0].begin(), lines[0].end(), [&map](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eMoveTo && std::abs(map.Nodes()[static_cast<std::size_t>(step.mCell)].mX - 500) < 25; }));
    // (it does not eat yet: he takes it there first)
    world.mMount.mEating = false;
    BotCore::PossibleActions both;
    stings(both);
    ASSERT_EQ(both.All().size(), 2u);
    EXPECT_EQ(both.All()[0]->Preconditions(), (BotCore::Facts{BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eLeverStand, 12004}), BotCore::BeastEats()}));
    EXPECT_EQ(both.All()[1]->ExpectedResult(), BotCore::Facts{BotCore::BeastEats()});
    // (stung it goes to no honey any more)
    world.mMount.mStung = true;
    BotCore::PossibleActions none;
    stings(none);
    EXPECT_TRUE(none.All().empty());
}

// Two running jumps the map has as one are one run: the second take-off goes into the jump's keys
TEST(BotCoreRide, AJumpOfTwoIsOneRun)
{
    NavEdge jump;
    jump.mKind = EdgeKind::eRunJump;
    jump.mX = 400;
    jump.mX2 = 600;
    const Bot::Prim prim = BotCore::RunJumpOf(jump, true);
    EXPECT_EQ(prim.mX, 400);
    EXPECT_EQ(prim.mX2, 600);
    // (on foot he stops where he comes down)
    EXPECT_EQ(BotCore::RunJumpOf(jump, false).mX2, 0);
}

// Two mines with some cells between them, jumped by the game: his way on foot is the two jumps, and a map without a beast has no run of both, which no line on foot could take: it would jump
// once and run on into what the second jump is for
TEST(BotCoreRide, OnFootTwoJumpsAreTwoEdges)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
    for (const s32 mine : {350, 500})
    {
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, mine - 5, 240, mine + 5, 262));
        MadeMove jump;
        jump.mKind = MadeMove::Kind::eRunJump;
        jump.mX = x(mine - 75);
        jump.mTakeOff = x(mine - 50);
        jump.mToX = jump.mLandX = x(mine + 75);
        jump.mY = jump.mToY = jump.mLandY = 260;
        jump.mTurns = 40;
        in.mMade.push_back(jump);
    }
    in.mMeasured = true;
    NavGraph map;
    map.Build(in);
    EXPECT_FALSE(std::any_of(map.Edges().begin(), map.Edges().end(), [](const NavEdge& edge) { return edge.mX2 != 0; }));
    const auto runsOfTwo = [](const NavGraph& of) {
        const std::vector<s32> way = BotCore::WorldView(of).WayEdges(of.NodeAt(275, 260, false), of.NodeAt(575, 260, false), true);
        return std::make_pair(std::count_if(way.begin(), way.end(), [&of](s32 edge) { return of.Edges()[static_cast<std::size_t>(edge)].mKind == EdgeKind::eRunJump; }),
                              std::count_if(way.begin(), way.end(), [&of](s32 edge) { return of.Edges()[static_cast<std::size_t>(edge)].mX2 != 0; }));
    };
    EXPECT_EQ(runsOfTwo(map).first, 2);
    EXPECT_EQ(runsOfTwo(map).second, 0);
    // (a path that was not measured keeps the old map's one run)
    in.mMeasured = false;
    NavGraph old;
    old.Build(in);
    EXPECT_EQ(runsOfTwo(old).second, 1);
}

// Down to the beast with the bees of a lever: he may hop down, which is quicker and ends in a stand, or run off the floor's end and on. With bees by him who stands only struggles
TEST(BotCoreRide, WithBeesByHimHeRunsOffTheFloor)
{
    NavInput in = FloorsWithABeast();
    in.mLines[0] = Line(250, 160, 400, 160, 0);
    MadeMove hop;
    hop.mKind = MadeMove::Kind::eHop;
    MadeMove off;
    off.mKind = MadeMove::Kind::eStepOff;
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at, s32 y) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, y, false))].mX; };
    for (MadeMove* move : {&hop, &off})
    {
        move->mX = x(390, 160);
        move->mY = 160;
        move->mToX = x(465, 260);
        move->mLandX = move->mToX;
        move->mToY = move->mLandY = 260;
    }
    hop.mTurns = 15; // (and the stop before it: still quicker)
    off.mTurns = 37;
    in.mMade = {hop, off};
    in.mMeasured = true;
    NavGraph map;
    map.Build(in);
    Entity nest;
    nest.mKind = EntityKind::eBeeNest;
    nest.mSwitch = 33;
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 12004;
    lever.mSwitch = 33;
    lever.mX1 = 290;
    lever.mX2 = 310;
    lever.mY1 = 120;
    lever.mY2 = 160;
    Entity honey;
    honey.mKind = EntityKind::eHoney;
    honey.mGuid = Guid::FromTlvId(Guid::FromString("{41-0-0-0}"));
    World world;
    world.mEntities = {nest, lever, honey};
    world.mMount = BeastAt(590, 260);
    world.mMount.mEating = true;
    const BotCore::WorldView view(world, AbeAt(300, 160), map);
    BotCore::PossibleActions offers;
    BotCore::Sting::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    const auto kinds = [&map](const BotCore::Line& line, EdgeKind kind) { return std::count_if(line.begin(), line.end(), [&](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(step.mEdge)].mKind == kind; }); };
    EXPECT_EQ(kinds(lines[0], EdgeKind::eHop), 0);
    EXPECT_EQ(kinds(lines[0], EdgeKind::eFall), 1);
    // (without bees the hop is his way: it is quicker)
    const std::vector<s32> way = view.WayEdges(view.CellOf(BotCore::Who::Abe()), map.NodeAt(590, 260, false), true);
    EXPECT_TRUE(std::any_of(way.begin(), way.end(), [&map](s32 edge) { return map.Edges()[static_cast<std::size_t>(edge)].mKind == EdgeKind::eHop; }));
}

// A way that would get off the beast and then hop a gap on his own feet rides over it instead: he gets off beyond it
TEST(BotCoreRide, HeDoesNotGetOffTheBeastToJumpWhatItJumps)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mPath = 3;
    in.mRide = true;
    in.mLines.push_back(Line(250, 260, 400, 260, 0));
    in.mLines.push_back(Line(475, 260, 610, 260, 0)); // (beyond a gap both jump)
    NavGraph map;
    map.Build(in);
    AbeState abe = AbeAt(290, 260);
    abe.mRiding = true;
    World world;
    world.mMount = BeastAt(290, 260);
    const BotCore::WorldView view(world, abe, map);
    const BotCore::Cell from = view.CellOf(BotCore::Who::Abe());
    const BotCore::Cell to = map.NodeAt(590, 260, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    const std::vector<s32> way = view.WayEdges(from, to);
    ASSERT_FALSE(way.empty());
    bool off = false;
    for (const s32 at : way)
    {
        const EdgeKind kind = map.Edges()[static_cast<std::size_t>(at)].mKind;
        EXPECT_FALSE(off && (kind == EdgeKind::eRunJump || kind == EdgeKind::eHop));
        off = off || kind == EdgeKind::eDismount;
    }
    EXPECT_TRUE(off);
}

// He chants on his own feet: no riding cell is a place to take a Slig over from, however near it is by the way
TEST(BotCoreRide, ASligIsNotTakenOverFromTheBeast)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    ASSERT_TRUE(std::any_of(map.Nodes().begin(), map.Nodes().end(), [](const NavNode& n) { return n.mRide; }));
    BotCore::WorldView view(map);
    BotCore::Sligger slig;
    slig.mId = 5;
    slig.mFloorCell = map.NodeAt(500, 260, false);
    slig.mCamera = map.CameraOf(500, 260);
    view.Add(slig);
    view.Refresh();
    const std::vector<BotCore::Cell> cells = view.CellsOf({BotCore::PlaceKind::eSligScreen, 5});
    ASSERT_FALSE(cells.empty());
    EXPECT_TRUE(std::none_of(cells.begin(), cells.end(), [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mRide; }));
}

// He comes in to a path riding, in a cell the map does not let him off in: by a sneak he rides on to the nearest cell it does, and is on foot from there
TEST(BotCoreRide, ASneakBeginsWithTheStepsToWhereHeCanGetOff)
{
    NavInput in = FloorsWithABeast();
    NavFeature hoist = Feature(FeatureKind::eHoist, 288, 160, 312, 260); // (up is for that ledge there)
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavGraph map;
    map.Build(in);
    const auto letsOff = [&map](s32 cell) { return EdgeOf(map, EdgeKind::eDismount, cell) != nullptr; };
    s32 riding = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        riding = map.Nodes()[i].mRide && map.Nodes()[i].mY == 260 && map.Nodes()[i].mX < 330 && !letsOff(static_cast<s32>(i)) ? static_cast<s32>(i) : riding;
    }
    ASSERT_GE(riding, 0);
    BotCore::WorldView view(map);
    BotCore::Sligger slig;
    slig.mId = 5;
    slig.mFloorCell = map.NodeAt(575, 260, false);
    slig.mCamera = map.CameraOf(575, 260);
    view.Add(slig);
    view.SetTrue(BotCore::At(BotCore::Who::Abe(), riding));
    view.Refresh();
    const BotCore::Go go(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, 5});
    const BotCore::Lines lines = go.InputToPerform(view);
    ASSERT_GE(lines.size(), 4u);
    const BotCore::Line& sneak = lines[2];
    const auto off = std::find_if(sneak.begin(), sneak.end(), [&map](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(step.mEdge)].mKind == EdgeKind::eDismount; });
    EXPECT_NE(off, sneak.end());
}
