// Each fact kind: what the game has to show for it to be true
#include "TestWorld.hpp"

static bool Is(TestWorld& world, const Fact& fact)
{
    return WorldView(world.Bot()).IsTrue(fact);
}

static World& TheWorld(TestWorld& world)
{
    return BotTestAccess::TheWorld(world.Bot());
}

TEST(Facts, CrouchedAndHangingFollowHisMove)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    EXPECT_FALSE(Is(world, Crouched()));
    BotTestAccess::SetMove(world.Bot(), Move::eCrouch);
    EXPECT_TRUE(Is(world, Crouched()));
    EXPECT_FALSE(Is(world, Hanging()));
    BotTestAccess::SetMove(world.Bot(), Move::eHang);
    EXPECT_TRUE(Is(world, Hanging()));
}

TEST(Facts, CarriesCountsWhatHeThrows)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    TheWorld(world).mRocks = 2;
    EXPECT_TRUE(Is(world, Carries(Item::eThrowable, 2)));
    EXPECT_FALSE(Is(world, Carries(Item::eThrowable, 3)));
}

TEST(Facts, HasPowerReadsEachPowerOnItsOwn)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    EXPECT_FALSE(Is(world, HasPower(Power::eRing)));
    TheWorld(world).mRing = true;
    TheWorld(world).mInvisCharge = true;
    EXPECT_TRUE(Is(world, HasPower(Power::eRing)));
    EXPECT_TRUE(Is(world, HasPower(Power::eInvisible)));
    EXPECT_FALSE(Is(world, HasPower(Power::eShrykull)));
    EXPECT_FALSE(Is(world, HasPower(Power::eBrew)));
    EXPECT_FALSE(Is(world, HasPower(Power::eHealing)));
}

TEST(Facts, OffFloorIsInTheAirOrAtAnotherHeight)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    const s32 y = world.Bot().Abe().mY;
    EXPECT_FALSE(Is(world, AbeOffFloor(y)));
    EXPECT_TRUE(Is(world, AbeOffFloor(y + 60)));
}

TEST(Facts, LeftThePathIsAnotherPath)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    const s32 path = world.Bot().Abe().mPath;
    EXPECT_FALSE(Is(world, AbeLeftPath(path)));
    EXPECT_TRUE(Is(world, AbeLeftPath(path + 1)));
}

TEST(Facts, GoneIsAThingMarkedGoneOrNotThere)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Lever(212, 7);
    EXPECT_FALSE(Is(world, Gone(1000)));
    EXPECT_TRUE(Is(world, Gone(4242)));
    TheWorld(world).mEntities[0].mGone = true;
    EXPECT_TRUE(Is(world, Gone(1000)));
}

TEST(Facts, AMudokonFollowsWaitsOrIsCalmOnlyWhileItIsAbout)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Mudokon(212);
    EXPECT_FALSE(Is(world, MudIs(1000, MudState::eWaits)));
    Entity& mud = TheWorld(world).mEntities[0];
    mud.mLive = true;
    mud.mLiveX = 212;
    mud.mLiveY = 100;
    EXPECT_TRUE(Is(world, MudIs(1000, MudState::eWaits)));
    EXPECT_TRUE(Is(world, MudIs(1000, MudState::eCalm)));
    EXPECT_FALSE(Is(world, MudIs(1000, MudState::eFollows)));
    mud.mFollowing = true;
    EXPECT_TRUE(Is(world, MudIs(1000, MudState::eFollows)));
    mud.mMood = MudMood::eUpset;
    EXPECT_FALSE(Is(world, MudIs(1000, MudState::eCalm)));
}

TEST(Facts, AMudokonIsAtTheCellItStandsOn)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).Mudokon(212);
    Entity& mud = TheWorld(world).mEntities[0];
    mud.mLive = true;
    mud.mLiveX = 212;
    mud.mLiveY = 100;
    const Cell cell = world.Bot().Nav().NodeAt(212, 100, false, 12);
    EXPECT_TRUE(Is(world, MudAt(1000, cell)));
    EXPECT_FALSE(Is(world, MudAt(1000, cell + 1)));
}

TEST(Facts, ALiftIsAtItsStopOnceItIsThere)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    EXPECT_FALSE(Is(world, LiftIsAt(100, 140, 100)));
    LiftAt lift;
    lift.mX1 = 100;
    lift.mX2 = 140;
    lift.mY = 100;
    TheWorld(world).mLifts.push_back(lift);
    EXPECT_TRUE(Is(world, LiftIsAt(100, 140, 100)));
    EXPECT_FALSE(Is(world, LiftIsAt(100, 140, 300)));
}

TEST(Facts, APortalIsOpenWhereOneIsOpenAtItsPlace)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12).BirdPortal(300);
    EXPECT_FALSE(Is(world, PortalOpen(1000)));
    RockAt open;
    open.mX = 310;
    open.mY = 104;
    TheWorld(world).mPortalsOpen.push_back(open);
    EXPECT_TRUE(Is(world, PortalOpen(1000)));
}
