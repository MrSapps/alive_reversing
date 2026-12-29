#include "RingBlast.hpp"
#include <set>

namespace BotCore {

Facts RingBlast::ExpectedResult() const
{
    Facts changes = {HasRing(false)};
    for (const RingTarget& thing : mThings)
    {
        changes.push_back(Dead(thing.mId));
        changes.push_back(Changed(thing.mStopKey));
    }
    return changes;
}

// The chant is held until the ring has left him, and he stands until each thing is gone and nothing blows up any more
Lines RingBlast::InputToPerform(const WorldView&) const
{
    Line line = {Step::HoldUntil(Bot::Btn::eChant, HasRing(false)), Step::Until(ChantOver())};
    for (const RingTarget& thing : mThings)
    {
        line.push_back(Step::Until(Dead(thing.mId)));
    }
    line.push_back(Step::Until(Thrown(Throwing::eBusy, false)));
    return {line};
}

void RingBlast::Find(const WorldView& view, PossibleActions& offers)
{
    std::set<u32> screens;
    for (const RingTarget& thing : view.RingTargets())
    {
        screens.insert(thing.mScreen);
    }
    for (const u32 screen : screens)
    {
        std::vector<RingTarget> things;
        std::copy_if(view.RingTargets().begin(), view.RingTargets().end(), std::back_inserter(things), [screen](const RingTarget& thing) { return thing.mScreen == screen; });
        offers.Add<RingBlast>(screen, things);
    }
}

} // namespace BotCore
