#include "Facts.hpp"
#include <functional>

namespace BotCore {

// A key is the kind (5 bits), whose body (1 bit) and the id (26 bits); the value is what the kind says it is.
static const u32 kKindShift = 27;     // packing
static const u32 kSligBit = 26;       // packing
static const u32 kIdMask = 0x3FFFFFF; // packing
static const u32 kKinds = 32;         // packing: a kind that does not fit would be another fact (eDucks, the 17th in 4 bits, was none at all)
static_assert(static_cast<u32>(FactKind::eCount) <= kKinds, "a fact's kind no longer fits its key");

static u32 Key(FactKind kind, u32 id, bool slig = false)
{
    return (static_cast<u32>(kind) << kKindShift) | (slig ? 1u << kSligBit : 0u) | (id & kIdMask);
}

FactKind KindOf(const Fact& fact)
{
    return static_cast<FactKind>(fact.mKey >> kKindShift);
}

u32 IdOf(const Fact& fact)
{
    return fact.mKey & kIdMask;
}

// The cell is kept as cell + 1: a fact that is not in the state is 0
static const u32 kPlaceShift = 22;                // packing
static const u32 kPlaceIdMask = 0x3FFFFF;         // packing
static const u32 kPlaceKindMask = 0xF;            // packing
static_assert(static_cast<u32>(PlaceKind::eCount) <= kPlaceKindMask + 1, "a place's kind no longer fits its key");

Fact In(Who who, Place place)
{
    return {Key(FactKind::eIn, (static_cast<u32>(place.mKind) << kPlaceShift) | (place.mId & kPlaceIdMask), who.mKind == Who::Kind::eSlig), 1};
}

bool AsIn(const Fact& fact, Who& who, Place& place)
{
    if (KindOf(fact) != FactKind::eIn)
    {
        return false;
    }
    who = (fact.mKey & (1u << kSligBit)) ? Who::Slig(0) : Who::Abe();
    place.mKind = static_cast<PlaceKind>((IdOf(fact) >> kPlaceShift) & kPlaceKindMask);
    place.mId = IdOf(fact) & kPlaceIdMask;
    return true;
}

bool IsObservable(const Fact& fact)
{
    return KindOf(fact) != FactKind::eChanged;
}

u32 NumberOfGuid(const Guid& guid)
{
    return static_cast<u32>(std::hash<std::string>()(guid.ToString()) & kIdMask);
}

u32 NumberOfGuids(const std::vector<Guid>& guids)
{
    if (guids.size() == 1)
    {
        return NumberOfGuid(guids[0]);
    }
    std::string all;
    for (const Guid& guid : guids)
    {
        all += guid.ToString();
    }
    return static_cast<u32>(std::hash<std::string>()(all) & kIdMask);
}

Fact At(Who who, Cell cell)
{
    return {Key(FactKind::eAt, who.mId, who.mKind == Who::Kind::eSlig), cell + 1};
}

Fact HoldsNobody()
{
    return Holds(0);
}

Fact Holds(u32 sligId)
{
    return {Key(FactKind::eHolds, sligId), 1};
}

Fact SwitchIs(s32 switchId, s32 value)
{
    return {Key(FactKind::eSwitch, static_cast<u32>(switchId)), value};
}

Fact BirdsAt(u32 portalId)
{
    return {Key(FactKind::eBirdsAt, portalId), 1};
}

Fact PortalOpen(u32 portalId)
{
    return {Key(FactKind::ePortalOpen, portalId), 1};
}

Fact WaitsForAWord(u32 mudId)
{
    return {Key(FactKind::eWaitsForAWord, mudId), 1};
}

Fact RidesWith(u32 mudId)
{
    return {Key(FactKind::eRidesWith, mudId), 1};
}

Fact Ducks(u32 mudId)
{
    return {Key(FactKind::eDucks, mudId), 1};
}

Fact Thrown(Throwing what, bool yes)
{
    return {Key(FactKind::eThrown, static_cast<u32>(what)), yes ? 1 : 0};
}

Fact NobodyListens()
{
    return Answered(0);
}

Fact Answered(u32 mudId)
{
    return {Key(FactKind::eAnswered, mudId), 1};
}

Fact Following(u32 mudId)
{
    return {Key(FactKind::eFollowing, mudId), 1};
}

Fact Rescued(u32 mudId)
{
    return {Key(FactKind::eRescued, mudId), 1};
}

Fact Armed(u32 bombId)
{
    return {Dead(bombId).mKey, 0};
}

Fact Dead(u32 id)
{
    return {Key(FactKind::eDead, id), 1};
}

Fact StandsBy(u32 mudId, u32 portalId)
{
    return {Key(FactKind::eStandsBy, mudId), static_cast<s32>(portalId)};
}

Fact StandsOn(u32 mudId, s32 stretch)
{
    return {Key(FactKind::eStandsOn, mudId), stretch};
}

Fact OnFloorOf(Cell cell)
{
    return {Key(FactKind::eOnFloorOf, 0), cell + 1};
}

Fact SligFalls(u32 sligId)
{
    return {Key(FactKind::eOnFloorOf, sligId, true), 0}; // (on the floor of no cell)
}

Fact SligOnFloorOf(u32 sligId, Cell cell)
{
    return {Key(FactKind::eOnFloorOf, sligId, true), cell + 1};
}

Fact ComesUpOn(Cell cell)
{
    return {Key(FactKind::eComesUpOn, 0), cell + 1};
}

Fact ChantOver()
{
    return {Key(FactKind::eChantOver, 0), 1};
}

Fact HangsBy(Cell cell)
{
    return {Key(FactKind::eHangsBy, 0), cell + 1};
}

// The facts of the beast share a kind: which of them is the key's id
enum class OfTheBeast : u32
{
    eBy,
    eIn,
    eCame,
    eRidesStill,
};

Fact BeastBy()
{
    return {Key(FactKind::eBeast, static_cast<u32>(OfTheBeast::eBy)), 1};
}

Fact BeastCame()
{
    return {Key(FactKind::eBeast, static_cast<u32>(OfTheBeast::eCame)), 1};
}

Fact RidesStill()
{
    return {Key(FactKind::eBeast, static_cast<u32>(OfTheBeast::eRidesStill)), 1};
}

Fact BeastIn(Cell cell)
{
    return {Key(FactKind::eBeast, static_cast<u32>(OfTheBeast::eIn)), cell + 1};
}

Fact Through(u32 leverId)
{
    return {Key(FactKind::eThrough, leverId), 1};
}

Fact ComesBy(u32 mudId, u32 leverId)
{
    return {Key(FactKind::eComesBy, mudId), static_cast<s32>(leverId)};
}

Fact WaitsBy(u32 mudId, u32 leverId)
{
    return {Key(FactKind::eWaitsBy, mudId), static_cast<s32>(leverId)};
}

Fact WaitsAt(u32 mudId, Cell cell)
{
    return {Key(FactKind::eWaitsAt, mudId), cell + 1};
}

Fact Hunts(u32 hunterId, bool yes)
{
    return {Key(FactKind::eHunts, hunterId), yes ? 1 : 0};
}

Fact Changed(u32 id)
{
    return {Key(FactKind::eChanged, id), 1};
}

Fact First(u32 sligId)
{
    return {Key(FactKind::eFirst, sligId), 1};
}

Fact Calm(u32 sligNumber)
{
    return {Key(FactKind::eCalm, sligNumber), 1};
}

Fact Left(s32 exitIndex)
{
    return {Key(FactKind::eLeft, static_cast<u32>(exitIndex)), 1};
}

bool AsAt(const Fact& fact, Who& who, Cell& cell)
{
    if (KindOf(fact) != FactKind::eAt)
    {
        return false;
    }
    who = (fact.mKey & (1u << kSligBit)) ? Who::Slig(IdOf(fact)) : Who::Abe();
    cell = fact.mValue - 1;
    return true;
}

std::string FactText(const Fact& fact)
{
    static const char* const names[] = {"?", "At", "Holds", "Switch", "Answered", "WaitsForAWord", "BirdsAt", "Following", "Rescued", "Dead", "StandsBy", "Changed", "Left", "In", "Calm", "First", "Ducks", "PortalOpen", "Thrown", "RidesWith", "StandsOn", "OnFloorOf", "Through", "WaitsAt", "ComesUpOn", "ComesBy", "WaitsBy", "Hunts", "ChantOver", "HangsBy", "Beast"};
    static_assert(sizeof(names) / sizeof(names[0]) == static_cast<std::size_t>(FactKind::eCount), "a fact has no name");
    const u32 kind = fact.mKey >> kKindShift;
    const std::string name = kind < sizeof(names) / sizeof(names[0]) ? names[kind] : "?";
    const bool slig = (fact.mKey & (1u << kSligBit)) != 0;
    if (KindOf(fact) == FactKind::eIn)
    {
        Who who;
        Place place;
        AsIn(fact, who, place);
        static const char* const places[] = {"Hello", "Chant", "LeverStand", "Exit", "OffScreen", "SligScreen", "ShootFrom", "Nearer", "Giver", "ThrowFrom", "Beyond", "ChantFar", "BesideBomb", "Hide", "BesideLever"};
        static_assert(sizeof(places) / sizeof(places[0]) == static_cast<std::size_t>(PlaceKind::eCount), "a place has no name");
        return std::string("In(") + (slig ? "Slig " : "") + places[static_cast<u32>(place.mKind)] + "#" + std::to_string(place.mId) + ")=" + std::to_string(fact.mValue);
    }
    return name + (slig ? "(Slig " : "(") + std::to_string(IdOf(fact)) + ")=" + std::to_string(KindOf(fact) == FactKind::eAt || KindOf(fact) == FactKind::eWaitsAt || KindOf(fact) == FactKind::eOnFloorOf || KindOf(fact) == FactKind::eComesUpOn || KindOf(fact) == FactKind::eHangsBy ? fact.mValue - 1 : fact.mValue);
}

} // namespace BotCore
