#pragma once

#include "../Moves/Pilot.hpp"
#include "../World/AbeState.hpp"
#include "GameNote.hpp"
#include "../../data_conversion/guid.hpp"
#include "../../ObjectTypes.hpp"
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class BaseMap;

class BaseAliveGameObject;
struct StateHash;

namespace Bot {

// What the Oracle is asked and what it answers (the types only: Oracle.hpp is the tries, StartSearch.hpp and LinePlayer.hpp the parts).

// A number made of others, in their order
class Mix final
{
public:
    explicit Mix(u64 first = 0) : mValue(first) {}
    Mix& Add(u64 value)
    {
        mValue = (mValue ^ value) * 0x9E3779B97F4A7C15ull; // packing: spreads the bits
        mValue ^= mValue >> 32;
        return *this;
    }
    u64 Value() const { return mValue; }

private:
    u64 mValue;
};

// What a line is made of. A hold (a script's hold or wait_frames) keeps its buttons for mPrim.mFrames turns and starts in the turn the
// step before it ended; a Pilot step (bot_do move, face, press, ...) begins in the turn after that, as bot_do does.
//
// An Until step (mUntil set) holds no button and waits for a fact of the world: the function is called each turn and reads the live game.
// It ends in the turn the fact is true, and fails the try (eFactNotTrue, naming the fact) after mUntilMax turns.
// A HoldUntil step is the same with buttons held (mUntilBits) while it waits: in the turn the fact is true they are off and the next step goes on.
// What a pilot for another body than Abe's provides (a Slig he has taken over: Bot/Moves/SligPilot): it is started with the body's state and gives the
// pad's buttons each turn from it (the body is read through Ask::mReadBody). A step with mDrive set is played like a Prim step: begun the turn after the
// step before it ended, until it is done or fails.
class BodyStep
{
public:
    virtual ~BodyStep() = default;
    virtual void Start(const AbeState& body) = 0;
    virtual PilotStatus Step(const AbeState& body, u32& bits) = 0;
};

struct LineStep final
{
    Prim mPrim;
    bool mHold = false;
    std::function<bool()> mUntil;
    std::function<bool()> mInVain; // (of a wait) it can not come true any more: the try ends there, as if the wait had run out
    s32 mUntilMax = 0;
    u32 mUntilBits = 0;
    std::string mUntilName;
    std::shared_ptr<BodyStep> mDrive; // another body's pilot (SligPilot): steers instead of mPrim

    // The same number for two steps that press the same buttons in the same game (0: it can not be told from another: it is like none)
    u64 Key() const;

    static LineStep Until(std::function<bool()> fact, s32 maxTurns, std::string name = "")
    {
        LineStep step;
        step.mUntil = std::move(fact);
        step.mUntilMax = maxTurns;
        step.mUntilName = std::move(name);
        return step;
    }

    static LineStep HoldUntil(u32 bits, std::function<bool()> fact, s32 maxTurns, std::string name = "")
    {
        LineStep step = Until(std::move(fact), maxTurns, std::move(name));
        step.mUntilBits = bits;
        return step;
    }
};

enum class Verdict : u8
{
    ePass,
    eNoWay,
    eCantAsk,
    eOverBudget,
    // The line was done and its goal true from a start, and he was then hurt (or a Mudokon lost) in the tail: no start is lost in the line itself.
    // Answer::mNever names the stopper of the tail, Answer::mReached the starts that got there.
    eCantStay,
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
    eDrivenDead,     // the body he drives (Ask::mDriven) died while it was driven, and the line did not end the possession
    eFactNotTrue,    // an Until or HoldUntil step ran out of turns (Stop::mFact names its fact)
    eKeepBroken,     // a fact the ask said must hold in every turn of the line and its tail was false (Stop::mKeep says which)
    eLeftPath,       // he is on another path or level than at the ask and the ask did not allow it (Stop::mFact says where to)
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
        eFact,      // done in the turn mFact is true (called with whether the line is over; reads the live game)
    };
    Kind mKind = Kind::eLineEnd;
    std::function<bool(bool lineOver)> mFact;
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
    // What tells this goal from another in the same world (KeptTries). 0: no try of the ask is kept; kOfItsOwn: none that came to the end of its line
    static constexpr u64 kOfItsOwn = 1;
    u64 mKey = 0;
};

// A fact that must hold in every turn of the line and of the tail after it (the follower still follows, the lever still down): the first turn
// it is false ends the try with eKeepBroken and its number
struct Keep final
{
    std::function<bool()> mHolds;
    std::string mName;
    std::function<const BaseAliveGameObject*()> mWho; // (when the game says who broke it: the Slig that has the birds scattered)
    u64 mKey = 0; // what tells it from another in the same world (0: nothing)
    bool mHarm = false; // to lose it is harm like his own (the beast he rides)
};

// Whose body the line drives. Abe's own (the default: mDriven nil) or another's, a Slig he has taken over, by its object id. The judge looks at
// BOTH: Abe unhurt always, and the driven one alive for as long as it is driven (Abe's pad moves the controlled character, so the buttons of
// the line move the Slig). A pilot for another body has to provide: (1) mReadBody, which turns the live body into the AbeState the line, the
// goal and the pilot read (place, facing, Move class, health), (2) the buttons of its Prims (its own motions), (3) the object id, for the judge.

// One question to the game: play mLine from the world as it is mStart frames from now (standing until then), for each start
struct Ask final
{
    std::vector<LineStep> mLine;
    // Note what Abe does in the first try that fails (Answer::mTrace): a row each time the step of the line, his move or his motion changes
    bool mTrace = false;
    // With it, what the game is like (read each turn) is part of a row: a change of it makes a row too
    std::function<void(GameNote&)> mTraceNote;
    Starts mStarts;
    // Frames a try may take from its start
    s32 mHorizon = 600;
    Goal mDone;
    // What mDone brought that has to be true still when the frames after it are over (a Slig he has taken over: not shot at once by another)
    std::function<bool()> mStays;
    // Whose body is driven (nil: Abe's), whether the line itself ends the possession (then the driven body's death after the line is over is
    // not a failure: in Oddysee a chant held 30 frames blows the Slig up, AliveLibAO/Slig.cpp:3380), and how its state is read (null: Abe's)
    Guid mDriven;
    bool mEndsPossession = false;
    std::function<bool()> mEndsOnlyOnce; // (null: at any time; else what the line has to have done before that death is no failure)
    std::function<AbeState(BaseMap&)> mReadBody;
    // Facts that hold in every turn of the line and its tail (see Keep)
    std::vector<Keep> mKeeps;
    // Frames he must stay unhurt after mDone
    // (below 0: the span of the starts, mStarts.mLast - mFirst: a pass is the line done AND him unhurt, and no Mudokon killed or lost, that long
    // after it, or until the path changes)
    s32 mSafeAfter = -1;
    // The line takes the floor from under him: after mDone he is watched until this is true (he stands below), whatever mSafeAfter says, and the next ask begins there
    std::function<bool()> mComesDown;
    // Frames after the line's end he may take to be at rest where the goal is (pulling up from a ledge, landing)
    s32 mSettle = 0;
    // Tries at most this many, then eOverBudget
    s32 mMaxTries = 64;
    // Once answered, play the chosen start's buttons for real and compare every frame with what the try saw
    bool mPlay = false;
    // The Mudokons alive when the ask is made must all be alive (or rescued) in every frame of a try: one gone is a failed try
    bool mWatchMudokons = true;
    // Health that one of these takes from him ends the try as hurt, also where nobody has to be saved (their TLVs): something on offer kills them, so he does not go through their bites
    std::vector<Guid> mMindsBitesOf;
    // The first start tried is "go now": if it passes it is the answer, one try (the later starts are only for when it fails)
    bool mGoNow = false;
    // False: a try that takes him to another path or level fails (eLeftPath). True: the ask is about leaving (an exit), and the path
    // change ends the tail as a pass.
    bool mMayLeavePath = true;
    // The ask to put from the world where this line's goal is first true (the Oracle keeps that world as a second base): the next action of the plan,
    // asked before this line is played. Its answer is Answer::mThenAnswer; it is played (mPlay) only when that passes.
    std::shared_ptr<Ask> mThen;
    // Or the next ask is made when its time has come, by reading the world as it is some frames after the goal (its tail played: what the line set going has had
    // time to happen). First with no answer; then, as long as they have no way, with the answer to the last one, from the same world again. Null at first: there is
    // nothing to ask, the line is played; null later: there is no more to ask, it is not
    std::function<std::shared_ptr<Ask>(const struct Answer*)> mMakeThen;
    // The asks of mMakeThen begin where the goal is first true, as the one of mThen does, and not after the tail: he is as good as dead if he stands there that long
    bool mThenAtGoal = false;
    // He can not stay where the line ends: with nothing to ask there it has no way on, and is not played. A next ask with it fails when no ask of its own passes, and the
    // mMakeThen of the ask before it is asked for another
    bool mOnlyWithThen = false;
    // As a next ask with a next ask of its own: once the whole chain has passed, its chosen try is played on with the line before it, button for button as
    // the look-ahead saw it, and is not asked again in hand (a moment that is a matter of frames is gone by the time he could ask). Only for what leaves him
    // where he stands
    bool mPlayOn = false;
};

struct Answer final
{
    // The answer to Ask::mThen (null: none was asked)
    std::shared_ptr<Answer> mThenAnswer;
    Verdict mVerdict = Verdict::eNoWay;
    // The frames the game played to answer (every try's): what a budget counts
    u64 mFrames = 0;
    // The chosen start frame (the middle of the longest passing run)
    s32 mStart = -1;
    // The hash (without the animation list's order) of the world before each frame of the chosen try, from the frame of the ask
    std::vector<u64> mHashes;
    std::shared_ptr<std::vector<StateHash>> mParts; // the same with what each is made of (RELIVE_ORACLE_PARTS only: it names a difference)
    // The buttons of each frame of it (zero while it stands)
    std::vector<u32> mButtons;
    // The same as far as the world its next ask began in (empty: it had none)
    std::vector<u32> mToTheNextAsk;
    // Why a start did not pass, typed. mBy/mById is the object the GAME says took the health (BaseAliveGameObject::mHurtBy, written by the
    // victim's VTakeDamage: a bullet's shooter, a mine, a saw, a Scrab itself). Where the game has none: mHow names it ("fall", "pit", "gas"),
    // else both are empty. Nothing is guessed from what stands near him.
    struct Stop final
    {
        s32 mStart = 0;
        StopKind mKind = StopKind::eNone;
        ReliveTypes mBy = ReliveTypes::eNone;
        Guid mById;
        Guid mByTlv; // the TLV of the thing (a saw, an electric wall, a dropper, a mine), else the same as mById: what the map knows it by
        const char* mHow = "";
        s32 mFrame = 0;
        // The step of the line he was in (-1: still standing before it)
        s32 mPrim = -1;
        // eKeepBroken: the number of the fact in Ask::mKeeps
        s32 mKeep = -1;
        // Where Abe stood when it stopped (the world pixels and the half-scale floor): what a cell of the map is found by
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        bool mHangs = false; // his hands were on a ledge
        // The line was done and its goal true before it (a stop in the tail)
        bool mInTail = false;
        // eFactNotTrue, eKeepBroken: the name given to the fact; ePilotFailed: the pilot's own reason; eLeftPath: where to
        std::string mFact;
        bool mHarm = false; // eKeepBroken: Keep::mHarm of it
        // It was the end of him, of the body he drives or of what must not be lost, or it hurt him
        bool Harms() const { return mHarm || mKind == StopKind::eAbeDead || mKind == StopKind::eAbeHurt || mKind == StopKind::eDrivenDead; }
    };
    std::vector<Stop> mStops;
    // Of the first failed try, if the ask wanted it: what Abe did, a row for each change of the step of the line, his move or his motion
    struct TraceRow final
    {
        s32 mStart = 0;
        s32 mTurn = 0; // turns since the ask's world
        s32 mX = 0;
        s32 mY = 0;
        Move mMove = Move::eIdle;
        s16 mMotion = 0;
        s32 mStep = -1;
        GameNote mNote;
    };
    std::vector<TraceRow> mTrace;
    // The same of the first try of each kind of stop and each kind of thing that did it (the first failed one may have ended otherwise: then what killed him,
    // or where a wait ran out, was never seen)
    struct KindTrace final
    {
        StopKind mKind = StopKind::eNone;
        ReliveTypes mBy = ReliveTypes::eNone;
        std::vector<TraceRow> mRows;
    };
    std::vector<KindTrace> mKindTraces;
    // The frames of the line: the buttons and hashes of a pass end there (start + the line's turns), not with the tail it was judged by
    s32 mLineLen = 0;
    // Starts whose line was done and goal true, and then failed in the tail
    std::vector<s32> mReached;
    // Every start tried, in order, and whether it passed
    std::vector<std::pair<s32, bool>> mTried;
    // Never as it is (eNoWay with stops): what stopped most of the tries, and the key it holds under: the answer is kept until
    // Oracle::KeyOfStopper(mType, mId) gives another key (the stopper moved, woke, was taken over or is gone). mType eNone: nothing named.
    struct Never final
    {
        ReliveTypes mType = ReliveTypes::eNone;
        Guid mId;
        // (when mType is eNone: how he died, as Stop::mHow)
        const char* mHow = "";
        u64 mKey = 0;
        // The starts that were tried: the first, the last, the step between the coarse ones, and how many. A never from a coarse grid is not
        // proven for the starts in between, and the reader must not take it so.
        s32 mFirstTried = -1;
        s32 mLastTried = -1;
        s32 mStepTried = 0;
        s32 mTries = 0;
    };
    Never mNever;
    // Wall time of the ask, microseconds
    s64 mWallUs = 0;
    // The chosen start's run of passing starts: how many starts long, and how many coarse steps of it were seen to pass
    s32 mRunLen = 0;
    s32 mRunCoarse = 0;
};

} // namespace Bot
