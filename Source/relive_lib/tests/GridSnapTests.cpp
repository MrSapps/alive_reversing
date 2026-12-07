// The grid Abe stands on, as the placement measurement tool (Source/Tools/placement_baseline/placement_rules.py) models it.
// These call the game's own SnapToXGrid functions and check them against the closed forms the tool uses, so the tool's table of
// "positions Abe can use an object from" is the game's: if the game's grid changes, this fails.

#include "Grid.hpp"
#include "FixedPoint.hpp"
#include <gtest/gtest.h>
#include <cstdlib>

static const FP kFull = FP_FromInteger(1);
static const FP kHalf = FP_FromDouble(0.5);

// What placement_rules.py says is a grid position
static bool ToolSaysAe(bool half, int x)
{
    return half ? ((x % 375) - 6) % 13 == 0 : (x - 12) % 25 == 0;
}

// AO's snap is relative to the camera's left, a multiple of 1024 (BaseAliveGameObject.cpp:882, Abe.cpp:218)
static int AoWorldSnap(FP scale, int x)
{
    const int cam = (x / 1024) * 1024;
    return cam + SnapToXGrid_AO(scale, x - cam);
}

static bool ToolSaysAo(bool half, int x)
{
    const int local = x % 1024;
    return half ? (local - 11) % 13 == 0 : (local - 15) % 25 == 0;
}

TEST(GridSnap, AeGridPositionsAreTheFixedPointsOfTheSnap)
{
    for (int x = 0; x < 12000; x++)
    {
        EXPECT_EQ(SnapToXGrid_AE(kFull, x) == x, ToolSaysAe(false, x)) << x;
        EXPECT_EQ(SnapToXGrid_AE(kHalf, x) == x, ToolSaysAe(true, x)) << x;
    }
}

TEST(GridSnap, AoGridPositionsAreTheFixedPointsOfTheCameraRelativeSnap)
{
    for (int x = 0; x < 12000; x++)
    {
        EXPECT_EQ(AoWorldSnap(kFull, x) == x, ToolSaysAo(false, x)) << x;
        EXPECT_EQ(AoWorldSnap(kHalf, x) == x, ToolSaysAo(true, x)) << x;
    }
}

TEST(GridSnap, AFullGridCellHoldsOneGridPositionInAe)
{
    // 25 positions in a row (a rectangle 24 wide, both ends in) hold exactly one, wherever it starts
    for (int left = 0; left < 8000; left++)
    {
        int count = 0;
        for (int x = left; x <= left + 24; x++)
        {
            count += SnapToXGrid_AE(kFull, x) == x;
        }
        EXPECT_EQ(count, 1) << left;
    }
}

TEST(GridSnap, AeHalfScaleSpawnPositionsAreOneOffTheSnap)
{
    // XGrid_Index_To_XPos_AE(half) is 13 * i - 8 (5 mod 13) but the snap's grid is 6 mod 13 (inside a camera): a character put
    // there is moved one on by the first MapFollowMe(true), so Abe stands at the snap's positions
    for (int i = 1; i < 20; i++)
    {
        const int spawn = XGrid_Index_To_XPos_AE(kHalf, i);
        EXPECT_NE(SnapToXGrid_AE(kHalf, spawn), spawn) << spawn;
        EXPECT_EQ(std::abs(SnapToXGrid_AE(kHalf, spawn) - spawn), 1) << spawn;
    }
    // while the full scale ones and AO's are on the grid
    for (int i = 1; i < 14; i++)
    {
        EXPECT_EQ(SnapToXGrid_AE(kFull, XGrid_Index_To_XPos_AE(kFull, i)), XGrid_Index_To_XPos_AE(kFull, i));
        EXPECT_EQ(SnapToXGrid_AO(kFull, XGrid_Index_To_XPos_AO(kFull, i)), XGrid_Index_To_XPos_AO(kFull, i));
        EXPECT_EQ(SnapToXGrid_AO(kHalf, XGrid_Index_To_XPos_AO(kHalf, i)), XGrid_Index_To_XPos_AO(kHalf, i));
    }
}
