#pragma once

#include "../Collisions.hpp"
#include "../Types.hpp"
#include <map>
#include <string>
#include <vector>

// Where a thing stands, and the one fact the level states about it: the BOTTOM of its rectangle is on the floor its constructor's ray finds. The game still finds
// the floor itself, from the rectangle's left, right and top as authored, with the ray its type has always cast (so the y it gets, with the fixed point's cut of the hit, and the
// x, with the grid snap, are exactly what they were before levels were placed); the editor shows and checks the fact, and moves the rectangle so that the same ray finds the
// floor under it. The rules below are the old constructors' rules (each type's file:line is in Placement.cpp). Pure functions: values and collision lines in, a rectangle or
// a reason out. The raycast is CollisionRaycast, the game's own maths.
namespace Placement
{
    enum class Game
    {
        eAe,
        eAo,
    };

    // As the editor stores an object: top left and size.
    // The game's coordinates are 16.16 fixed point (and the ray's 24.8): a rectangle with a corner further than this from the origin is not one the game could have, and the arithmetic
    // of a ray from it would overflow. The editor can be given such a position (an object dragged far off the map): every entry point answers "not found" for it without casting a ray.
    constexpr s32 kCoordinateLimit = 30000;

    struct Rect;
    bool InRange(const Rect& rect);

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
        // ... but only when it finds a floor (a Scrab: OnFloor, then ToStand ends with MapFollowMe(true); one that falls keeps its x)
        bool mSnapOnlyWithFloor = false;
        // The ray starts at the rectangle's left edge, plus this (the thing's x)
        s32 mOriginalXOffset = 0;
        // ... or at the middle of the original rectangle, (left + right) / 2 (mOriginalXOffset is not used)
        bool mOriginalXFromMiddle = false;
        // ... plus this, for a thing that starts a grid away from there
        s32 mOriginalXShift = 0;
        // The constructor puts x on the grid before it looks for the floor (the floor is found at the snapped x), rather than after
        bool mSnapBeforeRay = false;
        // The ray starts this far below the top of the original rectangle (the thing starts that far from it: a Paramite that spawns slightly higher)
        s32 mRayStartDy = 0;
        // With no floor the thing stays at the top of the original rectangle plus this (times the scale if mNoFloorDyScaled)
        s32 mNoFloorDy = 0;
        bool mNoFloorDyScaled = false;
        // The ray also hits ceilings and walls (a work wheel)
        bool mFloorCeilingOrWalls = false;
        // The ray goes across the original rectangle, from its top left to its bottom right (a Mudokon), not straight down; where the thing stands is still
        // the middle x, and the y is the line's there
        bool mDiagonalRay = false;
        // The ray hits walls too (an AO Mudokon: kFgWallsOrFloor)
        bool mWallsOrFloor = false;
        // The ray starts at the middle of the original rectangle's height, not its top, and with no floor the thing is at that height (a status light)
        bool mRayStartFromMiddleY = false;
        // The thing hangs this far above the floor (times the scale): its y is the floor's minus this, and the ray is this long (a status light)
        s32 mYAboveFloor = 0;
        // The thing is made without a floor too (it hangs, floats, or has a position of its own with none): the editor does not flag it for having no floor
        bool mFloorOptional = false;
        // A door or a well (Abe uses it standing inside its rectangle): its rectangle is left as it was authored unless more than one grid position in it can be used
        // from, when it is cut down (its left or right edge, never the top or bottom) to the one position that is the door's own (the door object's x) or the one
        // nearest a well's middle. The object's position, and what a rectangle's top left is for (an AO well's background animation is drawn there), do not move.
        bool mOnePosition = false;
        bool mIsDoor = false;
        // A door is also given its floor: the bottom of the rectangle is the floor under the middle of the rectangle (the game's door constructor looks for it within one
        // pixel above to half a pixel below the bottom, at the same x the old ray was at), the top, left and right are left as authored
        bool mDoorBottom = false;
        // No floor is looked for: the thing is at a fixed offset from the left and top of the original rectangle (x = left + dx, y = top + dy)
        bool mFixedOffset = false;
        s32 mFixedDx = 0;
        s32 mFixedDy = 0;
        // ... where the offset is the middle of the rectangle instead (x = (left + right) / 2, y = (top + bottom) / 2)
        bool mFixedXMiddle = false;
        bool mFixedYMiddle = false;
    };

    // What an object says about itself that changes how it is placed: its enum fields as the json has them ("entrance_type": "slightly_higher_spawn_surprise_web",
    // "job": "chisle"), and true/false for its flags. The editor fills the same from the typed TLV.
    using Facts = std::map<std::string, std::string>;

    // The rules

    // The rule of a TLV type by its json name ("slog", "scrab"), for a game: false for a type that has none. This is the one list of the types that are placed.
    bool RuleFor(Game game, const std::string& tlvTypeName, const Facts& facts, FloorRule& rule);

    // A door or a well: the rectangle cut down to the one position Abe uses it from (see FloorRule::mOnePosition). The converter uses it for the authoring fixes (PathPlacement::PlaceOriginal)
    Result PlaceOne(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines);

    // A door: see FloorRule::mDoorBottom. An original keeps its rectangle and is placed if the game finds a floor under it; a rectangle dropped in the editor gets its bottom below the floor.
    // rayEnd: where the game's ray for the door's floor ends
    Result PlaceDoor(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, s32 rayEnd, bool original);

    // A rectangle as dropped or as saved: the same rule, from the rectangle's own top and middle. A saved (placed) rectangle gives itself.
    Result Place(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines,
                 const std::vector<Platform>& platforms = {});

    // Where the game will put the thing from this rectangle (x after the grid snap, y the floor's whole number, or for a status light the light's own): what the editor
    // draws it at. mFound is false when its ray finds no floor (x, y are then where the game starts it: the ray's start, or for a type made without a
    // floor its fixed offset). An original's rectangle gives the position the game always gave it.
    struct Standing final
    {
        bool mFound = false;
        s32 mX = 0;
        s32 mY = 0;
        // y as the game computes it: the ray's hit with the fixed point's cut (16.16, what the game's mYPos holds)
        s32 mYFixed = 0;
        // The line the ray hit, as an index into the lines it was cast on (StandingOfLines); -1 if none
        s32 mLineIndex = -1;
    };
    Standing StandingOf(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, const std::vector<Platform>& platforms = {});

    // The same for the rules that are a ray (not a door or a fixed offset), on lines given as they are: this is what a game constructor calls, with its own collision array (the platforms are in it
    // already), so that the game and the editor work the standing place out with one function. cameraLeft: AO's snap is relative to the camera the thing is in (a thing outside it is not snapped).
    Standing StandingOfLines(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const CollisionLineView& lines);

    // The ray of a rule for a thing made at a position that is not a rectangle's (a Slog a spawner or a restore makes: x and y as the game holds them, with their fractions): straight down from
    // (x, y) the rule's length, no snap and no offsets. mX is x as it is.
    Standing StandingBelow(const FloorRule& rule, bool halfScale, FP x, FP y, const CollisionLineView& lines);

    // How far an object that has been placed is from where the rule would put it now (the editor flags what is not on a floor after the
    // lines changed; it never moves it). "" if it stands where the rule says.
    std::string CheckStanding(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines,
                              const std::vector<Platform>& platforms = {});

    // A trap door or lift TLV, as the platform function needs it
    struct PlatformTlv final
    {
        std::string mKey; // the TLV id text: the order the original game made things in
        Rect mRect;
        bool mHalfScale = false;
        bool mIsLift = false; // else a trap door
        s32 mLiftId = 0;
        bool mIsStartPoint = false;
        s32 mCameraX = 0; // the camera of the path the TLV is in
        s32 mCameraY = 0;
    };

    // The platforms of a path from its trap door and lift TLVs: one floor line each at the top of its rectangle, made when the first TLV of it is made. A
    // lift is made at its start point TLV's place whichever TLV of it makes it: a TLV that is not a start point looks for the start point in the same column of
    // cameras, in the rows 0, +1, -1, +2, -2, +3, -3 from its own, within 5 px of its left (AE: with the same lift id too) and uses it, or itself if there
    // is none (Factory.cpp:1805-1849, AO :317-330). Two TLVs that find the same start point are one lift, made by the lower id.
    std::vector<Platform> PlatformsOf(Game game, const std::vector<PlatformTlv>& tlvs);

    // The index in the TLVs of the lift point TLV that makes the lift the lift TLV (a copy of one of them, or the TLV the editor draws) belongs to; self if it makes itself (LiftInit::Source)
    size_t LiftSourceOf(Game game, const PlatformTlv& lift, const std::vector<PlatformTlv>& tlvs, size_t self);

    // The grid positions Abe can use a door or a well from (inside its rectangle with a floor under them: of either scale for a door, as AO's trial and hub doors
    // stand on a background floor; the well's own scale for a well). For an AE door only the ones within 15 of the door's own x count (NearDoorIsOpen); AO's door looks at where Abe's rectangle overlaps the door's, which was seen to reach the next position
    // of the one door that has two (monsaic_lines path 3), so there every position in the rectangle counts.
    struct UsablePosition final
    {
        s32 mX = 0;
        bool mHalf = false;
    };
    std::vector<UsablePosition> UsablePositions(Game game, bool isDoor, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines);

    // The lines a ray sees: the static lines and the platforms that count (see PlaceOriginal)
    std::vector<PathLine> LinesSeenBy(const std::vector<PathLine>& lines, const std::vector<Platform>& platforms, const std::string& objectKey, bool asOriginalOrder);
}
