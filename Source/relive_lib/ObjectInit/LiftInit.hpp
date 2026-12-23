#pragma once

#include "Placement.hpp"
#include "FixedPositionInit.hpp"

// What a lift point's constructor works out (AE and AO): which lift point TLV makes the lift (a TLV that is not a start point uses the start point of the same column of cameras
// in the next rows, if there is one: Factory.cpp LiftPointAE and LiftPointAO) and where the lift is (the middle of that TLV's rectangle on the grid, the top plus the first frame
// of the platform's animation). See SligInit.hpp and COMPONENTS.md. The game and the editor (Placement::PlatformsOf, the lift's display) both call it.
class LiftInit final
{
public:
    // Another lift point TLV the choice can use: the camera row it is in compared with the lift point's own (the same column), its left, whether it is a start point (what the
    // game takes for one: its TLV's flag, or its run time meaning) and, in AE, its lift id
    struct Candidate
    {
        s32 mRowOffset = 0;
        s32 mLeft = 0;
        bool mIsStartPoint = false;
        s32 mLiftId = 0;
    };

    // The index in the candidates of the TLV that makes the lift the lift point TLV (its left, its lift id, whether it is a start point itself) belongs to, or -1 when it makes
    // itself. The rows are looked at in the order 0, +1, -1, +2, -2, +3, -3, the candidates of a row in the order they are given; a TLV that is a start point makes itself.
    static s32 Source(Placement::Game game, bool isStartPoint, s32 left, s32 liftId, const Candidate* candidates, s32 count);

    // Where the lift is (XOf: just its x). x the middle of the start point's rectangle, on the grid (AE always; AO only when the middle is inside the camera at cameraLeft: AO keeps the
    // camera's offset), y the top plus the first frame's bound dropped by the scale (PlatformInit)
    static s32 XOf(Placement::Game game, const Placement::Rect& startRect, bool halfScale, s32 cameraLeft);

    static FixedSpotRaw Position(Placement::Game game, const Placement::Rect& startRect, bool halfScale, s32 boundDrop, s32 cameraLeft);
};
