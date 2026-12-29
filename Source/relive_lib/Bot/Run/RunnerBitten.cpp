#include "Runner.hpp"
#include <algorithm>

// He does not go through the bites of what he can have killed first.
namespace BotCore {

// Only a kill that is at hand counts: nothing shuts the beast in, and he stands in the place it is taken from (the cells of that place as the view has them: also of a
// beast that is still on its way down to its floor). The rule orders two things he can do from where he is. Anywhere else he goes through the bites as he always did, and no
// way to a beast far off is made for it
static bool IsAtHand(const Action& offer, const WorldView& view)
{
    const Facts needs = offer.Preconditions();
    return std::all_of(needs.begin(), needs.end(), [&](const Fact& need) {
        Who who;
        Place place;
        if (!AsIn(need, who, place))
        {
            return view.IsTrue(need);
        }
        const std::vector<Cell> cells = view.CellsOf(place);
        return std::find(cells.begin(), cells.end(), view.CellOf(who)) != cells.end();
    });
}

// The hunters that another action on offer kills (a Paramite he takes over kills the Fleeches of its floor): health one of them takes from him ends a try of this action
// as hurt, also on the way to the end of the game alone. The game says who bit; that makes them its stoppers, and the action that kills them is planned before it (an early
// never). Where that leaves no plan it is let go (LiftEarlyNevers), and from there he is asked as before: none, a bite or two is nothing
std::vector<Guid> Runner::WhoseBitesHeMinds(const Action& action, const WorldView& view) const
{
    std::vector<Guid> minded;
    for (const Hunter& hunter : mNothingToChange.count(action.Text()) != 0 ? std::vector<Hunter>() : view.Hunters())
    {
        const auto kills = [&](const std::unique_ptr<Action>& offer) {
            const Facts changes = offer->ExpectedResult();
            return offer.get() != &action && IsAtHand(*offer, view) && std::find(changes.begin(), changes.end(), Dead(hunter.mId)) != changes.end();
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
