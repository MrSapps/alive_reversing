#include "TurnWith.hpp"

namespace BotCore {

Facts TurnWith::Preconditions() const
{
    Facts needs;
    for (const u32 wheel : mWorks.mWheels)
    {
        needs.push_back(wheel == mOwn.mId ? In(Who::Abe(), {PlaceKind::eLeverStand, wheel}) : Turned(wheel));
    }
    return needs;
}

Facts TurnWith::ExpectedResult() const
{
    Facts changes = {SwitchIs(mWorks.mSwitch, 1)};
    for (const u32 thing : mWorks.mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

Lines TurnWith::InputToPerform(const WorldView&) const
{
    const Fact comes = SwitchIs(mWorks.mSwitch, 1);
    return {{mOwn.mId == 0 ? Step::Until(comes) : Step::HoldUntil(Bot::Btn::eUp, comes)}};
}

std::string TurnWith::Text() const
{
    return mOwn.mId == 0 ? "Wait for the wheels of switch " + std::to_string(mWorks.mSwitch) : "Turn wheel#" + std::to_string(mOwn.mId) + " with the others of switch " + std::to_string(mWorks.mSwitch);
}

} // namespace BotCore
