#pragma once

#include "AskTypes.hpp"
#include "LinePlayer.hpp"
#include "StartSearch.hpp"
#include "../Checkpoint.hpp"
#include "../GameView.hpp"
#include "../../StateHash.hpp"
#include <chrono>
#include <string>
#include <vector>

class BaseMap;

namespace BotAe {

// Asking the game instead of modelling it: a LINE (a fixed list of what Abe does) is tried from a save of the world, from
// several start frames (stand that many frames, then the line), and the game says which starts leave him and the Mudokons
// unhurt and get the goal done. Only the Pilot runs in a try: no planning, no reflexes, no log.
//
// The Oracle is the tries against the game, one step per main loop turn; LinePlayer (the turns of a line) and StartSearch (which start
// to try next, and which passing start to take) are free of the game and tested alone. The files: Oracle.cpp (an ask, its phases),
// OracleTry.cpp (one turn of a try, its end), OracleJudge.cpp (what a stop is called, whether the goal holds).
class Oracle final
{
public:
    // Takes the checkpoint of the world as it is: call it in a turn between frames. Refused: the answer is eCantAsk.
    void Begin(BaseMap& map, const Ask& ask);
    // Once per main loop turn while Active(). It sets the pad itself.
    void Step(BaseMap& map, bool betweenFrames);
    bool Active() const
    {
        return mPhase != Phase::eIdle && mPhase != Phase::eDone;
    }
    // Tries are being made (not the chosen one played for real)
    bool Trying() const
    {
        return Active() && mPhase != Phase::ePlay;
    }
    s32 PhaseNumber() const
    {
        return static_cast<s32>(mPhase);
    }
    bool Answered() const
    {
        return mPhase == Phase::eDone;
    }
    const Answer& Result() const
    {
        return mAnswer;
    }
    struct Counters final
    {
        u32 mAsks = 0;
        u32 mTries = 0;
        u32 mRestores = 0;
        // After a restore the world is not the one saved
        u32 mRestoreDiffs = 0;
        // A frame of the chosen start played for real is not the frame the try saw, or the chosen start played again is not the same try
        u32 mPredictionDiffs = 0;
        u32 mCantAsk = 0;
        u32 mOverBudget = 0;
        u64 mFrames = 0;
        // The start chosen as the middle of a run of passes (not itself tried) failed when it was played: another is chosen
        u32 mInferredFails = 0;
        // A try or a restore that went on far too long was let go
        u32 mWatchdog = 0;
    };
    // The oracle gave up (a restore that never came back): nothing is asked of it any more
    bool Broken() const
    {
        return mWatch.mBroken;
    }
    const Counters& Count() const
    {
        return mCount;
    }
    // The buttons of the frame of the real run the last Step played (the chosen try, played for real): false when it played none
    bool TakePlayedInput(u32& bits)
    {
        bits = mPlay.mBits;
        const bool had = mPlay.mNow;
        mPlay.mNow = false;
        return had;
    }
    std::string ReportLine() const;
    // The frame a try's verdict is judged by: Abe hurt (his health under what it was), dead, a Mudokon killed. A pure function so it can be tested.
    static StopKind Judge(bool abeValid, bool abeDead, s32 healthNow, s32 healthAtStart, s32 killedNow, s32 killedAtStart);
    // Whether the first n tries all stopped alike (nothing passed): then the rest of that line is not worth the tries
    static bool Alike(const std::vector<Answer::Stop>& stops, s32 tries, s32 n);
    // What a stop's mBy was, in words ("" for what does not hurt him)
    static const char* TypeName(ReliveTypes type);
    // Whether it is one of the things that hurt him (the ones TypeName has a name for)
    static bool DangerousType(ReliveTypes type);

private:
    enum class Phase : u8
    {
        eIdle,
        eTryStart,
        eRestoring,
        eRun,
        eRecordStart,
        ePlay,
        eDone,
    };
    // The world the ask was made in: its checkpoint and what a try is judged against
    struct Base final
    {
        Checkpoint mCheckpoint;
        u32 mFrame = 0;
        u64 mHash = 0;
        s32 mHealth = 0;
        s32 mKilled = 0;
        s32 mRescued = 0;
        // (the Mudokons are counted only while Abe is on the screen the ask was made on: those of the screens left are unloaded)
        s32 mCamera = 0;
        s32 mMudokons = 0;
        std::chrono::steady_clock::time_point mT0;
    };
    // The world at the start the last try began at, where the next start from there goes on
    struct Chain final
    {
        Checkpoint mCheckpoint;
        s32 mStart = -1;
        u64 mHash = 0;
    };
    // How far the line of the try under way has got
    struct LineProgress final
    {
        bool mBegun = false;
        bool mOver = false;
        s32 mEndTurn = 0;
        bool mGoalDone = false;
        s32 mGoalTurn = 0;
        s32 mTurns = 0;
    };
    // The try under way: its start, the frame offset the world is at from the ask's, turns since the restore, the buttons played
    struct Try final
    {
        s32 mStart = 0;
        s32 mFromChain = 0;
        s32 mTurns = 0;
        u32 mLastFrame = 0;
        bool mHaveLastFrame = false;
        LineProgress mLine;
        LinePlayer mPlayer;
        std::vector<u32> mButtons;
    };
    // The chosen start played again from the ask's world, every frame's hash kept (and its buttons)
    struct Recording final
    {
        bool mOn = false;
        std::vector<u64> mHashes;
        std::vector<StateHash> mStates;
    };
    // The chosen start played for real: the frame it is at, and the buttons of the last
    struct Play final
    {
        s32 mIdx = 0;
        bool mNow = false;
        u32 mBits = 0;
    };
    struct AskState final
    {
        s32 mTries = 0;
        bool mGaveUp = false;
        bool mOverBudget = false;
        bool mFinalRestore = false;
        bool mWorldAtBase = false;
        bool mToBase = false;
    };
    // Main loop turns in this phase: a try that goes on for ever is let go
    struct Watch final
    {
        s32 mPhaseTurns = 0;
        Phase mPhaseSeen = Phase::eIdle;
        bool mBroken = false;
    };

    // OracleTry.cpp
    void RunTurn(BaseMap& map);
    void BeginRun(s32 fromOffset);
    void EndTry(BaseMap& map, bool pass, StopKind kind);
    void NoteStop(StopKind kind);
    void EndRecording(BaseMap& map, bool pass, StopKind kind);
    // The turn of the line itself: false when the try ended in it
    bool LineTurn(BaseMap& map, const AbeState& abe, u32& bits);
    bool StopsFor(BaseMap& map, const AbeState& abe);
    bool GoalHolds(const AbeState& abe, bool lineOver) const;
    // Oracle.cpp
    void Finish(BaseMap& map);
    // Puts the base (or the chain) checkpoint back. final: the last restore of the ask, which leaves the world as the ask found it
    void StartRestore(BaseMap& map, bool toBase, bool final);
    void PlayTurn(BaseMap& map, bool betweenFrames);
    bool Watchdog(BaseMap& map);
    void StepTryStart(BaseMap& map, bool betweenFrames);
    void StepRestoring(BaseMap& map, bool betweenFrames);

    Phase mPhase = Phase::eIdle;
    Ask mAsk;
    Answer mAnswer;
    Counters mCount;
    StartSearch mSearch;
    Base mBase;
    Chain mChain;
    Try mTry;
    Recording mRec;
    Play mPlay;
    AskState mState;
    Watch mWatch;
};

} // namespace BotAe
