#pragma once

#include "Rescuing.hpp"

namespace BotAe {

// What the parts of Chant hand on to each other.
struct RescueTask::Chanting final
{
    Rescuing& mRe;

    bool mAoOpen{};   // an open portal of its own was seen (AO) (made by SeeWhetherItsPortalIsOpen)
};

} // namespace BotAe
