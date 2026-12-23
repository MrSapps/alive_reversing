#pragma once

#include "Rescuing.hpp"
#include "Leading.hpp"

namespace BotAe {

// The sides of the portal being looked at in AO: what the parts of LeadItToASideOutOfReachOfItsDovesInAo find out, in turn.
struct RescueTask::Beside final
{
    Rescuing& mRe;
    Leading* mLeading;   // what is known of the way to the portal

    const NavGraph* mG{};   // the nav graph (made by FindTheCellsClearOfWhatHeCannotStandOn)
    s32 mPcell{};   // the size of a cell of the portal's floor (made by FindTheCellsClearOfWhatHeCannotStandOn)
    s32 mA{};   // the clear cell by the node (made by FindTheCellsClearOfWhatHeCannotStandOn)
    s32 mB{};   // the clear cell by the other (made by FindTheCellsClearOfWhatHeCannotStandOn)
    bool mNoneOnItsFloor{};   // no cell of the portal's floor is clear (made by NoteWhetherNoCellOfItsFloorIsClear)
};

} // namespace BotAe
