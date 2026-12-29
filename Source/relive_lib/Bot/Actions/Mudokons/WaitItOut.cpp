#include "WaitItOut.hpp"
#include "../../Moves/Line.hpp"

namespace BotCore {

static const s32 kDearest = 8; // search: the cost of waiting, many times a walk: every other way to a hello is tried first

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
