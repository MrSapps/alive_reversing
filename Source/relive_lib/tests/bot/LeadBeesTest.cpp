#include "TestWorld.hpp"

static Cell CellAt(TestWorld& world, s32 x)
{
    return NodeNear(world.Bot().Nav(), x, 100);
}

// How many times he waited the two frames for the bees
static s32 CountWaits(const TestWorld& world)
{
    s32 count = 0;
    for (const AbeInput& move : world.Moves())
    {
        count += move.mKind == AbeInput::Kind::eWait && move.mFrames == 2 ? 1 : 0;
    }
    return count;
}

TEST(LeadBees, IsDoneAtOnceWhereTheHoneyIsGivenUp)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Honey(300, 7);
    const std::unique_ptr<Action> action = MakeLeadBees(WorldView(world.Bot()), 1000, CellAt(world, 112));
    BotTestAccess::TheWorld(world.Bot()).mSwitches[7] = 1;

    EXPECT_TRUE(world.Play(*action));
    EXPECT_EQ(world.Played(), 0);
}

TEST(LeadBees, DISABLED_GivesUpAfterThirtyWaitsWhereNoBeesAreAfterHim)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Honey(300, 7);
    const std::unique_ptr<Action> action = MakeLeadBees(WorldView(world.Bot()), 1000, CellAt(world, 112));

    EXPECT_FALSE(world.Play(*action));
    EXPECT_EQ(CountWaits(world), 30);
}

TEST(LeadBees, DISABLED_WaitsForTheBeesAtTheCell)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Honey(300, 7);
    const Cell cell = CellAt(world, 112);
    const std::unique_ptr<Action> action = MakeLeadBees(WorldView(world.Bot()), 1000, cell);
    BotTestAccess::TheWorld(world.Bot()).mBeesAfter.push_back(RockAt());

    world.Play(*action);
    EXPECT_EQ(world.Bot().AbeNode(), cell);
    EXPECT_GE(CountWaits(world), 1);
}
