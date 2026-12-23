#include "TestWorld.hpp"

namespace Bot {

// A floor, a lock of bells at one side of it, and Abe at the other; the bells are as given
static void BellsWorld(TestWorld& world, bool knowsSong, bool possessed)
{
    Entity lock = MakeEntity(EntityKind::eChimeLock, 3001, 600, 60, 640, 100);
    lock.mSwitch = 9;
    world.Floor(0, 800).Abe(112).Add(lock);
    World::ChimeAt chime;
    chime.mX = 600;
    chime.mY = 60;
    chime.mKnowsSong = knowsSong;
    chime.mPossessed = possessed;
    chime.mRing = {static_cast<u32>(Btn::eUp), static_cast<u32>(Btn::eDown), static_cast<u32>(Btn::eLeft)};
    world.Game().mChimes.push_back(chime);
}

static s32 Chants(const TestWorld& world)
{
    s32 count = 0;
    for (const AbeInput& move : world.Moves())
    {
        count += move.mKind == AbeInput::Kind::eWait && move.mBits == static_cast<u32>(Btn::eChant) ? 1 : 0;
    }
    return count;
}

TEST(Bells, DISABLED_ChantUntilTheyTakeHimOverAndGiveUpAfterTwelveChants)
{
    TestWorld world;
    BellsWorld(world, true, false);
    const std::unique_ptr<Action> action = MakeBells(3001, world.CellNear(400));

    EXPECT_FALSE(world.Play(*action));
    EXPECT_EQ(Chants(world), 12);
}

TEST(Bells, DISABLED_RingTheNotesOfTheirCodeOneByOneOnceHeIsInThem)
{
    TestWorld world;
    BellsWorld(world, true, true);
    const std::unique_ptr<Action> action = MakeBells(3001, world.CellNear(400));

    world.Play(*action);

    std::vector<u32> notes;
    for (const AbeInput& move : world.Moves())
    {
        if (move.mKind == AbeInput::Kind::eWait && move.mFrames == 25)
        {
            notes.push_back(move.mBits);
        }
    }
    EXPECT_EQ(notes, (std::vector<u32>{Btn::eUp, Btn::eDown, Btn::eLeft}));
}

TEST(Bells, FailWhenTheyCameInBeforeTheirSongWasLearned)
{
    TestWorld world;
    BellsWorld(world, false, false);
    const std::unique_ptr<Action> action = MakeBells(3001, world.CellNear(400));

    EXPECT_FALSE(world.Play(*action));
    EXPECT_EQ(Chants(world), 0);
}

TEST(Bells, DISABLED_AreDoneWhenTheirSwitchIsOn)
{
    TestWorld world;
    BellsWorld(world, true, true);
    world.WhenPlayed([](World& game, const AbeInput& input)
                     {
                         if (input.mFrames == 25 && input.mBits == static_cast<u32>(Btn::eLeft))
                         {
                             game.mSwitches[9] = 1;
                         }
                     });
    const std::unique_ptr<Action> action = MakeBells(3001, world.CellNear(400));

    EXPECT_TRUE(world.Play(*action));
}

TEST(Bells, OfferEachCellOnTheirScreen)
{
    TestWorld world;
    BellsWorld(world, true, false);

    EXPECT_GT(world.Offered(FindBells), 0u);
}

} // namespace Bot
