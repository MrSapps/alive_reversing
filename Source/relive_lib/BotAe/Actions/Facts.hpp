#pragma once

#include "../World/DirectionalStandSpot.hpp"
#include <vector>

// What an action needs before it starts and what it changes: typed facts the game can be asked about (WorldView::IsTrue).
namespace BotAe {

struct Fact final
{
    enum class Kind : u8
    {
        eAbeIsAt,          // he is on cell mA, in whatever state and facing
        eAbeStandsAt,      // see AbeStandsAt below
        eAbeOnFeet,        // not crouched, not hung
        eAbeFaces,         // he faces left (mA 1) or right (mA 0)
        eSwitchIs,         // switch mA has the value mB
        eCarries,          // he holds mB or more of the Item mA
        eHasPower,         // he has the Power mA
        eCrouched,         // he is crouched
        eHanging,          // he hangs from a ledge
        eAbeOffFloor,      // he is off the floor whose y is mA: in the air, or at another height
        eAbeLeftPath,      // he is no longer in path mA (the path key of the game's own numbering)
        eGone,             // the thing with id mA is gone for good (dead, saved, used up) or not there
        eMudIs,            // the Mudokon with id mA is in the MudState mB
        eMudAt,            // the Mudokon with id mA is about, on cell mB
        eLiftIsAt,         // a lift stands at the stop whose x ends are mA and mB, floor y mC
        ePortalOpen,       // the bird portal with id mA is open
        eSwitchIsOn,       // switch mA is on as the game has it (not as a plan reads a gate that was taken away)
        eSlogsOut,         // the Slogs of the stretch of floor of entity mA have all left it and are after him
    };
    Kind mKind = Kind::eAbeIsAt;
    s32 mA = 0;
    s32 mB = 0;
    s32 mC = 0;
};

// What he can hold. The game keeps one count of what he throws (rocks, bones, meat, grenades: the level's one kind); add a kind here
// when an action has to tell more apart.
enum class Item : u8
{
    eThrowable,
};

enum class Power : u8
{
    eBrew,      // he has drunk a Brew: his next fart goes off
    eRing,      // AO: a ring Mudokon gave him the ring's power
    eHealing,   // AE: he can cure the sick
    eInvisible, // he can go invisible, or is
    eShrykull,
};

enum class MudState : u8
{
    eFollows, // about, and following him
    eWaits,   // about, and not following
    eCalm,    // about, and in a normal mood (not sad, angry or wired)
    eListens, // about, and listening for a code
};

using Facts = std::vector<Fact>;

// He is on that cell; where only the cell matters, not how he is nor which way he faces.
Fact AbeIsAt(Cell cell);
// He stands there: on the spot's cell, on his feet (not crouched, not hanging) and facing the way the spot says.
Fact AbeStandsAt(const DirectionalStandSpot& spot);
Fact AbeOnFeet();
Fact AbeFaces(bool left);
Fact SwitchIs(s32 id, s32 value);
Fact Carries(Item item, s32 count);
Fact HasPower(Power power);
Fact Crouched();
Fact Hanging();
Fact AbeOffFloor(s32 y);
Fact AbeLeftPath(s32 path);
Fact Gone(u32 id);
Fact MudIs(u32 id, MudState state);
Fact MudAt(u32 id, Cell cell);
Fact LiftIsAt(s32 x1, s32 x2, s32 y);
Fact PortalOpen(u32 id);
Fact SwitchIsOn(s32 id);
Fact SlogsOut(u32 stretch);

} // namespace BotAe
