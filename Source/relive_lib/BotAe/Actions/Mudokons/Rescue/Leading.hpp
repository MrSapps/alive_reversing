#pragma once

#include "Rescuing.hpp"

namespace BotAe {

// What the parts of LeadItToThePortal hand on to each other.
struct RescueTask::Leading final
{
    Rescuing& mRe;

    s32 mNode{};   // the cell on the portal's floor he is to be at (made by FindTheCellByThePortal)
    s32 mOther{};   // the cell on the other side of the portal (made by FindTheCellsOnEitherSideOfThePortal)
    s32 mLeadNode{};   // the cell he leads it to (made by LeadItToASideOutOfReachOfItsDovesInAo)
};

} // namespace BotAe
