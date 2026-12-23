#pragma once
// Shared by the BotTests*.cpp files: what more than one test builds its scene from.
#include <iostream>
#include <gtest/gtest.h>
#include <cmath>
#include "Bot/Bot.hpp"
#include "Bot/BeatWay.hpp"
#include "Bot/BotRng.hpp"
#include "Bot/Domain.hpp"
#include "Bot/FartFlight.hpp"
#include "Bot/GameView.hpp"
#include "Bot/Goap.hpp"
#include "Bot/LevelGraph.hpp"
#include "Bot/Lookahead.hpp"
#include "Bot/OpenPiece.hpp"
#include "Bot/FlierFlight.hpp"
#include "Bot/NavGraph.hpp"
#include "Bot/Pilot.hpp"
#include "Bot/Profile.hpp"
#include "Bot/BombCycle.hpp"
#include "Bot/SligCycle.hpp"
#include "Bot/TrapCycle.hpp"
#include "Bot/Task.hpp"
#include "Bot/Actions/Bridge.hpp"
#include "Bot/Actions/ActionTask.hpp"
#include "Bot/Actions/Use/Table.hpp"
#include "Bot/ThrowArc.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include "Bot/World.hpp"
#include "GameType.hpp"

using namespace Bot;

// ---- Goap ----

inline Goap::Action Act(const char* name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost = 1)
{
    Goap::Action a;
    a.mName = name;
    a.mPre = std::move(pre);
    a.mEffects = std::move(effects);
    a.mCost = cost;
    return a;
}

// Whether a plan can be done step by step from a state, and ends with the goal
inline bool PlanWorks(Goap::State state, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<Goap::Fact>& goal)
{
    for (s32 step : plan.mSteps)
    {
        if (!Goap::Planner::Can(state, actions[step]))
        {
            return false;
        }
        Goap::Planner::Do(state, actions[step]);
    }
    return state.HasAll(goal);
}

inline std::vector<Goap::Action> PocketActions(bool withExit2)
{
    const u32 kAt = Key::kRegion;
    const u32 kSw = 1210;
    const u32 kMine = 38012;
    std::vector<Goap::Action> actions = {
        Act("into", {{kAt, 1}}, {{kAt, 2}}),
        Act("lever", {{kAt, 2}}, {{kSw, 1}}),
        Act("back", {{kAt, 2}, {kMine, 1}}, {{kAt, 1}}),
        Act("blow", {{kAt, 1}}, {{kMine, 1}}),
        Act("exit", {{kAt, 1}}, {{Key::kExited, 1}}),
    };
    if (withExit2)
    {
        actions.push_back(Act("exit2", {{kAt, 2}}, {{Key::kExited, 1}}));
    }
    return actions;
}

inline std::vector<Goap::Action> OneWayHoistActions(bool exitOpen)
{
    const u32 kAt = Key::kRegion;
    std::vector<Goap::Action> actions = {
        Act("hoist down", {{kAt, 1}}, {{kAt, 2}}),
        Act("slap lock", {{kAt, 2}}, {{1111, 1}}),
        Act("back up", {{kAt, 2}, {1011, 1}}, {{kAt, 1}}), // nothing gives 1011
    };
    if (exitOpen)
    {
        actions.push_back(Act("exit", {{kAt, 1}}, {{Key::kExited, 1}}));
    }
    else
    {
        actions.push_back(Act("exit", {{kAt, 1}, {602001, 1}}, {{Key::kExited, 1}})); // nothing known gives 602001
    }
    return actions;
}

// ---- NavGraph ----

inline NavLine Line(s32 x1, s32 y1, s32 x2, s32 y2, s32 type)
{
    NavLine l;
    l.mX1 = x1;
    l.mY1 = y1;
    l.mX2 = x2;
    l.mY2 = y2;
    l.mType = type;
    return l;
}

inline NavFeature Feature(FeatureKind kind, s32 x1, s32 y1, s32 x2, s32 y2)
{
    NavFeature f;
    f.mKind = kind;
    f.mX1 = x1;
    f.mY1 = y1;
    f.mX2 = x2;
    f.mY2 = y2;
    return f;
}

inline bool HasEdge(const NavGraph& g, s32 from, s32 to, EdgeKind kind)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mKind == kind)
        {
            return true;
        }
    }
    return false;
}

inline const NavEdge* FindEdge(const NavGraph& g, s32 from, s32 to, EdgeKind kind)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mKind == kind)
        {
            return &e;
        }
    }
    return nullptr;
}

// ---- Regions and the planning domain ----

// A corridor cut in two by a slam door on switch 5, a lever on the near side, the way out on the far side
inline NavInput CorridorWithDoor()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature door = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
    door.mSwitch = 5;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavFeature exit = Feature(FeatureKind::eDoor, 350, 80, 374, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

inline Entity MakeEntity(EntityKind kind, u32 id, s32 x1, s32 y1, s32 x2, s32 y2)
{
    Entity e;
    e.mKind = kind;
    e.mId = id;
    e.mX1 = x1;
    e.mY1 = y1;
    e.mX2 = x2;
    e.mY2 = y2;
    return e;
}

// FeeCo's path 4, Secret 21 as its data has it: a blind Mudokon, a Slog and four slam doors on the floor of 480, their levers
// on the floors of 380 above, and the foot switches that flip them as the Mudokon walks to the portal
inline void SlogPenSecret(NavInput& in, World& world)
{
    in.mIsAe = false;
    in.mLines.push_back(Line(3012, 480, 3712, 480, 0));
    in.mLines.push_back(Line(3037, 380, 3187, 380, 0));
    in.mLines.push_back(Line(3262, 380, 3487, 380, 0));
    in.mLines.push_back(Line(3562, 380, 3687, 380, 0));
    const s32 doorX[4] = {3125, 3300, 3450, 3575};
    const s32 sw[4] = {2, 3, 4, 6};
    const s32 leverX[4] = {3100, 3251, 3425, 3600};
    for (s32 i = 0; i < 4; i++)
    {
        NavFeature door = Feature(FeatureKind::eBarrier, doorX[i], 480, doorX[i] + 24, 504);
        door.mSwitch = sw[i];
        door.mSolid = true;
        in.mFeatures.push_back(door);
        Entity lever = MakeEntity(EntityKind::eLever, 100 + static_cast<u32>(i), leverX[i], 360, leverX[i] + 76, 384);
        lever.mSwitch = sw[i];
        lever.mOp = 2;
        world.mEntities.push_back(lever);
    }
    const s32 plateX[4] = {3101, 3225, 3500, 3600};
    const s32 plateSw[4] = {6, 4, 3, 2};
    for (s32 i = 0; i < 4; i++)
    {
        Entity plate = MakeEntity(EntityKind::eFootSwitch, 200 + static_cast<u32>(i), plateX[i], 460, plateX[i] + 24, 484);
        plate.mSwitch = plateSw[i];
        plate.mInputs[0] = 1;
        world.mEntities.push_back(plate);
    }
    world.mEntities.push_back(MakeEntity(EntityKind::eSlog, 300, 3175, 459, 3200, 479));
}

// Two wheels that open the corridor's door only turned at the same time
inline World TwoWheels()
{
    World world;
    // (wheels whose switch is only on while they turn)
    Entity wheelA = MakeEntity(EntityKind::eWorkWheel, 1, 100, 80, 124, 104);
    wheelA.mSwitch = 10;
    wheelA.mHoldOnly = true;
    Entity wheelB = MakeEntity(EntityKind::eWorkWheel, 2, 150, 80, 174, 104);
    wheelB.mSwitch = 11;
    wheelB.mHoldOnly = true;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3, 0, 0, 10, 10);
    logic.mSwitch = 5;
    logic.mInputs[0] = 10;
    logic.mInputs[1] = 11;
    world.mEntities = {wheelA, wheelB, logic};
    return world;
}

// Three wheels on a floor a lift's shaft goes through, a Mudokon at the middle one, and another on the floor below
// behind a wall a switch opens (the Slig Barracks' wheel room)
inline NavInput WheelsOverALift()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(375, 100, 700, 100, 0));
    in.mLines.push_back(Line(0, 300, 300, 300, 0));
    in.mLines.push_back(Line(375, 300, 700, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, 100, 375, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, 300, 375, 324));
    NavFeature wall = Feature(FeatureKind::eBarrier, 100, 280, 124, 304);
    wall.mSwitch = 7;
    wall.mStartClosed = true;
    in.mFeatures.push_back(wall);
    return in;
}

inline NavInput CorridorWithMines()
{
    // Six mines in a row: too many to hop or to clear with a running jump
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    for (s32 i = 0; i < 6; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, 400 + i * 25, 80, 424 + i * 25, 104);
        mine.mSwitch = World::HazardSwitch(2000 + i);
        in.mFeatures.push_back(mine);
    }
    NavFeature exit = Feature(FeatureKind::eDoor, 700, 80, 724, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

inline World WorldWithMines(bool sack)
{
    World world;
    for (u32 i = 0; i < 6; i++)
    {
        Entity mine = MakeEntity(EntityKind::eMine, 2000 + i, 400 + i * 25, 80, 424 + i * 25, 104);
        mine.mSwitch = World::HazardSwitch(mine.mId);
        world.mEntities.push_back(mine);
    }
    if (sack)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 3000, 100, 10, 124, 34));
    }
    return world;
}

inline StepKind FirstKind(const Domain& d, const Goap::Plan& plan)
{
    return d.mSteps[d.mActions[plan.mSteps.front()].mTag].mKind;
}

// ---- Pilot ----

// A stand-in for Abe: walks 5 pixels a frame while a direction is held, turns in 3 frames
struct FakeAbe final
{
    AbeState mState;
    s32 mTurning = 0;

    FakeAbe()
    {
        mState.mValid = true;
        mState.mMove = Move::eIdle;
        mState.mOnGround = true;
        mState.mX = 12;
        mState.mY = 100;
    }

    void Step(u32 bits)
    {
        mState.mFrame++;
        if (mTurning > 0)
        {
            if (--mTurning == 0)
            {
                mState.mFacingLeft = !mState.mFacingLeft;
                mState.mMove = Move::eIdle;
                mState.mMotion = 0;
            }
            return;
        }
        const bool left = (bits & Btn::eLeft) != 0;
        const bool right = (bits & Btn::eRight) != 0;
        if (left || right)
        {
            if (left != mState.mFacingLeft)
            {
                mTurning = 3;
                mState.mMove = Move::eTurn;
                mState.mMotion = 2;
                return;
            }
            mState.mMove = Move::eWalk;
            mState.mMotion = 1;
            mState.mX += left ? -5 : 5;
        }
        else if (mState.mMove == Move::eWalk)
        {
            // Stops on the grid, as the game does
            const s32 off = ((mState.mX - 12) % 25 + 25) % 25;
            if (off == 0)
            {
                mState.mMove = Move::eIdle;
                mState.mMotion = 0;
            }
            else
            {
                mState.mX += mState.mFacingLeft ? -5 : 5;
            }
        }
    }
};

inline PilotStatus RunPrim(FakeAbe& abe, const Prim& prim, s32 maxFrames = 2000)
{
    Pilot pilot;
    pilot.Start(prim, abe.mState);
    for (s32 i = 0; i < maxFrames; i++)
    {
        u32 bits = 0;
        const PilotStatus status = pilot.Step(abe.mState, bits);
        if (status != PilotStatus::eRunning)
        {
            return status;
        }
        abe.Step(bits);
    }
    return PilotStatus::eRunning;
}

// A drill over a floor from x 300 to 500, parked at the left end; it goes out to the right and comes back
inline SweepAt DrillAt(s32 offsetFromRight, s32 phase)
{
    SweepAt sweep;
    sweep.mId = 9;
    sweep.mSign = -1;
    sweep.mTravel = 200 * 256;
    sweep.mOffset = offsetFromRight * 256;
    sweep.mSpeed = 3 * 256;
    sweep.mPhase = phase;
    const s32 x = 500 - offsetFromRight;
    sweep.mX1 = x - 13;
    sweep.mX2 = x + 13;
    sweep.mY1 = 70;
    sweep.mY2 = 90;
    return sweep;
}

// AE, saving them, the Brewery: a drill that goes along over his head stood (its bottom over his box's top, 53 up) is no
// part of the cells under it, and the lift's stop there is ridden up from; the ride goes through the drill's way (p6/m/stand2)
inline NavInput Zulag7Shaft(bool brewery)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mZulag7 = brewery;
    in.mLines.push_back(Line(775, 720, 950, 720, 0));
    in.mLines.push_back(Line(1025, 720, 1075, 720, 0));
    in.mLines.push_back(Line(787, 460, 950, 460, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 950, 460, 1025, 484);
    top.mC = 1;
    NavFeature bottom = Feature(FeatureKind::eLiftStop, 950, 720, 1025, 744);
    bottom.mC = 2;
    in.mFeatures.push_back(top);
    in.mFeatures.push_back(bottom);
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 938, 639, 1050, 663));
    return in;
}

// AE, saving them, the Brewery: the Slogs of a screen come along their floor onto the next after him, where no bone of
// theirs holds them: that stretch is shut until they are gone, and the Shrykull's zap of their screen opens it (p6/r2)
inline World Zulag7Slogs()
{
    World world;
    world.mBrewery = true;
    Entity slog = MakeEntity(EntityKind::eSlog, 7, 290, 76, 314, 100);
    slog.mSwitch = World::HazardSwitch(7);
    slog.mInputs[2] = 100;
    slog.mInputs[3] = 374;
    slog.mInputs[4] = 100;
    world.mEntities.push_back(slog);
    World::SlogFloor floor;
    floor.mSwitch = World::SlogFloorSwitch(100, 1);
    floor.mX1 = 375;
    floor.mX2 = 749;
    floor.mFloorY = 100;
    world.mSlogFloors.push_back(floor);
    return world;
}

// The Mines' path 10: the car comes down onto the screen of blind Mudokons that a Slig walks among. Saving them, the
// ride there waits on that Slig, shot from behind by the half-scale Slig over it, taken over from a ledge.
inline void CarStopSligScene(NavGraph& g, World& world)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(500, 600, 1350, 600, 4));
    in.mLines.push_back(Line(1050, 560, 1120, 560, 4));
    in.mLines.push_back(Line(250, 720, 1550, 720, 0));
    in.mLines.push_back(Line(260, 700, 1540, 700, 11));
    in.mLines.push_back(Line(1700, 720, 2400, 720, 0));
    in.mLines.push_back(Line(1710, 700, 2390, 700, 11));
    g.Build(in);
    Entity sleeper = MakeEntity(EntityKind::eSlig, 19002, 933, 580, 957, 604);
    sleeper.mHalf = true;
    sleeper.mState = 1;
    world.mEntities.push_back(sleeper);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 20008, 1275, 700, 1299, 724));
    for (const s32 x : {1175, 1300})
    {
        Entity mud = MakeEntity(EntityKind::eMudokon, static_cast<u32>(20000 + x), x, 700, x + 24, 724);
        mud.mBlind = true;
        world.mEntities.push_back(mud);
    }
    world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 25000, 2000, 700, 2024, 724));
    // (and a lever by the sleeper: its pull wakes it)
    Entity lever = MakeEntity(EntityKind::eLever, 19001, 854, 580, 894, 604);
    lever.mHalf = true;
    lever.mSwitch = 221;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
}

// A ledge over a floor a Scrab is loose on: the way down is there for the planner, for an Abe who is unseen
inline bool NeedsUnseen(const Goap::Action& a)
{
    bool needs = false;
    for (const Goap::Fact& f : a.mPre)
    {
        needs = needs || (f.mKey == Key::kInvisNow && f.mValue == 1);
    }
    return needs;
}

// ---- What the Mudanchee vault's path 5 took ----

// Its first screen: a floor over another, a hoist at each end of the upper one, a Scrab up there and one shut in
// behind a gate below with the lock, and the gate's lever on the upper floor
inline NavInput ScrabPenScreen()
{
    NavInput in;
    in.mLines.push_back(Line(18, 200, 1083, 200, 0));
    in.mLines.push_back(Line(100, 100, 948, 100, 0));
    NavFeature right = Feature(FeatureKind::eHoist, 925, 100, 950, 200);
    right.mDir = 0;
    in.mFeatures.push_back(right);
    NavFeature left = Feature(FeatureKind::eHoist, 100, 100, 124, 202);
    left.mDir = 1;
    in.mFeatures.push_back(left);
    NavFeature gate = Feature(FeatureKind::eBarrier, 200, 180, 224, 204);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 207;
    in.mFeatures.push_back(gate);
    return in;
}

inline World ScrabPenWorld()
{
    World world;
    Entity up;
    up.mKind = EntityKind::eScrab;
    up.mId = 1;
    up.mX1 = 501;
    up.mX2 = 525;
    up.mY1 = 80;
    up.mY2 = 104;
    world.mEntities.push_back(up);
    Entity pen = up;
    pen.mId = 2;
    pen.mX1 = 100;
    pen.mX2 = 124;
    pen.mY1 = 180;
    pen.mY2 = 204;
    world.mEntities.push_back(pen);
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 3;
    lever.mX1 = 300;
    lever.mX2 = 375;
    lever.mY1 = 80;
    lever.mY2 = 100;
    lever.mSwitch = 207;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity lock;
    lock.mKind = EntityKind::eSlapLock;
    lock.mId = 4;
    lock.mX1 = 151;
    lock.mX2 = 175;
    lock.mY1 = 179;
    lock.mY2 = 203;
    lock.mSwitch = 219;
    world.mEntities.push_back(lock);
    return world;
}

// A lock in a room with two Fleeches, as in the Mudanchee vault's path 2: a floor that leads west from the room, a
// floor over that with a hoist up to it at each end, and a well by the lock that throws him out far away
inline NavInput FleechRoom(bool eastHoist)
{
    NavInput in;
    in.mLines.push_back(Line(430, 700, 1075, 700, 0));
    in.mLines.push_back(Line(526, 620, 900, 620, 0));
    in.mLines.push_back(Line(1200, 300, 1500, 300, 0));
    NavFeature west = Feature(FeatureKind::eHoist, 526, 620, 550, 700);
    west.mDir = 1;
    in.mFeatures.push_back(west);
    if (eastHoist)
    {
        NavFeature east = Feature(FeatureKind::eHoist, 876, 620, 900, 700);
        east.mDir = 0;
        in.mFeatures.push_back(east);
    }
    NavFeature well = Feature(FeatureKind::eWellLocal, 951, 680, 975, 704);
    well.mC = 1312;
    well.mD = 296;
    in.mFeatures.push_back(well);
    return in;
}

inline World FleechRoomWorld()
{
    World world;
    Entity fleech;
    fleech.mKind = EntityKind::eFleech;
    fleech.mId = 1;
    fleech.mX1 = 901;
    fleech.mX2 = 925;
    fleech.mY1 = 679;
    fleech.mY2 = 703;
    world.mEntities.push_back(fleech);
    fleech.mId = 2;
    fleech.mX1 = 1026;
    fleech.mX2 = 1050;
    world.mEntities.push_back(fleech);
    Entity lock;
    lock.mKind = EntityKind::eSlapLock;
    lock.mId = 3;
    lock.mX1 = 1002;
    lock.mX2 = 1026;
    lock.mY1 = 680;
    lock.mY2 = 704;
    lock.mSwitch = 124;
    world.mEntities.push_back(lock);
    return world;
}

// The Fleech room with a gate across its floor, a Scrab on the near side of it, the Fleeches asleep on the far side
// by a lock that gives the power to go unseen, and the gate's lever up on the ledge
inline World ScrabHuntWorld()
{
    World world = FleechRoomWorld();
    for (Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eFleech)
        {
            e.mInputs[0] = 1;
        }
        if (e.mKind == EntityKind::eSlapLock)
        {
            e.mInputs[0] = 120;
        }
    }
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 5;
    scrab.mX1 = 588;
    scrab.mX2 = 612;
    scrab.mY1 = 676;
    scrab.mY2 = 700;
    world.mEntities.push_back(scrab);
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 4;
    lever.mX1 = 637;
    lever.mX2 = 712;
    lever.mY1 = 600;
    lever.mY2 = 620;
    lever.mSwitch = 121;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    return world;
}

inline NavInput ScrabHuntRoom()
{
    NavInput in = FleechRoom(true);
    NavFeature gate = Feature(FeatureKind::eBarrier, 838, 680, 862, 704);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 121;
    in.mFeatures.push_back(gate);
    return in;
}

// The first screen of the sixth Mudanchee vault in small: a Scrab in a pen under a gap in the floor above, Fleeches
// shut in further on behind a gate with its lever outside, and a hoist up to the floor above beyond that
inline NavInput FleechLeadRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 460, 1456, 460, 0));
    in.mLines.push_back(Line(101, 360, 475, 360, 0));
    in.mLines.push_back(Line(525, 360, 1325, 360, 0));
    in.mLines.push_back(Line(250, 362, 250, 480, 1));
    in.mLines.push_back(Line(700, 360, 700, 480, 1));
    in.mLines.push_back(Line(825, 360, 825, 480, 1));
    NavFeature up = Feature(FeatureKind::eHoist, 1300, 360, 1324, 466);
    up.mDir = 0;
    in.mFeatures.push_back(up);
    NavFeature start = Feature(FeatureKind::eHoist, 100, 360, 124, 466);
    start.mDir = 1;
    in.mFeatures.push_back(start);
    NavFeature gate = Feature(FeatureKind::eBarrier, 975, 440, 999, 464);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 103;
    in.mFeatures.push_back(gate);
    return in;
}

inline World FleechLeadWorld()
{
    World world;
    Entity fleech;
    fleech.mKind = EntityKind::eFleech;
    fleech.mY1 = 440;
    fleech.mY2 = 464;
    for (u32 i = 0; i < 3; i++)
    {
        fleech.mId = 1 + i;
        fleech.mX1 = 901 + 24 * static_cast<s32>(i);
        fleech.mX2 = fleech.mX1 + 24;
        world.mEntities.push_back(fleech);
    }
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 4;
    lever.mX1 = 1025;
    lever.mX2 = 1100;
    lever.mY1 = 440;
    lever.mY2 = 460;
    lever.mSwitch = 103;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 5;
    scrab.mX1 = 427;
    scrab.mX2 = 452;
    scrab.mY1 = 442;
    scrab.mY2 = 462;
    world.mEntities.push_back(scrab);
    Entity lock;
    lock.mKind = EntityKind::eSlapLock;
    lock.mId = 6;
    lock.mX1 = 876;
    lock.mX2 = 900;
    lock.mY1 = 439;
    lock.mY2 = 463;
    lock.mSwitch = 106;
    lock.mInputs[0] = 120;
    world.mEntities.push_back(lock);
    return world;
}

// The Mudomo hub's third ring: a floor with a Paramite on it, a ledge over it with the ring, and a web from the one
// up to the other
inline NavInput WebRoom(bool web)
{
    NavInput in;
    in.mLines.push_back(Line(3000, 460, 3375, 460, 0));
    in.mLines.push_back(Line(3125, 340, 3250, 340, 0));
    if (web)
    {
        in.mLines.push_back(Line(3250, 340, 3250, 440, 8));
    }
    return in;
}

inline World WebRoomWorld()
{
    World world;
    Entity ring;
    ring.mKind = EntityKind::ePullRing;
    ring.mId = 1;
    ring.mX1 = 3175;
    ring.mX2 = 3200;
    ring.mY1 = 250;
    ring.mY2 = 274;
    ring.mInputs[0] = 44;
    ring.mSwitch = 156;
    world.mEntities.push_back(ring);
    Entity paramite;
    paramite.mKind = EntityKind::eParamite;
    paramite.mId = 2;
    paramite.mX1 = 3200;
    paramite.mX2 = 3224;
    paramite.mY1 = 440;
    paramite.mY2 = 464;
    world.mEntities.push_back(paramite);
    return world;
}

inline s32 ParamitePulls(const Domain& d)
{
    s32 count = 0;
    for (const Goap::Action& a : d.mActions)
    {
        count += a.mName.compare(0, 14, "Have Paramite#") == 0 ? 1 : 0;
    }
    return count;
}

// A floor 400 wide with Paramites seen on it
inline NavInput ParamiteFloor(bool wall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    if (wall)
    {
        in.mLines.push_back(Line(125, 40, 125, 100, 1));
    }
    return in;
}

inline ParamiteAt SeenParamite(s32 x, s32 brain)
{
    ParamiteAt p;
    p.mId = 1;
    p.mX = x;
    p.mY = 100;
    p.mBrain = brain;
    return p;
}

inline NavInput PackCorridor()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 370, 100, 0));
    NavFeature exit = Feature(FeatureKind::eDoor, 346, 80, 370, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

inline World PackWorld(s32 paramites, bool meat, bool invisLock)
{
    World world;
    if (meat)
    {
        Entity sack = MakeEntity(EntityKind::eRockSack, 3000, 20, 80, 44, 104);
        sack.mInputs[1] = 1;
        world.mEntities.push_back(sack);
    }
    for (s32 i = 0; i < paramites; i++)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10 + i, 150 + i * 60, 80, 174 + i * 60, 104));
    }
    if (invisLock)
    {
        Entity lock = MakeEntity(EntityKind::eSlapLock, 4000, 60, 80, 84, 104);
        lock.mInputs[0] = 1;
        world.mEntities.push_back(lock);
    }
    return world;
}

// (the exit's preconditions, or none if it is not offered; and whether meat is thrown for the pack)
inline bool PackExitNeedsFeeding(const World& world, bool* throws)
{
    NavGraph g;
    g.Build(PackCorridor());
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    bool fed = false;
    *throws = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 5, "Exit ") == 0)
        {
            fed = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kPackFed, 1}) != a.mPre.end();
        }
        *throws = *throws || a.mName.compare(0, 24, "Throw meat for the Param") == 0;
    }
    return fed;
}

// AE save_all: a door at the end of a short floor with a Paramite on its own on it (the Mudomo vault's path 12, door
// #8007 to path 15): it turns on him there, so the way out is only taken unseen. Not in `any`, nor with room behind it.
inline bool CorneredExitWantsUnseen(s32 floorEnd, bool saves, bool possessed)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mLines.push_back(Line(0, 100, floorEnd, 100, 0));
    NavFeature exit = Feature(FeatureKind::eDoor, 10, 80, 34, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10, 100, 80, 124, 104));
    if (possessed)
    {
        ParamiteAt p = SeenParamite(112, 0);
        p.mId = 10;
        p.mPossessed = true;
        world.mParamites.push_back(p);
    }
    const Domain d = Domain::Build(g, world, g.NodeAt(62, 100, false), nullptr, false, saves);
    bool unseen = false;
    bool offered = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 5, "Exit ") == 0)
        {
            offered = true;
            unseen = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
        }
    }
    EXPECT_TRUE(offered);
    return unseen;
}

// AE save_all: down onto a short floor with a Paramite on its own on it (the Mudomo vault's path 12, the hop onto the
// narrow ledge of 612,940): only unseen, or dearly as he is. Not in `any`, nor with room behind it, nor one he is in.
inline bool CorneredLandingWantsUnseen(s32 floorEnd, bool saves, bool possessed, bool* seenToo)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(100, 200, floorEnd, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10, 175, 180, 199, 204));
    ParamiteAt p = SeenParamite(187, 0);
    p.mId = 10;
    p.mY = 200;
    p.mPossessed = possessed;
    world.mParamites.push_back(p);
    const Domain d = Domain::Build(g, world, g.NodeAt(62, 100, false), nullptr, false, saves);
    bool unseen = false;
    bool offered = false;
    *seenToo = false;
    for (const Goap::Action& a : d.mActions)
    {
        // (and no dash past a Scrab there is none of, for the power it wants: the Mudomo vault's path 7, the drop onto the
        // Paramites' floor of 1460, 17 deaths)
        EXPECT_EQ(a.mName.find("past the Scrab"), std::string::npos) << a.mName;
        if (a.mName.compare(0, 11, "Cross fall ") == 0)
        {
            offered = true;
            const bool u = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
            unseen = unseen || u;
            *seenToo = *seenToo || !u;
        }
    }
    EXPECT_TRUE(offered);
    return unseen;
}

// AE save_all: down onto a floor of Fleeches a Paramite walks to: with them eaten first, or (dearly) unseen. The Mudomo
// vault's path 12 back from path 15: from 487,1380 onto the Fleeches of 1500, no Paramite to be taken over from there.
inline void FleechFloorWays(bool saves, bool* eaten, bool* unseen)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(100, 200, 800, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10, 575, 180, 599, 204));
    world.mEntities.push_back(MakeEntity(EntityKind::eFleech, 11, 300, 180, 324, 204));
    ParamiteAt p = SeenParamite(587, 0);
    p.mId = 10;
    p.mY = 200;
    world.mParamites.push_back(p);
    const Domain d = Domain::Build(g, world, g.NodeAt(62, 100, false), nullptr, false, saves);
    *eaten = false;
    *unseen = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 11, "Cross fall ") == 0)
        {
            *eaten = *eaten || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(11), 2}) != a.mPre.end();
            *unseen = *unseen || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
        }
    }
}

// A floor cut by a gate that starts shut: a lever on the left whose switch wakes a Fleech, and a foot switch at
// each end of the floor that works the gate (the one beyond it sets, the other clears, unless they are swapped)
inline NavInput FleechPenRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
    gate.mSwitch = 60;
    gate.mStartClosed = true;
    gate.mSolid = true;
    in.mFeatures.push_back(gate);
    return in;
}

inline World FleechPenWorld(bool sameSide)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104));
    world.mEntities.back().mSwitch = 50;
    world.mEntities.push_back(MakeEntity(EntityKind::eFleech, 2, 300, 80, 324, 104));
    world.mEntities.back().mSwitch = 50;
    Entity on = MakeEntity(EntityKind::eFootSwitch, 3, 340, 90, 364, 104);
    on.mSwitch = 60;
    on.mOp = 0;
    world.mEntities.push_back(on);
    Entity off = MakeEntity(EntityKind::eFootSwitch, 4, 100, 90, 124, 104);
    off.mSwitch = 60;
    off.mOp = 1;
    if (sameSide)
    {
        off.mX1 = 240;
        off.mX2 = 264;
    }
    world.mEntities.push_back(off);
    return world;
}

// The fourth Mudanchee vault's Secret 14, cut down: a lever on a top floor whose electric wall a zone round it puts off
// again at once (a flash), a Fleech on the floor under the wall and a Mudokon further along that floor
inline NavInput WallFryRoom(bool flash)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
    wall.mSwitch = 39;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    if (flash)
    {
        NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 0, 400, 250);
        zone.mSwitch = 39;
        zone.mA = 1;
        in.mFeatures.push_back(zone);
    }
    return in;
}

inline World WallFryWorld()
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104));
    world.mEntities.back().mSwitch = 39;
    world.mEntities.back().mOp = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eFleech, 2, 300, 180, 324, 204));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3, 25, 180, 49, 204));
    return world;
}

inline const NavEdge* FindWellEdge(const NavGraph& g, s32 from, s32 to)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mWell >= 0)
        {
            return &e;
        }
    }
    return nullptr;
}

// A well that names no place to throw him to, on a floor with a ledge up and to its right whose hoist ends above
// the floor but reaches into the rise
inline NavInput RiseRoom(bool hoist)
{
    NavInput in;
    in.mLines.push_back(Line(0, 724, 400, 724, 0));
    in.mLines.push_back(Line(250, 600, 400, 600, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eWellLocal, 201, 700, 225, 724));
    if (hoist)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 250, 600, 275, 690));
    }
    return in;
}

// ---- A Paramite that is played: its way, its floors, its rings ----

inline bool HasLeg(const std::vector<Domain::ParaLeg>& legs, Domain::ParaLeg::Kind kind)
{
    for (const Domain::ParaLeg& leg : legs)
    {
        if (leg.mKind == kind)
        {
            return true;
        }
    }
    return false;
}

inline World OrdersWorld()
{
    // Two Paramites on a floor of one screen, a ring over each and one over where each stops when followed: the Mudomo
    // vault's path 14, camera 9
    World world;
    const auto add = [&](EntityKind kind, u32 id, s32 x, s32 y, s32 sw)
    {
        Entity e;
        e.mKind = kind;
        e.mId = id;
        e.mX1 = x - 12;
        e.mX2 = x + 12;
        e.mY1 = y - 24;
        e.mY2 = y;
        e.mSwitch = sw;
        if (kind == EntityKind::ePullRing)
        {
            e.mInputs[0] = 44;
        }
        world.mEntities.push_back(e);
    };
    add(EntityKind::eParamite, 1, 3337, 360, 0);
    add(EntityKind::eParamite, 2, 3137, 360, 0);
    add(EntityKind::ePullRing, 3, 3337, 294, 171);
    add(EntityKind::ePullRing, 4, 3137, 294, 172);
    add(EntityKind::ePullRing, 5, 3287, 294, 173);
    add(EntityKind::ePullRing, 6, 3187, 294, 174);
    // the one played, on another screen below
    add(EntityKind::eParamite, 7, 3062, 700, 0);
    return world;
}

inline Entity TourRing(u32 id, s32 centreX, s32 sw)
{
    Entity ring = MakeEntity(EntityKind::ePullRing, id, centreX - 12, 40, centreX + 12, 64);
    ring.mSwitch = sw;
    return ring;
}

// ---- Wells ----

// A floor with a well on it that throws to (x, y), and what is under that place
inline NavInput ThrowRoom(s32 x, s32 y)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 200, 300, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 100, 276, 124, 300);
    well.mC = x;
    well.mD = y;
    in.mFeatures.push_back(well);
    return in;
}

// A way out through an express well that is open only with its switch on
inline NavInput OnlyWithSwitchWellRoom(s32 onDestPath)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 100, 76, 124, 100);
    well.mSwitch = 9;
    well.mOnDestPath = onDestPath;
    well.mOnDestCamera = 1;
    in.mFeatures.push_back(well);
    return in;
}

// ---- Foot switches that turn a gate over ----

inline World PlateWorld()
{
    World world;
    // The nearer to the gate (centre 212) is id 3, the one beyond it id 4
    Entity near = MakeEntity(EntityKind::eFootSwitch, 3, 150, 90, 174, 104);
    near.mSwitch = 60;
    near.mOp = 2;
    world.mEntities.push_back(near);
    Entity far = MakeEntity(EntityKind::eFootSwitch, 4, 340, 90, 364, 104);
    far.mSwitch = 60;
    far.mOp = 2;
    world.mEntities.push_back(far);
    return world;
}

// ---- AO (Rupture Farms) ----

inline NavInput AoInput()
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    return in;
}

inline const ThrowSpot::Kind kAllThrows[] = {ThrowSpot::eUp, ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eDown, ThrowSpot::eCrouched};

// Which spots to throw a grenade at a mine from the rule says there are, counted the long way round: every cell and
// throw whose grenade comes to the mine, bar those in the mine's own blast and those the grenade's blast kills
// (85 either side of where it lies, 70 under to 95 over his feet)
struct BlastCount final
{
    s32 mNearAcross = 0;
    s32 mKilled = 0;
    s32 mKept = 0;
    s32 mWrong = 0;
};

inline BlastCount CountBlastSpots(const NavInput& in, s32 mineX, s32 mineY)
{
    NavGraph g;
    g.Build(in);
    const std::vector<ThrowSpot> spots = Domain::ThrowSpots(g, mineX, mineY, false);
    const s32 mineNode = g.NodeAt(mineX, mineY, false, 12);
    BlastCount count;
    if (mineNode < 0)
    {
        count.mWrong = 1000000;
        return count;
    }
    const s32 mx = g.Nodes()[mineNode].mX;
    const s32 my = g.Nodes()[mineNode].mY;
    const ThrowArc::Point target{mx, my};
    for (std::size_t i = 0; i < g.Nodes().size(); i++)
    {
        const NavNode& n = g.Nodes()[i];
        const s32 dx = std::abs(n.mX - mx);
        const s32 dy = n.mY - my;
        if (dx == 0 || dx > 450 || std::abs(dy) > 200 || (dx <= 118 && std::abs(dy) <= 55))
        {
            continue;
        }
        for (ThrowSpot::Kind kind : kAllThrows)
        {
            const ThrowArc::Flight flight = ThrowArc::Throw(in, n.mX, n.mY, false, mx < n.mX, kind, &target);
            if (flight.mHit < 0)
            {
                continue;
            }
            const ThrowArc::Point& end = flight.mPoints.back();
            const bool across = std::abs(end.mX - n.mX) <= 85;
            const bool killed = across && n.mY - end.mY >= -70 && n.mY - end.mY <= 95;
            bool present = false;
            for (const ThrowSpot& spot : spots)
            {
                present = present || (spot.mNode == static_cast<s32>(i) && spot.mKind == kind);
            }
            count.mNearAcross += across ? 1 : 0;
            count.mKilled += killed ? 1 : 0;
            count.mKept += killed ? 0 : 1;
            count.mWrong += present == killed ? 1 : 0;
        }
    }
    return count;
}

// ---- AO nav ----

inline NavInput TwoLifts(s32 secondX1)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, secondX1, 300, secondX1 + 76, 324));
    return in;
}

// The cell a fall off the right end of the floor at upY (at 287) comes down in, or -1 for no fall
inline s32 FallsTo(bool ae, s32 upY, s32 lowY, s32 lowX2, bool soft = false)
{
    NavInput in = AoInput();
    in.mIsAe = false;
    in.mLines.push_back(Line(0, upY, 300, upY, 0));
    in.mLines.push_back(Line(0, lowY, lowX2, lowY, 0));
    if (soft)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 0, lowY - 30, 2000, lowY + 20));
        in.mFeatures.back().mAnyScale = true;
    }
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(287, upY, false);
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mKind == EdgeKind::eFall)
        {
            return g.Nodes()[e.mTo].mX;
        }
    }
    return -1;
}

// ---- AO saw ----

inline NavInput SawRoom(s32 exitX)
{
    NavInput in;
    // The lever's ledge, joined to the floor under it by a hoist, and the saw over the floor
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(0, 200, 600, 200, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 100, 100, 124, 195));
    NavFeature saw = Feature(FeatureKind::eSaw, 300, 170, 350, 200);
    saw.mSwitch = 9;
    in.mFeatures.push_back(saw);
    NavFeature exit = Feature(FeatureKind::eDoor, exitX, 80, exitX + 24, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

inline World SawWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1001, 20, 80, 94, 104);
    lever.mSwitch = 9;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2001, 300, 170, 324, 200));
    return world;
}

inline bool ExitNeedsSligDead(const Domain& domain, u32 sligId)
{
    bool any = false;
    for (const Goap::Action& a : domain.mActions)
    {
        if (domain.mSteps[a.mTag].mKind != StepKind::eExit)
        {
            continue;
        }
        any = true;
        bool needs = false;
        for (const Goap::Fact& f : a.mPre)
        {
            needs = needs || (f.mKey == Key::Mud(sligId) && f.mValue == 2);
        }
        if (!needs)
        {
            return false;
        }
    }
    return any;
}

// ---- A fart that is flown (Feeco Depot) ----

// A room 600 wide and 200 high with a wall down its middle that stops 60 short of the ceiling
inline NavInput FartRoom(bool wallToCeiling)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 600, 300, 0));
    in.mLines.push_back(Line(0, 100, 600, 100, 3));
    in.mLines.push_back(Line(0, 100, 0, 300, 1));
    in.mLines.push_back(Line(600, 100, 600, 300, 2));
    in.mLines.push_back(Line(300, wallToCeiling ? 100 : 160, 300, 300, 1));
    return in;
}

inline bool WayCrosses(FartFlight::Point from, const std::vector<FartFlight::Point>& corners, const NavLine& line)
{
    return FartFlight::Through(from, corners, line);
}

// The fart as EvilFart.cpp moves it: a fifth of a pixel a frame more each frame a way is held, up to 4, and a
// fifth less each frame it is not
inline void FlyFart(s32& x100, s32& y100, s32& vx, s32& vy, u32 held)
{
    const auto axis = [](s32& v, bool more, bool less)
    {
        if (more && v < 400)
        {
            v += 20;
        }
        if (less && v > -400)
        {
            v -= 20;
        }
        if (!more && !less)
        {
            v += v > 0 ? -20 : (v < 0 ? 20 : 0);
        }
    };
    axis(vx, (held & Btn::eRight) != 0, (held & Btn::eLeft) != 0);
    axis(vy, (held & Btn::eDown) != 0, (held & Btn::eUp) != 0);
    x100 += vx;
    y100 += vy;
}

// A floor with a Brew machine at its left, a mine in the way and the way out beyond it; a wall between them that
// leaves a gap over it, and a gate in that gap if asked for
inline NavInput BrewCorridor(bool gate)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 800, 300, 0));
    in.mLines.push_back(Line(0, 100, 800, 100, 3));
    in.mLines.push_back(Line(0, 100, 0, 300, 1));
    in.mLines.push_back(Line(800, 100, 800, 300, 2));
    // (four in a row: too many to hop)
    for (s32 i = 0; i < 4; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, 500 + i * 25, 280, 524 + i * 25, 304);
        mine.mSwitch = World::HazardSwitch(2000 + i);
        in.mFeatures.push_back(mine);
    }
    NavFeature exit = Feature(FeatureKind::eDoor, 700, 280, 724, 304);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    if (gate)
    {
        NavFeature g = Feature(FeatureKind::eBarrier, 388, 200, 412, 300);
        g.mSwitch = 40;
        g.mStartClosed = true;
        in.mFeatures.push_back(g);
        // (and nothing gets over it)
        in.mLines.push_back(Line(400, 100, 400, 220, 1));
    }
    return in;
}

inline World BrewWorld(bool orb)
{
    World world;
    for (u32 i = 0; i < 4; i++)
    {
        Entity mine = MakeEntity(EntityKind::eMine, 2000 + i, 500 + i * 25, 280, 524 + i * 25, 304);
        mine.mSwitch = World::HazardSwitch(mine.mId);
        world.mEntities.push_back(mine);
    }
    Entity brew = MakeEntity(EntityKind::eBrew, 3000, 100, 266, 124, 302);
    brew.mCamera = 1;
    // (the Brews it has, as the game's map gives them, and left: GameView)
    brew.mInputs[0] = 4;
    brew.mState = 4;
    world.mEntities.push_back(brew);
    if (orb)
    {
        Entity o = MakeEntity(EntityKind::eSecurityOrb, 3001, 200, 150, 224, 174);
        o.mCamera = 1;
        world.mEntities.push_back(o);
    }
    return world;
}

inline const Goap::Action* FartAction(const Domain& d, u32 target)
{
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& s = d.mSteps[a.mTag];
        // (flown from a machine: one left by the mine names no machine)
        if (s.mKind == StepKind::eFartBomb && s.mEntity == target && s.mOther != 0)
        {
            return &a;
        }
    }
    return nullptr;
}

// A lobby (2) with its own door out of the level and one to a path (5) that leaves it too, both of which can be
// shut; and a junction (9) that leads to the paths 3 and 4, which leave the level
inline LevelGraph LobbyLevel()
{
    std::vector<PathSummary> paths(5);
    paths[0].mPath = 2;
    paths[0].mExits = {{12, 11}, {5, 5}, {5, 9}};
    paths[1].mPath = 5;
    paths[1].mExits = {{9, 16}, {5, 2}};
    paths[2].mPath = 9;
    paths[2].mExits = {{5, 3}, {5, 4}, {5, 2}};
    paths[3].mPath = 3;
    paths[3].mExits = {{6, 1}, {5, 9}};
    paths[4].mPath = 4;
    paths[4].mExits = {{8, 1}, {5, 9}};
    LevelGraph level;
    level.Build(5, paths);
    return level;
}

// A hub (2) whose door out of the level wants a switch from each of the paths around it: 10 sets its own, 9 leads on
// to 14 which sets it, 7 sets a switch nothing wants, 1 is where he came from, and 12 is a side room of 10
inline LevelGraph HubLevel()
{
    std::vector<PathSummary> paths(6);
    paths[5].mPath = 12;
    paths[5].mExits = {{6, 10}};
    // (its door back wants what 7 sets: 7 is nearer the level's end, he is past that door when he is there)
    paths[5].mWants = {{6, 10, 77}};
    paths[0].mPath = 2;
    paths[0].mExits = {{6, 1}, {6, 10}, {6, 9}, {6, 7}, {13, 11}};
    paths[0].mWants = {{13, 11, 116}, {13, 11, 218}};
    paths[1].mPath = 10;
    paths[1].mExits = {{6, 2}, {6, 12}};
    paths[1].mSets = {116, 30};
    // (its own door back wants the same switch)
    paths[1].mWants = {{6, 2, 116}};
    paths[2].mPath = 9;
    paths[2].mExits = {{6, 14}, {6, 2}};
    paths[2].mSets = {208};
    // (a door further in, away from the level's end, wants one of the hub's too: that is not a way on)
    paths[2].mWants = {{6, 14, 116}};
    paths[3].mPath = 14;
    paths[3].mExits = {{6, 2}};
    paths[3].mSets = {218};
    paths[3].mWants = {{6, 2, 208}};
    paths[4].mPath = 7;
    paths[4].mExits = {{6, 2}};
    paths[4].mSets = {77};
    LevelGraph level;
    level.Build(6, paths);
    return level;
}

// ---- Mudanchee Vault 5's express wells on the switch that is always on ----

inline NavFeature ExpressWell(s32 sw, s32 destPath, s32 onDestPath)
{
    NavFeature f = Feature(FeatureKind::eWellExpress, 100, 100, 124, 124);
    f.mSwitch = sw;
    f.mDestLevel = 6;
    f.mDestPath = destPath;
    f.mOnDestLevel = 6;
    f.mOnDestPath = onDestPath;
    return f;
}

// A lever ledge with a Slig spawner's floor under it on the same screen; that floor goes on through a gate (switch
// 20) and off its end down to a lower floor with a Slig on it. One Slig lock before the gate (it opens the gate),
// one on the lower floor.
inline NavInput SligLockRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(150, 200, 700, 200, 0));
    in.mLines.push_back(Line(600, 300, 1000, 300, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 400, 180, 424, 204);
    gate.mSwitch = 20;
    gate.mStartClosed = true;
    in.mFeatures.push_back(gate);
    return in;
}

inline World SligLockWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104);
    lever.mSwitch = 7;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity spawned = MakeEntity(EntityKind::eSlig, 2, 212, 180, 236, 204);
    spawned.mSwitch = 7;
    world.mEntities.push_back(spawned);
    Entity first = MakeEntity(EntityKind::eSligLock, 3, 300, 150, 350, 204);
    first.mSwitch = 20;
    world.mEntities.push_back(first);
    Entity second = MakeEntity(EntityKind::eSligLock, 4, 900, 250, 975, 304);
    second.mSwitch = 21;
    world.mEntities.push_back(second);
    Entity guard = MakeEntity(EntityKind::eSlig, 5, 800, 280, 824, 304);
    world.mEntities.push_back(guard);
    world.mLockCodes[3] = {5, 6, 8};
    world.mLockCodes[4] = {6, 5, 8};
    return world;
}

inline const Goap::Action* SligLockAction(const Domain& d, u32 lock)
{
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.find("Open SligLock#" + std::to_string(lock) + " ") == 0)
        {
            return &a;
        }
    }
    return nullptr;
}

inline bool HasFact(const std::vector<Goap::Fact>& facts, u32 key, s32 value)
{
    return std::find(facts.begin(), facts.end(), Goap::Fact{key, value}) != facts.end();
}

// A ledge over the end of a floor a Slig walks, all on one screen. shadow: with an invisible zone on that floor.
inline NavInput WatchedFloor(bool shadow)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 200, 370, 200, 0));
    if (shadow)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 150, 60, 250, 204));
    }
    return in;
}

inline World WatchedWorld(bool lock)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 250, 180, 274, 204));
    if (lock)
    {
        Entity ghost = MakeEntity(EntityKind::eSlapLock, 2, 25, 80, 49, 104);
        ghost.mInputs[0] = 95;
        world.mEntities.push_back(ghost);
    }
    return world;
}

// A Slig that walks a beat: stands `pauseLeft` frames at its left end facing left, turns for 12 (blind), walks
// right a pixel a frame, stands `pauseRight` at the right end, turns, walks back
inline SligCycle::Seen BeatAt(s32 frame, s32 minX, s32 maxX, s32 pauseLeft, s32 pauseRight, s32 phase)
{
    const s32 walk = maxX - minX;
    const s32 period = pauseLeft + 12 + walk + pauseRight + 12 + walk;
    s32 t = (frame + phase) % period;
    SligCycle::Seen s;
    if (t < pauseLeft)
    {
        s.mX = minX;
        s.mFacingLeft = true;
        return s;
    }
    t -= pauseLeft;
    if (t < 12)
    {
        s.mX = minX;
        s.mFacingLeft = t < 6;
        s.mBlind = true;
        return s;
    }
    t -= 12;
    if (t < walk)
    {
        s.mX = minX + t;
        return s;
    }
    t -= walk;
    if (t < pauseRight)
    {
        s.mX = maxX;
        return s;
    }
    t -= pauseRight;
    if (t < 12)
    {
        s.mX = maxX;
        s.mFacingLeft = t >= 6;
        s.mBlind = true;
        return s;
    }
    t -= 12;
    s.mX = maxX - t;
    s.mFacingLeft = true;
    return s;
}

// Cells 25 apart from 625 down to 475: cover at both ends, the open between
inline std::vector<SligCycle::Cell> OpenBetweenCovers()
{
    std::vector<SligCycle::Cell> cells;
    for (s32 x = 625; x >= 475; x -= 25)
    {
        cells.push_back({x, x == 625 || x == 475});
    }
    return cells;
}

// Plays a crossing out a move at a time against what the Sligs really do (`at`), asking again after each roll as
// the task does. Gives how many of them saw him, or -1 if he never got there.
inline s32 PlayCrossing(const std::function<std::vector<SligCycle::Seen>(s32)>& at, s32 from, std::vector<s32>* stops = nullptr)
{
    SligCycle cycle;
    for (s32 f = 1; f <= from; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, at(f));
    }
    std::vector<SligCycle::Cell> cells = OpenBetweenCovers();
    const auto covered = [](s32 x, bool)
    {
        return x >= 625 || x <= 475;
    };
    u32 seen = 0;
    s32 frame = from;
    const auto step = [&](s32 x, bool cover)
    {
        frame++;
        const std::vector<SligCycle::Seen> now = at(frame);
        cycle.Observe(static_cast<u32>(frame), 1, now);
        for (std::size_t i = 0; i < now.size() && !cover; i++)
        {
            if (!now[i].mBlind && (now[i].mFacingLeft ? x <= now[i].mX : x >= now[i].mX))
            {
                seen |= 1u << i;
            }
        }
    };
    for (s32 tries = 0; tries < 20 && cells.size() > 1; tries++)
    {
        const SligCycle::Move move = cycle.Cross(cells, covered);
        for (s32 f = 0; f < move.mDelay; f++)
        {
            step(cells[0].mX, cells[0].mCover);
        }
        step(cells[0].mX, cells[0].mCover);
        for (s32 x = cells[0].mX - 6; x > cells[move.mTo].mX; x -= 6)
        {
            step(x, covered(x, true));
        }
        for (s32 f = 0; f <= SligCycle::kRollEnd; f++)
        {
            step(cells[move.mTo].mX, cells[move.mTo].mCover);
        }
        if (stops)
        {
            stops->push_back(cells[move.mTo].mX);
        }
        cells.erase(cells.begin(), cells.begin() + move.mTo);
    }
    return cells.size() == 1 ? static_cast<s32>(seen == 0 ? 0 : (seen & 1) + ((seen >> 1) & 1) + ((seen >> 2) & 1)) : -1;
}

// A floor, a ledge over it from 100 on with a hoist up to its end, and something that shuts in the ledge's
// second cell
inline NavInput LedgeWithFence(s32 hoistDir, bool solid)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 370, 200, 0));
    in.mLines.push_back(Line(100, 100, 300, 100, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 100, 100, 124, 195);
    hoist.mDir = hoistDir;
    in.mFeatures.push_back(hoist);
    NavFeature fence = Feature(FeatureKind::eBarrier, 125, 60, 149, 104);
    fence.mSwitch = 7;
    fence.mStartClosed = true;
    fence.mSolid = solid;
    in.mFeatures.push_back(fence);
    return in;
}

// ---- A Slig that stands guard (the Slig Barracks' first path) ----

// A floor (0..370 at 200) with a ledge over its right part (175..300 at 100) and a hoist up to the ledge's end
inline NavInput GuardedLedge(s32 hoistDir)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 370, 200, 0));
    in.mLines.push_back(Line(175, 100, 300, 100, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 175, 100, 199, 195);
    hoist.mDir = hoistDir;
    in.mFeatures.push_back(hoist);
    return in;
}

inline SligAt GuardAt(s32 x, s32 y, bool facingLeft, s32 motion)
{
    SligAt slig;
    slig.mX = x;
    slig.mY = y;
    slig.mFacingLeft = facingLeft;
    slig.mMotion = motion;
    return slig;
}

inline SligAt BeatSligAt(s32 x, s32 y, bool facingLeft, s32 motion)
{
    SligAt slig = GuardAt(x, y, facingLeft, motion);
    slig.mSeen = true;
    slig.mBeatMin = 270;
    slig.mBeatMax = 370;
    return slig;
}

// A lever on a floor (0..400 at 200), its box from 150 to 226: it is pulled from 162 or from 212
inline Entity LeverBetween()
{
    Entity lever = MakeEntity(EntityKind::eLever, 1001, 150, 180, 226, 204);
    lever.mSwitch = 9;
    return lever;
}

// A lever on the floor (0..600 at 200) and a trap door in the floor over it (250..400 at 100), with a Slig by the
// door. The lever's switch 9 opens the door itself, or sets off a timer that does (the door's switch 7).
inline NavInput TrapOverLever(bool timer)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 600, 200, 0));
    in.mLines.push_back(Line(250, 100, 300, 100, 0));
    in.mLines.push_back(Line(350, 100, 400, 100, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 300, 100, 350, 120);
    trap.mSwitch = timer ? 7 : 9;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    return in;
}

inline World TrapWorld(bool timer)
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1001, 20, 180, 94, 204);
    lever.mSwitch = 9;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2001, 300, 76, 324, 100));
    if (timer)
    {
        Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3001, 500, 20, 524, 44);
        logic.mInputs[0] = 9;
        logic.mSwitch = 7;
        logic.mHoldOnly = true;
        world.mEntities.push_back(logic);
    }
    return world;
}

inline bool UsesNeedSligDown(const Domain& domain, u32 lever, u32 slig, bool* any)
{
    bool all = true;
    *any = false;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& s = domain.mSteps[a.mTag];
        if (s.mKind != StepKind::eUse || s.mEntity != lever)
        {
            continue;
        }
        *any = true;
        bool needs = false;
        for (const Goap::Fact& f : a.mPre)
        {
            needs = needs || (f.mKey == Key::Mud(slig) && f.mValue == 2);
        }
        all = all && needs;
    }
    return all;
}

inline bool HasDrop(const Domain& domain)
{
    for (const Goap::Action& a : domain.mActions)
    {
        if (domain.mSteps[a.mTag].mKind == StepKind::eSligDrop)
        {
            return true;
        }
    }
    return false;
}

// (a try's failure for these: so long after the save, each at a place of its own unless said otherwise)
inline s32 FailedSomewhereElse(Bot::Lookahead::Stretch& stretch, s32 frames)
{
    static s32 place = 0;
    return Bot::Lookahead::Failed(stretch, frames, ++place);
}

// One frame of a flying Slig that is flown, as FlierFlight has it: its speed changed by what is held, then moved
inline void FlyAFrame(s32& x, s32& y, s32& velX, s32& velY, u32 held)
{
    Bot::FlierFlight::Step(velX, velY, held);
    x += velX;
    y += velY;
}

inline std::vector<Bot::NavLine> FoeTrackL()
{
    std::vector<Bot::NavLine> lines(3);
    lines[0] = {2493, 292, 2455, 375, 8, -1};
    lines[1] = {2455, 375, 2403, 367, 8, -1};
    lines[2] = {2403, 367, 2387, 303, 8, -1};
    return lines;
}

// A column of three screens (375 by 260 each): a floor along the bottom one, where a flying Slig spawner is, and
// on the middle one a ledge from 0 to 240 at 440 with a Slig at 200 and a security orb
inline NavInput FlierColumn()
{
    NavInput in;
    in.mLines.push_back(Line(0, 700, 375, 700, 0));
    in.mLines.push_back(Line(0, 440, 240, 440, 0));
    in.mLines.push_back(Line(300, 100, 375, 100, 0));
    return in;
}

inline World FlierColumnWorld()
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1001, 188, 420, 212, 444));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 1002, 300, 300, 324, 324));
    return world;
}

// The Barracks' boom machine rooms (path 1, screen 12): the ground with its shadows, the middle ledge and the
// top floor with a Slig each, the short platform by the door, and the machine a screen to the left
inline NavInput BoomRooms()
{
    NavInput in;
    in.mLines.push_back(Line(25, 1240, 706, 1240, 0));
    in.mLines.push_back(Line(450, 1180, 525, 1180, 0));
    in.mLines.push_back(Line(499, 1120, 725, 1120, 0));
    in.mLines.push_back(Line(601, 1179, 651, 1179, 0));
    in.mLines.push_back(Line(700, 1040, 700, 1260, 2));
    NavFeature shadow;
    shadow.mKind = FeatureKind::eInvisibleZone;
    shadow.mX1 = 349;
    shadow.mY1 = 1178;
    shadow.mX2 = 467;
    shadow.mY2 = 1248;
    in.mFeatures.push_back(shadow);
    return in;
}

inline World BoomRoomsWorld()
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13002, 75, 1208, 99, 1244));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 12007, 550, 1100, 575, 1120));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 12006, 476, 1160, 500, 1184));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 12005, 525, 1220, 550, 1240));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 12020, 451, 1099, 475, 1123));
    return world;
}

// AO, Rupture Farms' path 15, Secret Area C as the map has it: the ledge of 791 on camera (6,1), a boom machine on it, and
// a screen down (6,2) the floor of 1174 with a Slig on it under a security claw, walled at 6422 and 6747
inline NavInput LedgeOverTheNextScreen()
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(6253, 791, 6647, 791, 0));
    in.mLines.push_back(Line(6248, 1174, 6914, 1174, 0));
    in.mLines.push_back(Line(6423, 574, 6423, 889, 1));
    in.mLines.push_back(Line(6422, 1053, 6422, 1317, 1));
    in.mLines.push_back(Line(6747, 526, 6747, 1354, 2));
    return in;
}

// AO, Rupture Farms' path 15, Secret Area B as the map has it: two pits under a ledge of 213, the left one with two mines and
// the right one with five, the middle of which (5636) lies on the hoist down out of the path
inline NavInput MinePits()
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(5246, 213, 5451, 213, 0));
    in.mLines.push_back(Line(5499, 213, 5600, 213, 0));
    in.mLines.push_back(Line(5673, 213, 5886, 213, 0));
    in.mLines.push_back(Line(5278, 316, 5873, 316, 0));
    in.mLines.push_back(Line(5699, 220, 5699, 378, 2));
    in.mLines.push_back(Line(5524, 221, 5524, 387, 2));
    in.mLines.push_back(Line(5424, 219, 5424, 377, 1));
    in.mLines.push_back(Line(5573, 220, 5573, 388, 1));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5495, 215, 5521, 322));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5423, 212, 5451, 323));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5576, 214, 5602, 320));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5670, 214, 5696, 321));
    static const s32 kMines[] = {5624, 5447, 5471, 5649, 5573, 5598, 5674};
    for (u32 i = 0; i < 7; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, kMines[i], 294, kMines[i] + 24, 318);
        mine.mSwitch = World::HazardSwitch(3004 + i);
        in.mFeatures.push_back(mine);
    }
    return in;
}

// ---- Flying mines ----

// A mine as MovingBomb.cpp has it go: round a closed track, from a stand half a pixel a frame faster each frame
// up to its pace, on from one line to the next with what is left of the step
struct TestMine final
{
    std::vector<s32> mXs;
    std::vector<s32> mYs;
    double mPace = 6.734;
    double mSpeed = 0.0;
    double mAlong = 0.0;
    // Its box changes with its animation, which comes round every 8 frames
    bool mPulses = false;
    s32 mTick = 0;

    double Length() const
    {
        double length = 0.0;
        for (std::size_t i = 0; i + 1 < mXs.size(); i++)
        {
            length += std::hypot(static_cast<double>(mXs[i + 1] - mXs[i]), static_cast<double>(mYs[i + 1] - mYs[i]));
        }
        return length;
    }
    void Step()
    {
        mSpeed = std::min(mPace, mSpeed + 0.5);
        mAlong = std::fmod(mAlong + mSpeed, Length());
        mTick++;
    }
    BombCycle::Seen Seen(u32 id) const
    {
        double left = mAlong;
        double x = static_cast<double>(mXs[0]);
        double y = static_cast<double>(mYs[0]);
        for (std::size_t i = 0; i + 1 < mXs.size(); i++)
        {
            const double dx = static_cast<double>(mXs[i + 1] - mXs[i]);
            const double dy = static_cast<double>(mYs[i + 1] - mYs[i]);
            const double side = std::hypot(dx, dy);
            if (left <= side)
            {
                x = static_cast<double>(mXs[i]) + dx * left / side;
                y = static_cast<double>(mYs[i]) + dy * left / side;
                break;
            }
            left -= side;
        }
        BombCycle::Seen seen;
        seen.mId = id;
        seen.mX = static_cast<s32>(x * 256.0);
        seen.mY = static_cast<s32>(y * 256.0);
        seen.mLeft = mPulses ? -9 - mTick % 8 : -11;
        seen.mTop = mPulses ? -24 - (mTick % 8) / 2 : -26;
        seen.mRight = mPulses ? 14 - (mTick % 8) / 2 : 13;
        seen.mBottom = -4;
        return seen;
    }
};

// The second mine of the Barracks' path 5: round a box 125 wide and 120 high
inline TestMine BoxMine()
{
    TestMine mine;
    mine.mXs = {3875, 4000, 4000, 3875, 3875};
    mine.mYs = {340, 340, 460, 460, 340};
    return mine;
}

inline bool SameBox(const BombCycle::Box& box, const BombCycle::Seen& seen, s32 within)
{
    return std::abs(box.mX1 - (seen.mX / 256 + seen.mLeft)) <= within && std::abs(box.mY1 - (seen.mY / 256 + seen.mTop)) <= within && std::abs(box.mX2 - (seen.mX / 256 + seen.mRight)) <= within && std::abs(box.mY2 - (seen.mY / 256 + seen.mBottom)) <= within;
}

// The track of BoxMine as the map has it (OGData::eLineTypes: 8 is a track), and a mine put on its top side
inline NavInput BoxTrack()
{
    NavInput in;
    in.mLines.push_back(Line(3875, 340, 4000, 340, 8));
    in.mLines.push_back(Line(4000, 340, 4000, 460, 8));
    in.mLines.push_back(Line(4000, 460, 3875, 460, 8));
    in.mLines.push_back(Line(3875, 460, 3875, 340, 8));
    in.mFeatures.push_back(Feature(FeatureKind::eFlyingMine, 3925, 330, 3950, 350));
    return in;
}

// A track whose lines lead into a round it then goes on going round (Scrabania's path 7, by the lever at 1389,2216),
// and a mine on its lead that waits for switch 35, going from 4 a frame up to 8 (AO's start and top speeds, x256)
inline NavInput LassoTrack()
{
    NavInput in;
    in.mLines.push_back(Line(1000, 100, 1200, 100, 8));
    in.mLines.push_back(Line(1200, 100, 1300, 100, 8));
    in.mLines.push_back(Line(1300, 100, 1300, 200, 8));
    in.mLines.push_back(Line(1300, 200, 1200, 200, 8));
    in.mLines.push_back(Line(1200, 200, 1200, 100, 8));
    NavFeature mine = Feature(FeatureKind::eFlyingMine, 990, 76, 1014, 100);
    mine.mA = 35;
    mine.mB = 1024;
    mine.mC = 2048;
    in.mFeatures.push_back(mine);
    return in;
}

inline std::vector<GoToTask::Body> BodiesOf(const NavGraph& g, const NavEdge* edge, bool rest)
{
    std::vector<s32> path{static_cast<s32>(edge - g.Edges().data())};
    std::vector<GoToTask::Body> out;
    GoToTask::Bodies(g, path, 0, 1, false, rest, out);
    return out;
}

// A floor with a mine that goes up and down through it at 400: down to `bottom`
inline TestMine ShaftMine(s32 bottom)
{
    TestMine mine;
    mine.mXs = {400, 409, 409, 400, 400};
    mine.mYs = {-60, -60, bottom, bottom, -60};
    mine.mPace = 3.5;
    return mine;
}

inline BombCycle Watched(TestMine& mine, u32& frame)
{
    BombCycle cycle;
    BombCycle::Track track;
    track.mXs = mine.mXs;
    track.mYs = mine.mYs;
    cycle.SetTracks(5, {track});
    for (frame = 1; frame <= 300; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    frame--;
    return cycle;
}

// A floor that ends at `end`, a gap, and a ledge `rise` over it whose edge (grabbed going left... right here)
// starts `out` from the last cell
inline NavInput HopToLedge(s32 out, s32 rise)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 125, 200, 0));
    in.mLines.push_back(Line(112 + out, 200 - rise, 400, 200 - rise, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 112 + out, 200 - rise, 112 + out + 24, 224 - rise);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    return in;
}

inline NavInput CorridorWithUxb()
{
    // Six UXBs in a row: too many to hop or to clear with a running jump
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    for (s32 i = 0; i < 6; i++)
    {
        NavFeature uxb = Feature(FeatureKind::eHazard, 300 + i * 25, 80, 324 + i * 25, 104);
        uxb.mSwitch = World::HazardSwitch(4000 + i);
        in.mFeatures.push_back(uxb);
    }
    NavFeature exit = Feature(FeatureKind::eDoor, 700, 80, 724, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

// A pen: the stretch 0..374 of the floor at 100, with one Slog the map puts there awake
inline World PenWorld()
{
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 7, 100, 80, 124, 100);
    slog.mSwitch = World::HazardSwitch(7);
    slog.mInputs[0] = 60;
    slog.mInputs[2] = 0;
    slog.mInputs[3] = 374;
    slog.mInputs[4] = 100;
    world.mEntities.push_back(slog);
    return world;
}

// A lever (switch 51) on the corridor's near side; a timer trigger's two outputs (105, 106) that follow it; and a
// logic that toggles 107 when 105 and 106 change together within its delay
inline World ToggleWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 50, 80, 124, 104);
    lever.mSwitch = 51;
    Entity outA = MakeEntity(EntityKind::eSwitchLogic, 20, 0, 0, 10, 10);
    outA.mHoldOnly = true;
    outA.mInputs[0] = 51;
    outA.mSwitch = 105;
    Entity outB = outA;
    outB.mId = 21;
    outB.mSwitch = 106;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 22, 0, 0, 10, 10);
    logic.mSwitch = 107;
    logic.mOp = 2;
    logic.mState = 30;
    logic.mInputs[0] = 105;
    logic.mInputs[1] = 106;
    world.mEntities = {lever, outA, outB, logic};
    return world;
}

inline const Goap::Action* ActionNamed(const Domain& domain, const std::string& start)
{
    for (const Goap::Action& a : domain.mActions)
    {
        if (a.mName.rfind(start, 0) == 0)
        {
            return &a;
        }
    }
    return nullptr;
}

inline bool Gives(const Goap::Action& a, u32 key, s32 value)
{
    return std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{key, value}) != a.mEffects.end();
}

inline bool Wants(const Goap::Action& a, u32 key, s32 value)
{
    return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{key, value}) != a.mPre.end();
}

// Two levers (switches 10 and 11) and a logic that wants them within `delay` frames of each other
inline World TwoLevers(s32 delay)
{
    World world;
    Entity leverA = MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104);
    leverA.mSwitch = 10;
    Entity leverB = MakeEntity(EntityKind::eLever, 2, 100, 80, 174, 104);
    leverB.mSwitch = 11;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3, 0, 0, 10, 10);
    logic.mSwitch = 5;
    logic.mOp = 2;
    logic.mState = delay;
    logic.mInputs[0] = 10;
    logic.mInputs[1] = 11;
    world.mEntities = {leverA, leverB, logic};
    return world;
}

// A floor at 200 he starts on, and one at 100 over its right half that a Slig walks, with a hoist up to its left
// end and an electric wall (switch 30, off) across it
inline NavInput ZapRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    in.mLines.push_back(Line(150, 100, 400, 100, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 150, 100, 174, 200);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavFeature wall = Feature(FeatureKind::eBarrier, 250, 60, 274, 100);
    wall.mBeam = true;
    wall.mSwitch = 30;
    in.mFeatures.push_back(wall);
    return in;
}

// A floor at 200 with a ledge 80 over its right part and a hoist up to the ledge's left end at 162; `wall`: a
// wall at 75 that cuts the floor off behind the cell three short of the hoist
inline NavInput StandJumpRoom(bool wall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    in.mLines.push_back(Line(150, 120, 400, 120, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 150, 120, 174, 200);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    if (wall)
    {
        in.mLines.push_back(Line(75, 100, 75, 200, 1));
    }
    return in;
}

inline bool HasStandJump(const NavGraph& g, s32 from, s32 to)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kStandJumpCost)
        {
            return true;
        }
    }
    return false;
}

// A floor two screens long at 200 (a screen is 375 wide), and a ledge at 120 from over the first screen's end to the
// middle of the second, with a hoist up to it. `pen`: the first screen is a Slog's stretch (the map's Slog 7), come onto along the floor.
inline NavInput TwoScreenFloor(bool pen)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    // (the ledge starts over the first screen's last cells, with a wall at its end down to a tunnel's height over
    // the floor: nothing comes down off it onto the first screen)
    in.mLines.push_back(Line(325, 120, 600, 120, 0));
    in.mLines.push_back(Line(325, 40, 325, 160, 1));
    in.mLines.push_back(Line(325, 40, 325, 160, 2));
    NavFeature hoist = Feature(FeatureKind::eHoist, 450, 120, 474, 200);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    if (pen)
    {
        NavFeature stretch = Feature(FeatureKind::eDanger, 0, 140, 374, 206);
        stretch.mA = 1;
        stretch.mId = 7;
        stretch.mSwitch = World::HazardSwitch(7);
        in.mFeatures.push_back(stretch);
    }
    return in;
}

// ---- What Bonewerkz taught (the things that fall, the Sligs asleep, the shot's reach, the far flier) ----

// A half-scale floor with a thing that falls over and over nine pixels left of a lever's cell, as the crates of
// Bonewerkz' path 3 are over Lever#15000: its box is 9 wide, his 13
struct CrateFloor final
{
    NavGraph mNav;
    World mWorld;
    s32 mLeverX = 0;
    s32 mStep = 0;

    // ledge: a ledge at 110 over the lever's cell and two cells each side of it, with a hoist up to it there
    explicit CrateFloor(s32 crateY, s32 fallIn, bool ledge = false)
    {
        NavInput in;
        in.mLines.push_back(Line(0, 160, 400, 160, 4));
        if (ledge)
        {
            NavGraph plain;
            plain.Build(in);
            const s32 x = plain.Nodes()[plain.NodeAt(170, 160, true, 8)].mX;
            const s32 step = NavGraph::GridStep(true);
            in.mLines.push_back(Line(x - 2 * step - step / 2, 110, x + 2 * step + step / 2, 110, 4));
            NavFeature hoist = Feature(FeatureKind::eHoist, x - step / 2, 110, x + step / 2, 160);
            hoist.mHalf = true;
            in.mFeatures.push_back(hoist);
        }
        mNav.Build(in);
        mStep = NavGraph::GridStep(true);
        mLeverX = mNav.Nodes()[mNav.NodeAt(170, 160, true, 8)].mX;
        RockAt crate;
        crate.mX = mLeverX - 9;
        crate.mY = crateY;
        crate.mHalf = true;
        crate.mFallIn = fallIn;
        crate.mBoxX1 = crate.mX - 5;
        crate.mBoxX2 = crate.mX + 4;
        mWorld.mFallers.push_back(crate);
    }

    // What it says of the walk from `cells` cells right of the lever's cell to it
    GoToTask::FallerCall Ask(s32 cells, s32& lastLeft, s32 waits, bool settled = true) const
    {
        const s32 x = mLeverX + cells * mStep;
        const s32 from = mNav.NodeAt(x, 160, true, 2);
        std::vector<s32> path;
        EXPECT_TRUE(mNav.FindPath(from, mNav.NodeAt(mLeverX, 160, true, 2), nullptr, path));
        return GoToTask::Faller(mNav, mWorld, path, from, x - 7, x + 6, settled, lastLeft, waits);
    }
};

// A floor, a lift from its end down to a floor that goes on from under it
inline NavInput GlukkonLiftRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(176, 400, 400, 400, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mA = 1;
    in.mFeatures.push_back(top);
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 400, 176, 424));
    return in;
}

// A floor across three screens, with a transition at each end of the middle one to the screen beyond it
inline NavInput HiddenPassage()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 1125, 100, 0));
    NavFeature right = Feature(FeatureKind::ePathExit, 375, 57, 426, 108);
    right.mAnyScale = true;
    right.mDestCamera = 7;
    in.mFeatures.push_back(right);
    NavFeature left = Feature(FeatureKind::ePathExit, 699, 57, 750, 108);
    left.mAnyScale = true;
    left.mDestCamera = 5;
    in.mFeatures.push_back(left);
    // (something of each of those screens, which says where it is)
    NavFeature seven = Feature(FeatureKind::eZCover, 900, 0, 910, 10);
    seven.mCamera = 7;
    seven.mCell = 2;
    in.mFeatures.push_back(seven);
    NavFeature five = Feature(FeatureKind::eZCover, 100, 0, 110, 10);
    five.mCamera = 5;
    five.mCell = 0;
    in.mFeatures.push_back(five);
    return in;
}

// Two doors that lead to each other, one of which names its path by number and another level
inline NavInput TwinLevelDoors(s32 path)
{
    NavInput in;
    in.mPath = path;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 300, 400, 300, 0));
    NavFeature a = Feature(FeatureKind::eDoor, 350, 80, 374, 104);
    a.mA = 1;
    a.mB = 2;
    a.mCamera = 1;
    a.mDestCamera = 2;
    a.mDestPath = 9;
    a.mDestLevel = 5;
    in.mFeatures.push_back(a);
    NavFeature b = Feature(FeatureKind::eDoor, 50, 280, 74, 304);
    b.mA = 2;
    b.mB = 1;
    b.mCamera = 2;
    b.mDestCamera = 1;
    in.mFeatures.push_back(b);
    return in;
}

// A floor with a lever at its start, and a drill the lever's switch sets going over a Slog put to sleep
inline World DrilledSlogWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 10, 50, 80, 124, 104);
    lever.mSwitch = 76;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity drill = MakeEntity(EntityKind::eDrill, 20, 300, 0, 324, 100);
    drill.mSwitch = 76;
    drill.mInputs[0] = 1;
    world.mEntities.push_back(drill);
    RockAt slog;
    slog.mX = 312;
    slog.mY = 100;
    world.mSlogsAsleepAt.push_back(slog);
    world.mSlogsAsleepGone.push_back(false);
    return world;
}

// The Mines' path 2 by Secret 5: a ledge on one screen over the floor of an awake Slig on the screen below, a hoist up from
// that floor a cell past the Slig, and the floor going on left onto the next screen. The Slig is of the map, not made yet.
inline NavInput RollPastRoom()
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(600, 720, 824, 720, 0));
    in.mLines.push_back(Line(650, 880, 875, 880, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 800, 720, 824, 875));
    return in;
}

// Brewery path 20 (Zulag 13), the floor of 1260 as its data has it: the slam doors of 2362 (switch 115) and 2462 (switch
// 150), and the foot switches that flip them, at 2312 (150), 2412 (115) and 2512 (150)
inline void Zulag13Doors(NavInput& in, World& world)
{
    in.mIsAe = false;
    in.mLines.push_back(Line(2212, 1260, 2812, 1260, 0));
    const s32 doorX[2] = {2350, 2450};
    const s32 doorSw[2] = {115, 150};
    for (s32 i = 0; i < 2; i++)
    {
        NavFeature door = Feature(FeatureKind::eBarrier, doorX[i], 1260, doorX[i] + 24, 1284);
        door.mSwitch = doorSw[i];
        door.mSolid = true;
        in.mFeatures.push_back(door);
    }
    const s32 plateX[3] = {2300, 2400, 2500};
    const s32 plateSw[3] = {150, 115, 150};
    for (s32 i = 0; i < 3; i++)
    {
        Entity plate = MakeEntity(EntityKind::eFootSwitch, 7000 + static_cast<u32>(i), plateX[i], 1240, plateX[i] + 24, 1264);
        plate.mSwitch = plateSw[i];
        plate.mOp = 2;
        world.mEntities.push_back(plate);
        NavFeature feature = Feature(FeatureKind::ePlate, plateX[i], 1240, plateX[i] + 24, 1264);
        feature.mSwitch = plateSw[i];
        in.mFeatures.push_back(feature);
    }
}

// AE, saving them, the Brewery's Zulag 7: #11000 from 887,720 under Drill#11003 (899..921, its bottom 641 up to 722 down,
// a frame a pixel) to the lift's stop of 962, told now: off some 54 frames on, clear only with the drill up over its head
// the while its middle is within 3 of the drill
inline SweepAt Zulag7Drill(s32 bottom, s32 phase)
{
    SweepAt s;
    s.mId = 11003;
    s.mVertical = true;
    s.mSign = 1;
    s.mX1 = 899;
    s.mX2 = 921;
    s.mY1 = bottom - 4;
    s.mY2 = bottom;
    s.mOffset = (bottom - 641) * 256;
    s.mTravel = 81 * 256;
    s.mSpeed = 256;
    s.mPhase = phase;
    return s;
}

// Where a flying Slig's grenade thrown right from its point (bx, by) at speed100 first comes down on a floor at floorY, or
// hits the underside or side of a block (blockX1..blockX2, blockTop..blockBottom): false if it hits the block
inline bool GrenadeDownBy(s32 bx, s32 by, s32 speed100, s32 blockX1, s32 blockX2, s32 blockTop, s32 blockBottom, s32 floorY, s32& downX)
{
    for (s32 t = 1; t < 100; t++)
    {
        s32 gx = 0;
        s32 gy = 0;
        Bot::FlierFlight::GrenadeAt(bx, by, false, t, speed100, gx, gy);
        if (gx >= blockX1 && gx <= blockX2 && gy >= blockTop && gy <= blockBottom)
        {
            return false;
        }
        if (gy >= floorY)
        {
            downX = gx;
            return true;
        }
    }
    return false;
}

// AO save_all, RuptureFarms' path 18: one hello is answered by one Mudokon, none while another is alerted and only the
// nearest to Abe (Mudokon::IAmNearestToAbe)
inline Entity AoTalkMud(u32 id, s32 x)
{
    Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, 290, x + 12, 314);
    e.mLive = true;
    e.mLiveX = x;
    e.mLiveY = 314;
    return e;
}

// AO save_all, Stock Yards' path 1: a Slig is lured off its screen under a claw only if it stays on that screen's side of its
// beat, and not from a ledge another Slig walks
inline int CountLureActions(bool isAe, bool saves, s32 beatMin, s32 beatMax, bool otherOnLedge, bool otherGone)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2600, 316, 3600, 316, 0));
    in.mLines.push_back(Line(3500, 220, 4600, 220, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 3007, 3439, 296, 3463, 316);
    slig.mBeatMin = beatMin;
    slig.mBeatMax = beatMax;
    world.mEntities.push_back(slig);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 3020, 3388, 168, 3412, 192));
    if (otherOnLedge)
    {
        Entity other = MakeEntity(EntityKind::eSlig, 2006, 4470, 200, 4494, 220);
        other.mBeatMin = 3536;
        other.mBeatMax = 4538;
        other.mGone = otherGone;
        world.mEntities.push_back(other);
    }
    const s32 abe = g.NodeAt(3330, 316, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    int lures = 0;
    for (const Goap::Action& a : d.mActions)
    {
        lures += a.mName.rfind("Lure Slig#", 0) == 0 ? 1 : 0;
    }
    return lures;
}

// AO save_all, Stock Yards' path 1, Secret Area B: a pair is not taken over from a cell level with the one that shoots, with
// no wall between
inline std::vector<s32> TakeOverCellYs(bool saves, bool wall)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 400, 400, 400, 0));
    in.mLines.push_back(Line(480, 400, 615, 400, 0));
    in.mLines.push_back(Line(250, 300, 615, 300, 0));
    if (wall)
    {
        in.mLines.push_back(Line(440, 340, 440, 400, 1));
    }
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 8006, 500, 280, 524, 300);
    a.mBeatMin = 250;
    a.mBeatMax = 615;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 8007, 560, 380, 584, 400);
    b.mBeatMin = 480;
    b.mBeatMax = 615;
    world.mEntities.push_back(b);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 8020, 300, 100, 324, 124));
    const s32 abe = g.NodeAt(310, 400, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<s32> ys;
    for (const Goap::Action& act : d.mActions)
    {
        const std::string prefix = "Take over Slig#8006 for Slig#8007 to shoot, then that one, from ";
        if (act.mName.rfind(prefix, 0) == 0)
        {
            ys.push_back(std::stoi(act.mName.substr(act.mName.rfind(',') + 1)));
        }
    }
    return ys;
}

// AO save_all, the Rupture Farms return's path 16: the second of a pair, taken over once it has shot the first, is walked on
// along its floor onto the next screen to shoot the Slig there (and on its way any other level with it): "Possess the second
// Slig and go left killing all Sligs you encounter". Without, he walked past Slig#1005 himself, some 20 deaths a seed, and gave
// up on Mudokons #1003 and #4005 beyond it.
inline const Goap::Action* PairShootsOn(const Domain& d, const std::string& target)
{
    for (const Goap::Action& act : d.mActions)
    {
        if (act.mName.rfind("Take over Slig#2000 for Slig#2001 to shoot, then that one, from ", 0) == 0 && act.mName.find(" and shoot Slig#" + target) != std::string::npos)
        {
            return &act;
        }
    }
    return nullptr;
}

inline Domain PairOnScreens(bool saves, bool shootsPossessed, bool gap)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    // one floor over three screens (the first at 240..615, the second at 1264..1639, the third at 2288..2663), and the ledge he
    // chants from over the third
    if (gap)
    {
        // (the gap on the second screen, from 1450 to past its edge: between the screens nothing is seen, and the walk over
        // the edge was there with the floor broken off-screen)
        in.mLines.push_back(Line(240, 314, 1450, 314, 0));
        in.mLines.push_back(Line(1650, 314, 2663, 314, 0));
    }
    else
    {
        in.mLines.push_back(Line(240, 314, 2663, 314, 0));
    }
    in.mLines.push_back(Line(2463, 213, 2663, 213, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 2000, 2402, 292, 2426, 316);
    a.mBeatMin = 2304;
    a.mBeatMax = 2600;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 2001, 2426, 292, 2450, 316);
    b.mBeatMin = 2304;
    b.mBeatMax = 2600;
    world.mEntities.push_back(b);
    Entity c = MakeEntity(EntityKind::eSlig, 1005, 1434, 295, 1458, 319);
    c.mBeatMin = 1300;
    c.mBeatMax = 1600;
    c.mInputs[Domain::kSligShootsPossessed] = shootsPossessed ? 1 : 0;
    world.mEntities.push_back(c);
    Entity e = MakeEntity(EntityKind::eSlig, 4004, 452, 291, 476, 315);
    e.mBeatMin = 300;
    e.mBeatMax = 600;
    world.mEntities.push_back(e);
    const s32 abe = g.NodeAt(2538, 213, false);
    EXPECT_GE(abe, 0);
    return Domain::Build(g, world, abe, nullptr, false, saves);
}

// AO, saving them, the Stock Yards' path 3 (Secret D): the pair on the top floor of the one screen (2402, 2426 at 214), the screen
// of 240..615 beyond with the top floor 214 over the lower 314 and on it a Slig that shoots at one taken over (4004, 515,214) and
// two that don't on the lower floor (4005 at 464, 4006 at 564), as the host comes onto it from the top floor: "Head left with it,
// kill the Slig up there, 'look out', shoot the two below".
inline Domain PairOnTwoFloors(bool saves, s32 sps, bool chasers = false)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(440, 214, 2663, 214, 0));
    in.mLines.push_back(Line(240, 314, 2663, 314, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2000, 2402, 190, 2426, 214));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2001, 2426, 190, 2450, 214));
    Entity top = MakeEntity(EntityKind::eSlig, 4004, 503, 190, 527, 214);
    top.mInputs[Domain::kSligShootsPossessed] = 1;
    world.mEntities.push_back(top);
    Entity a = MakeEntity(EntityKind::eSlig, 4005, 452, 290, 476, 314);
    a.mInputs[Domain::kSligShootsPossessed] = sps > 1 ? 1 : 0;
    Entity b = MakeEntity(EntityKind::eSlig, 4006, 552, 290, 576, 314);
    // (the two of the lower floor come from spawners that were set off, and are out and after him)
    for (Entity* chaser : chasers ? std::vector<Entity*>{&a, &b} : std::vector<Entity*>{})
    {
        chaser->mSwitch = 66;
        chaser->mInputs[0] = 1;
        // (put where the spawner is, 120 over the floor it is out on)
        chaser->mY1 = 168;
        chaser->mY2 = 192;
        chaser->mLive = true;
        chaser->mLiveX = chaser->CentreX();
        chaser->mLiveY = 314;
    }
    world.mEntities.push_back(a);
    world.mEntities.push_back(b);
    const s32 abe = g.NodeAt(2538, 314, false);
    EXPECT_GE(abe, 0);
    return Domain::Build(g, world, abe, nullptr, false, saves);
}

// AO, the Rupture Farms return's path 16: the spawner of 3276,213 whose Slig starts out after him, its switch (172) on. Back
// from the west along 213 to the lever of 3387, its Slig was made behind him as he came onto the screen and shot him at
// 3475, 76 times. Not onto that floor of its screen along it from another screen until the Slig is dead or the switch is
// off. Only from its side of the screen (it is made behind him), and the floor under it is left be.
inline Domain ChaseSpawnerScreens(bool isAe, bool switchOn, bool shrykull, s32* abe, s32* lever, s32* below, s32* belowOn, s32 spawnerX = 3276, bool shrykullRescue = false)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    // (213 over the two screens 2288..2663 and 3312..3687, to the ledge's end at 3462; 314 under it all the way)
    in.mLines.push_back(Line(2400, 213, 3462, 213, 0));
    in.mLines.push_back(Line(2288, 314, 3687, 314, 0));
    World world;
    Entity spawner = MakeEntity(EntityKind::eSlig, 3005, spawnerX - 12, 190, spawnerX + 12, 213);
    spawner.mSwitch = 172;
    spawner.mInputs[0] = 1;
    world.mEntities.push_back(spawner);
    if (shrykullRescue)
    {
        // (a Mudokon whose rescue sets its switch, in a path with a Shrykull portal)
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 3010, 600, 290, 624, 314);
        portal.mShrykullCount = 2;
        world.mEntities.push_back(portal);
        Entity mud = MakeEntity(EntityKind::eMudokon, 3011, 500, 290, 524, 314);
        mud.mSwitch = 172;
        world.mEntities.push_back(mud);
    }
    world.mSwitches[172] = switchOn ? 1 : 0;
    world.mShrykull = shrykull;
    GameView::MarkChaseSpawnEntries(in, world);
    NavGraph g;
    g.Build(in);
    *abe = g.NodeAt(2538, 213, false);
    *lever = g.NodeAt(3387, 213, false);
    *below = g.NodeAt(2538, 314, false);
    *belowOn = g.NodeAt(3387, 314, false);
    EXPECT_GE(*abe, 0);
    EXPECT_GE(*lever, 0);
    EXPECT_GE(*below, 0);
    EXPECT_GE(*belowOn, 0);
    return Domain::Build(g, world, *abe, nullptr, false, true);
}

// ---- Kept grenade flights and the switch zones over him ----

inline void ExpectSameFlight(const ThrowArc::Flight& a, const ThrowArc::Flight& b)
{
    ASSERT_EQ(a.mPoints.size(), b.mPoints.size());
    for (std::size_t i = 0; i < a.mPoints.size(); i++)
    {
        EXPECT_EQ(a.mPoints[i].mX, b.mPoints[i].mX);
        EXPECT_EQ(a.mPoints[i].mY, b.mPoints[i].mY);
    }
    EXPECT_EQ(a.mHit, b.mHit);
    EXPECT_EQ(a.mSure, b.mSure);
    EXPECT_EQ(a.mUnder, b.mUnder);
}

inline void ExpectSameGrenadeTargets(const std::vector<Domain::GrenadeTarget>& a, const std::vector<Domain::GrenadeTarget>& b)
{
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); i++)
    {
        EXPECT_EQ(a[i].mSlig, b[i].mSlig);
        EXPECT_EQ(a[i].mFloorY, b[i].mFloorY);
        EXPECT_EQ(a[i].mX1, b[i].mX1);
        EXPECT_EQ(a[i].mX2, b[i].mX2);
        EXPECT_EQ(a[i].mLineX1, b[i].mLineX1);
        EXPECT_EQ(a[i].mLineX2, b[i].mLineX2);
        ASSERT_EQ(a[i].mShots.size(), b[i].mShots.size());
        for (std::size_t j = 0; j < a[i].mShots.size(); j++)
        {
            const Domain::GrenadeShot& s = a[i].mShots[j];
            const Domain::GrenadeShot& t = b[i].mShots[j];
            EXPECT_EQ(s.mX, t.mX);
            EXPECT_EQ(s.mY, t.mY);
            EXPECT_EQ(s.mFaceLeft, t.mFaceLeft);
            EXPECT_EQ(s.mKind, t.mKind);
            EXPECT_EQ(s.mLandX, t.mLandX);
            EXPECT_EQ(s.mHidden, t.mHidden);
            EXPECT_EQ(s.mOffScreen, t.mOffScreen);
        }
    }
}

inline void ExpectSameOrbTargets(const std::vector<Domain::OrbTarget>& a, const std::vector<Domain::OrbTarget>& b)
{
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); i++)
    {
        EXPECT_EQ(a[i].mOrb, b[i].mOrb);
        EXPECT_EQ(a[i].mBomb, b[i].mBomb);
        EXPECT_EQ(a[i].mBombX, b[i].mBombX);
        EXPECT_EQ(a[i].mBombY, b[i].mBombY);
        ASSERT_EQ(a[i].mShots.size(), b[i].mShots.size());
        for (std::size_t j = 0; j < a[i].mShots.size(); j++)
        {
            const Domain::OrbShot& s = a[i].mShots[j];
            const Domain::OrbShot& t = b[i].mShots[j];
            EXPECT_EQ(s.mX, t.mX);
            EXPECT_EQ(s.mY, t.mY);
            EXPECT_EQ(s.mFaceLeft, t.mFaceLeft);
            EXPECT_EQ(s.mKind, t.mKind);
            EXPECT_EQ(s.mHold, t.mHold);
            EXPECT_EQ(s.mAtX, t.mAtX);
            EXPECT_EQ(s.mAtY, t.mAtY);
            EXPECT_EQ(s.mHidden, t.mHidden);
        }
    }
}

// AO save_all, RuptureFarms' path 15: a Mudokon on a one-cell trap door has no cell of its own line to be told from
inline NavInput TrapDoorFloor()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7408, 313, 7645, 313, 0));
    in.mLines.push_back(Line(7669, 313, 7808, 313, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 7645, 313, 7669, 333);
    trap.mSwitch = 4;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    return in;
}

// AO save_all, RuptureFarms' path 15: no trap door is opened under a Mudokon not yet saved
inline int SwitchActionsWithoutTheMudokonSaved(bool isAe, bool saves, s32 mudX, int* total)
{
    NavInput in = TrapDoorFloor();
    in.mIsAe = false;
    in.mSaves = saves;
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 5004, mudX, 300, mudX + 24, 320));
    Entity lever = MakeEntity(EntityKind::eLever, 5002, 7548, 293, 7623, 313);
    lever.mSwitch = 4;
    world.mEntities.push_back(lever);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 5010, 7770, 293, 7794, 313);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const s32 abe = g.NodeAt(7433, 313, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    const Goap::Fact saved{Key::Mud(5004), 1};
    int sets = 0;
    int without = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const StepKind kind = d.mSteps[a.mTag].mKind;
        bool setsIt = false;
        for (const Goap::Fact& f : a.mEffects)
        {
            setsIt = setsIt || f.mKey == Key::Switch(4);
        }
        if (setsIt && kind != StepKind::eRescue && kind != StepKind::eCross)
        {
            sets++;
            without += std::find(a.mPre.begin(), a.mPre.end(), saved) == a.mPre.end() ? 1 : 0;
        }
    }
    *total = sets;
    return without;
}

// AO save_all, RuptureFarms' path 15: a rescue whose way goes by a Slig that can be killed wants it dead first
struct SligOfItsWay
{
    int dead = 0;
    int plain = 0;
    s32 plainCost = 0;
    bool deadHasFact = false;
    bool takeOver = false;
};

inline SligOfItsWay RescueBySligOfItsWay(bool isAe, bool saves, bool ledge, bool gone, s32 shift)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(260, 316, 640, 316, 0));
    if (ledge)
    {
        in.mLines.push_back(Line(300, 216, 400, 216, 0));
    }
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 300, 296, 324, 316));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 600, 296, 624, 316);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    Entity slig = MakeEntity(EntityKind::eSlig, 1020, 480 + shift, 296, 504 + shift, 316);
    slig.mState = 1;
    slig.mBeatMin = 470 + shift;
    slig.mBeatMax = 520 + shift;
    slig.mGone = gone;
    world.mEntities.push_back(slig);
    const s32 abe = ledge ? g.NodeAt(350, 216, false) : g.NodeAt(262, 316, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    SligOfItsWay r;
    for (const Goap::Action& a : d.mActions)
    {
        r.takeOver = r.takeOver || a.mName.rfind("Take over Slig#1020", 0) == 0;
        if (a.mName.rfind("Rescue Mudokon#1007", 0) != 0)
        {
            continue;
        }
        if (a.mName.find(" dead first") != std::string::npos)
        {
            r.dead++;
            r.deadHasFact = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(1020), 2}) != a.mPre.end();
        }
        else
        {
            r.plain++;
            r.plainCost = a.mCost;
        }
    }
    return r;
}

// AO save_all, the Rupture Farms return's path 18: a Slig spawner that lets its Slig out after him (start state Chase) on a
// screen of a rescue's way, its switch on (or set by the zone he takes a Slig over from): the Slig taken over that pulls a
// lever by way of that screen shoots it, and the rescue wants it dead first
struct ArmedChaserCase
{
    bool switchOn = true;
    bool zone = false;
    bool chase = true;
    bool isAe = false;
};

struct ArmedChaserResult
{
    bool pullKills = false;
    bool rescueWants = false;
    std::string names;
};

inline ArmedChaserResult ArmedChaserRescue(const ArmedChaserCase& c)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(260, 316, 640, 316, 0));
    in.mLines.push_back(Line(300, 216, 400, 216, 0));
    if (c.zone)
    {
        NavFeature z = Feature(FeatureKind::eSwitchZone, 300, 200, 400, 230);
        z.mSwitch = 49;
        z.mAnyScale = true;
        in.mFeatures.push_back(z);
    }
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    relive::Path_Slig spawnerTlv;
    spawnerTlv.mTlvType = ReliveTypes::eSligSpawner;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 300, 296, 324, 316));
    world.mTlvs.push_back(&none);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 600, 296, 624, 316);
    portal.mRescuePortal = true;
    // (the portal there once the lever is pulled: what the lever is for)
    portal.mInputs[0] = 84;
    world.mEntities.push_back(portal);
    world.mTlvs.push_back(&none);
    Entity slig = MakeEntity(EntityKind::eSlig, 1020, 480, 296, 504, 316);
    slig.mState = 1;
    world.mEntities.push_back(slig);
    world.mTlvs.push_back(&none);
    Entity lever = MakeEntity(EntityKind::eLever, 1030, 404, 294, 476, 316);
    lever.mSwitch = 84;
    // (a door of the level wants it: Domain::SwitchIsRead)
    world.mLevelWants.insert(84);
    world.mEntities.push_back(lever);
    world.mTlvs.push_back(&none);
    Entity spawner = MakeEntity(EntityKind::eSlig, 1040, 548, 296, 572, 316);
    spawner.mSwitch = 49;
    spawner.mInputs[0] = c.chase ? 1 : 0;
    world.mEntities.push_back(spawner);
    world.mTlvs.push_back(&spawnerTlv);
    world.mSwitches[49] = c.switchOn ? 1 : 0;
    const s32 abe = g.NodeAt(350, 216, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    ArmedChaserResult r;
    const Goap::Fact dead{Key::Mud(1040), 2};
    for (const Goap::Action& a : d.mActions)
    {
        r.names += a.mName + "\n";
        if (a.mName.rfind("Take over Slig#1020 ", 0) == 0 && a.mName.find(" and pull Lever#1030 ") != std::string::npos)
        {
            r.pullKills = r.pullKills || std::find(a.mEffects.begin(), a.mEffects.end(), dead) != a.mEffects.end();
        }
        // (the lead's rescue: a chant alone from a floor of its own, which a Mudokon on its portal's floor within reach gets as well, has the
        // preconditions of that floor (SpawnedSligsLevel), not the lead's)
        if (a.mName.rfind("Rescue Mudokon#1007", 0) == 0 && a.mName.find(" dead first") != std::string::npos && a.mName.find(" by a chant from ") == std::string::npos)
        {
            r.rescueWants = r.rescueWants || std::find(a.mPre.begin(), a.mPre.end(), dead) != a.mPre.end();
        }
    }
    return r;
}

// AO save_all, the Rupture Farms return's path 15: Slig spawners whose switch is on and whose Slig is not dead let it out each time
// he comes onto their screen, dropped from where the map has them onto the floor under. Such a Slig is a grenade's target, thrown
// from the ledge of the screen above and gone in after ("start throwing grenades down the hole until the remaining Sligs are
// dead"), and a rescue on its floor, or a chant from it, wants it dead first. Here on the map of Secret Area C (the ledge of 791
// over the floor of 1174, LedgeOverTheNextScreen), with a spawner where its Slig stands.
struct SpawnedSligWorld
{
    NavInput in;
    relive::Path_TLV none;
    relive::Path_Slig spawnerTlv;
    World world;
};

inline void MakeSpawnedSligWorld(SpawnedSligWorld& w, bool switchOn, bool gone, bool isAe)
{
    w.in = LedgeOverTheNextScreen();
    // (as AO's GameView has it: the game's 240 of a fall forgiven, so off the ledge's end and down onto the floor he lives;
    // and the hoist at its end, as the Rupture Farms return's path 15 has one at 5599..5623 over the hole)
    w.in.mFallForgive = 240;
    NavFeature hoist = Feature(FeatureKind::eHoist, 6623, 792, 6647, 894);
    hoist.mDir = 0;
    w.in.mFeatures.push_back(hoist);
    w.in.mIsAe = false;
    w.in.mSaves = true;
    w.spawnerTlv.mTlvType = ReliveTypes::eSligSpawner;
    Entity sack = MakeEntity(EntityKind::eRockSack, 17003, 6498, 664, 6523, 697);
    sack.mInputs[1] = 2;
    w.world.mEntities.push_back(sack);
    w.world.mTlvs.push_back(&w.none);
    // (made at the top of its TLV, a screen down, and dropped from there onto the floor of 1174)
    Entity spawner = MakeEntity(EntityKind::eSlig, 18010, 6499, 1059, 6523, 1083);
    spawner.mSwitch = 60;
    spawner.mGone = gone;
    w.world.mEntities.push_back(spawner);
    w.world.mTlvs.push_back(&w.spawnerTlv);
    w.world.mSwitches[60] = switchOn ? 1 : 0;
}

// AO save_all, RuptureFarms' path 18: a Slig that chases is lured under what a lever drops
struct LureOptions
{
    bool isAe = false;
    bool saves = true;
    s32 chase = 1;
    s32 wait = 30;
    s32 state = 0;
    bool zone = true;
    s32 leverX = 7497;
    bool dropGone = false;
    bool switchOn = false;
    s32 beatMin = 8545;
    bool rescue = false;
};

inline Domain BuildLureDomain(const LureOptions& o)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = o.saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7408, 314, 8832, 314, 0));
    if (o.zone)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 7424, 206, 7546, 331));
    }
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 7000, 8570, 294, 8594, 314);
    slig.mBeatMin = o.beatMin;
    slig.mBeatMax = 8593;
    slig.mInputs[1] = o.chase;
    slig.mInputs[3] = o.wait;
    slig.mState = o.state;
    world.mEntities.push_back(slig);
    Entity dropper = MakeEntity(EntityKind::eDropper, 6000, 7719, 96, 7743, 120);
    dropper.mSwitch = 40;
    dropper.mGone = o.dropGone;
    world.mEntities.push_back(dropper);
    Entity lever = MakeEntity(EntityKind::eLever, 6001, o.leverX, 314, o.leverX + 76, 338);
    lever.mSwitch = 40;
    world.mEntities.push_back(lever);
    if (o.switchOn)
    {
        world.mSwitches[40] = 1;
    }
    if (o.rescue)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 7017, 8619, 294, 8643, 314));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 7019, 8770, 294, 8794, 314);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
    }
    const s32 abe = g.NodeAt(7608, 314, false);
    EXPECT_GE(abe, 0);
    return Domain::Build(g, world, abe, nullptr, false, o.saves);
}

inline int CountLuresUnder(const Domain& d, const NavGraph* g = nullptr)
{
    (void)g;
    int n = 0;
    for (const Goap::Action& a : d.mActions)
    {
        n += a.mName.rfind("Lure Slig#7000 under Dropper#6000", 0) == 0 ? 1 : 0;
    }
    return n;
}

// AO save_all, RuptureFarms' path 15: a lever and the way through the self-closing trap door it opens are one hurried step
inline void CountTimedDoor(bool isAe, bool saves, int* joined, int* plain)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(8432, 316, 8632, 316, 0));
    in.mLines.push_back(Line(8682, 316, 8832, 316, 0));
    in.mLines.push_back(Line(8600, 794, 8700, 794, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 8646, 316, 8670, 336);
    trap.mSwitch = 5;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    World world;
    Entity ring = MakeEntity(EntityKind::ePullRing, 6000, 8522, 296, 8546, 316);
    ring.mSwitch = 5;
    world.mEntities.push_back(ring);
    const s32 abe = g.NodeAt(8445, 316, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    *joined = 0;
    *plain = 0;
    for (const Goap::Action& a : d.mActions)
    {
        *joined += a.mName.find(" and at once Cross fall") != std::string::npos && d.mSteps[a.mTag].mKind == StepKind::eTimedDoor ? 1 : 0;
        *plain += a.mName.rfind("Cross fall", 0) == 0 ? 1 : 0;
    }
}

// AO save_all, the Rupture Farms return's path 16: the zone of 172 at 3551..3645,313 lets out the chaser of 3276,213, which
// runs off its ledge onto the trap door of 3537 and falls through with him when the lever of 3387 opens it, and shoots him
// below. The guide: "possess the Slig who just ran in. Explode him then pull the lever to go down." The lever and through at
// once wants it dead, and the zone's walk takes it over as it comes and bursts it.
struct ChaserDoorResult
{
    bool throughWantsDead = false;
    bool through = false;
    const Goap::Action* burst = nullptr;
    StepKind burstKind = StepKind::eCross;
    u32 burstEntity = 0;
    bool chantOnLedge = false;
    bool ledgeApart = false;
    bool guardOpen = false;
    std::string names;
};

inline ChaserDoorResult ChaserOverTrapDoor(bool isAe, bool switchOn, bool ledge = true)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    if (ledge)
    {
        in.mLines.push_back(Line(3312, 214, 3462, 214, 0));
    }
    in.mLines.push_back(Line(3312, 314, 3512, 314, 0));
    in.mLines.push_back(Line(3562, 314, 3687, 314, 0));
    in.mLines.push_back(Line(3462, 695, 3687, 695, 0));
    // (the hoist up onto the ledge at its end, 3462)
    NavFeature hoist = Feature(FeatureKind::eHoist, 3452, 215, 3475, 322);
    hoist.mDir = 0;
    if (ledge)
    {
        in.mFeatures.push_back(hoist);
    }
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 3525, 314, 3549, 334);
    trap.mSwitch = 161;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 3551, 280, 3645, 320);
    zone.mSwitch = 172;
    in.mFeatures.push_back(zone);
    static relive::Path_TLV none;
    static relive::Path_Slig spawnerTlv;
    spawnerTlv.mTlvType = ReliveTypes::eSligSpawner;
    World world;
    // (a lever's box is two cells wide: it is pulled from the cell beside it, Domain::UseNode)
    Entity lever = MakeEntity(EntityKind::eLever, 3003, 3362, 192, 3412, 214);
    lever.mSwitch = 161;
    world.mEntities.push_back(lever);
    world.mTlvs.push_back(&none);
    Entity spawner = MakeEntity(EntityKind::eSlig, 3005, 3264, 190, 3288, 213);
    spawner.mSwitch = 172;
    spawner.mInputs[0] = 1;
    world.mEntities.push_back(spawner);
    world.mTlvs.push_back(&spawnerTlv);
    world.mSwitches[172] = switchOn ? 1 : 0;
    GameView::MarkChaseSpawnEntries(in, world);
    NavGraph g;
    g.Build(in);
    const s32 abe = g.NodeAt(3687, 314, false);
    const s32 onLedge = g.NodeAt(3412, 214, false);
    EXPECT_GE(abe, 0);
    EXPECT_TRUE(onLedge >= 0 || !ledge);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    ChaserDoorResult r;
    r.ledgeApart = onLedge >= 0 && d.mRegions[abe] != d.mRegions[onLedge];
    r.guardOpen = d.mStart.Has({Key::Switch(World::ChaseZoneSwitch(3005)), 1});
    static std::vector<Goap::Action> keep;
    keep = d.mActions;
    for (const Goap::Action& a : keep)
    {
        r.names += a.mName + "\n";
        if (a.mName.find(" and at once Cross fall") != std::string::npos && d.mSteps[a.mTag].mKind == StepKind::eTimedDoor)
        {
            r.through = true;
            r.throughWantsDead = r.throughWantsDead || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(3005), 2}) != a.mPre.end();
        }
        if (a.mName.find("take over Slig#3005 it lets out and burst it") != std::string::npos)
        {
            r.burst = &a;
            r.burstKind = d.mSteps[a.mTag].mKind;
            r.burstEntity = d.mSteps[a.mTag].mEntity;
            // (chanted at from the ledge of 214 it ran off, not from his floor of 314 that it comes to)
            const s32 chant = d.mSteps[a.mTag].mLure - 1;
            r.chantOnLedge = chant >= 0 && g.Nodes()[chant].mY < 250 && std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kRegion, d.mRegions[chant] + 1}) != a.mEffects.end();
        }
    }
    return r;
}

// The Rupture Farms return's path 12 (Zulag 3, door 1): the floors of 316 under the ledges of 214, the self-closing trap door of
// switch 123 at 1552..1576 between the ledge's two lines, Lever#2003 at 1256..1332 by the gap between cameras 1 and 2 (615 and
// 1264), Mudokon#1003 on the ledge of 215 left of the gap and its portal on the floor of 315 past the ledge's end at 2401.
// deep: the floor under the door 400 further down instead.
inline NavInput AoZulag3Door1(bool deep, bool ledgeEnd)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(50, deep ? 716 : 316, 762, deep ? 716 : 316, 0));
    in.mLines.push_back(Line(476, 215, 812, 215, 0));
    in.mLines.push_back(Line(1023, deep ? 716 : 316, 1885, deep ? 716 : 316, 0));
    in.mLines.push_back(Line(1025, 214, 1551, 214, 0));
    in.mLines.push_back(Line(1577, 214, 1880, 214, 0));
    if (ledgeEnd)
    {
        in.mLines.push_back(Line(2127, 216, 2401, 216, 0));
    }
    in.mLines.push_back(Line(2123, 315, 2769, 315, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 1552, 214, 1576, 238);
    trap.mSwitch = 123;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    return in;
}

inline World AoZulag3Door1World(bool deep = false)
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 2003, 1256, deep ? 712 : 312, 1332, deep ? 736 : 336);
    lever.mSwitch = 123;
    world.mEntities.push_back(lever);
    Entity a = MakeEntity(EntityKind::eSlig, 2006, 1455, 193, 1479, 217);
    a.mBeatMin = 1303;
    a.mBeatMax = 1627;
    a.mBeatTurnMax = 1603;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 2015, 1525, 193, 1549, 217);
    b.mBeatMin = 1479;
    b.mBeatMax = 1603;
    b.mBeatTurnMax = 1579;
    world.mEntities.push_back(b);
    return world;
}

// ---- aosa h8: the Stock Yards' low shadow, Rupture Farms' path 16 and 15 ----

namespace Bot {
// Sets a bot up by hand, with no game behind it, to drive one task a step at a time
struct BotTestAccess
{
    // The saves of a path as the bot keeps them (no game state in them): path key, rescued, first after a rescue, tries used, frame
    static void AddSave(::Bot::Bot& bot, s32 pathKey, s32 rescued, bool floor, s32 attempts, u32 frame)
    {
        ::Bot::Bot::Saved saved;
        saved.mPathKey = pathKey;
        saved.mRescued = rescued;
        saved.mFloor = floor;
        saved.mAttempts = attempts;
        saved.mCheckpoint.mFrame = frame;
        bot.mCheckpoints.push_back(std::move(saved));
    }
    static void SetTask(::Bot::Bot& bot, std::unique_ptr<Task> task, const std::string& action)
    {
        bot.mTask = std::move(task);
        bot.mTaskAction = action;
    }
    static bool UndoFloorRule(::Bot::Bot& bot, StuckWhy why)
    {
        return bot.UndoFloorRule(why);
    }
    static bool BackFromTriesUsed(::Bot::Bot& bot)
    {
        return bot.GoBackFromTriesUsed();
    }
    static std::vector<u32> SaveFrames(const ::Bot::Bot& bot)
    {
        std::vector<u32> out;
        for (const auto& s : bot.mCheckpoints)
        {
            out.push_back(s.mCheckpoint.mFrame);
        }
        return out;
    }
    static void SetAttempts(::Bot::Bot& bot, std::size_t i, s32 attempts)
    {
        bot.mCheckpoints[i].mAttempts = attempts;
    }
    static s32 AttemptsOfNewest(const ::Bot::Bot& bot)
    {
        return bot.mCheckpoints.back().mAttempts;
    }
    static bool RuledOut(const ::Bot::Bot& bot, s32 pathKey, const std::string& action)
    {
        return bot.mRuledOut.count({pathKey, action}) != 0;
    }
    static std::vector<s32> StintPathOf(const ::Bot::Bot& bot, s32 cur, s32 target, const std::vector<char>& hot)
    {
        return ScrabWaryTask::PlanOnce(bot, cur, target, false, 0, -1, hot, true, std::set<s32>()).mPath;
    }
    static u32 LandRunAfterOf(const NavGraph& nav, const World& world, const std::vector<s32>& path)
    {
        return GoToTask::LandRunAfter(nav, world, path);
    }
    static Prim TurnPressOf(const SligAt& me, bool left)
    {
        return ClearSligTask::TurnPress(me, left);
    }
    static void Set(::Bot::Bot& bot, const NavInput& in, bool saves, s32 x, s32 y)
    {
        bot.mIsAe = false;
        bot.mProfile.mEnding = saves ? Ending::eSaveAll : Ending::eAny;
        PathKnowledge know;
        know.mNav.Build(in);
        const auto it = bot.mKnowledge.emplace(std::make_pair(0, 0), std::move(know)).first;
        bot.mKnow = &it->second;
        Put(bot, x, y);
    }
    static void Put(::Bot::Bot& bot, s32 x, s32 y)
    {
        AbeState& abe = bot.mAbe;
        abe.mValid = true;
        abe.mX = x;
        abe.mY = y;
        abe.mMove = Move::eIdle;
        abe.mOnGround = true;
        abe.mTransition = false;
        abe.mFrame += 2;
    }
    static void SetFrame(::Bot::Bot& bot, u32 frame)
    {
        bot.mAbe.mFrame = frame;
    }
    static bool UnseenRunWanted(const ::Bot::Bot& bot, const Goap::Action& first)
    {
        return bot.UnseenRunWanted(first);
    }
    static World& TheWorld(::Bot::Bot& bot)
    {
        return bot.mWorld;
    }
    // A run from a chaser to the edge: the way the flee rule prices (Bot::MakeSlogFlee)
    static void FleeBy(::Bot::Bot& bot, s32 edge)
    {
        bot.mFleeEdge = edge;
        bot.mFleeFrame = bot.mAbe.mFrame;
    }
    static NavGraph::EdgeCost CostOf(::Bot::Bot& bot)
    {
        return bot.EdgeCostFn();
    }
    // The pilot at work on prim (as the bot's own loop has it), the beam hold asked of it, and one frame of it
    static void StartPilot(::Bot::Bot& bot, const Prim& prim)
    {
        bot.mPilot.Start(prim, bot.mAbe);
    }
    static bool BeamHoldsNow(const ::Bot::Bot& bot)
    {
        return bot.BeamHolds();
    }
    static PilotStatus StepPilot(::Bot::Bot& bot, u32& bits)
    {
        return bot.mPilot.Step(bot.mAbe, bits);
    }
    static u32 AbeFrame(const ::Bot::Bot& bot)
    {
        return bot.mAbe.mFrame;
    }
    static bool Flees(::Bot::Bot& bot)
    {
        return bot.MakeFlee() != nullptr;
    }
    static void Walking(::Bot::Bot& bot, bool left)
    {
        bot.mAbe.mMove = Move::eWalk;
        bot.mAbe.mFacingLeft = left;
    }
    static void Crouch(::Bot::Bot& bot, bool crouched)
    {
        bot.mAbe.mMove = crouched ? Move::eCrouch : Move::eIdle;
    }
    // A frame of the bot's effect check with task (owned by the bot) pressing bits, Abe's frame frame
    static bool DeathIsTasks(bool ae, bool saves, bool mudDeath, const std::string& action, const std::vector<u32>& dead, bool diedHereBefore = false)
    {
        return ::Bot::Bot::DeathIsTasks(ae, saves, mudDeath, action, dead, diedHereBefore);
    }
    static void PressFor(::Bot::Bot& bot, std::unique_ptr<Task>& task, u32 frame, u32 bits)
    {
        if (task)
        {
            bot.mTask = std::move(task);
        }
        bot.mState = BotState::eRunning;
        bot.mPilotActive = true;
        bot.mPilotForTask = true;
        bot.mAbe.mFrame = frame;
        bot.mBits = bits;
        bot.CheckEffects();
    }
    static bool TakeEffectFailure(::Bot::Bot& bot, TaskStep& out)
    {
        return bot.TakeEffectFailure(bot.mTask.get(), out);
    }
    static BombCycle& Bombs(::Bot::Bot& bot)
    {
        return bot.mBombCycle;
    }
    static bool MineNearSave(const ::Bot::Bot& bot)
    {
        return bot.MineNearSave();
    }
    static s32 RunOnAfterOf(const NavGraph& nav, const std::vector<s32>& path, s32 land, bool left)
    {
        return ScrabWaryTask::RunOnAfter(nav, path, land, left);
    }
    static s32 RunOnCells()
    {
        return ScrabWaryTask::kRunOnCells;
    }
    static bool OpenPortalStepOf(ScrabWaryTask& task, ::Bot::Bot& bot, const std::vector<char>& hot, TaskStep& out)
    {
        return task.OpenPortalStep(bot, hot, out);
    }
    static void Busy(::Bot::Bot& bot)
    {
        bot.mAbe.mMove = Move::eTurn;
    }
    static void SetMove(::Bot::Bot& bot, Move move)
    {
        bot.mAbe.mMove = move;
    }
    static void FaceLeft(::Bot::Bot& bot, bool left)
    {
        bot.mAbe.mFacingLeft = left;
    }
    static std::unique_ptr<Task> Make(::Bot::Bot& bot, const Domain& domain, const Goap::Action& action)
    {
        return bot.MakeTask(domain, action);
    }
    // (hung from a ledge, or back on his feet)
    static void Hang(::Bot::Bot& bot, bool hung)
    {
        bot.mAbe.mMove = hung ? Move::eHang : Move::eIdle;
        bot.mAbe.mOnGround = !hung;
    }
    static s32 LegEnd(const BeatWayTask& task)
    {
        return task.mLegEnd;
    }
    static bool Resting(const BeatWayTask& task)
    {
        return task.mLowRest;
    }
    static void BanWayIn(::Bot::Bot& bot, ::Bot::StuckWhy why, s32 rewinds)
    {
        bot.mStuckRewinds[bot.mAbe.mLevel * 1000 + bot.mAbe.mPath] = rewinds;
        bot.BanTheWayIn(why);
    }
    static bool MineBlockThenForgive(::Bot::Bot& bot, s32 edge, u32 bomb, bool* blockedAfter)
    {
        bot.mKnow->mMineBlocked[edge] = {bomb};
        const bool forgiven = bot.ForgiveMineBlocks();
        *blockedAfter = bot.mKnow->mMineBlocked.count(edge) != 0;
        return forgiven;
    }
    static bool OtherWayThan(const ::Bot::Bot& bot, s32 edge, bool theirs)
    {
        return bot.OtherWayThan(edge, theirs);
    }
    // The reflex off a floor turns him back `times` times from `action` (optional: a rescue or a kill), then he comes back into
    // the path from another: whether it is given up after the turns, and whether it is still given up on coming back
    static std::pair<bool, bool> FleeTurnsThenBackIn(::Bot::Bot& bot, const std::string& action, bool optional, s32 times)
    {
        bot.mTaskAction = action;
        bot.mTaskOptional = optional;
        for (s32 i = 0; i < times; i++)
        {
            bot.NoteFleeTurn();
        }
        const bool given = bot.mFailedActions[action] >= 2;
        bot.RetryGiveUpsHere();
        const auto it = bot.mFailedActions.find(action);
        return {given, it != bot.mFailedActions.end() && it->second >= 2};
    }
    static std::vector<std::string> DeathGiveUpsAgain(const std::map<s32, std::set<std::string>>& giveUps, std::set<std::string>& retried, s32 key)
    {
        return ::Bot::Bot::DeathGiveUpsAgain(giveUps, retried, key);
    }
    static bool DeathsMayBanBy(bool ae, bool saves, bool led, bool theirs, bool hisOther, bool theirOther)
    {
        return ::Bot::Bot::DeathsMayBanBy(ae, saves, led, theirs, hisOther, theirOther);
    }
    static bool Banned(const ::Bot::Bot& bot, s32 edge)
    {
        return bot.mKnow && bot.mKnow->mBannedEdges.count(edge) != 0;
    }
    static s32 LastOneWay(const ::Bot::Bot& bot)
    {
        return bot.mLastOneWay.second;
    }
    static void SetSligs(::Bot::Bot& bot, const std::vector<SligAt>& sligs)
    {
        bot.mWorld.mSligs = sligs;
    }
    static void SetSlogs(::Bot::Bot& bot, const std::vector<SlogAt>& slogs)
    {
        bot.mWorld.mSlogs = slogs;
    }
    static s32 PutStuckCountsBack(::Bot::Bot& bot, s32 killed, s32 rescued, s32 lastKilled)
    {
        ::Bot::Bot::Saved saved;
        saved.mKilled = killed;
        saved.mRescued = rescued;
        bot.mLastKilled = lastKilled;
        bot.PutStuckCountsBack(saved);
        return bot.mLastKilled;
    }
    static bool StallGivesUpThenPutBack(::Bot::Bot& bot, s32 key, u32 sw)
    {
        bot.NoteStallGivenUp(key, sw);
        ::Bot::Bot::Saved saved;
        bot.PutMemoryBack(saved);
        return bot.mExplored.count({key, sw}) != 0;
    }
    static bool SligThrowBadAfterPutBack(::Bot::Bot& bot, u32 slig, s32 node, ThrowSpot::Kind kind)
    {
        bot.NoteSligThrowMissed(slig, node, kind);
        ::Bot::Bot::Saved saved;
        bot.PutMemoryBack(saved);
        return bot.SligThrowIsBad(slig, node, kind);
    }
    static bool SligThrowBad(const ::Bot::Bot& bot, u32 slig, s32 node, ThrowSpot::Kind kind)
    {
        return bot.SligThrowIsBad(slig, node, kind);
    }
    static void GiveUpUnsavedAndPutBack(::Bot::Bot& bot, s32 key)
    {
        bot.GiveUpUnsaved(key);
        ::Bot::Bot::Saved saved;
        bot.PutMemoryBack(saved);
    }
    static void NoteStuckOpeners(::Bot::Bot& bot, s32 key, const Domain& domain)
    {
        ::Bot::Bot::NoteStuckOpeners(bot.mStuckOpeners[key], domain);
    }
    static std::set<std::pair<u32, s32>> StuckOpeners(::Bot::Bot& bot, s32 key)
    {
        return bot.mStuckOpeners[key];
    }
    static void StuckGoalsAgain(::Bot::Bot& bot, const Domain& domain)
    {
        bot.StuckGoalsAgain(domain);
    }
    static bool GivenUp(const ::Bot::Bot& bot, s32 key, u32 id)
    {
        return bot.mGoalsGivenUp.count({key, "Save Mudokon#" + std::to_string(id)}) != 0;
    }
    static Goap::Plan PlanWithWayOut(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, bool outAfterGoal = true)
    {
        return ::Bot::Bot::PlanWithWayOut(start, facts, actions, outAfterGoal);
    }
    static Goap::Plan PlanLackedFirst(const Goap::State& start, const std::vector<Goap::Fact>& facts, const Goap::Plan& plain, const std::vector<Goap::Action>& actions)
    {
        return ::Bot::Bot::PlanLackedFirst(start, facts, plain, actions);
    }
    static bool RuleOut(::Bot::Bot& bot, const std::string& action, bool withTask, bool withSave)
    {
        if (withTask && !bot.mTask)
        {
            bot.mTask = std::make_unique<ActionTask>(MakeStepAside(0));
        }
        if (withSave && bot.mCheckpoints.empty())
        {
            bot.mCheckpoints.emplace_back();
        }
        bot.mTaskAction = action;
        return bot.RuleOutTheDeadlyAction();
    }
    static bool RuledOut(const ::Bot::Bot& bot, const std::string& action)
    {
        return bot.mRuledOut.count({bot.mAbe.mLevel * 1000 + bot.mAbe.mPath, action}) != 0;
    }
    static s32 FailedCount(const ::Bot::Bot& bot, const std::string& action)
    {
        const auto it = bot.mFailedActions.find(action);
        return it == bot.mFailedActions.end() ? 0 : it->second;
    }
    static Goap::Plan PlanSparing(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, const Goap::Plan& plan,
                                  const std::vector<std::vector<Goap::Fact>>& others, const std::set<u32>& sligKeys)
    {
        return ::Bot::Bot::PlanSparingWantedSligs(start, facts, actions, plan, others, sligKeys, nullptr);
    }
    static Goap::Plan PlanSparingWhy(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, const Goap::Plan& plan,
                                     const std::vector<std::vector<Goap::Fact>>& others, const std::set<u32>& sligKeys, std::string& why)
    {
        return ::Bot::Bot::PlanSparingWantedSligs(start, facts, actions, plan, others, sligKeys, &why);
    }
    static std::set<s32> BeenPaths(const ::Bot::Profile& profile, const std::string& level)
    {
        return ::Bot::Bot::BeenPaths(profile, level);
    }
    static std::set<s32> GrenadeNoStock(const std::set<s32>& withMudokons, const std::set<s32>& been, s32 here, s32 back)
    {
        return ::Bot::Bot::GrenadeNoStock(withMudokons, been, here, back);
    }
    static void SetErrands(::Bot::Bot& bot, s32 grenadeLevel, s32 grenadeBack, s32 ringLevel, s32 ringBack)
    {
        bot.mGrenadeErrand.mLevel = grenadeLevel;
        bot.mGrenadeErrand.mBack = grenadeBack;
        bot.mRingErrand.mLevel = ringLevel;
        bot.mRingErrand.mBack = ringBack;
    }
    static s32 PathEntryLimit(bool ae, bool saves)
    {
        return ::Bot::Bot::PathEntryLimit(ae, saves);
    }
    static bool GoalsPingPong(const std::vector<::Bot::GoalStart>& starts)
    {
        return ::Bot::Bot::GoalsPingPong(starts);
    }
    static std::string GoalToHold(const std::string& other, ::Bot::GoalId otherId, const std::string& current, ::Bot::GoalId currentId)
    {
        return ::Bot::Bot::GoalToHold(other, otherId, current, currentId);
    }
    // (two things left in path 12005, one in 12013: how many go with path 12005, and how many are left after)
    static std::pair<s32, std::size_t> ForgetSpotFails()
    {
        std::map<std::pair<s32, std::string>, ::Bot::Bot::SpotFail> fails;
        fails[{12005, "Cross runjump 415,693->565,694"}].mCount = 4;
        fails[{12005, "Burst a grenade by the moving bomb #1006 from 287,693"}].mCount = 4;
        fails[{12013, "Rescue Mudokon#7002 via BirdPortal#7001"}].mCount = 4;
        const s32 gone = ::Bot::Bot::ForgetSpotFailsOf(fails, 12005);
        return {gone, fails.size()};
    }
    static bool CountsAsAbesDeath(bool saves, bool mudokonDied, const std::array<s32, 3>& last, s32 frame, s32 x, s32 y, s32 uncounted)
    {
        return ::Bot::Bot::CountsAsAbesDeath(saves, mudokonDied, last, frame, x, y, uncounted);
    }
    static bool SameDeathAgain(bool ae, bool saves, const std::array<s32, 3>& last, s32 frame, s32 x, s32 y, s32 uncounted)
    {
        return ::Bot::Bot::SameDeathAgain(ae, saves, last, frame, x, y, uncounted);
    }
    static std::unique_ptr<Task> GoToCell(::Bot::Bot& bot, s32 x, s32 y)
    {
        const s32 goal = bot.mKnow->mNav.NodeAt(x, y, false);
        return std::make_unique<GoToTask>("go", [goal](s32 n)
                                          { return n == goal; });
    }
    static s32 AeOpenWayCost(const NavGraph& nav, const World& world, const NavEdge& e)
    {
        return ::Bot::Bot::AeOpenWayCost(nav, world, {}, e);
    }
    static s32 AoSligFloorCost(const NavGraph& nav, const NavEdge& e, const std::vector<SligAt>& sligs)
    {
        return ::Bot::Bot::AoSligFloorCost(nav, e, sligs);
    }
    static bool FleeTurnsGiveUp(bool ae, const std::string& action, s32 turns, s32 failed)
    {
        return ::Bot::Bot::FleeTurnsGiveUp(ae, action, turns, failed);
    }
    static std::string TimedPullMissed(const std::string& task, const std::string& why, ::Bot::FailWhy fail)
    {
        return ::Bot::Bot::TimedPullMissed(task, why, fail);
    }
    static bool TimedPullOf(const std::string& action, const std::string& thing)
    {
        return ::Bot::Bot::TimedPullOf(action, thing);
    }
    static std::string TimedPullThing(const std::string& task)
    {
        return ::Bot::Bot::TimedPullThing(task);
    }
    static bool TimedThroughDeadEnd(bool ae, bool saves, s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, ::Bot::StuckWhy why, s32 leftAt = -1, s32 now = 0)
    {
        return ::Bot::Bot::TimedThroughDeadEnd(ae, saves, key, through, abeY, why, leftAt, now);
    }
    static s32 TimedThroughLeftAt(s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, s32 now, s32 leftAt)
    {
        return ::Bot::Bot::TimedThroughLeftAt(key, through, abeY, now, leftAt);
    }
    static bool RunInDeadEnd(bool ae, bool saves, s32 key, const std::pair<s32, s32>& runIn, ::Bot::StuckWhy why)
    {
        return ::Bot::Bot::RunInDeadEnd(ae, saves, key, runIn, why);
    }
    static bool KeepsPathsBeenOverABlankSave(bool saves, bool hasMemory)
    {
        return ::Bot::Bot::KeepsPathsBeenOverABlankSave(saves, hasMemory);
    }
    static bool KeptWayOutStale(bool ae, bool saves, bool leftSaves, u32 madeAt, u32 backTo)
    {
        return ::Bot::Bot::KeptWayOutStale(ae, saves, leftSaves, madeAt, backTo);
    }
    static bool ReentryForgivesMineBlocks(bool ae, bool saves, s32 times)
    {
        return ::Bot::Bot::ReentryForgivesMineBlocks(ae, saves, times);
    }
    static bool MovingBombsFirstFor(bool ae, const std::string& goal, ::Bot::GoalId id)
    {
        return ::Bot::Bot::MovingBombsFirstFor(ae, goal, id);
    }
    static bool GivenByAnother(const std::vector<Goap::Action>& actions, const Goap::Action& a)
    {
        return ::Bot::Bot::GivenByAnother(actions, a);
    }
    static bool SaveGoalSkipped(const ::Bot::Bot& bot, const Entity& e)
    {
        return bot.SaveGoalSkipped(e);
    }
    static void GiveUpGoal(::Bot::Bot& bot, u32 id)
    {
        bot.mGoalsGivenUp.insert({bot.mAbe.mLevel * 1000 + bot.mAbe.mPath, "Save Mudokon#" + std::to_string(id)});
    }
    static u64 PathEntrySeen(const ::Bot::Bot& bot)
    {
        return bot.PathEntrySeen();
    }
    // NameRescued for a path with these Mudokons alive the pass before, now gone (the ids in `gone`), the count risen to `rescued`
    static std::string NameRescued(::Bot::Bot& bot, const std::vector<u32>& alive, const std::vector<u32>& gone, s32 rescued, s32 killed)
    {
        bot.mMudsAlivePath = bot.mAbe.mLevel * 1000 + bot.mAbe.mPath;
        bot.mMudsAlive = std::set<u32>(alive.begin(), alive.end());
        for (const u32 id : gone)
        {
            for (Entity& e : bot.mWorld.mEntities)
            {
                e.mGone = e.mGone || (e.mKind == EntityKind::eMudokon && e.mId == id);
            }
        }
        bot.mWorld.mRescued = rescued;
        bot.mWorld.mKilled = killed;
        bot.NameRescued();
        return bot.LogText();
    }
    static std::string CantBeHadDiag(::Bot::Bot& bot, const std::string& goal, ::Bot::GoalId goalId)
    {
        const Domain domain;
        bot.CantBeHadDiag(goal, goalId, {}, domain);
        bot.CantBeHadDiag(goal, goalId, {}, domain);
        return bot.LogText();
    }
    static bool TripOnTheWay(const LevelGraph& level, s32 path, s32 entryPath)
    {
        return ::Bot::Bot::TripOnTheWay(level, path, entryPath);
    }
    static void NoteSligTurn(s32& bits, SligAt& slig)
    {
        ::Bot::Bot::NoteSligTurn(bits, slig);
    }
    static void NoteSligTurned(::Bot::Bot& bot, s32 path, u32 id)
    {
        bot.mSligsTurn[{path, id}] = 3;
    }
    static bool SligNoted(const ::Bot::Bot& bot, s32 path, u32 id)
    {
        return bot.mSligsTurn.count({path, id}) != 0;
    }
    static bool ErrandOpenHere(const NavGraph& nav, const World& world, s32 errand, s32 level, const std::set<s32>& givenUp, bool saves)
    {
        return ::Bot::Bot::ErrandOpenHere(nav, world, errand, level, givenUp, saves);
    }
    static void GaveUpLooking(::Bot::Bot& bot, s32 key, s32 x, s32 y)
    {
        bot.mLookGivenUp.insert(key);
        bot.mLookGaveUpAt.insert({key, x / 25, y / 20});
    }
    static bool TakeLookBack(::Bot::Bot& bot, s32 key, s32 x, s32 y)
    {
        return bot.TakeLookBack(key, x, y);
    }
    static bool LooksGivenUp(const ::Bot::Bot& bot, s32 key)
    {
        return bot.mLookGivenUp.count(key) != 0;
    }
    static void PutBlankMemoryBack(::Bot::Bot& bot)
    {
        ::Bot::Bot::Saved saved;
        bot.PutMemoryBack(saved);
    }
};
} // namespace Bot

inline s32 NodeNear(const NavGraph& g, s32 x, s32 y)
{
    s32 best = -1;
    for (std::size_t n = 0; n < g.Nodes().size(); n++)
    {
        const NavNode& c = g.Nodes()[n];
        if (!c.mRide && !c.mHalf && std::abs(c.mY - y) <= 5 && (best < 0 || std::abs(c.mX - x) < std::abs(g.Nodes()[best].mX - x)))
        {
            best = static_cast<s32>(n);
        }
    }
    return best;
}

// A floor of AO's one screen with a zone over part of it, zoneTop being the top of the zone (the floor is at 100)
inline NavInput LowShadowFloor(s32 zoneTop, bool saves)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 615, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 380, zoneTop, 470, 104));
    return in;
}

// What a rest in the shadow does: Abe from 587 to the floor's far end past a Slig walking its beat to the left of him
inline bool RestsCrouched(s32 zoneTop, bool saves, bool* started)
{
    ::Bot::Bot bot;
    const NavInput in = LowShadowFloor(zoneTop, saves);
    BotTestAccess::Set(bot, in, saves, 587, 100);
    {
        const NavNode& at = bot.Nav().Nodes()[NodeNear(bot.Nav(), 587, 100)];
        BotTestAccess::Put(bot, at.mX, at.mY);
    }
    SligAt slig;
    slig.mX = 330;
    slig.mY = 100;
    slig.mFacingLeft = true;
    slig.mMotion = 1;
    slig.mBeatMin = 270;
    slig.mBeatMax = 600;
    // (it stands long at the end of its beat, facing away: the time to get to the shadow and crouch there)
    slig.mPauseLeft = 300;
    slig.mPauseRight = 300;
    slig.mId = 0;
    BotTestAccess::TheWorld(bot).mSligs.push_back(slig);
    const NavGraph& nav = bot.Nav();
    BeatWayTask task("the far end", NodeNear(nav, 262, 100));
    s32 steps = 0;
    TaskStep step = task.Next(bot, "");
    while (step.mKind == TaskStep::Kind::ePrim && BotTestAccess::LegEnd(task) < 0 && steps++ < 10)
    {
        step = task.Next(bot, "");
    }
    *started = BotTestAccess::LegEnd(task) >= 0;
    if (!*started)
    {
        return false;
    }
    // He is at the end of the stretch: what comes next
    const NavNode& end = nav.Nodes()[BotTestAccess::LegEnd(task)];
    BotTestAccess::Put(bot, end.mX, end.mY);
    for (s32 i = 0; i < 8; i++)
    {
        step = task.Next(bot, "");
        if (step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::ePress && step.mPrim.mBits == static_cast<u32>(Btn::eDown))
        {
            return true;
        }
        if (step.mKind != TaskStep::Kind::ePrim)
        {
            break;
        }
        BotTestAccess::Put(bot, end.mX, end.mY);
    }
    return false;
}

// (AO, saving them: one that follows him and stands by him goes back to its work after 150 frames stood. The Rupture Farms
// return's path 18: waited at 6709 for the saw of 6667..6693, #7012 at 6734 stopped following and was talked to anew from
// under it, three deaths. Waiting for a drill leading one, he says hello now and then, which it answers and so stays.)
inline s32 FirstHelloWaitingForADrill(bool following, s32* hellos)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 400, 20, 424, 104));
    BotTestAccess::Set(bot, in, true, 437, 100);
    World& world = BotTestAccess::TheWorld(bot);
    // (a stroke too short to walk under at any time: never clear for the walk he leads it on)
    SweepAt sweep;
    sweep.mId = 9;
    sweep.mVertical = true;
    sweep.mSign = -1;
    sweep.mTravel = 70 * 256;
    sweep.mSpeed = 5 * 256;
    sweep.mPhase = 2;
    sweep.mOffset = 0;
    sweep.mX1 = 400;
    sweep.mX2 = 424;
    sweep.mY1 = 94;
    sweep.mY2 = 100;
    world.mSweeps.push_back(sweep);
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 9, 400, 20, 424, 104));
    Entity mud = MakeEntity(EntityKind::eMudokon, 7012, 452, 50, 472, 100);
    mud.mLive = true;
    mud.mLiveX = 462;
    mud.mLiveY = 100;
    mud.mFollowing = following;
    world.mEntities.push_back(mud);
    const NavGraph& nav = bot.Nav();
    const s32 to = NodeNear(nav, 337, 100);
    GoToTask task("to the portal", [to](s32 n)
                  { return n == to; });
    task.SetLeading(true);
    s32 first = -1;
    *hellos = 0;
    for (s32 frame = 0; frame < 600; frame += 2)
    {
        BotTestAccess::Put(bot, 437, 100);
        const TaskStep step = task.Next(bot, "");
        if (step.mKind != TaskStep::Kind::ePrim)
        {
            break;
        }
        if (following)
        {
            EXPECT_NE(step.mPrim.mKind, Prim::Kind::eMoveTo) << "frame " << frame;
        }
        if (step.mPrim.mKind == Prim::Kind::ePress && step.mPrim.mBits == bot.SpeakHello())
        {
            first = first < 0 ? frame : first;
            (*hellos)++;
        }
    }
    return first;
}

// AO, saving them: a hello is never said from under a meat saw at work, as AE's from under a drill: he goes to a cell clear
// of it (RuptureFarms' path 18: #5012 at 6634 told from 6684, under the saw of 6666..6691, ground up three times)
inline TaskStep AoHelloUnderASaw(bool saves, s32 abeX)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 402, 41, 426, 130));
    BotTestAccess::Set(bot, in, saves, abeX, 100);
    World& world = BotTestAccess::TheWorld(bot);
    // (at work all the time: down and up with no rest)
    SweepAt saw;
    saw.mId = 9;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 30 * 256;
    saw.mSpeed = 6 * 256;
    saw.mPhase = 1;
    saw.mWillStart = true;
    saw.mX1 = 396;
    saw.mX2 = 422;
    saw.mY1 = 41;
    saw.mY2 = 65;
    saw.mByMiddle = true;
    world.mSweeps.push_back(saw);
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 9, 402, 41, 426, 130));
    Entity mud = MakeEntity(EntityKind::eMudokon, 5012, 352, 50, 372, 100);
    mud.mLive = true;
    mud.mLiveX = 362;
    mud.mLiveY = 100;
    mud.mLiveFacingLeft = false;
    mud.mState = 100;
    world.mEntities.push_back(mud);
    BotTestAccess::Put(bot, abeX, 100);
    BotTestAccess::FaceLeft(bot, true);
    RecruitTask task(5012);
    return task.Next(bot, "");
}

// Abe set down at 262 and 587 in turn on a floor, whatever the task asks: how many steps until one that fails for turning back
inline s32 StepsToTurnBackFailure(bool ae, bool saves)
{
    ::Bot::Bot bot;
    NavInput in = LowShadowFloor(0, saves);
    in.mIsAe = false;
    in.mFeatures.clear();
    BotTestAccess::Set(bot, in, saves, 262, 100);
    const NavGraph& nav = bot.Nav();
    const s32 a = NodeNear(nav, 262, 100);
    const s32 b = NodeNear(nav, 587, 100);
    const s32 goal = NodeNear(nav, 437, 100);
    GoToTask task("to the middle", [goal](s32 n)
                  { return n == goal; });
    for (s32 i = 0; i < 40; i++)
    {
        const NavNode& at = nav.Nodes()[i % 2 == 0 ? a : b];
        BotTestAccess::Put(bot, at.mX, at.mY);
        const TaskStep step = task.Next(bot, "");
        if (step.mKind == TaskStep::Kind::eFailed && step.mWhy.find("turned back") != std::string::npos)
        {
            return i;
        }
    }
    return -1;
}

// AO save_all, the Stock Yards' path 2: the one-way step taken last (here a drop with no way back) is kept ruled out from the third
// stuck with no plan, in AO runs that save them only
inline s32 DropEdgeOf(const NavGraph& g)
{
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        if (g.Edges()[i].mKind == EdgeKind::eFall)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

inline bool OneWayBanned(bool ae, bool saves, StuckWhy why, s32 rewinds)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 400, 100, 0));
    in.mLines.push_back(Line(240, 180, 615, 180, 0));
    BotTestAccess::Set(bot, in, saves, 300, 100);
    const s32 drop = DropEdgeOf(bot.Nav());
    if (drop < 0)
    {
        std::cerr << bot.Nav().Text() << std::endl;
    }
    EXPECT_GE(drop, 0);
    bot.SetCurrentEdge(drop);
    if (!ae && saves)
    {
        EXPECT_EQ(BotTestAccess::LastOneWay(bot), drop);
    }
    else
    {
        EXPECT_EQ(BotTestAccess::LastOneWay(bot), -1);
    }
    BotTestAccess::BanWayIn(bot, why, rewinds);
    return BotTestAccess::Banned(bot, drop);
}

// AO save_all, the Stock Yards' path 2, Secret Area C: Slig#9003 penned on its floor by an enemy stopper, he in a shadow of that floor
inline std::vector<std::string> PennedSligActions(bool ae, bool saves, s32 panic, bool stopper, s32 stopDir, bool zoneOn)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 214, 615, 214, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, zoneOn ? 320 : 540, 119, zoneOn ? 425 : 600, 244));
    NavGraph g;
    g.Build(in);
    World world;
    if (stopper)
    {
        world.mEnemyStoppers.push_back({366, 439, 220, stopDir, 0});
    }
    Entity slig = MakeEntity(EntityKind::eSlig, 9003, 488, 174, 512, 214);
    slig.mBeatMin = 240;
    slig.mBeatMax = 570;
    slig.mInputs[Domain::kSligPanicTimeout] = panic;
    world.mEntities.push_back(slig);
    const s32 abe = g.NodeAt(350, 214, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<std::string> names;
    for (const Goap::Action& act : d.mActions)
    {
        names.push_back(act.mName);
    }
    return names;
}

inline bool HasHiddenOnItsFloor(const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        if (n.rfind("Take over Slig#9003 and burst it from ", 0) == 0 && n.find(", hidden on its floor") != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

// AO save_all, the Stock Yards' path 2, Secret Area C in small: a penned Slig on the top floor, a ledge a fall below its end, a
// hoist down at the ledge's left end between it and a pillar onto a lower ledge, and the floor with a pair of Sligs and a
// Mudokon between them under it
inline NavInput SecretAreaCInSmall(bool ae, bool saves)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mSligsPullLevers = true;
    in.mFallForgive = ae ? 0 : 240;
    in.mLines.push_back(Line(240, 214, 480, 214, 0));
    in.mLines.push_back(Line(465, 317, 590, 317, 0));
    in.mLines.push_back(Line(440, 221, 440, 713, 1));
    in.mLines.push_back(Line(415, 221, 415, 713, 1));
    in.mLines.push_back(Line(445, 694, 515, 694, 0));
    in.mLines.push_back(Line(240, 796, 600, 796, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 465, 317, 489, 690));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 445, 694, 469, 790));
    return in;
}

inline std::string ShootActionOf(const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        if (n.rfind("Take over Slig#9003 from ", 0) == 0 && n.find(" and shoot Slig#") != std::string::npos)
        {
            return n;
        }
    }
    return "";
}

inline std::vector<std::string> SecretAreaCActions(bool ae, bool saves, bool bShoots)
{
    NavGraph g;
    g.Build(SecretAreaCInSmall(ae, saves));
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 9003, 288, 174, 312, 214);
    a.mBeatMin = 240;
    a.mBeatMax = 480;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 8009, 286, 756, 310, 796);
    b.mBeatMin = 260;
    b.mBeatMax = 400;
    b.mInputs[Domain::kSligShootsPossessed] = bShoots ? 1 : 0;
    world.mEntities.push_back(b);
    Entity c = MakeEntity(EntityKind::eSlig, 8010, 361, 756, 385, 796);
    c.mBeatMin = 330;
    c.mBeatMax = 440;
    world.mEntities.push_back(c);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8011, 386, 756, 410, 796));
    const s32 abe = g.NodeAt(540, 317, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<std::string> names;
    for (const Goap::Action& act : d.mActions)
    {
        names.push_back(act.mName);
    }
    if (!ae && saves && !bShoots && ShootActionOf(names).empty())
    {
        std::cerr << g.Text() << std::endl;
        for (const std::string& n : names)
        {
            std::cerr << "ACTION " << n << std::endl;
        }
    }
    return names;
}

inline std::string ShootAction(const std::vector<std::string>& names)
{
    return ShootActionOf(names);
}

// ---- aosa h10: the Stock Yards' path 2 after h9 ----

inline bool PressesBtn(const TaskStep& step, u32 btn)
{
    return step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & btn) != 0;
}

// AO save_all: a Slig taken over at 560 facing left, the Slig to shoot at 298, two Mudokons of the job between them (486 and 380)
// (downBefore: down from an earlier "look out" as this one is said, up again 9 frames on, before its own duck)
inline void LookOutRun(bool saves, bool mudokons, bool* spoke, bool* threwStanding, s32* throwsDucked, bool* threwLate, bool downBefore = false)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 796, 600, 796, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, saves, 540, 796);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8009, 286, 756, 310, 796));
    for (const s32 x : {486, 380})
    {
        Entity m = MakeEntity(EntityKind::eMudokon, 8011 + static_cast<u32>(x), x - 12, 736, x + 12, 796);
        m.mLive = true;
        m.mLiveX = x;
        m.mLiveY = 796;
        m.mLiveTop = downBefore ? 795 : 738;
        if (mudokons)
        {
            world.mEntities.push_back(m);
        }
    }
    SligAt me;
    me.mX = 560;
    me.mY = 796;
    me.mPossessed = true;
    me.mFacingLeft = true;
    SligAt target;
    target.mX = 298;
    target.mY = 796;
    target.mId = 8009;
    BotTestAccess::SetSligs(bot, {me, target});
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->ShootFirst(8009 + 1);
    *spoke = false;
    *threwStanding = false;
    *throwsDucked = 0;
    *threwLate = false;
    s32 spokeAt = 0;
    for (s32 i = 0; i < 160; i++)
    {
        BotTestAccess::Put(bot, 540, 796);
        // (down 20 frames after they hear it, their scrub played out first, and up again 50 after it, however late they went
        // down: Brain_9_CrouchScrub's timer is set as it is heard. The Stock Yards' path 2: #8011 down from 28 to 47.)
        bool up = !downBefore;
        if (*spoke)
        {
            const s32 since = static_cast<s32>(bot.Abe().mFrame) - spokeAt;
            up = !((downBefore && since < 9) || (since >= 20 && since < 50));
        }
        for (Entity& e : world.mEntities)
        {
            e.mLiveTop = e.mKind == EntityKind::eMudokon ? (up ? 738 : 795) : e.mLiveTop;
            // (and seen in its duck motion while down: Entity::mAct, which the shot waits for, AoLineDucking)
            e.mAct = up ? MudDoing::eOther : MudDoing::eDucking;
        }
        const TaskStep step = task->Next(bot, "");
        const s32 now = static_cast<s32>(bot.Abe().mFrame);
        if (PressesBtn(step, Btn::eSpeak7))
        {
            if (*spoke)
            {
                break;
            }
            *spoke = true;
            spokeAt = now;
        }
        else if (PressesBtn(step, Btn::eThrow))
        {
            if ((!*spoke || up) && mudokons && saves)
            {
                *threwStanding = true;
            }
            else if (*spoke && now >= spokeAt + 45)
            {
                *threwLate = true;
            }
            (*throwsDucked)++;
        }
        if (!mudokons || !saves)
        {
            // (fired at once, nothing to wait for)
            if (PressesBtn(step, Btn::eThrow))
            {
                break;
            }
        }
    }
}

// AO save_all, the Stock Yards' path 2 in small: Abe on the top floor with Slig#9003 on it between him and the ledge of 317
inline std::vector<std::string> ChantSpotsFrom(bool saves, s32 abeX, s32 abeY)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(240, 214, 480, 214, 0));
    in.mLines.push_back(Line(465, 317, 590, 317, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 465, 214, 489, 313));
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 9003, 388, 174, 412, 214);
    slig.mBeatMin = 330;
    slig.mBeatMax = 450;
    world.mEntities.push_back(slig);
    const s32 abe = g.NodeAt(abeX, abeY, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<std::string> names;
    for (const Goap::Action& act : d.mActions)
    {
        if (act.mName.rfind("Take over Slig#9003", 0) == 0)
        {
            names.push_back(act.mName);
        }
    }
    return names;
}

inline bool HasSpotOnLedge(const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        if (n.find(",317") != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

// L1: a ledge over a floor, the ledge's end at its left: the edges a follower steps off it by, when told "Follow me" again there
inline NavGraph AoLedgeOver(s32 ledgeY, s32 floorY)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(450, ledgeY, 610, ledgeY, 0));
    in.mLines.push_back(Line(250, floorY, 610, floorY, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

// A ledge at 100 that ends at a hoist's cell, 362, over a floor at 200 that ends at floorEnd; wallAt != 0: a wall there
inline NavGraph AoLedgeEndHoist(s32 floorEnd, s32 wallAt)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 100, 374, 100, 0));
    in.mLines.push_back(Line(250, 200, floorEnd, 200, 0));
    if (wallAt != 0)
    {
        in.mLines.push_back(Line(wallAt, 60, wallAt, 200, 1));
    }
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 350, 100, 374, 195));
    NavGraph g;
    g.Build(in);
    return g;
}

inline s32 HoistDownAtAnEnd(const NavGraph& g)
{
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        if (g.Edges()[i].mKind == EdgeKind::eHoistDown && NavGraph::FloorEndsBy(g, g.Edges()[i].mFrom) > 0)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

// A ledge at 400 that ends at 400, a piece of floor level with it across a gap at 460..560, and a floor 379 down, a screen down
inline NavGraph AoLedgeOverTheNextScreen()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(250, 400, 400, 400, 0));
    in.mLines.push_back(Line(460, 400, 560, 400, 0));
    in.mLines.push_back(Line(250, 779, 610, 779, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

// S6b2: a short floor with the portal on it, a ledge level with it across a gap, a floor below
inline NavGraph AoShortPortalFloor()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(518, 213, 610, 213, 0));
    in.mLines.push_back(Line(250, 213, 398, 213, 0));
    in.mLines.push_back(Line(250, 320, 610, 320, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

// ---- Zulag 4's Sligs that turn where they stand ----

// Two floors at 339 and 309 with a hoist of 2180 between them and a way on along the upper one
inline NavInput TimerSligHoists()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2100, 339, 2300, 339, 0));
    in.mLines.push_back(Line(2100, 309, 2300, 309, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 2168, 309, 2192, 334));
    return in;
}

// A Slig that turns where it stands: no beat, its pauses 80 and 80
inline SligAt TimerSlig(s32 y, bool facingLeft, s32 idleLeft)
{
    SligAt slig = GuardAt(2206, y, facingLeft, 0);
    slig.mIdleLeftNow = idleLeft;
    slig.mPauseLeft = 80;
    slig.mPauseRight = 80;
    slig.mSeenToTurn = true;
    return slig;
}

// AO, saving them: a Shrykull portal wanting 2 at one chant, the Rupture Farms return's path 16 (portal 8004, "lead 6002 down to
// 8005 so that both go through at one chant"). One floor over three screens: Mudokons at 300 and 1300, the portal at 2300 and a
// Slig at 2600 on its screen.
inline World AoShrykullWorld(s32 count)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6002, 288, 171, 312, 195));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8005, 1288, 171, 1312, 195));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 8004, 2288, 171, 2312, 195);
    portal.mRescuePortal = true;
    portal.mShrykullCount = count;
    world.mEntities.push_back(portal);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 6005, 2588, 171, 2612, 195));
    return world;
}

inline NavGraph AoShrykullGraph()
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(0, 195, 3071, 195, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

inline const Goap::Action* FindAction(const Domain& d, const std::string& prefix)
{
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind(prefix, 0) == 0)
        {
            return &a;
        }
    }
    return nullptr;
}

inline std::string ActionNames(const Domain& d)
{
    std::string names;
    for (const Goap::Action& a : d.mActions)
    {
        names += a.mName + "\n";
    }
    return names;
}

// AO, saving them: two Sligs on a screen with a Mudokon between them, neither firing at a Slig taken over (shoot_possessed_sligs
// off, with a shoot-on-sight delay: Slig::RespondToEnemyOrPatrol): one is taken over from the ledge over them and shoots the
// other, as one alone. The Rupture Farms return's path 15, the Sligs of 7597 and 7696 with #13011 at 7647 between them ("The other
// Slig didn't kill him! Okay - yell look out and waste the other Slig"). One that does fire at it makes them a pair as before,
// refused for the Mudokon in the line of its shot.
inline std::vector<std::string> SparingPairActions(s32 sightDelay, bool saves, bool facingAway = true, bool seen = true, std::vector<s32>* costs = nullptr, s32 abeX = 540)
{
    NavInput in = AoInput();
    in.mSaves = saves;
    in.mLines.push_back(Line(465, 694, 615, 694, 0));
    if (abeX > 615)
    {
        // (a floor of his on another screen)
        in.mLines.push_back(Line(abeX - 100, 694, abeX + 100, 694, 0));
    }
    in.mLines.push_back(Line(240, 796, 615, 796, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 465, 694, 489, 790));
    NavGraph g;
    g.Build(in);
    World world;
    for (const s32 x : {300, 500})
    {
        Entity s = MakeEntity(EntityKind::eSlig, static_cast<u32>(13000 + x / 100), x - 12, 756, x + 12, 796);
        s.mBeatMin = x - 50;
        s.mBeatMax = x + 50;
        s.mInputs[3] = sightDelay;
        // (the map's facing: mOp 1 is left)
        s.mOp = (x < 400) == facingAway ? 1 : 0;
        world.mEntities.push_back(s);
        SligAt at;
        at.mX = x;
        at.mY = 796;
        at.mId = s.mId;
        at.mFacingLeft = (x < 400) == facingAway;
        if (seen)
        {
            world.mSligs.push_back(at);
        }
    }
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 13011, 388, 756, 412, 796));
    const s32 abe = g.NodeAt(abeX, 694, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<std::string> names;
    for (const Goap::Action& act : d.mActions)
    {
        if (act.mName.rfind("Take over Slig#", 0) == 0)
        {
            names.push_back(act.mName);
            if (costs)
            {
                costs->push_back(static_cast<s32>(act.mCost));
            }
        }
    }
    return names;
}

// AO, saving them, the Rupture Farms return's path 16 under the trap door of 3537: Slig#9018 walks 3547..3651 of the ledge of
// 695, Slig#9010 walks 3351..3549 of the floor of 795 under it. While he chants, a Slig awake on his floor and screen shoots him
// (Domain::ChantLevelSligs: a shadow is no cover then), so neither is taken over from the other's floor with the other alive.
// Some 760 deaths in four full runs. Here: Slig#2000 on the floor of 314, taken over from the ledge of 213 over it, with
// Slig#2002 awake on a ledge at that level across a gap.
inline Domain LevelSligOnLedge(bool ledgeSligDead)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2288, 314, 2663, 314, 0));
    // (his ledge, and across a gap at its level another, Slig#2002's, which it can't come over from)
    in.mLines.push_back(Line(2463, 213, 2563, 213, 0));
    in.mLines.push_back(Line(2613, 213, 2663, 213, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 2000, 2402, 292, 2426, 316);
    a.mBeatMin = 2304;
    a.mBeatMax = 2600;
    world.mEntities.push_back(a);
    Entity c = MakeEntity(EntityKind::eSlig, 2002, 2626, 189, 2650, 213);
    c.mBeatMin = 2613;
    c.mBeatMax = 2663;
    c.mGone = ledgeSligDead;
    world.mEntities.push_back(c);
    const s32 abe = g.NodeAt(2538, 213, false);
    EXPECT_GE(abe, 0);
    return Domain::Build(g, world, abe, nullptr, false, true);
}


// AO: the pit of the Stock Yards' path 2 at 2425..2502, as the path has it: its ledges' edges, the Slig's floor on the right
inline NavInput AoSligPit()
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2376, 800, 2425, 800, 0));
    in.mLines.push_back(Line(2502, 800, 2743, 800, 0));
    NavFeature left = Feature(FeatureKind::eEdge, 2401, 801, 2425, 825);
    left.mA = 1;
    left.mDir = 0;
    in.mFeatures.push_back(left);
    NavFeature right = Feature(FeatureKind::eEdge, 2502, 801, 2526, 825);
    right.mA = 1;
    right.mDir = 1;
    in.mFeatures.push_back(right);
    return in;
}

// AO: a floor at 100 from 240 to 900 with a ledge over its right end at 0, a Slig walking 300..640 that waits 60 before it shoots
inline NavInput AoDashFloor()
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 900, 100, 0));
    in.mLines.push_back(Line(680, 0, 900, 0, 0));
    return in;
}

inline SligAt DashSlig(s32 x, bool facingLeft, s32 delay)
{
    SligAt slig = GuardAt(x, 100, facingLeft, 2);
    slig.mBeatMin = 300;
    slig.mBeatMax = 640;
    slig.mSightDelay = delay;
    return slig;
}

// Abe from x at speed a frame to `to`, then `stay` frames there, then up onto the ledge for `up` frames
inline std::vector<BeatWayTask::Pose> DashPoses(s32 x, s32 speed, s32 to, s32 stay, s32 up)
{
    std::vector<BeatWayTask::Pose> poses;
    for (; speed > 0 ? x < to : x > to; x += speed)
    {
        poses.push_back({x, 100, false, false});
    }
    for (s32 f = 0; f < stay; f++)
    {
        poses.push_back({to, 100, false, false});
    }
    for (s32 f = 0; f < up; f++)
    {
        poses.push_back({to, 0, false, false});
    }
    return poses;
}

// AO: in over a screen's edge in front of a Slig placed facing it, a door a cell along that floor that goes off its level:
// at a run to it and in, inside the Slig's wait to shoot (Domain::RunPastDoor). RuptureFarms' path 15, back west past the
// Slig of 4376 (its wait 60) by the door of 4674: "Enter the door and reappear way back there on the ledge".
inline Domain BuildRunPastDoor(s32 wait, s32 doorX)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(4096, 216, 5120, 216, 0));
    in.mLines.push_back(Line(5120, 213, 6144, 213, 0));
    in.mLines.push_back(Line(4096, 296, 5120, 296, 0));
    NavFeature a = Feature(FeatureKind::eDoor, doorX, 197, doorX + 24, 221);
    a.mA = 1;
    a.mB = 2;
    a.mCamera = 4;
    a.mDestCamera = 4;
    NavFeature b = Feature(FeatureKind::eDoor, 4556, 277, 4580, 301);
    b.mA = 2;
    b.mB = 1;
    b.mCamera = 4;
    b.mDestCamera = 4;
    in.mFeatures = {a, b};
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 10003, 4376, 198, 4400, 216);
    slig.mBeatMin = 3624;
    slig.mBeatMax = 4401;
    slig.mInputs[3] = wait;
    slig.mOp = 0;
    world.mEntities.push_back(slig);
    const s32 abe = g.NodeAt(5410, 213, false);
    EXPECT_GE(abe, 0);
    return Domain::Build(g, world, abe, nullptr, false, true);
}

inline bool HasRunPastDoor(const Domain& d)
{
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Run past Slig#10003", 0) == 0 && a.mName.find("into the door") != std::string::npos)
        {
            return d.mSteps[a.mTag].mKind == StepKind::eRunPast && d.mSteps[a.mTag].mTarget != 0;
        }
    }
    return false;
}

// ---- r15a: floors swapped with a Slig that comes after him (the Rupture Farms return's path 15, Slig#11006) ----

// A ledge with a Slig on it over a floor that ends short of a gap, a hoist over the gap under the ledge's end, and a floor
// beyond the gap under the ledge's other end
inline NavInput SwapLedge()
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(4124, 795, 4550, 795, 0));
    in.mLines.push_back(Line(4600, 795, 4898, 795, 0));
    in.mLines.push_back(Line(4574, 694, 4848, 694, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 4574, 698, 4598, 795);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    return in;
}

inline Entity SwapLedgeSlig(bool chases)
{
    Entity slig = MakeEntity(EntityKind::eSlig, 11006, 4649, 654, 4673, 694);
    slig.mOp = 0;
    slig.mInputs[1] = chases ? 1 : 0;
    return slig;
}

inline SligAt SwapSligAt(s32 x, s32 y)
{
    SligAt at;
    at.mId = 11006;
    at.mX = x;
    at.mY = y;
    return at;
}
