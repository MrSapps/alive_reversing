// WhenToGo and the line it asks (Moves/Line, Moves/Go/WhenToGo): nothing is askable yet, so the older rules decide everything.
#include "TestWorld.hpp"
#include "../../Bot/Moves/Line.hpp"

static std::vector<s32> PathAlong(TestWorld& world, s32 fromX, s32 toX)
{
    ::Bot::Bot& bot = world.Bot();
    const s32 to = NodeNear(bot.Nav(), toX, 100);
    std::vector<s32> path;
    bot.Nav().FindPath(NodeNear(bot.Nav(), fromX, 100), [to](s32 n) { return n == to; }, bot.EdgeCostFn(), path);
    return path;
}

TEST(RestLine, EndsAtTheFirstCellOutOfReach)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    const std::vector<s32> path = PathAlong(world, 12, 300);
    ASSERT_FALSE(path.empty());
    const WorldView view(world.Bot());
    const ::Bot::RestLine line = ::Bot::RestLine::ToNextRest(view, path, 0);
    // (nothing threatens a cell of this floor: the first cell the first edge leads to is a rest)
    ASSERT_EQ(line.mCells.size(), 2u);
    EXPECT_EQ(line.mRest, line.mCells.back());
    EXPECT_FALSE(line.ThreatenedOn(view));
}

TEST(RestLine, ADoorIsNotAskableAndNothingIsYet)
{
    EXPECT_FALSE(::Bot::RestLine::Askable(EdgeKind::eDoor));
    EXPECT_FALSE(::Bot::RestLine::Askable(EdgeKind::eWalk));
}

TEST(WhenToGo, NothingInReachIsNotAsked)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    const std::vector<s32> path = PathAlong(world, 12, 300);
    ASSERT_FALSE(path.empty());
    const WorldView view(world.Bot());
    EXPECT_FALSE(::Bot::RestLine::ToNextRest(view, path, 0).mAskable);
    EXPECT_FALSE(world.Bot().AskBusy());
}

TEST(WhenToGo, ABotThatDoesNotPlayLeavesTheGoingToTheOlderRules)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    EXPECT_FALSE(world.Bot().MayAsk());
    EXPECT_FALSE(world.Bot().AskBusy());
}
