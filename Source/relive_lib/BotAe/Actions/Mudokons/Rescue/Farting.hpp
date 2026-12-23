#pragma once

#include "Rescuing.hpp"

namespace BotAe {

// What the parts of FartAtAMudokonThatStaysByItsWheelToMakeItStepOff hand on to each other.
struct RescueTask::Farting final
{
    Rescuing& mRe;

    const NavGraph* mNav{};   // the graph of the floors (made by FindTheCellsOfItAndItsPortal)
    s32 mMudNode{};   // the Mudokon's cell (made by FindTheCellsOfItAndItsPortal)
    s32 mPortalNode{};   // the portal's cell (made by FindTheCellsOfItAndItsPortal)
};

} // namespace BotAe
