#include "BeShrykull.hpp"
#include <map>

namespace BotCore {

Facts BeShrykull::ExpectedResult() const
{
    Facts changes = {Thrown(Throwing::eShrykull, false)};
    for (const u32 thing : mThings)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

Lines BeShrykull::InputToPerform(const WorldView&) const
{
    return {{Step::HoldUntil(Bot::Btn::eChant, Thrown(Throwing::eShrykull, false))}};
}

void BeShrykull::Find(const WorldView& view, PossibleActions& offers)
{
    if (!view.IsTrue(Thrown(Throwing::eShrykull)))
    {
        return;
    }
    std::map<s32, std::pair<u32, std::vector<u32>>> screens;
    for (const Target& target : view.Targets())
    {
        if (target.mEats || target.mFalls)
        {
            continue; // (a Paramite is none of those it zaps, nor is a sack of honey: Shrykull::CanKill)
        }
        auto& [first, things] = screens.insert({view.Map().CameraOf(target.mX, target.mY), {target.mId, {}}}).first->second;
        things.push_back(target.mStopKey);
    }
    for (const auto& [camera, there] : screens)
    {
        offers.Add<BeShrykull>(there.first, there.second);
    }
}

} // namespace BotCore
