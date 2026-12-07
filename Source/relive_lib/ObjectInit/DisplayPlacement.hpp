#pragma once

#include "Placement.hpp"
#include "../Types.hpp"
#include <string>
#include <vector>

// Where the game will put an object that the saved level does NOT place: display only. Nothing here changes saved data (Placement.hpp and PathPlacement.hpp
// do that, and this file never calls their functions that move a rectangle); the editor draws the object's picture at the spot this gives, and says why when
// there is none.
//
// Each rule is what the game's constructor does at spawn, with the file and line in DisplayPlacement.cpp, and was run against every row of the spawn dump
// (see DisplayPlacementDumpTests.cpp and PLACEMENT_TYPE_RULES.md). The raycasts are CollisionRaycast, the game's own maths.
namespace DisplayPlacement
{
    enum class Outcome
    {
        // The game puts it at mX, mY
        eAt,
        // The game would run a lookup (a track line, a floor) that finds nothing; mX, mY is where it is left (the rectangle's top left, or what the game leaves) and
        // mReason says what is missing
        eNoHit,
        // The game decides at run time (random, saved state, made by another object): the object is shown at its rectangle and mReason says why
        eRuntime,
        // The type has no display rule
        eNone,
    };

    struct Spot final
    {
        Outcome mOutcome = Outcome::eNone;
        // The position in 16.16 fixed point, as the game has it
        s32 mXRaw = 0;
        s32 mYRaw = 0;
        std::string mReason;
        // For a spot that can be far from the rectangle: why the game puts it there ("it starts on the first end of the track line ..."), shown in the tooltip; empty if there is nothing to say
        std::string mWhy;

        double X() const
        {
            return mXRaw / 65536.0;
        }
        double Y() const
        {
            return mYRaw / 65536.0;
        }
    };

    // The object, as the editor stores it: its rectangle is the saved one (top left and size). Facts are the json names and values of the TLV's own fields
    // ("hanging": "true", "rope_length": "20", "xpos": "562"), as Placement::Facts.
    struct Object final
    {
        Placement::Game mGame = Placement::Game::eAe;
        // The TLV's type name in the json ("moving_bomb")
        std::string mType;
        // The TLV id as text: the order the game made the things of a path in
        std::string mKey;
        Placement::Rect mRect;
        bool mHalfScale = false;
        Placement::Facts mFacts;
        // The camera cell the TLV is in. The game's "current camera" at spawn is the camera the player comes into, which is this one for everything the player meets
        s32 mCameraX = 0;
        s32 mCameraY = 0;
        // The level's folder name ("rupture_farms"): AO's trap doors and lifts have a picture by level, AE's lifts by whether the level is a vault. Empty: the game's default.
        std::string mLevel;
    };

    // A trap door or lift TLV of the path, and whether the trap door starts open (an open door has no floor line)
    struct PlatformTlv final
    {
        Placement::PlatformTlv mTlv;
        bool mStartsOpen = false;
        // The minimum y of the bound of the first frame of the platform's animation, negated (the theme's: Themes.hpp ThemeFacts::mBoundMinY)
        s32 mBoundMinY = 0;
    };

    // The level data the rules look at
    struct Scene final
    {
        std::vector<PathLine> mLines;
        std::vector<PlatformTlv> mPlatforms;
    };

    // Whether the type has a display rule (position from the level data) in the game
    bool HasRule(Placement::Game game, const std::string& tlvType);
    // Whether the type is one the game places at run time from things the level data does not hold: the editor shows it at its rectangle and says that
    bool IsRuntime(Placement::Game game, const std::string& tlvType, std::string& reason);

    // Where the game will put the object. Spot::mOutcome is eNone for a type with neither a rule nor a run time reason.
    Spot Where(const Object& object, const Scene& scene);

    // The lift TLV that makes the lift this one belongs to (a lift TLV that is not a start point looks for its start point: see Placement::PlatformsOf), as an
    // index into scene.mPlatforms
    size_t LiftSourceOf(Placement::Game game, const Placement::PlatformTlv& lift, const std::vector<PlatformTlv>& platforms);

}
