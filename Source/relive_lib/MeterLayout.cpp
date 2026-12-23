#include "MeterLayout.hpp"
#include "PsxDisplay.hpp"

// The points the bars run along (x, y), from AliveLibAE/ColourfulMeter.cpp
static const s16 sMeterBarsInfo[MeterLayout::kBarsXCount][2] = {
    {0, 9},
    {2, 7},
    {4, 5},
    {6, 4},
    {8, 3},
    {10, 2},
    {13, 1},
    {15, 1},
    {17, 0},
    {20, 0},
    {22, 0},
    {25, 0},
    {27, 1},
    {29, 1},
    {32, 2},
    {34, 3},
    {36, 4},
    {38, 5},
    {40, 7},
    {42, 9},
};

MeterLayout::Bar MeterLayout::BarAt(s32 index, s32 tlvX, s32 tlvY, s32 screenXOff, s32 screenYOff)
{
    Bar bar;
    const s16 x0 = static_cast<s16>(tlvX + sMeterBarsInfo[index][0] - screenXOff);
    const s16 y0 = static_cast<s16>(sMeterBarsInfo[index][1] - screenYOff + tlvY - 20);

    const s16 x1 = static_cast<s16>(tlvX + ((index + 1) * 2) - screenXOff);
    const s16 y1 = static_cast<s16>(tlvY - screenYOff - 5);

    const s16 x2 = static_cast<s16>(tlvX + sMeterBarsInfo[index + 1][0] - screenXOff);
    const s16 y2 = static_cast<s16>(sMeterBarsInfo[index + 1][1] - screenYOff + tlvY - 20);

    bar.mX[0] = static_cast<s16>(PsxToPCX(x0));
    bar.mY[0] = y0;
    bar.mX[1] = static_cast<s16>(PsxToPCX(x1));
    bar.mY[1] = y1;
    bar.mX[2] = static_cast<s16>(PsxToPCX(x2));
    bar.mY[2] = y2;
    bar.mX[3] = static_cast<s16>(PsxToPCX(static_cast<s16>(x1 + 2)));
    bar.mY[3] = y1;

    if ((index + 1) >= (kBarsXCount / 2) + 1)
    {
        // The first half is green to yellow...
        bar.mR[0] = bar.mR[1] = bar.mR[2] = bar.mR[3] = 127;
        bar.mG[0] = bar.mG[1] = static_cast<u8>(240 - 12 * index);
        bar.mG[2] = bar.mG[3] = static_cast<u8>(228 - 12 * index);
    }
    else
    {
        bar.mR[0] = bar.mR[1] = static_cast<u8>(12 * index);
        bar.mR[2] = bar.mR[3] = static_cast<u8>(12 * (index + 1));
        bar.mG[0] = bar.mG[1] = bar.mG[2] = bar.mG[3] = 127;
    }
    return bar;
}

s32 MeterLayout::BarsPerMeter(s32 numberOfMeterBars)
{
    s32 barCount = kBarsXCount / numberOfMeterBars + 1;
    if (numberOfMeterBars == 4)
    {
        barCount = 5;
    }
    else if (numberOfMeterBars == 5)
    {
        barCount = 4;
    }
    return barCount;
}

s32 MeterLayout::InitialBars(bool startFilled, bool switchOnAtStart, s32 barsPerMeter, s32 metersOn)
{
    if (startFilled)
    {
        return switchOnAtStart ? 0 : kBarsXCount;
    }
    return barsPerMeter * metersOn;
}

bool MeterLayout::CanShowCountdown(bool startFilled)
{
    return !startFilled;
}
