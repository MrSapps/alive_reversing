#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_WellBase;
    struct Path_WellLocal;
    struct Path_WellExpress;
}

// What a Well's constructor works out from its TLV (AE and AO): where the Well object is (the Factory gives it the TLV's top left; AE puts it 5 below), the scale its leaves have
// and where they come from (the TLV's leaf position, or the middle of the rectangle and the Well's own y when that is 0, AE 0 or less). See SligInit.hpp and COMPONENTS.md.
// The editor draws nothing for a Well's leaves, so only the game calls it; the Well's bake and picture are the AO object's own.
class WellInit final
{
public:
    struct Result
    {
        bool mHalfScale = false;
        // Where the Well object is
        s32 mX = 0;
        s32 mY = 0;
        bool mEmitLeaves = false;
        s32 mLeafX = 0;
        s32 mLeafY = 0;
    };

    static Result Run(Placement::Game game, const Placement::Rect& rect, bool halfScale, bool emitLeaves, s32 leafX, s32 leafY);
    static Result Run(const relive::Path_WellLocal& tlv, Placement::Game game);
    static Result Run(const relive::Path_WellExpress& tlv, Placement::Game game);
};
