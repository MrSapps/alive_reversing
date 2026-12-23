#include "TestWorld.hpp"

TEST(ReadStone, DISABLED_TheStoneIsReadAndHeIsDone)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).HandStone(212, 9);

    EXPECT_TRUE(world.Run(FindReadStone));
    EXPECT_EQ(world.Switch(9), 1);
}

TEST(ReadStone, DISABLED_TapsToTurnThePicturesWhileHeIsInIt)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).HandStone(212, 9);

    world.Run(FindReadStone);
    EXPECT_GT(world.Presses(static_cast<u32>(Btn::eUp)) + world.Played(), 3);
    s32 taps = 0;
    for (const AbeInput& p : world.Moves())
    {
        taps += (p.mKind == AbeInput::Kind::eWait && p.mBits == static_cast<u32>(Btn::eConfirm)) ? 1 : 0;
    }
    EXPECT_GT(taps, 0);
}

TEST(ReadStone, DISABLED_IsNotOfferedAsALever)
{
    TestWorld world;
    world.Floor(0, 400).Abe(112).HandStone(212, 9);

    EXPECT_EQ(world.Offered(FindReadStone), 1u);
}
