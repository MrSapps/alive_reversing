#pragma once

#include "../ObjectTypes.hpp"

// What a TLV type's rectangle means to the game: an area (a trigger, a range, a floor to stand on, bounds) or only a point of it (the object is put at the top left, plus
// constants, and nothing else reads the size). The editor draws no rectangle for a point type, fits its selection to the picture, and has no resize handles.
//
// A type is a point type only where all of this was read in the code (RECT_USE.md has the table with files and lines): the object's constructor and update read no size
// of the rectangle (no Width, Height, bottom or right), no other object looks the TLV up by an area (TLV_Get_At, VTLV_Get_At_Of_Type), and no character reacts to
// standing in it (VOnTlvCollision). Anything not sure stays an area.
namespace RectUse
{
    enum class Kind
    {
        // The size matters (or it is not known that it does not)
        eArea,
        // Only the top left matters
        ePoint,
    };

    Kind Of(ReliveTypes type);

    // Why a type is a point type (the constructor's lines), "" for an area
    const char* Reason(ReliveTypes type);
}
