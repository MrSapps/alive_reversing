#pragma once

#include "Rescuing.hpp"
#include "Stepping.hpp"

namespace BotAe {

// What the parts of StepItOffTheEndOrCallItDown hand on to each other.
struct RescueTask::Calling final
{
    Rescuing& mRe;
    Stepping* mStepping;   // what is known of it stepping off

    s32 mEdge{};   // the edge it is to step off over (made by FindTheEdgeItIsToStepOffOver)
};

} // namespace BotAe
