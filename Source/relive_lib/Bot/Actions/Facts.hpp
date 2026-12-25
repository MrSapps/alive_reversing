#pragma once

#include "../World/DirectionalStandSpot.hpp"
#include <vector>

// What an action needs before it starts and what it changes: typed facts the game can be asked about (WorldView::IsTrue).
namespace Bot {

struct Fact final
{
    enum class Kind : u8
    {
        eAbeIsAt,          // he is on cell mA, in whatever state and facing
        eCarries,          // he holds mB or more of the Item mA
        eCrouched,         // he is crouched
        eHanging,          // he hangs from a ledge
        ePortalOpen,       // the bird portal with id mA is open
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
};

enum class Power : u8
{
    eShrykull,
};

enum class MudState : u8
{
    eCalm,    // about, and in a normal mood (not sad, angry or wired)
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

} // namespace Bot
