#pragma once

#include "Placement.hpp"

// What a Slig's constructor works out from its TLV and the level's lines, in one place: the game's constructors (AE and AO) call it and apply the result, and the editor's
// placement, sprite pose and display call the same function. Engine free: primitives and the lines in, the facts out.
//
// Run time inputs (a TLV and the lines cannot say them): AO's snap to the x grid is relative to the camera the Slig is in, and only done for an x inside it
// (Input::mCameraLeft: the game passes the current camera's x, the editor the camera that holds the rectangle).
class SligInit final
{
public:
    // How the TLV says the Slig is scaled. AE leaves a Slig with "any" as the object starts (full); AO makes it half
    enum class Scale
    {
        eFull,
        eHalf,
        eAny,
    };

    struct Input
    {
        Placement::Game mGame = Placement::Game::eAe;
        // The TLV's top left (the Slig's start) and its size
        Placement::Rect mRect;
        Scale mScale = Scale::eFull;
        bool mFacingLeft = false;
        // The start state is Sleeping, and the TLV's saved meaning (it was woken once) with the stay awake field
        bool mStartsSleeping = false;
        bool mWokenAndStaysAwake = false;
        s32 mCameraLeft = 0;
    };

    struct Result
    {
        // What the constructor does to the object's scale: the sprite scale and scale layer it sets (Any: it leaves what the object starts with)
        Scale mScale = Scale::eFull;
        // Where it ends up, and the line it stands on (an index into the lines given), if its ray found a floor: else it starts falling
        Placement::Standing mStanding;
        bool mFacingLeft = false;
        // Starts in Slig_Sleeping (and its sleeping brain) rather than Slig_Idle
        bool mAsleep = false;
    };

    // The rule of the Slig's floor ray: 24 down from the top left, the floor of its scale, then the grid snap
    static Placement::FloorRule Rule();

    // pLines: the level's collision lines as the game has them (platforms included)
    static Result Run(const Input& input, const PathLine* pLines, s32 lineCount);
};
