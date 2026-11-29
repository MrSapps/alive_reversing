#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_PullRingRope;
    struct Path_SecurityDoor;
    struct Path_GlukkonSwitch;
    struct Path_MotionDetector;
}

// The types whose constructor puts them at a position that is a formula of their TLV's rectangle and fields, no floor: shared by the game (AE and AO) and the editor's display of where they end up.
// Each is a component as SligInit.hpp describes (COMPONENTS.md). The point is whole numbers.
struct FixedSpot
{
    s32 mX = 0;
    s32 mY = 0;
};

// A point as the game's fixed point holds it (the half scale positions have fractions)
struct FixedSpotRaw
{
    s32 mXRaw = 0;
    s32 mYRaw = 0;
};

class PlatformInit final
{
public:
    // The platform a trap door or a lift TLV makes (PlatformBase::AddDynamicCollision): x = the middle of the rectangle, y = the top plus the first frame of its animation's bound dropped by the scale
    // (y = top + FP_NoFractional(boundDrop * scale)); boundDrop is minus the bound's minimum y of that frame (the theme's animation: Themes.hpp ThemeFacts::mBoundMinY)
    static FixedSpotRaw Position(const Placement::Rect& rect, bool halfScale, s32 boundDrop);
};

// A dove of a Dove TLV (AE and AO, one per mDoveCount): at the top left of the rectangle plus 10 when the TLV is pixel perfect, otherwise somewhere in the rectangle by two
// random numbers (the game's Math_NextRandom, x first; they are inputs, so a test or a mod can say which)
class DoveInit final
{
public:
    static bool NeedsRandom(bool pixelPerfect);
    static FixedSpotRaw Position(const Placement::Rect& rect, bool pixelPerfect, s32 randomX, s32 randomY);
};

// The Meat saw (AO): x = left + 8, y = top less the distance it travels. Its motion (up and down by that distance) is the object's.
class MeatSawInit final
{
public:
    static FixedSpotRaw Position(const Placement::Rect& rect, s32 yTravelDistance);
};

class DoorFlameInit final
{
public:
    // AE: x = left + 12 * scale, y = top + 15 * scale; AO: x = left + 12, y = top + 15 at either scale
    static FixedSpotRaw Position(Placement::Game game, const Placement::Rect& rect, bool halfScale);
};

class PullRingRopeInit final
{
public:
    // AE: x = the middle of the rectangle put on the grid, y = top + 24 + the rope's length; AO: x = left + 12 (no grid), the same y
    static FixedSpot Position(Placement::Game game, const Placement::Rect& rect, bool halfScale, s32 ropeLength);
    static FixedSpot Position(const relive::Path_PullRingRope& tlv, Placement::Game game);
};

class SecurityDoorInit final
{
public:
    // The TLV's own xpos and ypos; AE falls back to the middle of the rectangle for a value of 0 or less (AO does not)
    static FixedSpot Position(Placement::Game game, const Placement::Rect& rect, s32 xpos, s32 ypos);
    static FixedSpot Position(const relive::Path_SecurityDoor& tlv, Placement::Game game);
};

class GlukkonSwitchInit final
{
public:
    // AE: the TLV's own xpos and ypos, falling back to the middle of the rectangle for a value of 0 or less
    static FixedSpot Position(const Placement::Rect& rect, s32 xpos, s32 ypos);
    static FixedSpot Position(const relive::Path_GlukkonSwitch& tlv);
};

class MotionDetectorInit final
{
public:
    // The device: AE the TLV's device x and y unless device x is 0 (then the rectangle's top left); AO always the device x and y
    static FixedSpot Position(Placement::Game game, const Placement::Rect& rect, s32 deviceX, s32 deviceY);
    static FixedSpot Position(const relive::Path_MotionDetector& tlv, Placement::Game game);
};
