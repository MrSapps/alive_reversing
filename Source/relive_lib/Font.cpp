#include "stdafx.h"
#include "Font.hpp"
#include "LcdLayout.hpp"
#include "SpriteMask.hpp"
#include "../relive_lib/Function.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/FatalError.hpp"
#include "../relive_lib/GameType.hpp"
#include "../relive_lib/Primitives.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../relive_lib/BaseMap.hpp"
#include "../relive_lib/data_conversion/AnimationConverter.hpp"
#include "FontResources.hpp"

bool gDisableFontFlicker = false;
bool gFontDrawScreenSpace = false;

AliveFont::AliveFont()
{
}

void AliveFont::Load(s32 maxCharLength, const PalResource& pal, FontContext* fontContext)
{
    if (mLoaded)
    {
        ALIVE_FATAL("AliveFont mFntPolyArray leaked");
    }

    mFontContext = fontContext;
    mFontContext->UseFontSheet(pal);
    mPolyCount = maxCharLength;
    mFntPolyArray = relive_new Poly_FT4[maxCharLength];
    mLoaded = true;
}

AliveFont::~AliveFont()
{
    relive_delete[] mFntPolyArray;
}

static s32 WorldSpaceToScreenSpace(s32 x)
{
    return GetGameType() == GameType::eAo ? PsxToPCX(x, 11) : static_cast<s32>(x / 0.575);
}

s32 AliveFont::DrawString(OrderingTable& ot, const char_type* text, s32 x, s16 y, relive::TBlendModes blendMode, s32 bSemiTrans, s32 disableBlending, Layer layer, u8 r, u8 g, u8 b, s32 polyOffset, FP scale, s32 maxRenderWidth, s16 colorRandomRange)
{
    // mFntPolyArray is a single fixed-size array (see Load()) shared across every DrawString() call in a frame via the caller-accumulated polyOffset - writing past its
    // end would write past the end of the heap allocation entirely, silently corrupting whatever object happens to sit right after it, which can then misrender (or
    // worse, get misread as a wholly different primitive type) far away from this call site. So the layout stops at the capacity that is left.
    bool truncated = false;
    const std::vector<LcdLayout::Glyph> glyphs = LcdLayout::LayoutString(GetGameType(), mFontContext->mAtlasArray, text, x, y, scale, maxRenderWidth, gFontDrawScreenSpace, mPolyCount - polyOffset, &truncated);
    if (truncated)
    {
        LOG_WARNING("AliveFont::DrawString ran out of poly capacity (%d) partway through '%s' - truncating", mPolyCount, text);
    }

    s32 characterRenderCount = 0;
    auto poly = &mFntPolyArray[polyOffset];
    for (const LcdLayout::Glyph& glyph : glyphs)
    {
        poly->SetSemiTransparent(bSemiTrans);
        poly->SetShadeTex(disableBlending);

        poly->SetRGB0(
            static_cast<u8>(r + Math_RandomRange(-colorRandomRange, colorRandomRange)),
            static_cast<u8>(g + Math_RandomRange(-colorRandomRange, colorRandomRange)),
            static_cast<u8>(b + Math_RandomRange(-colorRandomRange, colorRandomRange)));

        // P0
        poly->SetXY0(glyph.mX, glyph.mY);
        poly->SetUV0(glyph.mU, glyph.mV);

        // P1
        poly->SetXY1(glyph.mX + glyph.mWidth, glyph.mY);
        poly->SetUV1(glyph.mU + glyph.mCharWidth, glyph.mV);

        // P2
        poly->SetXY2(glyph.mX, glyph.mY + glyph.mHeight);
        poly->SetUV2(glyph.mU, glyph.mV + glyph.mCharHeight);

        // P3
        poly->SetXY3(glyph.mX + glyph.mWidth, glyph.mY + glyph.mHeight);
        poly->SetUV3(glyph.mU + glyph.mCharWidth, glyph.mV + glyph.mCharHeight);

        poly->SetBlendMode(blendMode);

        poly->mFont = mFontContext;

        ot.Add(layer, poly);

        ++characterRenderCount;
        poly++;
    }

    return polyOffset + characterRenderCount;
}

s32 AliveFont::MeasureTextWidth(const char_type* text)
{
    return LcdLayout::MeasureTextWidth(GetGameType(), mFontContext->mAtlasArray, text, gFontDrawScreenSpace);
}

// Measures the width of a string with scale applied.
s32 AliveFont::MeasureScaledTextWidth(const char_type* text, FP scale)
{
    const FP width = FP_FromInteger(MeasureTextWidth(text));
    return FP_GetExponent((width * scale) + FP_FromDouble(0.5));
}

// Measures the width of a single character.
s32 AliveFont::MeasureCharacterWidth(char_type character)
{
    return LcdLayout::MeasureCharacterWidth(GetGameType(), mFontContext->mAtlasArray, character, gFontDrawScreenSpace);
}

// Wasn't too sure what to call this. Returns the s8 offset of where the text is cut off. (left and right region)
const char_type* AliveFont::SliceText(const char_type* text, s32 left, FP scale, s32 right)
{
    s32 xOff = 0;
    s32 rightWorldSpace;
    if (GetGameType() == GameType::eAo)
    {
        rightWorldSpace = PsxToPCX(left, 11);
    }
    else
    {
        rightWorldSpace = static_cast<s32>(right * 0.575);
    }

    if (gFontDrawScreenSpace)
    {
        xOff = left;
    }
    else
    {
        xOff = WorldSpaceToScreenSpace(left);
    }

    for (const char_type* strPtr = text; *strPtr; strPtr++)
    {
        s32 atlasIdx = 0;
        char_type character = *strPtr;
        if (xOff >= rightWorldSpace)
        {
            break;
        }

        if (character <= 32 || character > 122)
        {
            if (character < (GetGameType() == GameType::eAo ? 8 : 7)  || character > 31)
            {
                xOff += mFontContext->mAtlasArray[1].mWidth;
                continue;
            }
            atlasIdx = character + (GetGameType() == GameType::eAo ? 84 : 137) ;
        }
        else
        {
            atlasIdx = character - 31;
        }

        xOff += static_cast<s32>(mFontContext->mAtlasArray[atlasIdx].mWidth * FP_GetDouble(scale)) + mFontContext->mAtlasArray->mWidth;
    }

    return text;
}

void FontContext::UseFontSheet(const PalResource& pal)
{
    if (pal.mFontSheet)
    {
        // The font in the palette's colours
        mFntResource.mPngPtr = pal.mFontSheet;
        mFntResource.mUniqueId = pal.mFontSheetId;
    }
}

void FontContext::LoadFontType(FontType resourceID, ResourceManager& resMan)
{
    if (resourceID == FontType::Debug)
    {
        mAtlasArray = sDebugFontAtlas;

        mFntResource.mId = resourceID;
        mFntResource.mPngPtr = std::make_shared<PngData>();

        // The font in its own palette
        auto fontFile = reinterpret_cast<File_Font*>(sDebugFont);
        RGBA32 colours[16] = {};
        for (s32 i = 0; i < fontFile->mPaletteSize && i < 16; i++)
        {
            colours[i] = RGBConversion::RGBA555ToTrueColour(fontFile->mPalette[i]);
        }

        mFntResource.mPngPtr->mWidth = fontFile->mWidth;
        mFntResource.mPngPtr->mHeight = fontFile->mHeight;
        mFntResource.mPngPtr->mRgba.resize(static_cast<std::size_t>(fontFile->mWidth) * fontFile->mHeight * 4);

        // Expand 4bit to 8bit
        std::size_t src = 0;
        for (std::size_t dst = 0; dst < static_cast<std::size_t>(fontFile->mWidth) * fontFile->mHeight; dst += 2)
        {
            memcpy(&mFntResource.mPngPtr->mRgba[dst * 4], &colours[fontFile->mPixelBuffer[src] & 0xF], 4);
            memcpy(&mFntResource.mPngPtr->mRgba[(dst + 1) * 4], &colours[(fontFile->mPixelBuffer[src++] & 0xF0) >> 4], 4);
        }

        return;
    }


    FontResource fontRes = resMan.LoadFont(resourceID);
    mFntResource = fontRes;

    // TODO: Will get moved to a json file in FontResource
    // which will remove the need for GetGameType() in here also
    switch (resourceID)
    {
        case FontType::PauseMenu:
            mAtlasArray = GetGameType() == GameType::eAe ? sPauseMenuFontAtlas : AO::sPauseMenuFontAtlas;
            break;
        case FontType::LcdFont:
            mAtlasArray = GetGameType() == GameType::eAe ? sLcdFontAtlas : AO::sLcdFontAtlas;
            break;
        default:
            ALIVE_FATAL("Unknown font resource ID !!!");
            break;
    }
}



