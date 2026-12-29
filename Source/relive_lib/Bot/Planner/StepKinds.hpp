#pragma once

#include "../../Types.hpp"
#include <string>
#include <vector>

// The typed names of what the bot plans and why it fails, in place of the texts the actions, goals and failures are described
// by (those stay, for the log, and are read by nobody to tell what a thing is).
namespace Bot {

enum class StepKind : u8
{
    eCross,     // take mEdge into another region
    eUse,       // pull the lever or ring mEntity, turn the wheel
    eExit,      // leave the path by exit mEdge (an index into the graph's exits)
    eDisarm,    // turn UXB mEntity off with a slap, crouched in the cell mEdge beside it (mOther 1: on, one that is off; 2: on,
    eRingMud,   // from the cell mEdge, hello to Mudokon mEntity (EntityKind::eRingMud), then its code back: the ring, or its lever
    ePickUp,    // to the cell mEdge, on a rock lying there, and crouch: he has it
                // over it: the portal chanted open from the ledge's far end, the Slog waited for to park under him, then the
                // hop mOther (an edge) down onto its floor and a run and running jump into the portal (SlogPortalDashTask)
    eSligLock,  // call Slig mOther with lever mEdge (an entity id), take it over, walk it to Slig lock mEntity
                // with it
    eGrenade,   // throw a grenade at Slig mEntity from the stretch of floor of the cell mEdge
                    // leave it there (mEdge 0: down to the portal's floor, and leave it there)
    eSorry,         // say sorry to the Mudokon mEntity that works a lever in anger, so that it leaves it be
    eShrykull,  // to the cell mEdge and chant with the Shrykull's power: every UXB, mine, Slig, flying Slig, Slog,
                     // (Domain's GrenadeFetches; the rest is Bot's grenade errand)
};

// How an action is done, where its StepKind is not enough: a bit each (ActionId::mVia)
namespace ActionVia {
static const u32 kChantFrom = 1u << 0;       // "...by a chant from..." (AO: the same chant has a name for each cell he came from)
static const u32 kPastMovingBomb = 1u << 1; // "... past the moving bomb"
static const u32 kAtOnce = 1u << 2;          // "X and at once Y"
}

// What an action is, by what it is: made with the action (Domain::Builder::add) from the step it carries and kept with a plan
struct ActionId final
{
    StepKind mKind = StepKind::eCross;
    u32 mVia = 0;
    bool Is(StepKind kind) const
    {
        return mKind == kind;
    }
    bool operator==(const ActionId& rhs) const
    {
        return mKind == rhs.mKind && mVia == rhs.mVia;
    }
};

// What a goal is for
enum class GoalKind : u8
{
    eOther,
};

struct GoalId final
{
    GoalKind mKind = GoalKind::eOther;
    u32 mSubject = 0; // eSaveMud, eKillMud: the Mudokon's entity id
    bool Is(GoalKind kind) const
    {
        return mKind == kind;
    }
    bool operator==(const GoalId& rhs) const
    {
        return mKind == rhs.mKind && mSubject == rhs.mSubject;
    }
};

// Why a task failed, by how its text begins (TaskStep::mFail; kept when a step is passed on as it is, not when its text is wrapped
// in another's)
enum class FailWhy : u8
{
    eOther,
};

// What a failure's text says anywhere in it (TaskStep::mFlags): kept when another failure's text is built round it
namespace FailFlag {
static const u32 kShotLeavingCover = 1u << 0;     // the Sligs in the background shoot him on the way out of the cover
static const u32 kNeverLeavesItsScreen = 1u << 1; // a Slig that can't be taken over ... never leaves its screen
static const u32 kNeverLeavesScreen = 1u << 2;    // a Slig that never leaves the screen walks the Mudokon's floor
static const u32 kOutOfTime = 1u << 3;            // the fart ran out of time short of it
static const u32 kSpawnerOff = 1u << 4;           // the flying Slig was lost and its spawner is off again
static const u32 kLiftAway = 1u << 5;             // a no route with a lift away from a stop on the frontier
static const u32 kNoMoment = 1u << 6;             // no moment the Scrab leaves for a while
static const u32 kExitLedNowhere = 1u << 7;       // the exit didn't lead out of the path
static const u32 kNoZWindow = 1u << 9;           // AO: no window came in the longest wait for the Sligs in the background (ZCrossing)
static const u32 kNoWindow = 1u << 10;            // AE: no window of the open piece came in kNoWindowSteps: the Sligs' doing, not a failure of the action
static const u32 kOtherMudNearer = 1u << 8;       // AO: another Mudokon is nearer to him wherever he can talk from (until it is gone)
}


} // namespace Bot
