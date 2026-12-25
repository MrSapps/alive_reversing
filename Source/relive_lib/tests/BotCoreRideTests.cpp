#include "BotTestsShared.hpp"
#include "BotCore/Line.hpp"
#include "BotCore/Ride.hpp"
#include "BotCore/View.hpp"
#include "Bot/World.hpp"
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
    EXPECT_EQ(BotCore::View(world, abe, map).CellOf(BotCore::Who::Abe()), riding);
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::At(BotCore::Who::Abe(), riding)));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::At(BotCore::Who::Abe(), foot)));
}

// He gets on it where it can come to him: on the floor it stands on, the nearer the cheaper; with no beast in the path, nowhere
TEST(BotCoreRide, HeGetsOnOnlyOnTheFloorTheBeastStandsOn)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    const BotCore::Cell foot = map.NodeAt(300, 260, false);
    const BotCore::Cell far = map.NodeAt(500, 260, false);
    const BotCore::Cell above = map.NodeAt(300, 160, false);
    const auto twin = [&map](BotCore::Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mTwin; };
    World world;
    const AbeState abe = AbeAt(300, 260);
    EXPECT_LT(BotCore::View(world, abe, map).WalkFrames(foot, twin(foot)), 0);
    world.mMount = BeastAt(300, 260);
    const BotCore::View view(world, abe, map);
    EXPECT_EQ(view.TheBeast().mCell, foot);
    const s32 here = view.WalkFrames(foot, twin(foot));
    EXPECT_GE(here, 0);
    ASSERT_NE(EdgeOf(map, EdgeKind::eMount, far), nullptr);
    BotCore::View only(map);
    only.TheBeast().mCell = foot;
    // (called from a cell farther off it is longer in coming)
    EXPECT_GT(only.WalkFrames(far, twin(far)), only.WalkFrames(foot, twin(foot)));
    only.TheBeast().mCell = above;
    EXPECT_TRUE(only.WayEdges(foot, twin(foot)).empty());
    // (on it there is no getting on)
    AbeState riding = abe;
    riding.mRiding = true;
    EXPECT_LT(BotCore::View(world, riding, map).TheBeast().mCell, 0);
}

TEST(BotCoreRide, TheBeastHearsHimStandingOnHisScreenAndLetsHimOnOnTheSpot)
{
    NavGraph map;
    map.Build(FloorsWithABeast());
    World world;
    world.mMount = BeastAt(400, 260);
    const AbeState abe = AbeAt(300, 260);
    const BotCore::Cell foot = map.NodeAt(300, 260, false);
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::BeastBy()));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::BeastIn(foot)));
    world.mMount = BeastAt(301, 260);
    EXPECT_TRUE(BotCore::View::Live(world, abe, map, BotCore::BeastIn(foot)));
    world.mMount.mMotion = static_cast<s32>(AO::eElumMotions::Motion_3_WalkLoop);
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::BeastBy()));
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::BeastIn(foot)));
    world.mMount = BeastAt(301, 260);
    world.mMount.mEating = true;
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::BeastIn(foot)));
    world.mMount = BeastAt(1500, 260); // (on the next screen)
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::BeastBy()));
    world.mMount = BeastAt(301, 260);
    world.mMount.mPath = 4;
    EXPECT_FALSE(BotCore::View::Live(world, abe, map, BotCore::BeastBy()));
}

// On: it is waited for, called while it is not where he stands, and up. Off: down.
TEST(BotCoreRide, OnIsACallAndUpAndOffIsDown)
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
    EXPECT_EQ(up[2].mPrim.mBits, static_cast<u32>(Btn::eUp));
    EXPECT_EQ(asked, (std::vector<BotCore::Fact>{BotCore::BeastBy(), BotCore::BeastIn(foot), BotCore::At(BotCore::Who::Abe(), on->mTo)}));
    asked.clear();
    const std::vector<Bot::LineStep> down = BotCore::ToAskLine(BotCore::Who::Abe(), {BotCore::Step::Edge(static_cast<s32>(off - map.Edges().data()))}, map, live);
    ASSERT_EQ(down.size(), 2u);
    EXPECT_EQ(down[0].mPrim.mBits, static_cast<u32>(Btn::eDown));
    EXPECT_EQ(asked, (std::vector<BotCore::Fact>{BotCore::At(BotCore::Who::Abe(), foot)}));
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
