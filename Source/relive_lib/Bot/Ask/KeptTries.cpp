#include "KeptTries.hpp"
#include "Oracle.hpp"
#include <algorithm>
#include <cstdlib>

namespace Bot {

static const std::size_t kMostRows = 200000; // search: rows of traces kept at once (some hundred bytes each): then it begins anew

u64 LineStep::Key() const
{
    if (mDrive || (mUntil && mUntilName.empty()))
    {
        return 0;
    }
    Mix key(1);
    if (mUntil)
    {
        return key.Add(std::hash<std::string>()(mUntilName)).Add(mUntilBits).Add(static_cast<u64>(mUntilMax)).Value();
    }
    const Prim& p = mPrim;
    for (const s32 value : {mHold ? 1 : 0, static_cast<s32>(p.mKind), p.mX, static_cast<s32>(p.mGait), static_cast<s32>(p.mFaceLeft), static_cast<s32>(p.mBits), p.mFrames, p.mRunUp, static_cast<s32>(p.mSlide), static_cast<s32>(p.mKeen), static_cast<s32>(p.mAfter), p.mRepeat, p.mRunOff, static_cast<s32>(p.mToHang), static_cast<s32>(p.mEndsLow), static_cast<s32>(p.mRunOut), p.mX2, p.mX3, p.mX4, static_cast<s32>(p.mWalkIn), static_cast<s32>(p.mIdleOffLine), p.mWalkMax})
    {
        key.Add(static_cast<u32>(value));
    }
    return key.Value();
}

void KeptTries::Begin(u64 world)
{
    if (world != mWorld || mRows > kMostRows)
    {
        mTries.clear();
        mRows = 0;
        mWorld = world;
    }
}

static u64 NumberOf(const Guid& id)
{
    return std::hash<std::string>()(id.ToString());
}

static u64 NumberOf(const std::vector<Guid>& ids)
{
    Mix all(ids.size());
    std::for_each(ids.begin(), ids.end(), [&all](const Guid& id) { all.Add(NumberOf(id)); });
    return all.Value();
}

// What has a say in every turn of a try, whatever the line
u64 KeptTries::KeyOf(u64 world, const Ask& ask, s32 start, s32 from)
{
    return Mix(world).Add(static_cast<u32>(start)).Add(static_cast<u32>(from)).Add(static_cast<u32>(ask.mHorizon)).Add((ask.mWatchMudokons ? 1u : 0u) | (ask.mMayLeavePath ? 2u : 0u) | (ask.mEndsPossession && !ask.mEndsOnlyOnce ? 4u : 0u)).Add(NumberOf(ask.mDriven)).Add(NumberOf(ask.mMindsBitesOf)).Value();
}

// And what has one once the line is over
u64 KeptTries::GoalOf(const Ask& ask)
{
    return Mix(ask.mDone.mKey).Add(static_cast<u32>(ask.mSafeAfter)).Add(static_cast<u32>(ask.mSettle)).Add(ask.mComesDown ? 1u : 0u).Value();
}

// The facts asked are among those that were kept, in the same order: where each of them is there (empty: they are not)
static bool AreAmong(const std::vector<Keep>& asked, const std::vector<u64>& kept, s32 broke, s32& brokeIs)
{
    std::size_t at = 0;
    brokeIs = -1;
    for (std::size_t i = 0; i < asked.size(); i++)
    {
        while (at < kept.size() && kept[at] != asked[i].mKey)
        {
            at++;
        }
        if (at == kept.size())
        {
            return false;
        }
        brokeIs = static_cast<s32>(at) == broke ? static_cast<s32>(i) : brokeIs;
        at++;
    }
    return broke < 0 || brokeIs >= 0;
}

s32 KeptTries::KeepOf(const Ask& ask, const Try& kept)
{
    s32 brokeIs = -1;
    AreAmong(ask.mKeeps, kept.mKeeps, kept.mStop.mKeep, brokeIs);
    return brokeIs;
}

const KeptTries::Try* KeptTries::Find(u64 world, const Ask& ask, s32 start, s32 from) const
{
    const auto tries = ask.mDone.mKey == 0 ? mTries.end() : mTries.find(KeyOf(world, ask, start, from));
    if (tries == mTries.end())
    {
        return nullptr;
    }
    std::vector<u64> steps;
    std::transform(ask.mLine.begin(), ask.mLine.end(), std::back_inserter(steps), [](const LineStep& step) { return step.Key(); });
    const auto found = std::find_if(tries->second.begin(), tries->second.end(), [&](const Try& kept) {
        s32 brokeIs = -1;
        const bool same = kept.mWhole ? kept.mSteps.size() == steps.size() && kept.mGoal == GoalOf(ask) : kept.mSteps.size() <= steps.size();
        return same && std::equal(kept.mSteps.begin(), kept.mSteps.end(), steps.begin()) && AreAmong(ask.mKeeps, kept.mKeeps, kept.mPass ? -1 : kept.mStop.mKeep, brokeIs);
    });
    return found == tries->second.end() ? nullptr : &*found;
}

void KeptTries::Note(u64 world, const Ask& ask, s32 start, s32 from, Try&& played, bool lineOver)
{
    played.mWhole = played.mPass || lineOver;
    played.mGoal = GoalOf(ask);
    // (one step more than it came to: a try ends in the turn after)
    const std::size_t steps = played.mWhole ? ask.mLine.size() : std::min(ask.mLine.size(), static_cast<std::size_t>(std::max(0, played.mStop.mPrim) + 2));
    std::transform(ask.mLine.begin(), ask.mLine.begin() + static_cast<std::ptrdiff_t>(steps), std::back_inserter(played.mSteps), [](const LineStep& step) { return step.Key(); });
    std::transform(ask.mKeeps.begin(), ask.mKeeps.end(), std::back_inserter(played.mKeeps), [](const Keep& keep) { return keep.mKey; });
    const auto unknown = [](const std::vector<u64>& keys) { return std::find(keys.begin(), keys.end(), 0u) != keys.end(); };
    if (ask.mDone.mKey == 0 || (played.mWhole && ask.mDone.mKey == Goal::kOfItsOwn) || unknown(played.mSteps) || unknown(played.mKeeps))
    {
        return;
    }
    mRows += played.mTrace ? played.mTrace->size() : 0;
    mTries[KeyOf(world, ask, start, from)].push_back(std::move(played));
}

// RELIVE_ORACLE_COMPARE=1: a try that could be answered from memory is played all the same, and what comes of it is compared with what is kept
static bool Compares()
{
    static const bool on = std::getenv("RELIVE_ORACLE_COMPARE") != nullptr;
    return on;
}

// Whether the trace of a try that ended so is wanted by who asked: that of the first that failed, and of the first of each kind of stop and each kind of thing that did it
bool Oracle::WantsTrace(const Answer::Stop& stop) const
{
    return mAsk.mTrace && (mAnswer.mTrace.empty() || std::none_of(mAnswer.mKindTraces.begin(), mAnswer.mKindTraces.end(), [&stop](const Answer::KindTrace& of) { return of.mKind == stop.mKind && of.mBy == stop.mBy; }));
}

// A try failed: its stop and its trace are part of the answer
void Oracle::NoteFailed(const Answer::Stop& stop, const std::vector<Answer::TraceRow>& trace)
{
    if (WantsTrace(stop))
    {
        mAnswer.mTrace = mAnswer.mTrace.empty() ? trace : mAnswer.mTrace;
        if (std::none_of(mAnswer.mKindTraces.begin(), mAnswer.mKindTraces.end(), [&stop](const Answer::KindTrace& of) { return of.mKind == stop.mKind && of.mBy == stop.mBy; }))
        {
            mAnswer.mKindTraces.push_back({stop.mKind, stop.mBy, trace});
        }
    }
    mAnswer.mStops.push_back(stop);
    if (!mRec.mOn && stop.mInTail)
    {
        mAnswer.mReached.push_back(stop.mStart);
    }
}

// The try the search wants next is one the game has played: it is answered, and everything is counted as if it had been played again. False: it has to be played
bool Oracle::TakeKept()
{
    const KeptTries::Try* kept = mKept.Find(mBase.mHash, mAsk, mTry.mStart, mTry.mFrom);
    mTry.mExpected = nullptr;
    if (!kept || (!kept->mPass && WantsTrace(kept->mStop) && !kept->mTrace))
    {
        return false;
    }
    if (Compares())
    {
        mTry.mExpected = std::make_shared<KeptTries::Try>(*kept);
        return false;
    }
    if (!kept->mPass)
    {
        Answer::Stop stop = kept->mStop;
        stop.mKeep = KeptTries::KeepOf(mAsk, *kept);
        NoteFailed(stop, kept->mTrace ? *kept->mTrace : std::vector<Answer::TraceRow>());
    }
    mCount.mFrames += static_cast<u64>(kept->mEnd - mTry.mFrom);
    mCount.mRestores += mState.mTries > 0 ? 1 : 0;
    mCount.mKept++;
    mChain.mAsIf = kept->mBegan ? mTry.mStart : mChain.mAsIf;
    mSearch.Result(mTry.mStart, kept->mPass);
    mCount.mTries++;
    mState.mTries++;
    return true;
}

// The game has played a try of the search: what came of it is kept (or compared with what was)
void Oracle::KeepTry(bool pass, bool traced)
{
    KeptTries::Try played;
    played.mPass = pass;
    played.mStop = pass ? Answer::Stop() : mAnswer.mStops.back();
    played.mEnd = mTry.mFromChain + mTry.mTurns;
    played.mBegan = mTry.mLine.mBegun && mChain.mAsIf == mTry.mStart;
    if (mTry.mExpected)
    {
        const KeptTries::Try& was = *mTry.mExpected;
        const Answer::Stop& a = was.mStop;
        const Answer::Stop& b = played.mStop;
        const bool sameTrace = !traced || !was.mTrace || (was.mTrace->size() == mTry.mTrace.size() && std::equal(mTry.mTrace.begin(), mTry.mTrace.end(), was.mTrace->begin(), [](const Answer::TraceRow& s, const Answer::TraceRow& t) { return s.mTurn == t.mTurn && s.mX == t.mX && s.mY == t.mY && s.mMove == t.mMove && s.mMotion == t.mMotion && s.mStep == t.mStep && s.mNote == t.mNote; }));
        const bool same = was.mPass == pass && was.mEnd == played.mEnd && was.mBegan == played.mBegan && a.mKind == b.mKind && a.mBy == b.mBy && a.mById == b.mById && a.mByTlv == b.mByTlv && std::string(a.mHow) == b.mHow && a.mFrame == b.mFrame && a.mPrim == b.mPrim && KeptTries::KeepOf(mAsk, was) == b.mKeep && a.mX == b.mX && a.mY == b.mY && a.mHalf == b.mHalf && a.mInTail == b.mInTail && a.mFact == b.mFact;
        mCount.mKept++;
        mCount.mKeptDiffs += same && sameTrace ? 0 : 1;
        if (!same || !sameTrace)
        {
            LOG_ERROR("[oracle] a kept try is not what the game plays: start %d from %d, kind %d and %d, frame %d and %d, step %d and %d%s", mTry.mStart, mTry.mFrom, static_cast<s32>(a.mKind), static_cast<s32>(b.mKind), was.mEnd, played.mEnd, a.mPrim, b.mPrim, sameTrace ? "" : ", another trace");
        }
        return;
    }
    played.mTrace = traced ? std::make_shared<const std::vector<Answer::TraceRow>>(mTry.mTrace) : nullptr;
    mKept.Note(mBase.mHash, mAsk, mTry.mStart, mTry.mFrom, std::move(played), mTry.mLine.mOver);
}

} // namespace Bot
