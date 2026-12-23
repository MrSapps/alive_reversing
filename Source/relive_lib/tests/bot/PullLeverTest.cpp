#include "TestWorld.hpp"
#include "../../Bot/Actions/Use/Use.hpp"

TEST(PullLever, DISABLED_TheSwitchChanges)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Lever(212, 7);

    EXPECT_TRUE(world.Run(FindPullLever));
    EXPECT_EQ(world.Switch(7), 1);
}

TEST(PullLever, DISABLED_PullsOnceNotMore)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Lever(212, 7);

    world.Run(FindPullLever);
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eAction)), 1);
}

TEST(PullLever, OffersTheValueTheLeverGivesNext)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Lever(212, 7);
    world.Switch(7); // (builds the world)
    BotTestAccess::TheWorld(world.Bot()).mSwitches[7] = 1;

    EXPECT_EQ(world.FirstOffer(FindPullLever).mChanges.front().mB, 0); // a toggle: it is pulled back
}

TEST(PullLever, DISABLED_OffersOnePerSideHeCanStandOn)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Lever(212, 7);

    EXPECT_EQ(world.Offered(FindPullLever), 2u);
}

// The twin: the old task and the action on the same world press the same buttons
TEST(PullLeverTwin, DISABLED_SameButtonsAsTheOldTask)
{
    TestWorld old;
    old.Floor(0, 400).Abe(112).Lever(212, 7);
    UseTask oldTask(1000, 1);
    EXPECT_TRUE(old.PlayTask(oldTask));

    TestWorld now;
    now.Floor(0, 400).Abe(112).Lever(212, 7);
    EXPECT_TRUE(now.Run(FindPullLever));

    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

TEST(PullLever, DISABLED_IsInTheTableOfAllTheActions)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).Lever(212, 7);

    EXPECT_EQ(world.Offered(FindAllActions), 2u);
}
