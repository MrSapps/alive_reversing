#pragma once

#include "Action.hpp"
#include "Goap.hpp"
#include "NavGraph.hpp"
#include "World.hpp"
#include "FlierFlight.hpp"
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace BotAe {

// The fact keys of the bot's planning problem
namespace Key {
// Which region of the nav graph Abe is in (its number + 1)
static const u32 kRegion = 1;
// The path's exit has been taken
static const u32 kExited = 2;
// Abe has rocks to throw
static const u32 kRocks = 3;
// Abe has (or has had) the power to go invisible that a slap lock of this path gives
static const u32 kInvis = 4;
// He has that power in hand now, or is invisible
static const u32 kInvisNow = 5;
// Abe has meat to throw (what a path's sacks give is the one or the other)
static const u32 kMeat = 6;
// Meat lies (or flies) on his screen: what the Paramites that team up over the way out go for instead of him
static const u32 kPackFed = 7;
// The foot switch (its entity) he last stepped on to turn a gate over, with nothing done since
static const u32 kPlate = 8;
inline u32 Switch(s32 id)
{
    return 1000 + static_cast<u32>(id);
}
// The Slogs of a stretch of floor (its first Slog's entity) are all out after him (World::SlogsOut)
inline u32 SlogsOut(u32 entityId)
{
    return 5000000 + entityId;
}
// A rock that lies about (World::mLooseRocks, by its place in that list) has been picked up
inline u32 RockTaken(std::size_t index)
{
    return 9000000 + static_cast<u32>(index);
}
// AE save_all, the Brewery's path 3: the stretch of Slogs of the bottom floor (Domain::PenSlogs, by its place in that list)
// has had a flying Slig burst over it
inline u32 PenSlogs(s32 stretch)
{
    return 9500000 + static_cast<u32>(stretch);
}
// AO, saving them: he hangs under the cell at the top of a hoist up (1): the hoist up that ends in a cell a hello off a floor's end is made from gives it,
// and that hello needs it (Domain::GreetOffs). A hello made stood in the open, off a floor he fell or walked to, is not planned.
inline u32 Errand(s32 cell)
{
    return 9700000 + static_cast<u32>(cell);
}
// A Mudokon is saved (1) or dead (2)
inline u32 Mud(u32 entityId)
{
    return 1000000 + entityId;
}
// He has drunk a Brew: his next fart is one that goes off
static const u32 kBrew = 9;
// How many Brews have been drunk from a machine in the plan (Entity::mState has how many it has left now): one
// drink each, as many as it has. Zulag 12's has four, "drink one last brew, but save your fart for later".
inline u32 BrewsUsed(u32 entityId)
{
    return 8000000 + entityId;
}
// A Slog that is after him is loose on a floor, with no bone to keep it (one that had no stretch of its own: it
// slept, or came from elsewhere). Nothing comes down onto that floor while it is.
static const u32 kSlogLoose = 10;
// He has the Shrykull's power (rescues at a Shrykull portal give it): a chant turns him into the Shrykull, which
// zaps what Shrykull::CanKill takes on his screen
static const u32 kShrykull = 11;
// He has the ring's power (World::mRing): a chant blows up the bombs on his screen, and uses it up
static const u32 kRing = 12;
// The path's exit has been taken riding the beast (AO's Elum)
static const u32 kRodeOut = 13;
// The game's end has been set going (AO: the switch GameEnderController waits for, Domain's GameEnd)
static const u32 kGameEnded = 14;
// AE (the Brewery): he has a healing ring from a ring giver (World::mHealing): a chant cures the sick Mudokons in reach and uses it up
static const u32 kHealing = 15;
// Never so: an action that needs it is one to spare a Slig another goal needs as it is, and only Bot::PlanSparingWantedSligs
// plans with it (it takes the need away). AO's take-over that pulls a second lever, not a kennel's (Domain's take-overs).
static const u32 kSparing = 16;
// AO save_all: he has come in through a bird portal onto the floor of a pack that is up, with the meat spent that he feeds them at once as he lands
// (what a rescue by the sack over their floor needs when he is on that floor now: out and in again, not on across it)
static const u32 kPackArrival = 17;
// A stretch of floor (Domain::ScrabZone) has no loose Scrab on it that could get at Abe there
inline u32 ScrabClear(s32 zone)
{
    return 3000000 + static_cast<u32>(zone);
}
// A Mudokon that works a lever in anger (the drills of the brewery's third Zulag) has been told sorry
inline u32 Calm(u32 entityId)
{
    return 6000000 + entityId;
}
// A lift has been brought to a stop of it (the stop's feature) for a Glukkon to get on: only planned where a switch
// calls Glukkons in (Zulag 1's lift at 2477, taken up by the first one)
// The beast he rides is left standing at a cell (got off it there): got on again there
inline u32 BeastLeft(s32 node)
{
    return 4000000 + static_cast<u32>(node);
}
inline u32 LiftAt(s32 stop)
{
    return 7000000 + static_cast<u32>(stop);
}
// A blind Mudokon has been led down to the floor of its portal and left there, not chanted through: for a team of
// wheels on that floor (save_all: the Mines' path 4, Secret 7)
inline u32 LedDown(u32 entityId)
{
    return 2000000 + entityId;
}
// A blind Mudokon has been led out from under the drill a lever is to start (save_all: the Mines' path 4)
inline u32 OffDrill(u32 entityId)
{
    return 7000000 + entityId;
}
// A Slog kept from a ring's trap doors by a barrier has just been let out (the barrier opened, with only ways and
// levers since): what dropping it needs (Zulag 5's big Slog)
inline u32 Released(u32 entityId)
{
    return 8000000 + entityId;
}
// (AO, saving them) A Mudokon has been led out of the reach of a blast planned by it and told to wait there (Domain's
// BlastAsides, MudAsideTask)
inline u32 Aside(u32 entityId)
{
    return 9800000 + entityId;
}
} // namespace Key


// What a planned action means to the bot
struct DomainStep final
{
    StepKind mKind = StepKind::eCross;
    s32 mEdge = -1;
    u32 mEntity = 0;
    u32 mOther = 0;
    // eBurstSlig: a Slig (its entity + 1) the one taken over is walked to and made to shoot first (AO, eUse: the one that
    // the Slig the lever lets out is made to shoot, Domain's SpawnedSligTakeOvers)
    u32 mTarget = 0;
    // (AO, eUse: the ones it is walked on to and made to shoot after mTarget, in that order, each + 1)
    std::vector<u32> mTargetsAfter;
    // (AO: the Slog to set on mTarget's Slig with the Slig taken over, + 1: "Here boy", then "Get 'em")
    u32 mSetSlog = 0;
    // (AO, with mSetSlog: the Slig lock + 1 that shuts the Slog away, its code said with the Slig first)
    u32 mLockFirst = 0;
    // (AO, eBurstSlig: the other Slig of its screen + 1, which shoots it as it is taken over and is taken over next)
    u32 mPair = 0;
    // (AO, saving them: a take-over from a shadow on the Slig's own floor, ClearSligTask waits for its back)
    bool mOwnFloor = false;
    // (AO, saving them, eBurstSlig: a take-over from the rim a hop hangs from, waited for hung until the Sligs level with it that are off its
    // screen on their beats stay off it for the chant, Domain::HangRimWindow)
    bool mWindow = false;
    // (AO, saving them: a take-over that shoots every Slig of the floor it comes to, one after the other)
    bool mAllOfFloor = false;
    // (AO, saving them, eBurstSlig with a lever: pulled again as each Slig over the self-closing trap door it opens comes onto
    // it, those it drops shot as they land, Domain::AoLeverDropsAlive)
    bool mDropSligs = false;
    // (AO, saving them, eBurstSlig: a cell + 1 in the trigger zone of Slog kennels the Slig is walked to first, and stood in to shoot
    // what they let out, Domain::AoKennelZoneWalk)
    s32 mZone = 0;
    // (and the kennels (World::KennelSwitch indices) that walk is to have let out all their Slogs and had shot: not done till they are)
    std::vector<s32> mKennels;
    // (AO, eBurstSlig: a second lever + 1, pulled with the Slig after mOther's, both of them setting Slog kennels going)
    // (AO, eLureSlig: the lever + 1 pulled from the cell mTarget - 1 as the Slig stops under what it drops)
    u32 mLever2 = 0;
    // (AO, eBurstSlig: a cell + 1 in the trigger zone of the Slog kennel whose Slig a spawner makes: walked into first, and back
    // up to the take-over cell mEdge at once by a running jump, LureKennelTask)
    s32 mLure = 0;
    // (AO, eZone: a running jump + 1 that he runs to at once from where he stands and goes up by, through the anger zone of the
    // Slog asleep mRunSlog, which comes after him: Domain's ZoneSlogRunIns)
    s32 mRunIn = 0;
    u32 mRunSlog = 0;
    // (the cell + 1 the run starts from, short of the zone: gone to first)
    s32 mRunFrom = 0;
    // (AE, eBurstSlig: the mine + 1 the Slig is walked onto, which blows it up with it: SligBursts' take-over onto a mine)
    u32 mOnto = 0;
    // (AO, saving them, eBurstSlig: floors swapped with the Slig first, Domain::SwapSpotOf: the running jump + 1 (a nav edge)
    // that catches the hoist under the end of its ledge, hung from until it has walked off that end; mEdge is that end's cell)
    s32 mSwap = 0;
    // eSligLock: the Sligs the Slig kills after the lock, before it is burst
    std::vector<u32> mKill;
    // (AO, eBlow with mOther: the switches of the other mines the throw at a group takes with it, MineGroupThrows)
    std::vector<s32> mAlso;
    // (eBlindEscort: the blind Mudokons led together; eSickGather, eSickGroup: the sick ones gathered)
    std::vector<u32> mGroup;
};

// A place to throw a rock at something from, and how
struct ThrowSpot final
{
    enum Kind : s32
    {
        eUp,       // standing, up held: a high arc that comes down a few cells off
        eLob,      // standing, back held: nearly straight up and down
        eForward,  // standing, forward held: far and flat
        eDown,     // standing, down held: at the floor a few cells ahead, and it skips on
        eCrouched, // crouched: low and flat
    };
    s32 mNode = -1;
    Kind mKind = eUp;
    // Tried in this order: the likeliest first
    s32 mOrder = 0;
    // How it lies to the target, for telling what worked: cells away, and -1 below it, 0 level, 1 above
    s32 mCells = 0;
    s32 mLevel = 0;
    // Whether the rock is on the mine whatever frame the mine's light is at. If not it may miss: such places
    // come last.
    bool mSure = true;
    // The switches of the mines that lie between: the rock would set the first of them off instead, so they
    // have to be gone
    std::vector<s32> mNeeds;
    // The slam doors the rock goes through: each one's switch and the value it is open at
    std::vector<std::pair<s32, s32>> mOpen;
    // A drill that goes to and fro where the rock would fly (its entity), or 0: while it runs the rock mostly
    // hits it
    u32 mDrill = 0;
};

// Who turns which wheel when several have to turn at once
struct Team final
{
    std::vector<u32> mWheels;
    std::vector<u32> mMuds;
    // The one left for Abe: the last on the Mudokons' way
    u32 mAbeWheel = 0;
    // The wheels no Mudokon stood at when it was planned, and where the Mudokons brought to them come onto
    // their floor
    std::vector<u32> mFree;
    s32 mFromX = 0;
    // AE, from below (Domain::PlanFromBelow): the wheels are on a floor he can't get to, and he works them from the
    // floor under it on their screen (mLead, a cell of it). Every wheel wants a Mudokon (mAbeWheel is 0), and those
    // not on the wheels' floor yet are dropped onto it, one at a time in mMuds' order, through the trap door
    // (feature mTrap) that lever mLever opens, the barrier (feature mBarrier, or -1) on their way to it on the same
    // switch. The edge mDrop is their fall through it.
    bool mBelow = false;
    s32 mLead = -1;
    u32 mLever = 0;
    s32 mTrap = -1;
    s32 mBarrier = -1;
    s32 mDrop = -1;
};

// What a path off the way has for a run that wants Mudokons, seen from where Abe would come into it
struct SideTrip final
{
    // Mudokons there at all, in reach or not
    s32 mThere = 0;
    // Mudokons Abe could get to (taking every door as one that can be opened)
    s32 mMudokons = 0;
    // And of those, the ones with a bird portal he could get to as well
    s32 mRescuable = 0;
    // A way out of it that leads on is in reach too
    bool mWayBack = false;
};

// The planning problem of one path as it stands: actions from the nav graph's regions and the world's entities
struct Domain final
{
    std::vector<Goap::Action> mActions;
    // By Action::mTag
    std::vector<DomainStep> mSteps;
    Goap::State mStart;
    std::vector<s32> mRegions;
    // Mudokons a rescue action exists for
    std::vector<u32> mRescuable;
    // AO, saving them: a pair of Sligs that spare each other as the map has them face was refused only for his being further off
    // than a screen from them (SligBursts): planned with World::mFarGuess, there may be take-overs this domain hasn't
    bool mFarGuessed = false;

    // edgeUsable: false for edges that turned out not to work. abeNode: where Abe is.
    // kills: with the actions that kill a Mudokon
    // A Slig that a flying Slig Abe has taken over can throw a grenade at: one he can't take over himself (a
    // security orb on its screen), with a place in the air off its level to throw from that can be flown to
    // from where the flying Slig is made. Where it stands and its floor, and those places, the likeliest first.
    struct FlierTarget final
    {
        u32 mSlig = 0;
        s32 mX = 0;
        s32 mFloorY = 0;
        // It is a mine, not a Slig: nothing of its floor is kept off for it
        bool mMine = false;
        // The places to throw from that can be flown to as things are
        std::vector<FlierFlight::Shot> mShots;
        // With none: the switches (and what each has to be) that open the way to one
        std::vector<std::pair<s32, s32>> mNeeds;
    };
    // (mineReach: how far from the spawner its mines are looked for, 0 for kFlierReach)
    static std::vector<FlierTarget> FlierTargets(const NavInput& in, const World& world, const Entity& spawner, s32 mineReach = 0);
    // Within 16 of the side of its screen that faces the screen of fromX: a flying Slig come in from there is still on the
    // screen before as the game has it
    // Room for a flying Slig at x,y to go kRiseOverBlast up, its sides and top clear: over a mine's ground blast (113 to either
    // side, 50 up) where it threw from 60 over the mine's floor
    static constexpr s32 kRiseOverBlast = 35;
    static bool FlierRoomAbove(const NavInput& in, bool half, s32 x, s32 y);
    // (AO) Abe at x,y scares a bird portal's doves off (AO BirdPortal::IsScaredAway: within 75, scaled, of its mXPos, which
    // in AO is the TLV's left edge (AE's is its middle), and within 30 of its floor)
    static bool AoDovesScared(s32 x, s32 y, s32 portalX1, s32 portalY, bool half)
    {
        const s32 reach = half ? 37 : 75;
        return (x - portalX1 < 0 ? portalX1 - x : x - portalX1) < reach && (y - portalY < 0 ? portalY - y : y - portalY) < 30;
    }
    // (AO) Whether a hello can be said to the Mudokon at cell `mud` from a cell of its floor out of the doves' reach of that portal
    static bool AoHelloFree(const NavGraph& nav, const World& world, u32 mudId, s32 mud, bool half, s32 portalX1, s32 portalY2);
    // (AO) The Sligs awake on the floor of a bird portal of Abe's, on its screen with no wall between, that walk within reach of its
    // doves (BirdPortal::IsScaredAway, as AoDovesScared, for a Slig too): while one of them is there it has no doves and no chant
    // opens it. Its beat if the map gives one; one the map has stand and listen, where it stands; else it walks its screen's floor.
    // The edge given is a portal crossing.
    static std::vector<u32> PortalScarers(const NavGraph& nav, const World& world, const NavEdge& e);
    // (AO) Whether a Slig at x,y can walk or fall off its floor onto one of the cells `on` (a floor level with them on its screen)
    static bool ChaserDropsOnto(const NavGraph& nav, s32 x, s32 y, bool half, const std::vector<s32>& on);
    // (AO) The switches of the hazards (mines) still there in the cells he walks over from where a bird portal's edge starts to the
    // portal itself (an edge from up to five cells before it, NavGraph): each wanted on (gone) before it is gone into
    static std::vector<s32> PortalRunUpMines(const NavGraph& nav, const World& world, const NavEdge& e);
    // AO: a Mudokon of their floor between where two Sligs are (not their beats, as AoPairShotCrossesMud)
    static bool AoMudBetween(const World& world, const Entity& a, const Entity& b);
    // (AO) A Mudokon on the floor of a pair of Sligs, within the span their beats walk: the one not taken over shoots the
    // one that is, and its shot takes the nearest Mudokon in the way, ducked or not (AO Bullet::ShootObject)
    static bool AoPairShotCrossesMud(const World& world, const Entity& a, const Entity& b);
    // (AO, saving them) An enemy stopper that keeps a Slig at sligX off the cell x,y of its floor (SligBursts' take-over from a shadow)
    static bool StopperKeepsOff(const World& world, s32 sligX, s32 x, s32 y, bool half);
    // Where in a Slig entity's mInputs GameView keeps its panic timeout, and whether it shoots a possessed Slig (1)
    static constexpr s32 kSligPanicTimeout = 8;
    static constexpr s32 kSligShootsPossessed = 9;
    // (AO) A Mudokon at its work at x,y runs to its portal by itself when that opens (AO Mudokon::FindBirdPortal: within
    // the display's width of it, and within 10 of the floor under it)
    static bool AoRunsToPortalAlone(s32 mudX, s32 mudY, s32 portalX, s32 portalFloorY)
    {
        return std::abs(portalX - mudX) < 640 && std::abs(portalFloorY - mudY) < 10;
    }
    // (AO) The floor under a bird portal, as AoRunsToPortalAlone measures from (its mHitY): the cell under it within 30, else its
    // TLV's bottom. The Paramonian Temple's path 2: portal 207..231 over the ledge at 213.
    static s32 AoPortalFloorY(const NavGraph& nav, s32 portalCentreX, s32 portalY2, bool half);
    // (AO) Whether a Mudokon at x,y is on the floor of a worker portal of the map, within reach of it: it runs in by itself when that opens
    static bool AoMudOnItsPortalsFloor(const NavGraph& nav, const World& world, s32 mudX, s32 mudY, bool half);
    // (AO, saving them) The Mudokons a Shrykull portal's chant can take in at once: the unsaved ones with a rescue through it led
    // there (mRescueOf: the cheapest, by its place in mActions, of the first count), and the ones that run to it alone when it
    // opens (mThere). The ones the planned group rescue for the Shrykull is of (Builder::ShrykullGroups).
    struct ShrykullGroup final
    {
        std::vector<u32> mMembers;
        std::set<u32> mThere;
        std::map<u32, std::size_t> mRescueOf;
        // (the ones left out: their way to it is a lift ride, AoWayNeedsLift)
        std::set<u32> mLifted;
    };
    // (AO) Whether the way from x,y to the cell to has to take a lift (there is one with it and none without)
    static bool AoWayNeedsLift(const NavGraph& nav, s32 x, s32 y, bool half, s32 to);
    static ShrykullGroup ShrykullGroupOf(const NavGraph& nav, const World& world, const Domain& d, const Entity& portal, s32 portalNode, std::size_t count);
    // (AO) Whether an action chants as a plain chant (a rescue, a take-over): with the Shrykull's power, it would be the Shrykull's
    static bool ShrykullChantWaits(StepKind kind, const std::string& name)
    {
        return kind == StepKind::eRescue || kind == StepKind::eBurstSlig || kind == StepKind::eSligLock || kind == StepKind::eSligLever || kind == StepKind::eSligCall ||
               name.find("Take over ") != std::string::npos;
    }
    // (AO) A held ring is let go by any chant (Abe::Motion_150_Chant): the plain chants (ShrykullChantWaits) spend it (kRing 0)
    static void ChantsSpendRing(Domain& d);
    // (AO) Whether a bomb that goes up at bx,by (its foot) takes what stands at x,y: GroundExplosion's reach (113 either way and
    // 50 up and down at its biggest, as RingMuds has it for Abe), with `margin` more along the floor
    static bool InBlast(s32 bx, s32 by, s32 x, s32 y, bool half, s32 margin = 0)
    {
        const s32 scale = half ? 2 : 1;
        return std::abs(bx - x) * scale <= 116 + margin && std::abs(by - y) * scale <= 53;
    }
    // (AO) The cell of a switch zone (an invisible switch) he stands in to set it off: the first with no hazard, else the first
    // with a hazard and a region of its own (its crossings want the hazard gone), or -1
    static s32 ZoneTriggerCell(const NavGraph& nav, const std::vector<s32>& regions, const NavFeature& f);
    // (AO) A spawner's Slig (its switch lets it out) that is not out yet: nothing for a zap to take
    static bool ShrykullSpawnerNotOut(const World& world, const Entity& slig)
    {
        return slig.mSwitch > 1 && !slig.mLive && world.Switch(slig.mSwitch) == 0;
    }
    // How much dearer the single rescue of one of a Shrykull portal's group is (it loses the power)
    static constexpr s32 kShrykullSingleDearer = 5000;
    // What leading one of a Shrykull portal's group to wait by it costs (the rest of its rescue's cost is the group rescue's)
    static constexpr s32 kShrykullGatherCost = 10;
    // What fetching a ring from the next path costs (eRingFetch)
    static constexpr s32 kRingFetchCost = 1500;
    // What fetching grenades costs for each path away the boom machine is (eGrenadeFetch): a long errand, only for what nothing
    // in the path does
    static constexpr s32 kGrenadeFetchCost = 2500;
    // AO: the cell a grenade errand out by the way out at `own` (on camera ownCamera) comes back in at: one of `exits` (cell, camera)
    // on one of `cameras` (the ones the way back comes in on, World::mGrenadeBackCameras), his own if it is there; with none known,
    // his own; -1: none
    static s32 GrenadeLanding(s32 own, s32 ownCamera, const std::vector<std::pair<s32, s32>>& exits, const std::set<s32>& cameras);
    // What an action's failures are counted under: its name less the cell it is done from, which in AO follows Abe
    // (MudokonThing's spots), so the same chant has a name for each cell he came from
    static std::string FailKey(const std::string& name)
    {
        const std::size_t at = name.find(" by a chant from ");
        return at == std::string::npos ? name : name.substr(0, at);
    }
    // (AO) The killed count went up to what a KillUnsavedMuds TLV of this path sets (its count less the rescued,
    // Factory::KillUnsavedMudsAO): the ones left behind in the level before it written off, no Mudokon's death
    static bool AoWrittenOff(s32 killUnsaved, s32 rescued, s32 killedBefore, s32 killedNow)
    {
        return killUnsaved > 0 && killedNow > killedBefore && killedNow == killUnsaved - rescued;
    }
    // (AO) A Slig on its beat gets onto the stretch x1..x2 (a trap door, a saw's place): it stays between the left edges
    // of its bounds (AO Slig::Brain_Walking and the zone of Slig's constructor). True where the bounds are not known.
    static bool AoBeatReaches(const Entity& slig, s32 x1, s32 x2)
    {
        if (slig.mBeatMax <= slig.mBeatMin || slig.mBeatTurnMax <= slig.mBeatMin)
        {
            return true;
        }
        return slig.mBeatTurnMax > x1 + 4 && slig.mBeatMin < x2 - 4;
    }
    static bool AtScreenEdge(s32 x, s32 fromX, s32 camW)
    {
        if (x / camW == fromX / camW)
        {
            return false;
        }
        const s32 in = x % camW;
        return fromX < x ? in < 16 : in >= camW - 16;
    }
    // AE save_all, the Brewery's path 3: the gates and trap doors of half that are shut now and that an action opens, as the
    // switch and the value that opens them (Builder::Fliers)
    static std::map<s32, s32> FlierOpens(const NavInput& in, const World& world, bool half, const std::vector<Goap::Action>& actions);
    // Whether a flying Slig from (fromX, fromY) flies to the lever with the switches of set as they are there: then set is
    // cut down to those it can't do without (and cleared if it does not)
    // Where a flying Slig pulls the lever from (FlierFlight::LeverPull), nearer in from a side with a wall closer than that
    // leaves it room for, with its run in (AE save_all, the Brewery's path 3: Zulag 8's pens): kNearPullLeft from its left
    // (facing right), kNearPullRight from its right. FlyingSlig::TryPullLever looks 25..50 ahead for the lever's box, which is
    // 15 to its left and 13 to its right (Lever_Idle), so from 12..65 to its left or 10..63 to its right, and the flying Slig
    // stops within 6 of where it is steered to. Its run in to there is kNearRunIn.
    // AE save_all, the Brewery's path 3: one of Zulag 8's pen levers (on the floor of 620 between kPensLeft and kPensRight)
    // (AE, saving them, the Barracks' path 14, Secret 20: where he takes over a flying Slig of the map's, Builder::SecretFlierPulls)
    static s32 SecretFlierSpot(const NavGraph& nav, const Entity& flier);
    static bool IsPenLever(const NavInput& in, const World& world, const Entity& lever);
    static constexpr s32 kPensLeft = 850;
    static constexpr s32 kPensRight = 2150;
    // The Slogs on floor y within 200 of x as a flying Slig's grenade targets, as mines are (FlierBombTask::SetSlogBurst):
    // each with its places to throw from over the floor it is on. Their ids are kSlogTarget on.
    static std::vector<FlierTarget> SlogTargets(const NavInput& in, const World& world, s32 x, s32 y);
    static constexpr u32 kSlogTarget = 0xFFFF0000u;
    // What an errand of a flying Slig costs: 700, and a little more for each stretch it has to fly from where it is made to the lever, so
    // that of two the nearer is first and it does not fly back for it (Zulag 11: #2005 by the spawner, after #9005 and a lost flier)
    static s32 FlierErrandCost(s32 fromX, s32 fromY, s32 leverX, s32 leverY)
    {
        const s32 away = std::abs(leverX - fromX) + std::abs(leverY - fromY);
        return 700 + std::min<s32>(250, away / 10);
    }
    static FlierFlight::Shot FlierLeverPull(const NavInput& in, const World& world, const Entity& lever, bool fromRight);
    static constexpr s32 kNearPullLeft = 22;
    static constexpr s32 kNearPullRight = 20;
    static constexpr s32 kNearRunIn = 15;
    static bool FlierOpensWay(const NavInput& in, const World& world, bool half, s32 fromX, s32 fromY, const Entity& lever, std::map<s32, s32>& set);
    // The same to any of the places to (FlierOpensWay's are the lever's two pulls)
    static bool FlierOpensWayTo(const NavInput& in, const World& world, bool half, s32 fromX, s32 fromY, const std::vector<std::pair<s32, s32>>& to, std::map<s32, s32>& set);
    // AE save_all, the Brewery's path 3: the Slogs about on the bottom floor (World::mSlogs), as stretches (their middle and
    // floor); a flying Slig is burst over each (Builder::Fliers), Key::PenSlogs by its place in this list
    static std::vector<std::pair<s32, s32>> PenSlogs(const World& world);
    // AE save_all, the Brewery's path 3: the Mudokons dropped from the pens (their rescues "dropped through its trap door
    // first" whose switches a flying Slig sets), led to the portal together, the one furthest right first: what that wants
    // (their rescues' and Key::PenSlogs) and gives. Every rescue of a pen's Mudokon, and a Mudokon's pull of a lever, is left
    // out of d. False with fewer than two.
    struct PenGroup final
    {
        std::vector<u32> mMuds;
        u32 mLead = 0;
        u32 mPortal = 0;
        std::vector<Goap::Fact> mPre;
        std::vector<Goap::Fact> mGives;
    };
    static bool PenDrops(Domain& d, const World& world, PenGroup& group);
    // A Slig that a grenade from a boom machine is thrown at: one he can't take over (a security orb on its
    // screen) on a floor with no shadow to go by it in, in a path with such a machine. The stretch of its floor
    // that is on its screen, and where a grenade thrown comes to lie on that stretch (ThrowArc::Grenade): from
    // a cell of another floor, far enough from where it goes off, the cells he isn't seen in first.
    struct GrenadeShot final
    {
        // The cell thrown from (its middle, its floor), and how
        s32 mX = 0;
        s32 mY = 0;
        bool mFaceLeft = false;
        ThrowSpot::Kind mKind = ThrowSpot::eUp;
        // Where it goes off
        s32 mLandX = 0;
        // He isn't seen in that cell (an invisible zone)
        bool mHidden = false;
        // AO: thrown from the screen before the Slig's, over the gap between them, and in after it (GrenadeTargets)
        bool mOffScreen = false;
        // AO: at one awake that walks its floor, from a shadow on a ledge over that floor on its screen (GrenadeTargets)
        bool mFromLedge = false;
    };
    struct GrenadeTarget final
    {
        u32 mSlig = 0;
        s32 mFloorY = 0;
        s32 mX1 = 0;
        s32 mX2 = 0;
        // All of its floor
        s32 mLineX1 = 0;
        s32 mLineX2 = 0;
        // AO: one awake on its beat over a floor with a shadow on it: thrown at, but its floor is not shut for it (the shadow
        // is gone by in, as before)
        bool mShadowed = false;
        // AO: one asleep with no orb, thrown at from the screen over its own only (Domain::Builder::Grenades keeps it only where a
        // landing wakes it, LandsBySlig)
        bool mAsleepAo = false;
        // AO, saving them: a spawner's Slig that walks no chase, which a trigger zone's switch lets out and which then stays on its
        // floor (ZoneLetsOut, or out already and seen there): thrown at from the screen over it where it walks, he staying up
        // there. The switch that lets it out while that is still off (the throw wants it on first), 0 otherwise.
        s32 mLetOut = 0;
        bool mStays = false;
        // AE: one awake that walks a beat on a floor with a shadow, the boom machine on that floor inside its beat: thrown at from the
        // shadow of its own floor with a throw whose blast covers all of the beat (CoversBeat); its beat. The way out of its beat
        // is shut while it lives (GameView::MarkGrenadeTargets), as the grenade is got inside it.
        bool mFromShadow = false;
        s32 mBeatMin = 0;
        s32 mBeatMax = 0;
        std::vector<GrenadeShot> mShots;
    };
    // A grenade going off at landX gets a Slig anywhere on a beat of beatMin..beatMax (its blast reaches 60 and the Slig's box 25
    // either side), from fromX far enough off not to reach him either (his box 13, 4 to spare: the game's landing was 143 where the flight
    // model has 139); slack: the beat as seen is a
    // little wider than as walked
    static bool CoversBeat(s32 landX, s32 beatMin, s32 beatMax, s32 fromX, bool half, s32 slack = 0);
    // AO, saving them: the spawner at i (not one that comes out chasing) is not out yet and the zone of an invisible switch sets
    // its switch: a character walked into the zone lets its Slig out
    static bool ZoneLetsOut(const NavInput& in, const World& world, std::size_t i);
    // AO, saving them: a cell of zone (an invisible switch's, whose switch lets out spawners' Sligs, ZoneLetsOut) that a Slig taken
    // over at the cell from gets to by its ways (SligWays); -1 if none
    static s32 SpawnZoneWalk(const NavGraph& nav, const World& world, s32 from, const NavFeature& zone);
    // AO: a lift stop on the screen of a Slig, within the cells its sleep is broken at (mInputs[2]): the lift's stopping there
    // wakes it (LiftPoint: a noise as it stops; Slig::Brain_Sleeping)
    static bool LiftStopWakes(const NavInput& in, const Entity& slig);
    // AO, saving them: a Slig the map has asleep (not seen awake) on the screen of a bird portal Mudokons go through, a floor
    // or less off the portal's: the chant that opens it and the hello that leads one there wake it (Slig::Brain_Sleeping:
    // kEventSpeaking anywhere on its screen), and awake it shoots down at him
    // (only: that portal's alone)
    static bool WokenByPortal(const NavInput& in, const World& world, const Entity& slig, const Entity* only = nullptr);
    static std::vector<GrenadeTarget> GrenadeTargets(const NavInput& in, const World& world, const NavGraph* nav = nullptr);
    // AO: a Slig spawner (world.mEntities[i]) whose Slig is out: its switch is on, and it is not gone (its Slig not dead). The
    // spawner never sets it back, so its Slig is made again each time he comes onto its screen, a Slig like any other there,
    // dropped from where the map has the spawner onto the floor under it (SpawnerFloorY). The Rupture Farms return's path 15:
    // the four spawners of switch 60 by #18022 and #18023, "Four other Sligs fall from the sky and kill you. Now drop down and
    // stand about in the middle of the ledge and start throwing grenades down the hole until the remaining Sligs are dead".
    static bool SpawnerOut(const NavInput& in, const World& world, std::size_t i);
    // The floor a spawner's Slig drops onto: the first under where it is made, on that screen (-1: none)
    static s32 SpawnerFloorY(const NavInput& in, const Entity& spawner);
    // AO: the spawners whose Slig is out (SpawnerOut), awake and not seen (as from the screen over it), on the floor of the cell
    // at, on its screen: a chant from there for a Mudokon wants them dead first, as each is made as he comes down onto its screen
    // and shoots along that floor. The Rupture Farms return's path 15: the one left of the four of 60 shot him at 5621,1174 each
    // time he dropped in to chant for #18022 from 5635,1175.
    // (AO, saving them) The spawners' Sligs that walk no chase which an edge down onto their floor, or along it in among them,
    // comes to (SpawnedSligsLevel of where it lands, not of where it starts): a way of its own, with them dead first
    static std::vector<u32> SpawnGuards(const NavGraph& nav, const World& world, const NavEdge& e);
    static std::vector<u32> SpawnedSligsLevel(const NavGraph& nav, const World& world, const NavNode& at, bool seenToo = false);
    // AO, a grenade thrown at a Slig from off its screen (GrenadeShot::mOffScreen): the edge he goes in after it by from the cell
    // cur (a walk in from it or a cell or two along, or a fall from the screen over it that does not come down in the blast at
    // landX), -1: none (GrenadeSligTask)
    static s32 WayOntoScreen(const NavGraph& nav, s32 cur, s32 sligCam, bool half, s32 landX = -1);
    // A grenade thrown at target from shot gets a Mudokon still to be saved (half: the scale): one in its blast, the box the
    // game's AirExplosion deals its last damage over (60 either side, 60 up and 30 down at full scale, and AO's widening of
    // it by a screen's edge)
    static bool GrenadeGetsMud(const NavInput& in, const World& world, const GrenadeTarget& target, const GrenadeShot& shot, bool half);
    // A Slig the map has asleep with a mine on its floor within its wake distance, that shoots as soon as it sees him
    // (no wait to outrun): the way past it goes over the mine, a hop it hears, so its floor within that distance is
    // gone onto only once it is dead, and the mine's blast is what kills it where the mine is that near. (AO's Stock
    // Yards' path 3: the Slig asleep at 2413 by the mine at 2491, six cells' wake, woken by the hop over the mine and
    // up within 11 frames.)
    struct SleeperMine final
    {
        u32 mSlig = 0;
        u32 mMine = 0;
        // Whether the mine's blast reaches it
        bool mBlastKills = false;
        s32 mFloorY = 0;
        s32 mX1 = 0;
        s32 mX2 = 0;
        bool mHalf = false;
    };
    static std::vector<SleeperMine> SleeperMines(const World& world);
    // A Slog awake by a floor he has to cross, with a mine further along the floors its way, on the side he comes from:
    // that much of its floor is gone onto only once it is dead, which a word from the end of its floor nearer the
    // mine does: it runs after him, he jumps the mine and it runs onto it. (AO's Stock Yards' path 4, the walkthrough:
    // "Fart to get the Slog's attention, run right, and jump the bomb so the Slog explodes". Measured there: set off
    // by a word from 4711, 322 off, it ran 6.7 a frame across the screen's edge onto the mine at 5486.)
    struct SlogMine final
    {
        u32 mSlog = 0;
        u32 mMine = 0;
        // Which way the mine is from it
        s32 mDir = 0;
        s32 mFloorY = 0;
        // The stretch of its floor kept off
        s32 mX1 = 0;
        s32 mX2 = 0;
        bool mHalf = false;
        // (AO) A mine just behind it, from the side he comes on: run past it and over the mine, and it comes after him
        // onto it. The Stock Yards' path 4, the Slog at 2428 and the mine at 2376: "run to the left and when you switch
        // screens jump over the bomb. Too bad Fido can't jump."
        bool mRunPast = false;
    };
    static std::vector<SlogMine> SlogMines(const World& world, bool isAe);
    // The jump over a mine on its floor that leads on the way dir (1 right, -1 left): the cell it is made from, the
    // one nearest the mine, or -1
    static s32 MineJump(const NavGraph& nav, const Entity& mine, s32 dir, bool fromAbove = false);
    // AO: the edge (by its place) of MineJump(fromAbove), or -1
    static s32 MineJumpEdge(const NavGraph& nav, const Entity& mine, s32 dir, bool fromAbove);
    // AO: in over a screen's edge by the walk e in front of Slig slig (LandsBySlig's overEdge), a door a few cells along that
    // floor out of its level, gone into before its wait to shoot at what it sees is out: that door's edge, or -1
    static constexpr s32 kDoorStopFrames = 40;
    // What a rescue by the Sligs of its way, with them alive, costs over the same with them dead first. More than the trip
    // for a second grenade (8979 from RuptureFarms' path 15's Secret A, plan.py): the plain rescue there was planned over
    // that trip and died twice, the sleeper over the portal woken by the chant
    static constexpr s32 kPlainRescueSurcharge = 30000;
    // (AO) How far past a blast's reach (InBlast) the cell a Mudokon led aside rests in has to be, in a room with no cell out by
    // BlastAsides' wider margin
    static constexpr s32 kAsideRestMargin = 8;
    // The run is let go of from this far (px) before a door gone into: it drops to a walk at the end of the step it is in,
    // up to 50 px on and 9 px of slide, so he is walking on to the door, not past the floor's end 42 px beyond it (RuptureFarms'
    // path 15: held to 4686 he ran off at 4642 and died)
    static constexpr s32 kDoorEaseDistance = 60;
    static bool EasesRunForDoor(s32 distanceToDoor)
    {
        return distanceToDoor <= kDoorEaseDistance;
    }
    static s32 RunPastDoor(const NavGraph& nav, const World& world, const NavEdge& e, const Entity& slig);
    // AO: where to wait for a Slog lured onto a mine from above (SlogMineBait) once down past it: the nearest cell of the
    // floor the jump lands on, on the far side of the mine and out of its blast, or -1
    static s32 SlogMineRefuge(const NavGraph& nav, const World& world, const Entity& mine, s32 edge, bool asNow = true);
    // AO: a Slog run past (SlogMine::mRunPast) the walkthrough's way, by a ledge on its floor the other way from the mine:
    // set on him by a word from mBait on its screen, he runs from it to the hoist mFoot under the ledge, at a slide that
    // stops him there, and up onto mTop, its end over the floor (the Slog leaps under it); then from mRunUp, three cells
    // back on the ledge, he runs and jumps off it over the Slog as a leap of its begins, and on at a run and over the mine,
    // and it comes after him onto it. The Stock Yards' path 4, the Slog at 2428 and the mine at 2388: "When you anger him
    // enough that he is chasing you retreat to the right and jump to the ledge. Now jump off the ledge and over the dog and
    // run to the left and when you switch screens jump over the bomb. Too bad Fido can't jump." All -1: none.
    struct SlogLedge final
    {
        s32 mBait = -1;
        s32 mFoot = -1;
        s32 mTop = -1;
        s32 mRunUp = -1;
    };
    static SlogLedge SlogMineLedge(const NavGraph& nav, const World& world, const SlogMine& lure);
    // A stand for flying a fart at a Slig that is in the open on the floor the Slig stands on (its feet at floorY), on its screen
    // Whether a Slig can be on the screen of the cell (x, y): the screen of its own place, or any it walks on its beat. It sees from the screen it stands on, and
    // a beat that crosses the edge of two screens is on both. Zulag 9's walker of 1412..1562 at 984, its place 1536 on the screen from 1500, and the cell 1337,980
    // on the one before it.
    // Where the Slig seen awake on a lever's floor and screen is called from: by the lever itself the far end of its beat from where it faces, else where it stands. The
    // map's own Sligs are not the only ones: one a spawner let out is seen where it is (Zulag 9's third office, lever 9015's Slig under lever 9006).
    static std::vector<s32> SligsSeenOnTheFloorOf(const NavGraph& nav, const World& world, const Entity& lever);
    static bool SligWalksOnScreenOf(const NavGraph& nav, const Entity& slig, s32 x, s32 y);
    static bool FartStandInItsSight(const NavNode& stand, s32 floorY, bool sameScreen)
    {
        return sameScreen && std::abs(stand.mY - floorY) <= 10 && !stand.mHidden && !stand.mHiddenStill;
    }
    // Whether the edge e lets him down onto a floor in front of a Slig awake on it and facing where he lands, out of the
    // shadows (it shoots before he is off its floor again): live ones as they are, those not seen yet as the map has
    // them. sligs, if given, gets the entities of those Sligs (0 for one that is of none, a spawner's).
    // AO: the Slig asleep that a way down on foot (a hop, a fall, a running jump, a drop) lands in the waking reach of, on its
    // screen: the landing is a noise that wakes it (Slig::Brain_Sleeping). So is a roll (Abe's RollLoop makes a noise each
    // frame) that ends in that reach. 0: none.
    static s32 SleeperWokenLanding(const NavGraph& nav, const World& world, const NavEdge& e);
    // AO: whether the Slig, woken where it sleeps, can come down on foot (SligWays) to the floor of a cell below its own: it
    // chases him down there
    static bool WokenSligComesTo(const NavGraph& nav, const World& world, u32 sligId, s32 node);
    // AO: the exit of the path (its index in NavGraph::Exits) a few cells along the floor of a cell, the other way from x (a
    // Slig's), which he rolls out by before a Slig that wakes there is up; -1: none
    static s32 ExitAway(const NavGraph& nav, s32 node, s32 x);
    // overEdge (AO): a walk over a screen's edge onto a screen where such a Slig faces where he comes in from its height,
    // no wall between, counts too (the Slig of that screen not seen from the one before)
    static bool LandsBySlig(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs = nullptr, bool overEdge = false);
    // AO: the way down e lands on another screen than it leaves, in front of the Slig slig, which the map puts on that screen
    // awake and facing the landing: from the take-off it is never seen to turn (its screen is not loaded there)
    static bool FacesLandingBelowAsPlaced(const NavGraph& nav, const World& world, const NavEdge& e, u32 slig);
    // AO, saving them: the zones that set a switch as he walks into them (an invisible switch, set true, mA 0) while it is off, where that
    // switch shuts a way of the map (an edge whose condition needs it off: a door that starts open). Their feature indices. The Rupture
    // Farms return's path 15: zone 2002 (switch 155) on the only walk from door 9001 to the hoist of 2000, which shuts that door.
    static std::vector<s32> ShuttingZones(const NavGraph& nav, const World& world);
    // The switch an edge sets by coming into one of those zones (from a cell out of it), or 0. As a crossing of its own (Start's
    // regions), it gives that switch: a plan that goes that way shuts the door, and is weighed as one that does (StrandsSaves).
    static s32 IntoShuttingZone(const NavGraph& nav, const std::vector<s32>& zones, const NavEdge& e);
    // AO: a hoist up from another screen onto a floor, out of a shadow, where a Slig awake the map has on that floor faces where he
    // comes up: an AO Slig is put back where and as the map has it as he comes onto its screen, so it faces him every time, and
    // shoots him as he stands up (sligs: their ids)
    static bool HoistsUpBySlig(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs = nullptr);
    // AO: the Slig of the map sligId, awake, is placed on the screen the walk e comes in onto, facing the edge it comes in by. An AO
    // Slig is put back where and as the map has it as he comes onto its screen (Slig::ShouldStillBeAlive), so it faces him each time
    // he comes in that way, whichever way it was last seen to look.
    static bool FacesEdgeAsPlaced(const NavGraph& nav, const World& world, const NavEdge& e, u32 sligId);
    // AO: the cell a lever is pulled from that the chasing Slig its spawner lets out comes down onto (it shoots the way it
    // faces as it lands), with a cell beside it behind the Slig; or -1. side: the lever's side that is (UseTask::FixSide),
    // aside: that cell behind.
    // AO: the timed mine that gets Slig slig when set off, the cell beside it on the side away from the Slig it is slapped
    // from (arm) and the cell along that way out of its blast he rolls back to (retreat); or null
    static const Entity* TimedMineFor(const NavGraph& nav, const World& world, const Entity& slig, s32* arm, s32* retreat);
    static s32 SpawnLandsOn(const NavGraph& nav, const Entity& lever, const Entity& slig, s32* side, s32* aside = nullptr);
    // AO: a lever's spawner Slig that comes down onto a floor of its screen and walks it off that screen: the cell of another
    // screen it walks under, on a ledge 60..150 over its floor that it can't get onto, where he chants as it comes (the cheapest
    // from the lever for him), or -1. side: the lever's side he pulls it from for that (UseTask::FixSide). Not past a security
    // orb or another Slig awake on that screen.
    static s32 SpawnWalkOffCell(const NavGraph& nav, const World& world, const Entity& lever, const Entity& slig, s32* side);
    // The open floor in front of a Slig that shoots from the background and keeps to where it is (Slig::Brain_Idle:
    // what it faces on its screen, out of cover, is shot at its z_shoot_delay and the aim after), where that is too
    // wide to run across on foot before it shoots: on its screen, from x1 to x2
    struct ZSight final
    {
        s32 mCam = 0;
        s32 mX1 = 0;
        s32 mX2 = 0;
    };
    static std::vector<ZSight> ZSights(const NavGraph& nav, const World& world);
    // Whether the edge goes on foot into one of those (Scrabania's path 7: the one at 3512,1678 facing right over the
    // gap of 3576..3626, 200 to the end of its screen, which the beast's running jumps at 15 a frame cross in time:
    // "Start running and jump the gap ... and jump again over the second gap")
    static bool IntoZSight(const NavGraph& nav, const std::vector<ZSight>& sights, const NavEdge& e);
    // AE: a fall down onto a floor a live Greeter patrols near where it lands (on its screen, within 200), off an edge
    // with a hoist down to that floor as well (Bot's edge costs, FeeCo's path 10)
    static bool FallOntoGreeters(const NavGraph& nav, const World& world, const NavEdge& e);
    // AE: a hop across a gap that lands stood on a ledge in the open by an awake Slig of that floor's height on that screen
    // (within 250), from a node with a hop to hang from that ledge as well (Bot's edge costs, FeeCo's lobby)
    static bool HopOntoSligsLedge(const NavGraph& nav, const World& world, const NavEdge& e);
    // The Slig (its entity) asleep at his level whose waking reach a riding cell is in (0: none)
    static s32 SleeperWoken(const NavGraph& nav, const World& world, s32 node);
    // What getting off the beast by edge e costs over its own, by a Slig asleep there (0: nothing)
    static s32 DismountBySleeper(const NavGraph& nav, const World& world, const NavEdge& e);
    // AO: the Sligs of the map awake on the floors a lift ride goes past or to, by the shaft: a lift stops at each of its
    // stops on the way and stands there, and he is shot from that floor (the Slig ids, into sligs; true if any)
    static bool LiftPastSligs(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs);
    // Whether a cell he stands in on foot is in one
    static bool InZSight(const NavGraph& nav, const std::vector<ZSight>& sights, s32 node);
    // AO: whether the screen of a full size cell has a Slig of the map in the background that shoots into the foreground
    // and is not asleep, whatever it starts as (one that walks a beat too): what stops there is shot
    static bool ZShotScreen(const NavGraph& nav, const World& world, s32 node);
    // AE: whether the screen of a full size cell has a Slig in the background, of the map or seen there, that is not taken
    // over or dead: one that shoots into the foreground (GoToTask's z cover)
    static bool BackgroundShooters(const NavGraph& nav, const World& world, s32 node);
    // The ways a Slig he is in goes: along floors, on lifts and down off ends
    // (liveLifts: where the lifts are now, for one it is in; by the map, for the plan. A hazard whose switch says it is gone
    // is no bar.)
    static bool LureCellOk(const NavGraph& nav, const World& world, s32 node);
    static std::vector<s32> AoChantCells(const NavGraph& nav, s32 portalX1, s32 portalCentreX, s32 portalY2, bool half);
    // (AO) Where one that follows him ends up on its own floor with him at abeX on another: it walks toward his x, over the seams between
    // screens, and stops at its floor's end or two cells from his x (AO Mudokon's Brain_10: VIsObjNearby is x only)
    static s32 AoFollowerStop(const NavGraph& nav, s32 mudNode, s32 abeX);
    // (AO) The cell he chants from for a Mudokon brought along its own floor by his x, when no cell of its portal's floor on the portal's
    // screen is out of reach of the doves: a cell of that screen off the Mudokon's floor that the doves don't mind (AoChantCells), level
    // with the portal before one above or below, with him at which the Mudokon ends up (AoFollowerStop) on the portal's floor on its screen,
    // from where it runs to the portal alone, and that abeWay says he can get to. -1: none, or the portal's floor has a clear cell he can
    // get to (by abeWay).
    static s32 AoLeadByX(const NavGraph& nav, s32 mudNode, s32 portalX1, s32 portalCentreX, s32 portalY2, bool half, const std::function<bool(s32)>& abeWay);
    // (AO) Whether one that follows him takes the edge when it is told "Follow me" again at the end of its floor: a fall or a hoist down
    // from the last cell of a floor, less than 180 down (scaled), which it lives through (AO Mudokon's Brain_10 sub-states 3 and 2)
    static bool AoFollowerStepsOff(const NavGraph& nav, const NavEdge& edge);
    // The cell he calls it down from: on the floor it lands on, a few cells on past where it lands, away from the floor it steps off, so
    // that it faces him. -1: none.
    static s32 AoCallDownCell(const NavGraph& nav, const NavEdge& edge);
    // The edge by which a follower at x,y steps off its floor onto the floor landLine (AoFollowerStepsOff), or -1
    static s32 AoStepOffEdge(const NavGraph& nav, s32 x, s32 y, bool half, s32 landLine);
    // (AO) Whether a Mudokon lives through a fall of drop (in the world, the skip between screens and all) at full or half scale: the
    // game forgives 240 of a longer one once, and kills from 180 (scaled) of what is left (AO Mudokon's Motion_51_Fall)
    static bool AoMudLivesDrop(s32 drop, bool half);
    // (AO, saving them) The first edge off its own floor on the way of one that follows him from the cell mudNode to the cell
    // portalNode (by walks and lifts, and the ends of floors it steps off, AoFollowerStepsOff), when that edge lands on another
    // screen than the one it steps off from: there it is never called down from below, as it only hears him while it is on his
    // screen (Mudokon::LastGameSpeak). -1: none, or the edge stays on its screen.
    // (world: a step-off edge whose follower's landing (AoFollowerLandX) is on a live mine or UXB is taken only when no other way is:
    // AoFollowerLandsOnBomb)
    static s32 AoScreenDropEdge(const NavGraph& nav, s32 mudNode, s32 portalNode, const World* world = nullptr);
    // The x a follower that steps off the end of its floor by the edge (AoFollowerStepsOff) lands at, or kNoLanding: it falls on
    // at its walk, so further out than Abe's own fall of the edge lands
    static constexpr s32 kNoLanding = -1000000;
    static s32 AoFollowerLandX(const NavGraph& nav, const NavEdge& edge);
    // How far off a mine's or UXB's middle a follower's landing sets it off (full scale; half at half scale)
    static constexpr s32 kLandOnBomb = 14;
    // (AO) Whether a follower stepping off its floor by the edge lands on a mine or UXB that is still there (AoFollowerLandX)
    static bool AoFollowerLandsOnBomb(const NavGraph& nav, const World& world, const NavEdge& edge);
    // What a way of a follower that steps off onto a live bomb costs more: another way, when there is one
    static constexpr s32 kLandOnBombCost = 5000;
    // (AO) How much further a way (edges) goes along x than from fromX straight to toX, when that is more than kWayDetourSlack;
    // else 0
    static s32 AoWayDetour(const NavGraph& nav, const std::vector<s32>& way, s32 fromX, s32 toX);
    static constexpr s32 kWayDetourSlack = 200;
    // The cell he says "Follow me" from for such an edge: on the screen of the floor's end, past the end the way it steps off (so that
    // the Mudokon walks after his x to the end, stops there and faces the drop), off its floor, a cell he can stand and speak in, the
    // nearest that abeWay allows (null: any). With none such, the end itself (edge.mFrom), from which he faces back at it. -1: none.
    static s32 AoScreenDropCallCell(const NavGraph& nav, const NavEdge& edge, const std::function<bool(s32)>& abeWay);
    // A way that stays near: no portal on it, and no more than kNearWayEdges edges
    static constexpr s32 kNearWayEdges = 24;
    static bool NearWay(const NavGraph& nav, const std::vector<s32>& way);
    // (AO) No way at all from from to to, or none that stays near (NearWay): a Mudokon there is told from its screen
    static bool AoFarOnto(const NavGraph& nav, s32 from, s32 to);
    // (AO) The cells the walks lead to from node: the floor a Slog on it walks
    static std::vector<bool> AoWalkedFrom(const NavGraph& nav, s32 node);
    // (AO) The zone switch of the Slog the map has asleep that a zone wakes whose floor a cell is on, or 0
    static s32 DashChantCell(const NavGraph& nav, const std::vector<s32>& regions, const std::vector<bool>& reached, const std::function<bool(s32)>& onFloor, s32 lip, s32 land, s32 portalX, s32 portalCam, s32 scale);
    static bool DashSlogBehind(s32 landX, s32 portalX, s32 parkX);
    static bool DrawSlogInTime(s32 landX, s32 upX, s32 hangX, s32 slogX);
    static bool AwakeSlogHolds(bool chasing, bool abeKnown, s32 abeX, s32 slogX);
    static constexpr s32 kNoParkX = -100000;
    static s32 AoZoneSlogFloor(const NavGraph& nav, const World& world, s32 node);
    // (AO) The cells a Mudokon at node gets to by walks and falls alone: where it can come to him as it follows
    static std::vector<bool> AoMudReach(const NavGraph& nav, s32 node);
    // AO, saving them: the kennel switches (World::KennelSwitch) a Mudokon's way to its portal goes through (what the rescue needs first)
    // AO, leading: the Sligs of the background that shoot into the foreground and have no certain leg against the way to the portal (any bullet
    // of a burst begun at Abe kills a Mudokon at his x, and no state of the Slig lets the open stretch pass unseen: ZCrossing::LeadEverFits), as
    // the facts that they are gone first
    static std::vector<Goap::Fact> LeadWayShooters(const NavGraph& nav, const World& world, const Entity& mud, const Entity& portal);
    static std::vector<Goap::Fact> LeadWayKennels(const NavGraph& nav, const World& world, const Entity& mud, const Entity& portal);
    static NavGraph::EdgeCost SligWays(const NavGraph& nav, const World& world, bool liveLifts);
    // AO: SligWays, and not through an electric wall that is on, unless it is of openSwitch (one a lever pulled on the way
    // turns off): the wall kills the Slig
    static NavGraph::EdgeCost SligWaysPastWalls(const NavGraph& nav, const World& world, bool liveLifts, s32 openSwitch);
    // AE: SligWays, and onto the cell of a mine (mineNode) as the last step, by a walk or a drop (a take-over onto a mine)
    static NavGraph::EdgeCost SligWaysOnto(const NavGraph& nav, const World& world, s32 mineNode);
    // AE, saving Mudokons: a door (the edge mEdge) from a floor of another level onto the floor (its line mLine) that one or
    // two Sligs of the map walk, awake and off the door's screen, both ends of the door on one screen with no orb. Gone
    // through and out onto their floor to be seen, and back through, he draws them after him onto the door's screen, where
    // one is taken over from the door's far end and shoots the other (DoorDrawTask). The Mines' path 2, Secret 4: "Go through
    // the door, then go right and get the Sligs to chase you. Go back through the door, and stand in the doorway to possess
    // a Slig." Their floor is cut off from the rest (Builder::Start) and gone onto with them dead (Builder::DoorDraws).
    struct DoorDraw final
    {
        s32 mEdge = -1;
        s32 mLine = -1;
        std::vector<u32> mSligs;
    };
    static std::vector<DoorDraw> FindDoorDraws(const NavGraph& nav, const World& world);
    // Whether the edge comes onto such a floor from off it
    static bool OntoDoorDrawFloor(const NavGraph& nav, const std::vector<DoorDraw>& draws, const NavEdge& e);
    // AO: the cell a Slig taken over pulls a lever from that it can get to from the cell from that way, either side of it,
    // or -1 (faceLeft: which way it faces there)
    static s32 SligUseNode(const NavGraph& nav, const World& world, const Entity& lever, s32 from, s32 openSwitch, bool liveLifts, bool* faceLeft);
    // AO: Slog kennels of more than one Slog either side of the lever on its floor, near it: the middle between where the nearest
    // of each lets them out (midX), and whether the one that comes first, the one of the lever's own switch, is the left one
    static bool KennelsAround(const World& world, const Entity& lever, s32* midX, bool* firstLeft = nullptr);
    // Whether the beast he rides (World::MountAt) can be got on from the cell on foot: 0 now (a cell of the floor it is
    // on, on its screen, and not by a screen's edge: called, it walks up to him there), the switch that brings it
    // (none yet: a cell under its bell, on that column of screens, where it comes in), or -1 not
    static s32 MountFrom(const NavGraph& nav, const World& world, s32 node);
    // A way ridden onto the floor of a Slig awake there from off it (the beast is heard and seen, and he is shot off
    // it): that Slig, or 0
    static u32 RideOntoSlig(const NavGraph& nav, const World& world, const NavEdge& e);
    // A UXB that is off in the beat of this Slig on its floor, to be armed for it (Builder::UxbThing), or null
    static const Entity* ArmableFor(const NavGraph& nav, const World& world, const Entity& slig);
    // How far along its floor on the mine's side a Slog that is lured is kept off: past that, the end of its floor
    // the word is said from
    static const s32 kSlogMineKeepOff = 150;
    // How far along the floors a mine is still taken to be on its way
    static const s32 kSlogMineReach = 1500;
    // How near a sentry (AO's SlingMudokon) shoots him once it is angry, which coming at it makes it: four cells
    // (SpawnBrain's PrepareToShoot). The password is said from a cell or more past that.
    static const s32 kSentryReach = 100;
    // A security orb that a grenade is to go off by. An orb hangs over the floor, higher than the blast of a
    // grenade that lies on it reaches (AirExplosion.cpp: 60 up from 5 over the grenade), so the grenade has to
    // go off in the air: its fuse (Grenade.cpp: 90 frames) runs from when he takes it in his hand, and he holds
    // it for some of that before he throws. (The walkthrough: "Throw the grenade forward on the fifth beep to
    // blow up the Chant Protector".)
    struct OrbShot final
    {
        // The cell thrown from (its middle, its floor), and how
        s32 mX = 0;
        s32 mY = 0;
        bool mFaceLeft = false;
        ThrowSpot::Kind mKind = ThrowSpot::eUp;
        // The frames it is held for longer than a throw at once
        s32 mHold = 0;
        // Where it goes off
        s32 mAtX = 0;
        s32 mAtY = 0;
        bool mHidden = false;
    };
    struct OrbTarget final
    {
        u32 mOrb = 0;
        std::vector<OrbShot> mShots;
        // (AO: not an orb but a moving bomb as it waits at a stopper on its track: mOrb is its id, and where it waits)
        bool mBomb = false;
        s32 mBombX = 0;
        s32 mBombY = 0;
        // (AO) a cell at a screen's edge is thrown from last
        bool mAvoidsAScreensEdge = false;
    };
    static std::vector<OrbTarget> OrbTargets(const NavInput& in, const World& world, const NavGraph* nav = nullptr);
    // Whether a naked Slig is on the floor of a button for them with nothing shut between the two: taken over,
    // it crawls there and presses it. x: where such a one is.
    static bool CrawlerFor(const NavInput& in, const World& world, const Entity& button, s32* x = nullptr);
    // The way a Glukkon that is taken over has from (x, y) into a voice lock's box: along floors a cell at a time,
    // off the end of one down to the next (no further than 200), through a teleporter, and in a jump over mines
    // or a gap of up to three cells. needs: the switches that have to be at a value for it that are not now (a
    // gate on the way, a teleporter's). nodes: the cells of the way, the first the one it is in; hops: whether
    // the step into each is a jump.
    static constexpr s32 kGlukkonJump = 4;
    // How far ahead a Glukkon's way looks for drills that come to a cell
    static constexpr s32 kGlukkonDrillAhead = 300;
    // lifts: whether the step into each is a ride on a lift that a Slig works for it.
    static bool GlukkonWay(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, const Entity& lock, std::vector<Goap::Fact>* needs = nullptr, std::vector<s32>* nodes = nullptr,
                           std::vector<bool>* hops = nullptr, std::vector<bool>* lifts = nullptr, bool bringLifts = false);
    // The same to any cell with its middle in x1..x2 on the floor at toY. A mine on the way has to be gone first
    // and a trap door it is to drop through open: those are needs as a gate is.
    static bool GlukkonWayTo(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 x1, s32 x2, s32 toY, std::vector<Goap::Fact>* needs = nullptr, std::vector<s32>* nodes = nullptr,
                             std::vector<bool>* hops = nullptr, std::vector<bool>* lifts = nullptr, bool bringLifts = false);
    // The name of the action that takes way out x
    static std::string ExitName(const NavGraph& nav, const NavExit& x);
    // Nothing solid that is shut between two places of a floor (a slam door)
    static bool FloorOpen(const NavInput& in, const World& world, s32 x1, s32 x2, s32 y, bool half);
    // Whether a grenade that goes off there gets an orb at (x, y). By what was seen: one that lay on the floor 60
    // under it did not, one that went off in the air a little over that floor did. The blast is 60 up and 30 down
    // from 5 over the grenade.
    static bool BlastGetsOrb(s32 atX, s32 atY, s32 orbX, s32 orbY, bool half, bool aoClaw = false);
    // How near where a grenade goes off a Slig is sure to be in its blast (the blast is 60 to each side and a
    // Slig 24), and how far from it a cell has to be to throw from (ThrowArc::kGrenadeKillX)
    static const s32 kGrenadeSure = 60;
    // AO, a Slog run from to a ledge (ZoneSlogRunIns), measured: Abe's run and a Slog's in pixels a frame (6.25; AO Slog.cpp's
    // sSlogRunVelXTable 6.27), a Slog asleep up and running after its anger switch, from a take-off to hanging from the ledge,
    // and the lead under him it has to leave him for the pull up
    // Whether a plan has a run from a Slog it wakes in it (a step with mRunIn: ZoneSlogRunIns), which is one way
    static bool PlanRunsFromSlog(const Domain& domain, const std::vector<Goap::Action>& actions, const Goap::Plan& plan);
    static constexpr double kAoAbeRun = 6.25;
    static constexpr double kAoSlogRun = 6.27;
    static constexpr double kSlogWake = 11;
    // From a stand, to the Slog's first run (the zone entered by 23 frames, the Slog running 37 later)
    static constexpr double kSlogWakeFromStand = 60;
    // A Slog drawn from one perch to another (DrawSlog): gap at the landing at least, frames from landing to hanging, the Slog's start after it, lead
    static constexpr s32 kDrawGap = 140;
    // Where a running jump off a lip lands, px out (measured: 3387 to 3512)
    static constexpr s32 kRunJumpOut = 125;
    static constexpr double kDrawAbeFrames = 40;
    static constexpr double kDrawSlogStart = 9;
    static constexpr double kDrawLead = 8;
    static constexpr double kRunJumpHang = 17;
    static constexpr double kPullUpLead = 20;
    // How far up or down from such a Slig's floor a cell counts as on it
    static const s32 kGrenadeFloorY = 30;
    // A way through the air for a flying Slig (FartFlight::Route) that keeps to the screens the path has:
    // those with something of its floors and walls in them. Past the last screen there is nothing to stop a
    // way on the grid, and nothing to fly in either.
    // (world: where the lifts are, whose platforms are in the way at their stops; without it no lift stop is)
    static bool FlierWay(const NavInput& in, bool half, s32 fromX, s32 fromY, s32 toX, s32 toY, const std::vector<NavLine>* shut, std::vector<std::pair<s32, s32>>& corners, const World* world = nullptr);
    // How near such a Slig, along its floor and up or down from it, a cell is one it shoots him in
    static const s32 kFlierTargetX = 250;
    static const s32 kFlierTargetY = 30;
    // Where Abe takes the flying Slig of a spawner over from: of the cells he can get to (reach, by cell), one on
    // its screen where he isn't seen, or else the one furthest from its track. With no security orb on that
    // screen. -1: none.
    // (ownOnly: only where the spawner's own track goes, for one that has still to be turned on. A cell with a
    // floor, ceiling or wall between it and all of the track is taken first: it is not seen there,
    // FlyingSlig::IsWallBetween.)
    static s32 FlierSpot(const NavGraph& nav, const World& world, const Entity& spawner, const std::vector<u8>& reach, bool ownOnly = false);
    // Whether a floor, ceiling or wall of that scale is between two points
    // (flying: and the lines that only stop what flies, type 17)
    static bool SightBlocked(const NavInput& in, bool half, s32 x1, s32 y1, s32 x2, s32 y2, bool flying = false);
    // Whether a cell is on that Slig's floor, near enough for it to shoot him there
    static bool OnFlierTargetsFloor(const NavGraph& nav, const FlierTarget& target, s32 node);

    static Domain Build(const NavGraph& nav, const World& world, s32 abeNode, const std::function<bool(s32 edge)>& edgeUsable, bool kills = false, bool saves = false);
    // (AE save_all, the Brewery's Zulag 7) The blind Mudokons whose "Lead Mudokon#N to the lift at ..." has failed twice
    // (failedTotal: by action name) taken out of the escorts (eBlindEscort) of the others: their facts and their place in
    // the group
    static void DropFailedFromEscorts(Domain& d, const std::map<std::string, s32>& failedTotal);
    // Build's working (Domain.cpp)
    struct Builder;
    // The cell Abe uses a lever, ring or wheel from, or stands at for a portal: -1 if there's none. faceLeft is the way to face.
    // firstSide: for a lever, the side of it tried first (-1 left of it, 1 right)
    // The way a blind Mudokon can be walked from a cell to where it would see a portal open (on the portal's
    // floor, no wall between, within a screen): along floors, off their ends, and down through a trap door it
    // stands on. As edges. strict: only what is open and safe as things are now; else also what a switch would
    // open or stop.
    // bringLifts (AE, saving them): not strict, a lift's stop that Abe can ride the lift to is as good as one its
    // mover brings it to, and a drill that is still now is no bar (RescueTask::LeadBlind brings the lift first).
    static bool BlindWay(const NavGraph& nav, const World& world, s32 from, const Entity& portal, bool strict, std::vector<s32>& way, bool bringLifts = false);
    // AE, saving them: a blind Mudokon whose floor to its portal is cut by four slam doors, each worked by a lever on the
    // floor above, with a Slog after Abe on it and the foot switches anyone steps on in the order that toggles the doors
    // as it walks (FeeCo's path 4, Secret 21: the Mudokon's first steps flip the two far doors, its last ones the two
    // near ones). See SlogPenTask for the way through.
    struct SlogPen final
    {
        // The doors from the Mudokon's side on: x, switch, and whether shut while the switch is off
        s32 mDoorX[4] = {};
        s32 mDoorSwitch[4] = {};
        bool mStartClosed[4] = {};
        u32 mLever[4] = {};
        s32 mFloorY = 0;
        // The cell over the floor between the second and third doors, on the Mudokon's screen, furthest on: he calls
        // it from there. And the one the last door's lever is pulled from: the Slog is kept under it, and he chants there.
        s32 mCallCell = -1;
        s32 mFarCell = -1;
        // The right edge of the Mudokon's screen (the portal is to its right; the mirror of it isn't looked for)
        s32 mScreenEdge = 0;
        // Whether door i is shut now
        bool Shut(const World& world, s32 i) const;
    };
    static bool FindSlogPen(const NavGraph& nav, const World& world, const Entity& mud, const Entity& portal, SlogPen& pen);
    // The first cell of a blind Mudokon's way (BlindWay) that is a lift's stop the lift is not at: where it is to be
    // brought, or -1
    static s32 BlindLiftAway(const NavGraph& nav, const World& world, const std::vector<s32>& way);
    // AE, saving them: where a blind Mudokon is told to follow from when it is led back behind a mine car past the beam of a
    // motion detector on its floor (RescueTask::LeadBlind): the cell of its floor and screen furthest from it on the car's
    // side (dir) that is out of every such beam by a cell, or -1 where no beam is between it and the car. In the beam the
    // hello is a motion the beam sees, and the alarm wakes the Sligs asleep about him (the Mines' path 5).
    static s32 BeamTalkSpot(const NavGraph& nav, const World& world, s32 mudNode, s32 mudX, s32 carX, s32 dir);
    // AE: whether a hello Abe says at abeX,abeY facing abeLeft is answered by the Mudokon mud and none of the others,
    // as Mudokon::IAmNearestToAbe picks the one that answers: the nearest he faces (Math_Distance), of those on his
    // screen that aren't listening to him already. others: those, at their places. A Mudokon level with him faces him
    // when it faces the other way (BaseAnimatedWithPhysicsGameObject::VIsFacingMe).
    struct Hearer final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mFacingLeft = false;
    };
    static bool HelloReaches(s32 abeX, s32 abeY, bool abeLeft, const Hearer& mud, const std::vector<Hearer>& others);
    // AE: which way Abe faces to say a hello to a Mudokon from abeX: towards it, or level with it, the other way to it
    static bool FaceForHello(s32 abeX, const Hearer& mud);
    // A lever or ring that flips a switch both ways: one of its own, or one a timer trigger passes on to it (the Mines'
    // path 4, Lever#17002's switch 170 to the trap doors of 171 and 172). leverSwitch: the switch the lever itself sets.
    static const Entity* SwitchLever(const World& world, s32 sw, bool half, s32* leverSwitch);
    // AO, saving them: whether a follower's way from mudX to an edge at edgeX that wants switch sw at value has, nearer it, a meat saw
    // of that switch that never rests at that value and does the other way, with a lever (or a timer's) of that switch on the floor
    // between the saw and the edge: the switch is then wanted the other way, and turned on the way (RescueTask::PocketStep)
    static bool TurnedOnTheWay(const NavGraph& nav, const World& world, s32 mudX, s32 floorY, bool half, s32 edgeX, s32 sw, s32 value);
    // Whether a cell is one to call a blind Mudokon from so that it walks to a wheel: on its screen (it hears
    // nothing from another) and on the wheel's side of it
    static bool CallSpot(const NavGraph& nav, const Entity& mud, const Entity& wheel, s32 node);
    // The drill at a cell (one that comes down on it, or goes overhead), or null
    // A sack that hangs over a gap, with no floor under it to jump up from: it is hit by a running jump off the
    // end of a ledge beside it. The cell to start the run from, the take-off cell's x and the way to face.
    static bool SackJump(const NavGraph& nav, const Entity& sack, s32* from, s32* takeoffX, bool* left);
    // AO: a sack is drawn and hit at its TLV's left (RockSack.cpp), not its middle. One whose left hangs over a gap
    // beside the end of a floor is out of reach of a jump up from that floor, and is hit with a running jump off that
    // end across the gap (paramonia_temple path 7: the sack at 2389, TLV 2389..2413, over the gap 2351..2402; jumped
    // up at 2413 nothing came out in eighteen tries; run from 2613 and off at 2413 to the left, the rock came out
    // and rolled to 2439. The walkthrough: "grab a rock from the sack by jumping the gap"). As SackJump.
    static bool AoSackOverGap(const NavGraph& nav, const Entity& sack, s32* from, s32* takeoffX, bool* left);
    static const Entity* DrillAt(const NavGraph& nav, const World& world, s32 node, bool high);
    // Whether a Scrab that is loose can get at a cell at (x, floor y): one on that floor with no shut gate between.
    // Not while Abe is invisible or has the power to be.
    // charged: the power not yet used (or its ring on the way) counts as cover too, as it does for finding a route.
    // keep: the shut gates that are all that keeps a Scrab from there (each as the fact that it stays shut);
    // shut: for the Scrabs that can get there, the open gate nearest each, shut; canShut: every one of them has one
    // still: he stays there a while (at a lever or lock), so a Scrab that waits before it strikes gets him as well:
    // there is no running from it
    static bool ScrabReaches(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, bool charged = true, std::vector<Goap::Fact>* keep = nullptr, std::vector<Goap::Fact>* shut = nullptr, bool* canShut = nullptr, bool still = false);
    // Whether a gate that is shut now stands on the floor at y between x1 and x2
    static bool GateBetween(const NavGraph& nav, const World& world, s32 x1, s32 x2, s32 y, bool half);
    // The stretch of floor a cell is in, as Scrabs see it: its floor's line, cut at the gates on it. A number that
    // is the same for every cell of the stretch.
    static s32 ScrabZone(const NavGraph& nav, s32 node);
    // The Scrabs that are loose and strike at once (the ones ScrabReaches is about), each with where it is now
    struct LooseScrab final
    {
        u32 mId = 0;
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        // The frames it waits before it strikes
        s32 mDelay = 0;
    };
    // waiting: the ones that wait before they strike instead (ScrabReaches leaves those out: they are run from)
    static std::vector<LooseScrab> LooseScrabs(const World& world, bool waiting = false);
    // Whether a wall stands on the floor at y between x1 and x2
    static bool WallBetween(const NavGraph& nav, s32 x1, s32 x2, s32 y, bool half);
    // AO: the other Sligs awake on the screen of cell `node` and level with it, no wall between (not `target`, the one chanted at,
    // nor `pair`, the other of a pair, whose shot is meant): each shoots him as he chants there. Abe::Motion_150_Chant puts out
    // kEventAbeOhm for the 90 frames before the take-over; a Slig walking towards him on his floor shoots at once (Slig::
    // Brain_Walking), any other panics (Brain_Idle, Brain_Walking: ToPanic) and runs its zone and shoots as soon as it faces
    // him (Brain_PanicRunning). A shadow is no cover meanwhile: IsInInvisibleZone is false for anyone while kEventAbeOhm is
    // out. Measured on the Rupture Farms return's path 16: Slig#9010 taken over from 3537,695 with Slig#9018 walking 3547..3651
    // of that floor, and #9018 from 3487,795 with #9010 walking 3351..3549 of that one, died on some 760 times in four runs.
    // AO: whether node is the far rim a hop over a gap catches, and each of sligs walks a beat that leaves its screen
    static bool HangRimWindow(const NavGraph& nav, const World& world, u32 target, s32 node, const std::vector<u32>& sligs, s32* hopFrom = nullptr);
    static std::vector<u32> ChantLevelSligs(const NavGraph& nav, const World& world, const Domain& d, s32 node, u32 target, u32 pair);
    // SligAt::FramesUntilSees with the ways measured along its floor (NavGraph::AlongX): in AO a beat over a screen's edge
    // is 624 shorter a screen than its ends' x apart, and a Slig coming back over it is that much sooner on his screen
    static s32 FramesUntilSees(const NavGraph& nav, const SligAt& slig, s32 x, s32 camX1, s32 camX2);
    static bool SligLandsOffLedgeEnd(const NavGraph& nav, const NavEdge& e);
    // AO: where floors are swapped with a Slig that comes after him and walks no set beat (the guide's "switched places"): the
    // last cell of its ledge at an end it walks off (mTop), the cell of the floor below it comes down on there, on that screen,
    // with no way of its own back up (mLand), and the running jump that catches a hoist under that end, from which he hangs
    // unseen by it (mEdge, a nav edge). Hung there until it is down, then up: it is taken over from mTop.
    struct SwapSpot final
    {
        s32 mTop = -1;
        s32 mLand = -1;
        s32 mEdge = -1;
        // The floors (their lines) it comes down on off either end of its ledge
        std::vector<s32> mDrops;
    };
    static bool SwapSpotOf(const NavGraph& nav, const World& world, const Entity& slig, SwapSpot& spot);
    // (AO) The Sligs up on a ledge of theirs that come down onto the floor of a cell after him, SwapSpotOf's drops: what is
    // done from that floor waits on them dead
    static std::vector<u32> ChasersOver(const NavGraph& nav, const World& world, s32 node);
    // Whether anything is known to read a switch: a feature of the path it opens, shuts, starts or brings, an entity it wakes,
    // lets out or stops, or a door somewhere in the level that wants it (World::mLevelWants). One nothing reads is not worth a
    // step to set.
    static bool SwitchIsRead(const NavGraph& nav, const World& world, s32 sw);
    static s32 SligOffLedgeEnd(const NavGraph& nav, const World& world, const NavEdge& e);
    // Some Mudokon of the path is not yet saved or dead
    static bool MudokonLeft(const World& world);
    static bool LandsByDoves(const NavGraph& nav, const World& world, const NavEdge& e);
    static constexpr s32 kLandsByDovesCost = 20000;
    static std::vector<u32> AoSleepersNear(const World& world, s32 x, s32 y, bool half, s32 camW);
    static std::vector<u32> AoSleepersUnder(const World& world, s32 x, s32 y, bool half, s32 camW);
    // (AO) Every action that leaves the Slig of a chase spawner dead gives its two switches (ChaseSpawnSwitch, ChaseZoneSwitch): its screen's floors wait on it
    static void GiveChaseKillsTheirFloors(const World& world, bool isAe, std::vector<Goap::Action>& actions);
    // (AO, saving them) The live mines and UXBs on the floor of a worker portal that lie on the way of the Mudokons that run to it when it opens
    static std::vector<u32> MinesOnPortalsWay(const NavGraph& nav, const World& world, const Entity& portal);
    static bool BombsByTheChant(const World& world, s32 mudX, s32 mudY, bool half, s32 portalX);
    static std::vector<u32> MudokonsUnderTheDrop(const World& world, s32 dropX, s32 floorY, bool half);
    // Something else has a use for a Mudokon as it is (goal: the fact of its rescue or death): an action needs it so and
    // gets something besides. With 'spare' set, only what can't be had any more once that goal is got (the plan for it
    // found from start): what another way gets as well is no use of it.
    // (others: the actions what it is wanted for may be had by once it is saved, when not all of them, see Bot::Think)
    // usedOnly: (with spare) only if the way out can't be had once it is saved: a switch the way out doesn't need is no reason
    // to leave a Mudokon
    static bool WantedAsItIs(const Goap::State& start, const Goap::Fact& goal, const std::vector<Goap::Action>& actions, bool spare, const std::vector<Goap::Action>* others = nullptr, bool usedOnly = false);
    // Whether a loose Scrab (AO) stands on a lift that a lever of the path can send away with it (AoScrabLifts)
    static bool AoScrabOnLift(const NavGraph& nav, const World& world);
    // Whether two or more Paramites are on the floor at x, y with no wall between them and there: together they
    // hunt him along it, faster than he runs (alone one keeps off him)
    static bool ParamitePack(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);
    // A Paramite on its own that he would have against the end of its floor there: it turns on him
    static bool ParamiteCornered(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);
    // A stretch of the way of a Paramite that is played: along floors to a cell, up or down a web (mX: the
    // web's), a hop over a gap of up to three cells, or off the end of a floor to the one under it
    struct ParaLeg final
    {
        enum Kind : u8
        {
            eWalk,
            eWebUp,
            eWebDown,
            eHop,
            eFall,
        };
        Kind mKind = eWalk;
        s32 mTo = -1;
        s32 mX = 0;
    };
    // The way from one cell to another for a Paramite that is played (Paramite.cpp: it walks off the ends of
    // floors, grabs a web it walks, hops or falls into, climbs it while up or down is held and steps off at its
    // ends, and hops four cells). A lift's stop is floor only while the lift is at it. cost: in cells, about.
    // (webHops: with the hops onto a web from a floor beside it)
    static bool ParamiteRoute(const NavGraph& nav, const World& world, s32 from, s32 to, std::vector<ParaLeg>* legs, s32* cost = nullptr, bool webHops = true);
    // The rings a Paramite at a cell can be walked to and has not pulled, the nearest first and each next from
    // the one before
    static std::vector<u32> ParamiteTour(const NavGraph& nav, const World& world, s32 from);
    // AE, saving them: what a Paramite played can have the other Paramites of a screen do by GameSpeak (Paramite.cpp,
    // Brain_8_ControlledByGameSpeak): from a cell of their screen it can be walked to (mTalk), "All o' ya" and "Work"
    // has each pull the ring over where it stands (mWork); "All o' ya", "Follow me" and "Work" again has each walk
    // toward it to where its floor ends two cells on, or to a wall, and pull the ring over that (mFollow). mHeard: the
    // ones that do it. The Mudomo vault's path 14, the two of camera 9 and its four rings, from the plate at 412,379.
    struct ParamiteOrders final
    {
        s32 mTalk = -1;
        std::vector<u32> mWork;
        std::vector<u32> mFollow;
        std::vector<u32> mHeard;
    };
    static bool ParamiteOrdersFrom(const NavGraph& nav, const World& world, u32 paramite, s32 from, ParamiteOrders& out);
    // The cell a Paramite can stand in at a place, or -1: floor there, no shut gate in it, and if it is a lift's
    // stop the lift at it
    // A wall between two places that stops a Paramite: one that spans 20 over its feet, 10 at half size
    // (Paramite.cpp's WallHit). Lower than what stops a Scrab: it goes under blocks he has to roll under.
    static bool ParamiteWall(const NavGraph& nav, s32 x1, s32 x2, s32 y, bool half);
    static s32 ParamiteFloor(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 tolerance = 8);
    // A cell on the level of Paramites that team up, by where the level has them (they are only about once he is
    // on their screen): two or more of his size on its screen, one at least on its level. Paramite.cpp,
    // AnotherParamiteNear: with another on the screen, one that finds him on its level goes for him and the
    // others with it, over a gap as well (measured: the Mudomo vault's path 4, up the hoist at 862,400 between
    // two of them a lift shaft apart, dead 20 frames later).
    // (AO) Whether the floors down and along from a meat sack's cell (falls, hoists down, walks; a screen's worth of cells) are
    // those of Paramites that team up (PackLevel): what it drops is theirs
    // Whether the ways of the graph (no portal) from one cell to another keep off the cells a Scrab gets at: false only when
    // there are such ways and all are past a Scrab
    static bool ClearOfScrabs(const NavGraph& nav, const World& world, s32 from, s32 to);
    // A way between two cells no Scrab gets at that is run over a Scrab's floor as one timed stint
    static bool ScrabStint(const NavGraph& nav, const World& world, s32 from, s32 to);
    // Whether a way of the graph (no portal) goes from one cell to another, off the cells a Scrab gets at if asked
    static bool Walks(const NavGraph& nav, const World& world, s32 from, s32 to, bool offScrabs);
    // (awake: only a pack that is up and about, PackAwakeLevel, counts)
    static bool SackOverPack(const NavGraph& nav, const World& world, s32 node, bool awake = false);
    static bool PackLevel(const NavGraph& nav, const World& world, s32 node);
    // AO: two or more Paramites that team up are up and about (objects in the world, not hidden up a web) on the node's screen, one on its level:
    // a pack that is up, as it is left by a rescue that fed it, and not yet one that is still to be woken
    static bool PackAwakeLevel(const NavGraph& nav, const World& world, s32 node);
    // AO: two or more such Paramites on the node's level within 1536 px in x of it (as far as their brains run: AO::Paramite)
    static bool PackAwakeNear(const NavGraph& nav, const World& world, s32 node);
    // (and a switch that is the corner of one of that pack, which the arrival throw draws off with the rest)
    static bool PackCornerOf(const NavGraph& nav, const World& world, s32 node, s32 sw);
    // (AO, saving them: a portal crossing is not refused for the corner of a Paramite of the pack it lets him out on the floor of: the route costs, Bot::EdgeCostFn)
    static bool PackCornerLifts(const NavGraph& nav, const World& world, const NavEdge& e, s32 condSwitch);
    // (AO, saving them: a rescue by a sack over the pack is begun from a landing on its floor, not from standing on it, while what they were fed is not over, and only
    // when the knock is where it is told from and the pack is up near him)
    static bool NeedsLanding(bool pack, bool knock, bool tellAtKnock, bool packNear);
    static s32 PackArrivalStart(bool packBusy);
    // AO, saving them: a meat sack hanging over a floor a pack is up and about on, from its cell (under), where a jump up knocks the meat down
    // for them; null with none
    static const Entity* KnockSack(const NavGraph& nav, const World& world, s32* under, s32 abeNode = -1, bool* meal = nullptr, bool planning = false);
    // AO: a hoist up into the zone that drops web Paramites onto the ledge at its top (or with ones that have come
    // down off a web on that ledge): a way of its own, taken by hanging from the ledge until they have run off it
    // past him (ScrabLureTask). The Paramonian Temple's escape, cam 12: "climb down and hang and the Paramites will
    // run off the edge in a rabid frenzy". Pulled up into them, he was eaten.
    static bool ParamiteWebHoist(const NavGraph& nav, const World& world, const NavEdge& e);
    // AO: the switch that lets web Paramites down over the ledge at top lets one down onto another floor of that screen too:
    // hung on there, that one comes down meanwhile, on his way on. Up at once and on instead (ScrabLureTask). The escape's
    // cam 2: sw3's first over the ledge of 2413, its second over the ledge of 2488..2663 he hops onto and runs along.
    // Hung 240 frames for the first, he met the second at cam 3's trap door. The walkthrough: "Turn and jump and run to
    // the right as Paramites close in from all directions".
    static bool ParamiteWebElsewhere(const NavGraph& nav, const World& world, s32 topNode);
    // A lever that wakes Fleeches, with a gate on its floor that one foot switch beyond it opens and one on the
    // lever's side of it shuts: the Fleeches follow him to the first and are shut in as he comes back over the
    // second (the walkthrough's way with the fifth Mudomo vault: "Walk right off the top level onto the pressure
    // plate, which drops the gate. Once the Fleeches are coming down to meet you, run left over the other pressure
    // plate to trap them"). gate: its feature. open, shut: the cells of the two switches. group: the Fleeches.
    static bool FleechPen(const NavGraph& nav, const World& world, const Entity& lever, s32* gate, s32* open, s32* shut, std::vector<u32>* group);
    // AE, saving them: a lever whose electric wall only flashes on (a zone round the cell it is pulled from puts its switch
    // off again at once), over a floor under it where Fleeches are shut in by gates, with Mudokons further along that
    // floor. The gate beyond the Fleeches is opened, they come up after him and back over the top through the wall,
    // and the lever is pulled as each goes through it. The walkthrough's Secret 14 (the fourth Mudanchee vault, path 8):
    // "pull the lever. Have the Fleeches chase you back up and across the left ... stand and pull the lever to fry
    // those little buggers. Repeat for any remaining straggling Fleeches".
    struct WallFry final
    {
        // The cell the lever is pulled from, and the way he faces to pull it
        s32 mStand = -1;
        bool mFaceLeft = false;
        // The floor the walls stand on, and where a Fleech's middle is in a wall's flash (the beams' x: ElectricWall
        // zaps what overlaps 4 either side of it, and a Fleech is some 14 either side of its middle)
        s32 mWallY = 0;
        s32 mBeamX1 = 0;
        s32 mBeamX2 = 0;
        // The Fleeches' floor
        s32 mFloorY = 0;
        // The lever of the gate that shuts them in from beyond (0: none), and its switch
        u32 mFarLever = 0;
        s32 mFarSwitch = 0;
        // The switch of the foot switch (Abe's) whose clocks open the gates on the Mudokons' side (0: none), and the
        // switches those clocks set
        s32 mPlate = 0;
        std::vector<s32> mClocked;
        std::vector<u32> mFleeches;
        std::vector<u32> mMuds;
    };
    static bool WallFleeches(const NavGraph& nav, const World& world, const Entity& lever, WallFry* fry);
    // AE: a lever of switch sw whose electric wall only flashes on: the cell it is pulled from is in a zone that puts the
    // switch off again a few frames after it comes on (InvisibleSwitch, set_false). 0 when there is none.
    static u32 FlashLever(const NavGraph& nav, const World& world, s32 sw);
    // AE, saving them, the Brewery: a rescue whose way wants switch sw both ways (a wall of it off, wall, to walk past, and
    // then its trap door open, open, to drop through: Zulag 6's five on path 5), where its wants have the one or the other
    // or both. Its wants as far as the trap door: the door's value left out, the wall's in. False if the way doesn't want
    // both (wall == open) or the rescue doesn't want the door open.
    // FeeCo's path 5: a blind Mudokon at x,y stands on the ledge at 620 right of the lift of 1975..2051 (or that lift's
    // top stop), and not on the floor below it that its way to its portal starts from
    static bool FeecoOnLedge(s32 x, s32 y);
    static bool TrapDropSplit(const std::vector<Goap::Fact>& pre, s32 sw, s32 open, s32 wall, std::vector<Goap::Fact>& lead);
    // AE, saving them, the Brewery: a toggle lever on a ledge, by the trap door one Mudokon sits on, that a clock (TimerTrigger)
    // opens each time the lever's switch changes; over a bird portal on the floor below, behind a gate of that switch. The same
    // switch opens a gate that pens Fleeches in. The Mudokons of the portal's floor are brought to the far side of the portal's
    // gate first; the lever is pulled, the Mudokon on the trap door drops by the portal, the gate opens, and the chant sends them
    // all in before the Fleeches get to them; then the Fleeches come round and up after him, over the trap door, and the lever
    // is pulled as each comes onto it: they drop by the portal, and the gate shuts on them. The walkthrough's Zulag 9, part 2
    // (the Brewery's path 21): "lead them back left. Climb up and roll to the far left. Stand and pull the lever. Immediately
    // start chanting. Once the 4 Mudokons are free, pull the lever again once any Fleeches climb up to your level, and they'll
    // fall through the gap as they race towards you. Keep pulling until all Fleeches have fallen through and are trapped
    // behind the slamdoor".
    struct FleechDrop final
    {
        // The cell the lever is pulled from (off the trap door), and the way he faces to pull it (UseNode's side: -1 left)
        s32 mStand = -1;
        s32 mSide = -1;
        // The cell on the portal's floor the Mudokons are brought to: beside the portal's gate, on its far side
        s32 mGather = -1;
        // The trap door: its floor's ends and height
        s32 mGapX1 = 0;
        s32 mGapX2 = 0;
        s32 mGapY = 0;
        // The portal's floor, its gate's x (the Fleeches below on the portal's side of it are shut in once the switch is
        // off), and which side of it the portal is
        s32 mFloorY = 0;
        s32 mGateX = 0;
        bool mPortalLeft = true;
        // How far the Mudokons may stand from the gate (the gate the switch shuts on the far side of the floor)
        s32 mRoomX = 0;
        u32 mPortal = 0;
        // The one on the trap door, and the ones of the portal's floor
        u32 mDropped = 0;
        std::vector<u32> mMuds;
        std::vector<u32> mFleeches;
    };
    static bool FleechDrops(const NavGraph& nav, const World& world, const Entity& lever, FleechDrop* drop);
    // Whether a loose Scrab or a pack of Paramites gets at him at x, y if he is seen
    static bool HuntedAt(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
    {
        return ScrabReaches(nav, world, x, y, half, false) || ParamitePack(nav, world, x, y, half) || ParamiteCornered(nav, world, x, y, half);
    }
    // Whether a Paramite on the floor of the cell from can get up a web to the floor of the cell to (webX: where
    // the web hangs)
    static bool WebUp(const NavGraph& nav, s32 from, s32 to, s32* webX);
    // The cell a Scrab chased to the top of a hoist at the end of its floor comes down on when it runs off that
    // end, or -1 if this is no such hoist top (it is not at an end, there is floor to jump to, a wall stops it)
    static s32 LureLanding(const NavGraph& nav, s32 top);
    // A way to get at something Fleeches guard by leading them off. They come at where he is, not along the way
    // he went, crawl at 3.57 px a frame against his 6.24, go up a hoist after him (some 40 frames) and off the end
    // of a floor, and cannot take a well or a jump. So: he shows himself (mOut, from mBait towards them), goes back
    // to mBait with them after him, and from there to the thing by another way (mBack), which they follow. At
    // mCommit, the last place to turn back from, where they really are decides it. mAway is the way out of their
    // reach after (empty: none found).
    struct FleechLure final
    {
        bool mFound = false;
        s32 mBait = -1;
        std::vector<s32> mOut;
        std::vector<s32> mBack;
        s32 mCommit = -1;
        std::vector<s32> mAway;
        // The frames they lose on him over mBack
        s32 mLead = 0;
        // The switch that has to be set first to let them out, and to what (0: none)
        s32 mSwitch = 0;
        s32 mValue = 0;
    };
    // homes: the cells the Fleeches are on. abe: the frames an edge takes him as things stand (-1: shut).
    // after: the same once the thing is used (a lock that turns a well round).
    // assume: a switch whose barriers are taken to be open (-1: none), to see what letting them out would do.
    // from: where he is (-1: not known): only places he gets to well before they do will do.
    static FleechLure LureFleeches(const NavGraph& nav, const World& world, const std::vector<s32>& homes, s32 target, const NavGraph::EdgeCost& abe, const NavGraph::EdgeCost& after, s32 assume = -1, s32 from = -1);
    // Fleeches let out by a switch and led to a Scrab's floor (the walkthrough's way with the sixth Mudanchee vault:
    // "pull the lever to free the Fleeches. Lead them back across the top. When they drop down to the Scrab,
    // they'll cower in fear. Possess the Scrab and take them out"). They follow him along mWay (edges they can
    // take, from where the switch is set) to mDrop, where he goes on by mOver, a hop they cannot make: they go off
    // the end there and come down at mLand, on the floor of the Scrab mScrab and near enough to it to stay scared.
    // mSpot is where he chants for the Scrab from. mGroup: the Fleeches the switch lets out.
    struct FleechLead final
    {
        bool mFound = false;
        u32 mScrab = 0;
        std::vector<s32> mWay;
        s32 mDrop = -1;
        s32 mOver = -1;
        s32 mLand = -1;
        s32 mSpot = -1;
        std::vector<u32> mGroup;
    };
    // from: the cell the switch is set from. assume: the switch, taken to be on.
    static FleechLead LeadFleeches(const NavGraph& nav, const World& world, s32 from, s32 assume);
    // The frames an edge takes a Fleech (-1: it cannot take it, or a barrier on it is shut), and Abe at a run
    static s32 FleechFrames(const NavGraph& nav, const World& world, const NavEdge& e, s32 assume = -1);
    static s32 RunFrames(const NavGraph& nav, const NavEdge& e);
    // The frames at least each cell is from a Fleech that makes for the cells in zone (100000: it cannot get there)
    // (away: the frames it needs from there to each cell instead)
    static std::vector<s32> FleechTimes(const NavGraph& nav, const World& world, const std::vector<s32>& zone, s32 assume = -1, bool away = false);
    // The cells a Fleech can lick him from while he is on the cell at: its floor within three cells (and one more)
    static std::vector<s32> FleechReach(const NavGraph& nav, s32 at);
    // The switches that have to be on before a lever is pulled, where the order matters (Fleeches: see the .cpp)
    static std::vector<s32> PulledFirst(const NavGraph& nav, const World& world, const Entity& lever);
    static s32 UseNode(const NavGraph& nav, const Entity& entity, bool* faceLeft, s32 firstSide = -1);
    // AO, saving them: whether a cell is where a greeting is made from: the top of a hoist up from a hang under it, the hoist down from it ending
    // there too. He waits hung there, unseen, and picks the moment (GreetOffTask); from a floor cell he stood in the open, in the Sligs' sight.
    static bool GreetFromAHang(const NavGraph& nav, s32 cell);
    // AO: the cell is the first one past the gap between two cameras (a walk of more than three cells comes into it): not one
    // to stop in, a step back to it goes back over the gap
    static bool AoGapCell(const NavGraph& nav, s32 node);
    // AO: the cell in the trigger zone (an invisible switch of Slog kennels of more than one Slog on its floor) a Slig taken over
    // at the cell from walks to, between those kennels, by SligWays with the hazards on the way that can be cleared let through
    // (clears: their clear switches, not on yet); kennels: every kennel (World::mSlogSpawners index) whose zone takes that cell in.
    // -1: none.
    // (certain: set when the cell is one a Slig stands in with every kennel's Slog needing more frames to leap at it than it takes to shoot them,
    // AoKennelSpare; with more than one kennel only, by the Slogs' own spawn points (World::mSlogSpawnAt). Else the cell is the middle one.)
    static s32 AoKennelZoneWalk(const NavGraph& nav, const World& world, s32 from, const NavFeature& zone, std::vector<s32>* clears, std::vector<std::size_t>* kennels, bool* certain = nullptr);
    // AO: the frames from the first frame of a kennel's Slog until it can leap at a host that stands dx px ahead of where it comes out (behind it if
    // negative; half: at half scale). Slog.cpp's run and stop-running tables, the leap only at run frames 4 and 7, and only if the brain asked for it at that
    // frame: it faces the host and is within 3 cells. A Slog that has run past its host stops (13 frames, 53 px), turns and runs back: 23 frames in all
    // for one let out up to 20 px behind it. -1: never.
    static s32 AoSlogLeapFrames(s32 dx, bool half);
    // AO: the frames to spare a Slig standing at hostX facing left or right has against the Slog of every kennel (World::mSlogSpawnAt): the leap of the
    // Slog less the 12 frames a single shot takes from the press to the Slog's death, and with the Slig never turning, a Slog that comes out behind it is
    // shot only when it has run past it: its cell is then less than 20 px (scaled) in front of the kennel's spawn point, else it leaps from behind. The least over
    // the kennels (-1000 where one of them can't be met).
    static s32 AoKennelSpare(const World& world, const std::vector<std::size_t>& kennels, s32 hostX, bool faceLeft);
    // AO: the Slig at hostX is stood where it faces one way for all of the kennels and shoots whatever they let out as it is seen, without turning: faceLeft
    // is the way, only with two kennels or more and a spare of more than 0 frames
    static bool AoKennelFixedFacing(const World& world, const std::vector<s32>& kennels, s32 hostX, bool* faceLeft);
    // AO: the edge is the fall through a self-closing trap door (one that shuts itself again 20 frames on, TrapDoor.cpp): no way
    // for a Mudokon led to its portal while another is left, as the door can't be held open for it (RescueTask)
    static bool AoTimedTrapFall(const NavGraph& nav, const NavEdge& e);
    // AO: how deep a Slig that falls through the trap door (feature index door) comes down, the floor under it (100000: none,
    // a death drop). Deeper than 180 it dies of it (AO Slig::Motion_7_Falling's landing); not, it lands alive and shoots.
    static s32 AoTrapDropDepth(const NavGraph& nav, s32 door);
    // AO, saving them: the Sligs a lever drops alive through a self-closing trap door of its switch onto the floor of the cell
    // use (where a Slig taken over pulls it from), each the way Drop Slig takes them; door: that trap door's feature index
    static std::vector<u32> AoLeverDropsAlive(const NavGraph& nav, const World& world, const Entity& lever, s32 use, s32* door);
    // The switch of the lever a ring Mudokon (EntityKind::eRingMud) pulls for him, or 0
    static s32 RingMudLever(const World& world, const Entity& mud);
    // Whether a Mudokon at x, y is where the drill would get it once it is going
    static bool UnderDrill(const Entity& drill, const Entity& mud, s32 x, s32 y)
    {
        return mud.mHalf == drill.mHalf && x >= drill.mX1 - 20 && x <= drill.mX2 + 20 && y >= drill.mY1 && y - (mud.mHalf ? 30 : 60) <= drill.mY2;
    }
    // The floor (its line) an awake Slig of the map walks that the cell is on (one not gone, not asleep, not a
    // spawner's), or -1
    static s32 SligBeat(const NavGraph& nav, const World& world, s32 node);
    // What a crossing onto such a floor from off it (or from another's) costs more than its move: a way that
    // keeps off it is taken where there is one about as short
    static const s32 kSligBeatCost = 400;
    // AO, saving them: the price of a drop onto the floor of a Slog that is after him (what the base paid there: 1 to 2 deaths)
    static constexpr s32 kChasedSlogDropCost = 3000;
    // What a way down in front of a Slig that faces it (LandsBySlig) costs more with the Slig alive: more than a Slig taken
    // over and burst, so that that is done where it can be, and the way is still there where it can't
    static const s32 kFacingLandCost = 700;
    // AO: coming down where it wakes a Slig asleep there (SleeperWokenLanding), with it alive: there may be no other way
    static const s32 kSleeperWokenCost = 3000;
    // AO: onto the stretch of a pair of Sligs awake with them alive (GameView's MarkAoSligPairs): there may be no other way
    static const s32 kSligPairWalkCost = 3000;
    // Whether the cell at (x, y) is on a floor a Slig that is awake watches, with no shadow on that floor on its
    // screen to go by: there he is shot wherever he stands, so it is a place to be only unseen. (A Slig sees who
    // is on its floor and its screen.) Only in a path where the power to go unseen is to be had: elsewhere such a
    // floor is crossed behind the Sligs' backs, as it always was.
    // watchers: the Sligs (entities) that watch it are added. anon: set when one of them is not one of the map's.
    static bool SligWatched(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, std::vector<u32>* watchers = nullptr, bool* anon = nullptr);
    // The way a Slig that Abe has taken over gets from a cell to one of the cells goal says yes to, as edges: it
    // walks (not under a low ceiling), walks off the end of a floor, rides a lift and takes a teleporter, whose
    // lever it pulls itself. It can't jump, climb, crouch, or take a well or a door. Empty with no way, or when
    // it is there.
    // gates: what has to be open on the way (planning: every gate counts as one that can be opened).
    // world: with it and no gates, only what is open now is gone through.
    static std::vector<s32> SligWay(const NavGraph& nav, s32 from, const std::function<bool(s32)>& goal, std::vector<Goap::Fact>* gates, const World* world);
    // The cell a Slig (or one a spawner makes) is on where the map puts it: the floor under it. -1 if none.
    static s32 SligNode(const NavGraph& nav, const Entity& slig);
    // AO: the cells a Slig taken over walks by from cell from for a take-over with a lever to pull (st.mOther, and on to
    // st.mLever2): to the cell it pulls the first from, and on to the second's. False with no lever, or no way to it.
    static bool LeverWalkOfSlig(const NavGraph& nav, const World& world, const DomainStep& st, s32 from, std::vector<s32>& cells);
    // (AE, saving them, the Brewery's Zulag 10) The Sligs of the map, of that scale, on a floor that a Mudokon still to be
    // saved is on (onLine >= 0: that floor only), whose beat goes over more than one screen: "kill the Slig up there (be
    // sure to yell 'Look out!' if he's around Mudokons when you shoot him)". It walks off the screen he would chant at it
    // from, and runs from the chant: taken over on some of its passes only.
    static std::vector<u32> SligsByMudokons(const NavGraph& nav, const World& world, bool half, s32 onLine = -1);
    // A lever that makes a Slig level with him on its screen, on a floor of its own that a hoist goes up to: the
    // foot of that hoist and the Slig, or -1 (StepKind::eSligCall)
    static s32 SligCallLedge(const NavGraph& nav, const World& world, const Entity& lever, u32* slig);
    // A Greeter by a portal that a Mudokon's rescue doesn't wait for: on another screen than the portal's and not
    // between the Mudokon and the portal (the Brewery's path 18)
    static bool GreeterOffTheWay(s32 greeterX, s32 mudX, s32 portalX, bool portalScreen);
    // A Greeter inside a laughing gas's box (the Brewery's path 18: the lever that gasses waits for it to be dead)
    static bool GreeterInGas(s32 x, s32 y, s32 gasX1, s32 gasX2, s32 gasY1, s32 gasY2);
    // The cells a Slig can say a Slig lock's code from
    static bool AtSligLock(const NavGraph& nav, const Entity& lock, s32 node);
    // With an orb on the screen of the lever that calls the Slig for a lock: where to take it over from instead.
    // Out of a well of the Slig's floor on the lock's screen, on another level there, with no orb on that screen
    // (the Slig comes after him to the well). With one on the lock's screen too, a ledge over the end of the
    // Slig's floor on the next screen instead. Or -1.
    static s32 SligLockPerch(const NavGraph& nav, const World& world, const Entity& lock, const Entity& slig);
    // The Sligs (entities) a Slig on the cells of a way walks into: those on the same stretches of floor, with
    // no gate or wall between
    static std::vector<u32> SligsMet(const NavGraph& nav, const World& world, s32 from, const std::vector<s32>& way, u32 self);
    // AO: a Slig that a taken-over one walks past and does not shoot: one that doesn't shoot a Slig taken over, at x,y on
    // the screen of a claw whose alarm lets Sligs out (a shot there sets it off)
    static bool WalkedPast(const NavGraph& nav, const World& world, const Entity& slig, s32 x, s32 y);
    // AO: x,y is on the screen of a claw whose alarm lets Sligs out: a shot there sets it off
    static bool OnAlarmCam(const NavGraph& nav, const World& world, s32 x, s32 y);
    // AO: the switch of a claw's alarm that is on now and lets out Slig spawners of the screen cam as he comes onto it
    // (SligSpawner::VUpdate makes its Slig on the frame its screen loads with the switch on), or 0. The claw's alarm sets
    // it off again when it ends (Alarm's destructor), 30 + its duration frames after the shot (*frames, when given).
    static s32 AlarmLetsOut(const NavGraph& nav, const World& world, s32 cam, s32* frames = nullptr);
    // The box a flying Slig's track is in: the track lines joined end to end that go by (fx, fy), where the map puts it.
    // ends: the two ends of that track. False with no track there.
    // (join: how far apart the ends of two stretches may be and still be one track)
    static bool FlierTrack(const NavInput& in, s32 fx, s32 fy, s32& x1, s32& y1, s32& x2, s32& y2, std::vector<std::pair<s32, s32>>* ends = nullptr, std::vector<NavLine>* lines = nullptr, s32 join = 2);
    // A flying Slig whose track is more than a screen from him and from the cell of the next thing he has to do
    // (null: nothing): no threat. False where its track isn't found.
    static bool FlierFar(const NavInput& in, const FlierAt& flier, s32 abeX, s32 abeY, const NavNode* next);
    // AE: that cell is under a thing that falls again sooner than he is through under it at a walk (its box and
    // his, at a cell's width in 9 frames): no walk goes into it, it is hopped or run under
    static bool TooFastToWalk(const NavGraph& nav, const World& world, const NavNode& cell);
    // No way to take with such things about: one that is not a walk and ends in such a cell (he stands there
    // longer than it gives him), or a jump over two of them at once (gone at the smash of the one he is under the other at its turn)
    static bool FallersBar(const NavGraph& nav, const World& world, const NavEdge& e);
    // The wheels a switch logic entity needs turned at once and the nearest Mudokons that can walk to them. False
    // if it isn't that kind of logic or there aren't enough Mudokons. pre gets what the action needs.
    // Where a rock could be thrown from at something on the floor at (x, y), likeliest first. Nothing is worked
    // out about how a rock flies: these are the places worth a try, and the bot keeps what it finds
    // world: to leave out the cells a drill that runs comes by (without it, the cells of any drill)
    // A bone thrown from a cell so that it first comes down on the stretch x1..x2 of the floor at floorY, with room
    // to skip on: the throw (twice its kind, and one more for to the left), the frames it is in the air, and where
    // it comes down. The soonest of the throws there are; false if none.
    // otherScreen: down on a screen that is not the one he throws from is as good (for Slogs that wait behind
    // something and find the bone when he comes onto their screen)
    static bool BoneThrow(const NavGraph& nav, s32 node, s32 x1, s32 x2, s32 floorY, u32& aim, s32& frames, s32* downX = nullptr, const std::function<bool(s32 downX)>& wanted = nullptr, bool otherScreen = false, const World* world = nullptr);
    // A slam door (a solid barrier of a switch) shut across the floor at floorY between x1 and x2: what is on one side
    // can't get to the other
    static bool ShutBetween(const NavGraph& nav, const World& world, s32 x1, s32 x2, s32 floorY, bool half);
    // Whether a Slog can come to x on its floor (or its way is shut by a slam door): the one fact the bone throws, the stretches and the sacks ask
    static bool SlogCanGetTo(const NavGraph& nav, const World& world, const SlogAt& slog, s32 x, bool half);
    // Whether a plan leaves him where nothing known takes him back to where he set off from, nor out of the path.
    // By the planner's estimate, which leaves out what is used up and what is undone: no way by that is no way at all.
    // ... nor to anything else still to be tried (others): there, trying goes on, and what it changes may be the way.
    static bool Strands(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<Goap::Fact>& others);
    // Whether a plan leaves one of the other goals (others), which has a plan from start, with no way by the planner's estimate after
    // it, not reached by it, and with a way again once the switches it sets are put back: a door its own rescue shuts across the way
    // back to them.
    // AO, saving them: where a plan made by a guess (World::mFarGuess, guessActions) goes by actions there are in this domain too (the same
    // name, needs and gives) before the first that is only in the guess: the region it is in then, as a goal ({} where that is none
    // of its steps, or all of them)
    static std::vector<Goap::Fact> GuessedWay(const Goap::State& start, const Goap::Plan& guessed, const std::vector<Goap::Action>& guessActions, const std::vector<Goap::Action>& actions);
    // (reach: the actions the others are got to by, for saves planned only by a guess (Bot's guessed plans); null: actions)
    // The actions with those of a grenade errand to another path (eGrenadeFetch) made unusable: for what a plan may not count on
    static std::vector<Goap::Action> WithoutGrenadeFetches(const std::vector<Goap::Action>& actions, const std::vector<DomainStep>& steps);
    // StrandsSaves with the others reached by the actions without the grenade errands (what Bot asks for the save goals)
    static bool StrandsSavesWithoutErrands(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<DomainStep>& steps,
                                           const std::vector<std::vector<Goap::Fact>>& others);
    static bool StrandsSaves(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<std::vector<Goap::Fact>>& others,
                             const std::vector<Goap::Action>* reach = nullptr);
    // Whether a plan leaves one of the other goals (others) with no way by the planner's estimate after it, not reached by it, where
    // that goal is at hand from start: one action whose needs start has gives it. By a switch or by a way that is one way only: a
    // save that is one step now is not walked away from for good.
    static bool LeavesAtHand(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<std::vector<Goap::Fact>>& others);
    // AE, saving them, the Brewery: the stretches no Slog starts on (World::mSlogFloors) of a floor with no slam door, with
    // the awake Slogs of the screen next to them on that floor, that come along onto them after him: {stretch's switch,
    // those Slogs}
    static std::vector<std::pair<s32, std::vector<u32>>> SlogsFollowOnto(const NavGraph& nav, const World& world);
    static std::vector<ThrowSpot> ThrowSpots(const NavGraph& nav, s32 x, s32 y, bool half, const World* world = nullptr);
    // A Mudokon that pulls the lever by it in anger, and has not been told sorry
    static bool AngryWorker(const Entity& mud);
    // AE: another Mudokon stood where this one is (its floor, its scale, under half a cell off): Abe's slap lands on the
    // first Mudokon in the cell ahead of him (Abe::Motion_62_Punch, FindObjectOfType), which need not be this one
    static bool SlapLandsOnAnother(const World& world, const Entity& mud);
    // AE: a switch that an invisible switch toggles over and over while he is in its zone (the zone sets it going again
    // as soon as it has fired: InvisibleSwitch::VUpdate), with trap doors of that switch in it: they open and shut by turns
    // as long as he is on that screen. (x, y): where he is, or the cell in question. Necrum's path 5, secret 12: the zone
    // of sw22 over the whole of camera 12 and its three trap doors, "roll to the UXB, deactivate it, and roll forward
    // before the trapdoor drops away".
    // (AE save_all, the Brewery: and electric walls of that switch in the zone, on and off by turns while he or what he
    // flies is in it. Zulag 2's zone of switch 8 over 1486..1891 by 1034..1293 and its two walls at 1637 and 1712, one on
    // while the other is off.)
    static bool ZoneCycled(const NavGraph& nav, s32 sw, s32 x, s32 y);
    static bool ZoneCycled(const NavInput& in, s32 sw, s32 x, s32 y);
    // The gates a flying Slig's way is kept from (FartFlight::Gates), but for such walls: it waits for them to go off
    // (FlierBombTask). Zulag 2: "fly past the lower electric gate and go down to pull a lever".
    static std::vector<NavLine> FlierGates(const NavInput& in, bool half, const World* world, std::vector<s32>* which = nullptr);
    // AE save_all: a sick Mudokon while he has no healing power (World::CantCure): it is left out of every plan
    static bool SickForNow(const NavGraph& nav, const World& world, const Entity& mud);
    // ledDown (AE save_all): blind Mudokons with no way to the wheels as they stand, and the cell of their portal's floor they
    // would stand at once led down there (Key::LedDown): one of the team from there, with that as a precondition
    static bool PlanTogether(const NavGraph& nav, const World& world, const Entity& logic, Team& team, std::vector<Goap::Fact>& pre, const std::map<u32, s32>* ledDown = nullptr);
    // AE: wheels together on a floor Abe can't get to (none of their cells is in reach from abeNode), worked from the
    // floor under it on their screen, with Mudokons on their floor or dropped onto it (Team::mBelow). The Mines' path
    // 7: "pull the lever once as they near the fence, then again once they're over the trapdoor. ... Repeat this
    // twice more, then jump into the well. Now, move the Mudokons in front of the three wheels"
    static bool PlanFromBelow(const NavGraph& nav, const World& world, const Entity& logic, s32 abeNode, Team& team, std::vector<Goap::Fact>& pre);
    // Where a Mudokon is: where it was last seen once it has been about (a Mudokon off its screen is not about, and
    // one that has been moved is not at its TLV any more), else at its TLV
    static void MudAt(const Entity& mud, s32& x, s32& y);
    // Weighs a detour into a path: entryNode is where Abe comes in, leadsOn says which of its exits are a way on
    static SideTrip WeighSideTrip(const NavGraph& nav, const World& world, s32 entryNode, const std::function<bool(const NavFeature&)>& leadsOn);
    std::string Text() const;
    // Why a goal has no plan, as far as the regions tell: what is in reach of Abe as things stand, and which
    // barriers on the edge of that have a switch nothing reachable sets
    std::string Frontier() const;
    // The switch facts (real and the bot's own, not Mudokons) those barriers on the edge of his reach need and don't have
    std::vector<Goap::Fact> FrontierSwitches() const;
    // The switch and Mudokon facts that aren't true now but something in reach could make true
    std::vector<Goap::Fact> Reachable() const;
    // The regions (as kRegion values) that can be got to from the start, by whatever it takes
    std::vector<s32> ReachableRegions() const;
};

} // namespace BotAe
