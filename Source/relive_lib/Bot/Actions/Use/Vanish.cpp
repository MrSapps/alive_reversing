#include "Vanish.hpp"
#include <algorithm>

namespace BotCore {

bool Vanish::CanHaveThePower(const View& view)
{
    const bool given = std::any_of(view.Levers().begin(), view.Levers().end(), [](const Lever& lever) { return lever.mHidesHim; });
    return !view.IsTrue(Unseen()) && (given || view.IsTrue(CanVanish()));
}

void Vanish::Find(const View& view, Offers& offers)
{
    if (!CanHaveThePower(view))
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
