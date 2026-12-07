#include "ShadowZoneColour.hpp"
#include <cstdlib>

ShadowZoneColour::Prepared ShadowZoneColour::Prepare(const Zone& zone)
{
    Prepared p;
    p.mMidX = static_cast<s16>(zone.mWidth / 2);
    p.mMidY = static_cast<s16>(zone.mHeight / 2);

    p.mCentreX = p.mMidX + zone.mLeft;
    p.mCentreY = p.mMidY + zone.mTop;

    p.mCentreMidX = static_cast<s16>(p.mMidX - 75);
    if (p.mCentreMidX < 0)
    {
        p.mCentreMidX = 0;
    }

    p.mCentreMidY = static_cast<s16>(p.mMidY - 75);
    if (p.mCentreMidY < 0)
    {
        p.mCentreMidY = 0;
    }

    p.mRed = FP_FromInteger(zone.mRed);
    p.mGreen = FP_FromInteger(zone.mGreen);
    p.mBlue = FP_FromInteger(zone.mBlue);

    p.mScale = zone.mScale;
    return p;
}

FP ShadowZoneColour::Amount(const Prepared& zone, s16 x, s16 y)
{
    const s32 deltaX = std::abs(x - zone.mCentreX);
    const s32 deltaY = std::abs(y - zone.mCentreY);

    if (deltaX > zone.mMidX || deltaY > zone.mMidY)
    {
        // Not in range
        return FP_FromInteger(0);
    }

    if (deltaX > zone.mCentreMidX)
    {
        // Partly in range
        const FP midXDistance = FP_FromInteger(zone.mMidX - zone.mCentreMidX);
        const FP value = midXDistance - FP_FromInteger(deltaX - zone.mCentreMidX);
        return value / midXDistance;
    }

    // Fully in range
    return FP_FromInteger(1);
}

bool ShadowZoneColour::Applies(const Prepared& zone, bool backgroundScale)
{
    if (zone.mScale == Scale::eBoth)
    {
        return true;
    }
    if (zone.mScale == Scale::eFull && !backgroundScale)
    {
        return true;
    }
    if (zone.mScale == Scale::eHalf && backgroundScale)
    {
        return true;
    }
    return false;
}

void ShadowZoneColour::Add(const Prepared& zone, s32 x, s32 y, bool backgroundScale, s16& r, s16& g, s16& b)
{
    if (!Applies(zone, backgroundScale))
    {
        return;
    }

    const FP amount = Amount(zone, static_cast<s16>(x), static_cast<s16>(y));

    r = FP_GetExponent(FP_FromInteger(r) + (zone.mRed * amount));
    b = FP_GetExponent(FP_FromInteger(b) + (zone.mBlue * amount));
    g = FP_GetExponent(FP_FromInteger(g) + (zone.mGreen * amount));
}

s16 ShadowZoneColour::LitWhite(s16 zoneValue)
{
    s16 r = static_cast<s16>(127 + zoneValue);
    s16 g = r;
    s16 b = r;
    Clamp(r, g, b);
    const s32 lit = static_cast<s32>(r) * 2; // 255 * colour / 127.5
    return static_cast<s16>(lit > 255 ? 255 : lit);
}

void ShadowZoneColour::Clamp(s16& r, s16& g, s16& b)
{
    if (r > 255)
    {
        r = 255;
    }
    if (r < 0)
    {
        r = 0;
    }
    if (g > 255)
    {
        g = 255;
    }
    if (g < 0)
    {
        g = 0;
    }
    if (b > 255)
    {
        b = 255;
    }
    if (b < 0)
    {
        b = 0;
    }
}

bool ShadowZoneColour::ObjectApplies(ReliveTypes type, bool isAe)
{
    switch (type)
    {
        // These classes call SetApplyShadowZoneColour(false) (the electric wall only in AE)
        case ReliveTypes::eMeatSack:
        case ReliveTypes::eRockSack:
        case ReliveTypes::eBoomMachine:
        case ReliveTypes::eBoomMachinePipe:
        case ReliveTypes::eStatusLight:
        case ReliveTypes::eLightEffect:
            return false;

        case ReliveTypes::eElectricWall:
            return !isAe;

        default:
            return true;
    }
}

void ShadowZoneColour::Calculate(const std::vector<Prepared>& zones, s32 x, s32 y, bool backgroundScale, s16& r, s16& g, s16& b)
{
    for (const Prepared& zone : zones)
    {
        Add(zone, x, y, backgroundScale, r, g, b);
    }
    Clamp(r, g, b);
}
