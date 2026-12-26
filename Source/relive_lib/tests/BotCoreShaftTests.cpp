#include "BotTestsShared.hpp"
#include "BotCore/View.hpp"
#include "BotCore/WayBack.hpp"
#include "Bot/World.hpp"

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

static BotCore::View ViewOf(const NavGraph& map, const World& world)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mX = 562;
    abe.mY = 220;
    return BotCore::View(world, abe, map);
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
    const BotCore::View viewAway = ViewOf(map, away);
    const BotCore::View viewThere = ViewOf(map, there);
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

TEST(BotCoreShaft, TheLiftThatIsAwayIsOwedByThePassageHeCanNotGoBackOver)
{
    NavGraph map;
    map.Build(FloorsWithALift());
    const World away = WorldWithTheLiftAt(100);
    const BotCore::View view = ViewOf(map, away);
    const BotCore::Cell up = map.NodeAt(437, 100, false);
    const BotCore::Cell down = map.NodeAt(562, 220, false);
    ASSERT_GE(up, 0);
    ASSERT_GE(down, 0);
    ASSERT_GE(view.WalkFrames(up, down), 0);
    ASSERT_LT(view.WalkFrames(down, up), 0);
    BotCore::WayBack back;
    EXPECT_TRUE(back.WithWhatBars(view, down, {}).empty()); // (no passage was taken)
    back.Note(view, up, down, "Go down", []() { return Checkpoint(); });
    const std::vector<BotCore::Never::Stopper> stoppedBy = back.WithWhatBars(view, down, {});
    ASSERT_EQ(stoppedBy.size(), 1u);
    EXPECT_EQ(stoppedBy[0].mType, ReliveTypes::eLiftPoint);
    EXPECT_EQ(stoppedBy[0].mKey, 0u); // (the Runner that is given it reads its switch: Runner::Owe)
    // (with the lift below there is a way back, and nothing is owed)
    const World there = WorldWithTheLiftAt(220);
    const BotCore::View viewThere = ViewOf(map, there);
    BotCore::WayBack none;
    none.Note(viewThere, up, down, "Go down", []() { return Checkpoint(); });
    EXPECT_TRUE(none.WithWhatBars(viewThere, down, {}).empty());
}
