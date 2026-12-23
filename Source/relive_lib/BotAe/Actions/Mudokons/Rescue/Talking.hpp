#pragma once

#include "Rescuing.hpp"

namespace BotAe {

// What the parts of TalkTheMudokonRound hand on to each other.
struct RescueTask::Talking final
{
    Rescuing& mRe;

    s32 mUnderX{};   // where it stands: x (made by FindWhereItStands)
    s32 mUnderY{};   // where it stands: y (made by FindWhereItStands)
    std::set<s32> mFarTell{};   // the cells it is told from, in AO (made by FindTheCellsToTellItFromInAo)
};

} // namespace BotAe
