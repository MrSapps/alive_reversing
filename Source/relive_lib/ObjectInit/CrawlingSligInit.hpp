#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_CrawlingSlig;
    enum class reliveScale : s16;
}

// What a CrawlingSlig's constructor works out from its TLV and the level's lines (AE): see SligInit.hpp and COMPONENTS.md.
class CrawlingSligInit final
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
        bool IsHalfScale() const;
    };

    static Placement::FloorRule Rule();

    static Result Run(const relive::Path_CrawlingSlig& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines);
};
