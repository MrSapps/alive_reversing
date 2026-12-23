#pragma once

#include "Rescuing.hpp"

namespace BotAe {

// What the parts of TellItToStepOffTheEndOfItsFloorWhereItLandsOnAnotherScreen hand on to each other.
struct RescueTask::Stepping final
{
    Rescuing& mRe;

    const NavGraph* mG{};   // the graph of the floors (made by NoteTheGraphItStepsOffOn)
    const Entity* mLeft{};   // the other Mudokon left on the floor, if any (made by FindAnotherLeftOnTheFloorItSteppedOff)
};

} // namespace BotAe
