#pragma once

#include "../../Types.hpp"

namespace Bot {

// How a game lays its screens and its cells out in the world. Oddysee's screens are 1024x480 apart and show a window of that
// only: the rest is a void he is put across. Exoddus' screens touch. Each game's side gives its own (GameSide::Rules); the
// values here are Oddysee's, which the map's tests are written for.
struct ScreenGrid final
{
    // The first and the last cell of a screen, from the screen's left edge, at full and at half scale
    s32 mFirstCellX = 240;
    s32 mLastCellX = 615;
    s32 mFirstCellXHalf = 245;
    s32 mLastCellXHalf = 622;
    // Where the cells lie in a screen: a full cell every 25 from mCellsAt, a half one every 13 from mCellsAtHalf
    s32 mCellsAt = 15;
    s32 mCellsAtHalf = 11;
    // What of a screen is shown: past it he is on the next one
    s32 mShownFrom = 256;
    s32 mShownTo = 624;
    s32 mTopY = 120;
    s32 mBottomY = 360;
    // A screen in world pixels, for the void between two (NavInput::mCamW and mCamH tell which camera a point is in)
    s32 mW = 1024;
    s32 mH = 480;
};

} // namespace Bot
