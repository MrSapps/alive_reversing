#include "TestWorld.hpp"

namespace Bot {

// A floor, the ring giver in the middle of it, Abe at the left end
static void GiverWorld(TestWorld& world)
{
    Entity giver = MakeEntity(EntityKind::eMudokon, 4001, 262, 76, 338, 104);
    giver.mRingGiver = true;
    world.Floor(0, 800).Abe(112).Add(giver);
}

static void GiveTheRingOnAHello(World& game, const AbeInput& input)
{
    if (input.mBits == static_cast<u32>(Btn::eSpeak1))
    {
        game.mHealing = true;
    }
}

TEST(HealRing, DISABLED_ASayingHelloGivesTheRing)
{
    TestWorld world;
    GiverWorld(world);
    world.WhenPlayed(GiveTheRingOnAHello);
    const std::unique_ptr<Action> action = MakeHealRing(4001, world.CellNear(200), 0);

    EXPECT_TRUE(world.Play(*action));
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eSpeak1)), 1);
}

TEST(HealRing, SaysNoMoreThanFiveHellosToOneThatGivesNothing)
{
    TestWorld world;
    GiverWorld(world);
    const std::unique_ptr<Action> action = MakeHealRing(4001, world.CellNear(200), 0);

    world.Play(*action);

    EXPECT_LE(world.Presses(static_cast<u32>(Btn::eSpeak1)), 2); // (each hello is waited out for 150 frames)
}

TEST(HealRing, IsDoneAtOnceWhenHeHasTheRing)
{
    TestWorld world;
    GiverWorld(world);
    world.Game().mHealing = true;
    const std::unique_ptr<Action> action = MakeHealRing(4001, world.CellNear(200), 0);

    EXPECT_TRUE(world.Play(*action));
    EXPECT_EQ(world.Played(), 0);
}

TEST(HealRing, FailsWhenTheGiverIsNotThere)
{
    TestWorld world;
    GiverWorld(world);
    world.Game().mEntities[0].mGone = true;
    const std::unique_ptr<Action> action = MakeHealRing(4001, world.CellNear(200), 0);

    EXPECT_FALSE(world.Play(*action));
}

TEST(HealRing, OffersEachGiverFromEachCellOnItsScreen)
{
    TestWorld world;
    GiverWorld(world);

    EXPECT_GT(world.Offered(FindHealRing), 0u);
}

} // namespace Bot
