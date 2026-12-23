#include "StartSearch.hpp"
#include <algorithm>
#include <map>

namespace Bot {

void StartSearch::Begin(s32 first, s32 last, s32 step, s32 coarse, bool all, bool goNow)
{
    mGoNow = goNow;
    mWin.mFirst = first;
    mWin.mLast = last;
    mWin.mStep = std::max(1, step);
    mWin.mCoarse = std::max(1, coarse);
    mWin.mAll = all;
    mPhase = kCoarse;
    mCursor = first;
    mFirstPass = -1;
    mRef = Refine();
    mTried.clear();
}

bool StartSearch::Known(s32 start, bool& pass) const
{
    for (const auto& t : mTried)
    {
        if (t.first == start)
        {
            pass = t.second;
            return true;
        }
    }
    return false;
}

// The coarse starts are tried in ascending order. With trailing the length of the run of passes at the end of what was tried;
// otherwise the longest run, whose first start is left in mFirstPass.
s32 StartSearch::CoarseRun(bool trailing)
{
    const s32 gap = mWin.mCoarse * mWin.mStep;
    s32 best = 0, count = 0, lo = -1, prev = 0;
    for (const auto& t : mTried)
    {
        if (!t.second)
        {
            count = 0;
            continue;
        }
        if (count > 0 && t.first == prev + gap)
        {
            count++;
        }
        else
        {
            lo = t.first;
            count = 1;
        }
        prev = t.first;
        if (count > best)
        {
            best = count;
            if (!trailing)
            {
                mFirstPass = lo;
                mRunHi = t.first;
            }
        }
    }
    return trailing ? count : best;
}

s32 StartSearch::NextCoarse()
{
    if (mCursor <= mWin.mLast && (mWin.mAll || CoarseRun(true) < kEarlyRun))
    {
        const s32 s = mCursor;
        mCursor += mWin.mCoarse * mWin.mStep;
        mRef.mDir = 0;
        return s;
    }
    if (mWin.mAll)
    {
        mPhase = kEvery;
        mCursor = mWin.mFirst;
        return -1;
    }
    // The longest run of coarse passes is the one to refine
    mFirstPass = -1;
    CoarseRun(false);
    if (mFirstPass < 0)
    {
        mPhase = kDone;
        return -1;
    }
    mPhase = kRefine;
    mRef.mDown = mFirstPass - mWin.mStep;
    mRef.mUp = mRunHi + mWin.mStep;
    return -1;
}

s32 StartSearch::NextSide(bool down)
{
    s32& at = down ? mRef.mDown : mRef.mUp;
    bool& open = down ? mRef.mDownOpen : mRef.mUpOpen;
    const s32 step = down ? -mWin.mStep : mWin.mStep;
    bool pass = false;
    if (down ? at < mWin.mFirst : at > mWin.mLast)
    {
        open = false;
    }
    else if (Known(at, pass))
    {
        if (pass)
        {
            at += step;
        }
        else
        {
            open = false;
        }
    }
    else
    {
        mRef.mDir = down ? -1 : 1;
        return at;
    }
    return -1;
}

s32 StartSearch::NextRefine()
{
    if (mRef.mDownOpen)
    {
        return NextSide(true);
    }
    if (mRef.mUpOpen)
    {
        return NextSide(false);
    }
    mPhase = kDone;
    return -1;
}

s32 StartSearch::NextEvery()
{
    while (mCursor <= mWin.mLast)
    {
        bool pass = false;
        const s32 s = mCursor;
        mCursor += mWin.mStep;
        if (!Known(s, pass))
        {
            return s;
        }
    }
    mPhase = kDone;
    return -1;
}

s32 StartSearch::Next()
{
    if (mGoNow && !mTried.empty() && mTried[0].first == mWin.mFirst && mTried[0].second)
    {
        mPhase = kDone;
    }
    for (;;)
    {
        if (mPhase == kDone)
        {
            return -1;
        }
        const s32 s = mPhase == kCoarse ? NextCoarse() : mPhase == kRefine ? NextRefine() : NextEvery();
        if (s >= 0)
        {
            return s;
        }
    }
}

void StartSearch::Result(s32 start, bool pass)
{
    mTried.push_back({start, pass});
    if (mPhase != kRefine)
    {
        return;
    }
    const bool down = mRef.mDir == -1 && start == mRef.mDown;
    const bool up = mRef.mDir == 1 && start == mRef.mUp;
    if (!down && !up)
    {
        return;
    }
    if (pass)
    {
        (down ? mRef.mDown : mRef.mUp) += down ? -mWin.mStep : mWin.mStep;
    }
    else
    {
        (down ? mRef.mDownOpen : mRef.mUpOpen) = false;
    }
}

// The longest run of passing starts among those tried (see Chosen): its first start, its length in starts and its coarse passes
static s32 LongestRun(const std::vector<std::pair<s32, bool>>& triedList, const Starts& win, s32& lenOut, s32& coarsePasses)
{
    std::map<s32, bool> tried;
    for (const auto& t : triedList)
    {
        tried[t.first] = t.second;
    }
    // A run goes on from a pass to the next one a start or a coarse step on (the starts between two coarse passes are not tried)
    const s32 gap = win.mCoarse * win.mStep;
    s32 bestLo = -1, bestLen = 0, bestCoarse = 0;
    s32 lo = -1, prev = 0, coarseCount = 0;
    bool inRun = false;
    for (const auto& t : tried)
    {
        if (!t.second)
        {
            inRun = false;
            continue;
        }
        if (!(inRun && (t.first == prev + win.mStep || t.first == prev + gap)))
        {
            lo = t.first;
            coarseCount = 0;
        }
        inRun = true;
        prev = t.first;
        if ((t.first - win.mFirst) % gap == 0)
        {
            coarseCount++;
        }
        const s32 len = (t.first - lo) / win.mStep + 1;
        if (len > bestLen)
        {
            bestLen = len;
            bestLo = lo;
            bestCoarse = coarseCount;
        }
    }
    lenOut = bestLen;
    coarsePasses = bestCoarse;
    return bestLo;
}

bool StartSearch::WasTriedPassing(s32 start) const
{
    bool pass = false;
    return Known(start, pass) && pass;
}

s32 StartSearch::ChosenRun(s32* coarsePasses) const
{
    s32 len = 0, coarse = 0;
    LongestRun(mTried, mWin, len, coarse);
    if (coarsePasses)
    {
        *coarsePasses = coarse;
    }
    return len;
}

s32 StartSearch::Chosen() const
{
    if (mGoNow && !mTried.empty() && mTried[0].first == mWin.mFirst && mTried[0].second)
    {
        return mWin.mFirst;
    }
    s32 len = 0, coarse = 0;
    const s32 lo = LongestRun(mTried, mWin, len, coarse);
    return len == 0 ? -1 : lo + ((len - 1) / 2) * mWin.mStep;
}

} // namespace Bot
