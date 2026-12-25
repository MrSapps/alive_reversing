#pragma once

#include "../Ask/AskTypes.hpp"
#include "../NavGraph.hpp"
#include "../World/WorldView.hpp"

namespace Bot {

// A stretch of the way as a line of the Oracle: from his cell along the path to the next place he can stand safe (a hidden cell, a cell
// out of every threat's reach, or the goal), as the step functions would send it. Which kinds of edge a line can hold is how a kind of
// "when do I go" is turned on, one at a time (Askable).
struct RestLine final
{
    std::vector<LineStep> mSteps;
    // The cells of the stretch, his own first, the rest last
    std::vector<s32> mCells;
    // The cell of the next rest: -1 when the path has none before its end
    s32 mRest = -1;
    bool mAskable = false;
    Goal mGoal;

};

} // namespace Bot
