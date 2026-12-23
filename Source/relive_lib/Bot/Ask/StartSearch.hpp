#pragma once

#include "AskTypes.hpp"

namespace Bot {

// Which starts to try and in which order: every mCoarse-th start first, then (if some passed) the starts either side of the
// first that passed for as long as they pass, then the middle of the longest unbroken run of passing starts. With all set every
// start is tried, in order (a table of the whole window).
class StartSearch final
{
public:
    void Begin(s32 first, s32 last, s32 step, s32 coarse, bool all, bool goNow = false);
    // The next start to try, -1 when there is none
    s32 Next();
    void Result(s32 start, bool pass);
    // The middle of the longest passing run of the starts tried, -1 when none passed
    s32 Chosen() const;
    // Of the run Chosen takes the middle of: its length in starts, and the coarse passes in it (what tells a wide window from a lucky start)
    s32 ChosenRun(s32* coarsePasses = nullptr) const;
    // Whether the start was tried and passed
    bool WasTriedPassing(s32 start) const;
    // What was tried, in order, and whether it passed
    const std::vector<std::pair<s32, bool>>& Tried() const
    {
        return mTried;
    }

private:
    // A run of this many coarse passes (8 starts apart) is enough: the search stops looking for a longer one
    static constexpr s32 kEarlyRun = 5;
    // The phases: 0 the coarse starts, 1 the neighbours of the longest coarse run, 2 every start (all), 3 done
    static constexpr s32 kCoarse = 0, kRefine = 1, kEvery = 2, kDone = 3;
    // The refining either side of the run: the next start to look at down and up, which way the last was, and whether each side is still open
    struct Refine final
    {
        s32 mDown = 0;
        s32 mUp = 0;
        s32 mDir = 0;
        bool mDownOpen = true;
        bool mUpOpen = true;
    };
    bool Known(s32 start, bool& pass) const;
    s32 CoarseRun(bool trailing);
    // Each returns the start to try, or -1 to go on (the phase may have changed)
    s32 NextCoarse();
    s32 NextRefine();
    s32 NextEvery();
    // One side of the refining: step over what is known, stop at the end of the window or at a fail
    s32 NextSide(bool down);

    // The first start passing is the answer
    bool mGoNow = false;
    Starts mWin;
    s32 mPhase = kCoarse;
    s32 mCursor = 0;
    s32 mFirstPass = -1;
    s32 mRunHi = -1;
    Refine mRef;
    std::vector<std::pair<s32, bool>> mTried;
};

} // namespace Bot
