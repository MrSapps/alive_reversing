#pragma once

#include "../Bot/NavGraph.hpp"
#include "Facts.hpp"
#include "Drops.hpp"
#include "ThrowThings.hpp"
#include "ViewBeast.hpp"
#include "../data_conversion/guid.hpp"
#include <algorithm>
#include <map>
#include <string>
#include <functional>
#include <vector>

// What an action may ask about the game NOW: Abe (or the Slig he holds), the map, the things. It answers; it decides nothing, and it
// has no opinion on danger (nothing in it says "a Slig is near, so wait"). Built from the world as ReadGame reads it, one object a frame.
// May know: Bot::World (in View.cpp only: View.hpp forward-declares it, and no action gets the whole world), Bot::NavGraph. About 260 lines (View.cpp).
// No margin in a list: every candidate is offered and the game refuses the rest (the ask).
namespace Bot {
struct World;
struct SligAt;
struct Entity;
struct AbeState;
}

namespace BotCore {

// The things an action works on, each typed by the game's enum, the TLV's own values (World::Entity has them raw: this is the one place
// that reads those raw numbers, once, into names)
struct Mudokon final
{
    u32 mId = 0;
    std::vector<Cell> mTalkCells; // every cell from which the game has it answer a hello (MudokonListens), none picked
    Cell mCell = -1;              // the cell it is in now (its place in the path's data while the game has not made it)
    bool mAlive = true;
    bool mRescuedNow = false;
};
struct Portal final
{
    u32 mId = 0;
    std::vector<Cell> mChantCells; // cells of its floor its doves do not mind (BirdPortal::ScaresDoves), nearest first
    std::vector<Cell> mOffCells;   // cells on another screen than its own: its object is made anew when its screen is loaded again
    std::vector<Cell> mFarChantCells; // cells of the other floors of its screen: the chant opens it from there too, and who stands by it runs in
    s32 mX = 0;                    // where it is
};
struct Lever final
{
    u32 mId = 0;
    s32 mSwitch = 0;
    s32 mValueAfterPull = 0;
    std::vector<u32> mHangs; // the things of the path that hang on its switch (their Guid numbers): a saw, a barrier, a trap door, a drill
    s32 mX = 0; // where it hangs, to face it
    struct Stand final
    {
        Cell mCell = -1;
        bool mFaceLeft = false; // the side he must face there (Abe::LeverUseAt)
    };
    std::vector<Stand> mStands; // every cell inside its rectangle from which the game lets him pull it
    bool mRing = false; // a ring on a rope: he jumps up and hangs from it
    bool mBell = false; // it rings the bell that brings the beast he rides
};
struct Sligger final
{
    u32 mId = 0;
    Guid mGuid; // its TLV's own id: what the game's object of it is found by (SligBody::ObjectOf)
    Cell mCell = -1;                  // where it stands now, on its feet (-1: not seen, or in the air)
    bool mDrivable = false;           // held, or awake and alive: the plan may chain actions of it after a TakeOver
    bool mHeld = false;               // Abe has taken it over and the pad is its
    bool mAwake = true;
    bool mAlive = true;
    Cell mFloorCell = -1;             // the cell of its floor under where it is (seen now, else its TLV's place), standing or not
    u32 StopperKey() const; // what a never names it by: the number of its TLV's Guid (the Changed fact of what changes it)
    s32 mCamera = -1;                 // the screen it is on (NavGraph::CameraOf), from where it is seen now, else from its TLV's place (a Slig not made yet is not gone)
    std::vector<u32> mBehind;         // the other live Sligs on its screen that come after it in the game's object list: when it is gone, the first of them can be taken
};
// A creature that runs after him on its floor and can not be driven: a Scrab, a Slog
struct Hunter final
{
    u32 mId = 0;
    Guid mGuid;      // its TLV's own id, by which a never names it
    Cell mCell = -1; // the cell of the floor it is on now, else of its place in the path's data
};

class View final
{
public:
    // An empty picture over a map (the unit tests fill it with Add and SetTrue)
    explicit View(const Bot::NavGraph& map);
    // The picture of the game now: the lists from the world's things, the facts that are true now
    View(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map);

    // Whether one fact is true in the game as it is, read straight from the world (no picture is made: this is what an Until step calls each turn)
    static bool Live(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact);
    // The same for the facts of a Slig: Holds, Dead, and where a Slig of the map stands (ViewSligs.cpp)
    static bool LiveSlig(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact);
    static bool LiveMudokon(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact);
    static bool LiveHunter(const Bot::World& world, const Fact& fact);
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
    const Beast& TheBeast() const { return mBeast; }
    Beast& TheBeast() { return mBeast; } // (for the unit tests)
    bool WayWantsTheBeast(Cell from, const std::vector<Cell>& to) const; // the map has a way there that only lacks the beast to ride
    const Bot::NavGraph& Map() const
    {
        return mMap;
    }
    const std::vector<Mudokon>& Mudokons() const { return mMuds; }
    const std::vector<Portal>& Portals() const { return mPortals; }
    const std::vector<Lever>& Levers() const { return mLevers; }
    const std::vector<Sligger>& Sligs() const { return mSligs; }
    bool OnScreenOf(const Sligger& slig) const;
    const std::vector<Hunter>& Hunters() const { return mHunters; }
    const std::vector<Giver>& Givers() const { return mGivers; }
    const std::vector<Bomb>& Bombs() const { return mBombs; }
    // Everything a throw is offered at; empty on a path where he has nothing to throw and nothing gives it
    const std::vector<Target>& Targets() const { return mTargets; }
    s32 Carried() const { return mCarried; }
    // What this path's things to throw are goes off by itself (a grenade's fuse burns in his hand too)
    bool ThrowsBurn() const { return mThrowsBurn; }
    void NoteDrops(); // (public for the unit tests)
    // The ends of floors a Mudokon can be called off on its way to a portal, by their number (those that lead to none have no edge)
    const std::vector<Drop>& DropsOfPath() const { return mDrops; }
    // The stretch of floor of a cell (0: none)
    // A Slig only walks: the place has a cell on the stretch of floor it is on
    bool WalksTo(const Sligger& slig, Place place) const;
    s32 StretchOf(Cell cell) const { return cell < 0 || mStretches.empty() ? 0 : mStretches[static_cast<std::size_t>(cell)]; }
    s32 RescuedCount() const
    {
        return mRescued;
    }
    s32 KilledCount() const
    {
        return mKilled;
    }
    s32 Path() const
    {
        return mPath;
    }

    // The cells of a place (see Facts.hpp), none picked; without the ones barred (SetBars)
    std::vector<Cell> CellsOf(Place place) const;
    // The map's cheapest way from a cell to another, in frames (-1: none) and its edges in order
    s32 WalkFrames(Cell from, Cell to) const;
    static bool GoesThroughAThing(s32 frames); // a way of that cost leads over what has to be gone first (a mine, a live wall)
    // By a run the way is a runner's: a running jump costs no more than the ground it covers, a hop the stop it needs
    std::vector<s32> WayEdges(Cell from, Cell to, bool byRun = false, bool onFoot = false) const;
    // The things (mines, by their index in the map's features) before the portals of the way to the nearest of the cells: no line goes there while they are
    std::vector<s32> ThingsBefore(Cell from, const std::vector<Cell>& to) const;
    std::vector<Cell> WithAClearWay(const std::vector<Cell>& cells, const std::vector<Cell>& to, const std::function<bool(Cell)>& spoils) const;
    // The switch and value a barrier of the edge waits on, if it has one
    bool BarrierOf(const Bot::NavEdge& edge, s32& switchId, s32& value) const;

    bool IsTrue(const Fact& fact) const
    {
        return mState.Has(fact);
    }
    bool AreTrue(const Facts& facts) const
    {
        return mState.HasAll(facts);
    }
    const Bot::Goap::State& Now() const
    {
        return mState;
    }

    // For the unit tests
    void SetTrue(const Fact& fact)
    {
        mState.Set(fact.mKey, fact.mValue);
    }
    void SetFalse(const Fact& fact)
    {
        mState.Set(fact.mKey, 0);
    }
    void Add(const Sligger& slig)
    {
        mSligs.push_back(slig);
    }
    void Add(const Mudokon& mud)
    {
        mMuds.push_back(mud);
    }
    void Add(const Portal& portal)
    {
        mPortals.push_back(portal);
    }
    void Add(const Lever& lever)
    {
        mLevers.push_back(lever);
        for (const u32 thing : lever.mHangs)
        {
            mHangSwitch[thing] = lever.mSwitch;
        }
    }
    void Add(const Giver& giver) { mGivers.push_back(giver); }
    void Add(const Bomb& bomb) { mBombs.push_back(bomb); }
    void Add(const Target& target) { mTargets.push_back(target); }
    // Where the picture would be if he (Abe or the held Slig) stood in that cell: for asking what comes next before the line to it is played
    void PretendAt(Who who, Cell cell)
    {
        mState.Set(At(who, 0).mKey, cell + 1);
        mHangs = mHangs && who.mKind != Who::Kind::eAbe;
        Refresh();
    }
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
    // A cell of a place that the game has said is no use for what is done there (a never said from that cell, Runner): it is no more in the place, so the
    // fact that he stands in the place is false there and the search needs a Go to the place's other cells. Set by the Runner each turn, not the game's state.
    void SetBars(const std::vector<std::pair<Place, Cell>>& bars) const;
    std::vector<Cell> BarredIn(Place place) const;
    // Edges of the map a way takes only when there is no other (Runner::AnotherWay)
    void SetDearEdges(const std::vector<s32>& edges) const { mDearEdges = edges; }
    // Every place that shares no cell with this one: who comes into it is in none of them
    std::vector<Place> PlacesApartFrom(const Place& place) const;
    // The places eNearer, by their number: cells the Runner wants to time something from
    void SetNearer(const std::vector<std::vector<Cell>>& cells) const;
    // Keys the build set twice with different values (empty when the View is whole): the Runner is stuck with a FAULT on it
    const std::string& Conflict() const { return mConflict; }
    const std::vector<u32>& CalmSligs() const
    {
        return mCalmSligs;
    }
    const std::vector<Place>& Places() const
    {
        return mPlaces;
    }

private:
    bool mHangs = false;
    Beast mBeast;
    std::vector<Cell> CellsOfAll(Place place) const;
    void NotePlaces();
    void Put(u32 key, s32 value);
    void NoteSligs(const Bot::World& world);
    void NoteHunters(const Bot::World& world);
    void NoteBeast(const Bot::World& world, const Bot::AbeState& abe);
    void NoteTakeOverOrder();
    void NoteWhatIsGone(const Bot::World& world);
    void KeepOffCellsWithAClearWay(const Bot::World& world);
    std::vector<Drop> mDrops;
    std::vector<s32> mStretches; // by cell
    Bot::NavGraph::EdgeCost LineCost(bool byRun = false, bool overThings = false, Beast::Way beast = Beast::Way::eAsItIs) const;
    std::vector<bool> mDovesMind; // by cell: in it he scares the doves of a portal that is not used up
    std::vector<s32> mGoneFeatures; // the map's things that are gone now (ViewWays.cpp)
    void NoteThrowing(const Bot::World& world, const Bot::AbeState& abe);
    void NoteThrowPlaces();
    std::vector<Cell> CellsToThrow(Place place) const;
    void NoteMudokon(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e);
    void NoteLever(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e);
    void NoteWhoIsByAPortal(const Bot::World& world);
    std::map<u32, s32> mHangSwitch;
    std::map<u32, s32> mPut;
    mutable std::vector<std::pair<Place, Cell>> mBarred;
    mutable std::vector<std::vector<Cell>> mNearer;
    mutable std::vector<s32> mDearEdges;
    std::string mConflict;
    Cell mHeldCell = -1; // the cell of the Slig Abe holds, when he holds one
    const Bot::NavGraph& mMap;
    mutable Bot::Goap::State mState; // (SetBars and SetNearer change whether he is in a place)
    std::vector<Mudokon> mMuds;
    std::vector<Portal> mPortals;
    std::vector<Lever> mLevers;
    std::vector<Sligger> mSligs;
    std::vector<Hunter> mHunters;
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
