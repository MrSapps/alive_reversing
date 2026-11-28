#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_Fleech;
    enum class reliveScale : s16;
}

// What a Fleech's constructor works out from its TLV and the level's lines (AE): see SligInit.hpp and COMPONENTS.md.
class FleechInit final
{
public:
    struct RunTime
    {
        // Unused when the type does not snap (kept so every component is called the same way)
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        relive::reliveScale mScale;
        // Where it ends up and the line it stands on (an index into the lines given), if its ray found a floor
        Placement::Standing mStanding;
        bool mFacingLeft = false;
        bool IsHalfScale() const;
    };

    static Placement::FloorRule Rule();

    // A hanging Fleech is NOT placed by the editor: the tongue hangs from the middle of the rectangle, and re-centring the rectangle on the Fleech would move it (up to 12 px). The constructor still
    // puts it on the floor first (Run), as it always did
    static bool IsPlaced(bool hanging);

    static Result Run(const relive::Path_Fleech& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines);
};
