#include "TestWorld.hpp"

// A ball behind a plate at x 150, rolling right; a hoist up to a ledge 100 above at x 300, and a floor on that ledge
void RollingBallRoom(TestWorld& world)
{
    world.Floor(0, 400).Abe(12);
    world.Map().mLines.push_back(Line(250, 0, 400, 0, 0));
    world.Map().mFeatures.push_back(Feature(FeatureKind::eHoist, 300, 0, 324, 95));
    Entity ball = MakeEntity(EntityKind::eRollingBall, 1500, 20, 60, 70, 104);
    ball.mSwitch = 30;
    ball.mInputs[0] = 1;
    ball.mInputs[1] = 31;
    ball.mInputs[2] = 137;
    ball.mInputs[3] = 163;
    ball.mInputs[4] = 100;
    ball.mInputs[6] = 1;
    world.Add(ball);
    world.HoistUp(300, 0);
}

TEST(RollBall, DISABLED_ThePlateIsSteppedOnAndHeEndsUpOnTheLedge)
{
    TestWorld world;
    RollingBallRoom(world);

    EXPECT_TRUE(world.Run(FindRollBall));
    EXPECT_LE(world.Bot().Abe().mY, 5);
}

TEST(RollBall, DISABLED_OffersEachBallThatAPlateLetsGo)
{
    TestWorld world;
    RollingBallRoom(world);

    EXPECT_EQ(world.Offered(FindRollBall), 1u);
}

TEST(RollBall, OffersNoBallThatRollsTowardsItsPlate)
{
    TestWorld ahead;
    ahead.Floor(0, 400).Abe(12);
    ahead.Map().mLines.push_back(Line(250, 0, 400, 0, 0));
    ahead.Map().mFeatures.push_back(Feature(FeatureKind::eHoist, 300, 0, 324, 95));
    Entity ball = MakeEntity(EntityKind::eRollingBall, 1500, 220, 60, 270, 104);
    ball.mSwitch = 30;
    ball.mInputs[0] = 1;
    ball.mInputs[1] = 31;
    ball.mInputs[2] = 137;
    ball.mInputs[3] = 163;
    ball.mInputs[4] = 100;
    ball.mInputs[6] = 1;
    ahead.Add(ball);

    EXPECT_EQ(ahead.Offered(FindRollBall), 0u);
}

TEST(RollBall, OffersNothingWhereNoHoistLeadsUpAheadOfThePlate)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Entity ball = MakeEntity(EntityKind::eRollingBall, 1500, 20, 60, 70, 104);
    ball.mSwitch = 30;
    ball.mInputs[0] = 1;
    ball.mInputs[1] = 31;
    ball.mInputs[2] = 137;
    ball.mInputs[3] = 163;
    ball.mInputs[4] = 100;
    ball.mInputs[6] = 1;
    world.Add(ball);

    EXPECT_EQ(world.Offered(FindRollBall), 0u);
}

TEST(RollBall, DISABLED_GivesUpWhereTheBallIsGoneAlready)
{
    TestWorld world;
    RollingBallRoom(world);
    PossibleAction offer = world.FirstOffer(FindRollBall);
    BotTestAccess::TheWorld(world.Bot()).mSwitches[30] = 1;

    EXPECT_FALSE(world.Play(*offer.mMake()));
    EXPECT_EQ(world.Played(), 0);
}

TEST(RollBall, DISABLED_IsInTheTableOfAllTheActions)
{
    TestWorld world;
    RollingBallRoom(world);

    EXPECT_EQ(world.Offered(FindAllActions), 1u);
}
