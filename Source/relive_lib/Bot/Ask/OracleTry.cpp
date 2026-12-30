#include "Oracle.hpp"
#include "../../MudokonCounts.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include "../World/GameSide.hpp"
#include "../../BaseMap.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace Bot {

// RELIVE_ORACLE_PARTS=1: every frame of a line that is recorded keeps its parts, so that a play that goes another way says what is different (slow: for looking for a fault)
static bool NamesDifferences()
{
    static const bool on = std::getenv("RELIVE_ORACLE_PARTS") != nullptr;
    return on;
}

void Oracle::BeginRun(s32 fromOffset)
{
    BaseAliveGameObject::MudokonKilledBy() = {};
    // (all of it but the start: what one try saw is nothing to the next)
    Try begun;
    begun.mStart = mTry.mStart;
    begun.mFrom = mTry.mFrom;
    begun.mExpected = mTry.mExpected;
    mTry = std::move(begun);
    mTry.mFromChain = fromOffset;
    if (mRec.mOn)
    {
        mRec.mHashes.clear();
        mRec.mParts.clear();
    }
    mPhase = Phase::eRun;
}

// Why the try stopped, and by what: the object the game says took the health (BaseAliveGameObject::mHurtBy of Abe, of the Mudokon that was
// killed, or of the body he drives), else how he died where there is no object ("fall", "pit", "gas"), else nothing named. Nothing is guessed.
Answer::Stop Oracle::StopOf(StopKind kind, s32 keep) const
{
    Answer::Stop stop;
    stop.mKeep = keep;
    stop.mStart = mTry.mStart;
    stop.mKind = kind;
    stop.mInTail = InTail(mTry.mLine.mGoalDone, mTry.mLine.mOver);
    stop.mFact = kind == StopKind::eFactNotTrue ? mTry.mPlayer.TimedOutFact() : kind == StopKind::eLeftPath ? mTry.mLeftTo : kind == StopKind::ePilotFailed ? mTry.mPlayer.Why() : keep >= 0 ? mAsk.mKeeps[static_cast<std::size_t>(keep)].mName : std::string();
    stop.mHarm = keep >= 0 && mAsk.mKeeps[static_cast<std::size_t>(keep)].mHarm;
    stop.mFrame = mTry.mFromChain + mTry.mTurns;
    stop.mPrim = mTry.mLine.mBegun ? mTry.mPlayer.Index() : -1;
    stop.mX = mTry.mAbeX;
    stop.mY = mTry.mAbeY;
    stop.mHalf = mTry.mAbeHalf;
    stop.mHangs = mTry.mAbeHangs;
    BaseAliveGameObject* pVictim = nullptr;
    // (what never came true because something struck him in the wait, an orb that broke his chant off, is that thing's doing)
    const bool abeDied = kind == StopKind::eAbeHurt || kind == StopKind::eAbeDead;
    if (abeDied || kind == StopKind::eFactNotTrue)
    {
        pVictim = GameSide::Now().Abe();
    }
    else if (stop.mHarm)
    {
        pVictim = GameSide::Now().TheMount();
    }
    else if (kind == StopKind::eDrivenDead)
    {
        pVictim = FindObject(mAsk.mDriven);
        stop.mX = pVictim ? FP_GetExponent(pVictim->mXPos) : stop.mX; // (where it was)
        stop.mY = pVictim ? FP_GetExponent(pVictim->mYPos) : stop.mY;
    }
    const BaseAliveGameObject::HurtBy& killer = BaseAliveGameObject::MudokonKilledBy();
    if (NamedByTheKilled(kind, keep >= 0 && mAsk.mKeeps[static_cast<std::size_t>(keep)].mWho, killer.mSet))
    {
        stop.mBy = killer.mType;
        stop.mById = killer.mId;
        stop.mByTlv = killer.mTlvId;
    }
    if (kind == StopKind::eKeepBroken && keep >= 0 && mAsk.mKeeps[static_cast<std::size_t>(keep)].mWho)
    {
        const BaseAliveGameObject* pWho = mAsk.mKeeps[static_cast<std::size_t>(keep)].mWho();
        stop.mBy = pWho ? pWho->Type() : ReliveTypes::eNone;
        stop.mById = pWho ? pWho->mBaseGameObjectId : Guid{};
        stop.mByTlv = pWho ? pWho->VTlvId() : Guid{};
    }
    if (!HurtByOf(pVictim, mBase.mFrame, stop.mBy, stop.mById, stop.mByTlv) && abeDied && pVictim)
    {
        stop.mHow = DeathWithoutObject(pVictim->VGetMotion(eMotionType::eCurrentMotion));
    }
    if (DiedStruck(stop, mTry.mStruck))
    {
        stop.mBy = mTry.mStruck.mType;
        stop.mById = mTry.mStruck.mId;
        stop.mByTlv = mTry.mStruck.mTlvId;
    }
    // (what he waited for in vain while his beast was at its honey is the doing of what it eats at)
    const BaseGameObject* pHolds = kind == StopKind::eFactNotTrue && stop.mBy == ReliveTypes::eNone ? GameSide::Now().WhatHoldsTheMount() : nullptr;
    if (pHolds)
    {
        stop.mBy = pHolds->Type();
        stop.mById = pHolds->mBaseGameObjectId;
        stop.mByTlv = pHolds->VTlvId();
    }
    stop.mByTlv = GameSide::Now().MakerOf(stop.mBy, stop.mById, stop.mByTlv);
    return stop;
}

// The chosen start played again from the ask's world ended. The middle of a run of passing starts is not itself tried (only the ends
// and the coarse starts are), so a start that fails here was inferred, not asked: it is marked as failed and the choice is made again.
// One that was tried and passed and now fails is a real difference between a try and its replay.
void Oracle::EndRecording(BaseMap& map, bool pass, StopKind kind)
{
    if (!pass)
    {
        if (mSearch.WasTriedPassing(mTry.mStart))
        {
            mCount.mPredictionDiffs++;
            if (mRewindFault.empty())
            {
                mRewindFault = "the chosen start " + std::to_string(mTry.mStart) + " passed, and played again it did not (stop " + std::to_string(static_cast<s32>(kind)) + " at frame " + std::to_string(mTry.mFromChain + mTry.mTurns) + ")";
            }
            LOG_ERROR("[oracle] the chosen start %d passed, and played again it did not (stop %d at frame %d)", mTry.mStart, static_cast<s32>(kind), mTry.mFromChain + mTry.mTurns);
        }
        else
        {
            mCount.mInferredFails++;
        }
        mSearch.Result(mTry.mStart, false);
        mRec.mOn = false;
        Finish(map);
        return;
    }
    // (the frames of the line only: the tail was the judge's, the bot goes on from the line's end)
    mAnswer.mLineLen = PlayLength(mTry.mStart, mTry.mLine.mEndTurn, mTry.mLine.mGoalTurn);
    const std::size_t len = static_cast<std::size_t>(std::max(0, mAnswer.mLineLen));
    mAnswer.mHashes = mRec.mHashes;
    mAnswer.mParts = NamesDifferences() ? std::make_shared<std::vector<StateHash>>(mRec.mParts) : nullptr;
    mAnswer.mHashes.resize(std::min(mAnswer.mHashes.size(), len + 1));
    mAnswer.mButtons = mTry.mButtons;
    mAnswer.mButtons.resize(std::min(mAnswer.mButtons.size(), len));
    // (nothing is asked from the end of the game)
    if ((mAsk.mComesDown ? mAsk.mThen || mAsk.mMakeThen : mAsk.mMakeThen && !mAsk.mThenAtGoal) && Checkpoint::CanSave(map) && !GameView::GameEnds())
    {
        KeepTheEnd(map);
    }
    if ((mAsk.mThen || mAsk.mMakeThen) && mEndSaved)
    {
        // The next ask is made from the world where this line's goal was first true (or its tail over): it is put back there (mChain), then that ask begins
        mAnswer.mToTheNextAsk.assign(mTry.mButtons.begin(), mTry.mButtons.begin() + static_cast<std::ptrdiff_t>(std::min(mKeptTurns, mTry.mButtons.size())));
        StartRestore(map, false, false);
        mState.mBeginThen = true;
        return;
    }
    // (no world was kept at its end: the game is over there, or can not be saved. What is played on with the line before it is played all the same)
    mAnswer.mToTheNextAsk = mAsk.mPlayOn ? mAnswer.mButtons : std::vector<u32>();
    FinishThen(map); // (it is the last of its chain, or alone: the first base is put back)
}

// The world as it is now is where the next ask begins
void Oracle::KeepTheEnd(BaseMap& map)
{
    mChain.mCheckpoint.Save(map);
    mChain.mParts = StateHash::Compute(map, true); mChain.mHash = mChain.mParts.mTotalNoAnimOrder;
    mChain.mStart = -2;
    mKeptTurns = mTry.mButtons.size();
    mEndSaved = true;
}

void Oracle::EndTry(BaseMap& map, bool pass, StopKind kind, s32 keep)
{
    Input().mAutomationInput = 0;
    bool traced = false;
    if (!pass)
    {
        const Answer::Stop stop = StopOf(kind, keep);
        traced = WantsTrace(stop);
        NoteFailed(stop, mTry.mTrace);
    }
    if (mRec.mOn)
    {
        EndRecording(map, pass, kind);
        return;
    }
    KeepTry(pass, traced);
    mSearch.Result(mTry.mStart, pass);
    mCount.mTries++;
    mState.mTries++;
    mPhase = Phase::eTryStart;
}

// Whether Abe is hurt or dead, or a Mudokon killed or lost: the try ends. True when it did.
bool Oracle::StopsFor(BaseMap& map, const AbeState& abe)
{
    mTry.mAbeX = abe.mX;
    mTry.mAbeY = abe.mY;
    mTry.mAbeHalf = abe.mHalfScale;
    mTry.mAbeHangs = abe.Hangs();
    const MudokonCounts counts = MudokonCounts::Read();
    const BaseAliveGameObject::HurtBy& by = GameSide::Now().Abe()->mHurtBy;
    const s32 before = mTry.mHealthSeen > 0 ? mTry.mHealthSeen : mBase.mHealth;
    if (by.mSet && by.mFrame >= mBase.mFrame && by.mType == ReliveTypes::eBeeSwarm && abe.mHealthFp < before)
    {
        mTry.mStung += before - abe.mHealthFp;
    }
    const bool bitten = BittenByOneHeMinds(mAsk.mMindsBitesOf, by.mSet && by.mFrame >= mBase.mFrame, by.mTlvId, abe.mHealthFp, before, InTail(mTry.mLine.mGoalDone, mTry.mLine.mOver));
    mTry.mHealthSeen = abe.mHealthFp;
    if (by.mSet && StruckNow(by.mType, by.mFrame, sGnFrame))
    {
        mTry.mStruck = {by.mType, by.mId, by.mTlvId, mTry.mLine.mBegun ? mTry.mPlayer.Index() : -1};
    }
    const bool cameIn = abe.mValid && (abe.mLevel != mBase.mLevel || abe.mPath != mBase.mPath);
    BinaryPath* pPath = cameIn ? map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath)) : nullptr;
    const s32 killedBefore = KilledBefore(mBase.mKilled, mBase.mRescued, cameIn, pPath ? GameSide::Now().AccountsForOnTheWayIn(*pPath) : 0);
    const StopKind judged = Judge(abe.mValid, abe.mMove == Move::eDead, std::min(abe.mHealthFp + mTry.mStung, mBase.mHealth), mBase.mHealth, counts.mKilled, killedBefore, mAsk.mWatchMudokons);
    const StopKind kind = judged == StopKind::eNone && bitten ? StopKind::eAbeHurt : judged;
    if (kind != StopKind::eNone)
    {
        EndTry(map, false, kind);
        return true;
    }
    // The body he drives (a Slig taken over): alive while driven, until the line lets it go
    if (!(mAsk.mDriven == Guid{}))
    {
        const BaseAliveGameObject* pDriven = FindObject(mAsk.mDriven);
        const bool alive = pDriven && !pDriven->GetDead() && pDriven->mHealth > FP_FromInteger(0);
        const bool controlled = pDriven && sControlledCharacter == pDriven;
        mTry.mDrivenSeen = mTry.mDrivenSeen || (controlled && alive);
        mTry.mDrivenReleased = mTry.mDrivenReleased || (mTry.mDrivenSeen && !controlled && alive);
        const StopKind driven = JudgeDriven(true, mTry.mDrivenSeen, mTry.mDrivenReleased, alive, mTry.mLine.mOver, mAsk.mEndsPossession && (!mAsk.mEndsOnlyOnce || mAsk.mEndsOnlyOnce()));
        if (driven != StopKind::eNone)
        {
            EndTry(map, false, driven);
            return true;
        }
    }
    if (!mAsk.mMayLeavePath && (abe.mPath != mBase.mPath || abe.mLevel != mBase.mLevel))
    {
        mTry.mLeftTo = "level " + std::to_string(abe.mLevel) + " path " + std::to_string(abe.mPath);
        EndTry(map, false, StopKind::eLeftPath);
        return true;
    }
    // The facts the ask keeps: the first false ends the try (from the first turn of the try on: the line and the tail)
    const s32 broken = FirstBrokenKeep(mAsk.mKeeps, mTry.mKeepSeen);
    if (broken >= 0)
    {
        EndTry(map, false, StopKind::eKeepBroken, broken);
        return true;
    }
    // A Mudokon of the path gone or killed: each one that is not there any more is a rescued one, or it is lost
    if (mAsk.mWatchMudokons && MudokonsLost(abe.mCamera == mBase.mCamera, counts.mLive, counts.mRescued - mBase.mRescued, mBase.mMudokons))
    {
        EndTry(map, false, StopKind::eMudokonGone);
        return true;
    }
    return false;
}

// One turn of the line, from the start on: its buttons. False when the try ended in it.
bool Oracle::LineTurn(BaseMap& map, const AbeState& abe, u32& bits)
{
    LineProgress& line = mTry.mLine;
    if (!line.mBegun)
    {
        line.mBegun = true;
        // The world standing at this start is where the next start from here goes on
        const bool stands = !mRec.mOn && mTry.mFromChain + mTry.mTurns == mTry.mStart;
        if (stands && mTry.mStart != mChain.mStart && Checkpoint::CanSave(map))
        {
            mChain.mCheckpoint.Save(map);
            mChain.mStart = mTry.mStart;
            mChain.mParts = StateHash::Compute(map, true); // (a restore that is not exact ends the run: what differs is named then, and without the parts everything seemed to)
            mChain.mHash = mChain.mParts.mTotalNoAnimOrder;
        }
        mChain.mAsIf = stands && mChain.mStart == mTry.mStart ? mTry.mStart : mChain.mAsIf;
        mTry.mPlayer.Begin(mAsk.mLine);
    }
    // (once the game's ender has taken over, the line has done all a line can: what is left of it is over)
    const PilotStatus status = abe.mGameEnds ? PilotStatus::eDone : mTry.mPlayer.Turn(abe, bits);
    line.mTurns++;
    StopKind stop = status == PilotStatus::eFailed ? (mTry.mPlayer.TimedOut() ? StopKind::eFactNotTrue : StopKind::ePilotFailed) : StopKind::eNone;
    line.mEndTurn = !line.mOver && status == PilotStatus::eDone ? line.mTurns : line.mEndTurn;
    line.mOver = line.mOver || status == PilotStatus::eDone;
    if (!line.mGoalDone && GoalHolds(abe, line.mOver))
    {
        line.mGoalDone = true;
        line.mGoalTurn = line.mTurns;
        // The world here is where the next ask begins (the recorded run of the chosen start only; the tries chain from their starts)
        if (mRec.mOn && (mAsk.mThen || mAsk.mThenAtGoal) && !mAsk.mComesDown && Checkpoint::CanSave(map))
        {
            KeepTheEnd(map);
        }
    }
    if (stop == StopKind::eNone && line.mOver && !line.mGoalDone && line.mTurns - line.mEndTurn >= mAsk.mSettle)
    {
        stop = StopKind::eGoalNotReached;
    }
    const bool watched = line.mTurns - line.mGoalTurn >= mAsk.mSafeAfter && (!mAsk.mComesDown || mAsk.mComesDown());
    if (stop == StopKind::eNone && line.mGoalDone && line.mOver && (watched || abe.mPath != mBase.mPath || abe.mLevel != mBase.mLevel || abe.mGameEnds))
    {
        const bool stays = !mAsk.mStays || mAsk.mStays();
        EndTry(map, stays, stays ? StopKind::eNone : StopKind::eGoalNotReached);
        return false;
    }
    stop = stop == StopKind::eNone && line.mTurns > mAsk.mHorizon ? StopKind::eHorizon : stop;
    if (stop != StopKind::eNone)
    {
        EndTry(map, false, stop);
        return false;
    }
    return true;
}

std::string GameNote::Text() const
{
    std::string out;
    for (std::size_t at = 0; at < mParts.size();)
    {
        for (const char* c = reinterpret_cast<const char*>(mParts[at++]); *c; c++)
        {
            char hex[9] = {}; // packing: as an id's own text begins
            if (*c == '@')
            {
                snprintf(hex, sizeof(hex), "{%07X", static_cast<u32>(mParts[at++]));
            }
            out += *c == '@' ? hex : *c == '#' ? std::to_string(mParts[at++]) : std::string(1, *c);
        }
    }
    return out;
}

// One row for each change of the line's step, his move or his motion (the log shows how far a try got and what he did there)
void Oracle::NoteTrace(const AbeState& abe)
{
    if (!mAsk.mTrace)
    {
        return;
    }
    const s32 step = mTry.mLine.mBegun ? mTry.mPlayer.Index() : -1;
    mTry.mNote.Clear();
    if (mAsk.mTraceNote)
    {
        mAsk.mTraceNote(mTry.mNote);
    }
    if (!mTry.mTrace.empty() && mTry.mTrace.back().mStep == step && mTry.mTrace.back().mMotion == abe.mMotion && mTry.mTrace.back().mMove == abe.mMove && mTry.mTrace.back().mNote == mTry.mNote)
    {
        return;
    }
    Answer::TraceRow row;
    row.mStart = mTry.mStart;
    row.mTurn = mTry.mFromChain + mTry.mTurns;
    row.mX = abe.mX;
    row.mY = abe.mY;
    row.mMove = abe.mMove;
    row.mMotion = abe.mMotion;
    row.mStep = step;
    row.mNote = mTry.mNote;
    mTry.mTrace.push_back(row);
}

static const std::size_t kHashedEvery = 8; // search: a hash costs more than a frame of the game

void Oracle::RunTurn(BaseMap& map)
{
    if (mTry.mHaveLastFrame && sGnFrame == mTry.mLastFrame)
    {
        return;
    }
    // (the try before this one was not played: what it stood through is stood through here, and nothing of it is looked at)
    const bool behind = mTry.mFromChain + mTry.mTurns < mTry.mFrom;
    if (!behind && mTry.mFromChain < mTry.mFrom)
    {
        BeginRun(mTry.mFrom);
    }
    mTry.mHaveLastFrame = true;
    mTry.mLastFrame = sGnFrame;
    if (behind)
    {
        Input().mAutomationInput = 0;
        mTry.mTurns++;
        return;
    }
    const AbeState abe = GameView::ReadAbe(map);
    if (mRec.mOn)
    {
        // (the hash alone: the text of each part costs more than the frame, and only a difference needs it. Every so many frames: a game that is another once stays one)
        if (NamesDifferences())
        {
            mRec.mParts.push_back(StateHash::Compute(map, true));
            mRec.mHashes.push_back(mRec.mParts.back().mTotalNoAnimOrder);
        }
        else
        {
            mRec.mHashes.push_back(mRec.mHashes.size() % kHashedEvery == 0 ? StateHash::Compute(map, false).mTotalNoAnimOrder : kNotHashed);
        }
    }
    NoteTrace(abe);
    if (StopsFor(map, abe))
    {
        return;
    }
    // (the line, its goal and the pilot look at the body that is driven; the judge above looked at Abe)
    const AbeState body = mAsk.mReadBody ? mAsk.mReadBody(map) : abe;
    u32 bits = 0;
    if (mTry.mFromChain + mTry.mTurns >= mTry.mStart && !LineTurn(map, body, bits))
    {
        return;
    }
    mTry.mButtons.push_back(bits);
    Input().mAutomationInput = bits;
    mTry.mTurns++;
    mCount.mFrames++;
}

} // namespace Bot
