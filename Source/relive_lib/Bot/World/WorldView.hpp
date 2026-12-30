#pragma once

#include "NavGraph.hpp"
#include "../Planner/Facts.hpp"
#include "Drops.hpp"
#include "Things.hpp"
#include "ThrowThings.hpp"
#include "WorldViewBeast.hpp"
#include "AirThings.hpp"
#include "WorldViewGlukkons.hpp"
#include "WorldViewNaked.hpp"
#include "../../data_conversion/guid.hpp"
#include <algorithm>
#include <map>
#include <functional>
#include <vector>

// What an action may ask about the game NOW: Abe (or the Slig he holds), the map, the things. It answers; it decides nothing, and it
// has no opinion on danger (nothing in it says "a Slig is near, so wait"). Built from the world as ReadGame reads it, one object a frame.
// May know: Bot::World (in WorldView.cpp only: WorldView.hpp forward-declares it, and no action gets the whole world), Bot::NavGraph. About 260 lines (WorldView.cpp).
// No margin in a list: every candidate is offered and the game refuses the rest (the ask).
namespace Bot {
struct World;
struct SligAt;
struct Entity;
struct AbeState;
}

namespace BotCore {

class WorldView final
{
public:
    // An empty picture over a map (the unit tests fill it with Add and SetTrue)
    explicit WorldView(const Bot::NavGraph& map);
    // The picture of the game now: the lists from the world's things, the facts that are true now
    WorldView(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map);

    // Whether one fact is true in the game as it is, read straight from the world (no picture is made: this is what an Until step calls each turn)
    static bool Live(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact);
    static bool ReadLive(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact); // whether it is so; Live answers that it is not
    // The same for the facts of a Slig: Holds, Dead, and where a Slig of the map stands (WorldViewSligs.cpp)
    static bool LiveSlig(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact);
    static bool LiveMudokon(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact);
    static bool BallLies(const Bot::World& world, const Bot::Entity& ball);
    static bool LiveHunter(const Bot::World& world, const Fact& fact);
    static bool HunterOnALift(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact);
    static bool LiveOfHim(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact);
    // Whether a pull of it sets a lift going: a stop the lift is away from hangs on it
    bool SetsALiftGoing(const Lever& lever) const;
    // The stop a pull of it sends the lift to on whose platform the cell is: that stop of the shaft hangs on its switch, or on one that follows it (-1: none)
    s32 SendsTheLiftOf(const Lever& lever, Cell cell) const;
    static bool LiveBeast(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact);
    static bool LiveFloor(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact);
    static bool OnTheSligsScreen(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact);
    // The game's object of a Slig of the map, by its id (SligBody::ObjectOf): what the Ask names the body it drives by
    Guid SligObject(u32 id) const;
    static u32 SligNumber(const Bot::SligAt& slig, std::size_t index);
    // The number the Slig of the path's data has in the Calm fact (0: none)
    u32 SligNumberOf(u32 sligId) const;
    Cell CellOf(Who who) const;
    bool Hangs() const { return mHangs; } // he hangs from a ledge: his cell is the one he would pull himself up to
    void SetHangs() { mHangs = true; }
    bool Ducks() const { return mDucks; } // he is down in a crouch
    void SetDucks() { mDucks = true; }
    const Beast& TheBeast() const { return mBeast; }
    Beast& TheBeast() { return mBeast; } // (for the unit tests)
    const AirThings& Air() const { return mAir; }
    AirThings& Air() { return mAir; } // (for the unit tests)
    const GlukkonsHere& Glukkons() const { return mGlukkons; }
    const NakedHere& Naked() const { return mNaked; }
    GlukkonsHere& Glukkons() { return mGlukkons; } // (for the unit tests)
    bool WayWantsTheBeast(Cell from, const std::vector<Cell>& to) const; // the map has a way there that only lacks the beast to ride
    const Bot::NavGraph& Map() const { return mMap; }
    const std::vector<Mudokon>& Mudokons() const { return mMuds; }
    const std::vector<Portal>& Portals() const { return mPortals; }
    const std::vector<Lever>& Levers() const { return mLevers; }
    const std::vector<Lever>& Steps() const { return mSteps; } // the plates and zones that are set by stepping on them (Lever::Kind::eStep)
    void AddStep(const Lever& step) { mSteps.push_back(step); } // (for the unit tests)
    const std::vector<Works>& AllWorks() const { return mWorks; }
    bool WantsFromElsewhere(const Works& works) const; // wheels to be set within a moment, still to be set: on no screen are there as many as they want, but there are in all
    std::vector<std::vector<u32>> CrewsFor(const Works& works, s32& screen) const; // for wheels that want one: whoever can be brought to their screen, too
    std::vector<std::vector<u32>> Crews() const; // the Mudokons that can be called together: those of one screen that take orders, two at least
    bool NeedsEveryMudokon() const; // some wheels want all that are left (WorldViewSingers.cpp)
    const std::vector<Sligger>& Sligs() const { return mSligs; }
    bool OnScreenOf(const Sligger& slig) const;
    const std::vector<Hunter>& Hunters() const { return mHunters; }
    const std::vector<Kennel>& Kennels() const { return mKennels; } const std::vector<Sleeper>& Sleepers() const { return mSleepers; }
    const std::vector<FloorMine>& FloorMines() const { return mMines; }
    bool GoesByAKennel(Place place) const; // his way there
    bool HunterIsOnHisFloor() const; // one that hunts is on his floor and screen, asleep or not
    const std::vector<Plate>& Plates() const { return mPlates; }
    // The nearest cell of each floor on another level than that of a creature's cell, from a cell he is to run from, the nearest floor first
    std::vector<Cell> Rests(Cell its, Cell in, bool offItsScreen, std::size_t most) const;
    s32 ScreenOfCreature(const Guid& creature) const; // the screen a living Slig or hunter is on, by its TLV's id (-1: there is none)
    std::vector<Cell> WhereItIsTheNearest(u32 beast, const std::vector<Cell>& cells) const; // of several beasts on a screen a chant takes the one nearest to him
    const std::vector<Giver>& Givers() const { return mGivers; }
    const std::vector<Bomb>& Bombs() const { return mBombs; }
    // Everything a throw is offered at; empty on a path where he has nothing to throw and nothing gives it
    const std::vector<Target>& Targets() const { return mTargets; }
    const std::vector<RingTarget>& RingTargets() const { return mRingTargets; }
    s32 Carried() const { return mCarried; }
    // What this path's things to throw are goes off by itself (a grenade's fuse burns in his hand too)
    bool ThrowsBurn() const { return mThrowsBurn; }
    void NoteDrops(); // (public for the unit tests)
    // The ends of floors a Mudokon can be called off on its way to a portal, by their number (those that lead to none have no edge)
    const std::vector<Drop>& DropsOfPath() const { return mDrops; }
    bool WalksTo(const Sligger& slig, Place place) const; // a Slig's way (SligsWay) leads from its floor to a cell of the place
    // The stretch of floor of a cell (0: none): for a Mudokon, which goes nowhere he has to roll
    s32 StretchOf(Cell cell) const { return cell < 0 || mStretches.empty() ? 0 : mStretches[static_cast<std::size_t>(cell)]; }
    // The same for what hunts him, for kennels and for himself: a low ceiling ends no floor for them
    s32 FloorOf(Cell cell) const { return cell < 0 || mFloors.empty() ? 0 : mFloors[static_cast<std::size_t>(cell)]; }
    s32 ScreenOfCell(Cell cell) const { return cell < 0 ? -1 : mMap.CameraOf(mMap.Nodes()[static_cast<std::size_t>(cell)].mX, mMap.Nodes()[static_cast<std::size_t>(cell)].mY); } // the screen a cell is on (-1: who is in the air is on none)
    s32 RescuedCount() const { return mRescued; }
    s32 KilledCount() const { return mKilled; }
    s32 Path() const { return mPath; }

    // The cells of a place (see Facts.hpp), none picked; without the ones barred (SetBars)
    std::vector<Cell> CellsOf(Place place) const;
    // The map's cheapest way from a cell to another, in frames (-1: none) and its edges in order
    s32 WalkFrames(Cell from, Cell to) const;
    std::vector<s32> FramesFrom(Cell from) const; // the same to every cell of the map, by one search (empty: he is in no cell)
    static bool GoesThroughAThing(s32 frames); // a way of that cost leads over what has to be gone first (a mine, a live wall)
    // By a run the way is a runner's: a running jump costs no more than the ground it covers, a hop the stop it needs. Over things: also through what bars it now (a lift that is away)
    std::vector<s32> WayEdges(Cell from, Cell to, bool byRun = false, bool onFoot = false, bool overThings = false) const;
    std::vector<s32> SligsWay(Cell from, Cell to) const; // the same for a Slig he holds: by lifts and off the ends of floors too (none: empty)
    bool ByWalksAlone(Cell from, Cell to) const; // a creature gets there and does not leave its floor on the way
    // The things (mines, by their index in the map's features) before the portals of the way to the nearest of the cells: no line goes there while they are
    bool GoesElsewhereNow(const Bot::NavEdge& edge) const;
    bool DoorIsShut(const Bot::NavEdge& edge) const;
    bool LosesThrowables(Place place) const; // a door on his way there takes them
    bool LiftIsAway(const Bot::NavEdge& edge) const; // on to the platform of a lift that stands at another stop now (WorldViewLifts.cpp): no way until it is brought
    s32 LiftStopOf(const Bot::NavEdge& edge) const;
    bool PortalIsNotThere(const Bot::NavEdge& edge) const; // a bird portal its switch has not made yet
    s32 WallThatIsOn(const Bot::NavEdge& edge) const; // what its switch has shut now: an electric wall, or a trap door he would fall through (its thing of the map, -1: none)
    std::vector<s32> WallsOnEveryWay(Cell from, const std::vector<Cell>& to) const; // those things on all the ways to the nearest of the cells (none: a way has no such thing)
    bool GateIsShut(const Bot::NavEdge& edge, bool trapDoors = false) const; // a solid barrier (a slam door) its switch keeps shut
    bool ShutOffFrom(Cell here, Cell theirs) const; // a gate its switch keeps shut stands on their floor between the two, and he is not on or past a plate of its switch
    bool IsGone(s32 feature) const { return std::find(mGoneFeatures.begin(), mGoneFeatures.end(), feature) != mGoneFeatures.end(); }
    Facts ShutGatesOn(Cell from, const std::vector<Cell>& to) const; // the solid barriers shut on the map's way: the switch facts that open them
    std::vector<s32> ThingsBefore(Cell from, const std::vector<Cell>& to, bool trapDoors = false) const; // (trapDoors: those that are not as the way needs them too)
    std::vector<Cell> WithAClearWay(const std::vector<Cell>& cells, const std::vector<Cell>& to, const std::function<bool(Cell)>& spoils) const;
    // The switch and value a barrier of the edge waits on, if it has one (not its mine: that is mClear, and once it is gone the barrier still stands)
    bool BarrierOf(const Bot::NavEdge& edge, s32& switchId, s32& value) const;

    bool IsTrue(const Fact& fact) const
    {
        return mState.Has(fact);
    }
    bool AreTrue(const Facts& facts) const
    {
        return mState.HasAll(facts);
    }
    const Bot::Goap::State& Now() const { return mState; }

    // For the unit tests
    void SetTrue(const Fact& fact)
    {
        mState.Set(fact.mKey, fact.mValue);
    }
    void SetFalse(const Fact& fact) { mState.Set(fact.mKey, 0); }
    void Add(const Sligger& slig) { mSligs.push_back(slig); }
    void Add(const Mudokon& mud) { mMuds.push_back(mud); }
    void Add(const Portal& portal) { mPortals.push_back(portal); }
    void Add(const Lever& lever)
    {
        mLevers.push_back(lever);
        for (const u32 thing : lever.mHangs)
        {
            mHangSwitch[thing] = lever.mSwitch;
        }
    }
    void Add(const Works& works) { mWorks.push_back(works); }
    void Add(const Hunter& hunter) { mHunters.push_back(hunter); }
    void Add(const Kennel& kennel) { mKennels.push_back(kennel); } void Add(const Sleeper& sleeper) { mSleepers.push_back(sleeper); }
    void Add(const FloorMine& mine) { mMines.push_back(mine); }
    void Add(const Giver& giver) { mGivers.push_back(giver); }
    void Add(Bomb bomb);
    void Add(const Target& target) { mTargets.push_back(target); }
    void Add(const RingTarget& thing) { mRingTargets.push_back(thing); }
    // Where the picture would be if he (Abe or the held Slig) stood in that cell: for asking what comes next before the line to it is played
    void PretendAt(Who who, Cell cell);
    // After the Adds: the places and where Abe is in them
    void Refresh()
    {
        mPlaces.clear();
        mPut.clear();
        NotePlaces();
    }

    // The switch a thing of the path hangs on (by its Guid's number), -1 when it hangs on none
    s32 SwitchOfThing(u32 thing) const
    {
        const auto found = mHangSwitch.find(thing);
        return found == mHangSwitch.end() ? -1 : found->second;
    }
    std::vector<std::pair<s32, bool>> GatesOfHunter(u32 hunter) const; // the switches of the gates on its floor that levers turn, and whether each is on
    // A cell of a place that the game has said is no use for what is done there (a never said from that cell, Runner): it is no more in the place, so the
    // fact that he stands in the place is false there and the search needs a Go to the place's other cells. Set by the Runner each turn, not the game's state.
    void SetBars(const std::vector<std::pair<Place, Cell>>& bars) const;
    std::vector<Cell> BarredIn(Place place) const;
    // Edges of the map a way takes only when there is no other (Runner::AnotherWay)
    void SetDearEdges(const std::vector<s32>& edges) const { mLearnedTimes += mDearEdges != edges; mDearEdges = edges; }
    u32 LearnedTimes() const { return mLearnedTimes; } // how often what the Runner teaches it (bars, dear edges, places apart or nearer) has changed
    const std::vector<s32>& DearEdges() const { return mDearEdges; }
    // Pairs of places the game has shown to be apart though they share cells: no way into the first ended in the second (Runner::GiveUpTheWishes)
    void SetApart(const std::vector<std::pair<Place, Place>>& apart) const { mLearnedTimes += mApart != apart; mApart = apart; }
    // Whether some cell is in both places
    bool Shares(const Place& one, const Place& other) const;
    // Every place that shares no cell with this one: who comes into it is in none of them
    std::vector<Place> PlacesApartFrom(const Place& place) const;
    // The places eNearer, by their number: cells the Runner wants to time something from
    void SetNearer(const std::vector<std::vector<Cell>>& cells) const;
    // Keys the build set twice with different values (empty when the WorldView is whole): the Runner is stuck with a FAULT on it
    const std::string& Conflict() const { return mConflict; }
    const std::vector<u32>& CalmSligs() const { return mCalmSligs; }
    const std::vector<Place>& Places() const { return mPlaces; }

private:
    bool mHangs = false, mDucks = false;
    Beast mBeast;
    AirThings mAir;
    void NoteAir(const Bot::World& world, const Bot::AbeState& abe); // (Exoddus/WorldViewAir.cpp)
    std::vector<Cell> CellsToTakeAFlier(u32 id) const;
    void NoteAirPlaces();
    GlukkonsHere mGlukkons;
    NakedHere mNaked;
    std::vector<Cell> CellsOfAll(Place place) const;
    void NotePlaces();
    void Put(u32 key, s32 value);
    void NoteSligs(const Bot::World& world);
    void NoteHunters(const Bot::World& world); void NoteSleepers(const Bot::World& world);
    void NotePlates(const Bot::World& world);
    void NoteBeast(const Bot::World& world, const Bot::AbeState& abe);
    void NoteNaked(const Bot::World& world, const Bot::NavGraph& map, const Bot::AbeState& abe);
    void NoteGlukkons(const Bot::World& world);
    void NoteTakeOverOrder();
    void NoteWhatIsGone(const Bot::World& world);
    void NoteLifts(const Bot::World& world);
    void NoteRopes();
    std::vector<s32> mLiftsAway; // the map's lift stops (their features) whose lift stands elsewhere now
    void KeepOffCellsWithAClearWay(const Bot::World& world);
    std::vector<Drop> mDrops;
    std::vector<s32> mStretches; // by cell
    std::vector<s32> mFloors; // the same, low ceilings and all (FloorOf)
    bool FindWay(Cell from, const std::function<bool(s32)>& there, const Bot::NavGraph::EdgeCost& cost, std::vector<s32>& edges, s32& total) const; Bot::NavGraph::EdgeCost LineCost(bool byRun = false, bool overThings = false, Beast::Way beast = Beast::Way::eAsItIs) const;
    std::vector<bool> mDovesMind; // by cell: in it he scares the doves of a portal that is not used up
    std::vector<s32> mGoneFeatures; // the map's things that are gone now (WorldViewWays.cpp)
    void NoteThrowing(const Bot::World& world, const Bot::AbeState& abe);
    void NoteWhatIsOut(const Bot::World& world);
    void NoteThrowPlaces();
    std::vector<Cell> CellsToThrow(Place place) const;
    void NoteMudokon(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e);
    void NoteSwitches(const Bot::World& world);
    void NoteOwnSwitches(const Bot::World& world);
    void NoteLever(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e);
    void NoteSteps(const Bot::World& world); // (WorldViewSingers.cpp)
    void NoteRingTargets(const Bot::World& world);
    void NoteWorks(const Bot::World& world);
    void NoteWhoTurns(const Bot::World& world);
    std::vector<Works> mWorks;
    std::vector<Cell> ScreenCells(u32 thing) const;
    std::vector<RingTarget> mRingTargets;
    void NoteSinger(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e); // (WorldViewSingers.cpp)
    void NoteWhoIsByAPortal(const Bot::World& world);
    std::map<u32, s32> mHangSwitch;
    std::map<u32, s32> mPut;
    mutable std::vector<std::pair<Place, Cell>> mBarred;
    mutable std::vector<std::vector<Cell>> mNearer;
    mutable std::vector<s32> mDearEdges;
    mutable std::vector<std::pair<Place, Place>> mApart; mutable u32 mLearnedTimes = 0;
    std::string mConflict;
    Cell mHeldCell = -1; // the cell of the Slig Abe holds, when he holds one
    const Bot::NavGraph& mMap;
    mutable Bot::Goap::State mState; // (SetBars and SetNearer change whether he is in a place)
    std::vector<Mudokon> mMuds;
    std::vector<Portal> mPortals;
    std::vector<Portal> mWayPortals; // the portals he goes by himself: of them the cells off their screen (its doves are back when it is loaded again) and those of its other floors
    std::vector<Lever> mLevers, mSteps;
    std::vector<Sligger> mSligs;
    std::vector<Hunter> mHunters;
    std::vector<Kennel> mKennels; std::vector<Sleeper> mSleepers;
    std::vector<FloorMine> mMines;
    std::vector<Plate> mPlates;
    std::vector<Giver> mGivers;
    std::vector<Bomb> mBombs;
    std::vector<Target> mTargets;
    s32 mCarried = 0;
    bool mThrowsBurn = true;
    mutable std::vector<Place> mPlaces; // (SetNearer adds its own)
    std::vector<u32> mCalmSligs;
    std::map<u32, u32> mSligNumbers; // the Slig of the path's data (its id) -> the number it has in facts
    s32 mRescued = 0;
    s32 mKilled = 0;
    s32 mPath = -1;
};

} // namespace BotCore
