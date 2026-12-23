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

namespace BotAe {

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

} // namespace BotAe
