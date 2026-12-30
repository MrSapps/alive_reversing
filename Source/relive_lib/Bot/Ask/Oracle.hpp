#pragma once

#include <utility>

#include "AskTypes.hpp"
#include "KeptTries.hpp"
#include "LinePlayer.hpp"
#include "StartSearch.hpp"
#include "Checkpoint.hpp"
#include "../World/GameView.hpp"
#include "../../StateHash.hpp"
#include <chrono>
#include <string>
#include <vector>

class BaseMap;

namespace Bot {

static const u64 kNotHashed = 0; // packing: a frame of the recorded line whose hash was not taken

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
        // Tries answered from memory (KeptTries); with RELIVE_ORACLE_COMPARE they are played too, and those that came out differently counted
        u32 mKept = 0;
        u32 mKeptDiffs = 0;
        // Microseconds: the restores (from the load until the world is back), the hash that checks each, the asks as a whole
        u64 mRestoreUs = 0;
        u64 mRestoreHashUs = 0;
        u64 mAskUs = 0;
    };
    // The oracle gave up (a restore that never came back): nothing is asked of it any more
    bool Broken() const
    {
        return mWatch.mBroken;
    }
    // Set when a rewind was not exact (the restored world is not the one saved, or a chosen line played again came out differently): the first one ends the run
    // The world the last ask was made in, for good: the next ask saves its own
    Checkpoint TakeBase()
    {
        return std::exchange(mBase.mCheckpoint, Checkpoint());
    }
    bool WasPlayed() const { return mAsk.mPlay && mAnswer.mVerdict == Verdict::ePass && !mState.mSkipPlay; }
    const std::string& RewindFault() const
    {
        return mRewindFault;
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
    // How many killed are no killing of this try's: those before it, and in a path that sets the count anew as he comes in (accounts, GameSide::AccountsForOnTheWayIn), all who were
    // left behind for good
    static s32 KilledBefore(s32 killedAtStart, s32 rescuedAtStart, bool cameIn, s32 accounts);
    // Health went to one whose bites the ask minds (Ask::mMindsBitesOf): the game names who took it. Not in the tail: the line is done there, and where he goes from its end
    // is the next action's try, which minds them itself
    static bool BittenByOneHeMinds(const std::vector<Guid>& minded, bool named, const Guid& by, s32 healthNow, s32 healthBefore, bool inTail);
    static StopKind Judge(bool abeValid, bool abeDead, s32 healthNow, s32 healthAtStart, s32 killedNow, s32 killedAtStart, bool mindsMudokons = true);
    // What a never (Answer::mNever) holds under: the stopper's type and id, whether it is gone, and the screen it is on (200 px wide steps of its
    // x) and whether it is the one the player controls. A moving or a woken stopper is not the same key; 0 when it is not in the world.
    static u64 KeyOfStopper(ReliveTypes type, const Guid& id, const char* how = "");
    // The driven body's verdict for one frame: eDrivenDead when it is wanted, was seen alive under control (its health is 0 through the first 30
    // frames of a possession: AliveLibAO/Slig.cpp:4160), was not let go alive, is dead now, and the line has not ended the possession
    // The frames a pass plays: the frames before the start, and the line's turns (to the later of its end and its goal). The tail it was judged by
    // is not played: the bot goes on from the line.
    static s32 PlayLength(s32 start, s32 endTurn, s32 goalTurn);
    // Whether a stop is in the tail: the line was done and its goal true before it
    static bool InTail(bool goalDone, bool lineOver);
    // The stop is named by what killed a Mudokon in this try: a Mudokon killed, or a kept fact broken that names nobody itself (one that is dead follows no more)
    static bool NamedByTheKilled(StopKind kind, bool keepNamesWho, bool killed);
    // The answer when no start passed: eCantStay when a start got through the line to its goal and was hurt after, else eNoWay (eOverBudget first)
    static Verdict NoStartVerdict(bool overBudget, bool anyReachedTheGoal);
    static StopKind JudgeDriven(bool driven, bool seenControlled, bool released, bool alive, bool lineOver, bool lineEndsPossession);
    // The number of the first of the kept facts that is false now AFTER it was true, -1 when none is. A fact counts from the first turn it is
    // true (one that is false from the start, as "following" before he says "follow me", is not broken yet); seenTrue holds that, per fact.
    void NoteTrace(const AbeState& abe);
    static s32 FirstBrokenKeep(const std::vector<Keep>& keeps, std::vector<bool>& seenTrue);
    // Whether a Mudokon that was alive at the ask is lost: gone from the world and not rescued. Only on the screen of the ask: on another the
    // Mudokons of the first are not loaded (unloaded is not gone), and there a death is told by the killed count alone (Judge). The game has no
    // other word on a Mudokon it has unloaded.
    static bool MudokonsLost(bool sameScreen, s32 liveNow, s32 rescuedSince, s32 liveAtStart);
    // How many asks may come before the one asked (a chain of Ask::mThen): the next ask of the last of them is not asked
    static constexpr std::size_t kChainDeep = 3;
    // Whether the ask in hand may have a next ask of its own, so many being before it
    static bool MayGoOn(std::size_t before) { return before < kChainDeep; }
    // The buttons of a chain that passed: the first line as far as the world its next ask began in, then each next ask that is played on with it (Ask::mPlayOn)
    // as far as its own next ask, in their order; the first that is not ends it. Empty: none is, and the first line is played as it is
    static std::vector<u32> ChainButtons(const std::vector<u32>& first, const std::vector<std::pair<bool, std::vector<u32>>>& links);
    // What a stop's mBy was, in words ("" for what does not hurt him)
    static const char* TypeName(ReliveTypes type);
    // How Abe died where the game has no object that hurt him, from the motion he died in: "pit" (the death drop), "fall" (landing from too
    // high), "gas" (poison gas), else "". The motion is Abe's own (Oddysee's).
    static const char* DeathWithoutObject(s16 motion);
    static BaseAliveGameObject* FindObject(const Guid& id);
    // What watches for a chant (an orb, a claw) and broke off his, and the step of the line he was in (-1: nothing did)
    struct Struck final
    {
        ReliveTypes mType = ReliveTypes::eNone;
        Guid mId;
        Guid mTlvId;
        s32 mIn = -1;
    };
    // It struck him in this very turn. (What is noted at him stays noted: later it is not of the step he is in then)
    static bool StruckNow(ReliveTypes by, u32 frame, u32 now);
    // He died in the very wait in which his chant was broken off: that is why he still stood there (what killed him, a Slig's grenade, may be nobody's the game names)
    static bool DiedStruck(const Answer::Stop& stop, const Struck& struck);
    // What the game says hurt the victim since the ask began (its mHurtBy), or none
    static bool HurtByOf(const BaseAliveGameObject* pVictim, u32 sinceFrame, ReliveTypes& type, Guid& id, Guid& tlvId);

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
        u64 mFramesAtBegin = 0; // the count of played frames when the ask began
        s32 mHealth = 0;
        s32 mKilled = 0;
        s32 mRescued = 0;
        // (the Mudokons are counted only while Abe is on the screen the ask was made on: those of the screens left are unloaded)
        s32 mCamera = 0;
        s32 mLevel = 0;
        s32 mPath = 0;
        s32 mMudokons = 0;
        std::chrono::steady_clock::time_point mT0;
        std::chrono::steady_clock::time_point mRestoreT0;
    };
    // The world at the start the last try began at, where the next start from there goes on
    struct Chain final
    {
        Checkpoint mCheckpoint;
        s32 mStart = -1;
        // The start it would stand at had every try been played (some are answered from memory): the tries go on from there, and are counted so
        s32 mAsIf = -1;
        StateHash mParts;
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
        s32 mFrom = 0; // it goes on from this start (Chain::mAsIf): when the world is put back at an earlier one the frames up to it are only stood through
        std::shared_ptr<const KeptTries::Try> mExpected; // (RELIVE_ORACLE_COMPARE: what is kept of it)
        s32 mFromChain = 0;
        s32 mTurns = 0;
        u32 mLastFrame = 0;
        bool mHaveLastFrame = false;
        LineProgress mLine;
        std::vector<Answer::TraceRow> mTrace; // this try, kept if it fails first
        GameNote mNote; // of this turn
        LinePlayer mPlayer;
        std::vector<u32> mButtons;
        std::vector<bool> mKeepSeen;
        // eLeftPath: where he was when it ended
        std::string mLeftTo;
        // The driven body: seen alive under control, and let go alive (control back to Abe)
        bool mDrivenSeen = false;
        bool mDrivenReleased = false;
        // Where Abe stood in the last turn judged (the stop's place)
        s32 mAbeX = 0;
        s32 mAbeY = 0;
        bool mAbeHalf = false;
        bool mAbeHangs = false;
        // The health bees took from him in this try: a sting neither stops nor turns him and the health comes back; only the last of several kills, and that is a stop
        s32 mStung = 0;
        s32 mHealthSeen = 0;
        Struck mStruck;
    };
    // The chosen start played again from the ask's world, every frame's hash kept (and its buttons)
    struct Recording final
    {
        bool mOn = false;
        std::vector<u64> mHashes;
        std::vector<StateHash> mParts; // (NamesDifferences only)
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
        bool mOverBudget = false;
        bool mFinalRestore = false;
        bool mWorldAtBase = false;
        bool mToBase = false;
        // A line with a next ask (Ask::mThen) passed: the world is put back at its goal, where that ask begins. The next ask failed: the line is not played.
        bool mBeginThen = false;
        bool mBeginNextThen = false; // the next ask had no way: the one after it (Ask::mMakeThen) begins from the same world
        bool mSkipPlay = false;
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
    bool SkipsAMovie(BaseMap& map, bool betweenFrames);
    bool mSkipKey = false;
    void BeginRun(s32 fromOffset);
    void EndTry(BaseMap& map, bool pass, StopKind kind, s32 keep = -1);
    Answer::Stop StopOf(StopKind kind, s32 keep = -1) const;
    // KeptTries.cpp
    bool WantsTrace(const Answer::Stop& stop) const;
    void NoteFailed(const Answer::Stop& stop, const std::vector<Answer::TraceRow>& trace);
    bool TakeKept();
    void KeepTry(bool pass, bool traced);
    void EndRecording(BaseMap& map, bool pass, StopKind kind);
    // The turn of the line itself: false when the try ended in it
    bool LineTurn(BaseMap& map, const AbeState& abe, u32& bits);
    bool StopsFor(BaseMap& map, const AbeState& abe);
    bool GoalHolds(const AbeState& abe, bool lineOver) const;
    // Oracle.cpp
    void Finish(BaseMap& map);
    void NameTheStopper();
    // Puts the base (or the chain) checkpoint back. final: the last restore of the ask, which leaves the world as the ask found it
    void StartRestore(BaseMap& map, bool toBase, bool final);
    void PlayTurn(BaseMap& map, bool betweenFrames);
    bool Watchdog(BaseMap& map);
    void StepTryStart(BaseMap& map, bool betweenFrames);
    void StepRestoring(BaseMap& map, bool betweenFrames);
    void StepPhase(BaseMap& map, bool betweenFrames);
    // The ask is made from the world as it is: its base is saved and the first start is tried (Begin, and the ask of Ask::mThen)
    void BeginSearch(BaseMap& map);
    // The world at the end of the line that passed is where the next ask (Ask::mThen) begins; its end puts the first base back and answers
    void KeepTheEnd(BaseMap& map);
    void BeginThen(BaseMap& map);
    void BeginNextThen(BaseMap& map);
    void FinishThen(BaseMap& map);
    void NothingComesAfterIt(BaseMap& map);
    std::shared_ptr<Answer> BackToTheOneBefore();

    Phase mPhase = Phase::eIdle;
    Ask mAsk;
    Answer mAnswer;
    Counters mCount;
    std::string mRewindFault;
    StateHash mBaseParts;      // the world of the decision, per object: names what differs when a restore is not exact
    u64 mBasePartsFrame = ~0ull;
    u64 mBasePartsHash = 0;
    StartSearch mSearch;
    Base mBase;
    Chain mChain;
    Try mTry;
    Recording mRec;
    Play mPlay;
    AskState mState;
    Watch mWatch;
    KeptTries mKept;
    bool mGoesOn = false; // the world is as the next phase wants it: it is taken in the same turn
    // An ask that came before while its next ask (Ask::mThen) is asked: its base, its answer, the ask itself. The first of the chain first: a next ask may have
    // a next ask of its own (kChainDeep at most), and each begins in the world the one before ended in
    struct Link final
    {
        Base mBase;
        Answer mAnswer;
        Ask mAsk;
    };
    std::vector<Link> mOuter;
    std::size_t mKeptTurns = 0; // the buttons the recorded try had played when that world was kept
    bool mEndSaved = false; // the world where the recorded line's goal is first true is kept in mChain
};

} // namespace Bot
