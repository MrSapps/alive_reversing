#include "TestWorld.hpp"

namespace Bot {

// A floor, a Mudokon in the middle of it in the given state (hundreds: what it does), a lever a cell to its side, Abe at the left end
static void WorkerWorld(TestWorld& world, s32 state)
{
    Entity mud = MakeEntity(EntityKind::eMudokon, 5001, 362, 76, 388, 104);
    mud.mLive = true;
    mud.mLiveX = 375;
    mud.mLiveY = 104;
    mud.mState = state;
    Entity lever = MakeEntity(EntityKind::eLever, 5002, 400, 76, 426, 104);
    lever.mSwitch = 7;
    world.Floor(0, 800).Abe(112).Add(mud).Add(lever);
}

static void PullTheLeverOnWork(World& game, const AbeInput& input)
{
    if (input.mBits == static_cast<u32>(Btn::eSpeak4))
    {
        game.mSwitches[7] = 1;
    }
}

TEST(MudLever, DISABLED_SaysWorkToOneThatListensAndItPullsTheLever)
{
    TestWorld world;
    WorkerWorld(world, 400);
    world.WhenPlayed(PullTheLeverOnWork);
    const std::unique_ptr<Action> action = MakeMudLever(5001, 5002, LeverPlace::eOnTheFloor);

    EXPECT_TRUE(world.Play(*action));
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eSpeak4)), 1);
}

TEST(MudLever, DISABLED_SaysHelloFirstToOneThatDoesNotListen)
{
    TestWorld world;
    WorkerWorld(world, 0);
    const std::unique_ptr<Action> action = MakeMudLever(5001, 5002, LeverPlace::eOnTheFloor);

    world.Play(*action);

    EXPECT_GT(world.Presses(static_cast<u32>(Btn::eSpeak1)), 0);
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eSpeak4)), 0);
}

TEST(MudLever, SaysNothingToOneAtItsWorkBetweenStrokes)
{
    TestWorld world;
    WorkerWorld(world, 103);
    const std::unique_ptr<Action> action = MakeMudLever(5001, 5002, LeverPlace::eOnTheFloor);

    world.Play(*action);

    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eSpeak1)), 0);
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eSpeak4)), 0);
}

TEST(MudLever, DISABLED_TellsOneInACageToFollowHimUpToTheBars)
{
    TestWorld world;
    WorkerWorld(world, 401);
    const std::unique_ptr<Action> action = MakeMudLever(5001, 5002, LeverPlace::eInACage);

    world.Play(*action);

    EXPECT_GT(world.Presses(static_cast<u32>(Btn::eSpeak2)), 0);
}

TEST(MudLever, FailsWhenTheMudokonIsGone)
{
    TestWorld world;
    WorkerWorld(world, 400);
    world.Game().mEntities[0].mGone = true;
    const std::unique_ptr<Action> action = MakeMudLever(5001, 5002, LeverPlace::eOnTheFloor);

    EXPECT_FALSE(world.Play(*action));
}

TEST(MudLever, OffersEachMudokonWithALeverBesideIt)
{
    TestWorld world;
    WorkerWorld(world, 400);

    EXPECT_EQ(world.Offered(FindMudLever), 1u);
}

} // namespace Bot
