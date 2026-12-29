#include "Runner.hpp"
#include <algorithm>

// He does not go through the bites of what he can have killed first.
namespace BotCore {

// The hunters that another action on offer kills (a Paramite he takes over kills the Fleeches of its floor): health one of them takes from him ends a try of this action
// as hurt, also on the way to the end of the game alone. The game says who bit; that makes them its stoppers, and the action that kills them is planned before it (an early
// never). Where that leaves no plan it is let go (LiftEarlyNevers), and from there he is asked as before: none, a bite or two is nothing.
// Only a kill that waits for nothing but his coming counts: while it still needs a switch turned (the beast is shut in) he goes through the bites as he always did
std::vector<Guid> Runner::WhoseBitesHeMinds(const Action& action, const WorldView& view) const
{
    std::vector<Guid> minded;
    for (const Hunter& hunter : mNothingToChange.count(action.Text()) != 0 ? std::vector<Hunter>() : view.Hunters())
    {
        const auto kills = [&](const std::unique_ptr<Action>& offer) {
            const Facts changes = offer->ExpectedResult();
            const Facts needs = offer->Preconditions();
            const bool ready = std::all_of(needs.begin(), needs.end(), [&](const Fact& need) { return KindOf(need) == FactKind::eIn || view.IsTrue(need); });
            return offer.get() != &action && ready && std::find(changes.begin(), changes.end(), Dead(hunter.mId)) != changes.end();
        };
        const Facts own = action.ExpectedResult();
        if (std::find(own.begin(), own.end(), Dead(hunter.mId)) == own.end() && std::any_of(mOffers.All().begin(), mOffers.All().end(), kills))
        {
            minded.push_back(hunter.mGuid);
        }
    }
    return minded;
}

} // namespace BotCore
