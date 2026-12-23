#include "TestWorld.hpp"

TEST(PickUp, DISABLED_HeHasTheRockAndStandsAgain)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Rock(262);

    EXPECT_TRUE(world.Run(FindPickUp));
    EXPECT_EQ(world.Rocks(), 1);
    EXPECT_NE(world.Bot().Abe().mMove, Move::eCrouch);
}

TEST(PickUp, DISABLED_CrouchesOnceOnTheRock)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Rock(262);

    world.Run(FindPickUp);
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eDown)), 1);
}

TEST(PickUp, DISABLED_OffersEachRockLyingOnAFloor)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Rock(162).Rock(262);

    EXPECT_EQ(world.Offered(FindPickUp), 2u);
}

TEST(PickUp, UnderALowCeilingHeGoesToTheCellBesideTheRock)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).LowCeiling(200, 300).Rock(262);
    const WorldView view(world.Bot());
    const Cell rock = world.Bot().Nav().NodeAt(262, 100, false, 12);
    const Cell beside = view.StandCellBesideLowRock(rock);
    ASSERT_GE(beside, 0);
    EXPECT_EQ(std::abs(world.Bot().Nav().Nodes()[beside].mX - world.Bot().Nav().Nodes()[rock].mX), NavGraph::GridStep(false));
    const std::unique_ptr<Action> action = MakePickUp(view, rock);

    ASSERT_NE(action, nullptr);
    EXPECT_EQ(world.Offered(FindPickUp), 0u); // (made by MakePickUp, not offered as a crouch over it)
}

TEST(PickUp, DISABLED_ACrouchedPickUpGoesOnWhereSomethingCouldGetAtHim)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Rock(262);
    world.Bot();
    // (a Slig in the background that shoots into his floor: what the action asked about once)
    BotTestAccess::TheWorld(world.Bot()).mSligs.emplace_back();
    BotTestAccess::TheWorld(world.Bot()).mSligs.back().mZShoot = true;

    EXPECT_TRUE(world.Run(FindPickUp));
    EXPECT_EQ(world.Rocks(), 1);
}
