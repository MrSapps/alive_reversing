#pragma once

#include "Types.hpp"
#include "FixedPoint.hpp"
#include "GameType.hpp"
#include "FontAtlas.hpp"
#include <string>
#include <vector>

// The layout of the LCD font text the game objects draw (the scrolling LCD screens, the LCD status boards, the gas countdown, the brew machine's counter and the
// colourful meter's countdown), as pure functions: the TLV's fields, the camera, the content and the font's atlas in, glyph positions, clip rectangles and the rest of what is
// drawn out. The game objects call these and put the result in their primitives; the editor calls the same to show what an object would show. Static members only, no state.
//
// Coordinates are what the primitives take: the game draws the font in PC (640 wide) space; "world" in a name means PSX world space (368 wide), which the rows' x and
// maxRenderWidth are in unless a function says otherwise (see MeasureTextWidth's screenSpace).
class LcdLayout final
{
public:
    // The font of a game: the atlas (glyph sizes and where each is on the font sheet, lcd_font.png) in the order the game's character codes index it
    static const Font_AtlasEntry* Atlas(GameType game);

    // The font's metrics, as AliveFont's. screenSpace: the answer is in PC pixels (what the LCD screens use); otherwise it is converted to world space.
    static s32 MeasureTextWidth(GameType game, const Font_AtlasEntry* atlas, const char_type* text, bool screenSpace);
    static s32 MeasureCharacterWidth(GameType game, const Font_AtlasEntry* atlas, char_type character, bool screenSpace);

    // One glyph of a drawn string: where it goes (PC pixels), and which part of the font sheet it shows
    struct Glyph final
    {
        s16 mX = 0;
        s16 mY = 0;
        s16 mWidth = 0;  // scaled
        s16 mHeight = 0; // scaled
        s32 mCharWidth = 0; // in the sheet
        s32 mCharHeight = 0;
        s32 mU = 0;
        s32 mV = 0;
    };

    // The glyphs AliveFont::DrawString draws for a string: x is in world space unless screenSpace, maxRenderWidth is the world space x where drawing stops. At most
    // maxGlyphs are made (*pTruncated says if it stopped for that). Blanks and characters with no glyph move on without making one.
    static std::vector<Glyph> LayoutString(GameType game, const Font_AtlasEntry* atlas, const char_type* text, s32 x, s16 y, FP scale, s32 maxRenderWidth, bool screenSpace, s32 maxGlyphs, bool* pTruncated);

    // A rectangle of the screen in PC pixels
    struct ClipRect final
    {
        s16 mX = 0;
        s16 mY = 0;
        s16 mWidth = 0;
        s16 mHeight = 0;
    };

    // How a scrolling LCD screen draws its message (AE: AliveLibAE/LCDScreen.cpp VRender, AO: AliveLibAO/LCDScreen.cpp VRender). The text is drawn with
    // LayoutString(screenSpace = true) at (mTextX, mTextY) up to mMaxRenderWidth, between the two clip rectangles: the first (the whole screen) is added to the ordering
    // table before the glyphs and the second (the window the text shows in, which is the TLV's width) after them.
    struct ScreenLayout final
    {
        s32 mScreenX = 0;       // the TLV's left in camera space, world
        s32 mTextX = 0;         // PC pixels, offsetX taken off
        s16 mTextY = 0;
        s32 mMaxRenderWidth = 0; // world
        ClipRect mClipAll;
        ClipRect mClipWindow;
        u8 mRed = 127;
        u8 mGreen = 127;
        u8 mBlue = 127;
        // The random range of the colour of each glyph (it flickers), 0 if the flicker is off
        s16 mFlicker = 40;
        // AE draws it in layer 24 (RopeWebDrillMeatSaw), AO in 22 (BeforeWell)
        s32 mLayer = 0;
    };
    // tlvLeft..tlvBottom: the TLV's rectangle; camX, camY: the camera's position (AO: also its offset into the grid, camXOff, camYOff); offsetX: how far the message has
    // scrolled, in PC pixels (it counts up 3 a frame and wraps at the width of the first character); psxHeight: the height of the screen (AO's first clip rectangle)
    static ScreenLayout Screen(GameType game, s32 tlvLeft, s32 tlvTop, s32 tlvRight, s32 tlvBottom, FP camX, FP camY, s32 camXOff, s32 camYOff, s32 offsetX, s32 psxHeight, bool flickerOn);

    // A row of digits or time a counter draws: the text, where it starts (world space, camera relative) and where it stops
    struct Row final
    {
        std::string mText;
        s32 mX = 0;
        s32 mY = 0;
        s32 mMaxRenderWidth = 0;
    };

    // The LCD status board (AE: the muds in the level, in this area, rescued and killed, "%3d" each, drawn in that order; AO: the muds left, killed and rescued, "%02d")
    // from where the board is in camera space (mXPos, mYPos = the TLV's left and top less the camera). The numbers are what the game counts at run time; the editor
    // has none and can show any.
    static std::vector<Row> StatusBoardAe(s32 xPos, s32 yPos, s32 mudsInLevel, s32 mudsLeftInArea, s32 rescued, s32 killed);
    static std::vector<Row> StatusBoardAo(s32 xPos, s32 yPos, s32 mudsLeft, s32 killed, s32 rescued);

    // The single counters (x, y = the TLV's left and top less the camera, plus the object's own offset: see each)
    // BrewMachine (AE): "%02d" bottles left at the TLV's left + 5 and top + 10
    static Row BrewMachineCounter(s32 textX, s32 textY, s32 remaining);
    // GasCountDown (AE and AO): "%02d:%02d" from seconds, at the TLV's left and top
    static Row GasCountDown(GameType game, s32 x, s32 y, s32 secondsLeft);
    // The TLV's time is in FRAMES (30 a second): GasCountDown's constructor shows timer / 30 seconds at the start. 900 is 00:30, not 15:00
    static s32 GasSecondsFromTimer(s32 timerFrames)
    {
        return timerFrames / 30;
    }
    // ColourfulMeter (AE): "%01d:%02d" from the explosion timer in frames (30 a second), one right and five above its text position
    static Row MeterCountdown(s32 textX, s32 textY, u32 timerFrames);

    // The flicker the rows are drawn with: 50 (0 with it off), the LCD screens' is in ScreenLayout
    static s16 RowFlicker(bool flickerOn);

    // The text a screen shows for a message string, from the first character: the glyphs of the first window's width, for showing the message in the editor
    static std::vector<Glyph> ScreenGlyphs(GameType game, const ScreenLayout& layout, const char_type* text);
};
