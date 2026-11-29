#pragma once

#include "Placement.hpp"

namespace relive
{
    struct Path_Door;
}

// Where a Door's constructor puts the door (Door::SetDoorPosition): the one implementation, called by the game (AE and AO) and by the editor's display of where a door ends up.
// See SligInit.hpp and COMPONENTS.md.
class DoorInit final
{
public:
    // What the constructor reads from the TLV, as plain values (the editor's display has them as the model's facts)
    struct Input
    {
        Placement::Game mGame = Placement::Game::eAe;
        // The TLV's rectangle
        Placement::Rect mRect;
        bool mHalfScale = false;
        s32 mDoorOffsetX = 0;
        s32 mDoorOffsetY = 0;
        // The theme's yAdjust (Themes.hpp: the art of Barracks and Bonewerkz doors sits lower), at full scale
        s32 mThemeYAdjust = 0;
        // The x of the camera the game is in when the door is made (AO's grid snap is relative to it)
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        // x as a whole number, y as the game's fixed point holds it
        s32 mX = 0;
        s32 mYFixed = 0;
        // The ray found a floor, ceiling or wall: else the door is put at the bottom of its rectangle (a mod's or an older level's door with nothing under it)
        bool mFoundFloor = false;
        // x and y of the ray's hit (or of the bottom of the rectangle), before the grid snap and the offsets
        s32 mHitX = 0;
        s32 mHitYFixed = 0;
    };

    // The rule of the positions Abe uses a door (or, with isDoor false, a well: WellInit) from: one grid position inside the rectangle with a floor under it (Placement::UsablePositions),
    // for the editor's placing of a door or a well and the converter's authoring fixes. AE Abe.cpp:2465, 2490, 2866-2895; AO RunTryEnterDoor and RunTryEnterWell.
    static Placement::FloorRule UsableRule(Placement::Game game, bool isDoor);

    static Input InputOf(const relive::Path_Door& tlv, Placement::Game game, s32 themeYAdjust, s32 cameraLeft);

    static Result Run(const Input& input, const CollisionLineView& lines);
};
