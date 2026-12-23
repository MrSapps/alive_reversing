#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_Slog;
    enum class reliveScale : s16;
}

// What a Slog's constructor works out from its TLV and the level's lines (AE and AO): see SligInit.hpp and COMPONENTS.md.
class SlogInit final
{
public:
    struct RunTime
    {
        // Unused by the Slog (it does not snap), kept so every component is called the same way
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        relive::reliveScale mScale;
        // Where it ends up and the line it stands on (an index into the lines given), if its ray found a floor
        Placement::Standing mStanding;
        bool mFacingLeft = false;
        bool mAsleep = false;
        bool IsHalfScale() const;
    };

    // 24 down from the top left, no snap. AE looks for the foreground floor (and platforms) whatever its scale, AO for the floor of its scale
    static Placement::FloorRule Rule(Placement::Game game);

    // The floor of a Slog made without a TLV (a Slig makes them: x, y and scale given)
    static Placement::Standing StandAt(Placement::Game game, FP x, FP y, bool halfScale, const CollisionLineView& lines);

    static Result Run(const relive::Path_Slog& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines);
};
