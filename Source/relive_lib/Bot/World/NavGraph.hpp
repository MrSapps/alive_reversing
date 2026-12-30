#pragma once

#include "ScreenGrid.hpp"
#include "MovesTable.hpp"
#include "../../Types.hpp"
#include "../../data_conversion/guid.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Bot {

// A collision line, with the games' line type numbers (eLineTypes)
struct NavLine final
{
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
    s32 mType = 0;
    // The line after it, as a mine on a track goes on (its index in the path's lines; -1: none, or not said)
    s32 mNext = -1;
};

enum class FeatureKind : u8
{
    eHoist,       // mDir: the way Abe must face (0 left, 1 right, 2 either)
    eEdge,
    eSwitchZone,  // a box that sets mSwitch as he stands in it (an invisible switch): mA 0 on, 1 off, 2 other; mB the
                  // frames after which it does
    eDoor,        // mA door id, mB target door id, mDestCamera (and level/path if it leaves the path), mSwitch if it starts closed
    eWellLocal,   // mB its own id, mC, mD: where it throws Abe (world x, y)
    eWellExpress, // mA: the id of the well it comes out of, mB its own id, mDest*
    eDeathDrop,
    eSoftLanding,
    eHazard,      // a mine or the like on the floor: never stood on, hopped over (mB 1: a moving bomb that waits for its
                  // switch, AO's, which a jump over the gap it hangs in goes through; 3: what lets an AO rolling ball go,
                  // hopped over only from a cell and more off it)
    ePathExit,    // walking into it leaves the path, mDest*
    eInvisibleZone, // standing wholly inside it Abe isn't seen
    eLiftStop,    // a floor a lift stops at: its rectangle's top is the floor, as wide as the platform. mA: the
                  // lift starts here, mB its id, mSwitch: a lift mover brings it here once that switch is on,
                  // mC: 1 the ride up ends here, 2 the ride down does (only a lift mover takes it on past)
    eLevelLoader, // the game leaves the path by itself once switch mSwitch is on, mDest*
    eBarrier,     // a slam door, an electric wall...: nothing passes while it is shut. Open when switch mSwitch is
                  // on, or off if mStartClosed is false
    eSweep,       // a drill goes to and fro in its rectangle: the cells it reaches are crossed when it is out of
                  // the way (see GoToTask)
    eTrapDoor,    // floor along its rectangle's top while it is shut. Open while switch mSwitch is on if
                  // mStartClosed, else while it is off
    eSaw,         // AO's meat saw that comes down once each time switch mSwitch is set: what stands under it then
                  // dies. Nothing to the graph: see Domain's Slig drop
    eTeleporter,  // whoever stands in it when its switch mSwitch changes (a lever at it does that) is put in the
                  // one with id mB in camera mDestCamera. mA: its own id
    ePortal,      // a bird portal Abe goes through himself: there once switch mSwitch is on (always if that is 0 or
                  // 1), opened by chanting, hopped into from the side mDir (0 from its left, 1 from its right).
                  // It lets him out at the ePortalExit in camera mDestCamera
    ePortalExit,  // mDir: the side he comes out to (0 left, 1 right)
    eDanger,      // the stretch a flying Slig that can be got rid of goes along: nothing is crossed into it until
                  // the Slig is gone, which the world gives as switch mSwitch
                  // (mA 1: to be got rid of first; 2: along the floor only; 3: down onto it from another floor only)
    eZCover,      // AE: wholly inside it Abe isn't seen by the Sligs that shoot from the background
    eFlyingMine,  // a mine that goes round a track (BombCycle): mX1, mY1 is where it is put; mA the switch that sets it
                  // going, while it waits for it (0: none); mB, mC its pace then, from and up to (x256 a frame)
    ePlate,       // a foot switch: stepping on it does mA to switch mSwitch (0 on, 1 off, 2 the other way), mB 1: whoever does, 0: Abe only
    eBat,         // AO's bats (Bat.cpp): they fly round the track lines by where it is put, and set upon whoever their
                  // way goes through. Hung from a ledge there he is knocked off (the bats in the pits of Scrabania).
    eBombStopper, // where a flying mine that comes to it stops a while (MovingBombStopper): its lap is no steady one
                  // (mA, mB: the frames it waits, at least and at most)
    eStartController, // AO: where a character walked over a camera's edge is put when there is no floor within 40 of
                      // his height there: the first floor in its rectangle's height (BaseAliveGameObject::VSetXSpawn)
    eWeb,         // AE: a line of web a Paramite climbs (ParamiteWebLine): its rectangle is at its foot
};

// Something in the map that changes where Abe can go. From the path's TLVs, see GameView.
struct NavFeature final
{
    FeatureKind mKind = FeatureKind::eHoist;
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
    bool mHalf = false;
    // Works at either scale (AO's hoists)
    bool mAnyScale = false;
    s32 mDir = 2;
    s32 mA = 0;
    s32 mB = 0;
    s32 mC = 0;
    s32 mD = 0;
    s32 mSwitch = 0;
    bool mStartClosed = false;
    // A door that takes away what he has on him to throw (Path_Door::mClearThrowables)
    bool mTakesThrowables = false;
    // A barrier that is a wall while it is shut (a slam door): a rock comes back off it
    bool mSolid = false;
    // A trap door of ones that take turns for good (TrapCycle): a floor some of the time whatever is done, so no switch
    // value it waits for: its cells are timed as a drill's are (GoToTask::SweepsClear)
    bool mCycles = false;
    // A barrier that kills what touches it (an electric wall): its beam is at mX1
    bool mBeam = false;
    s32 mDestLevel = -1;
    s32 mDestPath = -1;
    s32 mDestCamera = -1;
    // A well goes one way while its switch is off and another while it is on. The fields above are for off; these
    // are for on: the place a local well throws to, or the well an express well leads to (its id, its camera, and
    // its level and path if that is not this one)
    s32 mOnA = 0;
    s32 mOnC = 0;
    s32 mOnD = 0;
    s32 mOnDestLevel = -1;
    s32 mOnDestPath = -1;
    s32 mOnDestCamera = -1;
    // A well's places to throw to (mC, mD, mOnC, mOnD) are speeds instead, a hundred times over, that he is shot out at
    // (AO's wells, Abe::Motion_79_WellShotOut: 1.8 a frame less going up, as any fall coming down)
    bool mThrowSpeed = false;
    // ...and a local well's speeds he is shot out at come into it from an express well (Abe's mSnapAbe)
    s32 mExitC = 0;
    s32 mExitD = 0;
    // The camera it is in (its number), and a name that stays the same from run to run
    s32 mCamera = 0;
    // and where that camera is, as NavGraph::CameraOf numbers them (-1: not said)
    s32 mCell = -1;
    u32 mId = 0;
    // The TLV's own id (see Entity::mGuid)
    Guid mGuid;

    bool Contains(s32 x, s32 y) const
    {
        return x >= mX1 && x <= mX2 && y >= mY1 && y <= mY2;
    }
};

// The ways through the air FartFlight::Route has found for a path's input, by what it was asked (the ends, the reach, the
// gates). They depend on nothing else: the input's lines and features don't change once its graph is built, and the
// planner asks the same ones on every replan (BrewMachines: most of a replan's time on a path with brew machines). A
// copy starts empty (a copy is made to be changed: Domain's shifted copies).
// A fall this far kills (at full scale)
static const s32 kDeadlyFall = 180;

struct NavRouteMemo final
{
    struct Result final
    {
        bool mFound = false;
        s32 mLength = 0;
    };
    NavRouteMemo() = default;
    NavRouteMemo(const NavRouteMemo&)
    {
    }
    NavRouteMemo& operator=(const NavRouteMemo&)
    {
        return *this;
    }
};

struct NavInput final
{
    // (AO) The path has a KillUnsavedMuds TLV: its count (0: none). As its camera loads the game sets the killed
    // count to this less the ones rescued (Factory::KillUnsavedMudsAO): the ones left in the level before it
    s32 mKillUnsaved = 0;
    // The run saves Mudokons (Bot::SavesMudokons): AE ways only such a run takes are in its graph, and in no other
    // run's (the hop that hangs from a ledge and lets go, into the Mines' Secret 6)
    bool mSaves = false;
    // FeeCo Depot (or its ender): the AE save_all rules made for it only hold there (set by the Bot)
    // The Barracks (or its ender): the AE save_all rules made for it only hold there (set by the Bot)
    // SoulStorm Brewery's path 6, Zulag 7: the rules made for its save_all only hold there (set by the Bot)
    // SoulStorm Brewery's path 2, Zulag 2: the same (set by the Bot)
    // (AE: a lift mover's stop as LiftMover.cpp has it, a middle one short of the end: the end's feature, that stop's.
    // Taken for the runs that save Mudokons only.)
    std::vector<std::array<s32, 2>> mMoverStops;
    // How high above his feet a ceiling has to be for Abe to stand up from a crouch (AE's Is_Celling_Above: 45; AO's
    // Motion_19_CrouchIdle looks 60 up)
    s32 mStandRoom = 45;
    // A fall longer than this is counted that much shorter before it is held up against what kills (AO's Motion_3_Fall:
    // the line he fell from is put 240 nearer, so a fall of 417 lands as 177 and is lived through; AE: 0, none)
    s32 mFallForgive = 0;
    // Walked off the end of a floor he keeps the walk's speed all the way down and lands out from under it (AO); else he comes straight down
    // (AE, measured with bot_moves in the Mines' path 1: off 812,620 over a gap of 50 he stood at 837,720 under it)
    bool mWalkedOffDrifts = false;
    // Thrown out of a well to where a ledge's edge can be caught, he ends with his hands on it and no key pressed (AE's Abe::Motion_3_Fall, which a well's throw
    // ends in: measured with bot_moves in the Mines' path 2, the wells that end at 3662,1960). The ways through such a well are hung ones (NavEdge::mHung)
    bool mThrownAtALedgeHeHangs = false;
    // A beast to ride can be in this path (AO's Elum): the cells get riding twins (NavNode::mRide), with the ways it
    // goes, and edges on and off it
    bool mRide = false;
    // ...and the path gives him one: a bell that brings it, or one that stands there (else it only comes in with him on it)
    bool mGivesABeast = false;
    // A flying mine's lap is taken from its track of the map as soon as its pace is, on foot too: not watched (AO's,
    // where one a lever has just set going is to be got away from before it is round: Scrabania's path 7. AE's are
    // watched on foot, as its timing was tuned for that.)
    bool mMapLaps = false;
    // A hop meets a wall only at its full height (AO's Abe::Motion_30_HopMid tests the one ray, 50 up; AE's tests 20 up
    // too): over the top of a wall that comes down to below his knees. Scrabania's path 9, off the rock at 1529,217 over
    // the wall at 1576 (196..267) to the arch at 1581,257.
    bool mHopHighWallRay = false;
    // The path it is of, and its level (-1: not said)
    s32 mPath = -1;
    s32 mLevel = -1;
    // The moves the game made there (MovesTable), when it has been measured
    bool mMeasured = false;
    std::vector<MadeMove> mMade;
    // How wide Abe's box is to the background Sligs' cover against AE's, in hundredths: the widths ZCovered is given
    // are AE's (13 a side standing). AO's is some 22 a side (Abe::VGetBoundingRect as Bullet::InZBulletCover tests it):
    // the Scrabanian Temple's path 1, shot "in cover" at 5560 by the rock of 5555..5600.
    s32 mZBodyScale = 100;
    // The size of a camera in world units, to tell which camera a point is in
    s32 mCamW = 375;
    s32 mCamH = 260;
    // How the screens and the cells lie in the world (the game's own, GameSide::Rules)
    ScreenGrid mGrid;
    // The screens the path has, as NavGraph::CameraOf numbers them (empty: not said). The game moves him to another screen only where there is one
    std::vector<s32> mScreens;
    // ...and the number each of them has in the path (what a way into the path names: NavFeature::mDestCamera)
    std::vector<s32> mScreenNumbers;
    std::vector<NavLine> mLines;
    std::vector<NavFeature> mFeatures;
    // The path has a Brew machine: mines go a cluster at a time there (a fart's blast is wide), not one by one
    bool mBrew = false;
};

enum class EdgeKind : u8
{
    eWalk,
    eFall,      // walk off the end of the floor and land below
    eHop,       // a standing hop, three cells
    eRunJump,   // a running jump over a wider gap, from three cells before where it leaves the floor (mX)
    eLift,      // ride the lift from one of its stops to another
    eRoll,      // a step that only fits crouched: under a low ceiling or a wall that stops short of the floor
    eHoistUp,
    eHoistDown,
    eDoor,
    eWell,
    eTeleport,  // pull the lever of the teleporter he stands in: he is put in the one it leads to
    ePortal,    // chant the bird portal open and hop into it: he comes out of its exit
    eMount,     // get on the beast that stands in this cell (AO's Elum): from a cell to its riding twin
    eDismount,  // get off it: from a riding cell to its cell on foot, the beast left standing there
};

const char* EdgeKindName(EdgeKind kind);

struct NavEdge final
{
    s32 mFrom = 0;
    s32 mTo = 0;
    EdgeKind mKind = EdgeKind::eWalk;
    // Rough frames to take it
    s32 mCost = 0;
    // The feature that makes it, or -1
    s32 mFeature = -1;
    bool mLeft = false;
    // A running jump: the cell it takes off from
    s32 mX = 0;
    // Running jumps one after the other with no stop between: where the second and the third take off (0: none).
    // Only for when something is after him (Bot::EdgeCostFn).
    s32 mX2 = 0;
    s32 mX3 = 0;
    // An edge that goes through a well (stood in, or fallen into): the well's feature, and the value its switch
    // has to have for the well to go this way (-1: either)
    s32 mWell = -1;
    s32 mWhen = -1;
    // The hazard (its feature) that has to be gone before it can be taken: a mine in the cell it leads into
    s32 mClear = -1;
    // A running jump whose run-up (a measured move: or what he runs over from where he comes down to where he stands) goes over a hazard that can be got rid of (its feature): the edge's mClear, when
    // neither end has one of its own
    s32 mRunUpClear = -1;
    // All the hazards a measured move runs over on the floor, before he takes off and after he comes down (their features): each has to be gone, mClear is one of them or that of an end
    std::vector<s32> mMinesOnIt;
    // How many of those still lie there besides mClear (gone: the features that are no more)
    s32 MinesBeside(const std::vector<s32>& gone) const;
    // The other barriers (features) in the cell a walk crosses besides mFeature, the one the edge's condition carries (two electric walls of different
    // switches stand on the Rupture Farms return's path 18 at 278..303): each must be open as well. Domain makes them preconditions, Bot::EdgeCostFn
    // refuses while one is shut
    std::vector<s32> mMoreBarriers;
    // The lift stop (its feature) over whose shaft it jumps: only while the lift is away from it
    s32 mShaft = -1;
    // A fall off a floor's end under something too low to walk off under: crouched first, and rolled off
    bool mCrouched = false;
    // A hoist up that ends facing an electric wall (its feature) in the next cell: only while that is off. He
    // reaches into it as he pulls himself up and is fried (the Barracks' first path, at 1812,1660).
    s32 mFence = -1; // (or a jump over the floor with a slam door on it)
    s32 GateOn() const { return mFence >= 0 ? mFence : mFeature; } // the thing that shuts it, where one does (the hoist a jump ends at is another feature)
    // A fall that ends hung from a ledge under where he went off, not stood on the floor it is the end of
    bool mHung = false;
    // A hop to a ledge his hands catch and let go of: he comes down on the floor under it (reckoned so, or made so by the game)
    bool mLetsGo = false;
    // A fall the game made by a step off the floor's end, where a roll or a run off that end ends on another floor: only a step takes it
    bool mOnlyWalked = false;
    // A fall or a hoist down that lands on a trap door (its feature): only while that is shut, open he goes on down
    // through it (Zulag 9's second executive office: off the platform at 1237,1400 onto the door of 192, open)
    s32 mOnTrap = -1;
    // A teleporter that a plate in it sets off: he need only come on to the plate
    bool mByAPlate = false;
    // And that plate is set off by whoever steps on it, a Slig too, not by Abe alone
    bool mByAnyone = false;
    // The game has made it, and mCost is the turns it took him from a stand to a stand
    bool mMeasured = false;
    // (a hop, a fall or a jump the game has made) Where he comes down: from there to the far cell he is on its floor
    s32 mLandX = 0;
};

// A grid cell of floor Abe can stand on
struct NavNode final
{
    s32 mX = 0;
    s32 mY = 0;
    s32 mLine = 0;
    bool mHalf = false;
    bool mHazard = false;
    // The hazard is one that can be got rid of (a mine, with a rock): its feature, or -1
    s32 mClear = -1;
    // A drill reaches Abe here (its feature), or -1
    s32 mSweep = -1;
    // A drill goes to and fro over Abe's head here (its feature), or -1: he is safe under it crouched, so the
    // cell is one to roll through (mLow), and to stand up in only when the drill is away or stopped
    s32 mSweepHigh = -1;
    // A ceiling too low to stand under
    bool mLow = false;
    // Low only for that drill: who knows when it is away, or still, stands here
    bool mLowByADrill = false;
    bool StandsUp() const { return !mLow || mLowByADrill; }
    // On a lift's platform when it is at this stop (the stop's feature), or -1
    s32 mLiftStop = -1;
    // On a trap door (its feature), or -1: floor only while it is shut
    s32 mTrapDoor = -1;
    // In an invisible zone: not seen there
    bool mHidden = false;
    // The same for one who stands still in it (his box is narrower then)
    bool mHiddenStill = false;
    // Standing here he is wholly in a Z cover: the Sligs in the background don't see him
    bool mZCover = false;
    // Crouched here he is: under something too low to stand behind
    bool mZLow = false;
    // A cell as it is ridden (NavInput::mRide): its ways are the beast's, and mTwin is the same cell on foot (for one on
    // foot: its riding twin, or -1). Riding cells come after all the others and are never found by NodeAt/NodeOnLine.
    bool mRide = false;
    s32 mTwin = -1;
    s32 mFirstEdge = 0;
    s32 mEdgeCount = 0;
};

struct NavExit final
{
    // Where to stand, or -1 for one that needs no place (a level loader)
    s32 mNode = 0;
    s32 mFeature = 0;
};

// ThrowArc's flights in one path (ThrowArc.cpp)
struct ThrowMemo;

// One ride of what goes on rails (Exoddus' mine car), measured in the game: from the spot it stood on, with these keys held, it stood again on that one
struct NavRide final
{
    s32 mFromX = 0;
    s32 mFromY = 0;
    u32 mKeys = 0;
    s32 mToX = 0;
    s32 mToY = 0;
};

// What a beast he has taken over did with a row of keys, asked of the game (Bot/Ask/BeastSurvey): the switch it turned. Each leg is a walk to a place
// across the screen (mTo) or keys held until it stands again
struct NavErrand final
{
    struct Leg final
    {
        u32 mKeys = 0;
        s32 mTo = -1;       // (a walk: the x it is to come to)
        bool mLeft = false;
        bool mTwice = false; // (the keys once more, once it stands again: a jump in place turns it round)
        bool mTap = false;   // (the keys are let go at once: one step, not all the way)
        s32 mWait = 0;       // (so many turns it stands first: rocks fall where it hops)
    };
    u32 mBeast = 0;
    s32 mSwitch = 0;
    std::vector<Leg> mLegs;
};

// What held up a body that flew and is no line of the path (Bot/Moves/FlyerPilot), while the path's gates were as this number of them says
struct NavAirBar final
{
    bool mFart = false; // (a flying Slig is bigger and is stopped by other things)
    u64 mSwitches = 0;
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
};

// Where Abe can stand in a path and how he gets from one place to the next. Built from the lines and features alone:
// it is a guess at what the game allows, which the bot corrects by doing (see Bot::LearnEdge).
class NavGraph final
{
public:
    // A ceiling too low for him to stand under (what the games look for before letting Abe stand up)
    bool CeilingOver(s32 x, s32 y, bool half) const;
    void Build(const NavInput& input);
    // AO, full scale: a let go from a hang onto a floor drop under the ledge kills him (forgive: NavInput::mFallForgive)
    static bool AoHangDropDeadly(s32 drop, s32 forgive);

    // To the next cell of the floor on his feet: under a drill too, for who knows when it is still
    bool IsAStep(const NavEdge& edge) const
    {
        const NavNode& from = mNodes[static_cast<std::size_t>(edge.mFrom)];
        const NavNode& to = mNodes[static_cast<std::size_t>(edge.mTo)];
        return edge.mKind == EdgeKind::eWalk || (edge.mKind == EdgeKind::eRoll && (from.mLowByADrill || to.mLowByADrill) && from.StandsUp() && to.StandsUp());
    }
    const std::vector<NavNode>& Nodes() const
    {
        return mNodes;
    }
    const std::vector<NavEdge>& Edges() const
    {
        return mEdges;
    }
    // A way the game has shown and the map did not have (where a drop or a jump of its really comes down): it is one of the map's from now on. False: it has it
    bool Learn(const NavEdge& edge) const;
    bool HasShown(s32 edge) const { return static_cast<std::size_t>(edge) < mShown.size() && mShown[static_cast<std::size_t>(edge)]; } // the game took him over that edge
    // A number about the map that is worked out once, until a way is learned (index: of which edge, feature or cell)
    enum class Known
    {
        eWalksToo,   // an edge (ViewWays)
        eFallsBeforeAWall,
        eSpotAcross, // a feature (PortalWay)
        eSpotDown,
        eHopFrom,    // an edge (PortalWay)
        eStretch,    // a cell (Drops)
        eLedge,      // a cell (Hang)
        eHoistsDown, // a cell (WayLine)
    };
    s32 Once(Known what, s32 index, const std::function<s32()>& work) const
    {
        const auto known = mOnce.find({what, index});
        return known != mOnce.end() ? known->second : mOnce[{what, index}] = work();
    }
    // No way takes this edge any more, nor another of the same passage (the same portal, the same drop between two floors)
    void Shut(s32 edge);
    // Every barrier that stands on the floor at y between the two, in feature order (BarrierBetween is the first of them)
    std::vector<s32> BarriersBetween(s32 xa, s32 xb, s32 y, bool half) const;
    // Every passage that was shut costs again what the map made it cost
    void OpenAgain();
    // The rides measured from a spot (Bot/Ask/TrackSurvey): what the game answered, kept with the map of the path
    const std::vector<NavRide>& Rides() const
    {
        return mRides;
    }
    bool RidesKnownFrom(s32 x, s32 y) const
    {
        return std::find(mRideSpots.begin(), mRideSpots.end(), std::make_pair(x, y)) != mRideSpots.end();
    }
    void NoteRides(s32 x, s32 y, const std::vector<NavRide>& from) const
    {
        mRideSpots.push_back({x, y});
        mRides.insert(mRides.end(), from.begin(), from.end());
    }
    // The errands of a beast, with the switches the path had when it was asked (a number of them): with others it is asked again
    const std::vector<NavErrand>& Errands() const { return mErrands; }
    bool ErrandsKnownOf(u32 beast, u64 switches) const { return std::find(mErrandsAsked.begin(), mErrandsAsked.end(), std::make_pair(beast, switches)) != mErrandsAsked.end(); }
    // A plan has that beast do something and nothing is known of what it can: it is asked when he is on its screen (0: none)
    void WantErrands(u32 beast) const { mErrandsWanted = beast; }
    u32 ErrandsWanted() const { return mErrandsWanted; }
    void NoteErrands(u32 beast, u64 switches, const std::vector<NavErrand>& found) const
    {
        mErrandsAsked.push_back({beast, switches});
        mErrands.erase(std::remove_if(mErrands.begin(), mErrands.end(), [beast](const NavErrand& e) { return e.mBeast == beast; }), mErrands.end());
        mErrands.insert(mErrands.end(), found.begin(), found.end());
    }
    const std::vector<NavAirBar>& AirBars() const { return mAirBars; }
    void NoteAirBar(const NavAirBar& bar) const
    {
        const bool known = std::any_of(mAirBars.begin(), mAirBars.end(), [&bar](const NavAirBar& b) { return b.mFart == bar.mFart && b.mSwitches == bar.mSwitches && b.mX1 == bar.mX1 && b.mY1 == bar.mY1 && b.mX2 == bar.mX2 && b.mY2 == bar.mY2; });
        if (!known)
        {
            mAirBars.push_back(bar);
        }
    }
    // The rides hold only while the same switches keep their gates shut on the rails: with others they are asked again
    void RidesHoldWhileShut(const std::vector<s32>& switches) const
    {
        if (mRideGates != switches)
        {
            mRideGates = switches;
            mRideSpots.clear();
            mRides.clear();
        }
    }
    const std::vector<NavExit>& Exits() const
    {
        return mExits;
    }
    const NavInput& Input() const
    {
        return mInput;
    }

    // AO: hung under the ledge of this cell he is where bats fly (the boxes of their track lines): a hoist up to it is
    // one they knock him off (Build's bat boxes)
    bool BatHung(s32 node) const;
    // Two lift stops of one shaft
    static bool SameShaft(const NavFeature& a, const NavFeature& b);
    // How far over its floor an invisible zone has to begin to hide him moving or stood still. AO, saving them: all of
    // his box has to be in it (55 walking, 52 stood; crouched 34). Otherwise the old 40
    // Whether an express well takes him out of the path on its off side (on false) or its on side (on true). A well on the switch that is
    // always on (1) never takes its off side; on its on side it needs a switch (above 0) and a path there.
    static bool WellLeadsOut(const NavFeature& well, bool on)
    {
        return well.mKind == FeatureKind::eWellExpress && (on ? well.mSwitch > 0 && well.mOnDestPath >= 0 : well.mSwitch != 1 && well.mDestPath >= 0);
    }
    static s32 ZoneTall(const NavInput& in, bool moving)
    {
        return in.mSaves ? (moving ? 55 : 52) : 40;
    }

    // The edge's kind by name, "ride " before it for a way the beast he rides goes
    std::string EdgeName(const NavEdge& edge) const;

    // The cell at a world position standing on a floor near y, or -1
    s32 NodeAt(s32 x, s32 y, bool half, s32 yTolerance = 20) const;


    // Edge cost in frames, or negative for one that can't be taken now
    using EdgeCost = std::function<s32(const NavEdge&)>;
    // The side he has to face to take it: 0 right, 1 left, -1: it does not matter (a lift, a door, a hoist he takes from either side)
    s32 SideOf(const NavEdge& edge) const;
    // The turns a turn round took in the game (0: not measured there, it costs nothing)
    s32 TurnsRound(bool half) const { return mTurnsRound[half ? 1 : 0]; }
    // The turns a cell took one who ran on over it (0: not measured there)
    s32 TurnsOfACell(bool half) const { return mTurnsOfACell[half ? 1 : 0]; }
    // The cheapest way from a node to any node isGoal accepts, as edge indices, turning round where the next edge is to the other side. False if there's none.
    bool FindPath(s32 from, const std::function<bool(s32)>& isGoal, const EdgeCost& cost, std::vector<s32>& edges, s32* totalCost = nullptr) const;
    bool FindPath(s32 from, s32 to, const EdgeCost& cost, std::vector<s32>& edges, s32* totalCost = nullptr) const;
    std::vector<s32> CostsFrom(s32 from, const EdgeCost& cost) const; // of the cheapest way to every cell (-1: there is none)


    // Whether an edge can only be taken while a switch has a value (through a slam door, an electric wall, a door
    // that starts shut): which switch, and the value that lets Abe through. A mine that has to be gone first is asked for before what stands behind it (ofItsMineToo)
    bool Condition(const NavEdge& edge, s32* switchId, s32* openValue, bool ofItsMineToo = true) const;
    bool OnPlate(const NavFeature& plate, s32 x, const NavNode& floor) const;
    // A plate of the barrier's switch on the floor just before the solid barrier of a walk, on the side the walk comes from
    bool IsPlateBefore(const NavFeature& plate, const NavEdge& edge) const;
    // How many of these turn the switch the other way before he is at the barrier: all of them, or (who: he stands on that floor) those he has not stepped on yet
    s32 TurnsBefore(const NavEdge& edge, const NavNode* who) const;


    // The floor a point over it would land on: line index or -1, with the y there
    // fallDistance is how far the fall is (AO's cameras have gaps between them that a fall skips)
    s32 FloorBelow(s32 x, s32 y, bool half, s32* floorY, s32* fallDistance = nullptr) const;
    // The nearest floor above a point, at least minRise higher
    s32 FloorAbove(s32 x, s32 y, bool half, s32 minRise, s32* floorY) const;
    // The cell centre one step left (dir -1) or right (1) of a cell: AO skips the gap between two cameras
    s32 StepX(s32 x, s32 dir, bool half) const;
    s32 FloorNear(s32 x, s32 y, bool half, s32 tolerance, s32* floorY) const;
    // What a running jump up a hoist from a stand costs (AddRunJumps): one more than the others of its kind, by
    // which it is told from them. It is a way of getting off a floor in a hurry, and not the crossing a plan
    // names where there is another (Domain).
    static const s32 kStandJumpCost = 401;
    // AO: a running jump from further back along the floor than its run-up (500 + the cells back): only in a hurry
    static const s32 kRunBackCost = 500;
    // A running jump off a floor's end down to a floor under it: dear, the way only at a run from Slogs
    // What a hop down further than the measured ones costs on top (AE's background: NavGraph.cpp, kDropFloor)
    static const s32 kFarHop = 4000;
    s32 CameraOf(s32 x, s32 y) const;
    // His box (from x + lo to x + hi, `tall` up from the floor at y) is wholly inside a Z cover
    bool ZCovered(s32 x, s32 y, s32 lo, s32 hi, s32 tall) const;

    std::string Text() const;
    std::string WhyOf(const NavEdge& e) const;
    // A fall he goes into by a roll: crouched first, or from under a low ceiling
    bool IsRolledOff(const NavEdge& edge) const;
    // A hop off the end of a floor: how far down he is when `out` out from where he hopped (kHopDrop, measured)
    static s32 HopDropAt(s32 out, s32 scale);
    // AO: whether a hop off the end of the floor at x,y the way dir says keeps his feet over the top of a sweep's stroke all the way
    // over it (a meat saw comes down from where it rests, never up past it)
    static bool HopClearsSweep(s32 x, s32 y, s32 dir, const NavFeature& sweep, s32 scale);
    static s32 GridStep(bool half)
    {
        return half ? 13 : 25;
    }
    // The cell centre at or after x
    s32 SnapUp(s32 x, bool half) const;

    // The throws worked out in this path (ThrowArc::Throw with a graph), kept: a flight depends on the path's lines
    // alone, and working them all out again at each plan was most of what the bot spent its time on. Copies of the
    // graph share them. (Defined in ThrowArc.cpp.)
    ThrowMemo& Throws() const;


private:
    mutable std::map<std::pair<Known, s32>, s32> mOnce;
    std::array<s32, 2> mTurnsRound = {}; // (at full scale, at half)
    std::array<s32, 2> mTurnsOfACell = {}; // (the same)
    // What a search has found: for each cell (and side he faces there) what it costs to come there, by which edge and from which of them
    struct Searched final
    {
        s32 mSides = 1;
        std::vector<s32> mDist;
        std::vector<s32> mVia;
        std::vector<s32> mBefore;
    };
    s32 Search(s32 from, const std::function<bool(s32)>& isGoal, const EdgeCost& cost, Searched& searched) const;
    mutable std::vector<NavRide> mRides;
    mutable std::vector<NavErrand> mErrands;
    mutable std::vector<NavAirBar> mAirBars;
    mutable std::vector<std::pair<u32, u64>> mErrandsAsked;
    mutable u32 mErrandsWanted = 0;
    mutable std::vector<s32> mRideGates;
    mutable std::vector<std::pair<s32, s32>> mRideSpots;
    mutable std::shared_ptr<ThrowMemo> mThrows;
    bool IsFloor(const NavLine& line, bool half) const;
    // height: how far above the floor to look (0: at standing and at crouching height)
    bool WallBetween(s32 xa, s32 xb, s32 y, bool half, s32 height = 0) const;
    // A hoist's top is at this cell: down held here climbs down it
    bool HoistTopAt(const NavNode& n) const;
    // overLift: the jumps there are over a lift's shaft when the lift is away (the edge's feature is the stop)
    void AddRunJumps(std::vector<NavEdge>& edges, s32 from, s32 dir, bool overLift = false) const;
    // AE, in the graph of a run that saves Mudokons (NavInput::mSaves): off the very end of a floor at a run, down into a
    // well far below the flight
    void AddWellRunJump(std::vector<NavEdge>& edges, s32 from, s32 dir) const;

public:
    // AO: where a run into the open trap door (its feature) at the cell over it, from the side dir points away from, comes down:
    // a node, or -1 for nowhere (a death drop, a hazard) or for where a walk into it comes down too
    s32 RunIntoTrap(const NavNode& over, s32 trap, s32 dir) const;

private:
    // From a ledge too short for that run-up: over a gap to the hoist at the edge of the ledge across, which he
    // catches and pulls himself up by
    // Whether that edge or hoist is one a running jump off `takeoff` at height y catches on its way up
    bool CatchesUp(const NavFeature& f, s32 takeoff, s32 y, bool half, s32 dir) const;
    void AddLedgeCatches(std::vector<NavEdge>& edges, s32 from, s32 dir) const;
    s32 BarrierBetween(s32 xa, s32 xb, s32 y, bool half) const;
    const NavFeature* FeatureAt(FeatureKind kind, s32 x, s32 y, bool half, s32* index = nullptr) const;
    // AE, a run that saves Mudokons: a hoist down from n to the floor at fy is as deep as a deadly fall, beside a lift's
    // stop on that floor (down its shaft, not ridden)
    bool DeepByLift(const NavNode& n, s32 fy) const;
    void AddEdge(std::vector<NavEdge>& edges, s32 from, s32 to, EdgeKind kind, s32 cost, s32 feature, bool left) const;
    void AddTeleportEdges(std::vector<NavEdge>& edges, s32 from) const;
    // The riding cells and their edges (NavInput::mRide), and where a flight of the beast comes down
    void AddRideLayer(std::vector<NavEdge>& edges);
    s32 RideFlight(s32 x, s32 y, s32 dir, s32 vx100, s32 vy100, s32 gravity100, s32 fallGravity100, s32 decay100, s32* landY) const;
    s32 NodeOnLine(s32 line, s32 x) const;
    // The cell a local well throws Abe to: under where it aims, or the ledge just beyond that he catches
    s32 WellLanding(const NavFeature& well) const;
    // Where Abe ends up thrown at a point from a well at fromX: into the well that is there, or onto the floor
    // (knownSwitch, knownValue: the switch the first well of a chain was taken with, and its value, for the wells
    // after it that go by the same one; fromY: the floor of the well he is thrown from, when the game aims him from it with
    // Abe::Calc_Well_Velocity, or -1)
    s32 Thrown(s32 x, s32 y, s32 fromX, bool half, s32 depth, s32 knownSwitch = -1, s32 knownValue = 0, s32 fromY = -1) const;
    // Where he comes down shot out of the well (as mThrowSpeed has it) at speeds vx100, vy100: the point just over the
    // floor he lands on
    void ShotOut(const NavFeature& well, s32 vx100, s32 vy100, s32& x, s32& y) const;
    // Where a well lets him out, with its switch off (0) or on (1), followed through the wells it leads to and
    // throws him into: a node, or -1 (nowhere known, or out of the path)
    s32 WellOut(s32 featureIdx, s32 when, s32 depth = 0, s32 knownSwitch = -1, s32 knownValue = 0) const;
    // The edges through a well: one, or one for its switch off and one for on if that changes where he comes out
    void AddWellEdges(std::vector<NavEdge>& edges, s32 from, s32 wellIdx, EdgeKind kind, s32 cost, s32 feature, bool left) const;
    // The local well a fall straight down at x goes through in the air between two heights: its feature or -1
    s32 WellInFall(s32 x, s32 fromY, s32 toY, bool half) const;

    NavInput mInput;
    std::vector<NavNode> mNodes;
    // NodeAt's index: the cells by x (x, index), for as many cells as mNodes had when it was made (none: SIZE_MAX).
    // Cells are only ever added (Build clears them and drops the index), and don't move once added.
    mutable std::vector<std::pair<s32, s32>> mNodesByX;
    mutable std::size_t mNodesByXFor = static_cast<std::size_t>(-1);
    // Where bats fly: the boxes of their tracks (x1, y1, x2, y2)
    std::vector<std::array<s32, 4>> mBatBoxes;
    mutable std::vector<NavEdge> mEdges;
    mutable std::vector<bool> mShown; // by edge
    mutable std::map<s32, std::vector<s32>> mLearned; // by cell: the ways out of it that were learned, which stand behind all the others
    std::vector<std::pair<std::size_t, s32>> mShut; // the edges Shut has closed, with what they cost before
    std::vector<NavExit> mExits;
    // Per line: its first node and how many (in x order)
    std::vector<s32> mLineFirst;
    std::vector<s32> mLineCount;

    // What the pieces of Build share: the ways made so far, the cell and way being looked at, and what a piece finds for the ones after it
    struct Making final
    {
        // The ways made so far (they are put in mEdges, in the order of their cells, when all are made)
        std::vector<NavEdge> mEdges;
        // How many floor lines the map has of its own, before the lift stops and trap doors added theirs
        std::size_t mRealLines = 0;
        // For each floor line made for a lift stop or a trap door: the feature it is made for
        std::vector<s32> mStopOfLine;
        // How many ways there were before the falls through trap doors were added
        std::size_t mMade = 0;
        // The cell the ways are made from, its number and the grid step of its scale
        const NavNode* mCell = nullptr;
        s32 mFrom = 0;
        s32 mStep = 0;
        // The feature at the cell, as the last look for one found it
        s32 mFeatureIdx = -1;
        // The way he goes from the cell: -1 left, 1 right
        s32 mDir = 0;
        bool mLeft = false;
        // The x of the next cell on
        s32 mNx = 0;
        // A wall stands in the way of a stand (a roll goes under it)
        bool mStandingWall = false;
        // The y of the floor last looked at
        s32 mFy = 0;
        // The floor line at the next cell, or -1
        s32 mNearLine = -1;
        // How many ways there were before the running jumps of this cell and way were added
        std::size_t mRunJumpsFrom = 0;
        // A hop over a gap catches a ledge
        bool mCaught = false;
        // The cell is on a lift's platform
        bool mOffLift = false;
        // The x two cells on
        s32 mHx = 0;
        // The floor line two cells on, or -1
        s32 mHopLine = -1;
        // Not by a rolling ball's switch
        bool mOffTrigger = true;
        // Rolled off from crouched, under a block that leaves room to roll
        bool mCrouched = false;
        // How far the floor below is
        s32 mHeight = 0;
        // The floor line below the end of the floor, or -1
        s32 mBelowLine = -1;
        // The fall kills him
        bool mDeadly = false;
        // Nothing stops a hop over the gap
        bool mClear = false;
        // The hop goes over a bit of floor
        bool mFlewOver = false;
        // The hop meets a floor on the way down
        bool mMet = false;
    };

    // pieces of Build (written by cut_build.py from cut_build_table.py)
    // AE, a run that saves Mudokons: the switch that works a mover goes to its second stop and its first has none.
    void GiveAMoversSwitchToItsSecondStop(Making& making);
    // Clears the cells, ways and exits of the last build.
    void ForgetWhatWasBuiltBefore(Making& making);
    // A lift's platform is a floor wherever it stops, and so is a trap door: each is made a floor line of its own.
    void MakeFloorsOfTheLiftStopsAndTrapDoors(Making& making);
    // The cells Abe can stand in along every floor, and what each is under: a mine, a drill, a shadow, a cover, a
    // lift stop, a trap door.
    void MakeTheCellsOfEveryFloor(Making& making);
    // Over a screen's edge, where the floor goes on far off: the floor the game puts him on.
    void LookForTheFloorFurtherOffWhereTheScreenEnds(Making& making);
    // A hop over a gap, two to four cells, to a ledge on its far side: he catches it as he passes or drops.
    void AddHopsOverAGapToALedgeOnTheFarSide(Making& making);
    // Whether a wall, or a floor in the way, stops the hop before it drops; a ledge at his own height four cells off
    // is hopped onto.
    void CheckTheWayOverTheGapIsClear(Making& making);
    // The hop's flight frame by frame: where it meets a floor, whether he lives, and the ways it makes (and the
    // running jump off the same end).
    void AddHopsThatMeetAFloorOnTheWayDown(Making& making);
    // AE, a run that saves Mudokons: no floor met on the way, he drifts on to the drop's last reach and into a well
    // there.
    void AddAeHopsThatDriftIntoAWell(Making& making);
    // A hop off the end of the floor down to a floor that is lower: three cells out level, then down, drifting on.
    void AddHopsOffTheEndOfTheFloorDown(Making& making);
    // A hop where walking can't do it: over a hazard or a gap, onto the floor on its far side.
    void AddAHopOverAHazardOrAGap(Making& making);
    // A hop that comes down short of a ledge across a gap, hung from its edge and let go of, down onto the floor
    // under it.
    void AddHopsThatHangFromAnEdgeAndLetGo(Making& making);
    // A hop that comes down short of the far floor over a gap and catches its ledge: he hangs from it and pulls up.
    void AddHopsThatCatchTheLedgeAcrossAGap(Making& making);
    // Hops over a gap or a hazard onto the floor beyond, and hops that come down short of a ledge across a gap and
    // hang from it.
    void AddHopsOverAGapOrAHazard(Making& making);
    // The next cell on the floor: a walk, or a roll where a wall stops short of the floor or the ceiling is low; and
    // off a lift's platform down its shaft.
    void AddAWalkOrARollToTheNextCell(Making& making);
    // Rolled off, with a ledge or hoist to catch out and below, facing the way he goes: he ends hung from it.
    void AddRollsOffTheEndThatCatchALedge(Making& making);
    // Rolled off over a gap he clears it, where a floor two cells further out is under him.
    void AddRollsOffTheEndAcrossAGap(Making& making);
    // A well on the floor he comes down on, or in the air on the way, swallows him however far he fell.
    void AddFallsIntoWells(Making& making);
    // A death drop under him, or a fall longer than the game lets him live through, with no soft landing: he dies.
    void MakeTheFallDeadlyWhereItKills(Making& making);
    // Where the fall lands him (further out when rolled off, or walked off in AO), and the way there.
    void AddTheFallThatHeLivesThrough(Making& making);
    // Unless the fall kills him: the fall onto the floor below, where walking or rolling off lands him.
    void AddTheFallOntoTheFloorBelow(Making& making);
    // No floor in the next cell: rolled or walked off the end, he falls to the floor below, catches a ledge, or goes
    // into a well.
    void AddWaysOffTheEndOfTheFloor(Making& making);
    // The walks, rolls, falls, running jumps and hops from the cell, to the left and to the right.
    void MakeTheWaysFromACellInBothDirections(Making& making);
    // Up: a hoist a little above the floor, pulled up onto the floor over it.
    void AddAHoistUp(Making& making);
    // Down: a hoist a little under the floor, let go of onto the floor under it (or into a well).
    void AddAHoistDown(Making& making);
    // A lift is worked from the middle of its platform: a ride to each other stop of its shaft.
    void AddTheRidesOfALift(Making& making);
    // A door: where it comes out in this path, or a way out of the path.
    void AddADoor(Making& making);
    // A well: where it lets him out with its switch off and with it on, and whether that is out of the path.
    void AddTheWaysThroughAWell(Making& making);
    // A bird portal of Abe's own: hopped into from a few cells before it, out at its exit; or a way out of the path.
    void AddHopsIntoABirdPortal(Making& making);
    // The way out of the path at this cell, or one he drops or walks into off the end of the floor.
    void AddAPathExitHere(Making& making);
    // From every cell: the walks, rolls, falls, jumps and hops to other cells, and the hoists, lifts, doors, wells,
    // portals and exits there.
    void MakeTheWaysFromEveryCell(Making& making);
    bool WalksThereToo(const std::map<s32, std::vector<s32>>& walks, s32 from, s32 to) const;
    bool RunUpIsFree(const NavEdge& jump, std::vector<s32>& mines) const;
    bool RunOutIsFloor(const MadeMove& move, std::vector<s32>& mines) const;
    s32 LedgeOf(const NavNode& up) const;
    s32 ShaftHeCrosses(const NavNode& from, s32 downX) const;
    void DropWhatTheGameHasTried(std::vector<NavEdge>& edges) const;
    bool EdgeOfAMove(const MadeMove& move, const std::map<s32, std::vector<s32>>& walks, NavEdge& edge) const;
    void FromTheSameFloorTwice(std::vector<NavEdge>& edges, std::size_t from) const;
    bool EndsWhereHeComesDown(const std::map<s32, std::vector<s32>>& walks, NavEdge& edge) const;
    void PriceTheClimbs(std::vector<NavEdge>& edges) const;
    void EndTheWellsWhereTheGameDid(std::vector<NavEdge>& edges) const;
    void TakeThePaces();
    void TakeTheMovesTheGameMade(Making& making);
    // Every level loader is a way out of the path, from no cell.
    void MakeTheLevelLoadersWaysOut(Making& making);
    // Onto a trap door only while it is shut: when it is open what is on it falls, and so does who steps off the
    // floor beside it (down a well if there is one).
    void FallThroughATrapDoor(Making& making, s32 from, const NavNode& over, s32 trap, bool left);
    // Each walk or roll onto a trap door gets the fall through it as a way of its own.
    void MakeTheFallThroughATrapDoorAWayOfItsOwn(Making& making);
    // A fall or a hoist down onto a trap door that would kill him through it waits until the door is shut.
    void MakeWaysOntoATrapDoorWaitForItToBeShut(Making& making);
    // Standing on a trap door: the fall through it, from each cell on one.
    void MakeTheFallThroughEachTrapDoorFromItself(Making& making);
    // AO: the first cell past the gap between two screens is come into at a walk and not stopped in, so only the walk
    // on starts from it.
    void DropTheWaysIntoTheCellPastAGapBetweenScreens(Making& making);
    // Running jumps along one floor where the first comes down in the run-up of the next: he does not stop between
    // them, so two or three become one way.
    void JoinRunningJumpsAlongOneFloorIntoOne(Making& making);
    // AO: a walk onto a trap door that starts shut, from a cell in the zone that opens it, is no way: it is open by
    // the time he is there.
    void DropWalksOntoATrapDoorThatItsZoneOpens(Making& making);
    // Into a cell with a mine, or out of one, or into a flying Slig's stretch from outside it: the way waits until
    // the mine or the Slig is gone.
    void MakeWaysWaitForMinesAndFlyingSligs(Making& making);
    // A way through a well that throws him to a ledge's edge ends with his hands on it (NavInput::mThrownAtALedgeHeHangs).
    void MakeWaysThrownAtALedgeHang(Making& making);
    // A fall that ends hung from a ledge does so however he went off: the other falls between the same two cells too.
    void MakeEveryFallBetweenTwoCellsHangIfOneDoes(Making& making);
    // Pulled up onto a ledge he reaches into the cell ahead: with an electric wall there, only while it is off.
    void MakePullUpsWaitForAnElectricWallToBeOff(Making& making);
    // An electric wall kills what its beam touches: into a cell it reaches only while the wall is off.
    void MakeWaysPastAnElectricWallWaitForItToBeOff(Making& making);
    // A step into a passage to another screen of this path ends on that screen.
    void EndAStepIntoAPassageOnTheScreenItNames(Making& making);
    // Where bats fly: no way that leaves him hung from a ledge there, and hoists there are dear.
    void KeepAwayFromWhereBatsFly(Making& making);
    // A run on the back of a beast: the riding cells and their ways.
    void AddTheRidingLayer(Making& making);
    // A passage to another screen of this path is no way out of it.
    void DropTheExitsThatAreOnlyPassagesOnThisPath(Making& making);
    // Puts the ways in the order of the cells they start from, and keeps them.
    void SortTheWaysByTheirCell(Making& making);
    // Each cell knows where its ways begin and how many it has.
    void NumberTheWaysOfEachCell(Making& making);
    // end of the pieces of Build
};

} // namespace Bot
