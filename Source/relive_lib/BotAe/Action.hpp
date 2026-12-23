#pragma once

#include "../Types.hpp"
#include <string>
#include <vector>

// The typed names of what the bot plans and why it fails, in place of the texts the actions, goals and failures are described
// by (those stay, for the log, and are read by nobody to tell what a thing is).
namespace BotAe {

enum class StepKind : u8
{
    eCross,     // take mEdge into another region
    eUse,       // pull the lever or ring mEntity, turn the wheel
    eRescue,    // lead Mudokon mEntity to portal mOther and chant
    eLogic,     // nothing to do: a switch that follows from others
    eExit,      // leave the path by exit mEdge (an index into the graph's exits)
    eTogether,  // turn the wheels of switch logic mEntity at once, with Mudokons
    eKill,      // slap Mudokon mEntity until it is dead
    eRocks,     // jump into rock sack mEntity and pick up what falls out
    eBlow,      // throw rocks at mine mEntity until it goes off
    eDisarm,    // turn UXB mEntity off with a slap, crouched in the cell mEdge beside it (mOther 1: on, one that is off; 2: on,
                // for a Greeter, and stayed by)
    eGreeterLure, // AE: hang from the ledge over UXB mEntity (on), from the cell mEdge over it, till Greeter mOther's beam
                  // is on him, and pull up: it comes after him onto the UXB (GreeterLureTask)
    eSend,      // call blind Mudokon mEntity so that it walks to wheel mOther, and tell it to work
    eMudLever,  // say hello and work to Mudokon mEntity, which stands a cell from Lever mOther, from two cells of it
    eBurstSlig, // go to cell mEdge, off the floor of Slig mEntity on its screen, take it over by chanting and burst it
                // (mOther: a lever, its entity + 1, it is walked to and made to pull first)
    eRide,      // get into mine car mEntity, drive it to the cell mEdge and get out
    eScrabRampage, // take over a Scrab of the floor Scrab mEntity is on from the cell mEdge, kill every other Scrab
                // and Fleech of that floor with it, walk it into the trap its foot switches make and let it go
    eScrabKill, // take over Scrab mOther from by lever mEdge (an entity id), which opens the gate between it and
                // Fleech mEntity, stamp on the Fleech, walk the Scrab home, let it go and shut the gate
    eScrabHunt, // take over Scrab mEntity from the cell mEdge, walk it to the Fleeches on the floor of its floor and
                // stamp on them, then leave it where a gate can be shut on it and let it go
    eScrabLure, // get the Scrabs of a floor to run off its end: up the hoist to the cell mEdge, seen, down to hang
                // from it while they run at him and over the edge, and up again
    eParamitePull, // take over Paramite mOther from the cell mEdge, walk it under pull ring mEntity, have it pull
                // the ring and let it go
    eMeatUse,   // throw meat to draw Paramite mOther off entity mEntity, then use it
    eFleechLure, // lead the Fleeches that guard entity mEntity off and use it
    eSligDrop,  // at lever mEntity until Slig mOther walks onto the trap door (feature mEdge) the lever opens,
                // then pull it
    eSlogRing,  // the Slogs of the floor under pull ring mEntity (pulled from the cell mEdge): from a floor over
                // them until they are shut away from it, then at the ring until they run back over its trap doors
    eStepOn,    // onto the cell mEdge, where a foot switch that turns a gate over is (mOther: its switch after, plus one)
    eLeadBelow, // from over foot switch mEntity, step about until the Mudokons that follow under him have left its
                // switch at mOther (FollowBelow)
    eLiftCall,  // with wheel (or AE lever) mEntity, whose switch is on with the lift ridden off: off and on again, the lift
                // brought back to stop mEdge (a feature)
    eParamiteClear, // take over Paramite mOther from the cell mEdge, have it eat the Fleeches of its floors, call
                // the other Paramites of those floors to follow it, and leave them all at the end away from
                // the way out
    eParamiteTour, // take over Paramite mOther from the cell mEdge and have it pull every ring it can get to
                // (Domain::ParamiteTour), the nearest first, and let it go under the last
    eParamiteOrders, // AE, saving them: as eParamiteTour, and then have the other Paramites of a screen pull rings by
                // GameSpeak (Domain::ParamiteOrdersFrom) before it is let go
    eMeatFeed,  // on the way to the cell mEdge, from the last cell before the level of Paramites that team up:
                // throw meat onto their level away from the way, and wait until they are off after it
    eFleechPen, // pull lever mEntity, which wakes Fleeches, lead them over the top to behind the gate (feature
                // mOther) that one foot switch opens and another shuts, and shut it on them
    eFleechLead, // let Fleeches out with the lever mEntity, lead them to where they drop to a Scrab and kill them with it
    eScrabPen,  // work lever mEntity so that the gate it moves (feature mOther) is shut with every Scrab of that
                // floor on one side of it: left of it if mEdge is 1, else right
    eScrabLift, // AO: lever mEntity takes the lift the Scrab at the cell mEdge stands on away (its mover), and back
                // empty: the lift's floor then clear of it
    eFartBomb,  // drink at Brew machine mOther, fart, take the fart over and fly it to mine or Slig mEntity. With
                // no machine (mOther 0): from the cell mEdge with the Brew he has in him, at flying Slig mEntity
    eDrink,     // drink at Brew machine mEntity
    eRingMud,   // from the cell mEdge, hello to Mudokon mEntity (EntityKind::eRingMud), then its code back: the ring, or its lever
    eRingBlast, // to the cell mEdge and chant with the ring's power: the bombs on that screen go up
    eLeadBees,  // with the bees of nest mOther after him, past the beast at honey mEntity to the cell mEdge: they set upon it
    ePickUp,    // to the cell mEdge, on a rock lying there, and crouch: he has it
    eSmashSlig, // pull lever mEntity as Slig mOther walks under the thing it drops (EntityKind::eDropper), timed to land on it
    eBells,     // at the cell mEdge on the screen of the bells mEntity (ChimeLock), take them over and ring their code
    ePassword,  // at the cell mEdge, out of the reach of sentry mEntity, the password it gives said back to it
    eSlogMine,  // from the cell mEdge on the screen of Slog mEntity, a word to set it after him, then a running jump
                // at the cell mNode over Mine mOther and on away from it: the Slog runs onto the mine
    eGreetOff,  // AO: from the cell mEdge, on another floor on the screen of the end of Slig mEntity's beat, "hello" as it walks
                // toward a drop past that end: it answers and walks on off the floor
    eSlogPortalDash, // AO: into the bird portal of the edge mEdge, on the floor of Slog mEntity that keeps to it, from the ledge
                // over it: the portal chanted open from the ledge's far end, the Slog waited for to park under him, then the
                // hop mOther (an edge) down onto its floor and a run and running jump into the portal (SlogPortalDashTask)
    eSligLock,  // call Slig mOther with lever mEdge (an entity id), take it over, walk it to Slig lock mEntity
                // and say the lock's code with it
    eFlierBomb, // from the cell mEdge take over the flying Slig that spawner mEntity makes and throw its grenades
                // at the Sligs it can get at (Domain::FlierTargets)
    eFlierPull, // from the cell mEdge take over the flying Slig that spawner mEntity makes and pull lever mOther (or, a security orb, burst it by that)
    eFlierLock, // the same, and fly it to Slig lock mOther and say the lock's code back to it
                // with it
    eGrenade,   // throw a grenade at Slig mEntity from the stretch of floor of the cell mEdge
    eZoneSlog,  // AO: from the cell mEdge, crouched, roll a grenade held mOther frames at the Slog asleep mEntity (World::mAoSlogsAsleep)
                // that an invisible switch beside it wakes, and roll away from it (ZoneSlogTask)
                // (Domain::GrenadeTargets)
    eCrawlerButton, // from the cell mEdge take over a naked Slig and press the button mEntity with it
    eSligLever,     // the Glukkon he is in goes to the cell mEdge and has a Slig it calls pull the lever mEntity
    eDrillSlogs,    // pull the lever mEntity to set its drills on the Slogs asleep under them, and again once those are dead
    eSligCall,      // pull lever mEntity, which makes Slig mOther level with him on a floor of its own; at a run to the
                    // foot of the hoist up to that floor and up to hang there unseen until the Slig has walked off
                    // it, up, take it over, have it pull lever mEdge (an entity id, 0: none) and burst it
    eLeadOff,       // lead the blind Mudokon mEntity (its portal mOther) out from under Drill mEdge (an entity id), and
                    // leave it there (mEdge 0: down to the portal's floor, and leave it there)
    eSorry,         // say sorry to the Mudokon mEntity that works a lever in anger, so that it leaves it be
    ePantsSlig,     // kill Slig mEntity with the Slig a Glukkon calls: hello from node mEdge, the gate's lever mOther
    eTimedDoor,     // use the lever mEntity (to the value mOther) and at once cross the edge mEdge, which a trap door
                    // that shuts by itself opens for a while
    eFeedSlogs,     // from the cell mEdge throw a bone onto the stretch of floor of the Slog mEntity (mOther: twice
                    // the kind of throw, and one more for a throw to the left; from bit 8 up the switch of a plate
                    // the bone is thrown past)
    eBaitSlog,      // from the cell mEdge throw a bone (mOther: the throw as eFeedSlogs; from bit 8 up the x of the
                    // falling thing) so that it lies under a thing that falls over and over, and wait for the Slog that
                    // is after him to be under it when it comes down
    eZapWait,       // wait where he is until the Slig mEntity has walked into an electric wall that is on
    eDrawSlogs,     // to the cell mEdge, over the stretch of the Slog mEntity and out of its reach, and there until its
                    // Slogs are all after him
    eFeedAway,      // from the cell mEdge throw bones (mOther: the throw as eFeedSlogs; from bit 8 up the cell he then
                    // waits in by the way onto the stretch) onto the floor of the Slog mEntity on the screen he stands
                    // on, away from its stretch: the Slogs that are after him go for them
    eVoiceLock,     // from the cell mEdge (-1: he has one already) take over a Glukkon and answer the voice lock mEntity
                    // (Domain::CrawlerFor)
    eGrenadeOrb, // hold a grenade and throw it late from the cell mEdge, to go off in the air by security orb
                 // mEntity (Domain::OrbTargets)
    eZone,      // into the cell mEdge, which is in a zone that sets switch mOther when he is in it
    eShrykull,  // to the cell mEdge and chant with the Shrykull's power: every UXB, mine, Slig, flying Slig, Slog,
                // Glukkon and security orb on its screen is zapped
    eBackPull,  // lever mEntity on the beat of Slig mOther pulled from the shadow at cell mEdge as it walks away
    eInvisAgain, // off the screen of ghost trap mEntity, its power given already, and back to the cell mEdge on it:
                 // the game makes it anew when its screen comes back, and it gives the power again
    eTrapGrenade, // AO: from the cell mEdge by lever mOther, a grenade thrown (mNode: its ThrowSpot::Kind) onto the trap door
                  // the lever opens, and the door opened as Slig mEntity walks in under it
    eLureSlig,  // AO: from the cell mEdge over the floor of Slig mEntity, on a screen it can't be taken over on (a claw),
                // woken if it sleeps, and with its back to him off the end of that cell's floor at a run (mOther: 1 left) and
                // on onto the next screen, where it comes after him and is taken over. mTarget (a cell + 1): from its own
                // floor instead, the cell mEdge the last of its screen: towards it until it has seen him, back off the
                // screen at a run, and to the cell mTarget - 1 off its floor on the next one, until it has come onto it
    eAlarmHang, // AO: at the cell mEdge (the top of a hoist down over a motion detector's floor) let down to hang as the beam
                // passes, which sets its alarm (mOther) off, and hung there out of sight until the Slig that spawner mEntity
                // makes then is gone, then up again
    eRockBombs, // AO: from the cell mEdge, rocks thrown at the flying mines that leave no time for the way past them
                // (World::mMineBlocked), each as one comes to where the rock goes (BombCycle, ThrowArc)
    eRunPast,   // AO: from a cell before the cell mEdge, at a run without a stop over the screen's edge past Slig mEntity, off
                // the end of the floor there and on to the cell mOther (Domain's RunPasts). With mTarget (an edge + 1): to the
                // door that edge goes through, a stop there and in (RunPastDoor), mOther its far side
    eArmMine,   // AO: to the cell mEdge beside timed mine mEntity, crouched, slapped to set it ticking, and rolled back to the
                // cell mOther out of its blast while it gets the Slig by it (Domain::TimedMineFor). With mSetSlog (a Slog + 1): for
                // a Slog the map has asleep beyond it, sneaked in to it and off at a run, the Slog woken to come after him into the blast
    eKnockSack, // AO: from the cell mEdge, a rock thrown (mOther: its ThrowSpot::Kind * 2, + 1 facing left) at honey sack
                // mEntity, and off that screen at a run from its bees, which set upon the beast eating the honey under it
    eMeatCorner, // AO: from the cell mEdge, meat thrown (mOther: its ThrowSpot::Kind * 2, + 1 facing left; from bit 8 up the side)
                 // to draw Paramite mEntity off that corner of its floor (World::ParamiteCornerSwitch)
    eRollBall,   // AO: from the cell mOther onto the plate that lets rolling ball mEntity go, and at a run ahead of it to the
                 // hoist up of the edge mEdge, out of its way
    eSmashParamite, // AO: from the cell mEdge by lever mEntity, meat thrown (mOther: its ThrowSpot::Kind * 2, + 1 facing left)
                    // under the thing the lever drops, and the lever pulled as the Paramite eats it there (from bit 8 up its id)
    eMeatDash,   // AO: from the cell mOther >> 8, meat thrown over the screen's edge (mOther & 0xFF: its ThrowSpot::Kind * 2,
                 // + 1 facing left) onto the floor of the Paramites by the hoist up of the edge mEdge, and at a run past them
                 // as they eat to that hoist, and up it (Domain's MeatDashes)
    ePlateAmbush, // AO: Paramites up webs over a floor, set coming down by a run past them from the cell mEdge (to the cell
                  // mOther & 0xFFFF), back over foot switch mEntity (its rocks behind him) at a roll, off it and on again as
                  // they come for him: its rocks come down on them (Domain's PlateAmbushes)
    ePlateLure,  // AO: from the cell mEdge by Paramite mEntity, which follows him as he walks off, at a walk without a stop over
                 // the foot switch that drops a rock behind him, on to the cell mOther: the rock comes down on the Paramite
    eDropPast,   // AE: off the ledge by the fall mEdge onto the floor of Slig mEntity (not made yet) in front of it, crouched,
                 // turned and rolled past it without a stop to the cell mOther off its screen (Domain's SligRollPasts)
    eRollPast,   // AE: from the cell mOther off the screen of Slig mEntity (not made yet) behind its back, rolled in to the cell
                 // mTarget - 1, stopped there a few frames, on past it without a stop and up the hoist mEdge (SligRollPasts)
    eDoorDraw,   // AE: through the door mEdge onto the floor of Slig mEntity (and Slig mOther - 1), seen there, back through it,
                 // and the first of them that comes after him onto the door's screen taken over from there: it shoots the
                 // other and bursts (Domain::DoorDraw, DoorDrawTask)
    eWallFry,    // AE, saving them: the Fleeches under lever mEntity's electric wall let out, led back over the top through
                 // the wall and fried with it as they come (Domain::WallFleeches, WallFryTask)
    eSlogPen,    // AE, saving them: blind Mudokon mEntity walked to portal mOther past the Slog of its floor, shut away by its
                 // gates from the floor above, from the cell mEdge on (Domain::FindSlogPen, SlogPenTask)
    eHangDrillSlig, // AE, saving them: up the hoist mTarget to hang from a ledge, the hop mEdge from there over to hang from the end
                    // of the floor of Slig mOther as it turns its back, and up again as it next turns its back to pull lever
                    // mEntity there: the drill it drops lands on the Slig (Domain's HangDrillSligs, HangDrillSligTask)
    eHealRing,      // AE, the Brewery: from the cell mEdge on its screen, hello to the ring giver Mudokon mEntity: the healing ring
    eFleechDrop,    // AE, saving them, the Brewery: lever mEntity's Mudokons gathered by its gate, the lever pulled, chanted for at
                    // once, and its Fleeches dropped through its trap door and shut in (Domain::FleechDrops, FleechDropTask)
    eBlindEscort,   // AE, saving them, the Brewery: the blind Mudokons mGroup, gathered at the cell mEdge, led together down over the
                    // Slogs' floors under it to portal mEntity (Domain's BlindSlogEscorts, BlindEscortTask)
    eSickGather,    // AE, saving them, the Brewery's path 9: the sick Mudokons mGroup on a floor beside a lift, cured, ridden down
                    // it with him to the cell mEdge and left there, and he back up to the lift's top cell mOther (Domain's
                    // SickGathers, SickGatherTask)
    eSickGroup,     // AE, saving them, the Brewery's path 9: the Mudokons mGroup gathered at the cell mEdge, all told to follow,
                    // then Mudokon mEntity rescued via portal mOther with them (Domain's SickGathers, SickGroupTask)
    eTrapGather,    // AE, saving them, the Brewery's path 5 (Zulag 6): the Mudokons mGroup told to follow, led to the cell mEdge on
                    // the trap doors of switch mOther and told to wait there, for the lever under them (Domain's TrapGathers,
                    // TrapGatherTask)
    eZapPulse,      // AE, saving them, the Brewery's path 5: lever mEntity, whose electric wall only flashes on, pulled over and
                    // over, each time timed to the walk of Slig mOther through the wall at x mEdge (Domain's zap waits, ZapPulseTask)
    eBlindLedge,    // AE, saving them, FeeCo's path 5 (the Main Lobby, last time): the blind Mudokons mGroup on the ledge at 620 called
                    // down off it, one at a time, over the lift below to the floor at the cell mEdge, for the shaft their way to
                    // the portal falls through (Domain's FeecoBlindLedge, BlindLedgeTask)
    eRingFetch,      // AO: out by exit mEdge into path mOther, the ring got from its giver there, and back in by the same way
                     // (Domain's RingMuds; the rest is Bot's ring errand)
    eMudAside,       // AO, saving them: Mudokon mEntity told to follow, led to the cell mEdge out of the reach of a blast planned by
                     // it, and told to wait (Domain's BlastAsides, MudAsideTask)
    eGrenadeFetch,   // AO: out by exit mEdge into path mOther, on through the level to a boom machine, and back in with grenades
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
    bool Via(u32 flag) const
    {
        return (mVia & flag) != 0;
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
    eSaveMud,         // "Save Mudokon#<id>"
    eKillMud,         // "Kill Mudokon#<id>"
    eSetSwitch,       // "Set switch <n> for a door of another path"
    eTrySwitch,       // "Try switch <n>=<v>"
    eSomewhereNew,    // "Go somewhere new (region <n>)"
    eStockUp,         // "Stock up on rocks|grenades before leaving"
    eLeavePath,       // "Leave the path" (and nothing else: not "Leave the path riding")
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
    eNoRoute,      // "no route from <cell>..." (GoToTask: no way to where it was to go)
    eStuckOnCell,  // "5000 frames on one cell, trying a switch"
    eTooManySteps, // exactly "too many steps"
    ePortalShut,   // exactly "the bird portal did not open"
    eMapFlierLost, // exactly "the map's flying Slig was lost"
    eSackEmpty,    // exactly "nothing came out of the sack"
    eNoEffect,     // a press the game did not act on (EffectCheck: a word not said, a chant not begun, a lever's switch as it was)
    eNoWindow,     // the game was asked and no start of the line gets through (GoToTask::WhenToGo): another way, or the threat dealt with first
    eHangNoMoment, // hung under a Slig for a moment that did not come in the wait given it, or that can never come (GoToTask::HangMoveFor)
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

// Why the bot is stuck (Bot::Stuck), by how its text begins
enum class StuckWhy : u8
{
    eOther,
    eNoPlan,     // "no_plan: ..." (nothing to do from here)
    eLevelShut,  // "level shut: ..." (the way out of the level is shut on this visit)
};

} // namespace BotAe
