#pragma once

#include "../../Types.hpp"
#include <string>

namespace BotCore {

struct Counts final
{
    s32 mSteps = 0;          // actions that were done
    s32 mTries = 0;          // starts tried over all asks
    s32 mAsks = 0;
    s32 mNevers = 0;
    s32 mSame = 0;           // variants not asked: they begin as one that had failed
    s32 mNoLines = 0;        // actions that had no line from where he stood
    s32 mCantAsk = 0;        // turns he stood because the game could not be asked
    s32 mPredictionDiffs = 0; // frames of a chosen try played for real that came out differently than tried (the Oracle's count): must stay 0
    s32 mBudgets = 0;        // steps of a plan that cost more than their budget
    s32 mFaults = 0;         // actions that failed alike at every start with nothing in the game to stop them
    u64 mFrames = 0;         // the frames the game played for the tries
    s32 mPlans = 0;
    s32 mOffers = 0;         // actions offered to the last search (Go and Rescue multiply: watch it)
    s64 mAskMicros = 0;
    s64 mPlanMicros = 0;     // the search's time over all plans
    void Add(const Counts& other); // a path has a Runner for each goal
    std::string Text() const;
};

} // namespace BotCore
