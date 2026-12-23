#pragma once

#include "../Types.hpp"
#include <string>
#include "LevelGraph.hpp"
#include "NavGraph.hpp"
#include "World.hpp"

namespace relive
{
struct Path_SlogSpawner;
}
class BaseMap;
class BaseAliveGameObject;
class BinaryPath;

namespace BotAe {

// Pad buttons, the same bits as InputCommands (checked in GameView.cpp), so the game neutral parts of the bot need
// none of the games' headers
namespace Btn {
enum : u32
{
    eUp = 1u << 0,
    eDown = 1u << 1,
    eLeft = 1u << 2,
    eRight = 1u << 3,
    eRun = 1u << 4,
    eAction = 1u << 5,
    eSneak = 1u << 6,
    eThrow = 1u << 7,
    eHop = 1u << 8,
    eFartOrRoll = 1u << 9,
    eSpeak1 = 1u << 10,
    eSpeak2 = 1u << 11,
    eSpeak3 = 1u << 12,
    eSpeak4 = 1u << 13,
    eSpeak5 = 1u << 14,
    eSpeak6 = 1u << 15,
    eSpeak7 = 1u << 16,
    eSpeak8 = 1u << 17,
    eChant = 1u << 18,
    eConfirm = 1u << 20,
};
} // namespace Btn

// What Abe is going into or through by his motion (observed, both games' motions map to these): what an up, a down or an
// action press is seen to have done
enum class Through : u8
{
    eNone,
    eDoor,
    eWell,
    eHoist,  // up to or down from a ledge, hanging, or a pull ring
    eLift,   // onto a lift's rope, or riding it
    eLever,
    eWheel,
    ePickUp,
    eThrow,
    eMineCar,
    eMachine,   // a boom machine or a Brew machine
    eHandStone,
    eMount,     // onto or off AO's Elum
    eSlap,      // a slap at a UXB or a timed mine (AO: arms or disarms it)
};


// What Abe is doing, as far as steering him needs to know. Both games' motions map to these.
enum class Move : u8
{
    eIdle,     // standing still, takes any input
    eCrouch,   // crouched and still
    eHang,     // hanging from a ledge: up climbs, down drops
    eLiftIdle, // holding a lift's rope
    eTurn,
    eWalk,
    eRun,
    eSneak,
    eRoll,
    eAir,  // hopping, jumping or falling
    eDead, // dying or dead
    eBusy, // anything else that has to play out (landing, speaking, a lever, a door, a well...)
};

const char* MoveName(Move move);

struct AbeState final
{
    bool mValid = false;
    // World pixels, and the same in 16.16 fixed point
    s32 mX = 0;
    s32 mY = 0;
    s32 mXFp = 0;
    s32 mYFp = 0;
    s32 mVelXFp = 0;
    s32 mVelYFp = 0;
    bool mFacingLeft = false;
    bool mHalfScale = false;
    Move mMove = Move::eBusy;
    // The game's own motion number and animation frame
    s16 mMotion = 0;
    s16 mAnimFrame = 0;
    bool mOnGround = false;
    // The top of what can be hit of him now (his bounding rectangle)
    s32 mTop = 0;
    // and the rest of it
    s32 mBoxX1 = 0;
    s32 mBoxX2 = 0;
    s32 mBoxBottom = 0;
    s32 mHealthFp = 0;
    s32 mLevel = 0;
    s32 mPath = 0;
    s32 mCamera = 0;
    u32 mFrame = 0;
    // A camera change, a door's fade or a movie is under way: nothing to steer
    bool mTransition = false;
    // He rides a beast (AO's Elum): the pad steers it, his place and move are its, and he does nothing on foot
    bool mRiding = false;
    // What his motion takes him into or through (observed)
    Through mThrough = Through::eNone;
    // He chants (both games' chant motion and its end, or turns into the Shrykull by it; observed, as a chant held may not start one)
    bool mChanting = false;

    // Twice the width of a grid cell in pixels (cells are 12.5 pixels at half scale)
    s32 Grid2() const
    {
        return mHalfScale ? 25 : 50;
    }

    bool Settled() const
    {
        return mMove == Move::eIdle || mMove == Move::eCrouch || mMove == Move::eHang || mMove == Move::eLiftIdle;
    }
};

// Reads the game. The only part of the bot that knows the two games' classes.
class GameView final
{
public:
    static AbeState ReadAbe(BaseMap& map);
    static Move ClassifyMotion(bool isAe, s16 motion);
    // Whether that is his chant motion or its end (or the Shrykull's coming and going)
    static bool ChantMotion(bool isAe, s16 motion);
    // What that motion of his goes into or through
    static Through ThroughOf(bool isAe, s16 motion);
    // A word of the game's GameSpeak buffer (AO's or AE's GameSpeakEvents, as a number) as a Word
    static Word WordOf(bool isAe, s32 event);
    // What a live Mudokon with that motion is doing
    static MudDoing MudAct(bool isAe, s32 motion);
    static std::string LevelName(s32 level);
    // What the nav graph is built from: a path's floors and walls and the TLVs that change where Abe can go.
    // level and pathId are the path's own, to tell a door within it from one that leaves it.
    static NavInput BuildNavInput(BinaryPath& path, s32 level, s32 pathId);
    // The same for the path the game is in (saves: for a run that saves Mudokons, NavInput::mSaves)
    static NavInput BuildNavInput(BaseMap& map, bool saves = false);
    // Every path of the level the game is in
    // saves (AE, saving them): an express well counts only the ways out it really has (NavGraph::WellLeadsOut)
    static std::vector<PathSummary> ReadLevel(BaseMap& map, bool saves = false);
    // What one feature adds to a path's summary: its way out and what it wants
    static void SummaryExits(const NavFeature& f, bool saves, PathSummary& summary);
    // Another path of the level, as its data has it (nothing of it is about until Abe is there): for weighing
    // whether it is worth going to. False if it isn't loaded.
    static bool ReadPath(BaseMap& map, s32 pathId, NavInput& input, World& world);
    // The entities of the current path (made again if the path has changed) as they are now
    static void ReadWorld(BaseMap& map, World& world);
    // The frames a trap door that shuts by itself stays open once its opening animation is done: its TLV's stay-open
    // time in AE, and always 20 in AO, whatever its TLV says (TrapDoor's constructor)
    // AO: where a kennel makes its Slog, which way it comes out facing, and at what scale: {x, 1 if left, 1 if half}
    static std::array<s32, 3> KennelSpawn(const relive::Path_SlogSpawner& tlv);
    static s32 TrapDoorOpenFrames(bool isAe, s32 tlvStayOpen);
    // AO: a Slig's TLV left marked made (created and destroyed both set) with no Slig object of it about is gone for this
    // visit. Its Slig died and its destructor marked another TLV: it looks its own up by its top left corner, and the
    // first Slig TLV whose box holds that point is taken (two Sligs' boxes that touch). Neither the camera's load nor a
    // bound makes it again, as both want its flags clear.
    static bool AoSligTlvSpent(bool created, bool destroyed, bool objectAbout);
    // AO: a Slig spawner whose Slig starts out after him (Slig::Brain_StartChasing), its switch on: its Slig is made as he comes
    // onto its screen, waits out of sight and runs at him on its floor, shooting. That floor of its screen is not come onto
    // along it from another screen on its side until the Slig is dead or the switch is off (FeatureKind::eDanger, mA 4, its
    // World::ChaseSpawnSwitch); down or up onto it from another floor of the screen, as he is there when it comes, is left be.
    static void MarkChaseSpawnEntries(NavInput& in, const World& world);

private:
    // What the pieces of ReadWorld share: the game being read, and what a piece makes for the ones after it
    struct Reading final
    {
        BaseMap& mMap;
        World& mWorld;
        BinaryPath* mPath;
        bool mGameIsAe;
        // the Slurgs of the read before (made by ForgetWhatTheLastReadHadOfTheCreatures, read by ReadAeSlurg)
        std::vector<SlurgAt> mSlurgsBefore;
    };

    // pieces of ReadWorld (written by cut_world.py from cut_world_table.py)
    // TheMapAndTheStory: the path the game is in, and the things the story has changed in it
    // When the game is in a path the bot has not seen yet: makes the path's entities, and marks on the floors the
    // Sligs, Slogs, Paramites, bees and flying Sligs that change where Abe can go.
    static void MakeTheEntitiesOfANewPath(Reading& reading);
    // Copies the game's 256 switches.
    static void ReadTheSwitches(Reading& reading);
    // Who the pad drives now (Abe, a Slig, a Glukkon...), and the words of GameSpeak said since the last read.
    static void ReadWhoThePadDrivesAndWhatWasSaid(Reading& reading);
    // Whether this is the game's last path, how often a Scrab turns, which doors are shut for good, and the FeeCo
    // Depot's walls as the story will leave them.
    static void ReadWhatTheStoryHasDoneToTheDoorsAndWalls(Reading& reading);
    // How many Mudokons are saved and killed so far, and whether the death gas is running.
    static void ReadHowManyAreSavedAndKilled(Reading& reading);
    // Which sleeping Slogs and Slog spawners the map says are used up.
    static void ReadWhichSlogsAreGoneForGood(Reading& reading);
    // For each entity of the path: whether the map says it is gone for good, and no live thing is matched to it yet.
    static void ReadWhichPlacesOfThePathAreGone(Reading& reading);
    // Lifts: the lifts
    // Where each lift is now, and remembers where it has been seen.
    static void ReadTheLiftsThatAreAbout(Reading& reading);
    // A lift that is not about (its screen is not loaded) is where the map says it stands: remembers that.
    static void ReadTheLiftsThatAreNotAboutNow(Reading& reading);
    // Sligs: the Sligs
    // AE: what one Slig does, from its beat to what it hears.
    static void ReadAeSlig(Reading& reading, BaseAliveGameObject* pObj, SligAt& slig, s16 motion);
    // AO: what one Slig does, from its beat to whether it is the game's ender.
    static void ReadAoSlig(Reading& reading, BaseAliveGameObject* pObj, SligAt& slig, bool& disappears);
    // Every Slig that is about: where it is, what it is doing and its beat; and which Slig of the map each one is. A
    // dead one is gone from the map.
    static void ReadTheSligs(Reading& reading);
    // AO: a Slig the map marks as made but with none of its kind about is dead, and gone.
    static void ReadAoSligsWhoseMarkSaysTheyAreGone(Reading& reading);
    // AbeAndHisPowers: the powers and gifts Abe has now
    // AE: whether Abe has the Brew's fart, and where the one he let go is flying.
    static void ReadAeEvilFart(Reading& reading);
    // Whether Abe can turn invisible, can chant to the Shrykull, can heal, is invisible now, and how long it lasts.
    static void ReadAbesPowers(Reading& reading);
    // AoBatsAndBalls: AO: the bats and the balls that fly or roll
    // Forgets the Scrabs of the last read (they are read below), and where each bat of AO is.
    static void ReadAoBats(Reading& reading);
    // AO: from what each bat did a round ago, the round it flies, to say where it will be.
    static void ReadTheRoundEachAoBatFlies(Reading& reading);
    // AO: where each of the glowing balls that hunt is.
    static void ReadAoZBalls(Reading& reading);
    // AeCreaturesAndMachines: AE: the Glukkons, brew machines, security orbs and crawling Sligs
    // Clears what the last read had of the Paramites, Slurgs, Fleeches, slap locks and Glukkons (and keeps the
    // Slurgs, to tell which way each goes).
    static void ForgetWhatTheLastReadHadOfTheCreatures(Reading& reading);
    // AE: where each Glukkon is and what it is doing.
    static void ReadAeGlukkons(Reading& reading);
    // AE: how many bottles each brew machine has left; with none left it is as good as gone.
    static void ReadAeBrewMachines(Reading& reading);
    // Clears the crawling Sligs and whether Abe is one.
    static void ForgetTheCrawlingSligsOfTheLastRead(Reading& reading);
    // AO: the box of the security claw as it swings.
    static void ReadAoSecurityClaws(Reading& reading);
    // AE: the box of the security orb, and where each crawling Slig is (or that Abe is one).
    static void ReadAeSecurityOrbsAndCrawlingSligs(Reading& reading);
    // AE: one Scrab.
    static void ReadAeScrab(Reading& reading, BaseAliveGameObject* pObj, const RockAt& at, u32 scrabId);
    // AE: one Paramite.
    static void ReadAeParamite(Reading& reading, BaseAliveGameObject* pObj, const RockAt& at);
    // AE: one Slurg, and which way it goes.
    static void ReadAeSlurg(Reading& reading, BaseAliveGameObject* pObj, const RockAt& at);
    // AE: one Fleech: asleep, or awake and climbing or chasing.
    static void ReadAeFleech(Reading& reading, BaseAliveGameObject* pObj, RockAt& at);
    // AE: which slap locks are still shut, and where each Scrab, Paramite, Slurg and Fleech is and what it is doing.
    static void ReadAeSlapLocksScrabsParamitesSlurgsAndFleeches(Reading& reading);
    // AoCreatures: AO: the Scrabs and Paramites
    // AO: where each Scrab is, which of the path's it is, and whether it is fighting or chasing.
    static void ReadAoScrabs(Reading& reading);
    // AO: where each Paramite is and what its brain is doing; a dead one is gone from the map.
    static void ReadAoParamites(Reading& reading);
    // PortalsAndFlyingSligs: the bird portals, and AE's flying Sligs, mine cars and Greeters
    // Which bird portals are open, and which wait for a chant (or, in AO, are not open).
    static void ReadTheBirdPortals(Reading& reading);
    // AE: the flying Slig Abe is flying, if he is.
    static void ReadTheFlyingSligAbeFlies(Reading& reading);
    // AE: where each flying Slig that nobody flies is, and what it is doing.
    static void ReadTheFlyingSligsThatHuntHim(Reading& reading);
    // AE: where each mine car is and whether Abe rides it.
    static void ReadAeMineCars(Reading& reading);
    // AE: where each Greeter is, which way it goes and whether it is after Abe.
    static void ReadAeGreeters(Reading& reading);
    // ThingsThatCanBeThrownOrFall: the rocks, bones and grenades, and the things that fall
    // Where Abe is, how many things he can throw, how many are out, and for how long.
    static void ReadWhereAbeIsAndWhatHeCanThrow(Reading& reading);
    // AO: the rocks that lie on the ground.
    static void ReadAoLooseRocks(Reading& reading);
    // Where things fall from, and where every rock, bone, meat and grenade lies or flies.
    static void ReadFallingItemsAndThrownThings(Reading& reading);
    // MinesAndLasers: the mines, locks, lasers, flying mines and drills
    // Where each UXB mine is, and whether it is green or off; and which of the map's it is.
    static void ReadTheUxbs(Reading& reading);
    // Every Slig lock is at rest until it is seen to do something.
    static void ForgetWhatTheSligLocksWereDoing(Reading& reading);
    // AE: what each Slig lock (security door) is doing: saying hi, waiting for the password...
    static void ReadAeSligLocks(Reading& reading);
    // AO: what each Slig lock is doing; it has fewer states than AE's.
    static void ReadAoSligLocks(Reading& reading);
    // Where each motion detector's beam is now.
    static void ReadTheMotionDetectorBeams(Reading& reading);
    // Where each flying mine that is moving, or about to, is.
    static void ReadTheFlyingMinesThatGo(Reading& reading);
    // AE: where each drill is in its stroke.
    static void ReadAeDrills(Reading& reading);
    // AO: where each meat saw is in its stroke.
    static void ReadAoMeatSaws(Reading& reading);
    // AO: the trap doors that take turns to open, as floors that sweep.
    static void ReadAoTrapDoorsThatTakeTurns(Reading& reading);
    // SlogsSentriesAndTheAoBeasts: the Slogs, AO's sentries and honey sacks, bees and Elum
    // Where each Slog is, whether it sleeps, wakes or chases; and the switch Abe is about to set under his feet.
    static void ReadTheSlogsAndWhatWakesThem(Reading& reading);
    // AO: where each sentry is and the words it wants said.
    static void ReadAoSentries(Reading& reading);
    // AO: which honey sacks have been knocked down.
    static void ReadAoHoneySacks(Reading& reading);
    // AO: where each swarm of bees that chases Abe is.
    static void ReadAoBeesAfterAbe(Reading& reading);
    // AO: where Elum is and what he is doing.
    static void ReadAoElum(Reading& reading);
    // The switch of Elum's bell: on while Elum is there.
    static void ReadTheBellThatBringsElum(Reading& reading);
    // MovingBombsRingsAndBells: the moving bombs, the ring and the bells
    // AO: where each moving bomb is.
    static void ReadAoMovingBombs(Reading& reading);
    // AE: where each moving bomb is.
    static void ReadAeMovingBombs(Reading& reading);
    // AO: whether the ring's power is on, and where each Mudokon that listens for a code is and the code it wants.
    static void ReadAoRingMudokonsAndTheRingsPower(Reading& reading);
    // AO: where each bell lock is and the buttons that ring its song.
    static void ReadAoChimeLocks(Reading& reading);
    // TheMudokons: the Mudokons that are about
    // AE: what one Mudokon does, from its brain to its mood.
    static void ReadAeMudokon(Reading& reading, BaseAliveGameObject* pObj, Entity* match);
    // AO: what one Mudokon does, from its brain to whether it follows Abe.
    static void ReadAoMudokon(Reading& reading, BaseAliveGameObject* pObj, Entity* match);
    // Each Mudokon that is about is matched to its place in the map (by id, or the nearest), and what it is doing is
    // read.
    static void ReadTheMudokons(Reading& reading);
    // end of the pieces of ReadWorld
};

} // namespace BotAe
