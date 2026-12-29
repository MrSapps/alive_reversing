#include "Facts.hpp"

// What is to be said about a fact, apart from how it is packed: whether the game shows it, and as the log names it
namespace BotCore {

bool IsObservable(const Fact& fact)
{
    return KindOf(fact) != FactKind::eChanged;
}

std::string FactText(const Fact& fact)
{
    static const char* const names[] = {"?", "At", "Holds", "Switch", "Answered", "WaitsForAWord", "BirdsAt", "Following", "Rescued", "Dead", "StandsBy", "Changed", "Left", "In", "Calm", "First", "Ducks", "PortalOpen", "Thrown", "RidesWith", "StandsOn", "OnFloorOf", "Through", "WaitsAt", "ComesUpOn", "ComesBy", "WaitsBy", "Hunts", "ChantOver", "HangsBy", "Talk", "Beast"};
    static_assert(sizeof(names) / sizeof(names[0]) == static_cast<std::size_t>(FactKind::eCount), "a fact has no name");
    const u32 kind = static_cast<u32>(KindOf(fact));
    std::string name = kind < sizeof(names) / sizeof(names[0]) ? names[kind] : "?";
    const bool shared = IsOfASlig(fact) && (KindOf(fact) == FactKind::eDucks || KindOf(fact) == FactKind::eThrough); // (two facts of one kind)
    name = shared ? (KindOf(fact) == FactKind::eDucks ? "AtEase" : "Turned") : name;
    const bool slig = IsOfASlig(fact) && !shared;
    if (KindOf(fact) == FactKind::eIn)
    {
        Who who;
        Place place;
        AsIn(fact, who, place);
        static const char* const places[] = {"Hello", "Chant", "LeverStand", "Exit", "OffScreen", "SligScreen", "ShootFrom", "Nearer", "Giver", "ThrowFrom", "Beyond", "ChantFar", "BesideBomb", "Hide", "ScreenOf", "BesideLever", "Mount"};
        static_assert(sizeof(places) / sizeof(places[0]) == static_cast<std::size_t>(PlaceKind::eCount), "a place has no name");
        return std::string("In(") + (slig ? "Slig " : "") + places[static_cast<u32>(place.mKind)] + "#" + std::to_string(place.mId) + ")=" + std::to_string(fact.mValue);
    }
    return name + (slig ? "(Slig " : "(") + std::to_string(IdOf(fact)) + ")=" + std::to_string(KindOf(fact) == FactKind::eAt || KindOf(fact) == FactKind::eWaitsAt || KindOf(fact) == FactKind::eOnFloorOf || KindOf(fact) == FactKind::eComesUpOn || KindOf(fact) == FactKind::eHangsBy ? fact.mValue - 1 : fact.mValue);
}

} // namespace BotCore
