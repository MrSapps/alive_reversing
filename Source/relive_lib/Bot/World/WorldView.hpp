#pragma once

#include "../Actions/Facts.hpp"
#include "../GameView.hpp"
#include "../World.hpp"
#include "DirectionalStandSpot.hpp"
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

class WorldView final
{
public:
    explicit WorldView(const Bot& bot);

    const AbeState& Abe() const;
    const NavGraph& Map() const;
    Cell AbeCell() const; // -1: on none
    const Entity* Find(u32 id) const;
    std::vector<const Entity*> Things(EntityKind kind) const;
    s32 Switch(s32 id) const;
    // The game's own value of a switch (Switch reads a gate the planner took away as open)
    s32 RealSwitch(s32 id) const;
    s32 Rocks() const;
    bool IsTrue(const Fact& fact) const;
    bool AreTrue(const Facts& facts) const;
    bool HasPower(Power power) const;

    // The cells of loose rocks he can pick up from
    std::vector<Cell> RockCells() const;
    // Where a thing can be used from: one spot on each side of it (one if both sides come to the same)
    std::vector<DirectionalStandSpot> SpotsToUse(const Entity& thing) const;
    // The spot to use it from on one side (-1 left, 1 right); where there is none there, the other side's; none: mCell -1
    DirectionalStandSpot SpotOnSide(const Entity& thing, s32 side) const;
    // What a lever does to its switch when used now
    s32 ValueAfterUse(const Entity& thing) const;
    bool FleechAwake() const;
    // A plate that turns a gate over lies on that cell
    bool GatePlateOn(Cell cell) const;
    // The switch is a gate's, taken away for good: it reads as the gate's opening value whatever is done
    bool GateGone(s32 sw) const;
    // Using the thing sets more going than its own switch: a drill, a Slig, a flying mine, a lift, a clock
    bool SetsSomethingGoing(const Entity& thing) const;
    Threats ThreatsAt(Cell cell) const;
    // What the map says of a rolling ball (AO): which way it rolls, the plate that lets it go (its x range, its y, its own second switch)
    struct RollingBallFacts final
    {
        s32 mRollsToward = 0; // 1: right, -1: left
        s32 mPlateSwitch = 0;
        s32 mPlateLeft = 0;
        s32 mPlateRight = 0;
        s32 mPlateY = 0;
        bool mIsLetGoByAPlate = false;
    };
    static RollingBallFacts RollingBallOf(const Entity& ball);
    // The lift that serves a stop (a lift stop of the map) stands at it (the stop's y: stopY)
    bool LiftStandsAtItsStop(const NavFeature& stop, s32 stopY) const;
    // Where the lift over the stop's shaft is (its y), or -1 where none is seen
    s32 LiftHeightAtItsStop(const NavFeature& stop) const;
    // The map's feature is the stop of a lift (some cell of the map is on it)
    bool IsLiftStop(s32 stopFeature) const;
    // The y of a lift stop: that of the last cell of the map that is a stop of it
    s32 HeightOfLiftStop(s32 stopFeature) const;
    // What the drills that a switch works are doing: the value of the switch they go at, and the Slogs asleep under them still alive
    struct DrillsOfASwitch final
    {
        s32 mGoingValue = 1;
        s32 mSlogsAsleep = 0;
    };
    DrillsOfASwitch DrillsWorkedBy(s32 switchId) const;
    // The levers of lifts' movers may be pulled to bring a lift back (the map has such lifts)
    bool LeversCallLifts() const;
    // A ghost trap's power is held, not yet used
    bool InvisibilityHeld() const;
    // A ghost trap's power is on its way to him (it comes a moment after its screen is back)
    bool InvisibilityComing() const;
    // A run is let go of this near (px) to a door that is gone into, so that he walks on to it (and not past the floor's end)
    static bool RunEasesBeforeADoor(s32 distanceToDoor);

private:
    bool IsTrueOfAbe(const Fact& fact) const;
    bool IsTrueOfThing(const Fact& fact) const;
    bool MudIsIn(const Entity& mud, MudState state) const;
    bool PortalIsOpen(const Entity& portal) const;
    const Bot& mBot;
};

} // namespace Bot
