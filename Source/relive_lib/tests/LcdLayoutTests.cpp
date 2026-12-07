// The shared layout of the LCD font text (LcdLayout.hpp) and the LCD message tables (LcdMessages.hpp).

#include "LcdLayout.hpp"
#include "LcdMessages.hpp"
#include "ButtonGlyphs.hpp"
#include <gtest/gtest.h>
#include <cstring>

TEST(LcdLayout, ADigitsWidthIsItsGlyphPlusTheSpacingGlyph)
{
    for (const GameType game : {GameType::eAe, GameType::eAo})
    {
        const Font_AtlasEntry* atlas = LcdLayout::Atlas(game);
        // In PC pixels the width of "1" is the spacing entry's width plus the digit's own ('1' is entry 18: the codes from 33 on are in order from entry 2)
        const s32 digit = atlas['1' - 31].mWidth;
        EXPECT_EQ(LcdLayout::MeasureTextWidth(game, atlas, "1", true), atlas[0].mWidth + digit);
        EXPECT_EQ(LcdLayout::MeasureTextWidth(game, atlas, "11", true), 2 * (atlas[0].mWidth + digit));
        // A blank is the second entry's width
        EXPECT_EQ(LcdLayout::MeasureTextWidth(game, atlas, " ", true), atlas[1].mWidth);
    }
}

TEST(LcdLayout, AStringMakesOneGlyphPerCharacterThatHasOneAndBlanksMoveOn)
{
    const Font_AtlasEntry* atlas = LcdLayout::Atlas(GameType::eAe);
    bool truncated = true;
    const std::vector<LcdLayout::Glyph> glyphs = LcdLayout::LayoutString(GameType::eAe, atlas, " 12", 100, 20, FP_FromInteger(1), 1000, true, 60, &truncated);
    EXPECT_FALSE(truncated);
    ASSERT_EQ(glyphs.size(), 2u);
    EXPECT_EQ(glyphs[0].mX, 100 + atlas[1].mWidth);
    EXPECT_EQ(glyphs[0].mY, 20);
    EXPECT_EQ(glyphs[0].mWidth, atlas['1' - 31].mWidth);
    EXPECT_EQ(glyphs[0].mHeight, atlas['1' - 31].mHeight);
    EXPECT_EQ(glyphs[0].mU, static_cast<s8>(atlas['1' - 31].x));
    // The next starts after the glyph and the spacing
    EXPECT_EQ(glyphs[1].mX, glyphs[0].mX + glyphs[0].mWidth + atlas[0].mWidth);
}

TEST(LcdLayout, TheLayoutStopsAtTheRightEdgeAndAtTheCapacity)
{
    const Font_AtlasEntry* atlas = LcdLayout::Atlas(GameType::eAe);
    const std::string text(40, '8');
    // Screen space: the right edge is world space 100, which is 174 PC pixels
    const std::vector<LcdLayout::Glyph> stopped = LcdLayout::LayoutString(GameType::eAe, atlas, text.c_str(), 0, 0, FP_FromInteger(1), 100, true, 60, nullptr);
    EXPECT_GT(stopped.size(), 3u);
    EXPECT_LT(stopped.size(), 40u);
    for (const LcdLayout::Glyph& glyph : stopped)
    {
        EXPECT_LT(glyph.mX, 174);
    }
    bool truncated = false;
    EXPECT_EQ(LcdLayout::LayoutString(GameType::eAe, atlas, text.c_str(), 0, 0, FP_FromInteger(1), 100000, true, 5, &truncated).size(), 5u);
    EXPECT_TRUE(truncated);
}

TEST(LcdLayout, AScrollingScreenIsDrawnInItsTlvAndMovesLeftWithTheOffset)
{
    // AE: TLV (100,50)-(300,70), camera at 0: the text is 7 above the middle of the TLV, from the TLV's left in PC pixels, in a window as wide as the TLV
    const LcdLayout::ScreenLayout a = LcdLayout::Screen(GameType::eAe, 100, 50, 300, 70, FP_FromInteger(0), FP_FromInteger(0), 0, 0, 0, 240, true);
    EXPECT_EQ(a.mTextX, 100 * 40 / 23);
    EXPECT_EQ(a.mTextY, 60 - 7);
    EXPECT_EQ(a.mMaxRenderWidth, 300);
    EXPECT_EQ(a.mClipWindow.mX, 100 * 40 / 23);
    EXPECT_EQ(a.mClipWindow.mY, 60 - 7 - 12);
    EXPECT_EQ(a.mClipWindow.mWidth, 200 * 40 / 23);
    EXPECT_EQ(a.mClipWindow.mHeight, 48);
    EXPECT_EQ(a.mClipAll.mWidth, 640);
    EXPECT_EQ(a.mFlicker, 40);
    const LcdLayout::ScreenLayout b = LcdLayout::Screen(GameType::eAe, 100, 50, 300, 70, FP_FromInteger(20), FP_FromInteger(0), 0, 0, 9, 240, false);
    EXPECT_EQ(b.mTextX, (80 * 40 / 23) - 9);
    EXPECT_EQ(b.mFlicker, 0);
    // AO's camera has an offset into its grid
    const LcdLayout::ScreenLayout c = LcdLayout::Screen(GameType::eAo, 1100, 50, 1300, 70, FP_FromInteger(1000 + 120), FP_FromInteger(0), 120, 0, 0, 240, true);
    EXPECT_EQ(c.mTextX, (100 * 40 + 11) / 23);
    EXPECT_EQ(c.mClipAll.mHeight, 240);
    // The glyphs the editor shows: from the first word, at the left of the window
    const std::vector<LcdLayout::Glyph> glyphs = LcdLayout::ScreenGlyphs(GameType::eAe, a, "      Work! Do it!");
    ASSERT_FALSE(glyphs.empty());
    EXPECT_EQ(glyphs[0].mX, a.mTextX);
    EXPECT_EQ(glyphs[0].mY, a.mTextY);
}

TEST(LcdLayout, TheStatusBoardRowsAreRightAlignedOneAboveTheOther)
{
    const std::vector<LcdLayout::Row> ae = LcdLayout::StatusBoardAe(50, 20, 5, 12, 3, 100);
    ASSERT_EQ(ae.size(), 4u);
    EXPECT_EQ(ae[0].mText, "  5");
    EXPECT_EQ(ae[1].mText, " 12");
    EXPECT_EQ(ae[3].mText, "100");
    for (size_t i = 0; i < ae.size(); i++)
    {
        EXPECT_EQ(ae[i].mY, 20 + 16 * static_cast<s32>(i));
        const s32 width = LcdLayout::MeasureTextWidth(GameType::eAe, LcdLayout::Atlas(GameType::eAe), ae[i].mText.c_str(), false);
        EXPECT_EQ(ae[i].mX, 50 - width + 33);
        EXPECT_EQ(ae[i].mMaxRenderWidth, 50 + width);
    }
    const std::vector<LcdLayout::Row> ao = LcdLayout::StatusBoardAo(50, 20, 7, 1, 2);
    ASSERT_EQ(ao.size(), 3u);
    EXPECT_EQ(ao[0].mText, "07");
    EXPECT_EQ(ao[1].mText, "01");
    EXPECT_EQ(ao[2].mText, "02");
    EXPECT_EQ(ao[2].mY, 20 + 32);
}

TEST(LcdLayout, TheCountersFormatTheirNumbersAsTheGameDoes)
{
    EXPECT_EQ(LcdLayout::BrewMachineCounter(10, 20, 7).mText, "07");
    EXPECT_EQ(LcdLayout::GasCountDown(GameType::eAe, 10, 20, 125).mText, "02:05");
    // 30 frames a second, 1800 a minute
    EXPECT_EQ(LcdLayout::MeterCountdown(10, 20, 1800 + 30 * 5).mText, "1:05");
    // The meter's text is one right and five above the position the right edge is measured from
    const LcdLayout::Row meter = LcdLayout::MeterCountdown(10, 20, 0);
    EXPECT_EQ(meter.mX, 11);
    EXPECT_EQ(meter.mY, 15);
    EXPECT_EQ(meter.mMaxRenderWidth, 10 + LcdLayout::MeasureTextWidth(GameType::eAe, LcdLayout::Atlas(GameType::eAe), "0:00", false));
}

TEST(LcdMessages, TheTablesAreTheEnginesAndAnIdOutOfRangeGivesTheEmptyFirstOne)
{
    EXPECT_EQ(LcdMessages::Count(GameType::eAe), 101u);
    EXPECT_EQ(LcdMessages::Count(GameType::eAo), 90u);
    EXPECT_STREQ(LcdMessages::Get(GameType::eAe, 0), "");
    EXPECT_NE(std::string(LcdMessages::Get(GameType::eAe, 2)).find("Work! Do it!"), std::string::npos);
    EXPECT_NE(std::string(LcdMessages::Get(GameType::eAo, 5)).find("Venerate Authority."), std::string::npos);
    EXPECT_STREQ(LcdMessages::Get(GameType::eAe, 101), "");
    EXPECT_STREQ(LcdMessages::Get(GameType::eAo, 0xFFFFFFFFu), "");
    // Every message starts with the blanks the text scrolls in from
    EXPECT_EQ(std::string(LcdMessages::Get(GameType::eAe, 1)).substr(0, 31), std::string(31, ' '));
}

TEST(LcdMessages, AButtonCodeIsWrittenOutForAPreview)
{
    const std::string preview = LcdMessages::Preview(GameType::eAe, LcdMessages::Get(GameType::eAe, 49));
    EXPECT_NE(preview.find("press [Up]."), std::string::npos) << preview;
    EXPECT_EQ(LcdMessages::Preview(GameType::eAe, "a" kJump "b"), "a[Jump]b");
    EXPECT_EQ(LcdMessages::Preview(GameType::eAo, "a" kAO_Up "b"), "a[Up]b");
}
