#include "Rounds.hpp"
#include "../Ask/AskTypes.hpp"

namespace BotCore {

// Of what he throws: how many he has, and the power that is his once. That one lies there, ticks or is just let go is a matter of the moment
static bool IsHisToThrow(const Fact& fact)
{
    const u32 which = IdOf(fact);
    return which == static_cast<u32>(Throwing::eCarries) || which == static_cast<u32>(Throwing::eShrykull) || which > static_cast<u32>(Throwing::eSoMany);
}

bool Rounds::Lasts(const Fact& fact)
{
    switch (KindOf(fact))
    {
        case FactKind::eSwitch:
        case FactKind::eDead:
        case FactKind::eRescued:
        case FactKind::eHolds:
        case FactKind::eFollowing:
        case FactKind::eAnswered:
        case FactKind::eLeft:
            return true;
        case FactKind::eThrown:
            return IsHisToThrow(fact);
        case FactKind::eBeast:
            return fact.mKey == BeastCame().mKey; // (that it is in the path; where it stands and whether it hears him comes and goes)
        default:
            return false;
    }
}

u64 Rounds::KeyOf(const WorldView& view, const Facts& goal, const std::string& plan)
{
    u64 lasting = 0; // (a sum: the order the facts are kept in is no part of it)
    for (const Fact& fact : view.Now().Facts())
    {
        lasting += Lasts(fact) ? Bot::Mix().Add(fact.mKey).Add(static_cast<u32>(fact.mValue)).Value() : 0;
    }
    Bot::Mix key(lasting);
    key.Add(static_cast<u32>(view.CellOf(Who::Abe())));
    for (const Fact& fact : goal)
    {
        key.Add(fact.mKey).Add(static_cast<u32>(fact.mValue));
    }
    for (const char letter : plan)
    {
        key.Add(static_cast<unsigned char>(letter));
    }
    return key.Value();
}

} // namespace BotCore
