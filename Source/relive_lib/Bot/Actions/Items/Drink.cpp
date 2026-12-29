#include "Drink.hpp"

namespace BotCore {

static const s32 kDrinks = 200; // search: turns until the brew is in him (he bends down to it first)
static const s32 kIsUp = 200;   // search: turns until he stands again

Lines Drink::InputToPerform(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    return here < 0 ? Lines() : Lines{{Step::HoldUntil(Bot::Btn::eUp, HasBrew(), kDrinks), Step::Until(At(Who::Abe(), here), kIsUp)}};
}

void Drink::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Brewer& brewer : view.Air().mBrewers)
    {
        if (brewer.mLeft > 0 && !brewer.mStands.empty() && !view.IsTrue(HasBrew()))
        {
            offers.Add<Drink>(brewer.mId);
        }
    }
}

} // namespace BotCore
