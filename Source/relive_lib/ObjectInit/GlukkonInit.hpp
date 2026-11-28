#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_Glukkon;
    enum class reliveScale : s16;
}

// What a Glukkon's constructor works out from its TLV and the level's lines (AE): see SligInit.hpp and COMPONENTS.md.
class GlukkonInit final
{
public:
    struct RunTime
    {
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        relive::reliveScale mScale;
        // Where it ends up (x a grid to the side for one that spawns out of the facing left or right spawn) and the line it stands on, if its ray found a floor
        Placement::Standing mStanding;
        // Which way it faces: the TLV's, or the way it spawns
        bool mFacingLeft = false;
        // It waits for its spawn switch (not drawn, not possessable, type none) before it appears
        bool mWaitsToSpawn = false;
        bool IsHalfScale() const;
    };

    // The TLV's spawn switch is set (not 0), and its spawn type is facing left or facing right: where it spawns is a grid (25, the sprite scale is not set yet) to the side
    static Placement::FloorRule Rule(bool spawnSwitchSet, bool spawnFacingLeft, bool spawnFacingRight);

    static Result Run(const relive::Path_Glukkon& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines);
};
