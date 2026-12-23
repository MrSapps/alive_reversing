#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_Scrab;
    enum class reliveScale : s16;
}

// What a Scrab's constructor works out from its TLV and the level's lines (AE and AO): see SligInit.hpp and COMPONENTS.md.
class ScrabInit final
{
public:
    // The facts of a spawner that makes a Scrab (the TLV is the spawner's, a Path_ScrabSpawner is a Path_Scrab): which side of its x it starts, a grid away
    enum class SpawnDirection
    {
        eNone,
        eLeft,
        eRight,
    };

    struct RunTime
    {
        // AO's grid snap is relative to the camera the Scrab is in, and only for an x inside it
        s32 mCameraLeft = 0;
        SpawnDirection mSpawnDirection = SpawnDirection::eNone;
    };

    struct Result
    {
        relive::reliveScale mScale;
        // Where it ends up and the line it stands on, if its ray found a floor (then x is on the grid, and it stands); else it falls from where it starts
        Placement::Standing mStanding;
        bool IsHalfScale() const;
    };

    // x = left + 12 (shift: a grid to the side for a spawner's), ray 30 down from the top, the floor of its scale; on the grid when a floor is found
    static Placement::FloorRule Rule(s32 spawnShift);

    static Result Run(const relive::Path_Scrab& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines);
};
