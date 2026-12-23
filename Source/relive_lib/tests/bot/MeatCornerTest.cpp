#include "TestWorld.hpp"

namespace Bot {

static constexpr u32 kParamite = 6001;
static constexpr s32 kForward = 2; // ThrowSpot::eForward

// A Paramite patrolling the whole floor, at its left end: the corner on its left side is to be feared while it is there
static Entity PatrollingParamite()
{
    Entity paramite = MakeEntity(EntityKind::eParamite, 6001, 40, 76, 80, 104);
    paramite.mInputs[5] = 100;
    paramite.mInputs[6] = 0;
    paramite.mInputs[7] = 800;
    return paramite;
}

// A floor, Abe at the left end with a piece of meat
static void MeatWorld(TestWorld& world, s32 meat)
{
    world.Floor(0, 800).Abe(112).Add(PatrollingParamite());
    world.Game().mRocks = meat;
    world.Game().mAbeX = 112; // (the corner is feared by where he is)
    world.Game().mAbeY = 100;
}

static void ParamiteGoesForThrownMeat(World& game, const AbeInput& input)
{
    if (input.mKind == AbeInput::Kind::eWait && input.mFrames == 6 && (input.mBits & static_cast<u32>(Btn::eThrow)) != 0)
    {
        game.mEntities[0].mGone = true; // (a Paramite that is gone is no corner to fear)
    }
}

TEST(MeatCorner, DISABLED_TheMeatIsTakenInHandThenThrownAimedAndTheParamiteLeavesTheCorner)
{
    TestWorld world;
    MeatWorld(world, 1);
    world.WhenPlayed(ParamiteGoesForThrownMeat);
    const std::unique_ptr<Action> action = MakeMeatCorner(kParamite, world.CellNear(200), false, kForward, 0);

    EXPECT_TRUE(world.Play(*action));
    ASSERT_GT(world.Played(), 0);
    EXPECT_EQ(world.Moves().back().mBits, static_cast<u32>(Btn::eThrow | Btn::eRight));
}

TEST(MeatCorner, FailsWithNoMeat)
{
    TestWorld world;
    MeatWorld(world, 0);
    const std::unique_ptr<Action> action = MakeMeatCorner(kParamite, world.CellNear(200), false, kForward, 0);

    EXPECT_FALSE(world.Play(*action));
    EXPECT_EQ(world.Played(), 0);
}

TEST(MeatCorner, IsDoneAtOnceWhenTheParamiteIsOffItsCorner)
{
    TestWorld world;
    MeatWorld(world, 1);
    world.Game().mEntities[0].mGone = true;
    const std::unique_ptr<Action> action = MakeMeatCorner(kParamite, world.CellNear(200), false, kForward, 0);

    EXPECT_TRUE(world.Play(*action));
    EXPECT_EQ(world.Played(), 0);
}

} // namespace Bot
