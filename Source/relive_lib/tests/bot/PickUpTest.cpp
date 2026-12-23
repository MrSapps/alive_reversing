#include "TestWorld.hpp"

TEST(PickUp, HeHasTheRockAndStandsAgain)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Rock(262);

    EXPECT_TRUE(world.Run(FindPickUp));
    EXPECT_EQ(world.Rocks(), 1);
    EXPECT_NE(world.Bot().Abe().mMove, Move::eCrouch);
}

TEST(PickUp, CrouchesOnceOnTheRock)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Rock(262);

    world.Run(FindPickUp);
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eDown)), 1);
}

TEST(PickUp, OffersEachRockLyingOnAFloor)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Rock(162).Rock(262);

    EXPECT_EQ(world.Offered(FindPickUp), 2u);
}
