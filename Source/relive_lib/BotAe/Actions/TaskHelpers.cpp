#include <cmath>
#include "TaskBase.hpp"
#include "Sligs/FlierBomb.hpp"
#include "../Moves/GoTo.hpp"
#include "Mudokons/Recruit.hpp"
#include "Sligs/VoiceLock.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "TaskHelpers.hpp"

namespace BotAe {

// What to hold as Abe lands from the fall or the well that is the path's first edge: nothing, but with a Scrab
// loose on the floor he comes down on, the run that is next. Held as his feet touch it goes straight from the
// landing into the run, some ten frames sooner than standing up first, and a Scrab leaves no ten frames.
u32 LandingBits(const Bot& bot, const NavGraph& nav, const std::vector<s32>& path)
{
    // (not on a stretch that was timed, where it ends with the landing: there is something to do there)
    // (nor unseen: there is nothing to run from)
    if (path.size() < 2 && (bot.KeepsTo() || bot.GetWorld().mInvisible))
    {
        return 0;
    }
    // Which way: the way the path goes on, or where it ends with the landing, away from the Scrab
    s32 way = 0;
    if (path.size() >= 2)
    {
        const NavEdge& next = nav.Edges()[path[1]];
        if (next.mKind != EdgeKind::eWalk && next.mKind != EdgeKind::eRunJump)
        {
            return 0;
        }
        way = next.mLeft ? -1 : 1;
    }
    const NavNode& down = nav.Nodes()[nav.Edges()[path[0]].mTo];
    // Whether the walk he would land into ends at a door: that wants him standing at it, and a well that throws
    // him further than was thought has him run past it (the Mudanchee vault's path 5, its first door)
    bool toDoor = false;
    for (std::size_t i = 1; i < path.size(); i++)
    {
        const EdgeKind kind = nav.Edges()[path[i]].mKind;
        if (kind != EdgeKind::eWalk)
        {
            toDoor = kind == EdgeKind::eDoor;
            break;
        }
    }
    s32 nearest = 700;
    bool loose = false;
    for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
    {
        // (where the way ends with the landing or leads to a door, not from one shut in behind a gate: there is
        // nothing to run from, and something to do where he lands. Else he runs on as before: the Mudanchee
        // vault's path 6 is timed to it.)
        if (!scrab.mPossessed && scrab.mHalf == down.mHalf && std::abs(scrab.mY - down.mY) * (down.mHalf ? 2 : 1) <= 30 && std::abs(scrab.mX - down.mX) < nearest && ((path.size() >= 2 && !toDoor) || !Domain::GateBetween(nav, bot.GetWorld(), scrab.mX, down.mX, down.mY, down.mHalf)))
        {
            nearest = std::abs(scrab.mX - down.mX);
            loose = true;
            if (path.size() < 2)
            {
                way = scrab.mX < down.mX ? 1 : -1;
            }
        }
    }
    if (!loose || way == 0)
    {
        return 0;
    }
    return (way < 0 ? Btn::eLeft : Btn::eRight) | Btn::eRun;
}

// AE, saving them, on a timed leg: what to hold as he lands from the fall at path[at], so that he walks out of the landing (LandSoft
// cancelled, some 13 frames, the hand run of Mudanchee's Secret 13: right held through the fall to 937): the way of the walk the path
// goes on with, or where it ends with the fall, of the walk the plan's next thing is reached by. Walked, not run: a wall may be near.
u32 WalkOutOfLanding(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, std::size_t at, bool second)
{
    if (!bot.IsAe() || !bot.SavesMudokons() || at >= path.size())
    {
        return 0;
    }
    const NavEdge* next = nullptr;
    std::vector<s32> way;
    bot.Log("walk out of the landing asked for: path of " + std::to_string(path.size()) + ", fall at " + std::to_string(at) + ", plan node " + std::to_string(bot.PlanNodeAt(second ? 1 : 0)));
    if (at + 1 < path.size())
    {
        next = &nav.Edges()[path[at + 1]];
    }
    else if (const s32 goal = bot.PlanNodeAt(second ? 1 : 0); goal >= 0 && goal != nav.Edges()[path[at]].mTo && nav.FindPath(nav.Edges()[path[at]].mTo, goal, bot.EdgeCostFn(), way) && !way.empty())
    {
        next = &nav.Edges()[way[0]];
    }
    if (!next || next->mKind != EdgeKind::eWalk)
    {
        bot.Log("no walk out of the landing: " + std::string(next ? "the next edge is no walk" : "no next edge") + " (plan node " + std::to_string(bot.PlanNodeAt(second ? 1 : 0)) + ")");
        return 0;
    }
    {
        const NavNode& down = nav.Nodes()[nav.Edges()[path[at]].mTo];
        if (GoToTask::SlogAheadOfLandWalk(bot.GetWorld().mSlogs, down.mX, down.mY, down.mHalf, next->mLeft))
        {
            bot.Log("no walk out of the landing: an awake Slog of the floor is ahead of it");
            return 0;
        }
    }
    return GoToTask::LandWalkBits(next);
}

// Every Slig in the background on his screen has its back to him and, at 1.6 a frame, has <need> frames or more before
// it can face him again: its walk to the end of its beat ahead, its pause there and its turn. (Slig.cpp: one shoots
// when it faces him, walking or not.)
// Where each Slig turns round, as seen: the bounds of its beat say it only roughly. Bonewerkz' Secret 22: the Slig of the
// background floor of 430 turned at 563 with 545 worked out, the one of the floor of 460 under it at 587 with 602.
void NoteSligTurns(const Bot& bot)
{
    std::map<u32, std::array<s32, 2>>& turnSeen = bot.SligTurnsSeen();
    std::map<u32, bool>& faceSeen = bot.SligFacesSeen();
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (slig.mId == 0)
        {
            continue;
        }
        const auto was = faceSeen.find(slig.mId);
        if (was != faceSeen.end() && was->second != slig.mFacingLeft)
        {
            std::array<s32, 2>& turns = turnSeen[slig.mId];
            // (the furthest seen: a turn at a noise is short of its end)
            s32& end = turns[slig.mFacingLeft ? 1 : 0];
            end = end == 0 ? slig.mX : slig.mFacingLeft ? std::max(end, slig.mX) : std::min(end, slig.mX);
        }
        faceSeen[slig.mId] = slig.mFacingLeft;
    }
}

// The way begins with a walk of up to three cells in the open and then goes up a hoist
// AE: the frames at least before a Slig of his floor that has its back to him at x can face him: walking away, its walk to
// the end of its beat ahead (some 2.75 a frame, as BeatWay, 1.6 at half scale), its pause there and its turn; standing in that pause,
// what is left of it and the turn. -1 when it faces him or is turning, or when that isn't known.
s32 SligBackFor(const SligAt& slig, s32 x)
{
    const bool back = slig.mMotion != 5 && slig.mFacingLeft == (slig.mX < x);
    if (!back)
    {
        return -1;
    }
    // (one that stands and turns on the spot by its timer, with no beat to walk or at the end of one: what is left of its stand and the turn.
    // AO's Sligs too: SligAt::mStandLeftNow.)
    if (slig.mMotion != 2 && std::max(slig.mStandLeftNow, slig.mIdleLeftNow) > 0)
    {
        return std::max(slig.mStandLeftNow, slig.mIdleLeftNow) + 10;
    }
    if (slig.mBeatMax <= slig.mBeatMin)
    {
        return -1;
    }
    if (slig.mMotion == 2 || slig.mMotion == 4)
    {
        const s32 ahead = std::max(0, slig.mFacingLeft ? slig.mX - slig.mBeatMin : slig.mBeatMax - slig.mX);
        // (running, Motion_4_Running: a grid cell over 4 frames, not over 9: 4/9 of the walk's frames to the end of its beat. Slig.cpp: mVelX)
        const s32 walk = slig.mHalf ? ahead * 10 / 16 : ahead * 100 / 275;
        return (slig.mMotion == 4 ? walk * 4 / 9 : walk) + std::max(0, slig.mFacingLeft ? slig.mPauseLeft : slig.mPauseRight) + 10;
    }
    return slig.mPauseLeftNow > 0 ? slig.mPauseLeftNow + 10 : -1;
}

// AE, saving them all, the Brewery: whether every Slig that turns where it stands by its timer// AE, saving them all, the Brewery: whether every Slig that turns where it stands by its timer (Slig::PauseALittle, a beat
// with no room to walk: Brain_15_Idle turns it when field_120_timer runs out, IdleFramesLeft) has its back to him for as
// long as each step of the way from cur sees him on its floor, up to the next shadow or well. A step is seen from the
// floor it starts on for its length and from the one it ends on for its last frames. One with its face to him now is
// turned away after what is left of its pause and its turn, for at least the least pause of the other side. Zulag 4's
// Sligs at 2206,308 (pauses 80..100) and 2206,338 (140..150): up the hoists of 2180 to the well of 2193, shot each time
// it was gone up as they stood with their backs turned and turned again on him (b19v9).
// AE: a Slig that turns where it stands by its timer: no beat to walk, and seen to stand out a pause facing each way. One with no
// beat that has not been seen to is not on a timer, and waiting for its back turned may never end: Barracks path 1's Slig at
// 487,1179 never turns.
bool OnATimer(const SligAt& slig)
{
    return slig.mBeatMax <= slig.mBeatMin && slig.mSeenToTurn && !slig.mWaitsForNoise;
}

// A drop or a hop that comes down beside the lever of an open gate across a floor Sligs walk: 0 when there is no such
// gate by where it lands, 1 when every Slig of that floor on its screen is on the gate's far side and walking away
// from it (the time to go: the lever shuts it on them), 2 when not yet
// relaxed: after a long wait for that, enough that each faces away and is at most 30 short of the gate as he lands
// (walking on, it is through before the gate is down). FeeCo's Executive Offices: the two Sligs of the floor under
// the lever of 17 walk out of step and turn at 1962 facing back, and both were never far enough at once: he waited
// 18,000 frames. Mistimed, it is tried again from a checkpoint.
s32 GateShutsOut(const Bot& bot, const NavGraph& nav, s32 toNode, std::vector<s32>* moved, bool relaxed)
{
    // (looking ahead, the moment is found by trying it: the Sligs' pauses at the ends of their beat are random, and
    // what was worked out from where they were went wrong as often as not)
    if (bot.LookNow())
    {
        return 0;
    }
    const NavNode& to = nav.Nodes()[toNode];
    const World& world = bot.GetWorld();
    s32 state = 0;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mStartClosed || f.mSwitch <= 1 || f.mHalf != to.mHalf || std::abs(f.mY1 - to.mY) > 30 || world.Switch(f.mSwitch) != 0)
        {
            continue;
        }
        const s32 gateX = (f.mX1 + f.mX2) / 2;
        bool lever = false;
        for (const Entity& e : world.mEntities)
        {
            lever = lever || (e.mKind == EntityKind::eLever && e.mSwitch == f.mSwitch && std::abs(e.mY2 - to.mY) <= 30 && (e.CentreX() - gateX) * (to.mX - gateX) > 0);
        }
        if (!lever || std::abs(to.mX - gateX) > 150)
        {
            continue;
        }
        bool all = true;
        bool any = false;
        bool walking = false;
        for (const SligAt& slig : world.mSligs)
        {
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != to.mHalf || std::abs(slig.mY - to.mY) > 10 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(to.mX, to.mY - 5))
            {
                continue;
            }
            any = true;
            // (as they will be when he lands, 24 frames on: beyond the gate and still walking away from it. They
            // hear him land, and one that is walking takes longer to stop, turn and shoot than one that has just
            // come to the end of its beat. "Don't wait until the Sligs are quite all the way left." Measured: landed
            // as they turned at their beat's end, he was hit 13 frames on, a lever's pull begun 6 frames after
            // landing with its switch still to come.)
            const s32 way = gateX < to.mX ? -1 : 1;
            const bool walksAway = slig.mMotion == 2 && slig.mFacingLeft == (way < 0);
            const s32 then = slig.mX + way * 66;
            const bool room = slig.mBeatMax <= slig.mBeatMin || (way < 0 ? then >= slig.mBeatMin + 10 : then <= slig.mBeatMax - 10);
            // (or one that has come to a stand beyond the gate with its back to it, and stands there for long enough
            // yet: the least it stands at that end of its beat (its pause is that and a random part more), less what
            // it has stood, covers the hop and the lever. FeeCo's Executive Offices: taken to stand thirty frames
            // whatever, one turned at 25 with him in the air. Their random pauses put the two out of step and back.)
            const std::size_t idx = static_cast<std::size_t>(&slig - world.mSligs.data());
            const s32 now = static_cast<s32>(bot.Abe().mFrame);
            if (moved)
            {
                if (moved->size() <= idx)
                {
                    moved->resize(idx + 1, now);
                }
                if (slig.mMotion != 0 || (*moved)[idx] > now)
                {
                    (*moved)[idx] = now;
                }
            }
            const s32 pause = way < 0 ? slig.mPauseLeft : slig.mPauseRight;
            const bool justStood = moved && slig.mMotion == 0 && slig.mFacingLeft == (way < 0) && (slig.mX - gateX) * way >= 15 && pause - (now - (*moved)[idx]) >= 40;
            const bool backTurned = (slig.mMotion == 2 || slig.mMotion == 0) && slig.mFacingLeft == (way < 0);
            all = all && ((walksAway && (then - gateX) * way >= 15 && room) || justStood || (relaxed && backTurned && (then - gateX) * way >= -30));
            walking = walking || walksAway || relaxed;
        }
        state = any ? (all && walking ? 1 : 2) : state;
    }
    return state;
}

// AO: the motion (ScrabAt::mMotion) of the nearest Scrab on the floor at (x, y) that runs at that place or is
// in the slide that stops its run, -1 for none; with any, one doing anything there. (Its floor from a screen
// before, over AO's gap between them, counts: the nest's camera 10 floor at 801 into camera 11's at 798, its
// Scrab at 6509 when he set off for the hoist at 7483.)
s32 ScrabRunsAt(const World& world, s32 x, s32 y, bool half, bool any)
{
    s32 motion = -1;
    s32 nearest = 0;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        // (100 on from AO's own: 3 runs, 5 the slide to a stop, 11 sets off at a run)
        const bool runs = scrab.mMotion == 103 || scrab.mMotion == 105 || scrab.mMotion == 111;
        const s32 off = std::abs(scrab.mX - x);
        if ((!any && (!runs || scrab.mFacesLeft != (scrab.mX > x))) || scrab.mPossessed || scrab.mFighting || scrab.mHalf != half || std::abs(scrab.mY - y) > 5 || off > 1100)
        {
            continue;
        }
        if (motion < 0 || off < nearest)
        {
            motion = scrab.mMotion;
            nearest = off;
        }
    }
    return motion;
}

// (AO) a claw (World's eSecurityOrb) still there on his screen
bool ClawOnScreen(const World& world, const NavGraph& nav, const AbeState& abe)
{
    const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
    for (const Entity& claw : world.mEntities)
    {
        if (claw.mKind == EntityKind::eSecurityOrb && !claw.mGone && nav.CameraOf(claw.mX1, claw.mY1) == cam)
        {
            return true;
        }
    }
    return false;
}

// Whether a cell is on a trap door whose switch keeps turning over, or whose lever an angry Mudokon stands at (it
// pulls it as he comes near, and again and again): no place to stand and wait. Zulag 1's at 825 and 925.
bool OnCyclingDoor(const Bot& bot, const NavGraph& nav, s32 node)
{
    if (node < 0 || nav.Nodes()[node].mTrapDoor < 0)
    {
        return false;
    }
    const s32 sw = nav.Input().mFeatures[nav.Nodes()[node].mTrapDoor].mSwitch;
    if (sw <= 1)
    {
        return false;
    }
    if (bot.SwitchCycles(sw, nullptr))
    {
        return true;
    }
    for (const Entity& lever : bot.GetWorld().mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch != sw)
        {
            continue;
        }
        for (const Entity& mud : bot.GetWorld().mEntities)
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                return true;
            }
        }
    }
    return false;
}

s32 SligSeesIn(const Bot& bot, s32 x, s32 y, bool half, bool back)
{
    const NavGraph& nav = bot.Nav();
    const s32 camW = nav.Input().mCamW;
    const s32 x1 = (x / camW) * camW;
    const s32 x2 = x1 + camW;
    s32 best = 100000;
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || slig.mHalf != half || std::abs(slig.mY - y) > 45 || std::abs(slig.mX - x) > 1500 ||
            (bot.SavesMudokons() && RecruitTask::SligWalledOff(nav, slig, x, y)))
        {
            continue;
        }
        const bool onScreen = slig.mX >= x1 && slig.mX < x2;
        const bool toward = slig.mFacingLeft == (slig.mX > x);
        const s32 edge = slig.mX >= x2 ? x2 : x1;
        s32 t = 0;
        if (onScreen && toward)
        {
            return 0;
        }
        if (toward)
        {
            t = std::abs(slig.mX - edge) / 2;
        }
        else
        {
            const bool known = slig.mBeatMax > slig.mBeatMin;
            const s32 end = !known ? slig.mX : slig.mFacingLeft ? slig.mBeatMin : slig.mBeatMax;
            const bool endOn = end >= x1 && end < x2;
            // (back: and the walk back onto the screen from an end off it, for one on the screen too. Without it one that
            // turns off the screen was never out of sight for long: the Mines' path 5, the UXB of 2437 and the Slig of
            // 2587..2737, waited for 6000 frames.)
            t = std::abs(slig.mX - end) / 2 + ((onScreen && !back) || endOn ? 0 : std::abs(end - (end >= x2 ? x2 : x1)) / 2);
            t = known ? t : std::min(t, 60);
        }
        best = std::min(best, t);
    }
    return best;
}

// Runs a GoTo inside another task. True when it is over (arrived, or failed with step set).
bool RunGo(std::unique_ptr<GoToTask>& go, Bot& bot, const std::string& lastFailed, TaskStep& step)
{
    if (!go)
    {
        return true;
    }
    step = go->Next(bot, lastFailed);
    if (step.mKind == TaskStep::Kind::ePrim)
    {
        return false;
    }
    go.reset();
    return true;
}

std::unique_ptr<GoToTask> GoToNode(s32 node)
{
    return std::make_unique<GoToTask>("GoTo node", [node](s32 n)
                                      { return n == node; });
}

// The Slig of the Glukkon's floor and screen that is nearest it, or null
const SligAt* GlukkonsSlig(const NavGraph& nav, const World& world, const GlukkonAt& me)
{
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        // (on its screen: one off it does not hear)
        // (and with nothing shut between: one behind a gate does not come. FeeCo's Executive Offices: the two the
        // gate was shut on, called for eight thousand frames, where a call for help brings one down beside him.)
        if (!s.mPossessed && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 20 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me.mX, me.mY - 5) && Domain::FloorOpen(nav.Input(), world, s.mX, me.mX, me.mY + 4, me.mHalf) &&
            (!slig || std::abs(s.mX - me.mX) < std::abs(slig->mX - me.mX)))
        {
            slig = &s;
        }
    }
    return slig;
}

// only: the Slig of the floor to shoot, and no other (null: any, as spawnX says)
bool GlukkonGuard(Bot& bot, const GlukkonAt& me, GlukkonOrders& orders, TaskStep& step, s32 spawnX, const SligAt* only)
{
    const World& world = bot.GetWorld();
    s32 slogX = 0;
    bool seen = false;
    for (const SlogAt& s : world.mSlogs)
    {
        if ((!s.mAsleep || s.mWaking) && std::abs(s.mY - me.mY) <= 30 && std::abs(s.mX - me.mX) < 400 && bot.Nav().CameraOf(s.mX, s.mY - 5) == bot.Nav().CameraOf(me.mX, me.mY - 5))
        {
            slogX = s.mX;
            seen = true;
        }
    }
    // Or another Slig of its floor, with nothing shut between: shot by the one it has with it, as a Slog is. They are
    // in Abe's way when he is himself again. ("Get one of the Sligs to kill the other", Phleg's office; "He can
    // 'Kill 'em' too as long as you're there", Aslik's: left alive, the two of the gate shot Abe on his way back.)
    // (only when it is told where they come from, as with a lever's Slogs: SligLeverTask, a gate opened on them)
    if (!seen && spawnX != 0)
    {
        const SligAt* target = VoiceLockTask::SligToShoot(bot.Nav(), world, me, VoiceLockTask::OrderedSlig(bot.Nav(), world, me, orders), only);
        if (target)
        {
            slogX = target->mX;
            seen = true;
        }
    }
    if (!seen && spawnX == 0)
    {
        return false;
    }
    const bool spam = spawnX != 0;
    slogX = seen ? slogX : spawnX;
    if (spam)
    {
        orders.mQuiet = 0;
    }
    if (orders.mQuiet > 0)
    {
        orders.mQuiet -= 2;
        step = TaskStep::Do(Prim::Wait(2));
        return true;
    }
    const SligAt* slig = VoiceLockTask::OrderedSlig(bot.Nav(), world, me, orders);
    // (its own Slig not the nearest: no call for help, which would bring another; nothing ordered, and it goes to its own)
    if (!slig && orders.mFollowX >= 0)
    {
        return false;
    }
    if (!slig)
    {
        orders.mQuiet = 150;
        orders.mHey = false;
        bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": a Slog at " + std::to_string(slogX) + " and no Slig: calls for help");
        step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak7));
        return true;
    }
    // Its shot hits the Glukkon too unless that is less than a cell from where the shot starts (Bullet.cpp), and it
    // shoots the way it faces: the Glukkon gets it to face the Slog ("Hey" from that side of it turns it), then
    // stands in the Slig's own cell, where it is heard as well. (Measured: a cell on towards the Slog, Director
    // Phleg was shot.)
    if (me.mMotion != 0 || (slig->mMotion != 0 && !spam))
    {
        step = TaskStep::Do(Prim::Wait(2));
        return true;
    }
    const bool slogLeft = slogX < slig->mX;
    const s32 dx = me.mX - slig->mX;
    if (slig->mFacingLeft != slogLeft)
    {
        if (slogLeft ? dx > -20 : dx < 20)
        {
            step = TaskStep::Do(Prim::Wait(2, slogLeft ? Btn::eLeft : Btn::eRight));
            return true;
        }
        if (me.mFacingLeft != (slig->mX < me.mX))
        {
            step = TaskStep::Do(Prim::Wait(2, slig->mX < me.mX ? Btn::eLeft : Btn::eRight));
            return true;
        }
        orders.mHey = true;
        orders.mQuiet = 50;
        step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
        return true;
    }
    // (behind it is as good as in its cell, with his face to it)
    const bool behind = std::abs(dx) > 12 && (dx > 0) == slogLeft;
    if (std::abs(dx) > 12 && !behind)
    {
        step = TaskStep::Do(Prim::Wait(2, dx > 0 ? Btn::eLeft : Btn::eRight));
        return true;
    }
    if (behind && me.mFacingLeft != (slig->mX < me.mX))
    {
        step = TaskStep::Do(Prim::Wait(2, slig->mX < me.mX ? Btn::eLeft : Btn::eRight));
        return true;
    }
    if (!orders.mHey || (!spam && ++orders.mSaid % 6 == 0))
    {
        orders.mHey = true;
        orders.mQuiet = 40;
        step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
        return true;
    }
    // Over and over: one order for each time it shoots, given once its shots are over, so that it is known by then
    // whether there is anything left to shoot, and early enough for the Slig to hear it when it next listens.
    // (Slig.cpp: an order heard, it shoots from 10 frames on to 25, hears nothing until then, says its piece and
    // listens again. Measured: with an order given 12, 15, 18, 21 or 24 frames after its shots began they began
    // again 45 after, never sooner; given only once both stood still, 49 after. A Slog that comes out as the
    // shots end has the Glukkon 31 frames on, from 60 px off. And an order given while the last Slog was still
    // about had the Slig shoot 45 frames more at nothing, with the drills coming down on Director Phleg.)
    static constexpr s32 kOrderAfterShots = 24;
    // (AE, saving them, the Brewery's path 15, Secret 27: a Slig it is told to shoot that faces it shoots back, and won: Slig#3008
    // at 1412 told to shoot the one of 1312 at 1220 as it turned, and shot by it; that one was then the floor's last, left on
    // its beat by the ring giver of 1337, and shot him there eight times, nec/c68 from z13/brewery_20.json. Told once that one
    // has its back to it, as in c65's run: "Kill 'em", what is at 1406, to the Slig at 1498.)
    if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Nav().Input().mPath == 15 && orders.mFaceWaits < 600)
    {
        const SligAt* target = nullptr;
        for (const SligAt& o : world.mSligs)
        {
            if (&o != slig && !o.mPossessed && !o.mHalf && std::abs(o.mY - slig->mY) <= 20 && std::abs(o.mX - slogX) <= 40 &&
                (!target || std::abs(o.mX - slogX) < std::abs(target->mX - slogX)))
            {
                target = &o;
            }
        }
        if (target && target->mFacingLeft == (slig->mX < target->mX))
        {
            if (orders.mFaceWaits++ == 0)
            {
                bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": the Slig at " + std::to_string(target->mX) + " faces its own: \"Kill 'em\" once it turns its back");
            }
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        orders.mFaceWaits = 0;
    }
    if (spam)
    {
        const s32 now = bot.Abe().mFrame;
        // (a checkpoint gone back to: those frames are still to come)
        if (orders.mFireFrame > now || orders.mOrderFrame > now)
        {
            orders.mFireFrame = -1000;
            orders.mOrderFrame = -1000;
            orders.mFireOrdered = false;
        }
        if (slig->mMotion == 6 && now - orders.mFireFrame > 30)
        {
            orders.mFireFrame = now;
            orders.mFireOrdered = false;
        }
        const s32 since = now - orders.mFireFrame;
        if (since < 45 && (orders.mFireOrdered || since < kOrderAfterShots))
        {
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        if (since >= 45 && now - orders.mOrderFrame < 20)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        orders.mFireOrdered = true;
        orders.mOrderFrame = now;
    }
    // (Zulag 14 (path 4): every order, with the Mudokons of the floor: where it was told and what was by)
    const bool zulag14 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Nav().Input().mPath == 4;
    if (!spam || !orders.mLogged || zulag14)
    {
        orders.mLogged = true;
        std::string muds;
        // (and the Sligs: which is which, how they stand)
        std::string sligs = zulag14 ? ", Sligs" : "";
        const std::vector<SligAt> noSligs;
        for (const SligAt& o : zulag14 ? world.mSligs : noSligs)
        {
            sligs += " " + std::string(&o == slig ? "own" : "") + "#" + std::to_string(o.mId) + "@" + std::to_string(o.mX) + "," + std::to_string(o.mY) + (o.mFacingLeft ? "L" : "R") + "m" + std::to_string(o.mMotion);
        }
        const std::vector<Entity> none;
        for (const Entity& mud : zulag14 ? world.mEntities : none)
        {
            if (mud.mKind == EntityKind::eMudokon && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - me.mY) <= 40 && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - me.mX) <= 600)
            {
                muds += " #" + std::to_string(mud.mId) + "@" + std::to_string(mud.mLive ? mud.mLiveX : mud.CentreX()) + "," + std::to_string(mud.mLive ? mud.mLiveY : mud.mY2) + (mud.mLive ? "" : " map") + (mud.mGone ? " gone" : "");
            }
        }
        bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": \"Kill 'em\", what is at " + std::to_string(slogX) + ", to the Slig at " + std::to_string(slig->mX) +
                (zulag14 ? (spam ? " (for " + std::to_string(spawnX) + ")" : " (a Slog)") + (muds.empty() ? "" : ", Mudokons" + muds) + sligs : ""));
    }
    orders.mQuiet = 30;
    step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak5));
    return true;
}

// The Slig the Glukkon has with it, left behind: called again. False when it isn't.
bool GlukkonRecall(Bot& bot, const GlukkonAt& me, GlukkonOrders& orders, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    // The Slig it has with it, left behind: one that follows stands a cell behind it, and one that crosses a lift
    // as it follows stops there for good (Slig.cpp). It is called again from where the Glukkon has got to: off
    // its screen it does not hear. ("And bring the Slig over the right edge." Measured: gone on alone, Director
    // Phleg called for help at the next lever and none came.)
    if (const SligAt* slig = VoiceLockTask::OrderedSlig(nav, bot.GetWorld(), me, orders))
    {
        const s32 away = std::abs(slig->mX - me.mX);
        // (once it is being called, until it has been: it answers "Hey", and so does not stand still)
        if (away <= 2 * NavGraph::GridStep(me.mHalf))
        {
            orders.mBehind = 0;
        }
        else if (orders.mBehind <= 6)
        {
            orders.mBehind = slig->mMotion == 0 ? orders.mBehind + 2 : 0;
        }
        if (orders.mBehind > 6)
        {
            if (me.mMotion != 0 || orders.mQuiet > 0)
            {
                orders.mQuiet = std::max(0, orders.mQuiet - 2);
                step = TaskStep::Do(Prim::Wait(2));
                return true;
            }
            if (me.mFacingLeft != (slig->mX < me.mX))
            {
                step = TaskStep::Do(Prim::Wait(2, slig->mX < me.mX ? Btn::eLeft : Btn::eRight));
                return true;
            }
            if (!orders.mHey)
            {
                orders.mHey = true;
                orders.mQuiet = 50;
                step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
                return true;
            }
            bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": \"Come here\" to the Slig left behind at " + std::to_string(slig->mX));
            // ("Hey" again if this is not heeded)
            orders.mHey = false;
            orders.mBehind = 0;
            orders.mQuiet = 60;
            step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
            return true;
        }
    }
    else
    {
        orders.mBehind = 0;
    }
    return false;
}

// A ride on the lift the Glukkon stands on, worked by a Slig: "Hey", "Come here" until the Slig stands in the
// middle of the platform (it stops on a lift it comes to, Slig.cpp), then "Do it". Always sets a step.
// A lift's stop with a voice lock over it: a Glukkon on the lift there works it by answering the lock, with no
// Slig. (The brewery's first hub: "The Glukkon can tell the Glukkon Voice Locks to \"Do it\" to operate all of
// the lifts on his own".)
bool VoiceLift(const NavGraph& nav, const World& world, s32 stopNode)
{
    const NavNode& here = nav.Nodes()[stopNode];
    if (here.mLiftStop < 0)
    {
        return false;
    }
    const NavFeature& stop = nav.Input().mFeatures[here.mLiftStop];
    const s32 mid = (stop.mX1 + stop.mX2) / 2;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eVoiceLock && !e.mGone && e.mHalf == here.mHalf && mid >= e.mX1 && mid <= e.mX2 && std::abs(e.mY2 - here.mY) <= 30)
        {
            return true;
        }
    }
    return false;
}

void GlukkonRide(Bot& bot, const GlukkonAt& me, s32 hereNode, GlukkonOrders& orders, TaskStep& step)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const NavNode& here = nav.Nodes()[hereNode];
    if (me.mMotion != 0 || orders.mQuiet > 0)
    {
        orders.mQuiet = std::max(0, orders.mQuiet - 2);
        step = TaskStep::Do(Prim::Wait(2));
        return;
    }
    const NavFeature& stop = nav.Input().mFeatures[here.mLiftStop];
    const s32 mid = (stop.mX1 + stop.mX2) / 2;
    // (where it stands: a cell past the middle, away from the Slig it has along, so that that one comes to the middle,
    // where the lift is worked from. Stood on the lift's cell, the Slig stopped by its side short of the middle and
    // "Do it" did nothing: Zulag 1's lift at 2477..2551.)
    s32 standX = here.mX;
    // (only in a path whose Glukkon a lever calls in, once "Come here" has been said a few times: at FeeCo's
    // Executive Offices it also got the Slig there sooner, and the run from the Mines then stuck in the Barracks)
    if (!VoiceLift(nav, world, hereNode) && orders.mSaid >= 3 && !world.mGlukkonSpawn.empty())
    {
        const SligAt* along = GlukkonsSlig(nav, world, me);
        if (along && std::abs(along->mX - mid) >= NavGraph::GridStep(me.mHalf) / 2)
        {
            standX = mid + (along->mX < mid ? 1 : -1) * NavGraph::GridStep(me.mHalf);
        }
        else if (along)
        {
            standX = me.mX;
        }
    }
    if (std::abs(me.mX - standX) > 4)
    {
        step = TaskStep::Do(Prim::Wait(2, me.mX < standX ? Btn::eRight : Btn::eLeft));
        return;
    }
    if (VoiceLift(nav, world, hereNode))
    {
        // (as with any voice lock: it says "Hey" as he comes into its box and takes his for 150 frames; 30 after
        // it, it says "What?" and takes "Do it" for 60)
        orders.mWaited += 3;
        if (orders.mWaited >= 45 && orders.mWaited < 48)
        {
            bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": \"Hey\" and \"Do it\" to the voice lock of the lift");
            step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
            return;
        }
        if (orders.mWaited >= 120 && orders.mWaited < 123)
        {
            step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak4));
            return;
        }
        if (orders.mWaited > 330)
        {
            orders.mWaited = 0;
        }
        step = TaskStep::Do(Prim::Wait(3));
        return;
    }
    const SligAt* slig = GlukkonsSlig(nav, world, me);
    if (!slig)
    {
        // (one that follows it is on its way from the screen before: waited for a while)
        bool coming = false;
        for (const SligAt& s : world.mSligs)
        {
            coming = coming || (!s.mPossessed && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 20 && std::abs(s.mX - me.mX) < 600);
        }
        if (coming && orders.mFollow && (orders.mWaited += 2) < 400)
        {
            step = TaskStep::Do(Prim::Wait(2));
            return;
        }
        orders.mWaited = 0;
        orders.mQuiet = 150;
        orders.mHey = false;
        bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": on the lift with no Slig to work it: calls for help");
        step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak7));
        return;
    }
    if (me.mFacingLeft != (slig->mX < me.mX) && std::abs(slig->mX - me.mX) > 12)
    {
        step = TaskStep::Do(Prim::Wait(2, slig->mX < me.mX ? Btn::eLeft : Btn::eRight));
        return;
    }
    if (slig->mMotion != 0)
    {
        step = TaskStep::Do(Prim::Wait(2));
        return;
    }
    if (!orders.mHey)
    {
        orders.mHey = true;
        orders.mQuiet = 50;
        step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
        return;
    }
    const bool onLift = std::abs(slig->mX - mid) < NavGraph::GridStep(me.mHalf) / 2;
    orders.mSaid++;
    if (!onLift)
    {
        // ("Hey" again now and then: it stops listening)
        orders.mHey = orders.mSaid % 4 != 0;
        orders.mQuiet = 60;
        step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
        return;
    }
    bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": \"Do it\" to the Slig at " + std::to_string(slig->mX) + " on the lift");
    orders.mQuiet = 150;
    step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak4));
}

std::unique_ptr<GoToTask> GoNearMud(const NavGraph& nav, const World& world, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side, bool sameScreen, const std::vector<char>* clearOfSweeps, bool clearOfFallers, s32 altLine, s32 exactNode)
{
    const s32 mudCam = sameScreen ? GoToTask::TalkCamera(nav, mudNode, minHalfCells, maxHalfCells, side, altLine) : -1;
    const s32 line = nav.Nodes()[mudNode].mLine;
    const s32 mudX = nav.Nodes()[mudNode].mX;
    const s32 half = NavGraph::GridStep(nav.Nodes()[mudNode].mHalf) / 2;
    // (a cell clear of drills at rest, where there is one: see below)
    bool clearOne = false;
    for (const NavNode& node : nav.Nodes())
    {
        const s32 dx = std::abs(node.mX - mudX);
        clearOne = clearOne || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && !GoToTask::DormantDrillOver(world, node.mX, node.mY, node.mHalf));
    }
    // (AE, saving them: and where there is one, a cell no drill at work comes down on while he talks. Necrum's path 2,
    // Secret 11: told hello from 2087,1780, under the drill of 2087..2110 that came down on him; "move to the right of
    // the drill and chant from there")
    bool sweepFree = false;
    for (const NavNode& node : clearOfSweeps ? nav.Nodes() : NoneOf<NavNode>())
    {
        const s32 dx = std::abs(node.mX - mudX);
        sweepFree = sweepFree || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && (*clearOfSweeps)[&node - nav.Nodes().data()] && GoToTask::StandClear(world, node.mX, node.mY, node.mHalf, 300));
    }
    // (AE, saving them: and clear of a thing that falls over and over, where there is such a cell, RecruitTask)
    bool fallerFree = false;
    for (const NavNode& node : clearOfFallers ? nav.Nodes() : NoneOf<NavNode>())
    {
        const s32 dx = std::abs(node.mX - mudX);
        fallerFree = fallerFree || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && !GoToTask::UnderFaller(world, node.mX, node.mY, node.mHalf));
    }
    // (AE, saving them: and out of reach of a bird portal's doves that wait for the chant, where there is such a cell:
    // within it they fly off and the portal is gone (BirdPortal::IsScaredAway, World::mPortalsIdle). Bonewerkz' path 3:
    // #12015 brought down lift 6 to the Shrykull portal of 1986,380 and told from 1959; the portal was gone, then three
    // hundred frames of chant for nothing.)
    const auto scares = [&world, &nav](const NavNode& node)
    {
        return RecruitTask::TalkScaresDoves(nav.Input(), world, node);
    };
    bool dovesFree = false;
    for (const NavNode& node : sameScreen && (!world.mPortalsIdle.empty() || !nav.Input().mIsAe) ? nav.Nodes() : NoneOf<NavNode>())
    {
        const s32 dx = std::abs(node.mX - mudX);
        dovesFree = dovesFree || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && !scares(node));
    }
    // (AE, saving them, the Brewery: and where there is one, a cell he can stand up in to talk: none in a tunnel, where he
    // can only crouch and says nothing. Zulag 4's path 19: the three cured ones back at their scrubbing at 862,640, told
    // from 812 in the tunnel by the lever, twenty presses and the rescues given up.)
    const bool standFree = sameScreen && nav.Input().mIsAe && GoToTask::StandCellBy(nav, line, mudX, minHalfCells, maxHalfCells, half, side, mudCam);
    // (AE, saving them, the Barracks: and in a cover from the Sligs in the background, where there is one: they shoot
    // him while he talks. Block 1's #6027 of 437,380, told from 462, 3 px out of the cover of 362..473: shot there three
    // times, and given up. From 412, the other side of it, he is wholly in it.)
    bool coverFree = false;
    for (const NavNode& node : sameScreen && world.mBarracks && GoToTask::ZShooterAbout(nav, world, mudX, nav.Nodes()[mudNode].mY) ? nav.Nodes() : NoneOf<NavNode>())
    {
        const s32 dx = std::abs(node.mX - mudX);
        coverFree = coverFree || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && node.mZCover &&
                                  (mudCam < 0 || nav.CameraOf(node.mX, node.mY - 5) == mudCam));
    }
    // (AO: and on the screen, not in the gap past its edge, where there is such a cell (RecruitTask::AoPastScreenEdge). The Rupture
    // Farms return's path 7, #3006 at 2338,315 facing left: the cell two off it on that side was 2288, 240 into its screen; come
    // onto that screen from the one before he was past it at 2313, sent back to it he went over the edge again, to and fro, six
    // times each way and the rescue given up, every try.)
    bool inView = false;
    for (const NavNode& node : nav.Input().mIsAe ? NoneOf<NavNode>() : nav.Nodes())
    {
        const s32 dx = std::abs(node.mX - mudX);
        inView = inView || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && !RecruitTask::AoPastScreenEdge(node));
    }
    // (AO, saving them: the cell AoHelloBlocker found, as it is: its distance in 12 px halves is none that a 25 px cell has)
    if (exactNode >= 0)
    {
        return std::make_unique<GoToTask>("to the Mudokon", [exactNode](s32 n)
                                          { return n == exactNode; });
    }
    const auto accept = [&nav, &world, line, altLine, mudX, half, minHalfCells, maxHalfCells, side, clearOne, mudCam, sweepFree, fallerFree, standFree, scares, coverFree, inView](s32 n, bool dovesFree)
                                      {
                                          const NavNode& node = nav.Nodes()[n];
                                          const s32 dx = std::abs(node.mX - mudX);
                                          if ((node.mLine != line && (altLine < 0 || node.mLine != altLine)) || dx < minHalfCells * half || dx > maxHalfCells * half || (node.mX - mudX) * side < 0 || (mudCam >= 0 && nav.CameraOf(node.mX, node.mY - 5) != mudCam))
                                          {
                                              return false;
                                          }
                                          if (inView && RecruitTask::AoPastScreenEdge(node))
                                          {
                                              return false;
                                          }
                                          if (standFree && node.mLow)
                                          {
                                              return false;
                                          }
                                          // (nor in a cell a drill may come down on that a switch sets going and is at rest
                                          // now: the brewery's third Zulag, whose Mudokons sit between two pairs of them,
                                          // worked by the angry ones at the levers over it. Not the ones that run all the
                                          // time: those are timed, and the Mines' path 4 has its Mudokon among them.)
                                          // (where every cell by it is under one, as by the Mines' blind Mudokon stopped among
                                          // drills his levers have put to rest, any will do)
                                          if (clearOne && GoToTask::DormantDrillOver(world, node.mX, node.mY, node.mHalf))
                                          {
                                              return false;
                                          }
                                          if (sweepFree && !GoToTask::StandClear(world, node.mX, node.mY, node.mHalf, 300))
                                          {
                                              return false;
                                          }
                                          if (fallerFree && GoToTask::UnderFaller(world, node.mX, node.mY, node.mHalf))
                                          {
                                              return false;
                                          }
                                          if (dovesFree && scares(node))
                                          {
                                              return false;
                                          }
                                          if (coverFree && !node.mZCover)
                                          {
                                              return false;
                                          }
                                          // Not right beside a mine or a UXB: Abe stands there a while, turning and talking
                                          if (RecruitTask::BesideLiveHazard(nav, world, node))
                                          {
                                              return false;
                                          }
                                          return true;
                                      };
    // (AO: out of reach of the doves only where such a cell passes the rest too: the cells by the mine of the Rupture Farms' path 15
    // Secret D, gone but still a hazard of the graph's, left none but the one 65 off the portal, and with that refused, no way at all)
    bool dovesOk = dovesFree;
    for (s32 n = 0; dovesOk && !nav.Input().mIsAe && n < static_cast<s32>(nav.Nodes().size()); n++)
    {
        if (accept(n, true))
        {
            break;
        }
        dovesOk = n + 1 < static_cast<s32>(nav.Nodes().size());
    }
    return std::make_unique<GoToTask>("to the Mudokon", [accept, dovesOk](s32 n)
                                      { return accept(n, dovesOk); });
}

// A Slig that is awake walks the Mudokon's floor, on the screen Abe is on with it, and its beat never takes it
// off that screen
bool SligNeverLeaves(const Bot& bot, const Entity& mud)
{
    const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
    if (std::abs(bot.Abe().mY - y) > 45 || std::abs(bot.Abe().mX - x) > 450)
    {
        return false;
    }
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == mud.mHalf && std::abs(slig.mY - y) <= 45 && std::abs(slig.mX - x) < 450 && bot.BeatStaysOnScreen(slig))
        {
            // (AE, saving them: on the Mudokon's own screen. Bonewerkz' Secret 22: the Slig of the top floor of the next
            // screen, 937..1162,359, its beat its own, kept the two of 562 and 687,360 from being had.)
            if (bot.IsAe() && bot.SavesMudokons() && bot.Nav().CameraOf(slig.mX, slig.mY - 5) != bot.Nav().CameraOf(x, y - 5))
            {
                continue;
            }
            return true;
        }
    }
    return false;
}

// A Slig walks the floor the Mudokon is on, and shoots at anything said in front of it (the Mudokon's answer
// too): wait, in a shadow if one is near, until it has its back to them with "need" frames to go before it turns.
// True when there is a step to do first.
bool HoldForSlig(Bot& bot, const Entity& mud, s32 need, std::unique_ptr<GoToTask>& go, s32& held, TaskStep& step)
{
    const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
    // (only once Abe is on its floor and near: the way there is the walk's own business)
    if (bot.QuietFrames(x, y, mud.mHalf) >= need || held > 3000 || std::abs(bot.Abe().mY - y) > 45 || std::abs(bot.Abe().mX - x) > 450)
    {
        return false;
    }
    // One whose beat never takes it off this screen: there is no quiet to wait for, and going to the Mudokon
    // behind its back does not do. It turns round at a footstep or a word behind it and, alerted, shoots at
    // once: the wait before it shoots (Slig::RespondToEnemyOrPatrol) is only for what it comes on while it
    // walks. The Mines' path 1, Mudokon #33006 and the Slig that walks 3012..3287 on one screen: twelve deaths.
    if (SligNeverLeaves(bot, mud))
    {
        step = TaskStep::Failed("a Slig that never leaves the screen walks the Mudokon's floor", FailWhy::eOther, FailFlag::kNeverLeavesScreen);
        return true;
    }
    held += 6;
    const NavGraph& nav = bot.Nav();
    const s32 abeNode = bot.AbeNode();
    // With every Slig's back to him he can stay where he is (it will be off the screen in a moment); with one
    // coming he is better off in a shadow
    bool coming = false;
    // (the side the nearest one coming is on: a shadow over there, in its beat, is no hiding place. The Mines'
    // path 5: the shadow right of the blind Mudokon at 2487 is where the Slig at 2587 turns.)
    s32 comingSide = 0;
    s32 comingDist = 1 << 30;
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == mud.mHalf && std::abs(slig.mY - y) <= 45 && std::abs(slig.mX - x) < 1500 &&
            !(bot.SavesMudokons() && RecruitTask::SligWalledOff(nav, slig, x, y)))
        {
            // (one whose ways aren't known yet may turn any moment)
            const bool thisComing = slig.mFacingLeft == (slig.mX > bot.Abe().mX) || !bot.KnowsBeat(slig);
            coming = coming || thisComing;
            if (thisComing && std::abs(slig.mX - bot.Abe().mX) < comingDist)
            {
                comingDist = std::abs(slig.mX - bot.Abe().mX);
                comingSide = slig.mX > bot.Abe().mX ? 1 : -1;
            }
        }
    }
    // With Mudokons to save, off the Slig's floor before it is in sight, not once it is coming: the climb takes a
    // hundred frames, and seen on the way up he is shot at, and the Mudokon by him with him (the Mines' path 5,
    // the ledge at 2312,620 with the Slig stopping at 2587)
    const bool early = bot.SavesMudokons() && abeNode >= 0 && std::abs(nav.Nodes()[abeNode].mY - y) <= 45 && SligSeesIn(bot, bot.Abe().mX, bot.Abe().mY, mud.mHalf) < 200;
    coming = coming || early;
    // On his way to the Mudokon behind a Slig's back: on he goes, to be there when it is off the screen
    if (go && !coming)
    {
        return false;
    }
    if (coming && abeNode >= 0 && !nav.Nodes()[abeNode].mHidden && std::abs(nav.Nodes()[abeNode].mY - y) <= 45)
    {
        const NavGraph* graph = &nav;
        const s32 line = nav.Nodes()[abeNode].mLine;
        const s32 abeX = bot.Abe().mX;
        const bool away = bot.SavesMudokons();
        // Well inside it: whoever follows him stops a cell short, and should be out of sight too
        const auto shadow = [graph, line, abeX, comingSide, away](s32 n)
        {
            const NavNode& node = graph->Nodes()[n];
            if (!node.mHidden || node.mLine != line || (away && comingSide != 0 && (node.mX - abeX) * comingSide > 0))
            {
                return false;
            }
            const s32 cell = NavGraph::GridStep(node.mHalf);
            const s32 a = graph->NodeAt(node.mX - cell, node.mY, node.mHalf, 10);
            const s32 b = graph->NodeAt(node.mX + cell, node.mY, node.mHalf, 10);
            // (narrow ones have no middle: a hidden cell on one side will do)
            return (a >= 0 && graph->Nodes()[a].mHidden) || (b >= 0 && graph->Nodes()[b].mHidden);
        };
        std::vector<s32> way;
        if (nav.FindPath(abeNode, shadow, bot.EdgeCostFn(), way) && way.size() <= 12)
        {
            go = std::make_unique<GoToTask>("into the shadow", shadow);
            step = go->Next(bot, "");
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return true;
            }
            go.reset();
        }
        // (no shadow out of its way: off its floor, as the walkthrough waits on the ledge over the Mines' path 5's
        // blind Mudokon "when the Slig has come and gone")
        const s32 floorY = y;
        const auto off = [graph, floorY](s32 n)
        {
            return std::abs(graph->Nodes()[n].mY - floorY) > 45;
        };
        if (away && nav.FindPath(abeNode, off, bot.EdgeCostFn(), way) && way.size() <= 8)
        {
            go = std::make_unique<GoToTask>("off the Slig's floor", off);
            step = go->Next(bot, "");
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return true;
            }
            go.reset();
        }
    }
    step = TaskStep::Do(Prim::Wait(6));
    return true;
}

s32 LineAt(const NavGraph& nav, s32 x, s32 y, bool half)
{
    const s32 node = nav.NodeAt(x, y, half, 30);
    return node < 0 ? -1 : nav.Nodes()[node].mLine;
}

// Whether a drill at work kills at (x, y) within the frames given
bool DrilledSoon(const World& world, s32 x, s32 y, bool half, s32 frames)
{
    for (const SweepAt& sweep : world.mSweeps)
    {
        for (s32 t = 0; sweep.mHalf == half && t <= frames; t += 4)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            if (sweep.At(t, x1, y1, x2, y2) && x >= x1 && x <= x2 && y - (half ? 20 : 40) <= y2 && y >= y1)
            {
                return true;
            }
        }
    }
    return false;
}

} // namespace BotAe
