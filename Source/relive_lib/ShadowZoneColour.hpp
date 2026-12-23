#pragma once

#include "Types.hpp"
#include "FixedPoint.hpp"
#include "ObjectTypes.hpp"
#include <vector>

// What a shadow zone does to the colour of an object inside it (GameObjects/ShadowZone.cpp): the zone's centre and the width of its soft edge from its rectangle, how much of its colour an object at a
// place gets (all of it near the centre, fading to nothing at the rectangle's edge), which zones apply to an object of which scale, and the clamped sum. The game's ShadowZone and its colour step call
// these, and the editor calls them to draw the sprites inside a zone with the colour the game gives them. Qt-free, no state, the game's fixed point arithmetic.
class ShadowZoneColour final
{
public:
    // relive::Path_ShadowZone::Scale
    enum class Scale : s32
    {
        eBoth = 0,
        eHalf = 1,
        eFull = 2,
    };

    struct Zone final
    {
        // The rectangle: the left and top, and the width and height
        s32 mLeft = 0;
        s32 mTop = 0;
        s32 mWidth = 0;
        s32 mHeight = 0;
        s16 mRed = 0;
        s16 mGreen = 0;
        s16 mBlue = 0;
        Scale mScale = Scale::eFull;
    };

    // What the zone's constructor works out from it
    struct Prepared final
    {
        s32 mCentreX = 0;
        s32 mCentreY = 0;
        s16 mCentreMidX = 0;
        s16 mCentreMidY = 0;
        s16 mMidX = 0;
        s16 mMidY = 0;
        FP mRed = {};
        FP mGreen = {};
        FP mBlue = {};
        Scale mScale = Scale::eFull;
    };

    static Prepared Prepare(const Zone& zone);

    // How much of the zone's colour an object at (x, y) gets: 0 outside, 1 within 75 of the centre (less if the zone is small), fading linearly to 0 at the edge
    static FP Amount(const Prepared& zone, s16 x, s16 y);

    // Whether the zone applies to an object of a scale (backgroundScale: the object is a half scale one, Scale::Bg)
    static bool Applies(const Prepared& zone, bool backgroundScale);

    // Adds the zone's colour to r, g, b if it applies to the object at (x, y)
    static void Add(const Prepared& zone, s32 x, s32 y, bool backgroundScale, s16& r, s16& g, s16& b);

    // The colour an object at (x, y) is drawn with, from the colour it starts with: every zone of the list added, then clamped (what the game's ShadowZones_Calculate_Colour does over the zones that exist)
    static void Calculate(const std::vector<Prepared>& zones, s32 x, s32 y, bool backgroundScale, s16& r, s16& g, s16& b);

    // Whether the object a type makes takes the zones' colour at all (BaseAnimatedWithPhysicsGameObject's mApplyShadowZoneColour: true unless the class turns it off)
    static bool ObjectApplies(ReliveTypes type, bool isAe);

    // 0 to 255
    // What a zone's colour numbers are: signed amounts added to the object's own colour (127 on each channel when the level does not tint it), scaled by how far inside the zone the object is, then clamped
    // to 0..255 (Add, Clamp). The renderer then multiplies the sprite by colour / 127.5 (so 127 leaves it alone). LitWhite is the colour a white sprite in the middle of the zone is drawn with.
    static s16 LitWhite(s16 zoneValue);
    static void Clamp(s16& r, s16& g, s16& b);
};
