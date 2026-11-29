#pragma once

#include "Types.hpp"

// The colourful meter (AE, ColourfulMeter.cpp): the gauge of coloured bars and what it starts with, as pure functions the game object calls and the editor calls to show the same. Qt-free,
// no state. Coordinates are what the primitives take (PC pixels, 640 wide), as LcdLayout's.
class MeterLayout final
{
public:
    // The gauge is made of this many bars (the last one is not drawn: a bar is drawn between two points of the table)
    static constexpr s32 kBarsXCount = 20;

    // One bar, a Gouraud quad from sMeterBarsInfo: its four corners and the colour of each
    struct Bar final
    {
        s16 mX[4] = {};
        s16 mY[4] = {};
        u8 mR[4] = {};
        u8 mG[4] = {};
        u8 mB[4] = {};
    };
    // Bar index (0 to kBarsXCount - 2). tlvX / tlvY: the TLV's top left; screenXOff / screenYOff: the camera's position plus 4 (what the game takes the bars off by; with the camera at 0, 4 is what puts them
    // where the TLV is in the world)
    static Bar BarAt(s32 index, s32 tlvX, s32 tlvY, s32 screenXOff, s32 screenYOff);

    // How many bars one meter of a group of `numberOfMeterBars` meters fills when its switch comes on (the gauge has kBarsXCount of them for the whole group)
    static s32 BarsPerMeter(s32 numberOfMeterBars);

    // How many bars are drawn when the meter is made: a start-filled meter is full unless its switch is already on (then empty); the others have as many as the meters that are already on fill
    static s32 InitialBars(bool startFilled, bool switchOnAtStart, s32 barsPerMeter, s32 metersOn);

    // Whether the meter can ever show the mines alarm's countdown: a start-filled meter clears it every frame (ColourfulMeter::VUpdate), only the others show it, and only when all the meters of the group are on
    static bool CanShowCountdown(bool startFilled);
};
