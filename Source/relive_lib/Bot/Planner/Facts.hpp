#pragma once

#include "Goap.hpp"
#include "../World/Who.hpp"
#include "../../data_conversion/guid.hpp"

// The facts the search is made of. One function a fact; a fact is a Goap::Fact (key, value) with the key packed from a kind and
// its arguments, so that the search (Bot/Goap) is used as it is. The game's enums in the arguments, no raw numbers.
// May know: how a key is packed. Nothing about what makes a fact true: that is WorldView::IsTrue.
// About 140 lines (Facts.cpp: the packing and the log text of a fact).
namespace BotCore {

using Cell = s32;

enum class FactKind : u32
{
    eAt = 1,
    eHolds,
    eSwitch,
    eAnswered,
    eWaitsForAWord,
    eBirdsAt,
    eFollowing,
    eRescued,
    eDead,
    eStandsBy,
    eChanged,
    eLeft,
    eIn,
    eCalm, // a Slig that does not know of him (the game's own test, GameSide::SligKnowsOfAbe); the id is the number of its object's Guid
    eFirst, // the Slig is the first of its screen in the game's object list: the one a chant on that screen takes (Abe::FindObjectToPossess)
    eDucks, // the Mudokon is down in its duck, so that a shot goes over it; with the other body's bit: it is at ease
    ePortalOpen, // the bird portal is open now: a hop takes him in (IBirdPortal::IsActivePortalState)
    eThrown, // what the game says of the things he throws; the id says which question (Throwing)
    eRidesWith, // the Mudokon stands on the lift he stands on
    eStandsOn, // the stretch of floor the Mudokon is on (Drops::Stretches): as far as it gets after him by itself
    eOnFloorOf, // Abe is on his feet on the stretch of floor of a cell, wherever on it
    eThrough, // Abe stands on the floor under the trap door of a lever (its id); with the other body's bit: a Mudokon turns the wheel of that id
    eWaitsAt, // the Mudokon stands in that cell and waits for a word
    eComesUpOn, // Abe stands on the stretch of floor of a cell, or pulls himself up on to it: the up key has done its work
    eComesBy, // the Mudokon that follows has stopped by a lever (its id): it waits for a word
    eWaitsBy, // the Mudokon stands by a lever (its id) and follows nobody
    eHunts, // a Scrab or a Slog is after somebody: its own brain says so (and two more values: it eats, it stands on a lift's platform)
    eChantOver, // of Abe himself (His): he chants no more, or the chant has given him a Slig; he has the ring's power
    eHangsBy, // Abe hangs from the ledge of the floor of a cell (value 0: from any ledge)
    eTalk, // how far a talk with who wants to hear a code is (Talking); the id is its own
    eBeast, // the beast he rides (AO's Elum) stands still with nobody on it: on his screen (id 0), or on the spot where he stands in a cell (id 1); or it is in this path at all (id 2); or he sits on it and it stands (id 3)
    eCount, // (the last: how many there are)
};
// The questions of eThrown, each read from the game now (ThrowFacts)
enum class Throwing : u8
{
    eCarries, // he has at least one on him
    eGiven,   // one is out or on him (the game's ThrowableArray counts it): no sack and no machine gives another
    eLies,    // one lies where it can be picked up
    eLetsGo,  // he is in the throw itself: letting go of the key no longer takes it back
    eBusy,    // one is in the air or ticking, or something is blowing up
    eShrykull, // no thing, but his to use once: the power to be the Shrykull
    eMeat,    // what he has on him is meat: it kills no Slig and sets off no mine. It stays what it was when he comes to where the sacks give something else (ThrowableCarry)
    eSoMany,   // (the last: this and a number, he has that many on him, or more: CarriesSoMany)
};
// The facts of Abe himself, which share a kind
enum class His : u8
{
    eChantOver,
    eRing, // the ring's power is on him (a Mudokon gave it): his next chant blows up what the game lets it (AbilityRing)
    eLiftsRest, // (of where he is) every lift about stands at one of its stops: none is on its way
    eInWell, // a well has him: it takes him in, carries him or throws him out
    eCanVanish, // the next chant makes him unseen for a while (a lock with a spirit in it gave him that)
    eUnseen,    // he is unseen now: no creature minds him, those that were after him lose him
    eBrew,  // he has a brew in him: his fart is one he can steer (Exoddus)
    eHeals, // his next chant heals the sick on his screen (a ring gave him that)
    eNoBees, // no swarm of bees is after him (any more)
    eKennelsSpent, // (of the path) every Slog kennel that is set going has let out all it has, and no Slog that is awake is about
    eFlies,      // what he flies takes a key: his fart, or a flying Slig he has taken over (whose: the value, Flies)
    eReached,    // his chant has reached a flying Slig: it is being taken over, or is his (whose: the value, Reached)
    eFlyerWhole, // nothing has hit what he flies
    eRunAt, // somebody runs at him on his floor (WhoComes): from which side and how near is the value
};
// The facts of the beast he rides, which share a kind
enum class OfTheBeast : u8
{
    eBy,
    eIn,
    eCame,
    eRidesStill,
    eHeld,
    eReaches,
    eHeReaches,
    eHeStands,
    eEats,
    eFreed,
    eStays,
    eCharged,
    eLives,
    eDown,
};
// How far a talk is with a sentry, a Mudokon that sings or a door's lock, read from the game now (TalkFacts)
enum class Talking : u8
{
    eGone, // it is not there (any more)
    eNot,  // it says something itself, or nothing
    eWantsHello,
    eWantsCode, // its own words are said: what is said now is held up against its code
};
// The way something is done, where the order of a path says it (Order.hpp): by a throw, through a trap door, by taking a Slig over
enum class How : u8
{
    eAny,
    eAlone, // by none of the others: on his own feet, past whoever is there
    eThrow,
    eDrop,
    eTake,
    eDefuse,
};
using Fact = Bot::Goap::Fact;
using Facts = std::vector<Fact>;

// A place is a set of cells the game accepts for something: where a hello is answered by a Mudokon, where a portal's chant opens it, where a lever
// is pulled from, where an exit is taken. No cell is picked here: the Go to a place takes the nearest by the map's way and the game says whether it works.
enum class PlaceKind : u8
{
    eHello,
    eChant,
    eLeverStand,
    eExit,
    eOffScreen, // the cells whose screen is not the portal's, on one side of it (OffScreenPlace): the game makes its object anew when it loads the portal's screen again
    eSligScreen, // every cell of the screen a Slig is on: Abe's chant takes a Slig only on his own screen
    eShootFrom, // cells of the floor of a Slig, from which the held Slig is asked to shoot it (the game says which reach); of a kennel those just off its screen too: it runs in from there (EmptyKennel)
    eNearer, // cells on the screen of a thing that hits him the same time after every start: its clock begins as he comes, so he times it from there (Runner)
    eGiver,     // cells from which a boom machine's button is pressed (the game's own test: he stands in its TLV)
    eThrowFrom, // cells near a thing from which a throw at it is asked: the game says from which one, and how, it is hit
    eBeyond, // cells beyond the end of a floor, from which a Mudokon is called off it (CallOff); the id is the drop's number (WorldView::DropsOfPath)
    eChantFar, // cells of the other floors of a portal's screen, from which his chant opens it too: who stands by it runs in without him (of a portal of his own: every cell it hears him from)
    eBesideBomb, // cells beside a blinking bomb from which he can turn it off by hand
    eHide, // ledges by a bomb to hang from, on another floor than its own, or such floors where there is no ledge (Ambush); the id is the bomb's
    eScreenOf, // every cell of the screen a thing is on (what he can zap as the Shrykull, or blow up with a Mudokon's ring)
    eBesideLever, // cells by a lever, whether it can be pulled from there or not: a Mudokon is called to it
    eMount, // the cell what he rides stands in, where it goes on rails and comes to no call: he gets in there
    eCount, // (the last: how many there are)
};

// The place of the cells off a portal's screen on its left or its right (the id of a place holds the portal and the side)
inline u32 OffScreenId(u32 portal, bool right)
{
    return portal * 2 + (right ? 1 : 0); // packing
}
inline u32 PortalOfOffScreen(u32 id)
{
    return id / 2; // packing
}

struct Place final
{
    PlaceKind mKind = PlaceKind::eHello;
    u32 mId = 0; // the Mudokon, portal, lever (its entity id) the exit's index or the portal off whose screen it is
    bool operator==(const Place& other) const { return mKind == other.mKind && mId == other.mId; }
};

Fact In(Who who, Place place);            // who stands in one of the place's cells, on his feet
bool AsIn(const Fact& fact, Who& who, Place& place);
// How a fact is read from the game as it is (LiveFacts.cpp)
enum class Reading : u8
{
    eNot,     // nothing reads it: a wait for it can not end
    eYesOrNo, // it is so, or it is not (value 0)
    eByValue, // it has one of several values, and 0 may be one of them
};
Reading ReadingOf(const Fact& fact);
Fact At(Who who, Cell cell);             // who stands in that cell of the map, on his feet
Fact HoldsNobody();                      // the pad is Abe's: he has taken no Slig over (Holds of the id no Slig has)
Fact Holds(u32 sligId);                  // Abe has taken that Slig over (he is who it is)
Fact SwitchIs(s32 switchId, s32 value);  // the game's switch has that value
Fact NobodyListens();                    // no Mudokon is alerted now, so a hello is answered (Answered of the id no Mudokon has)
Fact Answered(u32 mudId);                // the Mudokon has answered a hello
Fact First(u32 sligId);                  // it is the one the game takes over on its screen
Fact Calm(u32 sligNumber);              // a Slig does not know of him (the number of its object's Guid)
Fact BirdsAt(u32 portalId);              // the portal's birds are not scared away: it is there and will open to a chant (the game reads it)
Fact PortalOpen(u32 portalId);           // the bird portal is open now: he can hop into it
Fact WaitsForAWord(u32 mudId);           // the Mudokon waits for a word now: only then is one he says heard
inline Fact WaitsOnScreen(u32 mudId, s32 screen) { return {WaitsForAWord(mudId).mKey, 2 + screen}; } // the same, and it does on that screen of the map
inline Fact BidesOn(u32 mudId, s32 screen) { return {WaitsForAWord(mudId).mKey, -2 - screen}; } // it is on that screen of the map, whether it waits for a word or listens to nobody (packing: below nought)
Fact Hunts(u32 hunterId, bool yes = true); // a Scrab or a Slog is after him (its id); not: it has lost him, or it is dead
static const s32 kOnALift = 4; // packing: the values of eHunts from the fifth on (0 to 3: it has lost him, is after him, eats, came to heel)
inline Fact OnALift(u32 hunterId, s32 stop) { return {Hunts(hunterId).mKey, kOnALift + stop}; } // a Scrab or a Slog stands on the platform of the lift at that stop (the map's feature)
Fact Eats(u32 hunterId, bool heels = false); // a Paramite is at meat, or a Slog at a bone, and eats it: he is nothing to it
static const u32 kAnyHunter = 0; // (of no hunter: Eats of whichever Slog has got the bone)
inline Fact Heels(u32 hunterId) { return Eats(hunterId, true); } // a Slog has come to the Slig that called it and waits for its word
Fact Ducks(u32 mudId);                  // the Mudokon is down in its duck (a Slig's "look out"): a shot goes over it
Fact AtEase(u32 mudId, bool yes = true); // the Mudokon is itself: neither sad, angry nor sick, so that it does what it is told
Fact Thrown(Throwing what, bool yes = true); // what the game says of the things he throws
inline Fact CarriesSoMany(u32 number) { return Thrown(static_cast<Throwing>(static_cast<u32>(Throwing::eSoMany) + number)); } // that many to throw on him, or more
Fact RidesWith(u32 mudId);              // the Mudokon stands on the lift he stands on: it rides with him
Fact Following(u32 mudId);               // the Mudokon follows Abe
Fact Rescued(u32 mudId);                 // through its portal, seen in the game (World::mRescued)
Fact Armed(u32 bombId);                  // a bomb (UXB) is on: the other value of Dead
Fact Dead(u32 id);                       // a Slig is dead, or a mine, a bomb, a security orb is gone
Fact StandsOn(u32 mudId, s32 stretch);   // the Mudokon is on that stretch of floor
Fact SligFalls(u32 sligId);               // the Slig is in the air
Fact SligOnFloorOf(u32 sligId, Cell cell); // the Slig stands on the stretch of floor of that cell
Fact ComesUpOn(Cell cell);                // the same, or he pulls himself up on to it (no key is needed any more)
Fact OfHim(His what, bool yes = true);
inline Fact ChantOver() { return OfHim(His::eChantOver); } // the chant has come to its end: he is free again, or a Slig is his
inline Fact HasRing(bool yes = true) { return OfHim(His::eRing, yes); } // the ring's power is on him
inline Fact LiftsRest(bool yes = true) { return OfHim(His::eLiftsRest, yes); } // no lift is on its way
inline Fact CanVanish() { return OfHim(His::eCanVanish); }
inline Fact Unseen() { return OfHim(His::eUnseen); }
inline Fact HasBrew(bool yes = true) { return OfHim(His::eBrew, yes); }
inline Fact Heals(bool yes = true) { return OfHim(His::eHeals, yes); }
inline Fact Flies(u32 flierId) { return {OfHim(His::eFlies).mKey, static_cast<s32>(flierId) + 1}; } // he flies that flying Slig (kHisFart: his fart)
inline Fact Reached(u32 flierId) { return {OfHim(His::eReached).mKey, static_cast<s32>(flierId) + 1}; } // (the chant key let go of only when it is his is one that begins its end: Brain_12_Possessed)
static const u32 kHisFart = 0; // packing: no flying Slig of a path has that id
inline Fact FliesNothing() { return OfHim(His::eFlies, false); } // it has blown up, or he has not begun
inline Fact FlyerWhole() { return OfHim(His::eFlyerWhole); } // what he flies has not been shot, bombed or fried
inline Fact KennelsSpent() { return OfHim(His::eKennelsSpent); } // no more Slogs come
inline Fact NoBees() { return OfHim(His::eNoBees); } // no bees are after him: they have let go of him, or took another
inline Fact RunsAtHim(bool fromTheLeft, s32 cells) { return {OfHim(His::eRunAt).mKey, cells * 2 + (fromTheLeft ? 1 : 0)}; } // packing: somebody who hunts comes at him and is that near
inline Fact InWell() { return OfHim(His::eInWell); } // a well has him
Fact Talk(u32 id, Talking how);         // how far the talk with it is
Fact InBells(bool yes = true);           // he has taken over the bells of a lock: the pad rings them (Holds of an id no Slig has)
Fact HangsBy(Cell cell);                 // he hangs from the ledge of that floor (-1: from any ledge)
Fact OnFloorOf(Cell cell);                // Abe stands on the stretch of floor of that cell
Fact OfBeast(OfTheBeast what, s32 value = 1);
inline Fact BeastBy() { return OfBeast(OfTheBeast::eBy); }                      // the beast stands still on his screen: it hears a word
inline Fact BeastCame() { return OfBeast(OfTheBeast::eCame); } // the beast is alive in this path (its bell has brought it, or it came along)
inline Fact BeastLives() { return OfBeast(OfTheBeast::eLives); } // the same, on its way or in the air too
inline Fact RidesStill() { return OfBeast(OfTheBeast::eRidesStill); } // he sits on the beast and it stands: the down key gets him off
inline Fact BeastEats() { return OfBeast(OfTheBeast::eEats); } // it is at its honey and hears nobody
inline Fact BeastFreed() { return OfBeast(OfTheBeast::eFreed); } // bees have driven it from its honey, and it stands and listens
inline Fact BeastStays() { return OfBeast(OfTheBeast::eStays); } // it does not come after him: he told it to wait, or it eats
inline Fact BeastIn(Cell cell) { return OfBeast(OfTheBeast::eIn, cell + 1); } // the beast stands still where he stands, in that cell: the up key gets him on
// He is on what he rides and it stands on that spot of the world (RidesStill's own value is 1: wherever)
inline Fact RidesStillAt(s32 x, s32 y)
{
    return {RidesStill().mKey, 2 + y * 65536 + x}; // packing
}
// He has taken over that Paramite or Scrab, and it is up to a key (it stands); 0: he holds none, he is himself again
inline Fact HoldsBeast(u32 hunterId) { return OfBeast(OfTheBeast::eHeld, static_cast<s32>(hunterId)); }
inline Fact HeReaches(s32 x, bool left) { return OfBeast(OfTheBeast::eHeReaches, x * 2 + (left ? 1 : 0)); } // packing: Abe himself has come to x, going that way
inline Fact HeStands() { return OfBeast(OfTheBeast::eHeStands); } // packing: Abe himself is idle, he neither walks nor slides
inline Fact BeastIsCharged() { return OfBeast(OfTheBeast::eCharged); } // packing: the Scrab he holds has howled, and its next attack is the spin
inline Fact BeastIsDown(u32 hunterId) { return OfBeast(OfTheBeast::eDown, static_cast<s32>(hunterId)); } // that Paramite is on a floor: it has come down its web
// The one he holds has come to x, going that way
inline Fact BeastReaches(s32 x, bool left) { return OfBeast(OfTheBeast::eReaches, x * 2 + (left ? 1 : 0)); } // packing
Fact Through(u32 leverId);               // Abe stands on the floor under the trap door that lever opens
Fact Turned(u32 wheelId, bool yes = true); // a Mudokon turns that wheel now
Fact ComesBy(u32 mudId, u32 leverId);   // the Mudokon has come to that lever and waits for a word
Fact WaitsBy(u32 mudId, u32 leverId);   // it stands there and follows nobody
Fact WaitsAt(u32 mudId, Cell cell);      // the Mudokon stands in that cell and waits for a word
Fact StandsBy(u32 mudId, u32 portalId);  // the Mudokon stands at the portal's chant cell
// The same of a Slig that hears a Glukkon: a Mudokon's fact with the other body's bit (Live in WorldViewGlukkons.cpp)
inline Fact OfTheSlig(const Fact& mudokons) { return {mudokons.mKey ^ At(Who::Slig(0), 0).mKey ^ At(Who::Abe(), 0).mKey, mudokons.mValue}; }
inline Fact SligHears(u32 sligId) { return OfTheSlig(WaitsForAWord(sligId)); } // it listens to the Glukkon he holds and waits for its next word
inline Fact FiresAtTheLast(u32 sligId) { return {SligHears(sligId).mKey, 2}; } // it fires, as the Glukkon told it, and of what the kennels let out no more than one is left on its floor
inline Fact SligComesBy(u32 sligId, u32 leverId) { return OfTheSlig(ComesBy(sligId, leverId)); } // so it does, and "do it" would have it pull that lever
inline Fact SligOnItsLift(u32 sligId) { return OfTheSlig(RidesWith(sligId)); } // so it does, and "do it" would have it send the lift it stands on
inline Fact ItIsThere(u32 glukkonId, bool yes = true) { return {Dead(glukkonId).mKey, yes ? 0 : 1}; } // a Glukkon is in, or its switch has called it and it comes
inline Fact GlukkonOn(u32 glukkonId, s32 floor) { return StandsOn(glukkonId, floor); } // it is on that floor (GlukkonsHere::Floors): as far as it gets on foot without a drop
// What a never names: the creature that stopped a line. The game said never under the stopper's state key; Changed(id) is a fact that is false
// now and that an action makes true by naming what it does to the creature (Dead, Held, the switch it stands on). Nobody but the game says
// "no threat": after the action the game is asked again, under the new key.
Fact Changed(u32 id);
Fact Left(s32 exitIndex);                // the path was left by that exit of the map
// Unpack a fact made by At (false for any other kind): the cells that actions need and change, for Go
bool AsAt(const Fact& fact, Who& who, Cell& cell);
// The number a thing's Guid goes by in a fact (the look-ahead names a stopper by its Guid)
u32 NumberOfGuid(const Guid& guid);
// The number of a set of things taken as one (a never with several stoppers: one of them changing is enough); of one thing it is its own number
u32 NumberOfGuids(const std::vector<Guid>& guids);
// Whether the game shows the fact: Changed is a fact about what a never waits for, nothing in the game is it
bool IsObservable(const Fact& fact);
FactKind KindOf(const Fact& fact);
bool IsOfASlig(const Fact& fact); // about the Slig he holds, not him
u32 IdOf(const Fact& fact);  // the creature, switch or exit the fact is about

// The values of Fact::mKind-like groups, for the log: "Rescued(1007)"
std::string FactText(const Fact& fact);

} // namespace BotCore
