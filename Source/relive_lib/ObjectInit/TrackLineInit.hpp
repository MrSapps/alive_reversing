#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_MovingBomb;
    struct Path_FlyingSlig;
    struct Path_Bat;
    struct Path_SlingMudokon;
    struct Path_ParamiteWebLine;
}

// The types that put themselves on a track line (or a floor, for the sling Mudokon) from their TLV's rectangle by a diagonal or short ray: where the constructor puts them, shared by the
// game (AE and AO) and the editor's display of where they end up. Each is a component as SligInit.hpp describes (COMPONENTS.md).

// A point as the game's fixed point holds it, and the line it is on (an index into the lines given)
struct TrackPoint
{
    bool mFound = false;
    s32 mLineIndex = -1;
    s32 mXRaw = 0;
    s32 mYRaw = 0;
};

class MovingBombInit final
{
public:
    // x = left, y = top; a ray 24 down and right of that against the track lines; a hit puts it on the hit point (AE and AO)
    static TrackPoint Run(const relive::Path_MovingBomb& tlv, const CollisionLineView& lines);
    // The same from the TLV's rectangle (what the editor's display has)
    static TrackPoint Run(const Placement::Rect& rect, const CollisionLineView& lines);
};

class FlyingSligInit final
{
public:
    // AE: x = middle, y = top; the diagonal ray against the track lines; a hit puts it on the FIRST end of the line
    static TrackPoint Run(const relive::Path_FlyingSlig& tlv, const CollisionLineView& lines);
    // The same from the TLV's rectangle (what the editor's display has)
    static TrackPoint Run(const Placement::Rect& rect, const CollisionLineView& lines);
};

class BatInit final
{
public:
    // AO: the diagonal ray against the track lines; a hit puts it on the first end of the line (a miss leaves it where it starts)
    static TrackPoint Run(const relive::Path_Bat& tlv, const CollisionLineView& lines);
    // The same from the TLV's rectangle (what the editor's display has)
    static TrackPoint Run(const Placement::Rect& rect, const CollisionLineView& lines);
};

class SlingMudokonInit final
{
public:
    // AO: the diagonal ray, the foreground floor (the scale is not set yet when it runs); a hit puts it on the hit point
    static TrackPoint Run(const relive::Path_SlingMudokon& tlv, const CollisionLineView& lines);
    // The same from the TLV's rectangle (what the editor's display has)
    static TrackPoint Run(const Placement::Rect& rect, const CollisionLineView& lines);
};

class ParamiteWebLineInit final
{
public:
    struct Result
    {
        bool mFound = false;
        s32 mX = 0;
        // The part of the line on the screen: the line's ends, kept to the camera's top and its top + 240 (run time input: the camera's top, as the game's fixed point holds it)
        s32 mTop = 0;
        s32 mBottom = 0;
    };

    // AE: x = left, y = top; a ray 20 across and down against the track lines; a hit: x = the line's first x, y = the bottom of its part on the screen
    static Result Run(const relive::Path_ParamiteWebLine& tlv, s32 cameraTopRaw, const CollisionLineView& lines);
    static Result Run(const Placement::Rect& rect, s32 cameraTopRaw, const CollisionLineView& lines);
};
