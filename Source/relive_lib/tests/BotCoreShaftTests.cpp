#include "BotTestsShared.hpp"
#include "Bot/World/WorldView.hpp"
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
