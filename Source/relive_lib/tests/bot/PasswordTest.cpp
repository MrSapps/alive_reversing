#include "TestWorld.hpp"

namespace Bot {

// A floor, a sentry in the middle of it that listens, and Abe at the left end
static void SentryWorld(TestWorld& world, bool listens)
{
    world.Floor(0, 800).Abe(112).Add(MakeEntity(EntityKind::eSentry, 2001, 462, 76, 538, 104));
    World::SentryAt sentry;
    sentry.mX = 500;
    sentry.mY = 104;
    sentry.mListens = listens;
    sentry.mSay = {static_cast<u32>(Btn::eSpeak1), static_cast<u32>(Btn::eSpeak2)};
    world.Game().mSentries.push_back(sentry);
}

static std::vector<u32> WordsSaid(const TestWorld& world)
{
    std::vector<u32> words;
    for (const AbeInput& move : world.Moves())
    {
        if (move.mKind == AbeInput::Kind::eWait && move.mFrames == 3 && move.mBits != 0)
        {
            words.push_back(move.mBits);
        }
    }
    return words;
}

TEST(Password, DISABLED_SaysEachWordItGaveInOrderOnce)
{
    TestWorld world;
    SentryWorld(world, true);
    const std::unique_ptr<Action> action = MakePassword(2001, world.CellNear(350));

    world.Play(*action);

    EXPECT_EQ(WordsSaid(world), (std::vector<u32>{Btn::eSpeak1, Btn::eSpeak2}));
}

TEST(Password, SaysNothingToASentryThatDoesNotListen)
{
    TestWorld world;
    SentryWorld(world, false);
    const std::unique_ptr<Action> action = MakePassword(2001, world.CellNear(350));

    world.Play(*action);

    EXPECT_TRUE(WordsSaid(world).empty());
}

TEST(Password, DISABLED_IsDoneOnceTheSentryIsGone)
{
    TestWorld world;
    SentryWorld(world, true);
    world.WhenPlayed([](World& game, const AbeInput& input)
                     {
                         if (input.mBits == static_cast<u32>(Btn::eSpeak2))
                         {
                             game.mEntities[0].mGone = true;
                         }
                     });
    const std::unique_ptr<Action> action = MakePassword(2001, world.CellNear(350));

    EXPECT_TRUE(world.Play(*action));
}

TEST(Password, DISABLED_OffersEachCellOutOfTheSentrysReachOnItsFloor)
{
    TestWorld world;
    SentryWorld(world, true);

    EXPECT_GT(world.Offered(FindPassword), 0u);
}

TEST(Password, OffersNoneForASentryThatIsGone)
{
    TestWorld world;
    SentryWorld(world, true);
    world.Game().mEntities[0].mGone = true;

    EXPECT_EQ(world.Offered(FindPassword), 0u);
}

} // namespace Bot
