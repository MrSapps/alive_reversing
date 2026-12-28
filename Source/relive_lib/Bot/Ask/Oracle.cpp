#include "Oracle.hpp"
#include "../../MudokonCounts.hpp"
#include "../../BaseMap.hpp"
#include "../../Movie.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <algorithm>
#include <cstdio>

namespace Bot {

static const std::size_t kFaultTextShown = 4000; // search: the part of the difference text shown in the fault (the first objects)

std::string Oracle::ReportLine() const
{
    char buf[512] = {};
    snprintf(buf, sizeof(buf), "oracle asks=%u tries=%u restores=%u restore_diffs=%u prediction_diffs=%u cant_ask=%u over_budget=%u frames=%llu watchdog=%u inferred_fails=%u kept=%u kept_diffs=%u restore_ms=%llu hash_ms=%llu ask_ms=%llu", mCount.mAsks, mCount.mTries, mCount.mRestores, mCount.mRestoreDiffs, mCount.mPredictionDiffs, mCount.mCantAsk, mCount.mOverBudget,
             static_cast<unsigned long long>(mCount.mFrames), mCount.mWatchdog, mCount.mInferredFails, mCount.mKept, mCount.mKeptDiffs,
             static_cast<unsigned long long>(mCount.mRestoreUs / 1000), static_cast<unsigned long long>(mCount.mRestoreHashUs / 1000), static_cast<unsigned long long>(mCount.mAskUs / 1000));
    return buf;
}

void Oracle::Begin(BaseMap& map, const Ask& ask)
{
    mAnswer = Answer();
    mAsk = ask;
    // The tail: as long as the span of starts the next ask may use (no number about creatures): in it he stands unhurt and no Mudokon dies
    if (mAsk.mSafeAfter < 0)
    {
        mAsk.mSafeAfter = std::max(0, mAsk.mStarts.mLast - mAsk.mStarts.mFirst);
    }
    mCount.mAsks++;
    mBase.mT0 = std::chrono::steady_clock::now();
    mPhase = Phase::eDone;
    if (mAsk.mLine.empty() || mAsk.mStarts.mLast < mAsk.mStarts.mFirst)
    {
        mAnswer.mVerdict = Verdict::eNoWay;
        return;
    }
    if (!Checkpoint::CanSave(map) || !Checkpoint::TheDeadAreGone())
    {
        mAnswer.mVerdict = Verdict::eCantAsk;
        mCount.mCantAsk++;
        return;
    }
    mOuter.clear();
    mEndSaved = false;
    BeginSearch(map);
    Step(map, true);
}

// The base of an ask is the world as it is: saved, its numbers kept, and the first try begun from it
void Oracle::BeginSearch(BaseMap& map)
{
    mBase.mCheckpoint.Save(map);
    mBase.mFrame = sGnFrame;
    const AbeState abe = GameView::ReadAbe(map);
    const MudokonCounts counts = MudokonCounts::Read();
    mBase.mHealth = abe.mHealthFp;
    mBase.mCamera = abe.mCamera;
    mBase.mLevel = abe.mLevel;
    mBase.mPath = abe.mPath;
    mBase.mKilled = counts.mKilled;
    mBase.mRescued = counts.mRescued;
    mBase.mMudokons = counts.mLive;
    mBase.mHash = StateHash::Compute(map, false).mTotalNoAnimOrder;
    mBase.mFramesAtBegin = mCount.mFrames;
    if (mBasePartsFrame != sGnFrame || mBasePartsHash != mBase.mHash)
    {
        // (once per decision: the asks of one decision start from the same world)
        mBaseParts = StateHash::Compute(map, true);
        mBasePartsFrame = sGnFrame;
        mBasePartsHash = mBase.mHash;
    }
    mSearch.Begin(mAsk.mStarts.mFirst, mAsk.mStarts.mLast, mAsk.mStarts.mStep, mAsk.mStarts.mCoarse, mAsk.mStarts.mAll, mAsk.mGoNow);
    mChain.mStart = -1;
    mChain.mAsIf = -1;
    mState = AskState();
    mState.mWorldAtBase = true;
    mWatch.mPhaseTurns = 0;
    mRec.mOn = false;
    if (mOuter.empty())
    {
        mKept.Begin(mBase.mHash);
    }
    // This turn is the first of the first try: the world is as saved
    mPhase = Phase::eTryStart;
    mGoesOn = true;
}

// The recorded line of an ask passed and the world is back at its goal (mChain): the next ask is made from there. It may have a next ask of its own
void Oracle::BeginThen(BaseMap& map)
{
    if (mAsk.mMakeThen)
    {
        mAsk.mThen = mAsk.mMakeThen(nullptr);
    }
    if (!mAsk.mThen)
    {
        if (mAsk.mOnlyWithThen && !mOuter.empty())
        {
            NothingComesAfterIt(map);
            return;
        }
        if (mAsk.mOnlyWithThen)
        {
            mAnswer.mThenAnswer = std::make_shared<Answer>();
            mAnswer.mThenAnswer->mVerdict = Verdict::eNoWay;
        }
        FinishThen(map);
        return;
    }
    const std::chrono::steady_clock::time_point t0 = mBase.mT0;
    mOuter.push_back({std::move(mBase), mAnswer, mAsk});
    mBase = Base();
    mAsk = *mOuter.back().mAsk.mThen;
    if (!MayGoOn(mOuter.size()))
    {
        mAsk.mThen.reset();
        mAsk.mMakeThen = nullptr;
    }
    mAnswer = Answer();
    if (mAsk.mSafeAfter < 0)
    {
        mAsk.mSafeAfter = std::max(0, mAsk.mStarts.mLast - mAsk.mStarts.mFirst);
    }
    mCount.mAsks++;
    mBase.mT0 = t0;
    mEndSaved = false;
    BeginSearch(map);
}

// The next ask had no way and the world is back where it began: the one after it is asked from there, or there is none
void Oracle::BeginNextThen(BaseMap& map)
{
    mAnswer.mFrames = mCount.mFrames - mBase.mFramesAtBegin;
    const std::shared_ptr<Ask> next = mOuter.back().mAsk.mMakeThen(&mAnswer);
    if (!next && mOuter.size() > 1 && mOuter.back().mAsk.mOnlyWithThen)
    {
        BackToTheOneBefore();
        NothingComesAfterIt(map);
        return;
    }
    if (!next)
    {
        FinishThen(map);
        return;
    }
    mAsk = *next;
    mAnswer = Answer();
    mCount.mAsks++;
    BeginSearch(map);
}

// A next ask whose line passed, and he can not stay at its end: nothing comes after it, so it has no way either, and the ask before it may have another next one
void Oracle::NothingComesAfterIt(BaseMap& map)
{
    mAnswer.mVerdict = Verdict::eCantStay;
    if (!mOuter.back().mAsk.mMakeThen)
    {
        FinishThen(map);
        return;
    }
    StartRestore(map, true, false);
    mState.mBeginNextThen = true;
}

// The ask in hand is over with its answer: the one before it in the chain is in hand again
std::shared_ptr<Answer> Oracle::BackToTheOneBefore()
{
    auto then = std::make_shared<Answer>(std::move(mAnswer));
    mAnswer = std::move(mOuter.back().mAnswer);
    mAnswer.mThenAnswer = then;
    mAsk = std::move(mOuter.back().mAsk);
    mBase = std::move(mOuter.back().mBase);
    mOuter.pop_back();
    return then;
}

// The last ask of the chain has its answer: each ask before it answers with the answer of its next one (the last link first), the first base is put back,
// and the first line is played only when every link passed
void Oracle::FinishThen(BaseMap& map)
{
    const bool passed = mAnswer.mVerdict == Verdict::ePass && !(mAnswer.mThenAnswer && mAnswer.mThenAnswer->mVerdict != Verdict::ePass);
    std::vector<std::pair<bool, std::vector<u32>>> links; // each next ask of the chain, the last first: whether it is played on, and its buttons as far as its own next ask
    while (!mOuter.empty())
    {
        const bool playedOn = passed && mAsk.mPlayOn;
        links.push_back({playedOn, BackToTheOneBefore()->mToTheNextAsk});
    }
    const std::vector<u32> chain = ChainButtons(mAnswer.mToTheNextAsk, {links.rbegin(), links.rend()});
    if (!chain.empty())
    {
        mAnswer.mHashes.resize(std::min(mAnswer.mHashes.size(), mAnswer.mToTheNextAsk.size() + 1)); // (what the first try saw after that world was never the chain's)
        mAnswer.mButtons = chain;
    }
    mRec.mOn = false;
    StartRestore(map, true, true);
    mState.mSkipPlay = !passed;
}

void Oracle::StartRestore(BaseMap& map, bool toBase, bool final)
{
    mState.mToBase = toBase;
    mState.mFinalRestore = final;
    Input().mAutomationInput = 0;
    mBase.mRestoreT0 = std::chrono::steady_clock::now();
    (toBase ? mBase.mCheckpoint : mChain.mCheckpoint).Load(map);
    mPhase = Phase::eRestoring;
}

// A no-way names what stopped most of its tries (the world is the ask's again here, so the key is the one it is asked again by)
void Oracle::NameTheStopper()
{
    if (mAnswer.mVerdict != Verdict::eNoWay && mAnswer.mVerdict != Verdict::eCantStay)
    {
        return;
    }
    // (a can't-stay names what hurt him in the tail: the stops of the line itself are not what keeps him from staying)
    const bool tailOnly = mAnswer.mVerdict == Verdict::eCantStay;
    for (const auto& t : mSearch.Tried())
    {
        mAnswer.mNever.mFirstTried = mAnswer.mNever.mFirstTried < 0 ? t.first : std::min(mAnswer.mNever.mFirstTried, t.first);
        mAnswer.mNever.mLastTried = std::max(mAnswer.mNever.mLastTried, t.first);
        mAnswer.mNever.mTries++;
    }
    mAnswer.mNever.mStepTried = mAsk.mStarts.mCoarse * std::max(1, mAsk.mStarts.mStep);
    s32 best = 0;
    for (const Answer::Stop& a : mAnswer.mStops)
    {
        if ((a.mBy == ReliveTypes::eNone && a.mHow[0] == '\0') || (tailOnly && !a.mInTail))
        {
            continue;
        }
        s32 n = 0;
        for (const Answer::Stop& b : mAnswer.mStops)
        {
            n += b.mBy == a.mBy && b.mById == a.mById && std::string(b.mHow) == a.mHow && (!tailOnly || b.mInTail) ? 1 : 0;
        }
        if (n > best)
        {
            best = n;
            mAnswer.mNever.mType = a.mBy;
            mAnswer.mNever.mId = a.mById;
            mAnswer.mNever.mHow = a.mHow;
        }
    }
    if (best > 0)
    {
        mAnswer.mNever.mKey = KeyOfStopper(mAnswer.mNever.mType, mAnswer.mNever.mId, mAnswer.mNever.mHow);
    }
}

void Oracle::Finish(BaseMap& map)
{
    mAnswer.mTried = mSearch.Tried();
    const s32 chosen = mSearch.Chosen();
    if (!mOuter.empty() && (chosen < 0 || !(mAsk.mThen || mAsk.mMakeThen)))
    {
        // (the last ask of a chain: its verdict is all that is wanted, the chosen start is not played again here)
        mAnswer.mVerdict = chosen < 0 ? NoStartVerdict(mState.mOverBudget, !mAnswer.mReached.empty()) : Verdict::ePass;
        mAnswer.mStart = chosen;
        mCount.mOverBudget += chosen < 0 && mState.mOverBudget ? 1 : 0;
        if (chosen < 0 && mOuter.back().mAsk.mMakeThen)
        {
            StartRestore(map, true, false);
            mState.mBeginNextThen = true;
            return;
        }
        FinishThen(map);
        return;
    }
    if (chosen < 0)
    {
        mAnswer.mVerdict = NoStartVerdict(mState.mOverBudget, !mAnswer.mReached.empty());
        mCount.mOverBudget += mState.mOverBudget ? 1 : 0;
        StartRestore(map, true, true);
        return;
    }
    // The chosen start once more from the ask's world, with the hash of each frame kept (and the buttons)
    mAnswer.mVerdict = Verdict::ePass;
    mAnswer.mStart = chosen;
    mAnswer.mRunLen = mSearch.ChosenRun(&mAnswer.mRunCoarse);
    mTry.mStart = chosen;
    mTry.mFrom = 0;
    mRec.mOn = true;
    mEndSaved = false;
    StartRestore(map, true, false);
}

void Oracle::PlayTurn(BaseMap& map, bool betweenFrames)
{
    if (!betweenFrames || (mTry.mHaveLastFrame && sGnFrame == mTry.mLastFrame))
    {
        return;
    }
    mTry.mHaveLastFrame = true;
    mTry.mLastFrame = sGnFrame;
    const std::size_t i = static_cast<std::size_t>(mPlay.mIdx);
    if (i < mAnswer.mHashes.size())
    {
        if (mAnswer.mHashes[i] != kNotHashed && StateHash::Compute(map, false).mTotalNoAnimOrder != mAnswer.mHashes[i])
        {
            mCount.mPredictionDiffs++;
            if (mRewindFault.empty())
            {
                mRewindFault = "frame " + std::to_string(i) + " of the chosen start " + std::to_string(mAnswer.mStart) + " played for real is not what the try saw";
            }
            LOG_ERROR("[oracle] frame %zu of the chosen start %d played for real is not what the try saw", i, mAnswer.mStart);
            if (mAnswer.mParts && i < mAnswer.mParts->size())
            {
                mRewindFault += ": " + StateHash::Compute(map, true).Differences((*mAnswer.mParts)[i], {});
            }
            Input().mAutomationInput = 0;
            mPhase = Phase::eDone;
            return;
        }
    }
    if (i >= mAnswer.mButtons.size())
    {
        Input().mAutomationInput = 0;
        mPhase = Phase::eDone;
        return;
    }
    Input().mAutomationInput = mAnswer.mButtons[i];
    mPlay.mNow = true;
    mPlay.mBits = mAnswer.mButtons[i];
    mPlay.mIdx++;
    mCount.mFrames++;
}

// A try that goes on for ever, or a restore that never comes back, is let go. True when it was (the turn is over).
bool Oracle::Watchdog(BaseMap& map)
{
    if (mPhase != mWatch.mPhaseSeen)
    {
        mWatch.mPhaseSeen = mPhase;
        mWatch.mPhaseTurns = 0;
        return false;
    }
    if (!Active())
    {
        return false;
    }
    mWatch.mPhaseTurns++;
    if (mWatch.mPhaseTurns % 2000 == 0)
    {
        LOG_ERROR("[oracle] phase %d for %d turns at frame %u, start %d, base frame %u", static_cast<s32>(mPhase), mWatch.mPhaseTurns, sGnFrame, mTry.mStart, mBase.mFrame);
    }
    // (a try is a few hundred frames, a restore some 50 turns: far past that, the game is not going on)
    const s32 limit = mPhase == Phase::eRestoring ? 3000 : 30 * mAsk.mHorizon + 5000;
    if (mWatch.mPhaseTurns <= limit)
    {
        return false;
    }
    mCount.mWatchdog++;
    LOG_ERROR("[oracle] phase %d for %d turns at frame %u, start %d: let go", static_cast<s32>(mPhase), mWatch.mPhaseTurns, sGnFrame, mTry.mStart);
    Input().mAutomationInput = 0;
    mAnswer.mVerdict = Verdict::eCantAsk;
    if (mPhase == Phase::eRestoring)
    {
        // The world is not coming back: nothing more is asked
        mWatch.mBroken = true;
        mPhase = Phase::eDone;
        return true;
    }
    FinishThen(map); // (the first base of a chain)
    mAsk.mPlay = false;
    return true;
}

void Oracle::StepTryStart(BaseMap& map, bool betweenFrames)
{
    if (!betweenFrames)
    {
        return;
    }
    mRec.mOn = false;
    do
    {
        mState.mOverBudget = mState.mTries >= mAsk.mMaxTries;
        mTry.mStart = mState.mOverBudget ? -1 : mSearch.Next();
        if (mTry.mStart < 0)
        {
            Finish(map);
            return;
        }
        mTry.mFrom = mChain.mAsIf <= mTry.mStart ? std::max(0, mChain.mAsIf) : 0;
    } while (TakeKept());
    if (mState.mWorldAtBase)
    {
        mState.mWorldAtBase = false;
        mCount.mRestores += mState.mTries > 0 ? 1 : 0; // (counted as if the ones before it had been played)
        BeginRun(0);
        RunTurn(map);
        return;
    }
    StartRestore(map, !(mChain.mStart >= 0 && mChain.mStart <= mTry.mFrom), false);
}

void Oracle::StepRestoring(BaseMap& map, bool betweenFrames)
{
    Checkpoint& ck = mState.mToBase ? mBase.mCheckpoint : mChain.mCheckpoint;
    if (ck.Loading(map, betweenFrames))
    {
        return;
    }
    mCount.mRestores++;
    const auto hashT0 = std::chrono::steady_clock::now();
    mCount.mRestoreUs += std::chrono::duration_cast<std::chrono::microseconds>(hashT0 - mBase.mRestoreT0).count();
    const u64 hashNow = StateHash::Compute(map, false).mTotalNoAnimOrder;
    mCount.mRestoreHashUs += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - hashT0).count();
    if (hashNow != (mState.mToBase ? mBase.mHash : mChain.mHash))
    {
        mCount.mRestoreDiffs++;
        if (mRewindFault.empty())
        {
            std::string what = std::string("the restored world is not the one saved (") + (mState.mToBase ? "base" : "chain") + " checkpoint, frame " + std::to_string(sGnFrame) + ")";
            const std::string diff = StateHash::Compute(map, true).Differences(mState.mToBase ? mBaseParts : mChain.mParts, {});
            what += "; differs: " + diff.substr(0, kFaultTextShown);
            mRewindFault = what;
        }
        LOG_ERROR("[oracle] the restored world is not the one saved (%s checkpoint, frame %u)", mState.mToBase ? "base" : "chain", sGnFrame);
    }
    if (mState.mBeginThen)
    {
        mState.mBeginThen = false;
        BeginThen(map);
        return;
    }
    if (mState.mBeginNextThen)
    {
        mState.mBeginNextThen = false;
        BeginNextThen(map);
        return;
    }
    if (!mState.mFinalRestore)
    {
        BeginRun(mState.mToBase ? 0 : mChain.mStart);
        RunTurn(map);
        return;
    }
    NameTheStopper();
    mAnswer.mFrames = mCount.mFrames - mBase.mFramesAtBegin;
    mAnswer.mWallUs = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - mBase.mT0).count();
    mCount.mAskUs += static_cast<u64>(mAnswer.mWallUs);
    mRec.mOn = false;
    if (mAsk.mPlay && mAnswer.mVerdict == Verdict::ePass && !mState.mSkipPlay)
    {
        mPlay.mIdx = 0;
        mTry.mHaveLastFrame = false;
        mPhase = Phase::ePlay;
        // This turn is the first of the play: the world is the one the try began from
        PlayTurn(map, true);
        return;
    }
    mPhase = Phase::eDone;
}

// A movie (behind a door to another part of the game) freezes the game and runs in real time, a try goes through thousands of turns a second: it is skipped
// as a person would, the key let go and pressed by turns. No frame of the game passes meanwhile, so the played line is still what the try saw.
bool Oracle::SkipsAMovie(BaseMap& map, bool betweenFrames)
{
    if (betweenFrames || Movie::gMovieRefCount <= 0 || !map.GetActiveModal() || (mPhase != Phase::eRun && mPhase != Phase::ePlay))
    {
        return false;
    }
    mSkipKey = !mSkipKey;
    Input().mAutomationInput = mSkipKey ? static_cast<u32>(InputCommands::eUnPause_OrConfirm) : 0;
    return true;
}

void Oracle::Step(BaseMap& map, bool betweenFrames)
{
    if (SkipsAMovie(map, betweenFrames) || Watchdog(map))
    {
        return;
    }
    do
    {
        mGoesOn = false;
        StepPhase(map, betweenFrames);
    } while (mGoesOn);
}

void Oracle::StepPhase(BaseMap& map, bool betweenFrames)
{
    switch (mPhase)
    {
        case Phase::eIdle:
        case Phase::eDone:
        case Phase::eRecordStart:
            return;
        case Phase::eTryStart:
            StepTryStart(map, betweenFrames);
            return;
        case Phase::eRestoring:
            StepRestoring(map, betweenFrames);
            return;
        case Phase::eRun:
            if (betweenFrames)
            {
                RunTurn(map);
            }
            return;
        case Phase::ePlay:
            PlayTurn(map, betweenFrames);
            return;
    }
}

} // namespace Bot
