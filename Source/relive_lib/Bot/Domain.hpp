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

namespace Bot {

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
// AE save_all, the Brewery's path 3: the stretch of Slogs of the bottom floor (Domain::PenSlogs, by its place in that list)
// has had a flying Slig burst over it
inline u32 PenSlogs(s32 stretch)
{
    return 9500000 + static_cast<u32>(stretch);
}
// He has drunk a Brew: his next fart is one that goes off
static const u32 kBrew = 9;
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
// A Mudokon that works a lever in anger (the drills of the brewery's third Zulag) has been told sorry
inline u32 Calm(u32 entityId)
{
    return 6000000 + entityId;
}
inline u32 LiftAt(s32 stop)
{
    return 7000000 + static_cast<u32>(stop);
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
    // Where in a Slig entity's mInputs GameView keeps its panic timeout, and whether it shoots a possessed Slig (1)
    static constexpr s32 kSligPanicTimeout = 8;
    static constexpr s32 kSligShootsPossessed = 9;
    // How much dearer the single rescue of one of a Shrykull portal's group is (it loses the power)
    static constexpr s32 kShrykullSingleDearer = 5000;
    // What leading one of a Shrykull portal's group to wait by it costs (the rest of its rescue's cost is the group rescue's)
    static constexpr s32 kShrykullGatherCost = 10;
    // What fetching a ring from the next path costs (eRingFetch)
    static constexpr s32 kRingFetchCost = 1500;
    // What fetching grenades costs for each path away the boom machine is (eGrenadeFetch): a long errand, only for what nothing
    // in the path does
    static constexpr s32 kGrenadeFetchCost = 2500;
    static bool AtScreenEdge(s32 x, s32 fromX, s32 camW)
    {
        if (x / camW == fromX / camW)
        {
            return false;
        }
        const s32 in = x % camW;
        return fromX < x ? in < 16 : in >= camW - 16;
    }
    static constexpr s32 kPensLeft = 850;
    static constexpr s32 kPensRight = 2150;
    static constexpr u32 kSlogTarget = 0xFFFF0000u;
    static constexpr s32 kNearPullLeft = 22;
    static constexpr s32 kNearPullRight = 20;
    static constexpr s32 kNearRunIn = 15;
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
    // AO, saving them: the spawner at i (not one that comes out chasing) is not out yet and the zone of an invisible switch sets
    // its switch: a character walked into the zone lets its Slig out
    static bool ZoneLetsOut(const NavInput& in, const World& world, std::size_t i);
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
    // AO, a grenade thrown at a Slig from off its screen (GrenadeShot::mOffScreen): the edge he goes in after it by from the cell
    // cur (a walk in from it or a cell or two along, or a fall from the screen over it that does not come down in the blast at
    // landX), -1: none (GrenadeSligTask)
    static s32 WayOntoScreen(const NavGraph& nav, s32 cur, s32 sligCam, bool half, s32 landX = -1);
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
    static std::vector<SlogMine> SlogMines(const World& world);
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
    // The open floor in front of a Slig that shoots from the background and keeps to where it is (Slig::Brain_Idle:
    // what it faces on its screen, out of cover, is shot at its z_shoot_delay and the aim after), where that is too
    // wide to run across on foot before it shoots: on its screen, from x1 to x2
    struct ZSight final
    {
        s32 mCam = 0;
        s32 mX1 = 0;
        s32 mX2 = 0;
    };
    // The x a follower that steps off the end of its floor by the edge (AoFollowerStepsOff) lands at, or kNoLanding: it falls on
    // at its walk, so further out than Abe's own fall of the edge lands
    static constexpr s32 kNoLanding = -1000000;
    // How far off a mine's or UXB's middle a follower's landing sets it off (full scale; half at half scale)
    static constexpr s32 kLandOnBomb = 14;
    // What a way of a follower that steps off onto a live bomb costs more: another way, when there is one
    static constexpr s32 kLandOnBombCost = 5000;
    static constexpr s32 kWayDetourSlack = 200;
    // A way that stays near: no portal on it, and no more than kNearWayEdges edges
    static constexpr s32 kNearWayEdges = 24;
    static constexpr s32 kNoParkX = -100000;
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
    // How far along its floor on the mine's side a Slog that is lured is kept off: past that, the end of its floor
    // the word is said from
    static const s32 kSlogMineKeepOff = 150;
    // How far along the floors a mine is still taken to be on its way
    static const s32 kSlogMineReach = 1500;
    // How near a sentry (AO's SlingMudokon) shoots him once it is angry, which coming at it makes it: four cells
    // (SpawnBrain's PrepareToShoot). The password is said from a cell or more past that.
    static const s32 kSentryReach = 100;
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
    // How near where a grenade goes off a Slig is sure to be in its blast (the blast is 60 to each side and a
    // Slig 24), and how far from it a cell has to be to throw from (ThrowArc::kGrenadeKillX)
    static const s32 kGrenadeSure = 60;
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

    static Domain Build(const NavGraph& nav, const World& world, s32 abeNode, const std::function<bool(s32 edge)>& edgeUsable, bool kills = false, bool saves = false);
    // Build's working (Domain.cpp)
    struct Builder;
    static const Entity* DrillAt(const NavGraph& nav, const World& world, s32 node, bool high);
    // Whether a wall stands on the floor at y between x1 and x2
    static bool WallBetween(const NavGraph& nav, s32 x1, s32 x2, s32 y, bool half);
    // SligAt::FramesUntilSees with the ways measured along its floor (NavGraph::AlongX): in AO a beat over a screen's edge
    // is 624 shorter a screen than its ends' x apart, and a Slig coming back over it is that much sooner on his screen
    static s32 FramesUntilSees(const NavGraph& nav, const SligAt& slig, s32 x, s32 camX1, s32 camX2);
    static constexpr s32 kLandsByDovesCost = 20000;
    static s32 ParamiteFloor(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 tolerance = 8);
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
    // The box a flying Slig's track is in: the track lines joined end to end that go by (fx, fy), where the map puts it.
    // ends: the two ends of that track. False with no track there.
    // (join: how far apart the ends of two stretches may be and still be one track)
    static bool FlierTrack(const NavInput& in, s32 fx, s32 fy, s32& x1, s32& y1, s32& x2, s32& y2, std::vector<std::pair<s32, s32>>* ends = nullptr, std::vector<NavLine>* lines = nullptr, s32 join = 2);
    // StrandsSaves with the others reached by the actions without the grenade errands (what Bot asks for the save goals)
    static bool StrandsSavesWithoutErrands(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<DomainStep>& steps,
                                           const std::vector<std::vector<Goap::Fact>>& others);
    static bool StrandsSaves(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<std::vector<Goap::Fact>>& others,
                             const std::vector<Goap::Action>* reach = nullptr);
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
    // Where a Mudokon is: where it was last seen once it has been about (a Mudokon off its screen is not about, and
    // one that has been moved is not at its TLV any more), else at its TLV
    static void MudAt(const Entity& mud, s32& x, s32& y);
    std::string Text() const;
};

} // namespace Bot
