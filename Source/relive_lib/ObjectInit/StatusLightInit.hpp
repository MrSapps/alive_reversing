#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_StatusLight;
    enum class reliveScale : s16;
}

// What a StatusLight's constructor works out from its TLV and the level's lines (AE): see SligInit.hpp and COMPONENTS.md.
class StatusLightInit final
{
public:
    struct RunTime
    {
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        relive::reliveScale mScale;
        // Where it ends up and the line it stands on (an index into the lines given), if its ray found a floor
        Placement::Standing mStanding;
        bool IsHalfScale() const;
    };

    // ignoreGrid: the TLV says it ignores the grid snapping
    static Placement::FloorRule Rule(bool ignoreGrid);

    static Result Run(const relive::Path_StatusLight& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines);
};
