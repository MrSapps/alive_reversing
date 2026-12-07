#pragma once

#include "../ObjectTypes.hpp"
#include "../GameType.hpp"

// What a TLV type's rectangle means to the game, per game. The editor draws no rectangle for a type whose rectangle is not an area, fits its selection, hit test and hover to the picture,
// gives it no resize handles, and drags it as a whole (the saved rectangle moves with its size kept, so the game works out the same position).
//
//  * eArea: the size matters (or it is not known that it does not): a trigger, a range, bounds, a platform's width, a region a character stands in or another object looks up by area, or a
//    type nobody has read yet. The default.
//  * ePoint: only the top left is read (plus constants).
//  * ePositionOnly: the size is read, but only to work out the object's one position (a middle, a bottom, a floor under it, a track line the rectangle is the ray for): by a rule the game and the
//    editor share (ObjectInit/*Init, Placement), so a hand edited odd size still places as the game places it.
//
// RECT_USE.md has the table and how each type was decided (the rules, with file and line).
namespace RectUse
{
    enum class Kind
    {
        eArea,
        ePoint,
        ePositionOnly,
    };

    Kind Of(ReliveTypes type, GameType game);
    // The rectangle is not drawn and the picture is what is picked (ePoint and ePositionOnly)
    bool IsNotAnArea(ReliveTypes type, GameType game);
    // Why a type is not an area (the constructor's lines), "" for an area
    const char* Reason(ReliveTypes type, GameType game);
}
