#include <gtest/gtest.h>
#include "../ShadowZoneColour.hpp"

static ShadowZoneColour::Prepared MakeZone(s32 left, s32 top, s32 w, s32 h, s16 rgb, ShadowZoneColour::Scale scale = ShadowZoneColour::Scale::eBoth)
{
    ShadowZoneColour::Zone zone;
    zone.mLeft = left;
    zone.mTop = top;
    zone.mWidth = w;
    zone.mHeight = h;
    zone.mRed = zone.mGreen = zone.mBlue = rgb;
    zone.mScale = scale;
    return ShadowZoneColour::Prepare(zone);
}

TEST(ShadowZoneColour, TheCentreGetsAllOfTheColourAndTheEdgeNone)
{
    // 400 by 400: 200 each way from the centre, the middle 125 (200 - 75) fully, the rest fading
    const auto zone = MakeZone(0, 0, 400, 400, -100);
    EXPECT_EQ(zone.mCentreX, 200);
    EXPECT_EQ(FP_GetExponent(ShadowZoneColour::Amount(zone, 200, 200)), 1);
    EXPECT_EQ(FP_GetExponent(ShadowZoneColour::Amount(zone, 325, 200)), 1); // the edge of the full part
    EXPECT_EQ(ShadowZoneColour::Amount(zone, 400, 200).fpValue, 0);          // the zone's edge
    EXPECT_EQ(ShadowZoneColour::Amount(zone, 401, 200).fpValue, 0);          // outside
    // Half way along the fade
    const FP half = ShadowZoneColour::Amount(zone, 362, 200);
    EXPECT_NEAR(half.fpValue / 65536.0, 0.5, 0.02);
}

TEST(ShadowZoneColour, ASmallZoneIsAllFadeAndTheColourAddsAndClamps)
{
    // 100 wide: the half width is 50 (less than 75): no full part
    const auto small = MakeZone(0, 0, 100, 100, -50);
    EXPECT_EQ(small.mCentreMidX, 0);
    s16 r = 127, g = 127, b = 127;
    ShadowZoneColour::Calculate({small}, 50, 50, false, r, g, b);
    EXPECT_EQ(r, 77); // all of -50 at the centre
    // Two zones add, and the sum stops at 0 and 255
    r = g = b = 127;
    ShadowZoneColour::Calculate({MakeZone(0, 0, 400, 400, -100), MakeZone(0, 0, 400, 400, -100)}, 200, 200, false, r, g, b);
    EXPECT_EQ(r, 0);
    r = g = b = 200;
    ShadowZoneColour::Calculate({MakeZone(0, 0, 400, 400, 100)}, 200, 200, false, r, g, b);
    EXPECT_EQ(r, 255);
}

TEST(ShadowZoneColour, AZoneOfOneScaleOnlyAppliesToThatScale)
{
    const auto full = MakeZone(0, 0, 400, 400, -100, ShadowZoneColour::Scale::eFull);
    const auto half = MakeZone(0, 0, 400, 400, -100, ShadowZoneColour::Scale::eHalf);
    EXPECT_TRUE(ShadowZoneColour::Applies(full, false));
    EXPECT_FALSE(ShadowZoneColour::Applies(full, true));
    EXPECT_TRUE(ShadowZoneColour::Applies(half, true));
    EXPECT_FALSE(ShadowZoneColour::Applies(half, false));
    EXPECT_TRUE(ShadowZoneColour::Applies(MakeZone(0, 0, 1, 1, 0), true));
}

TEST(ShadowZoneColour, TheClassesThatTurnTheColourOffAreTheOnesTheGameNames)
{
    EXPECT_FALSE(ShadowZoneColour::ObjectApplies(ReliveTypes::eMeatSack, true));
    EXPECT_FALSE(ShadowZoneColour::ObjectApplies(ReliveTypes::eLightEffect, false));
    EXPECT_FALSE(ShadowZoneColour::ObjectApplies(ReliveTypes::eElectricWall, true));
    EXPECT_TRUE(ShadowZoneColour::ObjectApplies(ReliveTypes::eElectricWall, false));
    EXPECT_TRUE(ShadowZoneColour::ObjectApplies(ReliveTypes::eSlig, true));
}

TEST(ShadowZoneColour, TheZoneNumbersAreSignedAmountsAddedToTheObjectsColourNotAColour)
{
    // 0 leaves a white sprite as it is (127 over 127.5 is one), negative darkens, positive brightens up to the clamp
    EXPECT_EQ(ShadowZoneColour::LitWhite(0), 254);
    EXPECT_EQ(ShadowZoneColour::LitWhite(-127), 0);
    EXPECT_EQ(ShadowZoneColour::LitWhite(-200), 0) << "clamped at 0";
    EXPECT_EQ(ShadowZoneColour::LitWhite(-63), 128);
    EXPECT_EQ(ShadowZoneColour::LitWhite(100), 255) << "clamped at 255";
}
