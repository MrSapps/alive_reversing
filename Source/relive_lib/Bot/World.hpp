#pragma once

#include <algorithm>
#include <array>

#include "../Types.hpp"
#include "../data_conversion/guid.hpp"
#include "BombCycle.hpp"
#include <map>
#include <set>
#include <vector>

namespace Bot {

class NavGraph;

// An empty list to loop over instead of the real one, as an lvalue: `for (const T& x : cond ? list : NoneOf<T>())` loops over
// `list` itself. Written `cond ? list : std::vector<T>{}`, the conditional copies `list` into a temporary that dies with the
// loop, so any pointer kept to an element dangles (three bugs on 2026-12-06: z4q, sy39, AlarmSpawners).
template <typename T>
const std::vector<T>& NoneOf()
{
    static const std::vector<T> sNone;
    return sNone;
}

enum class EntityKind : u8
{
    eLever,
    ePullRing,
    eWorkWheel,
    eMudokon,
    eBirdPortal,
    // Sets its switch when all its inputs are on (a multi switch controller, a wheel syncer)
    eSwitchLogic,
    eSlig,
    eSecurityOrb,
    // Sets its switch when Abe looks into it
    eHandStone,
    // A Fleech where the map puts it: mSwitch is the switch that wakes it (0: none)
    eFleech,
    // A Scrab where the map puts it: it goes for whoever comes onto its floor
    eScrab,
    // A switch in the floor that whoever steps on it sets (mOp: 0 on, 1 off, 2 toggles)
    eFootSwitch,
    // A lock with a ghost in it: slapped, the ghost flies off and its switch comes on when it gets where it is going
    eSlapLock,
    // Laughing gas fills its camera while its switch is on: Mudokons there go wired
    eLaughingGas,
    // Takes whoever is controlled and stands in it to another one when its switch changes. mInputs: the camera
    // it leads to, its own id, the id of the one it leads to there
    eTeleporter,
    // A mine on the floor: a rock sets it off. mSwitch is the switch the world gives as on once it is gone
    eMine,
    // Rocks come out of it when Abe jumps into it
    eRockSack,
    // A drill: it sweeps its TLV's rectangle and kills what it meets. mSwitch stops or starts it; mInputs: how it
    // takes the switch (0 not at all, 1 runs while it is active, 2 one stroke each time it is), whether it starts
    // on, whether it still runs (slower) when off
    eDrill,
    // A mine car: Abe gets in with up, and it runs along its own lines (floors, walls, ceilings) over whatever
    // is in the way. mLiveX, mLiveY: where it is now. mState: 1 while Abe is in it
    eMineCar,
    // A Paramite where the map puts it. mInputs: how it comes (0 walks its floor, 1 and 2 down a web when its
    // switch comes on), that switch, whether it hisses before it goes for him
    eParamite,
    // A SoulStorm Brew machine: up at it and he drinks one, and the next fart is one that goes off (and can be
    // flown, FartFlight). mInputs: how many Brews it has to start with
    eBrew,
    // A flying Slig where the map puts it (FlierAt is one that is about)
    eFlier,
    // AE's Greeter where the map puts it: it patrols its floor with a motion detector's beam, and one that sees him
    // moving in it comes and zaps him
    eGreeter,
    // What makes a flying Slig while its switch mSwitch is on, and another once that one is dead and the switch
    // has come on again
    eFlierSpawner,
    // A lock that opens for a Slig that says its code back to it (AE's security door). mSwitch is what it sets.
    // World::mLockCodes has the code. mState, while it is about: 0 idle, 1 waits for "Hi", 2 says its code,
    // 3 waits for the code, 4 open, 5 said no
    eSligLock,
    // AE's UXB: a slap while its light is green turns it off, and then it is floor. mSwitch is the switch the
    // world gives as on once it is off (or has gone off); mGone says that
    eUxb,
    // AE's naked Slig that crawls to a locker for a gun (or wings) once its panic switch mInputs[0] is on (1:
    // from the start). mInputs[1]: the locker for guns on its floor (its entity), mInputs[2] and [3]: a switch
    // that has to be at that value for nothing to be shut between them (0: nothing is)
    eCrawler,
    // A locker a naked Slig comes by a gun at. mSwitch: the switch the world gives as on while no naked Slig
    // that is awake can get to it and no armed one is about by it: until then nothing is crossed onto the
    // floor by it (GameView's MarkLockers)
    ePantsLocker,
    // AE's button for naked Sligs (CrawlingSligButton): one of them that is taken over presses it. mSwitch,
    // mOp as a lever's.
    eSligButton,
    // AE's voice lock for Glukkons (GlukkonSwitch): one of them that is taken over stands in its box, says "Hey"
    // to its "Hey" and "Do it" to its "What?", and it toggles mSwitch
    eVoiceLock,
    eSlog, // a Slog the level puts there. In a level whose sacks give bones: mInputs[2..4] the stretch of floor
           // it has (x1, x2, the floor's y), kept off until a bone lies on it (GameView's MarkSlogPens)
    // AO's Mudokon sentry with a sling (SlingMudokon): says a password, and shoots him if he comes near without it
    // said back. Said back, it is gone: HazardSwitch(mId) on
    eSentry,
    // AO's bells to be played (ChimeLock): taken over with the chant, the notes of its code rung, and mSwitch goes on.
    // mInputs[0]: the switch that has to be on as its screen comes in for the notes to count (its song learned)
    eChimeLock,
    // AO's bell hammer: rung (mSwitch on), it brings the beast he rides (World::MountAt) when there is none
    eMountBell,
    // A thing that falls from the ceiling once its switch (mSwitch) is set (FallingItem), and kills what it lands on:
    // its TLV's box, mInputs[0] its fall interval
    eDropper,
    // AO's Mudokon that sings its code (or wants the password) after his hello, and given it back gives him the ring
    // (mInputs[0] 1) or pulls the lever by it (mInputs[0] 0): RingMudokon. Or brings down the lift whose id is
    // mInputs[1] (mInputs[0] 2): LiftMudokon
    eRingMud,
    // AO's moving bomb: goes to and fro along its floor and off as he nears it; gone (mSwitch, its hazard switch) only
    // by the ring's pulse, an explosion or the Shrykull. mInputs[0]: the switch that sets it going, for one that waits
    // for one (0 otherwise)
    eMovingBomb,
    // AO's honey: the beast he rides goes for it and eats; HazardSwitch(mId) is on while it eats none of it (Elum's
    // Brain_1_HoneyAddiction, given up when bees get it)
    eHoney,
    // AO's bee nest: its swarm comes out as its switch mSwitch is on and chases him (BeeNest, BeeSwarm)
    eBeeNest,
    // AO's honey sack, hung over honey: a rock knocks it down, and the swarm that comes out of it chases him, setting
    // upon the beast at the honey on its way (HoneySack::VOnThrowableHit). mGone once it lies on the floor
    eHoneySack,
    // AO's rolling ball: let go when its switch mSwitch is on, it rolls mInputs[0] (-1 left, 1 right) along its floor,
    // crushing what is on it. What lets it go (mInputs[1], the switch: a stopper's that lowers in its way, else its own)
    // is a plate or an invisible switch (mInputs[6] 1 or 2) at mInputs[2]..[3] on the floor at mInputs[4] (GameView's
    // LinkRollingBalls)
    eRollingBall,
    // AO's bee hole (BeeSwarmHole): a swarm out of it every so often. mSwitch: on while a rolling ball stops it up (the
    // Paramonian Temple's path 2, RollingBall.cpp), else 0
    eBeeHole,
    // AO's timed mine: a slap from the cell beside it, crouched, sets it ticking, and it goes off mInputs[0] frames later,
    // killing what is near (TimedMine, GroundExplosion). mGone once it has gone off
    eTimedMine,
};

const char* EntityKindName(EntityKind kind);

enum class MudMood : u8
{
    eNormal,
    eUpset, // sad or angry: sorry puts it right
    eWired, // laughing gas: a slap puts it right
    eSick,
};

// What a live Mudokon is doing, by its motion (both games' Mudokon motions map to these, GameView::MudAct): what an order or a
// "look out" is seen to have done, not what was meant
enum class MudDoing : u8
{
    eOther,
    eSpeaking, // in one of its speak motions
    eDucking,  // down for a "look out": into its duck, in it, or out of it
    eCrouched, // crouched: still, turning or scrubbing
    eBeaten,   // knocked down, or getting up from it
    eDead,
};

// Whose words a word of GameSpeak is (each word is one kind's only), and who the pad drives (World::mControlled; eNone: one
// that says nothing the bot checks, as AO's Elum)
enum class Speaker : u8
{
    eNone,
    eAbe,
    eSlig, // a Slig on foot or a flying one
    eGlukkon,
    eParamite,
    eScrab,
    eChimeLock, // AO's bells, taken over with a chant: says nothing, a chant held lets them go
    eElum,      // AO's Elum, ridden
};

// A word of GameSpeak as the game's event buffer has it (GameSpeak::PushEvent), both games' words by name. Paramites' and
// Scrabs' are one word each here.
enum class Word : u8
{
    eNone,
    eHello,
    eFollowMe,
    eWait,
    eAnger,
    eWork,
    eAllYa,
    eStopIt,
    eSorry,
    eWhistleHigh,
    eWhistleLow,
    eLaugh,
    eFart,
    eSligHi,
    eSligHereBoy,
    eSligFreeze,
    eSligGetEm,
    eSligLaugh,
    eSligBS,
    eSligBS2,
    eSligLookOut,
    eGlukkonHey,
    eGlukkonDoIt,
    eGlukkonStayHere,
    eGlukkonCommere,
    eGlukkonAllOYa,
    eGlukkonHeh,
    eGlukkonHelp,
    eGlukkonLaugh,
    eGlukkonKillEm,
    eGlukkonWhat,
    eParamite,
    eScrab,
    eOther, // an event that is no one's word (AE's codes 0 and 1)
};

inline Speaker SpeakerOf(Word word)
{
    if (word >= Word::eHello && word <= Word::eFart)
    {
        return Speaker::eAbe;
    }
    if (word >= Word::eSligHi && word <= Word::eSligLookOut)
    {
        return Speaker::eSlig;
    }
    if (word >= Word::eGlukkonHey && word <= Word::eGlukkonWhat)
    {
        return Speaker::eGlukkon;
    }
    return word == Word::eParamite ? Speaker::eParamite : word == Word::eScrab ? Speaker::eScrab : Speaker::eNone;
}

const char* WordName(Word word);
const char* SpeakerName(Speaker who);

// A word the game has had said, and the frame it was read at (the frame after it was said)
struct Said final
{
    u32 mFrame = 0;
    Word mWord = Word::eNone;
};

// Something in the path the bot acts on or has to mind. The first part is from the path's TLVs and never changes,
// the second is how it is now.
// How a Slig of the map starts (Path_Slig::StartState): a patrol walks its beat from the first pause, a sleeping one does nothing till it is woken, a listening one stands where it
// is and looks at once (AO's Brain_Unknown), one that chases and disappears runs off and is gone (it looks and shoots at nothing)
enum class SligStart : u8
{
    ePatrol,
    eSleeping,
    eListening,
    eChaseAndDisappear,
    eOther,
};

struct Entity final
{
    EntityKind mKind = EntityKind::eLever;
    // The same from run to run: camera number x 1000 + its place in the camera's TLVs
    u32 mId = 0;
    // The TLV's own id: what the game's object made from it is known by (the look-ahead names what stopped a line by it)
    Guid mGuid;
    s32 mCamera = 0;
    // The TLV's rectangle
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
    bool mHalf = false;
    // What it sets (a lever, a ring, a wheel, logic), or the switch a rescued Mudokon sets
    s32 mSwitch = 0;
    // 0 sets it, 1 clears it, 2 toggles it
    s32 mOp = 0;
    // (eight for the doors of a hub, AO's hub door and AE's tasks door; a Slig keeps its panic timeout and whether it shoots a possessed Slig in [8] and [9], and its TLV's first pause, least left pause and least right pause in [10] to [12])
    s32 mInputs[13] = {};
    // A Slig's start state in its TLV: what a Slig not made yet can do depends on it (Slig::Init's brain for it)
    SligStart mSligStart = SligStart::ePatrol;
    // A wheel that only counts while it is being turned
    bool mHoldOnly = false;
    // A portal Mudokons can be sent through
    bool mRescuePortal = false;
    // A Shrykull portal: how many Mudokons it wants for the Shrykull (its TLV), else 0
    s32 mShrykullCount = 0;
    // A Mudokon that can't see: told to follow it walks towards Abe and on past him, until it is told to wait,
    // walks into a wall or falls
    bool mBlind = false;

    // A Slig: the ends of its beat, from the path's bounds for it (both 0 when it has none)
    s32 mBeatMin = 0;
    s32 mBeatMax = 0;
    // (a Slig) the left edge of its right bound: it turns before it gets there (Slig::Brain_Walking pauses at
    // mXPos + 2 cells >= zone.w, the zone's w that edge). 0: not known. mBeatMin is the left bound's left edge already.
    s32 mBeatTurnMax = 0;

    // Its TLV says it is gone for good: a Mudokon saved or dead
    bool mGone = false;
    // There is an object for it now, at mLiveX, mLiveY
    bool mLive = false;
    s32 mLiveX = 0;
    s32 mLiveY = 0;
    // The top of what can be hit of it now: low when it ducks
    s32 mLiveTop = 0;
    bool mFollowing = false;
    // AO, read from the game's own tests (MudokonListens::WaitsForAWord, ComesWithHim): it waits for a word now, and it is with him
    bool mWaitsForAWord = false;
    bool mComesWithHim = false;
    // AO: it stands on the platform he stands on (a lift): it goes where he rides
    bool mOnHisPlatform = false;
    // AO: down in its duck (Mudokon Motion_55_Duck, for 60 frames from a Slig's "look out"): a shot goes over it
    bool mDucks = false;
    // AO: Mudokon::mAlerted. Set by the hello it answered, and by its portal opening while it works; cleared when it is
    // back at its work, hurt or gone. While any Mudokon has it, no other answers a hello (sAlertedMudCount).
    bool mAlerted = false;
    s32 mState = 0;
    // The way a live Mudokon faces
    bool mLiveFacingLeft = false;
    // (a Mudokon, AE: on the move, as it walks or runs after him)
    bool mLiveMoving = false;
    // A live Greeter: frames until it stops to speak on its patrol (Greeter::SpeakTimer)
    s32 mSpeakIn = -1;
    // A live Mudokon's mood
    MudMood mMood = MudMood::eNormal;
    // A Mudokon the map makes sick (its TLV): only a chant with the healing power cures it (World::mHealing)
    bool mSick = false;
    // A Mudokon that gives a healing ring for a hello and stays (its TLV job: AE's Brewery only). Not one to save.
    bool mRingGiver = false;
    // A Mudokon the map makes sad (its TLV): it wants a sorry before it listens
    bool mSad = false;
    // A live Mudokon: what it is doing now, by its motion (observed)
    MudDoing mAct = MudDoing::eOther;

    s32 CentreX() const
    {
        return (mX1 + mX2) / 2;
    }
};

// Where a lift's platform is now
struct LiftAt final
{
    s32 mX1 = 0;
    s32 mX2 = 0;
    s32 mY = 0;
};

// A Slig that is about
struct SligAt final
{
    s32 mX = 0;
    s32 mY = 0;
    bool mFacingLeft = false;
    bool mHalf = false;
    bool mAsleep = false;
    bool mPossessed = false;
    // The game's motion number, for the trace
    s32 mMotion = 0;
    // (observed) in its shoot motion, standing or into the screen (AO and AE Motion_6_Shoot, ShootZ)
    bool mShooting = false;
    // For the trace only (AO): the brain it runs (AO::Slig::BrainCode) and its sub-state
    s32 mBrainCode = 0;
    s32 mBrainSub = 0;
    bool mShootsPossessed = false;
    // AO: it knows of Abe (AO::Slig::KnowsOfAbe), and the id of its object in the game
    bool mKnowsOfAbe = false;
    Guid mGuid;
    // AO: it has heard a noise and is turning to it or listening to it (the brain is the alerted one): one more noise of his, on its level and
    // screen with it facing him, is the shot, an invisible zone or not (Slig::Brain_GetAlerted)
    bool mListening = false;
    // False for one known only from the path's data: its camera isn't loaded, so it is where it starts
    bool mSeen = true;
    // The Slig of the path's data it is (0: none known, as for one a spawner made)
    u32 mId = 0;
    // The ends of its beat, from the bounds set for it (both 0 when not known)
    s32 mBeatMin = 0;
    s32 mBeatMax = 0;
    // The ends of the beat as it was seen walked (Bot::BeatOf), where the map gives none (0 when not known)
    s32 mLearnedMin = 0;
    s32 mLearnedMax = 0;
    // The frames at least that it stands at an end of its beat before it turns (AO's; 0 when not known)
    s32 mBeatPause = 0;
    // AE: the same for the left end of its beat and for the right one
    s32 mPauseLeft = 0;
    // The frames a Slig the map has but the game has not made yet waits before it begins its beat (its TLV's pause time: Slig::Init's timer, Brain_Inactive)
    s32 mFirstPause = 0;
    // One the map has that stands where it is and looks at once (SligStart::eListening)
    bool mListens = false;
    s32 mPauseRight = 0;
    // The frames it has been seen stood at the same x (BeatWayTask::WindowOpen: how far into its pause at the end of its beat it is)
    s32 mStood = 0;
    // AE: the longest those pauses can be (0 where not known)
    s32 mPauseLeftMax = 0;
    s32 mPauseRightMax = 0;
    // AO: it may stop by a Mudokon it walks up to, to beat it (a roll each frame: Slig::BeatsMudokons)
    bool mBeatsMud = false;
    // AE: at a chant it runs up and down its beat (it has a time set to panic for)
    bool mPanics = false;
    // AE: it shoots, or is dropping in from a spawner, which it does to shoot (a walk off its floor is too slow then)
    bool mShootsNow = false;
    // Asleep, a noise this near (in x) wakes it; 0 when not known: anywhere on its screen then
    s32 mWake = 0;
    // The frames it waits before it shoots at what it has seen
    s32 mSightDelay = 0;
    // AE: it shoots from the background into the foreground (see SligCycle)
    bool mZShoot = false;
    // ... and what it does now looks for that: not in the pause at the end of its beat, nor in its turn
    bool mZLooks = false;
    // AO: its own box is behind a z cover (Slig::IsInZCover(this)): it never shoots from the background then (Brain_Idle's test)
    bool mSelfCover = false;
    // AE: the frames left of its pause at the end of its beat, 0 when it is not in it
    s32 mPauseLeftNow = 0;
    // AO: the frames left of its stand where it is before it turns round (Slig::StandFramesLeft), 0 when it is not in that
    s32 mStandLeftNow = 0;
    // AE: the frames left of its stand on the spot before it turns round (Slig::IdleFramesLeft), 0 when it is not in that
    s32 mIdleLeftNow = 0;
    // AE: it has been seen standing out a pause facing each way (the bot's own note, Bot::mSligsTurn): it turns where it stands by its
    // timer. One that never has is no timer Slig, whatever its pauses say.
    bool mSeenToTurn = false;
    // AE: it waits for a noise (Slig::WaitsForANoise): no timer is running, whatever it was seen to do before
    bool mWaitsForNoise = false;
    // and then: the frames it waits before it does, and the shots it fires each time
    s32 mZShootDelay = 0;
    s32 mZShots = 1;
    // The frames at least until it could shoot at something at x on its floor, with the screen that is on going from
    // camX1 to camX2: it has to be on that screen and face that way. 0 when its beat isn't known or x is on it.
    s32 FramesUntilSees(s32 x, s32 camX1, s32 camX2) const
    {
        if (mBeatMax <= mBeatMin || (x >= mBeatMin && x <= mBeatMax))
        {
            return 0;
        }
        const bool right = x > mBeatMax;
        // Where it first is on that screen, walking that way
        const s32 from = right ? std::max(camX1, mBeatMin) : std::min(camX2, mBeatMax);
        s32 walk = 0;
        if (right)
        {
            walk = mFacingLeft ? (mX - mBeatMin) + std::max(0, from - mBeatMin) : std::max(0, from - mX);
        }
        else
        {
            walk = !mFacingLeft ? (mBeatMax - mX) + std::max(0, mBeatMax - from) : std::max(0, mX - from);
        }
        // (measured at half size: 232 pixels in 202 frames)
        return (mHalf ? walk * 10 / 12 : walk * 10 / 24) + mSightDelay;
    }
};

// A flying Slig that is about. It goes along its track from end to end, and goes for Abe (grenades) when it is on
// his screen, faces him and he isn't in an invisible zone.
// What a flying Slig is at (its brain, by the game's own brain functions)
enum class FlierBrain : u8
{
    // On its round along its track (Brain_2)
    eRound,
    // Waiting out its patrol pause at an end of its track
    ePausing,
    // Seen him: braking and waiting out its delay before it chases (alerted, spotted)
    eSawHim,
    // After him, throwing grenades
    eChasing,
    // Anything else (dying, possessed, panicking, ...)
    eOther,
};

struct FlierAt final
{
    s32 mX = 0;
    s32 mY = 0;
    // What it moves a frame, x256 (0 while it waits at an end of its track)
    s32 mVelX = 0;
    s32 mVelY = 0;
    bool mHalf = false;
    bool mFacingLeft = false;
    // The map's flying Slig (EntityKind::eFlier) it is, by its TLV: 0 for a spawner's
    u32 mEntity = 0;
    FlierBrain mBrain = FlierBrain::eOther;
    // It goes along its track the way the lines are drawn (from each line's first point to its last) and not back
    bool mForward = true;
    // Its top speed along its track, whole pixels a frame (the TLV's max_velocity): it goes at that along a line on its round
    s32 mTopSpeed = 6;
    // Frames left of its brain's timer (the wait before it chases, its patrol pause), 0 if none
    s32 mTimerLeft = 0;
};

// The flying Slig Abe has taken over and flies (see FlierFlight): its own point and speed in hundredths of a
// pixel (it is drawn under that point, and bobbing)
struct FlownAt final
{
    bool mLive = false;
    s32 mX100 = 0;
    s32 mY100 = 0;
    s32 mVelX100 = 0;
    s32 mVelY100 = 0;
    bool mHalf = false;
    bool mFacingLeft = false;
    // Throw pressed now would throw a grenade: not while it turns or ends a climb, nor for a second or so after
    // the last one
    bool mCanThrow = false;
    // The game's motion number (0: idle, the only one a lever is pulled from)
    s32 mMotion = 0;
    // Its box now (VGetBoundingRect), as how far it reaches each way from its point: wholly inside a z cover it
    // isn't shot by the Sligs of the background
    s32 mBoxLeft = 0;
    s32 mBoxRight = 0;
    s32 mBoxOver = 0;
    s32 mBoxUnder = 0;
};

// A Slog that is about. Awake it runs Abe down wherever he is.
struct SlogAt final
{
    s32 mX = 0;
    s32 mY = 0;
    bool mAsleep = false;
    // After him (Slog.cpp's chasing brain): it comes to where he is along its floor, and goes for a bone on the
    // screen shown wherever it stands itself. One that is not waits where the map put it until he is near.
    bool mChasing = false;
    // Asleep still, with the switch that sets it on Abe already on
    bool mWaking = false;
    bool mFacesLeft = false;
    // The game's motion number
    s32 mMotion = 0;
    // Half scale (a Sloggie)
    bool mHalf = false;
};

// How far a Slig has been seen to walk on its floor
struct SligBeat final
{
    s32 mY = 0;
    bool mHalf = false;
    s32 mMinX = 0;
    s32 mMaxX = 0;

    // A Slig bound of the path (a left one when !mRight), by its id and box
    struct Bound final
    {
        bool mRight = false;
        s32 mId = 0;
        s32 mX1 = 0;
        s32 mY1 = 0;
        s32 mX2 = 0;
        s32 mY2 = 0;
    };
    // The ends of the beat the bounds of this id give a Slig at sligX, sligY (both 0 when there are none). `nearest`: the pair on its floor
    // around it (AO); else the last of each side found, and when that pair is none or not around the Slig, the nearest pair, as AO has it.
    static void Choose(const std::vector<Bound>& bounds, s32 boundId, s32 sligX, s32 sligY, bool nearest, s32& beatMin, s32& beatMax, s32* turnMax);
};

// A UXB that is about
struct UxbAt final
{
    s32 mX = 0;
    s32 mY = 0;
    bool mHalf = false;
    // A slap now turns it off
    bool mGreen = false;
    bool mOff = false;
};

// A motion detector's beam as it is now: it goes to and fro between two ends and sets the alarm off when it is
// over something that moves. Abe standing or crouching still is not seen.
struct BeamAt final
{
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
    s32 mMinX = 0;
    s32 mMaxX = 0;
    // What it moves a frame, x256, the way it goes
    s32 mVel256 = 0;
    // The frames it still waits at an end before it moves, and how long it waits at each
    s32 mPause = 0;
    s32 mEndPause = 0;
    // What the thing that carries it moves a frame at most, x256, either way (AE's Greeter on patrol: it turns
    // when it likes, so the beam may be that much further either way each frame). 0: it stays where it is.
    s32 mDrift256 = 0;
    bool mHalf = false;
};

// Where the map has a motion detector's beam go (its TLV: the beam stands on the bottom edge and goes between the
// left and right ones), so that it is known before its screen is loaded and the beam seen
struct BeamArea final
{
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
    // The switch that turns it off
    s32 mDisable = 0;
    // The switch its alarm sets (AO: a Slig spawner on it makes its Slig then)
    s32 mAlarm = 0;
    bool mHalf = false;
};

// Something that goes to and fro and kills what it meets on the way (a drill), as it is now. It is parked at one
// end for a while, goes out to the other and comes straight back.
// A drill's kill box seen on a frame (Bot::SweepsSeen), and whether it was on a stroke then
struct SweepSeen final
{
    s32 mFrame = 0;
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
    bool mMoving = false;
    // How it goes as its switch is then (SweepAt::Mode): a stroke seen before that changed is no clock for after it
    s32 mMode = 0;
    bool Same(const SweepSeen& o) const
    {
        return mX1 == o.mX1 && mY1 == o.mY1 && mX2 == o.mX2 && mY2 == o.mY2 && mMoving == o.mMoving && mMode == o.mMode;
    }
};

struct SweepAt final
{
    // The entity it is
    u32 mId = 0;
    // What it kills in now
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
    bool mHalf = false;
    // It moves along y, not x; and the way its rectangle goes as the offset grows
    bool mVertical = false;
    s32 mSign = 1;
    // All x256: how far it is from the far end, where it parks, and what it moves a frame
    s32 mOffset = 0;
    s32 mTravel = 0;
    s32 mSpeed = 0;
    // 0 parked, 1 going out (the offset shrinks), 2 coming back
    s32 mPhase = 0;
    // Parked: frames before it can start, and whether it will at all as the switches are
    s32 mPause = 0;
    // And the frames it stays parked at least after each stroke (Drill::VUpdate: its pause time, 23 for the final
    // Zulag's; taken as none, the drill of 449..625,340 came back twice as often as it does)
    s32 mRest = 0;
    bool mWillStart = true;
    // On a stroke: the speed, rest and start of the strokes after it, as its switch is now, where that differs from this
    // one's (AO's automatic meat saw: each start takes the way its switch is then, so a lever pulled during a stroke
    // changes the next. The Rupture Farms' path 18, saws 5000 and 5001 of sw39: timed by the stroke before the lever,
    // the next came 45 frames early and had him). -1: as this one.
    s32 mNextSpeed = -1;
    s32 mNextRest = -1;
    s32 mNextWillStart = -1;
    // (AO's meat saw) It kills only what has its x within its box (MeatSaw::GrindUpObjects), not what merely touches it
    bool mByMiddle = false;
    // (AO's automatic meat saw with a speed both ways of its switch) That switch, the value that gives the way it is not
    // going now, and that way's rest between strokes; -1: no such switch (MeatSaw::BotView)
    s32 mFlipSwitch = -1;
    s32 mFlipValue = 0;
    s32 mFlipRest = 0;
    // A trap door of ones that take turns for good (TrapCycle), not a drill: whether it is a floor each frame from now on
    // (as far as it was run ahead: past that it is taken as open). Where it is open, the cells over it are "where it
    // kills": he falls through.
    std::vector<u8> mShutAt;

    // What sets how it goes from its next start on, as one number (SweepSeen::mMode)
    s32 Mode() const
    {
        const bool parked = mPhase == 0;
        const s32 speed = parked || mNextSpeed < 0 ? mSpeed : mNextSpeed;
        const s32 rest = parked || mNextRest < 0 ? mRest : mNextRest;
        const bool start = parked || mNextWillStart < 0 ? mWillStart : mNextWillStart != 0;
        return (speed * 1000 + rest) * 2 + (start ? 1 : 0);
    }

    // Where it kills t frames from now, starting as soon as it may. False if it is parked then.
    bool At(s32 t, s32& x1, s32& y1, s32& x2, s32& y2) const
    {
        if (!mShutAt.empty())
        {
            x1 = mX1;
            y1 = mY1;
            x2 = mX2;
            y2 = mY2;
            return t < 0 || static_cast<std::size_t>(t) >= mShutAt.size() || mShutAt[static_cast<std::size_t>(t)] == 0;
        }
        s32 phase = mPhase;
        s32 offset = mOffset;
        s32 pause = mPause;
        s32 speed = mSpeed;
        for (s32 i = 0; i < t; i++)
        {
            if (phase == 0)
            {
                const bool start = mPhase == 0 || mNextWillStart < 0 ? mWillStart : mNextWillStart != 0;
                if (pause > 0)
                {
                    pause--;
                }
                else if (start && speed > 0)
                {
                    phase = 1;
                }
            }
            else if (phase == 1)
            {
                offset -= speed;
                phase = offset <= 0 ? 2 : 1;
            }
            else
            {
                offset += speed;
                phase = offset >= mTravel ? 0 : 2;
                if (phase == 0)
                {
                    pause = mNextRest >= 0 ? mNextRest : mRest;
                    speed = mNextSpeed >= 0 ? mNextSpeed : mSpeed;
                }
            }
        }
        const s32 shift = mSign * ((offset - mOffset) / 256);
        x1 = mX1 + (mVertical ? 0 : shift);
        x2 = mX2 + (mVertical ? 0 : shift);
        y1 = mY1 + (mVertical ? shift : 0);
        y2 = mY2 + (mVertical ? shift : 0);
        return phase != 0;
    }
    // Whether it could kill in a box at any time from frame t1 to t2
    bool Hits(s32 t1, s32 t2, s32 x1, s32 y1, s32 x2, s32 y2) const
    {
        for (s32 t = t1 < 0 ? 0 : t1; t <= t2; t++)
        {
            s32 ax = 0;
            s32 ay = 0;
            s32 bx = 0;
            s32 by = 0;
            if (At(t, ax, ay, bx, by) && ax <= x2 && bx >= x1 && ay <= y2 && by >= y1)
            {
                return true;
            }
        }
        return false;
    }
};

// A rock lying on the floor, to be picked up
struct RockAt final
{
    s32 mX = 0;
    s32 mY = 0;
    bool mHalf = false;
    // A Fleech: it is going up a hoist (it ends on the top of it whatever he does meanwhile)
    bool mClimbing = false;
    // A Fleech: it is after him (awake it may only be walking its beat: Fleech.cpp's patrol brain takes no notice
    // of him until he is on its level in its sight, or makes a noise within six cells of it)
    bool mChasing = false;
    // A naked Slig: the game's motion number (CrawlingSlig.hpp: 9 asleep, 2 wakes, 3 crawls, 1 at a locker's button)
    s32 mMotion = 0;
    // A bone: on the screen shown (Slog::FindBone: the only bones a Slog goes for)
    bool mShown = false;
    // A thing that comes down from the ceiling over and over (AE's FallingItem): the frames until it next starts
    // down (0: on its way; -1: not known, or not set to)
    s32 mFallIn = -1;
    // Its box's sides (a thing that falls: what it hits is what its box meets)
    s32 mBoxX1 = 0;
    s32 mBoxX2 = 0;
    // A thing that falls over and over: the frames it waits between falls (0: not known)
    s32 mEvery = 0;
};

// A Glukkon that is about
struct GlukkonAt final
{
    s32 mX = 0;
    s32 mY = 0;
    bool mHalf = false;
    bool mFacingLeft = false;
    // Abe is in it
    bool mPossessed = false;
    // The game's motion number (Glukkon.hpp: 0 stands)
    s32 mMotion = 0;
    // The switch that calls it in again once it is dead (0: none): the game puts it back to 0 as it dies
    s32 mSpawnSwitch = 0;
    // Out: one a switch calls in is there from the frames its switch is first on, whatever the switch is after
    // (Glukkon::Brain_5_WaitToSpawn); till then it waits unseen and can't be taken over
    bool mOut = true;
};

// A Glukkon of the path that a switch calls in, and where it comes
struct GlukkonSpawn final
{
    s32 mSwitch = 0;
    s32 mX = 0;
    s32 mY = 0;
    bool mHalf = false;
};

// A Scrab that is about
struct ScrabAt final
{
    // The entity it is (0: not one of the path's)
    u32 mId = 0;
    s32 mX = 0;
    s32 mY = 0;
    bool mHalf = false;
    // Abe is in it
    bool mPossessed = false;
    // What it is doing (Scrab.hpp: 0 stands, 26 howls)
    s32 mMotion = 0;
    bool mFacesLeft = false;
    // Fighting another Scrab (AO's Brain_Fighting): after no one else meanwhile
    bool mFighting = false;
    // After him (AO's Brain_ChasingEnemy)
    bool mChasing = false;
};

// A Paramite that is about. Alone on its screen it keeps away from Abe and only goes for him cornered; with
// another on the screen they come for him (Paramite.cpp).
struct ParamiteAt final
{
    // The entity it is (0: not one of the path's)
    u32 mId = 0;
    s32 mX = 0;
    s32 mY = 0;
    bool mHalf = false;
    // Abe is in it
    bool mPossessed = false;
    s32 mMotion = 0;
    bool mFacesLeft = false;
    // Its brain (Paramite::BrainIndex: 0 patrol, 2 after him, 3 and 9 not down its web yet, 5 after meat,
    // 8 following a possessed one) and the state of it
    s32 mBrain = 0;
    s32 mSub = 0;
    // Up its web still: not there to be met or taken over
    bool Hidden() const
    {
        return mBrain == 3 || mBrain == 9;
    }
};

// A Slurg: where it is, its box's sides, and which way it crawls (0: not seen to move yet)
struct SlurgAt final
{
    s32 mX = 0;
    s32 mY = 0;
    bool mHalf = false;
    s32 mX1 = 0;
    s32 mX2 = 0;
    s32 mDir = 0;
};

// The fart that goes off, while there is one
struct FartAt final
{
    bool mLive = false;
    // In hundredths of a pixel, as are its speeds a frame
    s32 mX100 = 0;
    s32 mY100 = 0;
    s32 mVelX100 = 0;
    s32 mVelY100 = 0;
    // Abe flies it
    bool mFlown = false;
    bool mExploded = false;
    s32 mFramesLeft = 0;
    bool mHalf = false;
};

struct World final
{
    // He has drunk a Brew: his next fart goes off
    bool mBrew = false;
    FartAt mFart;
    FlownAt mFlown;
    // Rocks Abe has on him, and those lying about
    s32 mRocks = 0;
    // What he has on him (mRocks) and what the sacks give are rocks, not grenades, bones or meat (the level's throwable,
    // BaseMap::mThrowable): only a rock sets off a flying mine it hits (AO's MovingBomb::VOnThrowableHit, which a
    // grenade never calls)
    bool mRealRocks = false;
    // AO: the paths of this level with a Mudokon that gives the ring's power (Bot fills it from the level's map): a ring is
    // fetched from one an exit of this path leads into, and brought back (Domain's RingMuds, eRingFetch)
    std::set<s32> mRingPaths;
    s32 mRingLevel = -1;
    // AO: the paths of this level an exit of this path leads into from which a boom machine is had, with how many paths away
    // that machine is (1: in that path), filled by Bot while he has no grenade (LevelGraph::GrenadeHops): grenades fetched
    // from there and brought back (Domain's eGrenadeFetch)
    std::map<s32, s32> mGrenadePaths;
    // The switches the shut doors of the level's paths want on, this path's and the others', filled by Bot
    // (LevelGraph::AllWants): a lever of this path may be for one of them (Domain::SwitchIsRead)
    std::set<s32> mLevelWants;
    // AO: and for each, the cameras of this path he comes back in on (LevelGraph::GrenadeBackCameras; none: not known)
    std::map<s32, std::set<s32>> mGrenadeBackCameras;
    // AO: throwables out of his hands, lying about or in the air (gThrowableArray's count less what he holds). A sack gives
    // only while that count is nought, so while he holds none and none is out (AO RockSack::VUpdate): one that lies below a
    // sack keeps it from giving again till it is picked up, and the most a sack gives at a time is its rock_amount
    s32 mThrowablesOut = 0;
    // AE: the same count (set for AE only; mThrowablesOut stays AO's), and for how many frames some have been out. One can
    // stay out for good: a bone lying where no Slog eats it, a rock never picked up (Bone.cpp's eEdible_4, Rock.cpp's
    // eOnGround_3 end only off the path).
    s32 mAeThrowablesOut = 0;
    s32 mAeOutSince = -1;
    s32 mAeOutFor = 0;
    std::vector<RockAt> mRocksDown;
    // The ones in the air
    std::vector<RockAt> mRocksFlying;
    // Bones that are out of his hands: in the air or lying (a Slog goes for one that has landed before it goes
    // for him, Slog::FindBone)
    std::vector<RockAt> mBones;
    // The rocks that fall over and over where the level drops them (FallingItem): where each is now, mChasing
    // while it is coming down
    std::vector<RockAt> mFallers;
    // The switch that stands for the hazard with this id (a mine's TLV) being gone: above the game's own 256
    // How far to either side of a locker for guns its floor is kept off (an armed Slig shoots from that far)
    static const s32 kLockerReach = 380;
    // How far off the ring's pulse gets a moving bomb, near enough (AO, Scrabania's path 2)
    static const s32 kRingReach = 200;
    // How far off a moving bomb has to go up for its blast to miss him (AirExplosion's 60 either way of it, and his width)
    static const s32 kBombClear = 100;
    // Whether this switch is the hazard switch of one that has gone and can't come back: an AO moving bomb blown up. (Its
    // floor is then one with what is beside it: Scrabania's path 2, the cell past the screen's edge at 2288,700 he
    // can't stop in, and the one he stops in instead, in the bomb's way by the lever of 58.)
    bool GoneForGood(s32 sw) const
    {
        for (const Entity& e : mEntities)
        {
            if (e.mKind == EntityKind::eMovingBomb && e.mSwitch == sw && e.mGone)
            {
                return true;
            }
        }
        return false;
    }
    // The switch that sets going the moving bomb whose hazard switch this is, one that waits where it is put (0: none)
    s32 GoingFrom(s32 sw) const
    {
        for (const Entity& e : mEntities)
        {
            if (e.mKind == EntityKind::eMovingBomb && e.mSwitch == sw && !e.mGone && e.mInputs[0] > 1)
            {
                return e.mInputs[0];
            }
        }
        return 0;
    }
    // Whether the floor this switch keeps him off is a moving bomb's that the ring in his hand gets rid of as it
    // comes (Domain's ringed crossing)
    bool RingClears(s32 sw, s32 value) const
    {
        if (!mRing || value != 1)
        {
            return false;
        }
        for (const Entity& e : mEntities)
        {
            if (e.mKind == EntityKind::eMovingBomb && e.mSwitch == sw && !e.mGone)
            {
                return true;
            }
        }
        return false;
    }
    // AE: whether a Mudokon follows him: the game's follow flag stays set when a blind worker has gone back to its chiselling (brain 1) at a
    // Slig's word, and that one is not following; it must be told again. The Mines' path 5: #10005 at 2923 in brain 1 with the flag set, "already
    // following" for 9 rounds of leading it that said only "wait".
    static bool FollowsAbe(bool followFlag, s32 brainState)
    {
        return followFlag && brainState != 1;
    }
    static s32 HazardSwitch(u32 id)
    {
        return 1000 + static_cast<s32>(id);
    }
    // AO: a Slig spawner whose Slig starts out after him (GameView::MarkChaseSpawnEntries): on while it is no matter to come
    // onto its floor of its screen from another screen along it, its Slig dead or its switch off
    static s32 ChaseSpawnSwitch(u32 id)
    {
        return 500000 + static_cast<s32>(id);
    }
    // AO: the floor of such a spawner's screen past the zone that sets its switch, on the spawner's side, where it comes down
    // onto him (GameView::MarkChaseSpawnEntries): on once its Slig is dead, or with the switch on already
    static s32 ChaseZoneSwitch(u32 id)
    {
        return 550000 + static_cast<s32>(id);
    }
    // How many of the Slogs the map puts to sleep under a drill are still alive
    s32 SlogsAsleepUnder(const Entity& drill) const
    {
        s32 count = 0;
        for (std::size_t i = 0; i < mSlogsAsleepAt.size(); i++)
        {
            const RockAt& at = mSlogsAsleepAt[i];
            if (!(i < mSlogsAsleepGone.size() && mSlogsAsleepGone[i]) && at.mHalf == drill.mHalf && at.mX >= drill.mX1 - 14 && at.mX <= drill.mX2 + 14 && std::abs(at.mY - drill.mY2) <= 40)
            {
                count++;
            }
        }
        return count;
    }
    // A door that opens once all of a set of switches are on (a tasks door) is given a switch of its own that
    // stands for "all of them are": see Switch()
    static s32 DoorSwitch(u32 id)
    {
        return 600000 + static_cast<s32>(id);
    }
    // AO: a Slog kennel (mSlogSpawners[i]) has let out all it has: GameView's MarkAoKennels shuts the floor its invisible
    // switch sets it going on until then
    static s32 KennelSwitch(std::size_t i)
    {
        return 800000 + static_cast<s32>(i);
    }
    std::vector<UxbAt> mUxbs;
    // AE's crawling Sligs that are about and alive (naked ones: at a locker they come by a gun and are Sligs)
    std::vector<RockAt> mCrawlers;
    // AE's Glukkons that are about
    std::vector<GlukkonAt> mGlukkons;
    // The switches the path's Glukkons set when they call for help (a spawner with one of them makes a Slig then)
    std::vector<s32> mGlukkonHelp;
    // The switches that bring a Glukkon of the path in (its spawn switch): worth trying for what it can be made to do
    // (Zulag 1: the lever at 2400 calls the one at 2325, "pull the lever to summon a Glukkon")
    std::vector<GlukkonSpawn> mGlukkonSpawn;
    // The naked Slig he has taken over (it is not among mCrawlers), where it is and the way it faces
    bool mCrawlerMine = false;
    s32 mCrawlerX = 0;
    s32 mCrawlerY = 0;
    bool mCrawlerLeft = false;
    // The lockers of the path at which one of those comes by wings: a flying Slig may come to be there
    std::vector<RockAt> mWingLockers;
    // The box of a security orb about where it is (left, top, right, bottom, at full scale), from the first one
    // seen: what is thrown comes back off it (ThrowArc::BoxOf)
    bool mOrbBoxKnown = false;
    // (a grenade's own box has been written to the log once)
    bool mGrenadeBoxSeen = false;
    s32 mOrbBox[4] = {-14, -36, 15, -10};
    // AO: the box of a security claw about the place the map has it (left, top, right, bottom, at full scale), all it is
    // seen to cover as it swings: a grenade comes back off it (Grenade::OnCollision_BounceOff, the claw can be blown up). As
    // read in the Rupture Farms return's path 5, over a few of its swings.
    s32 mClawBox[4] = {-22, -35, 19, 9};
    std::vector<SweepAt> mSweeps;
    // A Slig that waits at least this many frames before it shoots at what it has seen can be run from
    static constexpr s32 kOutrunDelay = 45;
    // The frames a Slig standing still takes to turn round before it faces the other way (VIsFacingMe: from the
    // sixth frame of its turn)
    static constexpr s32 kSligTurnFaces = 8;
    std::vector<BeamAt> mBeams;
    // The path's motion detectors that move, from the map
    std::vector<BeamArea> mBeamAreas;
    // The boxes of the path's Slig bounds (a flying Slig's patrol pauses at the end of a line one is near)
    struct Box final
    {
        s32 mX1 = 0;
        s32 mY1 = 0;
        s32 mX2 = 0;
        s32 mY2 = 0;
    };
    std::vector<Box> mSligBounds;
    // Half a beam's width (as seen, 14 to 20 wide)
    static constexpr s32 kBeamHalfWidth = 10;
    // Whether Abe can make a move without a motion detector's beam coming over him before it is done: he is at
    // x, y, the move takes him up to travel on in dir (-1, 0, 1) and lasts so many frames
    bool BeamClear(s32 x, s32 y, bool half, s32 dir, s32 travel, s32 frames) const
    {
        for (const BeamAt& b : mBeams)
        {
            if (b.mHalf != half || b.mY1 > y || b.mY2 < y - (half ? 30 : 60))
            {
                continue;
            }
            // (one that does not move, and is carried by nothing, is not waited for: it will be there as long as
            // he waits, and the way is through it. Bonewerkz' Executive Office: "stepping through the red sensor
            // drops the slamdoor behind you and lets out the Slogs". Sixty thousand frames kept still in front
            // of it.)
            if (b.mVel256 == 0 && b.mDrift256 == 0)
            {
                continue;
            }
            // Frame by frame: where he is by then against where the beam is, turning round at its ends
            // (the beam has to be 8 inside his box to count)
            const s32 pad = half ? 5 : 10;
            s32 at256 = b.mX1 * 256;
            s32 vel = b.mVel256;
            const s32 width = b.mX2 - b.mX1;
            s32 pause = b.mPause;
            for (s32 t = 0; t <= frames; t++)
            {
                const s32 ax = x + (frames > 0 ? dir * travel * t / frames : 0);
                const s32 bx = at256 / 256;
                const s32 drift = b.mDrift256 * t / 256;
                if (bx - drift <= ax + pad && bx + width + drift >= ax - pad)
                {
                    return false;
                }
                if (pause > 0)
                {
                    pause--;
                    continue;
                }
                at256 += vel;
                // (it is the beam's middle that goes from end to end)
                const s32 mid = at256 / 256 + width / 2;
                if ((vel > 0 && mid >= b.mMaxX) || (vel < 0 && mid <= b.mMinX))
                {
                    vel = -vel;
                    pause = b.mEndPause;
                }
            }
        }
        return true;
    }
    // Whether Abe, along a piece of way that is timed as a whole, is clear of every moving beam in every frame from the first of `at` to the
    // last: `at` are (frame from now, x) in ascending frame order, his x between them going on in a straight line, y the floor he is on.
    // (The beam runs on from now whatever he does. Written out as BeamClear is, for a path that is not one straight move.)
    bool BeamClearAlong(s32 y, bool half, const std::vector<std::pair<s32, s32>>& at) const
    {
        if (at.empty())
        {
            return true;
        }
        const s32 t0 = at.front().first;
        const s32 t1 = at.back().first;
        for (const BeamAt& b : mBeams)
        {
            if (b.mHalf != half || b.mY1 > y || b.mY2 < y - (half ? 30 : 60) || (b.mVel256 == 0 && b.mDrift256 == 0))
            {
                continue;
            }
            const s32 pad = half ? 5 : 10;
            s32 at256 = b.mX1 * 256;
            s32 vel = b.mVel256;
            const s32 width = b.mX2 - b.mX1;
            s32 pause = b.mPause;
            std::size_t seg = 1;
            for (s32 t = 0; t <= t1; t++)
            {
                if (t >= t0)
                {
                    while (seg + 1 < at.size() && at[seg].first < t)
                    {
                        seg++;
                    }
                    const std::pair<s32, s32>& a = at[seg - 1 < at.size() ? seg - 1 : 0];
                    const std::pair<s32, s32>& c = at[seg < at.size() ? seg : at.size() - 1];
                    const s32 span = c.first - a.first;
                    const s32 ax = span > 0 ? a.second + (c.second - a.second) * std::min(std::max(t - a.first, 0), span) / span : c.second;
                    const s32 bx = at256 / 256;
                    const s32 drift = b.mDrift256 * t / 256;
                    if (bx - drift <= ax + pad && bx + width + drift >= ax - pad)
                    {
                        return false;
                    }
                }
                if (pause > 0)
                {
                    pause--;
                    continue;
                }
                at256 += vel;
                const s32 mid = at256 / 256 + width / 2;
                if ((vel > 0 && mid >= b.mMaxX) || (vel < 0 && mid <= b.mMinX))
                {
                    vel = -vel;
                    pause = b.mEndPause;
                }
            }
        }
        return true;
    }
    // One unit of a piece that cannot be broken off once begun: its frames, and (frame within it, x) in ascending order where he must be clear
    // of every moving beam (his x between them going on in a straight line)
    struct BeamUnit final
    {
        s32 mDur = 0;
        std::vector<std::pair<s32, s32>> mAt;
    };
    // The units of a piece in order, each begun when the beam's clock lets it (the beam runs on from now whatever he does): the frames stood before
    // each (mStands), one that no stand of at most cap frames lets go is -1 and ends it. Returns false when there is one. Cheaper than
    // BeamClearAlong over every start: the beams' places are worked out once.
    bool BeamStands(s32 y, bool half, const std::vector<BeamUnit>& units, s32 cap, std::vector<s32>& stands) const
    {
        stands.assign(units.size(), 0);
        s32 total = 0;
        for (const BeamUnit& u : units)
        {
            total += u.mDur + cap;
        }
        struct Track
        {
            std::vector<s32> mX;
            s32 mWidth = 0;
            s32 mDrift256 = 0;
        };
        std::vector<Track> tracks;
        for (const BeamAt& b : mBeams)
        {
            if (b.mHalf != half || b.mY1 > y || b.mY2 < y - (half ? 30 : 60) || (b.mVel256 == 0 && b.mDrift256 == 0))
            {
                continue;
            }
            Track tr;
            tr.mWidth = b.mX2 - b.mX1;
            tr.mDrift256 = b.mDrift256;
            s32 at256 = b.mX1 * 256;
            s32 vel = b.mVel256;
            s32 pause = b.mPause;
            for (s32 t = 0; t <= total; t++)
            {
                tr.mX.push_back(at256 / 256);
                if (pause > 0)
                {
                    pause--;
                    continue;
                }
                at256 += vel;
                const s32 mid = at256 / 256 + tr.mWidth / 2;
                if ((vel > 0 && mid >= b.mMaxX) || (vel < 0 && mid <= b.mMinX))
                {
                    vel = -vel;
                    pause = b.mEndPause;
                }
            }
            tracks.push_back(std::move(tr));
        }
        const s32 pad = half ? 5 : 10;
        auto clear = [&](const BeamUnit& u, s32 shift)
        {
            for (std::size_t i = 0; i + 1 < u.mAt.size() || (i == 0 && !u.mAt.empty()); i++)
            {
                const std::pair<s32, s32>& a = u.mAt[i];
                const std::pair<s32, s32>& c = u.mAt[std::min(i + 1, u.mAt.size() - 1)];
                const s32 span = c.first - a.first;
                for (s32 f = a.first; f <= c.first; f++)
                {
                    const s32 ax = span > 0 ? a.second + (c.second - a.second) * (f - a.first) / span : c.second;
                    const s32 t = f + shift;
                    for (const Track& tr : tracks)
                    {
                        const s32 bx = tr.mX[static_cast<std::size_t>(t)];
                        const s32 drift = tr.mDrift256 * t / 256;
                        if (bx - drift <= ax + pad && bx + tr.mWidth + drift >= ax - pad)
                        {
                            return false;
                        }
                    }
                }
            }
            return true;
        };
        s32 now = 0;
        for (std::size_t i = 0; i < units.size(); i++)
        {
            s32 w = 0;
            while (w <= cap && !clear(units[i], now + w))
            {
                w++;
            }
            if (w > cap)
            {
                stands[i] = -1;
                return false;
            }
            stands[i] = w;
            now += w + units[i].mDur;
        }
        return true;
    }
    // Whether Abe at x, y may be in a moving beam's way somewhere along its sweep (the ends its middle goes between,
    // half its width and his box either side): only a step at a time in there, timed by BeamClear
    bool BeamSwept(s32 x, s32 y, bool half) const
    {
        for (const BeamAt& b : mBeams)
        {
            if (b.mHalf != half || b.mY1 > y || b.mY2 < y - (half ? 30 : 60) || (b.mVel256 == 0 && b.mDrift256 == 0))
            {
                continue;
            }
            const s32 reach = (b.mX2 - b.mX1) / 2 + (half ? 5 : 10);
            if (x >= b.mMinX - reach && x <= b.mMaxX + reach)
            {
                return true;
            }
        }
        // (and where the map has one whose screen isn't loaded yet: a run planned from the screen before went on
        // into its sweep and could only stop in it. AO's Stock Yards' path 6, come into from Rupture Farms.)
        for (const BeamArea& a : mBeamAreas)
        {
            if (a.mHalf != half || a.mY1 > y || a.mY2 < y - (half ? 30 : 60) || Switch(a.mDisable, true) != 0)
            {
                continue;
            }
            const s32 reach = (kBeamHalfWidth + 10) / (half ? 2 : 1);
            if (x >= a.mX1 - reach && x <= a.mX2 + reach)
            {
                return true;
            }
        }
        return false;
    }
    // Whether a security orb that is still there watches a screen (as NavGraph::CameraOf numbers them)
    bool OrbOnScreen(const NavGraph& nav, s32 camera) const;
    // Where the Paramite of that id is now, as the game has it (null: not seen)
    const ParamiteAt* ParamiteNow(u32 id) const
    {
        const ParamiteAt* found = nullptr;
        for (const ParamiteAt& live : mParamites)
        {
            if (live.mId == id)
            {
                found = &live;
            }
        }
        return found;
    }
    // A drill that runs as the switches are now, on the floor of a scale, whose box reaches over the stretch from x1 to x2 and
    // from a body's height above the floor at y down to it
    bool DrillRunsAt(const Entity& drill, bool half, s32 x1, s32 x2, s32 y) const
    {
        return drill.mKind == EntityKind::eDrill && drill.mHalf == half && SweepRuns(drill) && drill.mX2 >= x1 && drill.mX1 <= x2 &&
               drill.mY2 >= y - (half ? 30 : 60) && drill.mY1 <= y;
    }
    // Whether a drill runs as the switches are now: known from its TLV, so for one that isn't about too
    bool SweepRuns(const Entity& drill) const
    {
        if (drill.mInputs[0] == 0)
        {
            return true;
        }
        const bool active = (Switch(drill.mSwitch) != 0) != (drill.mInputs[1] != 0);
        return active || (drill.mInputs[0] == 1 && drill.mInputs[2] != 0);
    }
    // The drill that reaches Abe standing at a place and runs as things are (or is still on its last stroke), or
    // null. Its width is not in the path's data: 20 either side of its rectangle covers what was measured.
    // crouched: as he is under a low ceiling or a drill that goes over his head
    const Entity* SweepOver(s32 x, s32 y, bool half, bool crouched = false) const
    {
        const s32 tall = (half ? 30 : 60) / (crouched ? 2 : 1);
        for (const Entity& e : mEntities)
        {
            // (11, not 12: the middle of the cell beside a drill's is 12 from its box, and that cell is no part of
            // it. With 12 the hoist a cell from the last drill of the brewery's third Zulag was under it.)
            const s32 reach = e.mX2 - e.mX1 > e.mY2 - e.mY1 ? 20 : 11;
            if (e.mKind != EntityKind::eDrill || e.mHalf != half || x < e.mX1 - reach || x > e.mX2 + reach || y - tall > e.mY2 || y < e.mY1)
            {
                continue;
            }
            const SweepAt* live = SweepOf(e.mId);
            if (SweepRuns(e) || (live && live->mPhase != 0))
            {
                return &e;
            }
        }
        return nullptr;
    }
    // Whether a drill is moving or will be: as its switch is, or still on its last stroke
    bool SweepLive(const Entity& drill) const
    {
        const SweepAt* live = SweepOf(drill.mId);
        return SweepRuns(drill) || (live && live->mPhase != 0);
    }
    const SweepAt* SweepOf(u32 id) const
    {
        for (const SweepAt& s : mSweeps)
        {
            if (s.mId == id)
            {
                return &s;
            }
        }
        return nullptr;
    }
    // Frames of quiet left for talking at (x, y): none while a Slig that walks that floor is on Abe's screen (it
    // turns to a sound it hears there) or faces that way (it shoots at what a Mudokon says, from any distance);
    // else until it gets to the end of its beat and turns. 0 as well when its beat isn't known yet; a big
    // number with no Slig about. screenX1..screenX2: the screen Abe is on.
    static s32 QuietFrames(const std::vector<SligAt>& sligs, const std::vector<SligBeat>& beats, s32 x, s32 y, bool half, s32 screenX1, s32 screenX2)
    {
        s32 quiet = 100000;
        for (const SligAt& slig : sligs)
        {
            const s32 dy = slig.mY - y;
            const s32 dx = slig.mX - x;
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != half || dy > 45 || dy < -45 || dx > 1500 || dx < -1500)
            {
                continue;
            }
            if (dx == 0 || slig.mFacingLeft == (dx > 0) || (slig.mX >= screenX1 && slig.mX < screenX2))
            {
                return 0;
            }
            s32 left = 0;
            for (const SligBeat& beat : beats)
            {
                const s32 by = beat.mY - slig.mY;
                if (beat.mHalf == slig.mHalf && by <= 45 && by >= -45 && slig.mX >= beat.mMinX - 30 && slig.mX <= beat.mMaxX + 30 && beat.mMaxX - beat.mMinX >= 150)
                {
                    // (measured: a beat of 550 pixels takes it 330 frames, so two pixels a frame is on the safe side)
                    left = (slig.mFacingLeft ? slig.mX - beat.mMinX : beat.mMaxX - slig.mX) / 2;
                }
            }
            quiet = left < quiet ? left : quiet;
        }
        return quiet;
    }
    // AE: the frames before any awake Slig of that floor (one that is on it, within 45 of y) has its own point on the screen shown, which
    // is when it sees and hears (Slig.cpp 3455..3769): 0 when one is there now. By its real speed (counted at 3 px a frame, a little
    // fast), its stand timer where it stands out a pause, 8 frames for a turn, and the ends of its beat. A Slig whose beat is not known
    // and that walks away from the screen counts as 0. A word is an act with a length (hello 20, follow me 67, then the Mudokon's first
    // step at 85): it is said only when this is at least that long. The Mines' path 5.
    static s32 QuietForWord(const std::vector<SligAt>& sligs, const std::vector<SligBeat>& beats, s32 y, bool half, s32 screenX1, s32 screenX2)
    {
        s32 quiet = 100000;
        for (const SligAt& slig : sligs)
        {
            const s32 dy = slig.mY - y;
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != half || dy > 45 || dy < -45)
            {
                continue;
            }
            if (slig.mX >= screenX1 && slig.mX < screenX2)
            {
                return 0;
            }
            // (on the east side of the screen it comes in walking west)
            const bool east = slig.mX >= screenX2;
            const s32 edge = east ? screenX2 : screenX1;
            const bool toward = slig.mFacingLeft == east;
            s32 t = 0;
            if (toward)
            {
                t = std::abs(slig.mX - edge) / 3;
            }
            else
            {
                s32 lo = slig.mBeatMin;
                s32 hi = slig.mBeatMax;
                if (hi <= lo)
                {
                    for (const SligBeat& beat : beats)
                    {
                        const s32 by = beat.mY - slig.mY;
                        if (beat.mHalf == slig.mHalf && by <= 45 && by >= -45 && slig.mX >= beat.mMinX - 30 && slig.mX <= beat.mMaxX + 30 && beat.mMaxX - beat.mMinX >= 150)
                        {
                            lo = beat.mMinX;
                            hi = beat.mMaxX;
                        }
                    }
                }
                if (hi <= lo)
                {
                    return 0;
                }
                const s32 end = east ? hi : lo;
                const s32 pause = slig.mPauseLeftNow > 0 ? slig.mPauseLeftNow : (east ? slig.mPauseRight : slig.mPauseLeft);
                t = std::abs(end - slig.mX) / 3 + pause + kSligTurnFaces + std::abs(end - edge) / 3;
            }
            quiet = std::min(quiet, t);
        }
        return quiet;
    }
    std::vector<SlogAt> mSlogs;
    // The sentries about (EntityKind::eSentry): where, whether one listens for the password now, and the password as
    // the buttons that say it
    struct SentryAt final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        bool mListens = false;
        std::vector<u32> mSay;
    };
    std::vector<SentryAt> mSentries;
    // The bells about (EntityKind::eChimeLock): where, whether they know the song, whether he is in them, and the
    // buttons that ring the notes of their code in order
    struct ChimeAt final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mKnowsSong = false;
        bool mPossessed = false;
        std::vector<u32> mRing;
    };
    std::vector<ChimeAt> mChimes;
    // A beast he rides (AO's Elum): where it is and on which path (it stays put on a path he has left), whether he
    // is on it, whether it can be got on now (stood still: not after honey, nor fighting off bees), and whether it
    // has been told to stay where it is. Without one mLive is false; mSwitch is then the switch that brings one (AO's
    // bell hammer: it comes in at the left of the screen), or -1.
    struct MountAt final
    {
        bool mLive = false;
        s32 mX = 0;
        s32 mY = 0;
        s32 mLevel = 0;
        s32 mPath = 0;
        bool mFacingLeft = false;
        bool mRidden = false;
        bool mReady = false;
        bool mStaying = false;
        s32 mSwitch = -1;
        // Its motion, for the trace
        s32 mMotion = 0;
        // After honey or eating it (Brain_1_HoneyAddiction, not fighting off bees): it can't be got on
        bool mEating = false;
    };
    MountAt mMount;
    // The Mudokons of EntityKind::eRingMud about: where, whether one waits for his hello, or listens for its code now,
    // and its code as the buttons that say it
    struct ListenerAt final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        bool mFacingLeft = false;
        bool mWantsHello = false;
        bool mListens = false;
        std::vector<u32> mSay;
    };
    std::vector<ListenerAt> mListeners;
    // He has the ring's power (AO: a ring Mudokon gave it): a chant blows up the bombs on his screen
    bool mRing = false;
    // AO's moving bombs about: where each is now
    std::vector<RockAt> mMovingBombs;
    // AE's moving bombs (and timed mines: the same type), where they are now. Read only by the Barracks' path 14, Secret 20
    std::vector<RockAt> mAeMovingBombs;
    // AO's rocks lying still on a floor, to be picked up (Rock, eOnGround_3): crouched on, he has it
    // (Abe::Motion_21_StandToCrouch). Scrabania's path 4, the one the well's flight knocks out of the sack at 2477,1169.
    std::vector<RockAt> mLooseRocks;
    // AO's bee swarms that are after him (BeeSwarm, chasing him): stung, he can't move until he is dead, and only a run
    // keeps him ahead of them
    std::vector<RockAt> mBeesAfter;
    std::vector<FlierAt> mFliers;
    // Abe has the power to go invisible (from a slap lock) and has not used it yet; he is invisible now (Fleeches
    // and the rest take no notice of him: it lasts a few hundred frames); he has had the power in this path
    bool mInvisCharge = false;
    bool mInvisible = false;
    // He has the Shrykull's power: a chant where he stands turns him into it (Abe::Motion_0_Idle_44EEB0)
    bool mShrykull = false;
    // AE: he has the power to heal (Abe::mHaveHealing, given in Necrum once both trials are done): his chant cures a
    // sick Mudokon. Until then a sick one hears nothing he says and can't be saved (Entity::mSick, CantCure). It is used
    // up by the chant that cures (Abe.cpp: the healing ring, then mHaveHealing false).
    bool mHealing = false;
    // A sick Mudokon (by its TLV) while he has no power to cure it, and not seen cured: nothing can be done with it yet.
    // (Necrum's path 3, the five by the wheels: the walkthrough's "after the trials ... chant to cure your friends". The
    // one chant cures all five and takes the power: from then on they are seen well.)
    bool CantCure(const Entity& e) const
    {
        return e.mKind == EntityKind::eMudokon && e.mSick && !mHealing && !(e.mLive && e.mMood != MudMood::eSick) && !RingGiverHere();
    }
    // A ring giver in the path (only the Brewery has them), for the healing ring (Domain's BreweryHealRings)
    bool RingGiverHere() const
    {
        for (const Entity& e : mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mRingGiver && !e.mGone)
            {
                return true;
            }
        }
        return false;
    }
    // The frames of it that are left (0 when he is not): what is left on its timer and the 140 he takes to come
    // back into sight after (measured: the timer out at f=1727, seen again at 1869)
    s32 mInvisLeft = 0;
    // The frame its timer ran out at (0: it has not)
    u32 mInvisFadeAt = 0;
    bool mInvisEver = false;
    // A lock that gives the power has been slapped and its ring is on its way to him (the bot's own note)
    bool mInvisComing = false;
    // Slurgs: a step on one bursts it, and the noise wakes every Fleech on the screen. Standing still by one is
    // safe: it is the feet coming down that do it.
    std::vector<ScrabAt> mScrabs;
    // AO's bats about: x, y, state (Bat::BatStates: 3 flies its track, 4 after something it touched)
    std::vector<std::array<s32, 3>> mBats;
    // AO: where each of mBats has been, a frame at a time while it flies its track (x, y, game frame), and once it has been
    // seen to come round to where it was, how many frames a round takes (0: not yet). A bat flies a closed track at one
    // speed (Bat.cpp: MoveOnLine along its track lines), so where it will be is where it was a round ago. Kept from frame
    // to frame (GameView::ReadWorld adds to it); a rewind takes back what came after it.
    struct BatLap final
    {
        std::vector<std::array<s32, 3>> mSeen;
        s32 mPeriod = 0;
        // (while its own round is not known: a round known from before (mBatTracks) it is seen to be on, and where on it)
        s32 mTrack = -1;
        s32 mTrackAt = 0;
    };
    std::vector<BatLap> mBatLaps;
    // AO: the rounds known on this path, a frame at a time: a bat is made again each time its screen is come to, and flies
    // the same round, so one seen on it again is known at once (paramonia_temple path 3: back on the screen of the UXB of
    // 2477, the bat's round was not known yet, and it had him while he waited crouched)
    std::vector<std::vector<std::array<s32, 2>>> mBatTracks;
    // Where bat i will be that many frames from now, from its last round: false while its round is not known
    bool BatAhead(std::size_t i, s32 ahead, s32* x, s32* y) const
    {
        if (i < mBatLaps.size() && mBatLaps[i].mPeriod <= 0 && mBatLaps[i].mTrack >= 0 && mBatLaps[i].mTrack < static_cast<s32>(mBatTracks.size()) && ahead >= 0)
        {
            const std::vector<std::array<s32, 2>>& track = mBatTracks[static_cast<std::size_t>(mBatLaps[i].mTrack)];
            if (track.empty() || ahead > static_cast<s32>(track.size()))
            {
                return false;
            }
            const std::array<s32, 2>& at = track[static_cast<std::size_t>((mBatLaps[i].mTrackAt + ahead) % static_cast<s32>(track.size()))];
            *x = at[0];
            *y = at[1];
            return true;
        }
        if (i >= mBatLaps.size() || mBatLaps[i].mPeriod <= 0 || ahead < 0 || ahead > mBatLaps[i].mPeriod)
        {
            return false;
        }
        const BatLap& lap = mBatLaps[i];
        const s32 at = static_cast<s32>(lap.mSeen.size()) - 1 - lap.mPeriod + ahead;
        if (at < 0 || at >= static_cast<s32>(lap.mSeen.size()))
        {
            return false;
        }
        *x = lap.mSeen[static_cast<std::size_t>(at)][0];
        *y = lap.mSeen[static_cast<std::size_t>(at)][1];
        return true;
    }
    // AO's swinging balls (ZBall): x and y as the game has them (its TLV's left and top), the frame of its swing, the frames
    // left on it, frames a swing frame lasts, frames in the swing. It hits what is in its box as it comes to swing frame 5 or
    // 21 (the frame points of every Swinging_Ball animation: x -7..15, y -77..-20 and x -5..17, y -80..-26 of x, y), when it
    // swings through the plane he is in; the other frames it is in front of him or behind.
    struct ZBallAt final
    {
        s32 mX = 0;
        s32 mY = 0;
        s32 mFrame = 0;
        s32 mCounter = 0;
        s32 mDelay = 1;
        s32 mFrames = 1;
        bool mHalf = false;
        // Frames from now to each time it comes to a frame it hits on, up to within: into hits
        void HitsWithin(s32 within, std::vector<s32>& hits) const
        {
            hits.clear();
            const s32 delay = std::max(1, mDelay);
            const s32 frames = std::max(1, mFrames);
            for (s32 k : {5, 21})
            {
                if (k >= frames)
                {
                    continue;
                }
                const s32 d = (k - mFrame + frames) % frames;
                // (into frame k: the rest of this one, then a whole one for each between)
                for (s32 t = d == 0 ? (frames - 1) * delay + std::max(1, mCounter) : (d - 1) * delay + std::max(1, mCounter); t <= within; t += frames * delay)
                {
                    hits.push_back(t);
                }
            }
        }
    };
    std::vector<ZBallAt> mZBalls;
    std::vector<ParamiteAt> mParamites;
    // The live Scrab an entity stands for, or null
    const ScrabAt* ScrabOf(u32 id) const
    {
        for (const ScrabAt& scrab : mScrabs)
        {
            if (scrab.mId == id && id != 0)
            {
                return &scrab;
            }
        }
        return nullptr;
    }
    // Slap locks (their entities) slapped in this path: the switch follows when the ghost gets to its tomb
    // Slap locks that are about and have not been slapped (as the game has it: a slap can land on something else)
    std::set<u32> mLocksIntact;
    // The ends the map gives the Scrabs' beats (x, floor y): a Scrab on its beat turns at the nearest either side
    std::vector<std::pair<s32, s32>> mScrabBoundsLeft;
    std::vector<std::pair<s32, s32>> mScrabBoundsRight;
    // The map's enemy stoppers: x1, x2, floor y, the way they stop (0 left, 1 right, 2 both), their switch (they
    // stop nothing while it is on)
    std::vector<std::array<s32, 5>> mEnemyStoppers;
    // Where the map lets Slogs out once a switch is on: x, floor y, the switch
    std::vector<std::array<s32, 4>> mSlogSpawners;
    // For each of those: the path's own record of it (as mTlvs), and whether it has let out all it has (the map
    // marks it done with then)
    std::vector<const void*> mSlogSpawnerTlvs;
    std::vector<bool> mSlogSpawnersSpent;
    // For each of those: where a Slog is made (the TLV's left edge, not the centre mSlogSpawners has: 12 px off at full scale), 1 if it comes out facing
    // left, and 1 if at half scale (GameView::KennelSpawn). Empty in a world that has none of it: then no stand is worked out by the Slogs' reach.
    std::vector<std::array<s32, 3>> mSlogSpawnAt;
    // The switch that where Abe stands is about to set (an invisible switch sets its own a few frames after he
    // is in it), or -1
    s32 mSoonOn = -1;
    std::set<u32> mLocksSlapped;
    // AO: how often he has run from each Slig of the path's data that woke by him, this visit to the path (the bot's own
    // note, Bot's reflex): once he has, the ways onto its floor near it are with it dead (Domain)
    std::map<u32, s32> mSligsFled;
    // AO: the Sligs he would have to wait for under a hoist (GoToTask, ClimbSortieWaits): in the way of the crossing as one he fled from is,
    // BeatWayTask::Wanted. And the hoists (the cell under) the beat way was asked for from, once each: not asked again, the wait is.
    std::set<u32> mSligsInTheWay;
    std::set<s32> mBeatWayAsked;
    // How often each way out of the path (an index into the graph's exits) has been gone for: the bot's, for the
    // planner (see the cost of an exit)
    std::map<s32, s32> mExitUses;
    // AO: ways (edges of the path) whose flying mines' laps never leave the time to go past them (GoToTask), and the
    // moving bombs (their entities) of that screen: the bot's, for the planner, which has them gone first (rocks,
    // Domain's FlyingMineRocks). The Stock Yards' way back, path 4's four mines circling by the way out at 4711:
    // "Four mines are circling in a pretty cool pattern. If you are good you can take all four out with the 2 rocks".
    std::map<s32, std::vector<u32>> mMineBlocked;
    // AO: the throws at a group of mines (cell, ThrowSpot::Kind) that have been made, and the mines (their switches) each
    // set off (BlowMineTask): the bot's, for the planner, which takes that over what it works out (Domain's MineGroupThrows)
    std::map<std::pair<s32, s32>, std::vector<s32>> mGroupThrowsSeen;
    // Sligs may be taken over from a floor of the other scale (the bot's, for the planner: a last resort, once there is
    // no plan without it, Bot::NoPlanAtAll)
    bool mTakeOverAcross = false;
    // AO, saving them: a pair of Sligs that spare each other as the map has them face is planned for from any screen, not only
    // from theirs or one next to it (the bot's, for the planner: Domain::mFarGuessed, Bot's guessed plans)
    bool mFarGuess = false;
    // AE: a lift a lever's mover sends away, its switch on with the lift ridden off (or sent back by a rewind), may be called back with
    // that lever (switch off and on again, Domain's LiftCalls): the bot's, for the planner, a last resort once Abe has been killed
    // into giving something up in the path and there is no way out without it (Bot::Replan)
    bool mCallLifts = false;
    // AE, saving them, the Brewery's path 5: Sligs the pulses of a wall that flashes did not get (the bot's, Bot::ZapFailed): no more
    // pulses planned at them
    std::set<u32> mZapFailed;
    // AO, saving them: Sligs that faced where a way down lands and never turned while it was waited for (the bot's): that way
    // down is planned with them dead only
    std::set<u32> mSligNeverTurns;
    // Scrabs (their entities) killed in this path, and where one that was shut in behind a gate was left
    std::set<u32> mScrabsKilled;
    std::map<u32, s32> mScrabParked;
    // Turns a Scrab makes after the one it is in when it sees him with its back to him: AO's turn plays the turn its
    // chase asks for as it ends (Scrab::Motion_4_Turn's ToNextMotion), then turns back to him again; AE's stands.
    s32 mScrabTurnsAgain = 0;
    // Fleeches (their entities) that a Scrab has been made to kill in this path
    // Sligs a flying Slig was to get rid of (Domain::FlierTargets) whose grenades did not get them
    std::set<u32> mNoBomb;
    // In the Slig Barracks (barracks or barracks_ender): the rules made for its save_all only hold there (set by the Bot)
    // In SoulStorm Brewery (brewery or brewery_ender): the rules made for its save_all only hold there (set by the Bot)
    // AE save_all in SoulStorm Brewery (set by the Bot before the path is read): a slam door that is open still ends
    // a Slog's stretch, the side it starts on being its own (MarkSlogPens; Zulag 7's third Slog screen)
    bool mOpenGatesPen = false;
    // In FeeCo Depot (feeco_depot or feeco_depot_ender): the same (set by the Bot)
    // In FeeCo Depot's lobby, path 2 (not the ender's), where Secret 26 is: the Sligs in pairs, a screen each (set by the Bot)
    // Spawners of flying Sligs (their entities) that gave none when he waited for one: nothing is planned with
    // a flying Slig of theirs after
    std::set<u32> mNoFlier;
    std::set<u32> mFleechKilled;
    std::vector<SlurgAt> mSlurgs;
    // AE: the flying mines there are now (see BombCycle)
    std::vector<BombCycle::Seen> mBombs;
    // Whether a hop or a drop that ends at x (on a floor at y, facing left or not) in so many frames comes down
    // on one: his feet land nine behind and six ahead of where he ends (measured from the game's footstep
    // points), a Slurg's box is where the game says it is, and it crawls on half a pixel a frame meanwhile
    bool SlurgWhereHeLands(s32 x, s32 y, bool half, bool left, s32 frames) const
    {
        const s32 lo = x - (left ? 6 : 9) - 3;
        const s32 hi = x + (left ? 9 : 6) + 3;
        for (const SlurgAt& slurg : mSlurgs)
        {
            if (slurg.mHalf != half || std::abs(slurg.mY - y) * (half ? 2 : 1) > 14)
            {
                continue;
            }
            // (one whose way is not known yet may go either)
            const s32 back = slurg.mDir > 0 ? 0 : frames / 2 + 1;
            const s32 on = slurg.mDir < 0 ? 0 : frames / 2 + 1;
            if (slurg.mX1 - back <= hi && slurg.mX2 + on >= lo)
            {
                return true;
            }
        }
        return false;
    }
    // Whether a foot put down at x on a floor at y may come down on a Slurg (its box is up to 21 either side of
    // it, the feet land up to 10 from where he is)
    bool SlurgBy(s32 x, s32 y, bool half) const
    {
        for (const SlurgAt& slurg : mSlurgs)
        {
            if (slurg.mHalf == half && std::abs(slurg.mY - y) * (half ? 2 : 1) <= 14 && std::abs(slurg.mX - x) * (half ? 2 : 1) < 34)
            {
                return true;
            }
        }
        return false;
    }
    // Fleeches that are awake (asleep or hanging they are no danger until a noise or their switch wakes them)
    std::vector<RockAt> mFleechesAwake;
    // And the ones asleep: a noise within 150 of one (a footstep that is not a sneaking one) angers it, and two
    // in a row wake it
    std::vector<RockAt> mFleechesAsleep;
    // Where the bird portals that are open now are
    std::vector<RockAt> mPortalsOpen;
    // AE: where the Mudokons' bird portals are whose doves sit waiting for the chant (BirdPortal's IdlePortal_1), x and the
    // floor they sit on (its mHitY). Abe within 75 of one, and 30 of that floor, scares them off (IsScaredAway), and it is
    // gone until its screen is come back to.
    std::vector<RockAt> mPortalsIdle;
    // AO: every bird portal there is that is not open, x and the floor (mHitY): waiting for the chant or opening. Where one is on
    // the screen and not open and not here, its doves are gone (a Slig on the screen, or a shot fired: BirdPortal::IdlePortal_1)
    // and it is not to be chanted at.
    std::vector<RockAt> mAoPortalsIdle;
    // AO: the TLV ids of the bird portals whose birds are not scared away: not an idle one without its doves (IdlePortal_1 scared, then dead until its
    // screen is loaded again). An opening or an open one counts as with its birds (it was not scared).
    std::vector<Guid> mPortalsWithBirds;
    // The TLV ids of the bird portals that are open now (mPortalsOpen says where they are)
    std::vector<Guid> mOpenPortals;
    // The game is changing its screen (its objects are being taken away and made): what is not there is not gone then
    bool mScreenChanges = false;
    std::vector<LiftAt> mLifts;
    // Where each lift was when it was last about
    // What a Slig has to say to each Slig lock, in turn: the numbers of the speak buttons (1 to 8)
    std::map<u32, std::vector<s32>> mLockCodes;
    std::vector<LiftAt> mLiftsSeen;
    // AO: the lift point TLVs of the path: the one a lift stands at has its mTlvSpecificMeaning's 2 set (LiftPoint::StayOnFloor),
    // which is where the game puts it again when its screen is next loaded (Factory's LiftPoint)
    std::vector<const void*> mLiftTlvs;
    // Whether a lift is at one of its stops (a floor at y that x is on). One that isn't about, its screen not
    // being loaded, is where it was last seen, or failing that where it starts.
    // Whether what he carries and throws on this path is meat, not rocks: its sacks are meat sacks (eRockSack, mInputs[1]). Not whether he has any in
    // hand: that is mRocks > 0.
    bool ThrowablesAreMeat() const
    {
        for (const Entity& e : mEntities)
        {
            if (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 1)
            {
                return true;
            }
        }
        return false;
    }
    // x1, x2: the stop's ends. The lift of that shaft is the one that is over the same stretch: another whose
    // shaft only partly overlaps it, higher up or lower down, is not it (the Barracks' path 5: the lift at
    // 3900..3976 and the one at 3850..3926 under it)
    bool LiftAtStop(s32 x1, s32 x2, s32 y, bool startsHere) const
    {
        // (any lift of that column at the stop: one shaft may be over another's in it. Zulag 7, 1412: the lift
        // of 460..620 was taken for that of 980..1140, which stood at 980 the while he waited for it.)
        for (const std::vector<LiftAt>* lifts : {&mLifts, &mLiftsSeen})
        {
            bool column = false;
            for (const LiftAt& lift : *lifts)
            {
                if (std::abs(lift.mX1 + lift.mX2 - x1 - x2) <= 24)
                {
                    if (std::abs(lift.mY - y) <= 4)
                    {
                        return true;
                    }
                    column = true;
                }
            }
            if (column)
            {
                return false;
            }
        }
        return startsHere;
    }
    std::vector<SligAt> mSligs;
    std::vector<Entity> mEntities;
    // The TLV of each entity, for the reader of the game only
    std::vector<const void*> mTlvs;
    // The path they are from
    const void* mPath = nullptr;
    // AE: the brewery's end, where the wheel of switch 100 ("Final Exit") ends the game (WorkWheel::VUpdate)
    // Doors shut for good: one that shuts behind him as he comes out of it, come out of (Door.cpp: close on exit,
    // and the TLV marked). Its left and bottom.
    std::vector<std::pair<s32, s32>> mShutDoors;
    s8 mSwitches[256] = {};
    s32 mRescued = 0;
    // AO, saving them: frames since a rescue that Paramites were fed for was done, under 400 (they are at their meat); else false
    bool mPackBusy = false;
    s32 mKilled = 0;

    // The switches of gates that are taken away for good the first time they open (SlamDoor's delete flag), once
    // seen at the value that opens them: counted as still at it whatever the switch does after. The Mudomo
    // trial's three under the ring, whose switch a self-closing trap door sets back twenty frames later.
    std::map<s32, s32> mGatesGone;
    // The Sligs a grenade is to be thrown at (Domain::GrenadeTargets) with no grenade to be had yet: their switch
    // (HazardSwitch) counts as on, so that their floors are floors like any other until there is one (Bot::Replan)
    std::set<s32> mNoGrenadeFor;
    // (he has had a grenade in this path: its machine is one he gets to)
    bool mBoomReached = false;
    // real: as the game has it now, without counting a slapped lock's switch as on already
    // Whether a Slog is one of a stretch of floor with a bone on it (EntityKind::eSlog): it has eyes for the bone
    // only
    // Whether the Slogs of a stretch (those of the entity's stretch: the same ends and floor) have all left where
    // the map put them and are after him. They come to where he is, and the stretch is theirs no more.
    bool SlogsOut(const Entity& pen) const
    {
        bool any = false;
        for (const Entity& e : mEntities)
        {
            if (e.mKind == EntityKind::eSlog && !e.mGone && e.mInputs[2] == pen.mInputs[2] && e.mInputs[3] == pen.mInputs[3] && e.mInputs[4] == pen.mInputs[4])
            {
                if (!e.mLive || e.mState != 1)
                {
                    return false;
                }
                any = true;
            }
        }
        return any;
    }
    // A screen's stretch of a floor Slogs walk that none of them starts on (GameView's MarkSlogPens): it is theirs as
    // well once any of them is after him. mSwitch: on while none is, or while they are busy with a bone (Switch).
    struct SlogFloor final
    {
        s32 mSwitch = 0;
        s32 mX1 = 0;
        s32 mX2 = 0;
        s32 mFloorY = 0;
        bool mHalf = false;
        // (Brewery, save_all, mOpenGatesPen: the slam doors across that floor, {x, switch, starts shut}: a Slog after
        // him behind one that is shut is no Slog of this stretch's)
        std::vector<std::array<s32, 3>> mGates;
    };
    std::vector<SlogFloor> mSlogFloors;
    // Where Abe is, as last read (AO's Paramite corners, Switch())
    s32 mAbeX = 0;
    s32 mAbeY = 0;
    // Where the map puts Slogs asleep (of the path, whether their screen is loaded or not): a noise on their
    // screen wakes them (Slog.cpp, Brain_1_Idle), so it is crossed at a sneak
    // He is at a run from Slogs that are after him (Bot::MakeSlogFlee, for a few seconds after): their floors are
    // no bar to him then
    bool mFleeing = false;
    // A gas countdown is running (AE: it kills all in the path when it is out)
    bool mGasClock = false;
    std::vector<RockAt> mSlogsAsleepAt;
    // AO: the Slogs the map has asleep, which aren't entities (left out of everything else), for the Slig that sets one on
    // another Slig: woken, it follows him. Zulag 3's first path: "have the Slog follow you to the right. Have him kill the
    // Slig on the other side of the tunnel".
    std::vector<Entity> mAoSlogsAsleep;
    // (their TLVs, for mGone: one killed has its TLV destroyed)
    std::vector<const void*> mAoSlogAsleepTlvs;
    // AO: the foot switches, which aren't entities either (Domain's PlateLures: one that drops a rock on what follows him)
    std::vector<Entity> mAoPlates;
    // For each of those: the path's own record of it (as mTlvs), and whether it is dead (the map marks it so)
    std::vector<const void*> mSlogAsleepTlvs;
    std::vector<bool> mSlogsAsleepGone;
    // AE: where the map has things that fall over and over (FallingItem), whether their screen is shown or not:
    // mX, mY where each starts, mEvery its wait, mFallIn -1 while its switch is off, its box's sides as measured
    // (it is 9 wide at half scale). The ones in mFallers are the ones on the screen shown, with where they are now.
    std::vector<RockAt> mFallersAt;
    // All of them: the ones there now, and the map's for the rest
    std::vector<RockAt> FallersKnown() const
    {
        std::vector<RockAt> all = mFallers;
        for (const RockAt& at : mFallersAt)
        {
            bool live = false;
            for (const RockAt& r : mFallers)
            {
                live = live || (r.mHalf == at.mHalf && std::abs(r.mX - at.mX) <= 3);
            }
            if (!live)
            {
                all.push_back(at);
            }
        }
        return all;
    }
    // AO: the end of the floor of Paramite id (side 0 its left, 1 its right) that it is cornered at, and strikes from:
    // GameView's MarkParamiteCorners. On while nothing is to be feared there (see Switch()). Side 2: on while it is busy
    // (after meat, stung) or dead, wherever it is
    static s32 ParamiteCornerSwitch(u32 id, s32 side)
    {
        return 700000 + static_cast<s32>(id) * 3 + side;
    }
    static s32 SlogFloorSwitch(s32 floorY, s32 column)
    {
        return 800000 + (floorY / 4 % 2000) * 64 + column % 64;
    }
    // A bone on the screen shown, on (or coming down onto) the floor at floorY: what every Slog that is after him
    // on that floor goes for (Slog::FindBone asks where the bone is, not where the Slog is)
    bool BoneShownOn(s32 floorY, bool half) const
    {
        for (const RockAt& bone : mBones)
        {
            if (bone.mShown && bone.mHalf == half && bone.mY <= floorY + 10 && bone.mY >= floorY - 140)
            {
                return true;
            }
        }
        return false;
    }
    bool SlogFed(const SlogAt& slog) const
    {
        if (slog.mChasing && BoneShownOn(slog.mY, false))
        {
            return true;
        }
        for (const Entity& e : mEntities)
        {
            if (e.mKind == EntityKind::eSlog && !e.mGone && e.mInputs[3] > e.mInputs[2] && slog.mX >= e.mInputs[2] - 5 && slog.mX <= e.mInputs[3] + 5 && slog.mY >= e.mInputs[4] - 60 && slog.mY <= e.mInputs[4] + 10 &&
                Switch(e.mSwitch) != 0)
            {
                return true;
            }
        }
        return false;
    }
    s32 Switch(s32 id, bool real = false) const
    {
        if (!real)
        {
            const auto gone = mGatesGone.find(id);
            if (gone != mGatesGone.end())
            {
                return gone->second;
            }
            if (mNoGrenadeFor.count(id) != 0)
            {
                return 1;
            }
        }
        if (id >= 500000 && id < 600000)
        {
            for (const Entity& e : mEntities)
            {
                // (or he has the Shrykull's power: they are zapped as they come. The Rupture Farms return's path 16, the three
                // of 5310..5360,313: "Three Sligs come running in from nowhere so quickly chant to kill them all")
                // (and so are those let out by the rescue of Mudokons, in a path with a Shrykull portal: they come as the power
                // does, the birds still in the air. The same three, of switch 171, which #6002 and #8005 set as they went
                // through portal 8004 for the Shrykull: planned for before the birds were home, the screen was shut to him, and
                // #1003, #4005 and #10000 past it were left.)
                // (its zone's guard, ChaseZoneSwitch: past the zone with the switch still off, it is let out onto him: off then,
                // and on once it is dead or the switch is on already, when that is as before)
                if (e.mKind == EntityKind::eSlig && ChaseZoneSwitch(e.mId) == id)
                {
                    return e.mGone || Switch(e.mSwitch, real) != 0 || mShrykull ? 1 : 0;
                }
                if (e.mKind == EntityKind::eSlig && ChaseSpawnSwitch(e.mId) == id)
                {
                    bool shrykullPortal = false;
                    bool rescue = false;
                    for (const Entity& p : mEntities)
                    {
                        shrykullPortal = shrykullPortal || (p.mKind == EntityKind::eBirdPortal && p.mShrykullCount > 0);
                        rescue = rescue || (p.mKind == EntityKind::eMudokon && p.mSwitch == e.mSwitch);
                    }
                    return e.mGone || Switch(e.mSwitch, real) == 0 || mShrykull || (shrykullPortal && rescue) ? 1 : 0;
                }
            }
            return 1;
        }
        if (id >= 800000 && id < 800000 + static_cast<s32>(mSlogSpawnersSpent.size()))
        {
            // (or set going already, with none of its Slogs about: a Slig taken over has shot them as they came. The Rupture
            // Farms return's path 18.)
            const std::size_t i = static_cast<std::size_t>(id - 800000);
            bool about = false;
            for (const SlogAt& slog : mSlogs)
            {
                about = about || (std::abs(slog.mX - mSlogSpawners[i][0]) <= 600 && std::abs(slog.mY - mSlogSpawners[i][1]) <= 60);
            }
            return mSlogSpawnersSpent[i] || (Switch(mSlogSpawners[i][2], real) != 0 && !about) ? 1 : 0;
        }
        if (id >= 700000 && id < 800000)
        {
            // AO: the corner of a Paramite's floor (ParamiteCornerSwitch). Paramite.cpp, Brain_0_Patrol: one on its own backs
            // off from him to the end of its floor, turns there and strikes once he is within three cells. So the corner is
            // to be feared while it is alive and on that floor on the corner's side of him, and not after meat (Brain_5,
            // which sees nothing else) or stung (Brain_2). Not yet about (its screen not come to): where the map puts it.
            for (const Entity& e : mEntities)
            {
                if (e.mKind != EntityKind::eParamite || (ParamiteCornerSwitch(e.mId, 0) != id && ParamiteCornerSwitch(e.mId, 1) != id && ParamiteCornerSwitch(e.mId, 2) != id))
                {
                    continue;
                }
                if (e.mGone)
                {
                    return 1;
                }
                if (ParamiteCornerSwitch(e.mId, 2) == id)
                {
                    for (const ParamiteAt& p : mParamites)
                    {
                        if (p.mId == e.mId)
                        {
                            return p.mBrain == 5 || p.mBrain == 1 ? 1 : 0;
                        }
                    }
                    return 0;
                }
                const bool left = ParamiteCornerSwitch(e.mId, 0) == id;
                // (and any other on that floor, which he drives the same way: two there go for him together. The Paramonian
                // Temple's path 2: the one of camera 9 backed off ahead of him into camera 8, by the one at the door there)
                for (const Entity& q : mEntities)
                {
                    if (q.mKind != EntityKind::eParamite || q.mGone || q.mHalf != e.mHalf)
                    {
                        continue;
                    }
                    s32 px = q.mX1;
                    s32 py = q.mY2;
                    bool live = false;
                    bool busy = false;
                    for (const ParamiteAt& p : mParamites)
                    {
                        if (p.mId == q.mId)
                        {
                            live = true;
                            busy = p.mBrain == 5 || p.mBrain == 1 || p.mBrain == 3;
                            px = p.mX;
                            py = p.mY;
                        }
                    }
                    // (one up its web, not come down yet, is no matter here)
                    if (busy || (!live && q.mInputs[0] != 0) || std::abs(py - e.mInputs[5]) > 30 || px < e.mInputs[6] || px > e.mInputs[7])
                    {
                        continue;
                    }
                    // (he is elsewhere: where he comes onto the floor is not known, so only one in the corner is feared there.
                    // The Paramonian Temple's path 4: back by the well onto 2513,818 at the far end from the Paramite, which
                    // he had gone past on his way out.)
                    // (at its height anywhere is on it to the Paramite, Paramite::VOnSameYLevel: on the ledge of 540..615,2618
                    // by its floor of 278..453 in the Paramonian Temple's path 6 he drove it back to its wall at 290 from there,
                    // and jumped in front of it at 390 unharmed)
                    const bool feared = std::abs(mAbeY - e.mInputs[5]) > 40 ? px >= (left ? e.mInputs[6] : e.mInputs[4]) && px <= (left ? e.mInputs[3] : e.mInputs[7])
                                                                              : (left ? px < mAbeX : px > mAbeX);
                    if (feared)
                    {
                        return 0;
                    }
                }
                return 1;
            }
            return 1;
        }
        if (id >= 256)
        {
            // (AO: a Slog the map has asleep that an invisible switch wakes, GameView's MarkZoneSlogs: on once it is dead)
            for (const Entity& e : mAoSlogsAsleep)
            {
                if (HazardSwitch(e.mId) == id)
                {
                    return e.mGone ? 1 : 0;
                }
            }
            for (const SlogFloor& floor : mSlogFloors)
            {
                if (floor.mSwitch == id)
                {
                    bool after = false;
                    for (const SlogAt& slog : mSlogs)
                    {
                        bool shutOff = false;
                        for (const std::array<s32, 3>& gate : floor.mGates)
                        {
                            const s32 mid = (floor.mX1 + floor.mX2) / 2;
                            shutOff = shutOff || ((Switch(gate[1]) != 0) != (gate[2] != 0) && gate[0] > std::min(slog.mX, mid) && gate[0] < std::max(slog.mX, mid));
                        }
                        after = after || (slog.mChasing && std::abs(slog.mY - floor.mFloorY) <= 30 && !shutOff);
                    }
                    // (or he is at a run from them: the floor they are after him on is where he runs)
                    return !after || mFleeing || BoneShownOn(floor.mFloorY, floor.mHalf) ? 1 : 0;
                }
            }
            for (const Entity& e : mEntities)
            {
                if ((e.mKind == EntityKind::eMine || e.mKind == EntityKind::eUxb || e.mKind == EntityKind::eMovingBomb) && e.mSwitch == id)
                {
                    return e.mGone ? 1 : 0;
                }
                // (AO: a Paramite up a web whose floor is shut till it is dead, GameView's MarkPlateWebs)
                if (e.mKind == EntityKind::eParamite && HazardSwitch(e.mId) == id)
                {
                    return e.mGone ? 1 : 0;
                }
                // (a security orb that a grenade has got: the switch that stands for it being gone)
                if (e.mKind == EntityKind::eSecurityOrb && HazardSwitch(e.mId) == id)
                {
                    return e.mGone ? 1 : 0;
                }
                // (a drill that a switch sets going, with Slogs put to sleep under it: on once those are all dead)
                if (e.mKind == EntityKind::eDrill && HazardSwitch(e.mId) == id)
                {
                    return SlogsAsleepUnder(e) == 0 ? 1 : 0;
                }
                // (the Slogs of a stretch of floor: on while a bone is on it, or in the air over it)
                if (e.mKind == EntityKind::eSentry && HazardSwitch(e.mId) == id)
                {
                    return e.mGone ? 1 : 0;
                }
                // (AO: a Slig that marks the way out of a tunnel into its beat, GameView's MarkAoTunnelSligs: on once it is dead)
                // (AE, FeeCo: or seen below its floor, let down its trap door: GameView's MarkFeecoDropSligs)
                if (e.mKind == EntityKind::eSlig && HazardSwitch(e.mId) == id)
                {
                    return e.mGone ? 1 : 0;
                }
                if (e.mKind == EntityKind::eSlog && HazardSwitch(e.mId) == id)
                {
                    // (or dropped by a ring, which the map does not mark: Zulag 5's big Slog, whose pen was kept off
                    // after it went down, and the Mudokon over it was not got to)
                    if (e.mGone || mFleechKilled.count(e.mId) != 0)
                    {
                        return 1;
                    }
                    for (const RockAt& bone : mBones)
                    {
                        if (bone.mX >= e.mInputs[2] && bone.mX <= e.mInputs[3] && bone.mY <= e.mInputs[4] + 10 && bone.mY >= e.mInputs[4] - 140)
                        {
                            return 1;
                        }
                    }
                    // (or its Slogs are all out after him, and busy with a bone on the screen shown: the stretch is
                    // empty for as long as that bone lasts. Terminal 4: "get the Sloggie to chase you back to the
                    // previous screen. Throw another bone and roll through the tunnel".)
                    return SlogsOut(e) && BoneShownOn(e.mInputs[4], e.mHalf) ? 1 : 0;
                }
                if (e.mKind == EntityKind::ePantsLocker && e.mSwitch == id)
                {
                    for (const Entity& c : mEntities)
                    {
                        if (c.mKind != EntityKind::eCrawler || c.mGone || c.mInputs[1] != static_cast<s32>(e.mId))
                        {
                            continue;
                        }
                        const bool awake = c.mInputs[0] <= 1 ? c.mInputs[0] == 1 : Switch(c.mInputs[0], true) != 0;
                        const bool open = c.mInputs[2] <= 1 || (Switch(c.mInputs[2], true) != 0) == (c.mInputs[3] != 0);
                        if (awake && open)
                        {
                            return 0;
                        }
                    }
                    for (const SligAt& s : mSligs)
                    {
                        // (not one past a gate that is shut and that its beat ends short of: that is another
                        // stretch of the floor, with its own locker. The Barracks' war room: the one of the locker
                        // at 1337,981 walks 1262 to 1437, and the locker at 1663 is past the gate at 1537.)
                        bool elsewhere = false;
                        for (s32 side = 0; side <= 3; side += 3)
                        {
                            const s32 gx = e.mInputs[side];
                            const bool between = gx != 0 && (gx < e.CentreX()) == (s.mX < gx) && (gx > e.CentreX()) == (s.mX > gx);
                            const bool shut = gx != 0 && (Switch(e.mInputs[side + 1], true) != 0) != (e.mInputs[side + 2] != 0);
                            elsewhere = elsewhere || (between && shut && s.mBeatMax > s.mBeatMin && (gx < s.mBeatMin || gx > s.mBeatMax));
                        }
                        if (!s.mPossessed && !s.mAsleep && !elsewhere && s.mHalf == e.mHalf && std::abs(s.mY - e.mY2) <= 30 && std::abs(s.mX - e.CentreX()) <= kLockerReach)
                        {
                            return 0;
                        }
                    }
                    return 1;
                }
                // (a Slig that a flying Slig is to get rid of: Domain::FlierTargets)
                // (the Sligs over a pull ring's trap doors, GameView's MarkRingSligs: once they are all down)
                if (e.mKind == EntityKind::ePullRing && HazardSwitch(e.mId) == id)
                {
                    for (const Entity& o : mEntities)
                    {
                        if (o.mKind == EntityKind::eSlig && o.mInputs[4] == static_cast<s32>(e.mId) + 1 && !o.mGone && mFleechKilled.count(o.mId) == 0)
                        {
                            return 0;
                        }
                    }
                    return 1;
                }
                if (e.mKind == EntityKind::eSlig && HazardSwitch(e.mId) == id)
                {
                    // (or the grenades did not get it: its floor is then gone onto as any Slig's is)
                    return e.mGone || mFleechKilled.count(e.mId) != 0 || mNoBomb.count(e.mId) != 0 ? 1 : 0;
                }
                if (e.mKind == EntityKind::eHoney && e.mSwitch == id)
                {
                    // (the beast at it, eating)
                    return mMount.mLive && mMount.mEating && std::abs(mMount.mX - e.CentreX()) <= 150 && std::abs(mMount.mY - e.mY2) <= 40 ? 0 : 1;
                }
                if (e.mKind == EntityKind::eFlier && e.mSwitch == id)
                {
                    // (mInputs[0] 0: one that is not to be got rid of, see FeatureKind::eDanger)
                    return e.mGone || mFleechKilled.count(e.mId) != 0 || e.mInputs[0] == 0 ? 1 : 0;
                }
                if (e.mKind == EntityKind::eSwitchLogic && e.mSwitch == id)
                {
                    for (s32 input : e.mInputs)
                    {
                        if (input > 1 && !Switch(input, real))
                        {
                            return 0;
                        }
                    }
                    return 1;
                }
            }
            return 0;
        }
        // (a slapped lock's switch is as good as on: its ghost is on the way, and where the door it opens is
        // is the place to wait for it, not where he stands)
        for (const Entity& e : mEntities)
        {
            if (!real && e.mKind == EntityKind::eSlapLock && e.mSwitch == id && id > 1 && mLocksSlapped.count(e.mId) != 0)
            {
                return 1;
            }
        }
        return id >= 0 ? mSwitches[id] : 0;
    }
    // The Sligs to mind: the ones about, and the ones that will be when their camera loads
    std::vector<SligAt> Threats() const
    {
        std::vector<SligAt> out = mSligs;
        for (const Entity& e : mEntities)
        {
            if (e.mKind != EntityKind::eSlig || e.mGone || e.mSligStart == SligStart::eChaseAndDisappear)
            {
                continue;
            }
            // One from a spawner is only there with its switch on
            if (e.mSwitch > 0 && !Switch(e.mSwitch))
            {
                continue;
            }
            bool seen = false;
            for (const SligAt& s : mSligs)
            {
                const s32 dx = s.mX - e.CentreX();
                const s32 dy = s.mY - e.mY2;
                seen = seen || (dx > -450 && dx < 450 && dy > -80 && dy < 80);
            }
            if (!seen)
            {
                SligAt s;
                s.mX = e.CentreX();
                s.mY = e.mY2;
                s.mHalf = e.mHalf;
                s.mAsleep = e.mState == 1;
                s.mFacingLeft = e.mOp == 1;
                s.mSeen = false;
                // (a Slig of the background that shoots into the foreground, from its TLV (inputs[7]), as it will be when its screen loads: the way over the screens
                // beside it is planned with it. The Scrabanian Temple's path 3, #4006 on the next screen: not known when the leg to its screen was chosen.)
                s.mZShoot = e.mHalf && e.mInputs[7] == 1;
                s.mBeatMin = e.mBeatMin;
                s.mBeatMax = e.mBeatMax;
                s.mId = e.mId;
                s.mZShootDelay = e.mInputs[4] / 100;
                s.mZShots = e.mInputs[4] % 100;
                s.mListens = e.mSligStart == SligStart::eListening;
                s.mFirstPause = e.mInputs[10];
                s.mPauseLeft = e.mInputs[11];
                s.mPauseRight = e.mInputs[12];
                out.push_back(s);
            }
        }
        return out;
    }
    const Entity* Find(u32 id) const
    {
        for (const Entity& e : mEntities)
        {
            if (e.mId == id)
            {
                return &e;
            }
        }
        return nullptr;
    }

    // Observed, not meant: the words of GameSpeak the game has had said lately (its event buffer, read each frame), oldest
    // first, the last kSaidKept of them. Back at an earlier frame (a restore), those read after it are let go, so the list
    // is the same as on a run that never went on past it.
    std::vector<Said> mSaid;
    static const std::size_t kSaidKept = 16;
    // (where in the game's buffer the last read had got to, and at what frame; -1: not read yet)
    s32 mSpeechIndex = -1;
    u32 mSpeechFrame = 0;
    // Who the pad drives now (sControlledCharacter): Abe, or what he has taken over
    Speaker mControlled = Speaker::eAbe;
    // The game's buffer as read at frame (its last event's place, and its 32 events as words): what was said since the last
    // read goes into mSaid
    void NoteSpeech(u32 frame, s32 index, const Word (&events)[32])
    {
        if (mSpeechIndex < 0 || frame < mSpeechFrame)
        {
            while (!mSaid.empty() && mSaid.back().mFrame > frame)
            {
                mSaid.pop_back();
            }
            mSpeechIndex = index;
            mSpeechFrame = frame;
            return;
        }
        for (s32 i = mSpeechIndex, n = 0; i != index && n < 32; n++)
        {
            i = (i + 1) % 32;
            if (events[i] != Word::eNone)
            {
                mSaid.push_back({frame, events[i]});
            }
        }
        if (mSaid.size() > kSaidKept)
        {
            mSaid.erase(mSaid.begin(), mSaid.end() - kSaidKept);
        }
        mSpeechIndex = index;
        mSpeechFrame = frame;
    }
    // Whether word was said at frame or after it (Word::eNone: any word of who's)
    bool SaidSince(u32 frame, Word word, Speaker who = Speaker::eNone) const
    {
        for (const Said& s : mSaid)
        {
            if (s.mFrame >= frame && (word != Word::eNone ? s.mWord == word : SpeakerOf(s.mWord) == who))
            {
                return true;
            }
        }
        return false;
    }
};

} // namespace Bot
