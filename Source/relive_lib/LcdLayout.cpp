#include "LcdLayout.hpp"
#include "FontResources.hpp"
#include "Layer.hpp"
#include <cstdio>
#include <cstring>

// PC (640 wide) pixels from PSX (368 wide): the same as PsxToPCX in PsxDisplay.hpp, which is not included for its renderer
template <typename T>
static T ToPC(T x, s32 addToX = 0)
{
    return static_cast<T>(((40 * x) + static_cast<T>(addToX)) / 23);
}

static s32 WorldToScreen(GameType game, s32 x)
{
    return game == GameType::eAo ? ToPC<s32>(x, 11) : static_cast<s32>(x / 0.575);
}

static s32 ScreenToWorld(GameType game, s32 x)
{
    return game == GameType::eAo ? (((x) *23 + 20) / 40) : static_cast<s32>(x * 0.575);
}

const Font_AtlasEntry* LcdLayout::Atlas(GameType game)
{
    return game == GameType::eAe ? sLcdFontAtlas : AO::sLcdFontAtlas;
}

s32 LcdLayout::MeasureTextWidth(GameType game, const Font_AtlasEntry* atlas, const char_type* text, bool screenSpace)
{
    s32 result = 0;
    for (u32 i = 0; i < strlen(text); i++)
    {
        const s8 c = text[i];
        s32 charIndex = 0;
        if (c <= 32 || static_cast<u8>(c) > 175)
        {
            if (c < 7 || c > 31)
            {
                result += atlas[1].mWidth;
                continue;
            }
            charIndex = c + 137;
        }
        else
        {
            charIndex = c - 31;
        }
        result += atlas[0].mWidth;
        result += atlas[charIndex].mWidth;
    }

    if (!screenSpace)
    {
        if (game == GameType::eAo)
        {
            result -= atlas[0].mWidth;
        }
        result = ScreenToWorld(game, result);
    }
    return result;
}

s32 LcdLayout::MeasureCharacterWidth(GameType game, const Font_AtlasEntry* atlas, char_type character, bool screenSpace)
{
    s32 charIndex = 0;
    if (character <= 32)
    {
        if (character < (game == GameType::eAo ? 8 : 7) || character > 31)
        {
            return atlas[1].mWidth;
        }
        charIndex = character + (game == GameType::eAo ? 84 : 137);
    }
    else
    {
        charIndex = character - 31;
    }
    s32 result = atlas[charIndex].mWidth;
    if (!screenSpace)
    {
        result = static_cast<s32>(result * 0.575);
    }
    return result;
}

std::vector<LcdLayout::Glyph> LcdLayout::LayoutString(GameType game, const Font_AtlasEntry* atlas, const char_type* text, s32 x, s16 y, FP scale, s32 maxRenderWidth, bool screenSpace, s32 maxGlyphs, bool* pTruncated)
{
    std::vector<Glyph> glyphs;
    if (pTruncated)
    {
        *pTruncated = false;
    }
    if (!screenSpace)
    {
        x = WorldToScreen(game, x);
    }

    const s32 maxRenderX = WorldToScreen(game, maxRenderWidth);
    s16 offsetX = static_cast<s16>(x);
    s32 charInfoIndex = 0;

    for (u32 i = 0; i < strlen(text); i++)
    {
        if (offsetX >= maxRenderX)
        {
            break;
        }

        if (static_cast<s32>(glyphs.size()) >= maxGlyphs)
        {
            if (pTruncated)
            {
                *pTruncated = true;
            }
            break;
        }

        const u8 c = text[i];
        if (c <= 32 || c > 175)
        {
            if (c < (game == GameType::eAo ? 8 : 7) || c > 31)
            {
                if (game == GameType::eAo)
                {
                    offsetX += atlas[0].mWidth;
                }
                offsetX += atlas[1].mWidth;
                continue;
            }
            charInfoIndex = c + (game == GameType::eAo ? 84 : 137);
        }
        else
        {
            charInfoIndex = c - 31;
        }

        const Font_AtlasEntry* atlasEntry = &atlas[charInfoIndex];
        const s8 charWidth = atlasEntry->mWidth;
        const auto charHeight = atlasEntry->mHeight;

        Glyph glyph;
        glyph.mCharWidth = charWidth;
        glyph.mCharHeight = charHeight;
        glyph.mU = static_cast<s8>(atlasEntry->x);
        glyph.mV = static_cast<s8>(atlasEntry->mY);
        glyph.mWidth = static_cast<s16>(charWidth * FP_GetDouble(scale));
        glyph.mHeight = static_cast<s16>(charHeight * FP_GetDouble(scale));
        glyph.mX = offsetX;
        glyph.mY = y;
        glyphs.push_back(glyph);

        offsetX += glyph.mWidth + static_cast<s32>(atlas[0].mWidth * FP_GetDouble(scale));
    }
    return glyphs;
}

LcdLayout::ScreenLayout LcdLayout::Screen(GameType game, s32 tlvLeft, s32 tlvTop, s32 tlvRight, s32 tlvBottom, FP camX, FP camY, s32 camXOff, s32 camYOff, s32 offsetX, s32 psxHeight, bool flickerOn)
{
    ScreenLayout layout;
    layout.mFlicker = flickerOn ? 40 : 0;
    if (game == GameType::eAe)
    {
        const s32 screenX = tlvLeft - FP_GetExponent(camX);
        const s32 screenY = ((tlvTop + tlvBottom) / 2) - FP_GetExponent(camY) - 7;
        const s32 screenXWorld = ToPC<s32>(screenX);
        const s32 maxWidth = tlvRight - FP_GetExponent(camX);
        layout.mScreenX = screenX;
        layout.mClipAll = {0, 0, 640, 240};
        layout.mTextX = static_cast<s16>(screenXWorld - offsetX);
        layout.mTextY = static_cast<s16>(screenY);
        layout.mMaxRenderWidth = maxWidth;
        layout.mClipWindow = {static_cast<s16>(screenXWorld), static_cast<s16>(screenY - 12), static_cast<s16>(ToPC<s32>(maxWidth - screenX)), 48};
        layout.mLayer = static_cast<s32>(Layer::eLayer_RopeWebDrillMeatSaw_24);
    }
    else
    {
        const s32 screenX = tlvLeft - FP_GetExponent(camX - FP_FromInteger(camXOff));
        const s32 screenY = (tlvTop + tlvBottom) / 2 - FP_GetExponent(camY - FP_FromInteger(camYOff)) - 7;
        const s32 maxWidth = FP_GetExponent(FP_FromInteger(camXOff + tlvRight) - camX);
        layout.mScreenX = screenX;
        layout.mClipAll = {0, 0, 640, static_cast<s16>(psxHeight)};
        layout.mTextX = static_cast<s16>(ToPC<s32>(screenX, 11) - offsetX);
        layout.mTextY = static_cast<s16>(screenY);
        layout.mMaxRenderWidth = maxWidth;
        layout.mClipWindow = {static_cast<s16>(ToPC<s32>(screenX, 11)), static_cast<s16>(screenY - 12), static_cast<s16>(ToPC<s32>(maxWidth - screenX, 51)), 48};
        layout.mLayer = static_cast<s32>(Layer::eLayer_BeforeWell_22);
    }
    return layout;
}

static LcdLayout::Row MakeRow(GameType game, const char_type* text, s32 x, s32 y, s32 stopAdd)
{
    LcdLayout::Row row;
    row.mText = text;
    // The width, measured in world space as the game's AliveFont does before it draws
    const s32 width = LcdLayout::MeasureTextWidth(game, LcdLayout::Atlas(game), text, false);
    row.mX = x;
    row.mY = y;
    row.mMaxRenderWidth = stopAdd + width;
    return row;
}

std::vector<LcdLayout::Row> LcdLayout::StatusBoardAe(s32 xPos, s32 yPos, s32 mudsInLevel, s32 mudsLeftInArea, s32 rescued, s32 killed)
{
    const s32 numbers[4] = {mudsInLevel, mudsLeftInArea, rescued, killed};
    std::vector<Row> rows;
    for (s32 i = 0; i < 4; i++)
    {
        char_type text[12] = {};
        snprintf(text, sizeof(text), "%3d", numbers[i]);
        const s32 width = MeasureTextWidth(GameType::eAe, Atlas(GameType::eAe), text, false);
        Row row;
        row.mText = text;
        row.mX = xPos - width + 33;
        row.mY = yPos + 16 * i;
        row.mMaxRenderWidth = xPos + width;
        rows.push_back(row);
    }
    return rows;
}

std::vector<LcdLayout::Row> LcdLayout::StatusBoardAo(s32 xPos, s32 yPos, s32 mudsLeft, s32 killed, s32 rescued)
{
    const s32 numbers[3] = {mudsLeft, killed, rescued};
    std::vector<Row> rows;
    for (s32 i = 0; i < 3; i++)
    {
        char_type text[12] = {};
        snprintf(text, sizeof(text), "%02d", numbers[i]);
        const s32 width = static_cast<s16>(MeasureTextWidth(GameType::eAo, Atlas(GameType::eAo), text, false));
        Row row;
        row.mText = text;
        row.mX = xPos - width + 22;
        row.mY = yPos + 16 * i;
        row.mMaxRenderWidth = width + xPos;
        rows.push_back(row);
    }
    return rows;
}

LcdLayout::Row LcdLayout::BrewMachineCounter(s32 textX, s32 textY, s32 remaining)
{
    char_type text[12] = {};
    snprintf(text, sizeof(text), "%02d", remaining);
    return MakeRow(GameType::eAe, text, textX, textY, textX);
}

LcdLayout::Row LcdLayout::GasCountDown(GameType game, s32 x, s32 y, s32 secondsLeft)
{
    char_type text[128] = {};
    snprintf(text, sizeof(text), "%02d:%02d", secondsLeft / 60, secondsLeft % 60);
    return MakeRow(game, text, x, y, x);
}

LcdLayout::Row LcdLayout::MeterCountdown(s32 textX, s32 textY, u32 timerFrames)
{
    char_type text[12] = {};
    snprintf(text, sizeof(text), "%01d:%02d", timerFrames / 1800u, timerFrames / 30u % 60);
    Row row = MakeRow(GameType::eAe, text, textX + 1, textY - 5, textX);
    return row;
}

s16 LcdLayout::RowFlicker(bool flickerOn)
{
    return flickerOn ? 50 : 0;
}

std::vector<LcdLayout::Glyph> LcdLayout::ScreenGlyphs(GameType game, const ScreenLayout& layout, const char_type* text)
{
    // The message starts with blanks (it scrolls in): the glyphs of what shows from its first word, at the left of the window
    while (*text == ' ')
    {
        text++;
    }
    return LayoutString(game, Atlas(game), text, ToPC<s32>(layout.mScreenX, game == GameType::eAo ? 11 : 0), layout.mTextY, FP_FromInteger(1), layout.mMaxRenderWidth, true, 60, nullptr);
}
