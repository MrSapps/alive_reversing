#include <gtest/gtest.h>
#include "../MeterLayout.hpp"

TEST(MeterLayout, TheBarsPerMeterAreTheGamesForEveryGroupSize)
{
    EXPECT_EQ(MeterLayout::BarsPerMeter(1), 21);
    EXPECT_EQ(MeterLayout::BarsPerMeter(2), 11);
    EXPECT_EQ(MeterLayout::BarsPerMeter(3), 7);
    EXPECT_EQ(MeterLayout::BarsPerMeter(4), 5);
    EXPECT_EQ(MeterLayout::BarsPerMeter(5), 4);
    EXPECT_EQ(MeterLayout::BarsPerMeter(6), 4);
}

TEST(MeterLayout, AMeterStartsFullOrEmptyOrWithWhatTheMetersThatAreOnFill)
{
    EXPECT_EQ(MeterLayout::InitialBars(true, false, 5, 0), MeterLayout::kBarsXCount);
    EXPECT_EQ(MeterLayout::InitialBars(true, true, 5, 0), 0);
    EXPECT_EQ(MeterLayout::InitialBars(false, false, 5, 2), 10);
    EXPECT_EQ(MeterLayout::InitialBars(false, true, 5, 0), 0);
}

TEST(MeterLayout, OnlyAMeterThatIsNotStartFilledCanShowTheCountdown)
{
    EXPECT_FALSE(MeterLayout::CanShowCountdown(true));
    EXPECT_TRUE(MeterLayout::CanShowCountdown(false));
}

TEST(MeterLayout, TheFirstBarIsAGreenQuadAtTheMetersLeftAndTheLastOneRedAtItsRight)
{
    const MeterLayout::Bar first = MeterLayout::BarAt(0, 100, 200, 4, 4);
    // Bar 0 runs from the table's first point (0, 9) to its second (2, 7), above the TLV: x0 = 100 + 0 - 4 and y0 = 9 - 4 + 200 - 20
    EXPECT_EQ(first.mY[0], 9 - 4 + 200 - 20);
    EXPECT_EQ(first.mY[1], 200 - 4 - 5);
    EXPECT_EQ(first.mR[0], 0);
    EXPECT_EQ(first.mG[0], 127);
    const MeterLayout::Bar last = MeterLayout::BarAt(MeterLayout::kBarsXCount - 2, 100, 200, 4, 4);
    EXPECT_EQ(last.mR[0], 127);
    EXPECT_EQ(last.mG[0], 240 - 12 * (MeterLayout::kBarsXCount - 2));
    // The corners are PC pixels: wider than the world's by 40/23
    EXPECT_GT(last.mX[2], first.mX[0]);
}
