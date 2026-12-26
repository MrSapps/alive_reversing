#include "Vanish.hpp"
#include <algorithm>

namespace BotCore {

void Vanish::Find(const View& view, Offers& offers)
{
    const bool given = std::any_of(view.Levers().begin(), view.Levers().end(), [](const Lever& lever) { return lever.mHidesHim; });
    if (view.IsTrue(Unseen()) || !(given || view.IsTrue(CanVanish())))
    {
        return;
    }
    Facts changes = {Unseen()};
    for (const Hunter& hunter : view.Hunters())
    {
        changes.push_back(Changed(NumberOfGuid(hunter.mGuid)));
    }
    for (const Sligger& slig : view.Sligs())
    {
        changes.push_back(Changed(slig.StopperKey()));
    }
    offers.Add<Vanish>(changes);
}

} // namespace BotCore
