#include "TestWorld.hpp"

// How many times he waited the three frames that the zone is stood in
static s32 CountStandingWaits(const TestWorld& world)
{
    s32 count = 0;
    for (const AbeInput& move : world.Moves())
    {
        count += move.mKind == AbeInput::Kind::eWait && move.mFrames == 3 && move.mBits == 0 ? 1 : 0;
    }
    return count;
}

static Cell CellAt(TestWorld& world, s32 x)
{
    return NodeNear(world.Bot().Nav(), x, 100);
}

TEST(SwitchZone, DISABLED_TheSwitchIsOnWhereHeStandsInTheZone)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Zone(9, 200, 260);

    EXPECT_TRUE(world.Run(FindSwitchZone));
    EXPECT_NE(world.Switch(9), 0);
}

TEST(SwitchZone, DISABLED_GivesUpAfterFortyWaitsWhereTheZoneSetsNothing)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Zone(9, 200, 260, false);

    EXPECT_FALSE(world.Run(FindSwitchZone));
    EXPECT_EQ(CountStandingWaits(world), 40);
}

TEST(SwitchZone, DISABLED_OffersEachCellOfTheZone)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Zone(9, 200, 260);

    const size_t cells = world.Offered(FindSwitchZone);
    EXPECT_GT(cells, 1u);
    EXPECT_EQ(cells, WorldView(world.Bot()).CellsInSwitchZone(9).size());
}

// The zone of the Slog's switch: through it at a run, away from the Slog, and on for a while after the switch is on
TEST(SwitchZone, DISABLED_IsRunThroughWhereItSetsSlogsOnHim)
{
    TestWorld world;
    world.Floor(0, 400).Abe(150).Zone(9, 200, 260).Slog(100, 9);
    const std::unique_ptr<Action> action = MakeSwitchZone(WorldView(world.Bot()), 9, CellAt(world, 237));

    world.Play(*action);
    ASSERT_FALSE(world.Moves().empty());
    EXPECT_EQ(world.Moves().front().mBits, static_cast<u32>(Btn::eRight | Btn::eRun));
    EXPECT_EQ(world.Moves().front().mFrames, 1);
}

// What the old task's own test said of the direction: away from the Slog of the zone's switch on his floor
TEST(BotSlogs, AZoneThatSetsSlogsOnHimIsGoneThroughAtARunAwayFromThem)
{
    TestWorld world;
    world.Floor(0, 400).Abe(300).Slog(112, 23);
    World& game = BotTestAccess::TheWorld(world.Bot());

    EXPECT_EQ(SlogsSetOnHim(game, 23, 300, 100), 1);
    EXPECT_EQ(SlogsSetOnHim(game, 23, 50, 100), -1);
    // (another switch's zone, or Slogs on another floor, or ones that are gone: walked into as ever)
    EXPECT_EQ(SlogsSetOnHim(game, 24, 300, 100), 0);
    EXPECT_EQ(SlogsSetOnHim(game, 23, 300, 300), 0);
    game.mEntities[0].mGone = true;
    EXPECT_EQ(SlogsSetOnHim(game, 23, 300, 100), 0);
}
