#pragma once

#include "../Actions/Facts.hpp"
#include "../GameView.hpp"
#include "../World.hpp"
#include "DirectionalStandSpot.hpp"
#include "Enemies/SligWatch.hpp"
#include <vector>

// What an action may ask about the world: Abe, the map, the things, the switches. It answers; it decides nothing. (For now a thin
// front for today's World, NavGraph and Bot: only what the first actions ask.)
namespace Bot {

class Bot;
class NavGraph;

// What could get at him while he stands on a cell. For now: whatever of it is anywhere on the path (the Oracle will say "could it
// reach him now, on this line"). Empty means: no need to ask.
struct Threats final
{
    bool Any() const;
};

// Which way to run from the Slogs the zone of switch `switchId` sets on him as he stands at x,y (-1 left, 1 right), 0 if it sets none on him.
// It is the switch that angers the Slogs the map has awake, on his floor (within 60 up or down).
s32 SlogsSetOnHim(const World& world, s32 switchId, s32 abeX, s32 abeY);

class BombCycle;

class WorldView final
{
public:
    explicit WorldView(const Bot& bot);

    const AbeState& Abe() const;
    const NavGraph& Map() const;
    Cell AbeCell() const; // -1: on none
    const Entity* Find(u32 id) const;
    s32 Switch(s32 id) const;
    bool IsTrue(const Fact& fact) const;
    bool AreTrue(const Facts& facts) const;
    bool HasPower(Power power) const;

    // Where a grenade is thrown from to go off by a security orb (or by a moving bomb as it waits at a stopper on its track): the cell of the
    // stretch of floor planned (planFrom) that is nearest, not hidden first, away from a screen's edge (AO), and how it is thrown
    struct GrenadeShot final
    {
        bool mFound = false;
        Cell mCell = -1;
        bool mFacesLeft = false;
        s32 mKind = 0; // a ThrowSpot::Kind
        s32 mHold = 0; // the frames it is held for longer than a throw at once
    };

    // Where the flying mines are, when they come
    const BombCycle& Bombs() const;

private:
};

} // namespace Bot
