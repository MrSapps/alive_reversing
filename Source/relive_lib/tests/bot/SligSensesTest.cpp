#include "../../Bot/Facts/SligSenses.hpp"
#include <gtest/gtest.h>

namespace Bot {

static SligBody SligAt(s32 x, bool facingLeft)
{
    SligBody slig;
    slig.mX = x;
    slig.mTop = 100;
    slig.mBottom = 200;
    slig.mFacingLeft = facingLeft;
    return slig;
}

static SligTarget AbeAt(s32 x)
{
    SligTarget abe;
    abe.mX = x;
    abe.mTop = 120;
    abe.mBottom = 200;
    return abe;
}

TEST(SligSenses, ItFacesWhatIsOnTheSideItLooksTo)
{
    EXPECT_TRUE(SligSenses::IsFacing(SligAt(500, true), 400));
    EXPECT_FALSE(SligSenses::IsFacing(SligAt(500, true), 600));
    EXPECT_TRUE(SligSenses::IsFacing(SligAt(500, false), 600));
    // on its own spot it faces him whichever way it looks
    EXPECT_TRUE(SligSenses::IsFacing(SligAt(500, true), 500));
    EXPECT_TRUE(SligSenses::IsFacing(SligAt(500, false), 500));
}

TEST(SligSenses, InTheStandingTurnItLooksTheOtherWayFromFrameSix)
{
    SligBody slig = SligAt(500, true);
    slig.mTurningAroundStanding = true;
    slig.mTurnFrame = 5;
    EXPECT_TRUE(SligSenses::IsFacing(slig, 400));
    slig.mTurnFrame = 6;
    EXPECT_FALSE(SligSenses::IsFacing(slig, 400));
    EXPECT_TRUE(SligSenses::IsFacing(slig, 600));
}

TEST(SligSenses, ItSeesHimAcrossTheWholeScreenAndNotPastAWallOrAnInvisibleZoneOrOffTheScreen)
{
    SligSightLimits limits;
    limits.mItIsOnTheScreenShown = true;
    EXPECT_TRUE(SligSenses::Sees(SligAt(100, false), AbeAt(1000), limits));
    SligSightLimits wall = limits;
    wall.mAWallIsBetween = true;
    EXPECT_FALSE(SligSenses::Sees(SligAt(100, false), AbeAt(1000), wall));
    SligSightLimits hidden = limits;
    hidden.mHeIsInAnInvisibleZone = true;
    EXPECT_FALSE(SligSenses::Sees(SligAt(100, false), AbeAt(1000), hidden));
    EXPECT_FALSE(SligSenses::Sees(SligAt(100, false), AbeAt(1000), SligSightLimits()));
    // its back to him
    EXPECT_FALSE(SligSenses::Sees(SligAt(100, true), AbeAt(1000), limits));
}

TEST(SligSenses, HeIsOnItsFloorWhenHisMiddleIsNotBelowItsBottomAndHisBottomIsNotAboveItsTop)
{
    SligTarget abe = AbeAt(300);
    EXPECT_TRUE(SligSenses::IsOnTheSameFloor(SligAt(100, false), abe));
    abe.mTop = 400;
    abe.mBottom = 500;
    EXPECT_FALSE(SligSenses::IsOnTheSameFloor(SligAt(100, false), abe));
    abe.mTop = 0;
    abe.mBottom = 90;
    EXPECT_FALSE(SligSenses::IsOnTheSameFloor(SligAt(100, false), abe));
}

TEST(SligSenses, AnAwakeOneHearsASuspiciousNoiseOrSpeakingOnTheScreenAtItsScale)
{
    EXPECT_TRUE(SligSenses::Hears(true, true, true));
    EXPECT_FALSE(SligSenses::Hears(false, true, true));
    EXPECT_FALSE(SligSenses::Hears(true, false, true));
    EXPECT_FALSE(SligSenses::Hears(true, true, false));
}

TEST(SligSenses, AFootstepWakesOnlyWithinTheTlvsCellsAndSpeakingFromAnyDistance)
{
    SligBody slig = SligAt(500, true);
    EXPECT_TRUE(SligSenses::WakesFromAFootstep(slig, 200, 8, true, true, true));
    EXPECT_FALSE(SligSenses::WakesFromAFootstep(slig, 201, 8, true, true, true));
    EXPECT_FALSE(SligSenses::WakesFromAFootstep(slig, 100, 8, false, true, true));
    EXPECT_FALSE(SligSenses::WakesFromAFootstep(slig, 100, 8, true, false, true));
    EXPECT_FALSE(SligSenses::WakesFromAFootstep(slig, 100, 8, true, true, false));
    EXPECT_TRUE(SligSenses::WakesFromALoudThing(true, true));
    EXPECT_FALSE(SligSenses::WakesFromALoudThing(false, true));
}

TEST(SligSenses, AFarFootstepReadsAsNearInTheOddyssee)
{
    // 401 across counts as 401 + 25 - 656: within the eight cells
    EXPECT_TRUE(SligSenses::WakesFromAFootstep(SligAt(500, true), 401, 8, true, true, true));
}

TEST(SligSenses, ItShootsAtOnceWhenHeComesWithinThreeCellsTowardsIt)
{
    SligBody slig = SligAt(500, true);
    SligTarget abe = AbeAt(440);
    abe.mSpeedX = 3;
    EXPECT_TRUE(SligSenses::ShootsAtOnceWhenSpotted(slig, abe));
    abe.mSpeedX = -3;
    EXPECT_FALSE(SligSenses::ShootsAtOnceWhenSpotted(slig, abe));
    abe.mSpeedX = 3;
    abe.mX = 400;
    EXPECT_FALSE(SligSenses::ShootsAtOnceWhenSpotted(slig, abe));
}

} // namespace Bot
