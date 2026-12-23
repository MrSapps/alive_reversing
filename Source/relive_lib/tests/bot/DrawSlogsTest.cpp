#include "TestWorld.hpp"

static Cell CellAt(TestWorld& world, s32 x)
{
    return NodeNear(world.Bot().Nav(), x, 100);
}

// How many times he called to the Slogs
static s32 CountCalls(const TestWorld& world)
{
    s32 count = 0;
    for (const AbeInput& move : world.Moves())
    {
        count += move.mKind == AbeInput::Kind::eWait && (move.mBits & static_cast<u32>(Btn::eSpeak1)) != 0 ? 1 : 0;
    }
    return count;
}

TEST(DrawSlogs, DISABLED_HeCallsFromTheCellHeWasSentTo)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Slog(300, 0);
    const Cell stand = CellAt(world, 112);
    const std::unique_ptr<Action> action = MakeDrawSlogs(1000, stand);

    world.Play(*action);
    EXPECT_EQ(world.Bot().AbeNode(), stand);
    EXPECT_GE(CountCalls(world), 1);
}

TEST(DrawSlogs, IsDoneAtOnceWhereTheSlogsAreAfterHim)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Slog(300, 0);
    const std::unique_ptr<Action> action = MakeDrawSlogs(1000, CellAt(world, 112));
    world.Bot(); // (builds the world)
    Entity& slog = BotTestAccess::TheWorld(world.Bot()).mEntities[0];
    slog.mLive = true;
    slog.mState = 1;

    EXPECT_TRUE(world.Play(*action));
    EXPECT_EQ(world.Played(), 0);
}
