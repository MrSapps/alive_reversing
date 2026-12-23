#include "StepsAction.hpp"

namespace BotAe {

ActionStep ActionStep::GivingUpAfter(s32 asks, const std::string& failure) const
{
    ActionStep step = *this;
    step.mGivingUpAfter = asks;
    step.mFailure = failure;
    return step;
}

ActionStep ActionStep::Saying(const std::string& line) const
{
    ActionStep step = *this;
    step.mLine = line;
    return step;
}

} // namespace BotAe
