#pragma once

#include "../Collisions.hpp"
#include "../FixedPoint.hpp"

// What the throwables' flight steps (Rock::StepInTheAir, Meat::StepInTheAir, Grenade::StepInTheAir) need of the world, so
// that the game and the bot (which flies them over a map it has read, with no objects) run the same code.
enum class ThrowRayKind
{
    // The floors (the lines a thing comes down on)
    eFloor,
    // The walls, left and right
    eWalls,
    // Floors and walls together: the nearest line of either
    eFloorOrWalls,
};

struct ThrowRayHit final
{
    bool mHit = false;
    eLineTypes mType = eFloor_0;
    FP mX = {};
    FP mY = {};
};

class ThrowMap
{
public:
    virtual ~ThrowMap() = default;
    // Collisions::Raycast from (x1, y1) to (x2, y2) over the lines of the plane the thing is on
    virtual ThrowRayHit Cast(FP x1, FP y1, FP x2, FP y2, ThrowRayKind kind) = 0;
    // Whether something there kills a grenade (a death drop)
    virtual bool IsDeadly(FP /*x*/, FP /*y*/)
    {
        return false;
    }
};

// A thing it meets: its box (what VGetBoundingRect gives)
struct ThrowBox final
{
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
};

// Where a thrown thing is and how fast it goes
struct ThrowBody final
{
    FP mX = {};
    FP mY = {};
    FP mPrevX = {};
    FP mPrevY = {};
    FP mVelX = {};
    FP mVelY = {};

    // What a rock or meat does to a thing it hits (their OnCollision): back along at half the speed if it came from beside the
    // thing, else back up (or down) at half the speed
    void BounceBackFrom(const ThrowBox& box)
    {
        if (mPrevX < FP_FromInteger(box.mX1) || mPrevX > FP_FromInteger(box.mX2))
        {
            mX -= mVelX;
            mVelX = (-mVelX / FP_FromInteger(2));
        }
        else
        {
            mY -= mVelY;
            mVelY = (-mVelY / FP_FromInteger(2));
        }
    }
};


// The game's own map: the raycasts of the collision lines, over the plane (foreground or background) the thing is on. The
// line it hits is left in `line`, as the game's code keeps it.
// The lines each kind of raycast looks at, on the foreground or the background plane
inline const CollisionMask& ThrowRayMask(ThrowRayKind kind, bool foreground)
{
    return kind == ThrowRayKind::eFloor
        ? (foreground ? kFgFloor : kBgFloor)
        : kind == ThrowRayKind::eWalls ? (foreground ? kFgWalls : kBgWalls) : (foreground ? kFgWallsOrFloor : kBgWallsOrFloor);
}

class GameThrowMap : public ThrowMap
{
public:
    GameThrowMap(PathLine*& line, bool foreground)
        : mLine(line)
        , mForeground(foreground)
    { }

    ThrowRayHit Cast(FP x1, FP y1, FP x2, FP y2, ThrowRayKind kind) override
    {
        ThrowRayHit hit;
        hit.mHit = gCollisions->Raycast(x1, y1, x2, y2, &mLine, &hit.mX, &hit.mY, ThrowRayMask(kind, mForeground));
        if (hit.mHit)
        {
            hit.mType = static_cast<eLineTypes>(mLine->mLineType);
        }
        return hit;
    }

private:
    PathLine*& mLine;
    bool mForeground;
};
