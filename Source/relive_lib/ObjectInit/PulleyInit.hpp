#pragma once

#include "Placement.hpp"
#include <vector>

// How a lift point finds its pulley and where its ropes are at rest (AliveLibAE/LiftPoint.cpp CreatePulleyIfExists and the ropes of the constructor; AO's constructor is the same lookup in the lift's
// own camera only). See SligInit.hpp and COMPONENTS.md: the game calls Find and the rope maths when it makes a lift, and the editor calls the same to draw the wheel and the ropes and to pair a pulley
// TLV with the lift that uses it.
class PulleyInit final
{
public:
    // A pulley TLV that is in the lift's column of cameras: its left (the x the lookup compares), its top (where the wheel is) and the row of cameras it is in
    struct Candidate
    {
        s32 mLeft = 0;
        s32 mTop = 0;
        s32 mRow = 0;
    };

    struct Found
    {
        bool mFound = false;
        s32 mIndex = -1; // into the candidates
        // The wheel: the middle between the two ropes, at the pulley TLV's top
        s32 mWheelX = 0;
        s32 mWheelY = 0;
    };

    // liftXRaw: the lift's x as the game holds it (16.16 fixed point), half: the lift is half scale, platformLeft and platformRight: the x range of the platform's collision line (the lift's TLV's left and right),
    // liftRow: the row of cameras the lift is in. AE looks at the pulleys of that row and then each row above it, in the order given within a row, and a pulley counts when its left is a half grid cell
    // inside the platform at both ends; AO looks only at its own row, with no inset.
    static Found Find(Placement::Game game, s32 liftXRaw, bool half, s32 platformLeft, s32 platformRight, s32 liftRow, const std::vector<Candidate>& candidates);

    // The ropes at rest: two vertical lines at the lift's x plus 13 and minus 10 (times the scale), from the top (the pulley's top less 19 times the scale, or the top of the screen: 0, if there is no pulley)
    // down to the platform's line plus 25 times the scale
    struct Ropes
    {
        s32 mX1 = 0;
        s32 mX2 = 0;
        s32 mTop = 0;
        s32 mBottom = 0;
    };
    static Ropes RopesAtRest(s32 liftXRaw, bool half, s32 platformLineY, bool hasPulley, s32 pulleyTop);
};
