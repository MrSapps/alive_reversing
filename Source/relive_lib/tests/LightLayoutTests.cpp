#include <gtest/gtest.h>
#include "../LightLayout.hpp"
#include "../data_conversion/AnimConversionInfo.hpp"
#include <cstring>

TEST(LightLayout, TheAnimationNamesAndGroupsAreTheConvertersForEveryLight)
{
    // The editor draws the light from these names: they must be what the converter writes the animation as
    for (s32 type = 0; type <= 5; type++)
    {
        for (const bool switchOn : {false, true})
        {
            const LightLayout::Light light = LightLayout::For(type, switchOn, false, 100, 200, 24);
            EXPECT_STREQ(light.mAnimName, AnimRecName(light.mAnim)) << type;
            EXPECT_STREQ(light.mAnimGroup, AnimRecGroupName(light.mAnim)) << type;
        }
    }
}

TEST(LightLayout, GlowsAreCentredOnTheTlvCornerAtTheTlvSizeAndTheStarIsNeverDrawn)
{
    const LightLayout::Light gold = LightLayout::For(LightLayout::eGoldGlow, false, false, 573, 168, 24);
    EXPECT_TRUE(gold.mDrawn);
    EXPECT_EQ(gold.mX, 573);
    EXPECT_EQ(gold.mY, 168);
    EXPECT_EQ(gold.mWidth, 24);
    EXPECT_EQ(gold.mBlendMode, 3);
    EXPECT_FALSE(LightLayout::For(LightLayout::eStar, false, false, 1, 2, 9).mDrawn);
    EXPECT_TRUE(LightLayout::For(LightLayout::eFlintGlow, false, false, 1, 2, 75).mTintBySwitch);
}

TEST(LightLayout, TheDoorLightsAreRedUntilTheirSwitchIsOnAndTheRedOneIsSixAlongInItsDirection)
{
    const LightLayout::Light red = LightLayout::For(LightLayout::eSwitchableRedGreenDoorLights, false, false, 100, 50, 0);
    EXPECT_STREQ(red.mAnimName, "RedDoorLight");
    EXPECT_EQ(red.mX, 106);
    EXPECT_EQ(red.mWidth, 0);
    EXPECT_EQ(LightLayout::For(LightLayout::eSwitchableRedGreenDoorLights, false, true, 100, 50, 0).mX, 94);
    EXPECT_STREQ(LightLayout::For(LightLayout::eSwitchableRedGreenDoorLights, true, false, 100, 50, 0).mAnimName, "GreenDoorLight");
    EXPECT_EQ(LightLayout::For(LightLayout::eSwitchableRedGreenDoorLights, true, false, 100, 50, 0).mX, 100);
    EXPECT_STREQ(LightLayout::For(LightLayout::eSwitchableRedGreenHubLight, false, false, 100, 50, 0).mAnimName, "RedHubLight");
    EXPECT_EQ(LightLayout::For(LightLayout::eSwitchableRedGreenHubLight, false, false, 100, 50, 0).mX, 100);
}
