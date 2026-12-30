#pragma once

#include "../Planner/Facts.hpp"
#include "../../data_conversion/guid.hpp"
#include <vector>

// The things an action works on, each typed by the game's enum, the TLV's own values (World::Entity has them raw: this is the one place
// that reads those raw numbers, once, into names)
namespace BotCore {

struct Mudokon final
{
    u32 mId = 0;
    std::vector<Cell> mTalkCells; // every cell from which the game has it answer a hello (MudokonListens), none picked
    Cell mCell = -1;              // the cell it is in now (its place in the path's data while the game has not made it)
    bool mAlive = true;
    bool mRescuedNow = false;
    s32 mRescueSwitch = 0;    // the switch the game sets when it is through a portal (0: none), and what hangs on that
    std::vector<u32> mHangs;
    bool mSetsOffRocks = false; // its rescue sets that switch, and what falls on whoever is under it (FallingItem) falls from then on
    bool mTakesOrders = true; // its mood is one to answer and to follow in (not sad, angry, wired or sick)
    bool mSick = false;       // only a chant with the healing power makes it itself again (Heal)
    bool mUpset = false; // angry or sad: sorry makes it itself again
    u32 mTurns = 0;           // the wheel it turns now (its id, 0: none)
    s32 mHomeScreen = -1;     // the screen the path's data has it on: who shares it is called together
    bool mWalksOn = false;    // it can not see: told to follow it walks towards him and on past him, until a word, a wall or a fall stops it
};
struct Portal final
{
    u32 mId = 0;
    std::vector<Cell> mChantCells; // cells of its floor its doves do not mind (BirdPortal::ScaresDoves), nearest first
    std::vector<Cell> mOffCells;   // cells on another screen than its own: its object is made anew when its screen is loaded again
    std::vector<Cell> mFarChantCells; // cells of the other floors of its screen: the chant opens it from there too, and who stands by it runs in
    s32 mX = 0;                    // where it is
    std::vector<Cell> mTakesFrom;  // the cells a Mudokon runs in from once it is open, by the game's rule (BirdPortal::MudokonRunsIn): on other ledges at its height too
};
struct Lever final
{
    u32 mId = 0;
    s32 mSwitch = 0;
    s32 mValueAfterPull = 0;
    std::vector<u32> mHangs; // the things of the path that hang on its switch (their Guid numbers): a saw, a barrier, a trap door, a drill
    s32 mX = 0; // where it hangs, to face it
    s32 mY = 0;
    std::vector<Cell> mSaws; // the cells of the saws its switch sets going, and those the rock it lets go falls on: who walks that floor then is cut up, or under it
    struct Stand final
    {
        Cell mCell = -1;
        bool mFaceLeft = false; // the side he must face there (Abe::LeverUseAt)
    };
    std::vector<Stand> mStands; // every cell inside its rectangle from which the game lets him pull it
    enum class Kind : u8
    {
        eLever,
        eRing,  // on a rope: he jumps up and hangs from it
        eStone, // read with his hand on it: a song
        eBells, // taken over with a chant from anywhere on their screen, and their song rung on them
        eSentry, // a Mudokon with a sling that wants to hear its code, from anywhere on its screen: then it is gone
        eLock,  // a door's lock that wants to hear a Slig say its code
        eRope,  // a lift's rope, pulled from its platform: the lift goes to another of its stops with him (the map's ride, mRide)
        eSinger, // a Mudokon that wants a hello and its code said back, from anywhere on its screen: then it gives the ring's power, pulls the lever by it or brings its lift
        eWheel,  // turned with the up key held, stood before it
        eSpirit, // a lock with a spirit in it, slapped from the cell beside it: then it is broken (Dead of its id), and the spirit is on its way to a door
        eStep,   // a plate or a zone: no key, to be there sets it (WorldView::Steps, not among the levers)
    };
    Kind mKind = Kind::eLever;
    bool mByAnyone = false; // (a plate) a Slog's or a Mudokon's step sets it as his does
    bool mBell = false; // it rings the bell that brings the beast he rides
    bool mBees = false; // it lets the bees of a nest out, and they are after him
    s32 mRide = -1; // (a rope) the map's edge of that ride
    bool mGivesRing = false; // (a singer) it gives him the ring's power
    bool mHidesHim = false;  // (a lock with a spirit) it gives him what makes him unseen: as it is slapped, and once it is broken each time he is on its screen without it
    bool mBroken = false;    // (such a lock) there is nothing more to slap
    std::vector<u32> mLetsOut; // the hunters behind the gate it opens (the numbers of their guids): they come out, some while after
    std::vector<u32> mShutsIn; // the hunters on the floor of the gate it shuts: on one side of it from then on
    Facts mFollow;           // what a timer turns the other way after it (TimerTrigger toggles its outputs), of the switches no lever turns itself: a torch, the door of a hub
    s32 mKennelX = -1;       // where the Slog kennel is that its switch, or one that follows it, sets going (-1: none)
    Facts mNeeds;            // the song has to be learned first
    std::vector<u32> mNotes; // the keys of the song or the code, one after the other (the song's are read from the bells once they are there)
};
// Several switches that set one between them once all of them are on (a syncer, a controller, a door of several switches: its own, World::DoorSwitch)
struct Works final
{
    s32 mSwitch = 0;
    std::vector<u32> mWheels; // those of wheels, as levers
    std::vector<s32> mInputs; // all of them
    std::vector<u32> mHangs;  // what hangs on the one they set
    bool mAtOnce = false;     // one is on only while its wheel turns: they are not set one after the other
    s32 mWithin = 0;          // the turns from the first to the last of them (0: as long as it takes): who is set to one alone has sat down again by then (Mudokon::TurningWheelHelloOrAllYaResponse)
    bool WantsACrew() const { return mWithin > 0 && mWheels.size() > 2; }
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
    bool mComesAgain = false;         // what made it makes another: with this one dead it is not gone for good
    bool mChases = false;             // its data says it comes after whom it has seen (Path_Slig::mChaseAbeWhenSpotted)
    Cell mFloorCell = -1;             // the cell of its floor under where it is (seen now, else its TLV's place), standing or not
    u32 StopperKey() const; // what a never names it by: the number of its TLV's Guid (the Changed fact of what changes it)
    s32 mCamera = -1;                 // the screen it is on (NavGraph::CameraOf), from where it is seen now, else from its TLV's place (a Slig not made yet is not gone)
    s32 mMadeBy = 0;                  // the switch its spawner waits for: it is not there before (0: it is there, or that switch is on)
    s32 mLetOutBy = 0;                // the switch that lets another out each time this one is dead: the game turns it off then (0: there is no other)
    std::vector<u32> mBehind;         // the other live Sligs on its screen that come after it in the game's object list: when it is gone, the first of them can be taken
};
// A creature that runs after him on its floor and can not be driven: a Scrab, a Slog
struct Hunter final
{
    u32 mId = 0;
    Guid mGuid;      // its TLV's own id, by which a never names it
    Cell mCell = -1; // the cell of the floor it is on now, else of its place in the path's data
    bool mEatsMeat = false; // a Paramite: meat is all it wants, while there is some
    bool mEatsBones = false; // a Slog that is awake, where the sacks give bones
    bool mCanBeTaken = false; // a chant takes it over (Exoddus' Scrabs and Paramites)
    bool mOrbWatches = false; // an orb of the screen it stands on is still there: no chant of his takes it from there
    bool mComesOver = false; // it goes over a floor's end after him, and down (Exoddus' Scrabs and Fleeches)
    bool mAsleep = false;   // a Slog that sleeps: to go to it is to wake it, so it is not drawn off
    s32 mComesDownBy = 0;   // it hangs in its web over the floor of mCell: this switch brings it down by itself (0: it is on a floor, or nothing he turns brings it)
};
// A mine that lies on a floor and has not gone off: whoever comes into its cell sets it off
struct FloorMine final
{
    u32 mId = 0;
    Guid mGuid; // its TLV's own id, by which a never names it
    Cell mCell = -1;
};
// A Slog that sleeps where they are kept by their noise (Exoddus): no hunter as long as he sneaks by
struct Sleeper final
{
    u32 mStopKey = 0; // the number of its TLV's Guid: what a never names it by once it has woken
    Cell mCell = -1;
};
// A kennel: it makes Slogs once its switch is on (the game's Slog spawner, while its screen is loaded), so many and no more
struct Kennel final
{
    u32 mId = 0;
    Guid mGuid;      // its TLV's own id, by which a never names it when one of its Slogs was the end
    Cell mCell = -1; // the cell they come out by
    s32 mMore = 0;   // how many it has still to make
    s32 mSwitch = 0; // sets it going
};
// A foot switch that brings rocks down on the floor to one side of it: who comes after him over that floor is under them as he steps on it.
// Or one that lets a ball go that lies to one side of it: it rolls over the switch and on, over whoever is on its floor
struct Plate final
{
    s32 mSwitch = 0;
    Cell mBefore = -1; // the cell beside it on the rocks' (the ball's) side
    Cell mOn = -1;
    Cell mBeyond = -1; // the cell beside it on the other side
    u32 mBall = 0;     // the ball it lets go (Dead(id): it rolls no more), 0: rocks
    u32 mPlugs = 0;    // the number of the Guid of the bee hole the ball's own data has it end in: no swarm comes out of it then
    std::vector<Cell> mFrom; // the cells of its screen beyond it: to a ball's side meat is thrown from there, and he sets out from a floor of another level (the place eThrowFrom of the ball)
};

} // namespace BotCore
