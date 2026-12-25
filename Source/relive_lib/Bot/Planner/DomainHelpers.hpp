#pragma once
#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>

namespace Bot {

const Entity* SadKeeper(const NavGraph& nav, const World& world, const Entity& mud);
const Entity* SadKeeper(const NavGraph& nav, const World& world, const Entity& mud);

s32 RaidCell(const NavGraph& nav, const World& world, const std::vector<s32>& regions, const Entity& keeper);
s32 RaidCell(const NavGraph& nav, const World& world, const std::vector<s32>& regions, const Entity& keeper);

// How far from its spawner, along and up or down together, a Slig or a lever is one for the flying Slig
inline const s32 kFlierReach = 1200;

// How far to the side of a mine a flying Slig is safe from it going off (56 was not, 108 was)
inline const s32 kMineBlast = 95;

const char* EntityKindName(EntityKind kind);

bool OntoCorneredParamite(const NavGraph& nav, const World& world, const NavEdge& e);

u32 NarrowBeatLanding(const NavGraph& nav, const World& world, const NavEdge& e);

std::vector<u32> BeatSligsOver(const NavGraph& nav, const World& world, const Domain& d, s32 line, bool half, s32 x1, s32 x2, s32 skip);

// How far from where a thing falls he stands to throw under it: what it meets on its way down it kills, and it is
// some 40 either side (he was killed at 38)
inline const s32 kFallerClear = 60;

// What a crossing onto a floor whose Sligs electric walls could get costs more with those Sligs still about
inline const s32 kZapFloorCost = 1500;

// The longest delay of a switch logic's inputs (frames) that takes Mudokons to meet with levers: within more than
// that he pulls them one after the other himself
inline const s32 kLeversTogether = 90;

// The frames of the power to go unseen that a lock guarded by Fleeches is slapped and left with
inline const s32 kUnseenUse = 150;

// What a throw through a running drill is taken to cost over one with nothing in the way: more than going round
// to its lever
inline const s32 kPastDrillCost = 2500;

// How far a fart is flown at most (it has 900 frames at up to 4 pixels each), and how near a Slig it can get to
// nothing is crossed to on that Slig's floor until it is dead
inline const s32 kFartReach = 2600;

inline const s32 kFartSligZone = 300;

// The games' line type of a floor a mine car runs on
inline const s32 kMineCarFloor = 11;
enum class CrossingVerdict;
enum class OneSligVerdict;
enum class OneCellVerdict;
enum class OneLeverVerdict;
struct Domain::Builder final
{
    Builder(const NavGraph& navIn, const World& worldIn, s32 abeNodeIn, const std::function<bool(s32 edge)>& edgeUsableIn, bool killsIn, bool savesIn)
        : mNav(navIn)
        , mWorld(worldIn)
        , mAbeNode(abeNodeIn)
        , mEdgeUsable(edgeUsableIn)
        , mKills(killsIn)
        , mSaves(savesIn)
        , mEdges(navIn.Edges())
    {
    }

    Domain Run();
    // The parts of the path's problem, in the order Run works them out
    void Start();
    void Exits();
    // (AO, saving them) The pair's take-over (the first taken over is shot by the other, and that one taken over next) with
    // the second walked on after to shoot a Slig of another screen, and every other level with its way on the screens it goes over
    void PairShootsOn(const Entity& slig, u32 pair, const NavNode& node, const std::vector<Goap::Fact>& pre, const DomainStep& step);
    // (AO, saving them: the chants alone of Mudokons that can be led too (index of the action, its portal), and the rescues of those that
    // must be led (Mudokon, portal): a chant alone that opens a portal a led one still waits at is dearer, AloneChantsAfterLed)
    std::vector<std::pair<std::size_t, u32>> mAloneChants;
    std::vector<std::pair<u32, u32>> mLedRescues;
    std::set<u32> mAsideBuilt;
    void PenDrops();

    // An action for the planner, and the step it is
    void add(std::string name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost, const DomainStep& step);
    std::vector<s32> mAbeReach;
    // (AO, saving them) Per Mudokon: the chasers of a spawner, out, that drop from their floor onto its floor (ChaserDropsOnto): none to be got by it
    std::map<u32, std::vector<u32>> mDropChasers;

    struct Ways;
    // end of parts of Crossings
    struct Crossing;
    // end of parts of MakeAnActionOfEachWayBetweenTwoRegions
    struct Bursts;
    // end of parts of SligBursts
    struct OneSlig;
    // end of parts of OfferEachSligTakenOverAndBurst
    struct OneCell;
    // end of parts of OfferTheTakeOversFromTheCellsHeCanChantAtItFrom
    struct OneLever;
    // end of parts of OfferToPullALeverItCanGetTo
    // end of the parts of the builders (written by cut_inner.py)
    // The Sligs' bursts (Actions/Sligs/Bursts), by hand:
    // whether a Slig spares one taken over that it sees on its floor (it does not shoot it)
    using SparesFn = std::function<bool(const Entity&)>;


    const NavGraph& mNav;
    const World& mWorld;
    s32 mAbeNode;
    const std::function<bool(s32 edge)>& mEdgeUsable;
    bool mKills;
    bool mSaves;
    const std::vector<NavEdge>& mEdges;
    Domain mD;
    s32 mRegionCount = 0;
    // Switches that go on and off with another (a timer trigger's outputs): whatever sets the one sets them
    std::vector<std::pair<s32, s32>> mFollows;
    std::map<std::tuple<s32, s32, s32>, std::pair<s32, std::size_t>> mCheapest;
    // (Scrabs(): the stretches a Scrab sent away on a lift clears, for ChimeLocks())
    std::set<s32> mBellsClearable;
    std::set<s32> mLooseLines;
    // AE, with Mudokons to save (SligBursts): Sligs among Mudokons that a Slig taken over behind can shoot out of the
    // screen, for CarStopSligs
    std::set<u32> mShotFromBehind;
    // (and the half-scale Sligs that shoot them)
    std::set<u32> mShootsFromBehind;
    // AE, saving Mudokons: the doors Sligs are drawn to (Domain::FindDoorDraws), found in Start(): the floors they walk are
    // cut off from the rest, and gone onto with them dead
    std::vector<Domain::DoorDraw> mDoorDraws;
    // Switches an angry Mudokon keeps turning over at its lever: the Mudokon's id
    std::map<s32, u32> mCycledBy;
    // (AO, saving them: per Mudokon, the Sligs level with its way to the portal on a screen of that way: SligsDeadBeforeRescues)
    std::map<u32, std::vector<u32>> mWaySligs;
    // (where on those lines the Slogs are: x, and whether half-scale)
    std::multimap<s32, std::pair<s32, bool>> mLooseAt;
    // (where those that are AO's awake and not after him yet are)
    std::set<std::pair<s32, s32>> mIdleAoSlogs;
    // Domain::ZSights
    std::vector<ZSight> mZSights;
    // Domain::ShuttingZones
    std::vector<s32> mShutZones;
    std::map<s32, std::vector<u32>> mZapLines;
    std::map<u32, FleechLure> mLures;
    std::set<s32> mLetOut;
    std::set<u32> mHuntable;
    std::set<s32> mHuntGates;
    // A Slog dropped by a ring once a barrier is open (Key::Released): its entity, that barrier's switch fact, and
    // its floor (the ring's cell)
    struct Release final
    {
        u32 mSlog = 0;
        Goap::Fact mOpen;
        s32 mFloorY = 0;
        s32 mHalf = 0;
    };
    std::vector<Release> mReleases;
    std::vector<char> mPackAt;
    std::vector<GrenadeTarget> mGrenadeTargets;
    // What a crossing onto a Slig's floor by it was given to want first (BrewMachines: that Slig farted dead), by
    // the action's index: let go again by FartsFirstToHand where nothing known gets that without the crossing
    std::vector<std::pair<std::size_t, Goap::Fact>> mFartFirst;
    std::vector<Goap::Fact> mEatenAll;
    std::set<s32> mLinesAll;


    // end of the pieces of UseThing



    // end of the pieces of MudokonThing

};

bool OntoLiftAway(const NavGraph& nav, const World& world, const NavEdge& e);

s32 SlogMineBait(const NavGraph& nav, const World& world, const Domain::SlogMine& lure);
s32 SlogMineBait(const NavGraph& nav, const World& world, const Domain::SlogMine& lure);

const Entity* LureSlog(const World& world, u32 id);
const Entity* LureSlog(const World& world, u32 id);

// AO: the cost of a Slig taken over to pull one lever and then another that is not a kennel's: dearer than its pull of one (900)
inline const s32 kSligTwoLeversCost = 1300;

bool ArmedChaser(const NavGraph& nav, const World& world, std::size_t i, s32 at);

bool SetsKennel(const World& world, const Entity& lever);

bool OntoChasingAoSlogFloor(const NavGraph& nav, const World& world, const NavEdge& e);

// AO: onto a floor from another where a Slog is awake and not yet after him, by what is seen or, where its screen
// isn't loaded, by the map. It is angered by him coming within 100 of it, and is after him then (AO Slog::Brain_1_Idle),
// so the floor is one it is loose on (Key::kSlogLoose); not where a way out of the path comes first, between it and
// where he comes on, which he takes before he is by it (Scrabania's path 9: the bird portal at 4561, the Slog at 4650).
// On the floor of the two at 2438 and 2544 there is none: "head right and jump in the well before the Slogs can react".
// (how far on from where he comes down a way off the floor away from the Slog may be, in cells: 8 is some 32 frames of a
// run, well inside the time it takes to set off)
inline const s32 kSlogRunOffCells = 8;

bool OntoIdleAoSlogFloor(const NavGraph& nav, const World& world, const NavEdge& e);

// AO: from where no Scrab can get at him onto where one can (Domain::ScrabReaches): a crossing of its own, which wants
// that floor clear of it where there is a way to clear it (Scrabs(): the lift that takes it away). The Scrabanian
// Temple's door 8, out of the alcove behind the stone wall at 4636 onto the lift's top with the Scrab on it.
// (only onto a stretch there is that way to clear: AoScrabLifts)
struct AoScrabLift final
{
    u32 mLever = 0;
    s32 mCell = -1;
    s32 mZone = -1;
    s32 mUse = -1;
    // (one to be waited for to step on: the lift's stop at its floor, the lift to be there first)
    s32 mStop = -1;
    // (and the stretches it walks, all cleared with it)
    std::vector<s32> mZones;
};

std::vector<AoScrabLift> AoScrabLifts(const NavGraph& nav, const World& world);

bool OntoAoScrabFloor(const NavGraph& nav, const World& world, const NavEdge& e, const std::vector<AoScrabLift>& lifts);

bool InBeamArea(const NavNode& n, const BeamArea& area);

std::vector<std::pair<const Entity*, const BeamArea*>> AlarmSpawners(const NavGraph& nav, const World& world);

const Entity* FeecoScreenMate(const NavGraph& nav, const World& world, bool saves, const Entity& slig);
const Entity* FeecoScreenMate(const NavGraph& nav, const World& world, bool saves, const Entity& slig);
bool GlukkonOn(const NavGraph& nav, const World& world, s32 cam, s32 calling);

std::set<s32> AlarmCams(const NavGraph& nav, const World& world);

// A thing dropped from the ceiling by a lever onto the beat of a Slig awake under it: pulled as the Slig walks under it.
// (Scrabania's path 1: "Wait for the Slig to come back and walk across the crack in the ground that looks like an X.
// Pull the lever to smash the Slig.")
// AO, saving them: a rescue whose way goes by Sligs (mWaySligs) that some action here can kill: the same rescue with those
// dead first, and the plain one dearer, for when the kill can't be had.
inline const s32 kAloneBeforeLed = 1000;

// (AE, saving them, the Barracks' path 14, Secret 20) A flying Slig of the map's, no spawner's, on the screen of a floor of
// his: from there he takes it over and flies it to the levers by it, one after another, those it can
// get to once the ones before are pulled. "Possess the flying Slig. ... Pull the lever at the bottom, then go up and right
// through the deactivated electric wall. ... pull the lever at the top right from the left side". The second lever turns
// the electric walls off for him, to the bird portal on to the Mudokons.
// (dear: the rest of the path first, as the guide has it, "Don't leave yet, though, because there's a secret". Cheap, it was
// planned first, and the way down into it had the flying Slig over the secret's screen throw at him: its blast scared the
// bird portal's doves off, s20/runs/n4s1.)
inline const s32 kSecretFlierCost = 8000;

bool ZoneSetsSpawner(const NavInput& in, const Entity& spawner);

} // namespace Bot
