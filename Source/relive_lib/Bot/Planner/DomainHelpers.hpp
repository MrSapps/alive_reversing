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

std::vector<u32> OverScrapMudokons(const NavGraph& nav, const World& world, const NavEdge& e);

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
    // What can be done with one thing of the path, by its kind (Entities)
    void UseThing(const Entity& entity, const std::string& name, DomainStep& step);
    void ScrabThing(const Entity& entity, const std::string& name, DomainStep& step);
    void FleechThing(const Entity& entity, const std::string& name, DomainStep& step);
    void SwitchLogicThing(const Entity& entity, const std::string& name, DomainStep& step);
    void MineCarThing(const Entity& entity, const std::string& name, DomainStep& step);
    void RockSackThing(const Entity& entity, const std::string& name, DomainStep& step);
    void PantsLockerThing(const Entity& entity, const std::string& name, DomainStep& step);
    void UxbThing(const Entity& entity, const std::string& name, DomainStep& step);
    void MineThing(const Entity& entity, const std::string& name, DomainStep& step);
    // AO: throws at a group of mines that set off several at once
    void MineGroupThrows(const Entity& entity, const std::string& name, DomainStep& step);
    void MudokonThing(const Entity& entity, const std::string& name, DomainStep& step);
    void GreeterUxb(const Entity& entity, const std::string& name, DomainStep& step);
    // The parts of the path's problem, in the order Run works them out
    void Start();
    void Crossings();
    void FleechLocks();
    void FleechScrabs();
    void Entities();
    void ParamitePacks();
    void ParamiteOrderSteps();
    void Exits();
    void TrapDoorSligs();
    void Farts();
    void Grenades();
    void NakedSligButtons();
    void VoiceLocks();
    void TimedTrapDoors();
    void SlogPens();
    void PenGates();
    void MudLevers();
    void GuardedLevers();
    void SligBursts(u32 onlySlig = 0, u32 deadId = 0);
    void SligBurstsDeadFirst();
    // (AO, saving them) The pair's take-over (the first taken over is shot by the other, and that one taken over next) with
    // the second walked on after to shoot a Slig of another screen, and every other level with its way on the screens it goes over
    void PairShootsOn(const Entity& slig, u32 pair, const NavNode& node, const std::vector<Goap::Fact>& pre, const DomainStep& step);
    void KennelLure(const Entity& slig);
    void SpawnedSligTakeOvers();
    // (AO, saving them) A zone's chaser that comes onto his floor and screen, taken over as it comes and burst, and a lever's
    // timed trap door of that screen gone through only with it dead
    void ChaserBurst(const Entity& slig, s32 sw, s32 use, s32 at);
    // AO: the zone guard of a chase spawner (GameView::MarkChaseSpawnEntries, World::ChaseZoneSwitch) with nothing in the
    // domain that deals with its Slig (ChaserBurst's take-over): left open, as before the guard
    void ChaseZoneGuardsWithNoWay();
    // AO: every action that leaves the Slig of a chase spawner dead gives its two switches, whoever kills it and however
    void ChaseKillsOpenItsFloors();
    void RunPasts();
    void SligRollPasts();
    void DoorDraws();
    void ZoneSlogs();
    // (AO) A zone's Slog run from to a ledge whose spawn zone lets out a Slig to take over: ZoneSlogs' way with no grenade
    void ZoneSlogRunIns(const Entity& slog, const NavFeature& zone);
    void TimedMines();
    void SligSmashes();
    void SligsDeadBeforeRescues();
    // (AO, saving them: the chants alone of Mudokons that can be led too (index of the action, its portal), and the rescues of those that
    // must be led (Mudokon, portal): a chant alone that opens a portal a led one still waits at is dearer, AloneChantsAfterLed)
    std::vector<std::pair<std::size_t, u32>> mAloneChants;
    std::vector<std::pair<u32, u32>> mLedRescues;
    void AloneChantsAfterLed();
    void HangDrillSligs();
    void RingMuds();
    // (AO, saving them) The Mudokons not saved that a blast of these bombs would take: each wanted led out of its reach first
    // (Key::Aside), and the action that does that, once per Mudokon
    void BlastAsides(const std::vector<const Entity*>& bombs, std::vector<Goap::Fact>& pre);
    std::set<u32> mAsideBuilt;
    void PortalScreenChants();
    void FlyingMineRocks();
    void AlarmSligs();
    void LeadBees();
    void ParamiteCorners();
    void PlateLures();
    void PlateAmbushes();
    void RollingBalls();
    void ParamiteSmashes();
    void MeatDashes();
    void PickUps();
    void SlogMineLures();
    void GreetOffs();
    void AwakeSlogDashes();
    bool SlogPortalDashes(const SlogMine& lure);
    bool SlogPortalDashesOn(u32 slogId, bool half, const std::function<bool(s32)>& onFloor, s32 slogX = -100000);
    bool DrawSlog(s32 slogX, bool half, const std::function<bool(s32)>& onFloor, s32 to, s32& drawDown, s32& drawUp);
    void Sentries();
    void ChimeLocks();
    void GlukkonCalls();
    void DrillSlogs();
    void Orbs();
    void Fliers();
    void SecretFlierPulls();
    // (AE, saving them, Zulag 2: the levers with no use of his own that a spawner's flying Slig pulls, Fliers)
    s32 CheapestApart(const NavEdge& e, bool barrier) const;
    void BareLeverPulls(const Entity& spawner, s32 spot, s32 wayIn, bool wantsOn, s32 orbGone, const std::vector<Goap::Fact>& flierGone);
    void PenDrops();
    void SligLocks();
    void BrewMachines();
    void PantsSligs();
    void Zones();
    void FootSwitchGates();
    void ParamiteFleeches();
    void WallFries();
    void FleechDropRescues();
    void Scrabs();
    void DrillsOverMudokons();
    void TrapDoorsUnderMudokons();
    void BlindWheelCrews();
    void CarStopSligs();
    void FollowersBelow();
    void LiftCalls();
    void ShrykullZaps(bool planned = false);
    // (AO, saving them) A Shrykull portal's group led in at one chant, and the power it gives (Key::kShrykull)
    void ShrykullGroups();
    // (AO, the power planned or had, with a zap for it: the chants that it would turn into the Shrykull's wait for it to be used)
    void ShrykullChantsWait();
    void FartsFirstToHand();
    void GasHazards();
    void BreweryHealRings();
    void BlindSlogEscorts();
    void SickGathers();
    void TrapGathers();
    void FeecoBlindLedge();

    // An action for the planner, and the step it is
    void add(std::string name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost, const DomainStep& step);
    // A Glukkon that can be had to do things: one about, or one a switch calls in that is not about yet, where it
    // comes once that switch is on (mSpawn: that switch, 0 for none)
    struct GlukkonSource final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        bool mPossessed = false;
        s32 mSpawn = 0;
        // (called in and out: its switch is no matter any more)
        bool mOut = false;
    };
    std::vector<GlukkonSource> GlukkonSources() const;
    // AE, a run that saves Mudokons: the stretch beside the nearest gate on a cell's floor level that a toggle lever
    // works (one the Scrabs can be shut in behind, eScrabPen), on the cell's side of it: the one that is clear of
    // Scrabs once they are shut in on the other side. -1: none. The Mudanchee vault's path 2, camera 6: Scrab#6006
    // walks the left floor, the lift's top and the right one; shut in right of the gate of 287 (Lever#6003) it gets at
    // nothing left of it, the Mudokons' gate of 87 and its lever among them.
    s32 PenZone(s32 node) const;
    // What a Glukkon is had to do (first, then what its way needs): by one he is in, from where he stands; else
    // taken over from a cell of its screen, once no orb is over that screen. The cell goes in the step's mEdge, or
    // with takeOverInOther in its mOther (as the node + 1).
    void addForGlukkon(const GlukkonSource& glukkon, const std::string& what, const Goap::Fact& first, std::vector<Goap::Fact> needs, const std::vector<Goap::Fact>& gives, DomainStep step, bool takeOverInOther = false);
    // Being in the region of a cell
    Goap::Fact regionFact(s32 node) const
    {
        return Goap::Fact{Key::kRegion, mD.mRegions[node] + 1};
    }
    // Whether Paramites about (packAt) bar him from the region of a cell
    bool packBars(s32 target) const;
    // Whether he can get to a cell from where he is by any way at all, shut or not (AE: what is out of it, he never
    // stands on)
    bool AbeReaches(s32 node)
    {
        if (mAbeReach.empty() && mAbeNode >= 0)
        {
            // (AE, saving them: not by a hop over a scrap of floor onto Mudokons not saved, which are chanted for from above)
            const bool scraps = mNav.Input().mIsAe && mSaves;
            mAbeReach = mNav.CostsFrom(mAbeNode, [this, scraps](const NavEdge& e)
                                       { return scraps && e.mOverScrap && !OverScrapMudokons(mNav, mWorld, e).empty() ? -1 : e.mCost; });
        }
        return node >= 0 && mAbeNode >= 0 && mAbeReach[node] >= 0;
    }
    std::vector<s32> mAbeReach;
    // (AO, saving them) Per Mudokon: the chasers of a spawner, out, that drop from their floor onto its floor (ChaserDropsOnto): none to be got by it
    std::map<u32, std::vector<u32>> mDropChasers;

    struct Ways;
    // parts of Crossings (written by cut_inner.py from crossings_inner.py)
    // A lever an angry Mudokon stands by turns over by itself: its switch is cycled by that Mudokon (mCycledBy).
    void NoteTheLeversAnAngryWorkerKeepsTurningOver(Ways& ways);
    // The floors a Slog that is after him is on with no bone to keep it there: not come down onto. AO: one awake by
    // the map whose screen is not loaded yet counts as well.
    void NoteTheFloorsASlogThatIsAfterHimIsLooseOn(Ways& ways);
    // Where a thing falls over and over onto such a floor, a bone thrown under it puts the Slog there for as long as
    // it eats: an action for each such thing.
    void ThrowABoneUnderAThingThatFallsOntoASlogsFloor(Ways& ways);
    // Electric walls that are off, across a floor a Slig of the map walks: on, they get it as it walks its beat. An
    // action that waits for it, or (the Brewery's path 5) pulses the lever that flashes the wall.
    void WaitForAnElectricWallToGetASligOfItsFloor(Ways& ways);
    // One way for each pair of regions and each thing that shuts it: the cheapest, by what tells them apart
    // (mCheapest).
    void FindTheCheapestWayOfEachKindBetweenTwoRegions(Ways& ways);
    // From region to region: one action (or more) for each of those ways.
    void MakeAnActionOfEachWayBetweenTwoRegions(Ways& ways);
    // AO, saving them: a crossing that lands him by the doves of a Mudokons' bird portal from out of their reach is
    // dear (LandsByDoves).
    void PriceTheCrossingsThatLandByTheDovesOfABirdPortalInAo(Ways& ways);
    // end of parts of Crossings
    struct Crossing;
    // parts of MakeAnActionOfEachWayBetweenTwoRegions (written by cut_inner.py from crossings_inner.py)
    // The edge and the regions it joins: one inside a region, or one that cannot be used now, is left.
    std::optional<CrossingVerdict> TakeTheEdgeIfItIsUsed(Crossing& crossing);
    // The condition the edge carries, if any (a gate, a trap door, a mine, an electric wall); not the cheapest of its
    // kind between the two regions: left.
    std::optional<CrossingVerdict> LeaveAllButTheCheapestWayOfEachKind(Crossing& crossing);
    // AO: nor down a lift's shaft with the lift standing at that stop now, nor where the way to it is that lift
    // ridden down.
    std::optional<CrossingVerdict> LeaveTheWayDownAShaftWhereTheLiftStandsInAo(Crossing& crossing);
    // What the crossing needs: to be in the region it starts from; AE, saving them: for a hop over a scrap of floor,
    // the Mudokons of the floor it lands on saved.
    std::optional<CrossingVerdict> NeedHisRegionAndTheMudokonsOfTheFloorAScrapHopLandsOnInAe(Crossing& crossing);
    // AO: on from the floor of a Slig that a timed mine by it can get, off the far side of it from that mine: with it
    // dead first.
    std::optional<CrossingVerdict> NeedTheSligByATimedMineDeadBeforeWalkingByItInAo(Crossing& crossing);
    // Onto the stop of a lift away: once it is brought there (AO: or there now); a lift ridden past a floor a Slig is
    // awake on, the beast's bell, a Slig's floor ridden onto: with those Sligs dead.
    std::optional<CrossingVerdict> NeedTheLiftOrTheBeastThereAndTheSligsOfTheRideDead(Crossing& crossing);
    // The switch that shuts the way set, unless it goes by turns by itself (an angry worker's lever, a zone's trap
    // doors in AE) or is a lift's mover.
    std::optional<CrossingVerdict> NeedTheSwitchOfTheConditionTheEdgeCarries(Crossing& crossing);
    // On along a floor Sligs walk under a security orb, from the side of an open gate its lever is on: with the gate
    // shut on them first; down by the lever's side, dearer the further from the lever.
    std::optional<CrossingVerdict> ShutTheGateOnTheSligsOfAFloorUnderASecurityOrbFirst(Crossing& crossing);
    // An edge carries one condition: the other dangers on it (a Slog pen, a flier's stretch, several mines of a
    // running jump, a mine an electric wall's beam reaches in AO) are needed gone too.
    std::optional<CrossingVerdict> NeedTheOtherDangersTheEdgeCarriesGoneToo(Crossing& crossing);
    // AO: onto the floor of a Slog kennel's trigger zone from outside it, with that kennel let out first.
    std::optional<CrossingVerdict> NeedTheKennelOfTheZoneHeEntersLetOutInAo(Crossing& crossing);
    // A teleporter whose switch is made of others: those that nothing in it sets have to be on first.
    std::optional<CrossingVerdict> NeedTheLocksOfATeleportersSwitchOnFirst(Crossing& crossing);
    // Onto a floor a loose Scrab can get at him on (off one is fine): only unseen, or with a gate shut between them;
    // the second way is made apart (other, both).
    std::optional<CrossingVerdict> GoUnseenOrBehindAGateOntoAFloorALooseScrabReaches(Crossing& crossing);
    // Down onto a floor a Slog that is after him is loose on: not while it is (AO: a drop onto a chasing Slog's floor
    // is priced instead, and a Slog lured onto a mine is no hindrance).
    std::optional<CrossingVerdict> NeedNoSlogLooseOnTheFloorHeComesOnto(Crossing& crossing);
    // AO: onto the floor of a motion detector whose alarm makes a Slig, with that Slig gone first; a way the flying
    // mines leave no time for, with the moving bombs of its screen gone.
    std::optional<CrossingVerdict> NeedTheSligOfAMotionDetectorAndTheMovingBombsOfTheScreenGoneInAo(Crossing& crossing);
    // Onto a floor whose Sligs electric walls are there to get: with those Sligs gone, or dearly (zapped).
    std::optional<CrossingVerdict> FindTheSligsOnTheFloorElectricWallsGet(Crossing& crossing);
    // AO, saving them: through a bird portal of his own, the Sligs that walk into the reach of its doves dead, and a
    // mine on the run-up to it blown.
    std::optional<CrossingVerdict> NeedTheScarersAndTheMinesOfABirdPortalGoneInAo(Crossing& crossing);
    // AO, saving them: a running jump over the beat of a Slig awake on its floor and screen, out of the shadows: with
    // that Slig dead.
    std::optional<CrossingVerdict> NeedTheSligOfTheBeatARunningJumpGoesOverDeadInAo(Crossing& crossing);
    // The step of the crossing; of the two ways, with the power to go unseen and with a gate, the one without the
    // power comes first.
    std::optional<CrossingVerdict> BeginTheStepAndPutTheWayThatDoesWithoutThePowerFirst(Crossing& crossing);
    // AO: onto the floor of a Slig he has run from this visit, near it, or of a spawner's Slig that is out after him:
    // with it dead (landGuards, spawnGuards).
    std::optional<CrossingVerdict> NeedTheSligsHeHasRunFromOrThatAreOutAfterHimDeadInAo(Crossing& crossing);
    // Down onto a floor right by a Slig awake on it, out of the shadows, where there are Brews to fart it with (or a
    // narrow beat, a bomb, a smashable Slig): with it dead.
    std::optional<CrossingVerdict> NeedTheSligOfALandingDeadWhereBrewsLetHimFartIt(Crossing& crossing);
    // Down in front of a Slig awake that faces where he lands: with it dead, or unseen (facingGuards, facing).
    std::optional<CrossingVerdict> NeedTheSligsFacingWhereHeLandsDeadOrUnseen(Crossing& crossing);
    // AO: up a hoist from another screen in front of one the map has face it; down into the zone of spawners' Sligs
    // or onto their floor: with them dead.
    std::optional<CrossingVerdict> NeedTheSligsAHoistUpOrASpawnersZoneLandsHimByDeadInAo(Crossing& crossing);
    // From or onto a floor Sligs watch with no shadow to go by: unseen, or with those Sligs dead (sligFloor).
    std::optional<CrossingVerdict> GoUnseenOrWithTheWatchersDeadFromOrOntoAFloorSligsWatch(Crossing& crossing);
    // The ways past the Sligs it lands by: with the Sligs it lands in front of dead, or unseen; dearer in over a
    // screen's edge.
    std::optional<CrossingVerdict> MakeTheWaysWithTheSligsItLandsByDeadOrUnseen(Crossing& crossing);
    // Onto the floor a Slig walks, from off it: dearer; AE: and onto a floor with Slogs up on it.
    std::optional<CrossingVerdict> PriceALandingOnTheBeatOfASligOrWithSlogsUpOn(Crossing& crossing);
    // Riding or landing into the waking reach of a Slig asleep at his level on its screen: with it dead; dearly woken
    // where there may be no getting at it.
    std::optional<CrossingVerdict> NeedTheSligAsleepAtHisLevelDeadBeforeHeLandsOrRidesInItsReach(Crossing& crossing);
    // The cost of the beats and the Slogs, and the way with the Sligs electric walls get dead.
    std::optional<CrossingVerdict> MakeTheWayWithTheSligsElectricWallsGetDead(Crossing& crossing);
    // What the crossing gives: the region it lands in; AO, saving them: the switch of a zone that shuts a way, if he
    // goes into one.
    std::optional<CrossingVerdict> GiveTheRegionHeLandsInAndTheSwitchOfAZoneThatShutsAWayInAo(Crossing& crossing);
    // AE, a run that saves Mudokons: off a lift at a stop its mover brings it to, the lift is there, for the walk
    // back onto it.
    std::optional<CrossingVerdict> GiveTheLiftHeLeavesAtItsStopInAe(Crossing& crossing);
    // AO, where a lift stays where it is ridden to: off it at a stop, it is there and at none of its shaft's other
    // stops.
    std::optional<CrossingVerdict> GiveTheLiftHeLeavesAtItsStopAndTakeItFromItsOtherStopsInAo(Crossing& crossing);
    // Off the beast he rides: it is left standing there, and got on again by the way back onto it.
    std::optional<CrossingVerdict> GiveTheBeastLeftStandingAndTheWayBackOntoItWhenHeGetsOffIt(Crossing& crossing);
    // AE, saving them all: onto another floor where a Paramite has too little of it behind it to back off from him:
    // unseen, or dearly as he is.
    std::optional<CrossingVerdict> KeepOffAFloorWhereAParamiteIsCorneredUnlessUnseenInAe(Crossing& crossing);
    // AO, saving them: a bird portal out onto the floor of a pack that is up, which carries meat: the corner's own
    // condition is not asked of it.
    std::optional<CrossingVerdict> TakeTheCornerOfAPackOutOfTheNeedsOfABirdPortalInAo(Crossing& crossing);
    // What the crossing costs, with everything above added, and its name.
    std::optional<CrossingVerdict> PriceAndNameTheCrossing(Crossing& crossing);
    // The crossing itself, unless a Slig faces the landing and never turns; AO: a bird portal onto a pack that is
    // awake is come out of with a piece of meat in hand.
    std::optional<CrossingVerdict> MakeTheCrossingUnlessASligThatNeverTurnsFacesTheLanding(Crossing& crossing);
    // With the Paramite cornered: the way as it is, dearly; with the sleeper woken: the way with it dead.
    std::optional<CrossingVerdict> MakeTheWaysPastACorneredParamiteAndASleeper(Crossing& crossing);
    // AO: onto the stretch of a pair of Sligs awake on one floor of one screen, dearly, with them alive.
    std::optional<CrossingVerdict> MakeTheWayThroughAPairOfSligsDearlyInAo(Crossing& crossing);
    // Past a moving bomb that waits where it is put, once its switch has set it going round its track: timed against
    // it as it goes (AO: also where that bomb is the edge's second condition).
    std::optional<CrossingVerdict> MakeTheWayPastAMovingBombTimedAgainstIt(Crossing& crossing);
    // Seen, onto the Scrab's floor and straight off it: to a cell of that floor the Scrab can't get to, timed against
    // the Scrab.
    std::optional<CrossingVerdict> MakeTheWayOntoAScrabsFloorAndStraightOffTimedAgainstTheScrab(Crossing& crossing);
    // end of parts of MakeAnActionOfEachWayBetweenTwoRegions
    struct Bursts;
    // parts of SligBursts (written by cut_inner.py from bursts_inner.py)
    // AE, saving them: the raid on a sad Mudokon's keeper (SadKeeper): a Slig taken over from a cell to shoot it.
    void RaidASadMudokonsKeeperInAe(Bursts& bursts);
    // For each Slig there is to take over: from which cells, what it is made to do, and what that needs.
    void OfferEachSligTakenOverAndBurst(Bursts& bursts);
    // end of parts of SligBursts
    struct OneSlig;
    // parts of OfferEachSligTakenOverAndBurst (written by cut_inner.py from bursts_inner.py)
    // Only the Slig asked for; one a spawner has made counts as any other; one shut in a kennel is lured out; one
    // gone, in a kennel or dead already is skipped. Where it is: its place and screen.
    std::optional<OneSligVerdict> LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver(OneSlig& one);
    // The other Sligs of its floor and screen: whether it is alone, which of them spare a Slig taken over (they do
    // not shoot it), which are on a floor under it; a guess costs more.
    std::optional<OneSligVerdict> FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver(OneSlig& one);
    // Two Sligs on a screen: the other shoots the one taken over and is taken over next (AO, and FeeCo's lobby): the
    // pair, if there are no more than two.
    std::optional<OneSligVerdict> FindTheMateOfAPairOnItsScreen(OneSlig& one);
    // AE, the Barracks: Sligs in the background, two or more on a screen, taken over one at a time from a cover, the
    // nearest first.
    std::optional<OneSligVerdict> FindTheChainOfSligsInTheBackgroundThatShootFromACover(OneSlig& one);
    // AO: skip a Slig whose sleeping mate has a Mudokon between them (its chant wakes it); where the only mates are
    // on other floors it counts as alone; with mates and no way to take them on, skip it.
    std::optional<OneSligVerdict> DecideWhetherTheSligsMatesLeaveItAloneOrSkipIt(OneSlig& one);
    // AO: one alone in the background that shoots into the foreground is taken over from a cover in the foreground
    // (zLone).
    std::optional<OneSligVerdict> FindIfALoneSligInTheBackgroundShootsIntoTheForeground(OneSlig& one);
    // The security orbs of its screen. AO: under a claw whose zap the chant would meet, the Slig is drawn off its
    // screen from a ledge over its floor to be taken over on the next one.
    std::optional<OneSligVerdict> LureTheSligOffItsScreenFromALedgeOverItsFloorUnderAClawInAo(OneSlig& one);
    // AO, and AE's FeeCo: with no ledge, from its own floor at the edge of its screen: it says freeze, comes after
    // him onto the next screen, and is taken over there from a cell off its floor.
    std::optional<OneSligVerdict> LureTheSligOffItsScreenFromItsOwnFloorAtTheEdge(OneSlig& one);
    // AO, saving them: a Slig that goes after what it sees is drawn onto the next screen of its floor under a thing a
    // lever drops there, the lever pulled from a shadow past the thing.
    std::optional<OneSligVerdict> LureTheSligOntoWhatALeverDropsOnTheNextScreenInAo(OneSlig& one);
    // Whether the chant may take it from the other scale, and (AO) whether floors are swapped with it: hung under a
    // ledge's end until it walks off, then up onto it.
    std::optional<OneSligVerdict> WorkOutIfTheOtherScaleOrASwapOfFloorsDoes(OneSlig& one);
    // Each cell he can chant at it from, a region once, in two goes for each scale: what the take-over needs, what it
    // is made to do after, and what each costs.
    std::optional<OneSligVerdict> OfferTheTakeOversFromTheCellsHeCanChantAtItFrom(OneSlig& one);
    // AE, saving them: a half-scale Slig taken over from a cell of its screen off its floor, walked to over a Slig in
    // front that walks among Mudokons, and made to shoot it out of the screen.
    std::optional<OneSligVerdict> OfferShootingASligInFrontFromBehindInAe(OneSlig& one);
    // end of parts of OfferEachSligTakenOverAndBurst
    struct OneCell;
    // parts of OfferTheTakeOversFromTheCellsHeCanChantAtItFrom (written by cut_inner.py from bursts_inner.py)
    // The cell; the other of the pair is no pair from a hung rim whose beat leaves the screen (HangRimWindow).
    std::optional<OneCellVerdict> TakeTheCellAndLoseTheMateAHungRimWaitsFor(OneCell& cell);
    // Whether it is at a screen's edge or in its void, on a screen of the Slig's beat, with an orb or claw of its
    // own, or by an electric wall.
    std::optional<OneCellVerdict> NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt(OneCell& cell);
    // FeeCo's pair: off the floor of each; from the top one's once it is let down its trap door.
    std::optional<OneCellVerdict> KeepOffTheFloorOfTheMateOfAFeecoPair(OneCell& cell);
    // AO: not a cell level with the other of the pair, or with one that spares a Slig taken over, on that one's
    // screen with no wall between: it shoots him before the chant takes.
    std::optional<OneCellVerdict> KeepOutOfSightOfTheMatesThatWouldShoot(OneCell& cell);
    // AO: a hidden cell on the Slig's own floor behind an enemy stopper is fine; a cell he only gets to over its
    // floor, through its beat, is not.
    std::optional<OneCellVerdict> NoteTheCellOnTheSligsOwnFloorHiddenAndTheWayToItOverTheFloor(OneCell& cell);
    // AO: the other Slig awake level with the cell on its screen (taken from in the end, it wants that one dead
    // first); a rim hung from is waited at while their beats leave the screen.
    std::optional<OneCellVerdict> NoteTheOtherSligsLevelWithTheCellAndWaitAtAHungRimForThem(OneCell& cell);
    // The cells he cannot chant from (a swap's floor, the wrong scale, a ride, a hazard, the edge, off the screen, a
    // Slig's own floor...) are skipped; a chain's cells need a cover; the others are noted.
    std::optional<OneCellVerdict> RefuseTheCellsHeCannotChantFromAndNoteTheRestOfTheirRegion(OneCell& cell);
    // What the take-over needs: his region, the Slig not yet taken over, the orbs, the Sligs level with the cell,
    // those of a chain nearer than this one, the Slogs asleep on the screen dead; the begun step.
    std::optional<OneCellVerdict> NeedTheMatesAndSlogsTheChantWakesOrBurstsOnGoneFirst(OneCell& cell);
    // With a pair: taken over for the other to shoot it, then that one; the second sets a Slog on another Slig; and
    // the pair's shot on.
    std::optional<OneCellVerdict> OfferTheTakeOverAsOneOfAPair(OneCell& cell);
    // Taken over and burst from the cell.
    std::optional<OneCellVerdict> OfferToTakeOverAndBurstIt(OneCell& cell);
    // AO, saving them: or walked first into the trigger zone of Slog kennels on a floor it can get to, past a hazard
    // Abe can clear first, to shoot what they let out.
    std::optional<OneCellVerdict> OfferToWalkIntoTheTriggerZoneOfSlogKennelsInAo(OneCell& cell);
    // AO, saving them: or walked into the zone of an invisible switch that lets out spawners' Sligs which walk no
    // chase: they drop and shoot it.
    std::optional<OneCellVerdict> OfferToWalkIntoTheZoneThatLetsOutSpawnersSligsInAo(OneCell& cell);
    // AE, saving them: or walked onto a mine on a floor it can get to, which blows up with it, where nothing else
    // clears that mine.
    std::optional<OneCellVerdict> OfferToWalkOntoAMineThatNothingElseClearsInAe(OneCell& cell);
    // A Slog set on another Slig it cannot shoot; AO: on a floor a Slog is loose on, it shoots that first, and on to
    // another Slig after.
    std::optional<OneCellVerdict> OfferToSetSlogsAndToShootTheSlogLooseOnItsFloor(OneCell& cell);
    // Walked first to a lever it can get to, by its floors, lifts and drops, and made to pull it there: what he can't
    // get to himself; and on to a second one, or to a Slig level with it.
    std::optional<OneCellVerdict> OfferToPullALeverItCanGetTo(OneCell& cell);
    // Or walked to where another Slig is level with it on its screen, within the 200 of a shot, and made to shoot it,
    // across a gap too.
    std::optional<OneCellVerdict> OfferToShootAnotherSligItCanGetToLevelWithIt(OneCell& cell);
    // end of parts of OfferTheTakeOversFromTheCellsHeCanChantAtItFrom
    struct OneLever;
    // parts of OfferToPullALeverItCanGetTo (written by cut_inner.py from bursts_inner.py)
    // A lever not pulled yet that the Slig can get to; one whose switch nothing known reads is a way of last resort
    // (dear).
    std::optional<OneLeverVerdict> TakeTheLeverTheSligCanGetToAndBeginThePullStep(OneLever& pulling);
    // The Slogs the map has asleep on the lever's screen dead first (its shots wake them); the Sligs spawners let out
    // on the way that it shoots as they come; the pull.
    std::optional<OneLeverVerdict> OfferPullingTheLeverWithTheSlogsAsleepThereAndTheSligsLetOutGone(OneLever& pulling);
    // AO, saving them: pulled again as each Slig over the self-closing trap door it opens comes onto it, shot as they
    // land.
    std::optional<OneLeverVerdict> OfferPullingItAgainForEachSligItDropsAlive(OneLever& pulling);
    // AO: on from a lever that sets a Slog kennel going to another such, once the first has let out all it has.
    std::optional<OneLeverVerdict> OfferPullingTheNextLeverOfAKennelAfterThisOne(OneLever& pulling);
    // AO: on from any lever to another it can get to after (only where sparing is planned): the Slig taken over is
    // spent with the first pull.
    std::optional<OneLeverVerdict> OfferPullingAnyOtherLeverItCanGetToAfterIt(OneLever& pulling);
    // On from the lever to where another Slig is level with it on its screen, and shoot that, a little cheaper than
    // the pull alone.
    std::optional<OneLeverVerdict> OfferShootingASligLevelWithTheLeverAfterPullingIt(OneLever& pulling);
    // end of parts of OfferToPullALeverItCanGetTo
    // end of the parts of the builders (written by cut_inner.py)
    // The Sligs' bursts (Actions/Sligs/Bursts), by hand:
    // whether a Slig spares one taken over that it sees on its floor (it does not shoot it)
    using SparesFn = std::function<bool(const Entity&)>;
    // the live Slig that the map's entry stands for
    static const SligAt* LiveSligAt(const World& world, const Entity& e);
    // the Slogs a Slig taken over is made to set on another Slig it cannot shoot (an offer for each); cell: the cell it is taken over from
    void SetSlogsOnAnotherSlig(OneCell& cell, const Entity& user, const std::string& who, const std::vector<Goap::Fact>& burstGives, s32 cost);

    // What crossing with the power to go unseen costs (Crossings)
    static s32 UnseenCost(const std::vector<Goap::Fact>& facts);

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

    // What the pieces of UseThing share: what stands in the way of using the thing (guards, Paramites, Scrabs, Sligs, orbs) and what the offers need and give
    struct Offering final
    {
        const Entity& mEntity;
        const std::string& mName;
        DomainStep& mStep;
        // the cell the thing is used from
        s32 mNode{};
        // what has to be dead before the thing is used: the Fleeches over a lock and the Paramites loose on its floor
        std::vector<Goap::Fact> mGuards{};
        // the Paramites among the guards
        std::vector<Goap::Fact> mPackGuards{};
        // the gates that shut those Paramites out of where he works the thing
        std::vector<Goap::Fact> mPackShut{};
        // every one of those Paramites has a gate to be shut out by
        bool mPackGated{};
        // the shut gates that keep Paramites out of where he works it now
        std::vector<Goap::Fact> mPackKept{};
        // how many Paramites those shut gates keep out
        s32 mShutOutNow{};
        // how many Paramites are loose on its floor or kept out by a gate
        s32 mParamitesNear{};
        // the one Paramite that is alone and keeps off him until cornered (to be drawn off with meat), or none
        u32 mShy{};
        // what is true when that Paramite is dead
        Goap::Fact mShyFact{};
        // the Paramites loose on the thing's floor that could get at him
        std::vector<u32> mPack{};
        // how near the nearest of them is, in x
        s32 mNearest{};
        // the Paramite was let down its web and is down
        bool mWebDown{};
        // where the Paramite is now, x
        s32 mPx{};
        // where the Paramite is now, y
        s32 mPy{};
        // the cell the Paramite is on
        s32 mOn{};
        // the gate between it and the thing that is nearest the thing, or none
        const NavFeature* mNearGate{};
        // that gate is open now
        bool mNearOpen{};
        // the step that throws meat for that Paramite
        DomainStep mMeatStep{};
        // where a Fleech can be led off from the thing, if anywhere
        FleechLure mLure{};
        // the thing's switch, as a fact key
        u32 mKey{};
        // turning the switch on opens a gate with a Scrab behind it
        bool mFreesOn{};
        // turning the switch off opens a gate with a Scrab behind it
        bool mFreesOff{};
        // the Sligs that have to be dead before the thing is used
        std::vector<Goap::Fact> mSligGuards{};
        // the thing wakes a Slig that would shoot him
        bool mWakes{};
        // what has to be true before the thing is used on
        std::vector<Goap::Fact> mPre{};
        // the gates to be shut on a Scrab that can get at him where he works the thing
        std::vector<Goap::Fact> mScrabGates{};
        // a Slig watches the place under an orb, and he goes unseen for it
        bool mWatchedOrb{};
        // a Slig that is awake and near has an orb on its screen or the thing's
        bool mWatched{};
        // the security orbs over the Sligs that watch
        std::set<u32> mOrbs{};
        // where each Slig that watches the thing stands
        std::vector<std::pair<s32, s32>> mWatchers{};
        // the power to go unseen is to be had
        bool mPower{};
        // a boom machine can blow the orb up first
        bool mBoom{};
        // what using the thing makes true
        std::vector<Goap::Fact> mGives{};
        // what using the thing costs, before the dearer ways
        s32 mUseCost{};
        // the Slig a lever makes
        u32 mCalled{};
        // how many times the cell is taller (2 for a back one)
        s32 mScale{};
        // where the Paramite is now, x
        s32 mRingParamiteX{};
        // where the Paramite is now, y
        s32 mRingParamiteY{};
        // the cell the Paramite is on, or the floor it comes down on from its web
        s32 mAt{};
        // the screen the Paramite is on
        s32 mCam{};
        // a security orb is on the screen the Paramite is on
        bool mAnOrbWatchesThatScreen{};
        // the Paramite is walked to the ring by a longer way, not along its own floor
        bool mRouted{};
        // the spot is on a foot plate
        bool mOnPlate{};
        // the step that has the Paramite take the ring
        DomainStep mPull{};
        // what has to be true before the Paramite takes the ring
        std::vector<Goap::Fact> mPullPre{};
        // the rings the Paramite pulls in one go
        std::vector<u32> mTour{};
    };

    // pieces of UseThing (written by cut_task.py from use_table.py)
    // A Fleech hanging over a lock bites whoever slaps it, so it has to be dead first: they are found, and which lock
    // holds Paramites is made ready.
    void FindTheFleechesThatHangOverALock(Offering& offering);
    // A Paramite that came down its web counts as well, once it is down (saving runs only).
    void FindWhetherTheParamiteCameDownItsWeb(Offering& offering, const Entity& para);
    // Where the Paramite is now: the map's place for it, or where it has been seen.
    void FindWhereTheParamiteIs(Offering& offering, const Entity& para);
    // Of the gates between, the one nearest the thing: shut now it is the one kept shut; open, with another shut
    // further off, that one is no matter.
    void FindTheGateBetweenThatIsNearestTheThing(Offering& offering);
    // A Paramite shut out now behind a gate: that gate is kept shut while the thing is worked.
    void KeepTheGateThatShutsItOutShutWhileTheThingIsWorked(Offering& offering);
    // A Paramite on its floor with no gate shut between: it is one of the pack, and the open gate between that would
    // shut it out is noted.
    void CountTheParamiteInThePackAndNoteTheGateThatShutsItOut(Offering& offering, const Entity& para);
    // Each Paramite of the path that is on the floor of the thing, or is let down a web onto it, with no gate or wall
    // between: it is one of the pack, and the gates that keep it out are noted.
    void LookAtEachParamiteOfThePath(Offering& offering);
    // Two or more, or one near: they are guards, and one alone is the one to be drawn off with meat.
    void GuardAgainstThePackAndDrawOffOneThatIsAlone(Offering& offering);
    // A lock or lever with Paramites loose on its floor: the ones that would get at him are guards, the gates that
    // keep them out are noted, and one alone is drawn off with meat.
    void FindTheParamitesLooseOnTheFloorOfTheThing(Offering& offering);
    // What it takes with the meat thrown: everything but that Paramite out of the way.
    std::vector<Goap::Fact> TakeTheMeatThrownOutOfWhatIsNeeded(Offering& offering, std::vector<Goap::Fact> pre);
    // The step that throws the meat, and where a Fleech can be led off to the thing.
    void GetReadyTheMeatAndTheFleechLure(Offering& offering);
    // A Ghost Lock that gives the power to go unseen: slapped for it, with the meat thrown first if a Paramite has to
    // be drawn off.
    void OfferToGetInvisibilityFromALock(Offering& offering);
    // A lock that has given it already gives it again when its screen comes back: off its screen and back.
    void OfferToGetInvisibilityAgainFromALockAlreadySlapped(Offering& offering);
    // A wheel turned on only while it calls a Glukkon in: turned till the Glukkon is out.
    void OfferToCallAGlukkonWithAWheel(Offering& offering);
    // A blind Mudokon on the wheel's floor can be called to it from anywhere on its screen on the wheel's side: it
    // walks until the wheel stops it.
    void OfferToSendABlindMudokonToAWheel(Offering& offering);
    // A gate with a Scrab behind it is only opened with the power to go unseen in hand; shutting one is fine.
    void FindWhetherAGateItWorksFreesAScrab(Offering& offering);
    // Sligs that shoot him at the thing, or that are woken by it: they have to be dead first, and the plain use of it
    // is no use then.
    void FindTheSligsThatMustBeDeadBeforeItIsUsed(Offering& offering);
    // AO, saving them: not pulled by him where its self-closing trap door drops Sligs alive onto his floor: those are
    // dead first.
    void WantTheSligsOfAnAoLeversTrapDoorDeadFirst(Offering& offering);
    // Nor is a gate opened onto a Fleech that sleeps just behind it: that one is killed first, unless this lever is
    // the one the Scrab is let through by.
    void WantAFleechAsleepBehindTheGateItOpensDeadFirst(Offering& offering);
    // On a floor with a gate, a Scrab that can get to him where he works the thing: its gate shut first, or unseen.
    void WantTheScrabsGateShutWhereAScrabCanGetAtHim(Offering& offering);
    // On the floor of a Scrab that no gate can be shut on, in reach of it: unseen.
    void GoUnseenOnAFloorOfAScrabThatNoGateCanBeShutOn(Offering& offering);
    // Each Slig that is awake, not taken over and near: where it stands, and the security orbs on its screen or the
    // thing's.
    void FindTheSligsThatWatchAndTheOrbsOverThem(Offering& offering);
    // Whether the power to go unseen is to be had: in hand, or a lock that gives it is on a way from where he is.
    void FindWhetherThePowerToGoUnseenIsToBeHad(Offering& offering);
    // A path with a boom machine he can get to: the orb is blown up first and the Sligs are taken over as anywhere.
    void FindWhetherABoomMachineCanBlowTheOrbUp(Offering& offering);
    // Watched: unseen if he can be; else with the Sligs a grenade is thrown at dead, and the orbs blown up where
    // there are none.
    void GoUnseenOrBlowTheOrbAndTheSligsUp(Offering& offering);
    // At a place a Slig watches, with a security orb on its screen (no chant there): unseen, or with the Sligs and
    // the orb blown up first.
    void GoUnseenWhereASligWatchesUnderAnOrb(Offering& offering);
    // A lever that opens such a gate by way of something else (a timer) is not held back: the crossings onto that
    // Scrab's floor want its gate shut or him unseen.
    void WantTheLeversThatOpenItByWayOfSomethingElsePulledFirst(Offering& offering);
    // A Ghost Lock gives the power to go unseen as well as its switch.
    void MakeAGhostLockGiveTheInvisibilityToo(Offering& offering);
    // Dear on a floor a Glukkon stands on with Sligs awake on its screen: that lever is the Glukkon's to have pulled.
    void MakeItDearWhereAGlukkonAndSligsAre(Offering& offering);
    // AO: dear, a lever that sets a Slog kennel going by it: that is for a Slig taken over to pull.
    void MakeItDearWhereItSetsASlogKennelGoing(Offering& offering);
    // With Paramites loose on its floor and nothing that rids it of them: all the same, dear, or with them shut out
    // behind gates.
    void OfferToUseItWithTheParamitesOfItsFloorAbout(Offering& offering);
    // With the one Paramite that keeps off him drawn off with meat first.
    void OfferToThrowMeatForTheLoneParamiteAndUseIt(Offering& offering);
    // A lever with a trap door for the cell on its other side: from there too, where that is another part of the
    // path.
    void OfferToUseALeverAndShutItsFleechesInBehindAGate(Offering& offering);
    // A lever pulled from its other side or from the trap door, where that is another region.
    void OfferToUseALeverFromItsOtherSide(Offering& offering);
    // A lock Fleeches guard: unseen they do not find him at it.
    void OfferToUseALockThatFleechesGuardUnseen(Offering& offering);
    // Led off: the Fleeches follow him away and he comes back by another way.
    void OfferToLeadTheFleechesOffAndUseIt(Offering& offering);
    // What its gate keeps in is led to a Scrab and killed with it.
    void OfferToLetTheFleechesOutAndLeadThemToAScrab(Offering& offering);
    // Where the Paramite is now, and whether it is down: the cell it is on, or the floor it comes down on from its
    // web.
    void FindWhereTheParamiteOfTheRingIs(Offering& offering, const Entity& para);
    // A security orb on the screen the Paramite is on: no chant there.
    void FindWhetherAnOrbWatchesThatScreen(Offering& offering);
    // The chant takes the nearest Paramite on his screen: from a place that this one is the nearest to.
    bool IsTheNearestParamiteToTheSpot(Offering& offering, const Entity& para, const NavNode& spot);
    // AE, saving them: not from on a plate, the next cell of that region instead.
    void FindWhetherTheSpotIsOnAFootPlate(Offering& offering, const NavNode& spot);
    // The step that has the Paramite take the ring, and what has to be true first.
    void GetReadyTheStepForTheParamiteToPullIt(Offering& offering, const Entity& para, std::size_t n);
    // More than one ring it can be walked to: all of them in one go, and it is left under the last.
    void OfferToHaveTheParamitePullAllTheRingsOfItsFloorInOneGo(Offering& offering, const Entity& para, std::size_t n, const NavNode& spot);
    // Each place on the Paramite's screen that it is the nearest from, not on a plate: the ring pulled by it, or all
    // the rings of its floor in one go.
    void OfferToHaveItPulledFromEachSpotOnItsScreen(Offering& offering, const Entity& para);
    // Each Paramite on the floor under the ring, or on one a web or a route leads up to, with no orb on its screen:
    // pulled from each place on its screen where the chant takes it.
    void OfferToHaveEachParamiteThatCanBeTakenOverPullTheRing(Offering& offering);
    // A Paramite of the floor under a ring pulls it: taken over from a place on its screen that is not on its level,
    // where no orb stops the chant.
    void OfferToHaveAParamitePullTheRing(Offering& offering);
    // A lever that makes a Slig level with him on a floor of its own: pulled, then at a run to the hoist, hung unseen
    // until the Slig has walked off, then taken over from above.
    void OfferToCallASligWithTheLeverFromUnderItsFloor(Offering& offering);
    // Used on, plain or with what watches it gone or the Scrabs shut in: the gates that keep Paramites out kept shut,
    // unseen where a Scrab is, and the Slig that watches it dead.
    void OfferToUseItPlainAndWithTheGuardsGone(Offering& offering);
    // Offers to use the thing to turn its switch on.
    void OfferToUseItOn(Offering& offering);
    // Offers to use the thing to turn its switch off, from where it is and from its other side.
    void OfferToUseItOff(Offering& offering);
    // end of the pieces of UseThing


    // What the pieces of MudokonThing share: where the Mudokon is, the portal it goes to and the way there, and what the rescue needs and gives
    struct Rescuing final
    {
        const Entity& mEntity;
        const std::string& mName;
        DomainStep& mStep;
        // the cell the map puts it in
        s32 mHome{};
        // the cell it stands in now when it has been led off, or none
        s32 mLed{};
        // the cell it is in now
        s32 mNode{};
        // for each cell: whether it can walk there from where it is
        std::vector<bool> mWalks{};
        // a run that saves Mudokons in AO
        bool mAoSaves{};
        // the portal it is led to, or none
        const Entity* mBest{};
        // how far that portal is, counted dearer for a way round
        s32 mBestDist{};
        // the edges of the way across to that portal when it is in another region
        std::vector<s32> mBestAcross{};
        // the way a blind one is walked to the portal
        std::vector<s32> mBlindWay{};
        // the edges of the way across to the portal being looked at
        std::vector<s32> mAcross{};
        // the portal is in its own region, joined by ways it has not
        bool mOwnWay{};
        // what each edge costs a Mudokon on the way across
        NavGraph::EdgeCost mMudCost{};
        // what the rescue makes true
        std::vector<Goap::Fact> mEffects{};
        // the cell Abe tells it from
        s32 mAskFrom{};
        // the rescue spends the meat that feeds a pack of Paramites
        bool mFeedPack{};
        // he has to arrive through a bird portal for the sack to be had
        bool mNeedArrival{};
        // Abe can get to where it stands
        bool mReachesMud{};
        // the screen it stands on
        s32 mMudCam{};
        // the cell Abe leads it by along its floor to the portal's screen, or none
        s32 mBy{};
        // a pack of Paramites is on that cell's floor
        bool mPack{};
        // the cell a meat sack is knocked down from, or none
        s32 mKnockAt{};
        // the meat in hand is spent as he comes in through a bird portal
        bool mArrivalSpends{};
        // a meat sack is knocked down for the pack instead of meat in hand
        bool mKnock{};
        // the cells it can get to
        std::vector<bool> mMudReach{};
        // what has to be true before the rescue
        std::vector<Goap::Fact> mPre{};
        // the drill being looked at
        const Entity* mDrill{};
        // something sets the drill's switch back
        bool mSetBack{};
        // something sets the drill's switch on
        bool mSetOn{};
        // a lever of the drill's switch is looked at
        bool mAny{};
        // a lever of it is not under a drill of the same switch
        bool mOpen{};
        // a timer of a wheel logic sets the switch going
        bool mTimed{};
        // something else than a timer sets the switch
        bool mOther{};
        // the edge being looked at
        s32 mIdx{};
        // the switch the edge waits on
        s32 mCondSwitch{};
        // the value the edge waits on it to have
        s32 mCondValue{};
        // the lever of that switch is on the way between the two edges
        bool mBetween{};
        // what the plain rescue costs more when another way is offered
        s32 mDearer{};
        // the Slogs asleep near it that have to be dead first
        std::vector<Goap::Fact> mSleepersDead{};
        // AO: it runs to the portal alone at the chant
        bool mAoAlone{};
        // it is on the floor of a Slog that a zone wakes
        bool mOnSlogFloor{};
        // the hello would scare the birds
        bool mHelloScares{};
        // AO: it runs to the portal alone
        bool mAlone{};
        // where it is, x
        s32 mMx{};
        // where it is, y
        s32 mMy{};
        // where the portal is, x
        s32 mPx{};
        // where the portal is, y
        s32 mPy{};
        // the portal's screen
        s32 mCam{};
        // for each region: the cell it is chanted for from
        std::map<s32, s32> mSpots{};
        // for each region: the cell out of every flying mine's reach
        std::map<s32, s32> mSafeSpots{};
        // the flying mines of the screen
        std::vector<BombCycle::Track> mChantMines{};
        // a Slig a spawner made is level with the cell
        bool mSpawnedThere{};
        // what the rescue gives, with what the wheels held
        std::vector<Goap::Fact> mLeaves{};
        // the regions under the wheels
        std::set<s32> mUnderWheels{};
    };

    // pieces of MudokonThing (written by cut_task.py from mud_table.py)
    // Where it is now, once it has been led off from where the map put it; AO, saving them: one in the air, falling,
    // is where it lands.
    void FindWhereItIsNow(Rescuing& rescuing);
    // One that works a lever in anger: sorry stops it; one whose lever is off is calm already.
    void OfferToSaySorryToAnAngryWorker(Rescuing& rescuing);
    // Slaps do it, wherever Abe can stand next to it (a sick one does not feel them).
    void OfferToKillIt(Rescuing& rescuing);
    // The nearest portal it can walk to with Abe: it walks, drops off ends and rides lifts, and climbs nothing.
    void StartFromTheCellItWalksFrom(Rescuing& rescuing);
    // A hoist down onto another screen: the rescue calls it off from his screen first.
    bool IsAHoistDownOntoAnotherScreenItIsCalledOff(Rescuing& rescuing, const NavEdge& e);
    // Every cell it can walk to from where it is: walks, falls, lifts, and hoists down called off.
    void MarkEveryCellItCanWalkTo(Rescuing& rescuing);
    // How far the portal is (dearer for a way round that goes off the far end of its floor, AO) and the nearest so
    // far is kept.
    void WorkOutHowFarThePortalIsAndKeepTheNearest(Rescuing& rescuing, const Entity& portal);
    // In another region, or in its own joined by ways it has not: by a way it walks, with what shuts that way open (a
    // way that goes as the switches are now, in the Brewery).
    void WorkOutWhatEachEdgeCostsOnTheWayAcross(Rescuing& rescuing);
    // Each bird portal of a rescue on its floor: a blind one is walked to a stretch at a time; any other if it can
    // walk there, by its own region or across; the nearest is kept.
    void ConsiderEachBirdPortalOfARescue(Rescuing& rescuing);
    // The nearest bird portal of a rescue on its floor that it can be led to (a blind one is walked a stretch at a
    // time), with the way there.
    void FindThePortalItIsLedTo(Rescuing& rescuing);
    // What the rescue makes true: it saved, or killed where it is led (AE, killing them), and its switch on.
    void WorkOutWhatTheRescueGives(Rescuing& rescuing);
    // AE, saving them: on a ledge he has no way up onto, told from under it, where a fall off it lands on its screen.
    void WorkOutWhereItIsToldFromOnALedgeInTheBarracksOrBrewery(Rescuing& rescuing);
    // Not where a Scrab gets at him as he chants or tells it: only on cells it can not get at, and reached over its
    // floor, if need be as one timed stint.
    bool IsOnAScrabsFloor(Rescuing& rescuing, s32 c);
    // The meat in hand is spent as he comes in through a bird portal onto the floor of a pack that is up, so the
    // rescue is not counted as having it.
    void FindWhetherTheMeatInHandIsSpentAsHeComesIn(Rescuing& rescuing);
    // The nearest cell he can get to on its screen (or the knock cell), told from there.
    void FindTheCellItIsToldFrom(Rescuing& rescuing, s32& tell);
    // Only the nearest Mudokon to the cell answers his hello: with another of it near, it is not told from there.
    void DropTheCellWhenAnotherMudokonIsNearerToIt(Rescuing& rescuing, s32& tell);
    // He goes on from there to the cell he leads it by without a Scrab's floor on the way, or over it as a timed
    // stint.
    void DropTheCellWhenTheWayOnPassesAScrab(Rescuing& rescuing, s32& tell);
    // On a floor he has only a far way onto: from a cell of its screen, as AoFarOnto has it.
    void DropTheCellWhenItIsTooFarOntoItsFloor(Rescuing& rescuing, s32& tell);
    // Told from that cell; the pack is fed, and he waits for the arrival where the sack needs it.
    void TellItFromThatCell(Rescuing& rescuing, s32& tell);
    // AO, saving them: on a floor he can never get onto, told from a cell of its own screen he can get to, and
    // brought along by his x onto the portal's screen.
    void WorkOutWhereItIsToldFromInAo(Rescuing& rescuing);
    // A feed that is only just done leaves the arrival not so: the rescue by the sack waits until it is over.
    void WaitForTheFeedOfThePackToBeOver(Rescuing& rescuing);
    // AE, saving them: one taken down on a lift that he works goes with him from where it gets on, so that is where
    // he starts from.
    void StartFromWhereALiftItIsTakenDownOnIsGotOnto(Rescuing& rescuing);
    // A fact is wanted true before the rescue, once.
    void WantItTrue(Rescuing& rescuing, const Goap::Fact& fact);
    // AE, saving them: the middle stop a mover takes its lift to, anywhere on its way, with the mover's switch on.
    void WantTheMiddleStopOfAMoversLift(Rescuing& rescuing, const NavNode& onto);
    // A lift that is not at the stop it is walked onto: the switch that brings it, or the mover of it that Abe rides
    // there.
    void WantTheSwitchThatBringsTheLiftItIsWalkedOnto(Rescuing& rescuing, const NavEdge& e, const NavNode& onto);
    // The drills on the edge, high and low: their switch is wanted, except in the Brewery where no switch stops them.
    void WantTheDrillsOnThatEdgeStopped(Rescuing& rescuing, const NavEdge& e);
    // Each edge of its way: its switch, the middle stop of a mover's lift, the switch that brings the lift it is
    // walked onto, and the drills on it.
    void WantWhatEachEdgeOfItsWayNeeds(Rescuing& rescuing);
    // A blind one is walked a stretch at a time: what its way needs (switches, lifts, drills) is wanted.
    void WantTheWayOfABlindOneOpen(Rescuing& rescuing);
    // AE, saving them: a switch its way wants both ways, two trap doors that are open by turns, is flipped between
    // the stretches: neither is wanted of the plan.
    void KeepASwitchItsWayWantsBothWaysOutOfThePlan(Rescuing& rescuing);
    // AE, saving them: the drills at work on the portal's floor between where its way ends and the portal are
    // stopped.
    void WantTheDrillsOnThePortalsFloorOfABlindOneStopped(Rescuing& rescuing);
    // AE, saving them: a Greeter on the portal's floor zaps any Mudokon that moves in its beam: dead first.
    void WantAGreeterOnThePortalsFloorDead(Rescuing& rescuing);
    // AE, saving them: drills kept going by an angry worker's wheel: sorry to that one first.
    void WantAnAngryWorkersWheelStoppedForTheDrillsOnTheFloor(Rescuing& rescuing);
    // Unless nothing sets its switch back: a lever that only sets it on started it for good, and the lead is under it
    // as it runs.
    void FindWhetherALeverOrARingOnlyStartsIt(Rescuing& rescuing);
    // AE, saving them, the Brewery: not one whose every lever stands under a drill of that same switch: there is no
    // getting to it.
    void FindWhetherEveryLeverOfItStandsUnderADrillOfTheSameSwitch(Rescuing& rescuing);
    // AE, saving them, the Brewery: nor one that a timer of a wheel logic has set going, on no input: nothing sets
    // that back.
    void FindWhetherOnlyATimerOfAWheelLogicSetsItGoing(Rescuing& rescuing);
    // The drills of the edge, high and low, at work and stopped by a switch: unless nothing sets it back, or it is in
    // the Brewery under its own drill or only timed.
    void WantTheDrillsOfThatEdgeStoppedByASwitch(Rescuing& rescuing, const s32 idx);
    // One that is led: the drills at work on the way it walks to the portal, where a switch stops them (and AO's meat
    // saws).
    void WantTheDrillsOnTheWayItIsLedStoppedByASwitch(Rescuing& rescuing);
    // AE, saving them: an upset one on a floor Sligs walk that electric walls can get: with them got first.
    void WantTheSligsOnAnUpsetOnesFloorFriedFirst(Rescuing& rescuing);
    // The chant is on the portal's screen, and a security orb there zaps him for it: each such orb blown up first.
    void WantTheOrbsOnThePortalsScreenBlownUp(Rescuing& rescuing);
    // AE, saving them: every Mudokon on the portal's screen runs for it at the chant: a wall on between another one
    // and the portal is off first.
    void WantTheWallsBetweenTheOthersAndThePortalOff(Rescuing& rescuing);
    // The portal is not there until its switch is on.
    void WantThePortalsSwitchOn(Rescuing& rescuing);
    // The switch the edge waits on is wanted, at the value it needs.
    void WantTheSwitchThatEdgeWaitsOn(Rescuing& rescuing);
    // AE, saving them, the Brewery: an electric wall on the way that another angry Mudokon's lever turns on: that one
    // saved first.
    void WantTheOtherAngryMudokonSavedFirst(Rescuing& rescuing);
    // AE, saving them, the Brewery: a switch its way wants one way and then the other, with that lever on its way
    // between them: the first is what the plan wants.
    void FindWhetherTheLeverBetweenTheTwoWaysIsOnTheWay(Rescuing& rescuing, std::size_t at);
    // Each edge of the way across to the portal: the switches it wants, the lifts it is walked onto, the trap doors
    // that drop him, and what must not be turned on the way.
    void WantWhatEachWayAcrossNeeds(Rescuing& rescuing);
    // AO, saving them: the Sligs level with its way on a screen the way crosses, asleep or not: a word to it wakes
    // them, one awake shoots along its floor.
    void WantTheSligsLevelWithItsWayDeadOrAsleep(Rescuing& rescuing);
    // AE, saving them, the Brewery: a trap door its way lands on shut and then drops through open wants it open.
    void WantATrapDoorItsWayLandsOnOpenWhenItDropsThroughToo(Rescuing& rescuing);
    // AE, saving them: a sad one kept for good by a Slig under an orb: that Slig shot by a raid first.
    void WantASadOnesKeeperShotFirst(Rescuing& rescuing);
    // AE, saving them, in FeeCo: a Slig on its floor and screen with an orb there, so that it can not be taken over,
    // is rid of first.
    void WantASligUnderAnOrbOnItsFloorRidOfFirst(Rescuing& rescuing);
    // AE, saving them, the Brewery's Zulag 10: with a Slig on its floor whose beat goes over more than one screen
    // dead first, dearer if it is not.
    void OfferToRescueWithTheSligOfItsFloorDeadFirst(Rescuing& rescuing);
    // AO, saving them: a way to its portal through the zone of a Slog kennel wants the kennel's Slogs dealt with
    // first.
    void WantTheSlogKennelsOnItsWayEmptiedFirst(Rescuing& rescuing);
    // AO, saving them: one on a ledge with a Slog asleep on the floor under it, or one within 640: that Slog dead
    // first.
    void WantTheSlogsAsleepNearItDeadFirst(Rescuing& rescuing);
    // AO, saving them: a lead through the sight of a Slig of the background that shoots into the foreground wants it
    // gone first.
    void WantTheSligsOfTheBackgroundThatShootGoneFirst(Rescuing& rescuing);
    // AO, saving them: with the ring's power the chant blows up the bombs of the screen: the rescue is without the
    // ring.
    void WantTheRingUsedUpWhereTheChantWouldBlowBombsUp(Rescuing& rescuing);
    // AO, saving them: no portal is opened with a live mine or bomb on its floor: gone first.
    void WantTheMinesOnThePortalsWayGoneFirst(Rescuing& rescuing);
    // AO: a Mudokon at its work runs to an open portal by itself; one on the floor of a Slog that a zone wakes is
    // loose once he is up on its ledge.
    void WorkOutWhetherItRunsToThePortalAloneOrIsOnASlogsFloor(Rescuing& rescuing);
    // AO, saving them: a led rescue is noted.
    void NoteTheRescueAnAoMudokonIsLedTo(Rescuing& rescuing);
    // AO, saving them: a Slig a spawner made that is about on that screen, awake, that the rescue's preconditions
    // have nothing of: it shoots him as he chants.
    void FindWhetherASligASpawnerMadeIsLevelWithTheCell(Rescuing& rescuing, const NavNode& n);
    // Each cell of the portal's screen he can get to, not near the portal, not on a hazard: the nearest of each
    // region (AO: the one out of every flying mine's reach if there is one).
    void FindTheNearestCellOfEachRegionItCanBeChantedForFrom(Rescuing& rescuing);
    // The cells out of a flying mine's reach take the place of the nearest ones.
    void PreferTheCellsOutOfEveryFlyingMinesReach(Rescuing& rescuing);
    // One at a wheel on its floor leaves it, and what the wheels turned together held goes back: he is to be under
    // the wheels, on the side of what it held that he goes out by.
    void FindWhereTheWheelsOnItsFloorAreWorkedFromAndWhatTheyHold(Rescuing& rescuing);
    // From each such cell: the rescue by a chant, not from a floor a Slog that is after him is loose on, nor level
    // with a Slig a spawner made.
    void OfferToRescueByAChantFromEachOfThoseCells(Rescuing& rescuing);
    // One on a floor he can never get to, on its portal's screen: chanted for from a cell of that screen he can get
    // to, and it goes by its own way.
    void OfferToRescueByAChantFromAnotherPlace(Rescuing& rescuing);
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

bool NoWayOnto(const NavGraph& nav, s32 node);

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
