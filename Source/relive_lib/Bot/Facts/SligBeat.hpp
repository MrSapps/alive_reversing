#pragma once

#include "../../FixedPoint.hpp"
#include "../../Types.hpp"
#include <vector>

// Where a Slig on its beat will be: it walks to two cells short of the end of its zone, stands for a pause the game draws at random, turns round and
// walks back. The answers are the game's: the walk per frame and "is it at the end" are the pure functions the Slig's own brain calls too
// (relive_lib/SligWalk), and how long it takes to start, stop and turn is read off the animations' own lengths, which the
// caller hands in. The pause itself is drawn at random when the Slig reaches an end: until then the answer is one place; after it, a range
// (from the least pause to the most) that says it is not sure.
namespace Bot {

// What it is doing (its motion)
enum class SligStage
{
    Standing,
    StartingToWalk,
    Walking,
    StoppingToStand,
    TurningAround,
};

// What it means to do next (its brain)
enum class SligIntent
{
    WalkOn,
    Pause,
    TurnAround,
};

// A Slig at this moment, as read from the live one
struct SligNow final
{
    FP mX = {};
    // The way its sprite is flipped
    bool mFacingLeft = false;
    SligStage mStage = SligStage::Standing;
    // The frame of that stage's animation it shows
    s32 mFrame = 0;
    SligIntent mIntent = SligIntent::WalkOn;
    // With the intent to pause: the frames its pause timer has left (0 or less: it is out)
    s32 mPauseLeft = 0;
};

// The beat it walks and what the game says of it
struct SligBeatPlace final
{
    // The ends of its zone (the path's own whole numbers) and a cell at its scale
    s32 mZoneLeft = 0;
    s32 mZoneRight = 0;
    FP mGridCell = {};
    // The pause at each end, by the side it faces: the least and the most, as the path gives them
    s32 mPauseLeftLeast = 0;
    s32 mPauseLeftMost = 0;
    s32 mPauseRightLeast = 0;
    s32 mPauseRightMost = 0;
    // The animations' own lengths, in frames
    s32 mStartFrames = 0;
    s32 mWalkFrames = 0;
    s32 mStopFrames = 0;
    s32 mTurnFrames = 0;
};

enum class SligSide
{
    Left,
    Right,
    NotSure,
};

// Where it is some frames from now
struct SligWhere final
{
    FP mLeast = {};
    FP mMost = {};
    SligSide mFacing = SligSide::NotSure;
    // The same whatever the pause turns out to be
    bool mSure = false;
};

// In how many frames something happens
struct SligWhen final
{
    s32 mLeast = 0;
    s32 mMost = 0;
    // Some way the pauses may fall out it happens within the frames asked (the range above is of those), and in every way
    bool mMaybe = false;
    bool mAlways = false;
    // It happens at the one frame, the same whatever the pauses
    bool mSure = false;
};

class SligAhead final
{
public:
    // Where it is in each of the next `frames` frames (index 0 is now). `draws`: how many pauses it may draw before the answer gives up and
    // says the whole zone (at most 2: the range grows quickly).
    static std::vector<SligWhere> Where(const SligNow& now, const SligBeatPlace& place, s32 frames, s32 draws = 1);
    // In how many frames a turn begins (0: it is turning now), looking at most `frames` ahead
    static SligWhen TurnBegins(const SligNow& now, const SligBeatPlace& place, s32 frames);
    // In how many frames the turn it is in or begins next is over: the sprite looks the other way
    static SligWhen TurnEnds(const SligNow& now, const SligBeatPlace& place, s32 frames);
};

} // namespace Bot
