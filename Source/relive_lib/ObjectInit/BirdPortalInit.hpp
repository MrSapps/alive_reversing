#pragma once

#include "FixedPositionInit.hpp"

// A bird portal and the ring of doves it makes (AE AliveLibAE/BirdPortal.cpp:52-76, AO AliveLibAO/BirdPortal.cpp:54-82; the doves: GameObjects/IBirdPortal.cpp CreateDovesAndShrykullNumber and
// GameObjects/Dove.cpp). Shared by the game and the editor's picture of it.
class BirdPortalInit final
{
public:
    struct Result final
    {
        // The ray from the top left to the bottom right of the rectangle (against the floors of the portal's scale; AO: floors, ceilings and walls) found something
        bool mFound = false;
        // Where the portal is: x = the middle of the rectangle (AO: its left), y = where the ray hit less 55 times the scale; the hit's y alone is what the portal keeps (mHitY)
        s32 mXRaw = 0;
        s32 mYRaw = 0;
        s32 mHitYRaw = 0;
    };
    static Result Run(Placement::Game game, const Placement::Rect& rect, bool halfScale, const CollisionLineView& lines);

    // The place of a dove of the ring that circles round (joinX, joinY) at an angle (256 to the circle): x = sine times width times scale, y = cosine times 35 times scale. A portal makes six doves
    // at angles 42 times their number and they have each moved four on by the end of their first update; an Abe portal's ring is as wide as sAbePortalWidth (0 to 30, moving), the others' 30.
    static FixedSpotRaw RingPosition(s32 joinXRaw, s32 joinYRaw, s32 scaleRaw, u8 angle, s32 width);
    // The doves' centre is 30 times the scale below the portal; dove `index` (0 to 5) after its first update
    static FixedSpotRaw DoveAfterFirstUpdate(const Result& portal, bool halfScale, s32 abeWidth, int index);
    // The same after `updates` updates of the circling dove (4 of the 256 of the circle each); the first update is 1
    static FixedSpotRaw DoveAfterUpdates(const Result& portal, bool halfScale, s32 width, int index, int updates);
    static constexpr int kDoves = 6;
    static constexpr s32 kRingWidth = 30;
};
