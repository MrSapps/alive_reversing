// The moves that are actions of their own: run off a floor, run through to a place, run and jump up.
#include "TestWorld.hpp"
#include "../../Bot/Actions/Moves/RunOff.hpp"
#include "../../Bot/Actions/Moves/RunThrough.hpp"
#include "../../Bot/Actions/Moves/RunJumpUp.hpp"

TEST(RunOff, HoldsTheRunTowardsTheEdgeUntilHeIsOffTheFloor)
{
    TestWorld world;
    world.Floor(0, 400).Abe(300).DropsAfter(5, 40);
    RunOff action(false);

    EXPECT_TRUE(world.Play(action));
    ASSERT_GE(world.Played(), 5);
    for (s32 i = 0; i < 5; i++)
    {
        EXPECT_EQ(world.Moves()[static_cast<std::size_t>(i)].mBits, static_cast<u32>(Btn::eRight) | Btn::eRun);
    }
}

TEST(RunOff, RunsTheOtherWayToTheLeft)
{
    TestWorld world;
    world.Floor(0, 400).Abe(100).DropsAfter(2, 40);
    RunOff action(true);

    world.Play(action);
    EXPECT_EQ(world.Moves()[0].mBits, static_cast<u32>(Btn::eLeft) | Btn::eRun);
}

TEST(RunOff, GivesUpWhereHeNeverGetsOffTheFloor)
{
    TestWorld world;
    world.Floor(0, 400).Abe(300);
    RunOff action(false);

    EXPECT_FALSE(world.Play(action));
}

// How many of the inputs held right with no run, and how many held it at a run
static s32 HeldRight(const TestWorld& world, bool atARun)
{
    s32 count = 0;
    for (const AbeInput& input : world.Moves())
    {
        const bool right = (input.mBits & static_cast<u32>(Btn::eRight)) != 0;
        count += right && ((input.mBits & static_cast<u32>(Btn::eRun)) != 0) == atARun ? 1 : 0;
    }
    return count;
}

TEST(RunThrough, LetsGoOfTheRunBeforeADoorButHoldsTheDirection)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    RunThrough action(false, 300, 100, true);

    EXPECT_TRUE(world.Play(action));
    EXPECT_GT(HeldRight(world, true), 0);
    EXPECT_GT(HeldRight(world, false), 0);
}

TEST(RunThrough, HoldsTheRunAllTheWayWhereNoDoorIsGoneInto)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    RunThrough action(false, 300, 100, false);

    EXPECT_TRUE(world.Play(action));
    EXPECT_GT(HeldRight(world, true), 0);
    EXPECT_EQ(HeldRight(world, false), 0);
}

TEST(RunThrough, GivesUpWhereItNeverGetsThere)
{
    TestWorld world;
    world.Floor(0, 400).Abe(300);
    RunThrough action(true, 100, 300, false);

    EXPECT_FALSE(world.Play(action));
}

TEST(RunJumpUp, FailsAtOnceWithoutTheJump)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    RunJumpUp action(-1);

    EXPECT_FALSE(world.Play(action));
    EXPECT_EQ(world.Played(), 0);
}
