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
    // eBurstSlig: a Slig (its entity + 1) the one taken over is walked to and made to shoot first (AO, eUse: the one that
    // the Slig the lever lets out is made to shoot, Domain's SpawnedSligTakeOvers)
    u32 mTarget = 0;
    // (AO, eBlow with mOther: the switches of the other mines the throw at a group takes with it, MineGroupThrows)
    std::vector<s32> mAlso;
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
    s32 mLevel = 0;
    // The switches of the mines that lie between: the rock would set the first of them off instead, so they
    // have to be gone
    std::vector<s32> mNeeds;
    // The slam doors the rock goes through: each one's switch and the value it is open at
    std::vector<std::pair<s32, s32>> mOpen;
};



// The planning problem of one path as it stands: actions from the nav graph's regions and the world's entities
struct Domain final
{
    std::vector<Goap::Action> mActions;
    // By Action::mTag
    std::vector<DomainStep> mSteps;
    Goap::State mStart;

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
    static bool AtScreenEdge(s32 x, s32 fromX, s32 camW)
    {
        if (x / camW == fromX / camW)
        {
            return false;
        }
        const s32 in = x % camW;
        return fromX < x ? in < 16 : in >= camW - 16;
    }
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
        u32 mPortal = 0;
        std::vector<Goap::Fact> mPre;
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
        // AO, saving them: a spawner's Slig that walks no chase, which a trigger zone's switch lets out and which then stays on its
        // floor (ZoneLetsOut, or out already and seen there): thrown at from the screen over it where it walks, he staying up
        // there. The switch that lets it out while that is still off (the throw wants it on first), 0 otherwise.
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
    // The x a follower that steps off the end of its floor by the edge (AoFollowerStepsOff) lands at, or kNoLanding: it falls on
    // at its walk, so further out than Abe's own fall of the edge lands
    static constexpr s32 kNoLanding = -1000000;
    // How far along its floor on the mine's side a Slog that is lured is kept off: past that, the end of its floor
    // the word is said from
    static const s32 kSlogMineKeepOff = 150;
    // How far along the floors a mine is still taken to be on its way
    static const s32 kSlogMineReach = 1500;
    // How near a sentry (AO's SlingMudokon) shoots him once it is angry, which coming at it makes it: four cells
    // (SpawnBrain's PrepareToShoot). The password is said from a cell or more past that.
    static const s32 kSentryReach = 100;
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
    static s32 ParamiteFloor(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 tolerance = 8);
    // The floor (its line) an awake Slig of the map walks that the cell is on (one not gone, not asleep, not a
    // spawner's), or -1
    static s32 SligBeat(const NavGraph& nav, const World& world, s32 node);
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
