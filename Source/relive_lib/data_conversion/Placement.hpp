#pragma once

#include "../Collisions.hpp"
#include "../Types.hpp"
#include <string>
#include <vector>

// Where a thing stands, worked out once when a level is authored (the converter, and the editor when an object is placed or moved), so
// that the game spawns it at its saved position and runs no raycast of its own to find it.
//
// The saved rectangle is the placement: for a floor-standing thing the BOTTOM CENTRE of the rectangle is where it stands. The
// rules below are the old constructors' rules (each type's file:line is in Placement.cpp), run on the original rectangle to find where
// the original game put the thing; after that there is the one rule. Pure functions: values and collision lines in, a rectangle or a
// reason out. The raycast is CollisionRaycast, the game's own maths.
namespace Placement
{
    enum class Game
    {
        eAe,
        eAo,
    };

    // As the editor stores an object: top left and size.
    struct Rect final
    {
        s32 mX = 0;
        s32 mY = 0;
        s32 mW = 0;
        s32 mH = 0;

        s32 MidX() const
        {
            return mX + mW / 2;
        }
        s32 Bottom() const
        {
            return mY + mH;
        }
        bool operator==(const Rect& rhs) const
        {
            return mX == rhs.mX && mY == rhs.mY && mW == rhs.mW && mH == rhs.mH;
        }
    };

    struct Result final
    {
        // False if there is no floor in range: the rectangle is then where the object would start to fall from (what the game does
        // with it), and mReason says why.
        bool mPlaced = false;
        Rect mRect;
        std::string mReason;
    };

    // A trap door's or a lift's floor line. They are made when the level loads and the lines are the game's dynamic collision lines (type 32, 36 at half
    // scale); a closed trap door and a lift at rest are floors to anything standing there. The line is at the top of the thing's rectangle (verified for
    // every case in both games).
    struct Platform final
    {
        PathLine mLine;
        // The thing's TLV id as text: ids of one path go by creation order (the offset in the path)
        std::string mOrderKey;
    };

    // How a type finds its floor at spawn. Every field is a fact of the constructor it comes from.
    struct FloorRule final
    {
        // The ray goes straight down from the top of the thing's rectangle this far.
        s32 mRayLength = 24;
        // Whether a full scale thing looks at foreground lines and a half scale one at background lines (false: always foreground)
        bool mFloorByScale = true;
        // The constructor ends with MapFollowMe(true): x is put on the grid (AE always; AO only when x is inside the current camera)
        bool mSnapsToGrid = true;
        // The ray starts at the rectangle's left edge in the original (the thing's x), and at its middle for a placed rectangle
        s32 mOriginalXOffset = 0;
    };

    // The rules
    // Slig: AliveLibAE/Slig.cpp:392 (ray 24 down from (x, y), floor by scale; then MapFollowMe(true) at :414), AliveLibAO/Slig.cpp:275-292.
    FloorRule SligRule();

    // The original game's placement for an original rectangle (top left x, y of the TLV and its size), by the type's rule. cameraLeft is
    // the world x of the left of the camera the TLV belongs to (AO's grid snap is relative to it; unused in AE).
    // platforms are the trap doors and lifts of the path; with asOriginalOrder a platform only counts if it was made before the object (its mOrderKey is lower
    // than objectKey), as the game saw it: the ray of an object made first goes through a platform made after it. Without it every platform counts (what the
    // editor does for a new or moved object).
    Result PlaceOriginal(Game game, const FloorRule& rule, bool halfScale, const Rect& original, s32 cameraLeft, const std::vector<PathLine>& lines,
                         const std::vector<Platform>& platforms = {}, const std::string& objectKey = std::string(), bool asOriginalOrder = true);

    // A rectangle as dropped or as saved: the same rule, from the rectangle's own top and middle. A saved (placed) rectangle gives itself.
    Result Place(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines,
                 const std::vector<Platform>& platforms = {});

    // How far an object that has been placed is from where the rule would put it now (the editor flags what is not on a floor after the
    // lines changed; it never moves it). "" if it stands where the rule says.
    std::string CheckStanding(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines,
                              const std::vector<Platform>& platforms = {});

    // The lines a ray sees: the static lines and the platforms that count (see PlaceOriginal)
    std::vector<PathLine> LinesSeenBy(const std::vector<PathLine>& lines, const std::vector<Platform>& platforms, const std::string& objectKey, bool asOriginalOrder);
}
