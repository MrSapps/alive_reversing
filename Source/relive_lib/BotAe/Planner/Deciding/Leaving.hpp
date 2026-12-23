#pragma once

#include "Replanning.hpp"

namespace BotAe {

// What the parts of DecideTheWayOutOrExplore hand on to each other once a way out is found.
struct Leaving final
{
    Replanning& mRe;
    const Goap::Plan* mPlan;   // the way out that was found

    s32 mPathKey{};   // this level and path as one number (made by NoteWhereStockingUpHasKilledHim)
    bool mStockKills{};   // stocking up here has killed him often: it is done without (made by NoteWhereStockingUpHasKilledHim)
};

} // namespace BotAe
