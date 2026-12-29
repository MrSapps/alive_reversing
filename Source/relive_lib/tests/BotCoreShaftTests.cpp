#include "BotTestsShared.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/Run/WayBack.hpp"
#include "Bot/World/World.hpp"

// A lift's shaft is a hole while the lift stands at another stop: for the slide a running jump ends in, and for the way back over a drop.

// A ledge of 374..450 at 100 over a floor of 240..600 at 220 that a lift's shaft of 300..374 cuts in two; the lift stops at both
static NavInput FloorsWithALift()
{
    NavInput in;
    in.mLines.push_back(Line(374, 100, 450, 100, 0));
    in.mLines.push_back(Line(240, 220, 300, 220, 0));
    in.mLines.push_back(Line(374, 220, 600, 220, 0));
    for (const s32 y : {100, 220})
    {
        in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, y, 374, y + 24));
    }
    return in;
}

static BotCore::WorldView ViewOf(const NavGraph& map, const World& world)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 562;
    abe.mY = 220;
    return BotCore::WorldView(world, abe, map);
}

static World WorldWithTheLiftAt(s32 y)
{
    World world;
    LiftAt lift;
    lift.mX1 = 300;
    lift.mX2 = 374;
    lift.mY = y;
    world.mLifts.push_back(lift);
    return world;
}

// The cell of the lower floor two cells right of the lift's platform, and the last cell of the platform
static void CellsByTheShaft(const NavGraph& map, BotCore::Cell& platform, BotCore::Cell& twoOn)
{
    platform = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const NavNode& node = map.Nodes()[i];
        if (node.mLiftStop >= 0 && node.mY == 220 && !node.mRide && (platform < 0 || node.mX > map.Nodes()[static_cast<std::size_t>(platform)].mX))
        {
            platform = static_cast<BotCore::Cell>(i);
        }
    }
    twoOn = platform < 0 ? -1 : map.NodeAt(map.Nodes()[static_cast<std::size_t>(platform)].mX + 2 * NavGraph::GridStep(false), 220, false);
}

TEST(BotCoreShaft, ARunningJumpWhoseSlideEndsOnALiftThatIsAwayIsNoWay)
{
    NavGraph map;
    map.Build(FloorsWithALift());
    BotCore::Cell platform = -1;
    BotCore::Cell twoOn = -1;
    CellsByTheShaft(map, platform, twoOn);
    ASSERT_GE(platform, 0);
    ASSERT_GE(twoOn, 0);
    ASSERT_LT(map.Nodes()[static_cast<std::size_t>(twoOn)].mLiftStop, 0);
    NavEdge jump;
    jump.mKind = EdgeKind::eRunJump;
    jump.mFrom = map.NodeAt(562, 220, false);
    jump.mTo = twoOn;
    jump.mLeft = true;
    ASSERT_GE(jump.mFrom, 0);
    const World away = WorldWithTheLiftAt(100);
    const World there = WorldWithTheLiftAt(220);
    const BotCore::WorldView viewAway = ViewOf(map, away);
    const BotCore::WorldView viewThere = ViewOf(map, there);
    EXPECT_TRUE(viewAway.LiftIsAway(jump));
    EXPECT_EQ(viewAway.LiftStopOf(jump), map.Nodes()[static_cast<std::size_t>(platform)].mLiftStop);
    EXPECT_FALSE(viewThere.LiftIsAway(jump));
    // (away from the shaft he slides on floor; and a walk ends where it ends)
    jump.mLeft = false;
    EXPECT_FALSE(viewAway.LiftIsAway(jump));
    jump.mLeft = true;
    jump.mKind = EdgeKind::eWalk;
    EXPECT_FALSE(viewAway.LiftIsAway(jump));
}

// A hop off the ledge down over the shaft, made by the game with the lift at the bottom: no way while it stands beside the ledge, where he comes down on its platform.
// Made with the lift beside the ledge it holds as it is
TEST(BotCoreShaft, AMadeMoveOverTheShaftIsAWayOnlyWhileTheLiftIsNotBesideIt)
{
    for (const bool startsBesideIt : {false, true})
    {
        NavInput in = FloorsWithALift();
        in.mFeatures[startsBesideIt ? 0 : 1].mA = 1;
        NavGraph plain;
        plain.Build(in);
        const auto cell = [](const NavGraph& map, s32 x, s32 y) { return map.NodeAt(x, y, false); };
        MadeMove hop;
        hop.mLeft = true;
        hop.mX = plain.Nodes()[static_cast<std::size_t>(cell(plain, 390, 100))].mX;
        hop.mY = 100;
        hop.mToX = plain.Nodes()[static_cast<std::size_t>(cell(plain, 270, 220))].mX;
        hop.mToY = 220;
        hop.mLandX = hop.mToX;
        hop.mLandY = 220;
        hop.mTurns = 40;
        in.mMeasured = true;
        in.mMade = {hop};
        NavGraph map;
        map.Build(in);
        const auto made = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eHop && e.mMeasured; });
        ASSERT_NE(made, map.Edges().end());
        EXPECT_EQ(made->mShaft, startsBesideIt ? -1 : 0);
        const World beside = WorldWithTheLiftAt(100);
        const World below = WorldWithTheLiftAt(220);
        EXPECT_EQ(ViewOf(map, beside).LiftIsAway(*made), !startsBesideIt);
        EXPECT_FALSE(ViewOf(map, below).LiftIsAway(*made));
    }
}

// He rode the lift down from the ledge and dropped into a pit no way leads out of. The lift stands at the bottom now, so the map as it is has no way from the ledge to the pit
// any more: the way he came by is looked for through the lift that is away, and the drop is its passage. Where he can go back there is none
TEST(BotCoreShaft, TheWayHeCameByIsFoundThoughTheLiftHeRodeIsAwayNow)
{
    // (the ledge is too high over the floor to come down from but by the lift)
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 1000;
    in.mLines.push_back(Line(374, 100, 450, 100, 0));
    in.mLines.push_back(Line(240, 520, 300, 520, 0));
    in.mLines.push_back(Line(374, 520, 600, 520, 0));
    in.mLines.push_back(Line(600, 620, 800, 620, 0));
    for (const s32 y : {100, 520})
    {
        in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, y, 374, y + 24));
    }
    NavGraph map;
    map.Build(in);
    const BotCore::Cell ledge = map.NodeAt(420, 100, false);
    const BotCore::Cell left = map.NodeAt(270, 520, false);
    const BotCore::Cell pit = map.NodeAt(615, 620, false);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(left, 0);
    std::string cells;
    std::for_each(map.Nodes().begin(), map.Nodes().end(), [&cells](const NavNode& node) { cells += " " + std::to_string(node.mX) + "," + std::to_string(node.mY); });
    ASSERT_GE(pit, 0) << cells;
    const World before = WorldWithTheLiftAt(100);
    const World after = WorldWithTheLiftAt(520);
    // (as he set out there was a way, and its passage is the drop)
    const BotCore::WorldView viewBefore = ViewOf(map, before);
    ASSERT_FALSE(viewBefore.WayEdges(ledge, pit).empty());
    const s32 drop = BotCore::WayBack::PassageOf(viewBefore, ledge, pit);
    ASSERT_GE(drop, 0);
    EXPECT_EQ(map.Edges()[static_cast<std::size_t>(drop)].mKind, EdgeKind::eFall);
    // (he is down there: the lift is away from the ledge, and the passage is still that drop)
    const BotCore::WorldView viewAfter = ViewOf(map, after);
    EXPECT_TRUE(viewAfter.WayEdges(ledge, pit).empty());
    EXPECT_FALSE(viewAfter.WayEdges(ledge, pit, false, false, true).empty());
    EXPECT_EQ(BotCore::WayBack::PassageOf(viewAfter, ledge, pit, nullptr, true), drop);
    // (a way he has not gone is judged by the map as it is, as before)
    EXPECT_EQ(BotCore::WayBack::PassageOf(viewAfter, ledge, pit), -1);
    // (beside the lift at the bottom he can ride up again: no passage)
    EXPECT_EQ(BotCore::WayBack::PassageOf(viewAfter, ledge, left, nullptr, true), -1);
}

// Two ways lead down from the ledge: the lift, and a running jump a walker has no need of. He ran, and stands below with the lift still at the top: there is no way back,
// and no edge of the walker's way is why. The passage he is shut in by is the jump of the runner's way; shut, the way that is left is the lift's
TEST(BotCoreShaft, ThePassageOfOneWhoRanIsTheJumpAndNotTheLiftAWalkerWouldHaveRidden)
{
    // (the ledge is too high over the floor to come down from but by the lift, or by a jump that was measured)
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 1000;
    in.mLines.push_back(Line(374, 100, 450, 100, 0));
    in.mLines.push_back(Line(240, 520, 300, 520, 0));
    in.mLines.push_back(Line(374, 520, 600, 520, 0));
    for (const s32 y : {100, 520})
    {
        in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, y, 374, y + 24));
    }
    NavGraph plain;
    plain.Build(in);
    const BotCore::Cell ledge = plain.NodeAt(420, 100, false);
    const BotCore::Cell below = plain.NodeAt(540, 520, false);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(below, 0);
    MadeMove jump;
    jump.mKind = MadeMove::Kind::eRunJump;
    jump.mX = plain.Nodes()[static_cast<std::size_t>(ledge)].mX;
    jump.mY = 100;
    jump.mToX = plain.Nodes()[static_cast<std::size_t>(below)].mX;
    jump.mToY = 520;
    jump.mLandX = jump.mToX;
    jump.mLandY = 520;
    jump.mTakeOff = jump.mX + 25;
    jump.mTurns = 20;
    in.mMeasured = true;
    in.mMade = {jump};
    NavGraph map;
    map.Build(in);
    const World world = WorldWithTheLiftAt(100);
    const BotCore::WorldView view = ViewOf(map, world);
    const auto kinds = [&map](const std::vector<s32>& way, EdgeKind kind) { return std::count_if(way.begin(), way.end(), [&](s32 at) { return map.Edges()[static_cast<std::size_t>(at)].mKind == kind; }); };
    ASSERT_EQ(kinds(view.WayEdges(ledge, below), EdgeKind::eRunJump), 0);
    ASSERT_EQ(kinds(view.WayEdges(ledge, below, true), EdgeKind::eRunJump), 1);
    ASSERT_LT(view.WalkFrames(below, ledge), 0);
    // (a way he has not gone is judged as a walker's, as before)
    EXPECT_EQ(BotCore::WayBack::PassageOf(view, ledge, below), -1);
    const s32 passage = BotCore::WayBack::PassageOf(view, ledge, below, nullptr, true);
    ASSERT_GE(passage, 0);
    EXPECT_EQ(map.Edges()[static_cast<std::size_t>(passage)].mKind, EdgeKind::eRunJump);
    map.Shut(passage);
    const std::vector<s32> left = view.WayEdges(ledge, below, true);
    EXPECT_EQ(kinds(left, EdgeKind::eRunJump), 0);
    EXPECT_FALSE(left.empty());
}
