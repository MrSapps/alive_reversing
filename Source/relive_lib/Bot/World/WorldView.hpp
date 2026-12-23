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
    std::vector<const Entity*> Things(EntityKind kind) const;
    s32 Switch(s32 id) const;
    // The game's own value of a switch (Switch reads a gate the planner took away as open)
    s32 RealSwitch(s32 id) const;
    s32 Rocks() const;
    bool IsTrue(const Fact& fact) const;
    bool AreTrue(const Facts& facts) const;
    bool HasPower(Power power) const;
    // The bombs that move about (flying mines), in the game's own list
    const std::vector<RockAt>& MovingBombs() const;

    // For a rock under a low ceiling (a cell he can't stand and crouch over): the cell beside it that he picks it up from, a cell he can walk
    // to along its floor, the side he is on first; -1 for a rock that is not under a low ceiling, or has no such cell
    Cell StandCellBesideLowRock(Cell rock) const;
    // The cells of loose rocks he can pick up from
    std::vector<Cell> RockCells() const;
    // Where a thing can be used from: one spot on each side of it (one if both sides come to the same)
    std::vector<DirectionalStandSpot> SpotsToUse(const Entity& thing) const;
    // The spot to use it from on one side (-1 left, 1 right); where there is none there, the other side's; none: mCell -1
    DirectionalStandSpot SpotOnSide(const Entity& thing, s32 side) const;
    // What a lever does to its switch when used now
    s32 ValueAfterUse(const Entity& thing) const;
    bool FleechAwake() const;
    // The stretch of floor (from x to x) that the Slogs of the Slog `slog` wait on; 0,0 where there is no such Slog
    std::pair<s32, s32> StretchOfFloorSlogsWaitOn(u32 slog) const;
    // Bees are out of their nest and after him
    bool BeesAreAfterHim() const;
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
    // AO: a Slog the map has asleep that an invisible switch wakes, or null
    const Entity* SlogAsleep(u32 id) const;
    // AO: a honey sack is down: seen fallen, or the beast that ate its honey is off it
    bool HoneySackIsDown(const Entity& sack) const;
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
    GrenadeShot BestShotAtTheOrb(u32 orb, Cell planFrom, const std::vector<Cell>& cellsWithNoWay) const;
    // The moving bomb of the shot (AO's alone) comes to its stopper in time for the grenade to go off there, and nothing comes to where he
    // stands the while
    bool MovingBombIsInTimeForTheGrenade(const GrenadeShot& shot) const;
    // He stands at the top of a hoist he could climb down
    bool StandsAtTheTopOfAHoistDown() const;
    // A run is let go of this near (px) to a door that is gone into, so that he walks on to it (and not past the floor's end)
    static bool RunEasesBeforeADoor(s32 distanceToDoor);
    // The cells of the map that lie in a zone which sets switch `sw` while he stands in it (an invisible switch that sets it on), and are no hazard
    std::vector<Cell> CellsInSwitchZone(s32 sw) const;
    // Which way to run through the zone of switch `sw`, away from Slogs it sets on him (-1 left, 1 right), or 0 where it sets none on him
    s32 RunAwayFromSlogsOf(s32 sw) const;
    // Whether the way from where he is to `cell` is nothing but plain walks in the direction `left`
    bool WalksStraightTo(Cell cell, bool left) const;

    // The ring Mudokon as it is now (whether it wants a hello, whether it listens, its code): the one at its place, or none
    const World::ListenerAt* LiveListener(const Entity& mud) const;
    // The switch of the lever a ring Mudokon that has taken its code goes to pull (0: none)
    s32 LeverOfRingMud(const Entity& mud) const;
    // Where the flying mines are, when they come
    const BombCycle& Bombs() const;
    // The sentry as it is now (whether it listens, the password it gives): the one at its place, or none
    const World::SentryAt* LiveSentry(const Entity& sentry) const;
    // The bells as they are now (whether they know their song, whether he is in them, their code): the ones at the lock, or none
    const World::ChimeAt* LiveChime(const Entity& lock) const;
    // The cells a sentry's password is said from: on its floor and screen, out of its reach (the nearest it gets to him is 125 to 200 off)
    std::vector<Cell> CellsToSayThePasswordFrom(const Entity& sentry) const;
    // The cells the bells are rung from: anywhere on their screen that he can stand
    std::vector<Cell> CellsToRingBellsFrom(const Entity& lock) const;
    // The cells a Mudokon that gives rings is greeted from: anywhere on its screen
    std::vector<Cell> CellsToGreetFrom(const Entity& giver) const;
    // The levers a Mudokon stands a cell from, that it could pull (not yet pulled, on its floor)
    std::vector<const Entity*> LeversBeside(const Entity& mud) const;
    // A Slig that is awake walks the Mudokon's floor on the screen Abe is on with it, and its beat never takes it off that screen
    bool SligNeverLeavesTheScreenOf(const Entity& mud, SligScreen screen) const;
    // What the Sligs on the Mudokon's floor mean to a word or a slap that needs `quietNeeded` frames of quiet, after he has waited `heldFor` frames
    SligWatch SligsWatching(const Entity& mud, s32 quietNeeded, s32 heldFor, SligScreen screen) const;
    // AE: a word to a Mudokon on another floor than his has less than `quietNeeded` frames before a Slig of that floor has its point on the screen
    bool NoQuietForAWordFromAnotherFloor(const Entity& mud, s32 quietNeeded) const;
    // A Slig in the background shoots into the floor at the place (not where a cover shields it), and has it in sight now or within `frames`:
    // that is a watch from the background, no Slig of the floor (StopIt's sorry)
    bool ASligInTheBackgroundWatches(s32 x, s32 y, bool half, s32 frames) const;
    // The frames of waiting for the Sligs after which he goes on whatever they do
    static constexpr s32 kMostFramesHeldForSligs = 3000;
    // The width of one cell of the map on the thing's floor (a half scale floor has finer cells)
    static s32 CellWidthAt(const Entity& thing);
    // The map's cell is within `across` of the point sideways and `down` of it up and down
    static bool CellIsNear(const NavGraph& map, Cell cell, s32 x, s32 y, s32 across, s32 down);

private:
    bool IsTrueOfAbe(const Fact& fact) const;
    bool IsTrueOfThing(const Fact& fact) const;
    bool MudIsIn(const Entity& mud, MudState state) const;
    bool PortalIsOpen(const Entity& portal) const;
    const Bot& mBot;
};

} // namespace Bot
