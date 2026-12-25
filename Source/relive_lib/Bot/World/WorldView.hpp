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
    bool mBackgroundSlig = false; // a Slig in the background that shoots into his floor
    bool mFlyingMine = false;     // a flying mine is about
    bool mDrillOrSaw = false;     // a drill or a saw is at work
    bool mDrillOverhead = false;  // a drill goes over his head on that cell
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
        s32 mAtX = 0;  // where it goes off
        s32 mAtY = 0;
        bool mIsForAMovingBomb = false;
        s32 mBombX = 0; // where the moving bomb waits
        s32 mBombY = 0;
    };

    // Where the flying mines are, when they come
    const BombCycle& Bombs() const;
    // The frames of waiting for the Sligs after which he goes on whatever they do
    static constexpr s32 kMostFramesHeldForSligs = 3000;

private:
    const Bot& mBot;
};

} // namespace Bot
