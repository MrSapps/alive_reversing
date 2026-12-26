#pragma once

#include "pch_shared.h"
#include "FixedPoint.hpp"
#include "../AliveLibAE/PsxRender.hpp"
#include "Font.hpp"

class ResourceManager;

// 368*40/23 =640
// This seems to convert from PSX coordinate space to PC coordinate space
// anywhere you see this calc replace it with this function
template <typename T>
inline T PsxToPCX(T x, s32 addToX = 0)
{
    return static_cast<T>(((40 * x) + static_cast<T>(addToX)) / 23);
}

inline FP PsxToPCX(FP x, FP addToX = FP_FromInteger(0))
{
    return ((FP_FromInteger(40) * x) + addToX) / FP_FromInteger(23);
}

// 640 * 23 / 40 =  368
template <typename T>
inline T PCToPsxX(T x, s32 addX = 0)
{
    return (((x) *23 + static_cast<T>(addX)) / 40);
}

class PSX_Display_Buffer final
{
public:
    OrderingTable mOrderingTable;
};

class DebugFont final
{
public:
    void DebugFont_Flush();
    s32 DebugFont_Printf(s32 idx, const char_type* formatStr, ...) RELIVE_PRINTF_FMT(3, 4);
    s32 DebugFont_Init(ResourceManager& resMan);

    void PSX_DrawDebugTextBuffers(OrderingTable& ot);
private:
    FontContext mDebugFontContext;
    AliveFont mDebugFont;
    char_type mDebugFontTmpBuffer[600] = {};
    s32 mDebugTextIdx = 0;
};

class PsxDisplay final
{
public:
    void Init(ResourceManager& resMan);
    void PutCurrentDispEnv();
    void RenderOrderingTable();

    // Frames run as usual but nothing is drawn or shown, and no time is waited for: what a bot or a test that only
    // wants the game's state uses to run fast. The objects still fill the ordering table, so they behave the same.
    bool mSkipDraw = false;
    // (automation "render 0": the objects' VRender isn't called at all, for runs nobody watches; their CantKill is still set)
    bool mSkipRender = false;
    // The frames are a try of the bot's look-ahead: the world is put back after it, and what is only seen or heard of it is left out (the automation says so each turn)
    bool mTrying = false;

	s16 mWidth = 0;
	s16 mHeight = 0;
    PSX_Display_Buffer mDrawEnv = {};
    DebugFont mDebugFont;
};



extern PsxDisplay gPsxDisplay;
extern bool gCommandLine_NoFrameSkip;
extern bool gDisplayRenderFrame;

