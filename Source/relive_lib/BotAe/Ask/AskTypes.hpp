#pragma once

#include "../Pilot.hpp"
#include "../../data_conversion/guid.hpp"
#include "../../ObjectTypes.hpp"
#include <string>
#include <utility>
#include <vector>

namespace BotAe {

// What the Oracle is asked and what it answers (the types only: Oracle.hpp is the tries, StartSearch.hpp and LinePlayer.hpp the parts).

// What a line is made of. A hold (a script's hold or wait_frames) keeps its buttons for mPrim.mFrames turns and starts in the turn the
// step before it ended; a Pilot step (bot_do move, face, press, ...) begins in the turn after that, as bot_do does.
struct LineStep final
{
    Prim mPrim;
    bool mHold = false;
};

enum class Verdict : u8
{
    ePass,
    eNoWay,
    eCantAsk,
    eOverBudget,
};

// The starts to try: mFirst to mLast, mStep apart. Every mCoarse-th is tried first (StartSearch); with mAll every one, in order (a table of the whole
// window), otherwise the first pass and its neighbours are enough.
struct Starts final
{
    s32 mFirst = 0;
    s32 mLast = 0;
    s32 mStep = 1;
    s32 mCoarse = 8;
    bool mAll = false;
};

enum class StopKind : u8
{
    eNone,
    eAbeHurt,
    eAbeDead,
    eMudokonKilled,
    ePilotFailed,
    eGoalNotReached, // the line was over and the goal not done
    eHorizon,        // the line took longer than mHorizon frames
    eMudokonGone,    // a Mudokon that was alive at the ask is not, and was not rescued
};

struct Goal final
{
    enum class Kind : u8
    {
        eLineEnd,   // done when the line is
        eSwitchSet, // done in the turn this switch is set
        eAtRest,    // done in the turn Abe stands still in the grid cell of mX (and the line is over)
        eAtRestAt,  // as eAtRest, and within mYTol of the height mY (a floor off the one he began on)
        eHanging,   // done in the turn Abe hangs from a ledge in the grid cell of mX (and the line is over)
        eAtRestOff, // done in the turn Abe stands still on none of the floors of mAvoid (and the line is over): off a Scrab's floor, or through a well
    };
    Kind mKind = Kind::eLineEnd;
    s32 mSwitch = 0;
    s32 mX = 0;
    s32 mY = 0;
    s32 mYTol = 0;
    // A range of cells: with mX2 over mX any cell from mX to mX2 will do (a ledge's whole length)
    s32 mX2 = 0;
    // With a switch goal also: the switch is set and he stands still (the lever is used, and he is back at rest)
    bool mAndRest = false;
    // eAtRestOff: the floors he is not to be on: from x to x2 at the height y
    struct Floor final
    {
        s32 mX1 = 0;
        s32 mX2 = 0;
        s32 mY = 0;
    };
    std::vector<Floor> mAvoid;
    s32 mAvoidYTol = 30;
};

// One question to the game: play mLine from the world as it is mStart frames from now (standing until then), for each start
struct Ask final
{
    std::vector<LineStep> mLine;
    Starts mStarts;
    // Frames a try may take from its start
    s32 mHorizon = 600;
    Goal mDone;
    // Frames he must stay unhurt after mDone
    s32 mSafeAfter = 30;
    // Frames after the line's end he may take to be at rest where the goal is (pulling up from a ledge, landing)
    s32 mSettle = 0;
    // Tries at most this many, then eOverBudget
    s32 mMaxTries = 64;
    // Once answered, play the chosen start's buttons for real and compare every frame with what the try saw
    bool mPlay = false;
    // The Mudokons alive when the ask is made must all be alive (or rescued) in every frame of a try: one gone is a failed try
    bool mWatchMudokons = false;
    // The first this many tries (the coarse starts) all stopped alike (the same stop, the same thing near, in the same step of the line): the line is dropped, a try of it gets nowhere
    s32 mGiveUpAlike = 5;
};

struct Answer final
{
    Verdict mVerdict = Verdict::eNoWay;
    // The chosen start frame (the middle of the longest passing run)
    s32 mStart = -1;
    // The hash (without the animation list's order) of the world before each frame of the chosen try, from the frame of the ask
    std::vector<u64> mHashes;
    // The buttons of each frame of it (zero while it stands)
    std::vector<u32> mButtons;
    // Why a start did not pass, typed. mBy is the live object nearest to Abe then (what he was hurt by, as far as a look tells)
    struct Stop final
    {
        s32 mStart = 0;
        StopKind mKind = StopKind::eNone;
        ReliveTypes mBy = ReliveTypes::eNone;
        Guid mById;
        s32 mFrame = 0;
        // The step of the line he was in (-1: still standing before it)
        s32 mPrim = -1;
    };
    std::vector<Stop> mStops;
    // Every start tried, in order, and whether it passed
    std::vector<std::pair<s32, bool>> mTried;
    // eCantAsk: why (Checkpoint::CantSaveReason)
    s32 mCantAskReason = 0;
    // Wall time of the ask, microseconds
    s64 mWallUs = 0;
    // The chosen start's run of passing starts: how many starts long, and how many coarse steps of it were seen to pass
    s32 mRunLen = 0;
    s32 mRunCoarse = 0;
};

} // namespace BotAe
