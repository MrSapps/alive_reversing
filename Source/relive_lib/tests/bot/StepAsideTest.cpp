#include "TestWorld.hpp"

static Cell CellAt(TestWorld& world, s32 x)
{
    return NodeNear(world.Bot().Nav(), x, 100);
}

TEST(StepAside, HeStandsOnTheCellAlong)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112);
    const Cell aside = CellAt(world, 162);
    const std::unique_ptr<Action> action = MakeStepAside(aside);

    EXPECT_TRUE(world.Play(*action));
    EXPECT_EQ(world.Bot().AbeNode(), aside);
}

TEST(StepAside, WalksThereInOneMove)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112);
    const std::unique_ptr<Action> action = MakeStepAside(CellAt(world, 162));

    world.Play(*action);
    ASSERT_EQ(world.Played(), 1);
    EXPECT_EQ(world.Moves().front().mKind, AbeInput::Kind::eMoveTo);
}
