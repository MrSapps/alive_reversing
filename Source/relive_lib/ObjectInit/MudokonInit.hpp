#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_Mudokon;
    struct Path_RingMudokon;
    struct Path_LiftMudokon;
    enum class reliveScale : s16;
}

// What a Mudokon's constructor works out from its TLV and the level's lines: AE's Mudokon, and AO's one constructor for its three (Mudokon, ring Mudokon, lift Mudokon). See SligInit.hpp and COMPONENTS.md.
class MudokonInit final
{
public:
    enum class AoKind
    {
        eMudokon,
        eRingMudokon,
        eLiftMudokon,
    };

    struct RunTime
    {
        // AO's grid snap is relative to the camera the Mudokon is in, and only for an x inside it
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        relive::reliveScale mScale;
        // Where it ends up and the line it stands on (the ray goes across the rectangle from its top left to its bottom right), if it found a floor. x is on the grid if mSnapsToGrid
        Placement::Standing mStanding;
        // Its job (and emotion) put it on the grid: the chisel and the crouch scrub brains (AE), the standing and sitting scrub jobs (AO)
        bool mSnapsToGrid = false;
        bool mFacingLeft = false;
        bool IsHalfScale() const;
    };

    // AE: x = (left + right) / 2, the diagonal ray, the floor of its scale; on the grid for the chisel and the crouch scrub brains: the job chisel or sit scrub, unless the emotion is wired or sick (which give it other brains)
    static Placement::FloorRule RuleAe(bool chiselOrSitScrub, bool wiredOrSick);
    // AO: x = (left + right) / 2, the diagonal ray that also hits walls; on the grid for a Mudokon of the standing or sitting scrub jobs; a ring Mudokon that works a switch ends 8 to the right
    static Placement::FloorRule RuleAo(AoKind kind, bool scrubJob, bool setTrue);

    static Result RunAe(const relive::Path_Mudokon& tlv, const RunTime& runTime, const CollisionLineView& lines);
    static Result RunAo(const relive::Path_Mudokon& tlv, const RunTime& runTime, const CollisionLineView& lines);
    static Result RunAo(const relive::Path_RingMudokon& tlv, const RunTime& runTime, const CollisionLineView& lines);
    static Result RunAo(const relive::Path_LiftMudokon& tlv, const RunTime& runTime, const CollisionLineView& lines);
};
