#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_Slig;
    enum class reliveScale : s16;
}

// What a Slig's constructor works out from its TLV and the level's lines, in one place: the game's constructors (AE and AO) call it with the TLV they hold and apply the result, and the editor's
// placement, sprite pose and display call the same function. Engine free: the TLV and the lines in, the facts out. See COMPONENTS.md.
class SligInit final
{
public:
    // What the TLV and the lines cannot say
    struct RunTime
    {
        // AO's snap to the x grid is relative to the camera the Slig is in, and only done for an x inside it: the game passes the current camera's x, the editor the camera that holds the rectangle
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        // The TLV's scale: the sprite scale and scale layer the constructor sets
        relive::reliveScale mScale;
        // Where it ends up, and the line it stands on (an index into the lines given), if its ray found a floor: else it starts falling
        Placement::Standing mStanding;
        bool mFacingLeft = false;
        // Starts in Slig_Sleeping (and its sleeping brain) rather than Slig_Idle: its start state is Sleeping, and it was not woken once (the TLV's saved meaning) with stay awake
        bool mAsleep = false;
        bool IsHalfScale() const;
    };

    // The rule of the Slig's floor ray: 24 down from the top left, the floor of its scale, then the grid snap
    static Placement::FloorRule Rule();

    // lines: the level's collision lines as the game has them (platforms included), or the editor's
    static Result Run(const relive::Path_Slig& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines);
};
