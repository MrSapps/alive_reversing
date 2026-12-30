#pragma once

#include "../Ask/GameNote.hpp"
#include "AbeState.hpp"
#include "World.hpp"
#include "Who.hpp"
#include "ScreenGrid.hpp"
#include <string>
#include <vector>
#include "../../FixedPoint.hpp"
#include "../../ObjectInit/Placement.hpp"
enum class ReliveTypes : s16;

class BaseAliveGameObject;
class BaseGameObject;
class BinaryPath;
namespace relive {
class Path_TLV;
}

// What the two games answer differently, each answer by its name. One object per game (Ao/AoSide.cpp, Ae/AeSide.cpp), each written with its own
// game's enums and classes only: a motion, a brain or a state of the other game can not be spelt there. The reader (GameView) asks Now(); nothing else
// in the bot asks which game it is. May know: World, AbeState, NavInput. Nothing of a level.
namespace Bot {

struct NavInput;
struct Reading;

// The rules of a game's map, for BuildNavInput
struct MapRules final
{
    s32 mCamW = 0; // a screen in world pixels
    s32 mCamH = 0;
    ScreenGrid mGrid;              // how its screens and cells lie in the world
    bool mMapLaps = false;         // the screens have a void between them that he is put across
    bool mHopHighWallRay = false;
    s32 mZBodyScale = 100;
    s32 mStandRoom = 0;
    s32 mFallForgive = 0;
    bool mWalkedOffDrifts = false;   // walked off a floor's end he lands out from under it, by the walk's speed
    bool mThrownAtALedgeHeHangs = false; // a well that throws him to a ledge's edge leaves him with his hands on it: no key is asked
    bool mLedgesAtAnyScale = false;  // a hoist or an edge is taken at either scale
    bool mWellsThrowBySpeed = false; // a well's numbers are speeds (a hundred times over), not a place
    bool mHubDoorsAtAnyScale = false; // a temple's trial and hub doors are gone through at either scale
};

// What a Slig's body does, by its motion (what steering a held one needs to know)
enum class SligDoing : u8
{
    eStanding, // takes any input
    eTurning,
    eWalking,
    eRunning,
    eShooting,
    eLever,
    eAir,      // falling, or landing from a fall
    eHurt,     // knocked back, smashed
    eBusy,     // anything else that has to play out
};

// What a held Slig answers a key with
enum class SligSays : u8
{
    eNothing,
    eRefuses, // a word for a press it can not do (no lever here, a key it has no use for)
    eSpeaks,
};

// What a body does, by its class's own motions or state
enum class BodyDoing : u8
{
    eStands, // it takes any key
    eMoves,
    eSpeaks,
    ePulls, // a lever, a button
    eFalls,
    eHurt, // knocked back, shot, blowing up
    eOther,
};

// The body he drives now, read from the game (GameSide::Held). eAbe: his own, and nothing else is filled
struct HeldBody final
{
    BotCore::Who::Kind mBody = BotCore::Who::Kind::eAbe;
    Guid mTlv; // the TLV it was made from (a spawner's own for one it let out; a fart has none)
    s32 mX = 0;
    s32 mY = 0;
    s32 mVelXFp = 0; // as the game has it (FP::fpValue)
    s32 mVelYFp = 0;
    bool mFacingLeft = false;
    bool mHalf = false;
    BodyDoing mDoing = BodyDoing::eOther;
};

// How far a talk is with who wants to hear a code (a sentry, a lock, a Mudokon that sings)
enum class Talk : u8
{
    eGone,
    eNot,
    eWantsHello,
    eWantsCode,
};

// A Slog kennel whose object is about: the TLV it was made from, how many Slogs it has still to make, and where it makes them
struct KennelNow final
{
    Guid mTlv;
    s32 mMore = 0;
    s32 mX = 0;
};

class GameSide
{
public:
    virtual ~GameSide() = default;
    // The side of the game that runs
    static const GameSide& Now();

    // Abe
    virtual BaseAliveGameObject* Abe() const = 0;
    virtual Move ClassifyMotion(s16 motion) const = 0;
    virtual Through ThroughOf(s16 motion) const = 0;
    virtual bool ChantMotion(s16 motion) const = 0;
    virtual bool PullsUpMotion(s16 motion) const = 0;
    virtual bool LetsDownMotion(s16 motion) const = 0;
    // The beast the pad drives with him on it (null: he is on foot)
    virtual BaseAliveGameObject* Mount() const = 0;
    // What he rides stands still with him on it, and where (false: he rides nothing that stands; asked of the game as it is now)
    virtual bool MountStands(s32& /*x*/, s32& /*y*/) const
    {
        return false;
    }
    // Stands him idle where he was put (the move probe stands him in a cell)
    virtual void StandAbeIdle() const = 0;
    // Crouched and still where he was put, as a roll that has ended there leaves him
    virtual void CrouchAbe() const = 0;
    // How he died when nothing did it, by his motion ("pit", "fall", "gas"; "" when the motion says nothing)
    virtual const char* DeathWithoutObject(s16 motion) const = 0;
    // A Slig's brain is one that knows of him (noticed, heard, chases, shoots)
    virtual bool SligKnowsOfAbe(BaseAliveGameObject& slig) const = 0;
    // The game's ender has begun the ending
    virtual bool GameEnds() const = 0;
    // The switch that ender waits for (-1: it waits for none)
    virtual s32 SwitchOfTheEnd() const = 0;
    virtual s32 Rescued() const = 0;
    virtual s32 Killed() const = 0;

    // Words and Mudokons
    virtual Word WordOf(s32 event) const = 0;
    // The game's buffer of words said: the index of the last one, and all 32 (-1: no buffer)
    virtual s32 WordsSaid(Word (&events)[32]) const = 0;
    virtual MudDoing MudAct(s32 motion) const = 0;

    // The map
    virtual MapRules Rules() const = 0;
    // The frames a trap door that shuts by itself stays open once it is open, given what its TLV says
    virtual s32 TrapDoorOpenFrames(s32 tlvStayOpenTime) const = 0;

    // The rules the core asks by name (each the game's own test, called by the game too)
    // A Mudokon that follows runs into an open portal from this far off
    virtual bool MudokonRunsIntoAPortal(const FP& absDx, const FP& absDy) const = 0;
    // The doves of a portal mind one of this type this near
    virtual bool ScaresDoves(ReliveTypes type, const FP& absDx, const FP& absDy, const FP& scale, const FP& portalScale) const = 0;
    // The cells ahead of him a portal is looked for when he hops, and when he jumps running
    virtual s32 CellsAHopIntoAPortal() const = 0;
    virtual s32 CellsARunJumpIntoAPortal() const = 0;
    // A hand stone shows its screens until a key is pressed at each, and lets him go after the last (Oddysee: the pad's own keys do it)
    virtual bool AStoneIsLeftByAKey() const = 0;
    // He comes up out of a roll at a run and jumps from the next cell (Exoddus: he misses that jump at every start; he stands up and runs up to it)
    virtual bool JumpsOutOfARoll() const = 0;
    virtual bool SlidesIntoAWell() const = 0; // out of a run, with up held while he slides to a stand (IntoWell)
    // A Mudokon hears a word said to it
    virtual bool MudokonHearsSpeech(bool inCurrentCamera, bool deaf) const = 0;
    // Stood at x in a lever's TLV (its left and right edge) and facing that way, the action key pulls it
    virtual bool PullsALeverFrom(s32 x, s32 tlvLeft, s32 tlvRight, const FP& gridStep, bool facingLeft) const = 0;
    // Which game's rules place a thing made from a TLV (ObjectInit)
    virtual Placement::Game PlacementRules() const = 0;

    // A Scrab or a Slog is after him, by its own brain
    virtual bool Hunts(BaseAliveGameObject& creature) const = 0;
    // A Paramite: 1 after him, 2 after meat, 0 neither
    virtual s32 ParamiteHunger(BaseAliveGameObject& paramite) const = 0;
    // How many Mudokons a path accounts for as he comes into it: the game sets its count of the killed to that less the rescued, so whoever was left behind counts as killed (Oddysee:
    // Factory::KillUnsavedMudsAO, the first path of the Stockyards for all of Rupture Farms). 0: the count stays what it was
    virtual s32 AccountsForOnTheWayIn(BinaryPath& path) const = 0;
    // Whom his chant would take over now (null: nobody)
    virtual const BaseAliveGameObject* WhomAChantTakes() const = 0;
    // What he flies now, without which of the path's it is (Exoddus: AeFliers.cpp), and the room it needs
    virtual FlownAt Flown() const
    {
        return {};
    }
    virtual AirRoom AirRoomOf(bool /*fart*/) const
    {
        return {};
    }
    // The body he drives now (Exoddus: AeBodies.cpp)
    virtual HeldBody Held() const
    {
        return {};
    }
    // The beast he rides, dead too while the game has it (Oddysee's Elum; null: there is none)
    virtual BaseAliveGameObject* TheMount() const { return nullptr; }
    // What the beast he rides eats at now and hears nobody for (Oddysee's Elum at its honey; null: it does not)
    virtual const BaseGameObject* WhatHoldsTheMount() const { return nullptr; }
    // Where he has to roll a Mudokon stops as at a wall (Oddysee: Mudokon's WallHit at the height of its head)
    virtual bool MudokonsStopAtLowCeilings() const { return true; }
    // A plan that does away with a mine on his way reckons with those behind it at once (Oddysee, with few to throw at them), else with the next one when he has come to it
    virtual bool CountsTheMinesBehind() const { return true; }
    // How far across a held Glukkon's jump carries it at full scale (0: the game has none)
    virtual s32 GlukkonJump() const
    {
        return 0;
    }
    // The game's own state of the Sligs, hunters, Mudokons and saws, for the log
    virtual void Probe(GameNote& note) const = 0;
    virtual SligDoing SligDoingOf(s16 motion) const = 0;
    virtual SligSays SligSaysOf(s16 motion) const = 0;
    // The key of a held Slig's "get him" (the third word in Oddysee, the fourth in Exoddus)
    virtual u32 SligGetHimKey() const = 0;
    virtual Talk TalkOf(const Guid& tlvGuid) const = 0;
    // What he carries to throw, whether his hand lets go of it this frame, and whether he has the Shrykull's power
    virtual s32 Carried() const = 0;
    virtual bool CarriesMeat() const = 0; // (the kind of the first he took, wherever he is now)
    virtual bool LetsGoOfAThrow() const = 0;
    virtual bool HasShrykull() const = 0;

    // A Slig's gun kicks it back while its trigger is held on: it is let go in each shot
    virtual bool AGunKicksBack() const
    {
        return false;
    }
    // Turns until the gun of the Slig he drives does so if the trigger is still held on then (0 or less: at the end of the shot it is in, or it shoots not)
    virtual s32 GunKicksBackIn() const
    {
        return 0;
    }

    // One that follows him stands still within this many cells of him across, whatever floor he is on
    virtual s32 CellsAFollowerStopsFromHim() const = 0;
    // How many Mudokons come with him at once (Oddysee: while one listens no other answers)
    virtual s32 FollowAtOnce() const = 0;
    // The Slogs asleep are kept by the noise each sleeps through (World::mSlogsAsleepAt), and only one that its own switch sets on him is a hunter in waiting;
    // else each of them is one
    virtual bool SleepingSlogsAreKeptByTheirNoise() const = 0;
    // A thing of the path that only this game has (its TLV), in the world's words; false: nothing the bot knows
    virtual bool ThingOf(const relive::Path_TLV& tlv, Entity& thing) const = 0;
    // The Slog kennels whose objects are about
    virtual std::vector<KennelNow> KennelsAbout() const = 0;
    // The thing of the path that made an object which has none of its own (a Slog its kennel, the nearest one): the id a stopper is named by. Else its own
    Guid MakerOf(ReliveTypes type, const Guid& id, const Guid& tlvId) const;

    // One read of the game into the world: this game's pieces in their order
    virtual void ReadWorld(Reading& reading) const = 0;
};

} // namespace Bot
