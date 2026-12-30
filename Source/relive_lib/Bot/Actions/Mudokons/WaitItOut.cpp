#include "WaitItOut.hpp"
#include <algorithm>
#include <iterator>
#include "../../Moves/Line.hpp"

namespace BotCore {

static const s32 kDearest = 8; // search: the cost of waiting, many times a walk: every other way to a hello is tried first

Facts WaitItOut::Leaves(const WorldView& view) const
{
    Facts left;
    std::transform(view.Mudokons().begin(), view.Mudokons().end(), std::back_inserter(left), [](const Mudokon& mud) { return Following(mud.mId); });
    return left;
}

Lines WaitItOut::InputToPerform(const WorldView&) const
{
    return {{Step::Until(NobodyListens())}};
}

s32 WaitItOut::Cost(const Bot::NavGraph&) const
{
    return kDearest * kRoughCost;
}

void WaitItOut::Find(const WorldView&, PossibleActions& offers)
{
    offers.Add<WaitItOut>();
}

} // namespace BotCore
