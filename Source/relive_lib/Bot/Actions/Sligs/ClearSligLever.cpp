#include <cmath>
#include "../TaskBase.hpp"
#include "ClearSlig.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace Bot {

// AO: a Slog kennel of more than one Slog on the level of the Slig he is in, near it, set going and not done letting them out:
// where (kennelX). side: 0 either, 1 only one right of it, -1 only one left of it
bool ClearSligTask::KennelGoing(const World& world, const SligAt& me, s32* kennelX, s32 side)
{
    for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
    {
        const std::array<s32, 4>& sp = world.mSlogSpawners[i];
        const bool spent = i < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[i];
        if (!spent && sp[3] > 1 && std::abs(sp[1] - me.mY) <= 40 && std::abs(sp[0] - me.mX) <= 700 && world.Switch(sp[2], true) != 0 && (side == 0 || (sp[0] - me.mX) * side > 0))
        {
            *kennelX = sp[0];
            return true;
        }
    }
    return false;
}

bool ClearSligTask::SlogAbout(const World& world, const SligAt& me)
{
    const s32 scale = me.mHalf ? 2 : 1;
    for (const SlogAt& g : world.mSlogs)
    {
        if (g.mHalf == me.mHalf && std::abs(g.mY - me.mY) * scale <= 120 && std::abs(g.mX - me.mX) * scale <= 1200)
        {
            return true;
        }
    }
    return false;
}

// AO: a Slog kennel of more than one Slog on that side (1 right, -1 left) of the Slig he is in, on its level and near it,
// whether set going yet or not
bool ClearSligTask::KennelOnSide(const World& world, const SligAt& me, s32 side)
{
    for (const std::array<s32, 4>& sp : world.mSlogSpawners)
    {
        if (sp[3] > 1 && std::abs(sp[1] - me.mY) <= 40 && std::abs(sp[0] - me.mX) <= 700 && (sp[0] - me.mX) * side > 0)
        {
            return true;
        }
    }
    return false;
}

// AO, saving them: at the lever whose self-closing trap door drops the Sligs over it alive onto its floor (Domain::AoLeverDropsAlive):
// pulled again as the next comes onto the door, what lands shot by the ambush (Target, before this), till none is left over it.
// The Rupture Farms return's path 12: pulled once and burst at once, one Slig landed at 1589 as the Slig he was in went, and
// the two left on the ledge of 214 kept Mudokon#1003 from him. "Shoot them as they land. Repeat until everyone is dead".
bool ClearSligTask::DropStep(Bot& bot, const SligAt& me, TaskStep& out)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lever = world.Find(mDropLever - 1);
    const NavFeature* door = nullptr;
    for (const NavFeature& f : lever ? nav.Input().mFeatures : NoneOf<NavFeature>())
    {
        door = f.mKind == FeatureKind::eTrapDoor && f.mSwitch == lever->mSwitch && f.mB > 0 && f.mHalf == me.mHalf ? &f : door;
    }
    if (!door || mDropFrames > 4000)
    {
        bot.Log("the Slig is done at the lever that drops the Sligs");
        mDropLever = 0;
        return false;
    }
    const s32 dx = (door->mX1 + door->mX2) / 2;
    mDropFrames += 2;
    mDropSincePull += 2;
    const bool open = world.Switch(lever->mSwitch, true) != 0;
    // (the frames from a press to the pull, measured: what the Slig walks in them is how far ahead of the door one is
    // pulled for. A press not taken (none in 80 frames) is let go of.)
    if (mDropPressAt >= 0 && open)
    {
        mDropLead = std::clamp(mDropFrames - mDropPressAt, 6, 60);
        mDropPressAt = -1;
    }
    else if (mDropPressAt >= 0 && mDropFrames - mDropPressAt > 80)
    {
        mDropPressAt = -1;
    }
    bool awake = false;
    bool asleep = false;
    s32 over = 0;
    const SligAt* next = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed || s.mHalf != door->mHalf || std::abs(s.mY - door->mY1) > 40 || std::abs(s.mX - dx) > 300)
        {
            continue;
        }
        awake = awake || !s.mAsleep;
        asleep = asleep || s.mAsleep;
        over++;
        // (one that stands: pulled for as it stands on the door; one walking (AO's motions 1, 2): for where it will be when
        // the door opens; one turning or running: not yet)
        const bool walks = s.mMotion == 1 || s.mMotion == 2;
        if (!s.mAsleep && (walks || s.mMotion == 0) && DropPullNow(s.mX, s.mFacingLeft, door->mX1, door->mX2, walks ? SligWalkPixels(mDropLead) : 0))
        {
            next = &s;
        }
    }
    // (each time the door shuts again: a pull that dropped none of those over it is a miss; three in a row, and the Sligs
    // left over it never come onto it as it opens: failed, for a plan another way, not done with them still there)
    if (open && !mDropOpen)
    {
        mDropOpen = true;
    }
    else if (!open && mDropOpen)
    {
        mDropOpen = false;
        mDropMisses = over > 0 && over >= mDropOver ? mDropMisses + 1 : 0;
        mDropOver = over;
        if (mDropMisses >= 3)
        {
            bot.Log("the Slig's pulls of Lever#" + std::to_string(lever->mId) + " drop none of the Sligs over the trap door");
            mDropLever = 0;
            out = TaskStep::Failed("the Slig's pulls drop none of the Sligs over the trap door");
            return true;
        }
    }
    // (one left asleep over it is waited on a while: the shots and the lever's noise wake it)
    // (and none down yet while one may still be on its way down: the door open, or a pull lately)
    // (and each one that comes down is shot with a fresh go at it: the Rupture Farms return's path 12, the shots spent on
    // the first ones, the third walked up and down under the door by the Slig 2000 frames)
    if (world.Switch(lever->mSwitch, true) != 0)
    {
        mDropSincePull = 0;
        mShootFrames = 0;
    }
    // (nor while one it is to drop is still about, off its screen: the ledge of the Rupture Farms return's path 12 runs on
    // into the screen before, and #2006's beat took it there while the other two were dropped; the Slig was burst, and
    // #2006 shot Abe on his way to the lever)
    bool about = false;
    for (const u32 id : mDropIds)
    {
        const Entity* s = world.Find(id);
        about = about || (s && !s->mGone);
        // (one of them the map has asleep, not in sight as a Slig yet: #2012 at 1389,213)
        asleep = asleep || (s && !s->mGone && s->mState == 1 && !s->mLive);
    }
    // (one asleep over it, with none awake: woken with a word from the Slig, every so often: a Slig asleep wakes at any
    // word said on its screen (AO Slig::Brain_Sleeping, kEventSpeaking). The Rupture Farms return's path 12: #2012 slept
    // at 1389,213 through the drops, woke as Abe came past after the Slig was burst, and shot him)
    if (!awake && asleep && mDropSincePull > 90 && mDropWakes < 6 && mDropFrames - mDropWokeAt > 150)
    {
        bot.Log("a word from the Slig to wake the one asleep over the trap door");
        mDropWakes++;
        mDropWokeAt = mDropFrames;
        out = TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
        return true;
    }
    if (!awake && (!asleep || mDropFrames > 900 + 150 * mDropWakes) && (!about || mDropFrames > 2500) && mDropSincePull > 90)
    {
        bot.Log(asleep ? "the Slig over the trap door sleeps on: the Slig at the lever is done" : "the Sligs over the trap door are down");
        mDropLever = 0;
        return false;
    }
    // (where it pulled the lever from, facing the other way: turned back while it waits, so that a press pulls it at once)
    const bool inPlace = std::abs(me.mX - mDropAtX) <= 6;
    if (inPlace && !open && mDropPressAt < 0 && me.mMotion == 0 && me.mFacingLeft != mDropFaceLeft)
    {
        out = TaskStep::Do(Prim::Wait(2, mDropFaceLeft ? Btn::eLeft : Btn::eRight));
        return true;
    }
    if (next && !open && mDropPressAt < 0)
    {
        bot.Log("the Slig pulls Lever#" + std::to_string(lever->mId) + " again for the Slig at " + std::to_string(next->mX) + "," + std::to_string(next->mY));
        mDropSincePull = 0;
        if (inPlace && me.mMotion == 0)
        {
            // (pressed afresh here: a pull through LeverStep is some frames later, more for each step of its presses)
            mDropPressAt = mDropFrames;
            out = TaskStep::Do(Prim::Wait(4, Btn::eAction));
            return true;
        }
        mLever = mDropLever;
        mLeverFrames = 0;
    }
    out = TaskStep::Do(Prim::Wait(2));
    return true;
}

// AO: -1 when what a lever lets out comes from the left of it only (a Slog spawner not spent, on its floor, within 640), 1 from the right only, else 0
s32 ClearSligTask::KennelSide(const World& world, const Entity& lever)
{
    const s32 cx = lever.CentreX();
    bool anyLeft = false;
    bool anyRight = false;
    for (std::size_t k = 0; k < world.mSlogSpawners.size(); k++)
    {
        const std::array<s32, 4>& sp = world.mSlogSpawners[k];
        if (sp[3] <= 1 || (k < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[k]) || std::abs(sp[1] - lever.mY2) > 40 || std::abs(sp[0] - cx) > 640)
        {
            continue;
        }
        anyLeft = anyLeft || sp[0] < cx;
        anyRight = anyRight || sp[0] > cx;
    }
    return anyLeft != anyRight ? (anyLeft ? -1 : 1) : 0;
}

// AO, rule 19: the cell of the floor of node `at` within the lever's box (its x and its height: a floor above or below it has no lever to pull) that is furthest from the kennel
// (kennelSide -1: on the left, 1: on the right), or -1. The Rupture Farms return's path 11, lever 2004 over the upper floor of 2313: a cell of that floor was the end chosen and
// the Slig stood there for 2000 frames. And with a wall between the Slig and the far end of the lever: not that end (reaches).
s32 ClearSligTask::KennelStand(const NavGraph& nav, const Entity& lever, s32 at, bool half, s32 kennelSide, const std::function<bool(s32)>& reaches)
{
    s32 best = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mLine != nav.Nodes()[static_cast<std::size_t>(at)].mLine || c.mHalf != half || c.mX < lever.mX1 || c.mX > lever.mX2 || c.mY < lever.mY1 - 12 || c.mY > lever.mY2 + 12)
        {
            continue;
        }
        if (best < 0 || (kennelSide < 0 ? c.mX > nav.Nodes()[static_cast<std::size_t>(best)].mX : c.mX < nav.Nodes()[static_cast<std::size_t>(best)].mX))
        {
            best = static_cast<s32>(n);
        }
    }
    // (and one the Slig can get to: the lever of 114 is by a wall at 2338, Abe's from the wall's side and the Slig's from the other, where the near end is the one it can pull from)
    return best >= 0 && reaches(best) ? best : -1;
}

TaskStep ClearSligTask::LeverStep(Bot& bot, const SligAt& me)
{
    // The Slig he is in walked to the lever by its floors, lifts and drops (Domain::SligWays), what is on its floor in
    // front of it shot on the way (Scrabania's path 7: "kill the sleeping Slig"), the lever pulled where it stands by it
    // (the action button, Slig::Motion's lever pull, AO), and then as an ambush: what else is on its floor shot, burst.
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lever = mLever != 0 ? world.Find(mLever - 1) : nullptr;
    const Entity* target = mLever == 0 && mShootSlig != 0 ? world.Find(mShootSlig - 1) : nullptr;
    mLeverFrames += 2;
    // (the Slig to shoot: where it is now, on the floor of where it was seen last, and whether it is still about)
    const SligAt* targetAt = nullptr;
    for (const SligAt& s : target ? world.mSligs : NoneOf<SligAt>())
    {
        const s32 tx = target->mLive ? target->mLiveX : target->CentreX();
        const s32 ty = target->mLive ? target->mLiveY : target->mY2;
        if (!s.mPossessed && std::abs(s.mX - tx) <= 60 && std::abs(s.mY - ty) <= 30)
        {
            targetAt = &s;
        }
    }
    const bool shot = target && (target->mGone || (!targetAt && target->mLive));
    if (mLever != 0 && mLever2 != 0 && lever && world.Switch(lever->mSwitch, true) != 0)
    {
        // (AO: the second lever next, Domain's take-over with two kennel levers; what the first let out is shot on the way,
        // the ambush above, which keeps it here while they come)
        bot.Log("the Slig has pulled the lever: on to Lever#" + std::to_string(mLever2 - 1));
        mLever = mLever2;
        mLever2 = 0;
        mLeverFrames = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AO: not got to in time, and the plan's next steps need it: failed, not done. Left in the Slig, he is chanted out of it
    // first, Bot::Replan. The Rupture Farms return's path 18: held short of the saw of 6673 till the 3000 frames were up.)
    if (!bot.IsAe() && mLever != 0 && lever && world.Switch(lever->mSwitch, true) == 0 && mLeverFrames > 3000)
    {
        return TaskStep::Failed("the Slig can't get to the lever");
    }
    if (mLever != 0 && (!lever || world.Switch(lever->mSwitch, true) != 0 || mLeverFrames > 3000))
    {
        bot.Log(std::string("the Slig ") + (lever && world.Switch(lever->mSwitch, true) != 0 ? "has pulled the lever" : "can't get to the lever") + ": on as an ambush");
        // (AO: one that drops Sligs: kept for the next pull, DropStep)
        if (mDropSligs && lever && world.Switch(lever->mSwitch, true) != 0)
        {
            mDropOver = mDropLever == 0 ? 1000 : mDropOver;
            mDropLever = mLever;
            mDropAtX = me.mX;
            mDropFaceLeft = me.mFacingLeft;
        }
        mLever = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AO: back at the stop it took the lift away from, or no getting there: done with it)
    if (mLiftReturning && (mLiftBack < 0 || (std::abs(me.mY - nav.Nodes()[mLiftBack].mY) <= 12 && me.mMotion != 47 && me.mMotion != 48) || mLeverFrames > 3000))
    {
        bot.Log(std::string("the Slig ") + (mLeverFrames > 3000 ? "can't get the lift back" : "has brought the lift back") + ": on as an ambush");
        mLiftReturning = false;
        mLiftBack = -1;
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AO, saving them: with the one shot, the next Slig level with it on its screen, that doesn't fire at one taken over: shot
    // one after the other, Domain's shoot of the whole floor)
    if (mAllOfFloor && !bot.IsAe() && mLever == 0 && mZoneCell == 0 && (!target || shot) && mShootNext.empty() && mAllShots < 8)
    {
        for (const SligAt& s : world.mSligs)
        {
            if (!s.mPossessed && !s.mAsleep && s.mId != 0 && s.mId + 1 != mShootSlig && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me.mX, me.mY - 5))
            {
                bot.Log("the Slig shoots the next one of its floor at " + std::to_string(s.mX));
                mShootSlig = s.mId + 1;
                mAllShots++;
                mLeverFrames = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
    }
    if (mLever == 0 && (!target || shot || mLeverFrames > 3000) && !mShootNext.empty())
    {
        // (AO: on to the second, Domain's SpawnedSligTakeOvers)
        bot.Log(std::string("the Slig ") + (shot ? "has shot the other" : "can't get to the other Slig") + ": on to Slig#" + std::to_string(mShootNext.front() - 1));
        mShootSlig = mShootNext.front();
        mShootNext.erase(mShootNext.begin());
        mLeverFrames = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AO: and with all shot, the lift it rode away from Abe's level ridden back there first: he has no other way down. The
    // Rupture Farms return's path 4, the lift of 1439 and its lever of 44 beyond the wall at 1627: "Take the elevator down
    // to the next floor and kill the Slig here".)
    if (mLever == 0 && !mLiftReturning && mZoneCell == 0 && mLiftBack >= 0 && (!target || shot) && mShootNext.empty() && std::abs(me.mY - nav.Nodes()[mLiftBack].mY) > 12)
    {
        bot.Log("the Slig rides the lift back to " + std::to_string(nav.Nodes()[mLiftBack].mX) + "," + std::to_string(nav.Nodes()[mLiftBack].mY) + " for him");
        mShootSlig = 0;
        mLiftReturning = true;
        mLeverFrames = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (mLever == 0 && !mLiftReturning && mZoneCell == 0 && (!target || shot || mLeverFrames > 3000))
    {
        bot.Log(std::string("the Slig ") + (shot ? "has shot the other" : "can't get to the other Slig") + ": on as an ambush");
        mShootSlig = 0;
        // (AO: the Slog set on it called back, to be shot as it comes: "Have him attack the other Slig before you kill him
        // and yourself")
        if (mSetSlog != 0 && mSetPhase < 4)
        {
            mSetPhase = 4;
            mSetFrames = 0;
            bot.Log("the Slig calls the Slog back: \"Here boy\"");
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AO: a Slog to set on it, a Slig behind a wall it can't shoot through: "Here boy", along after it to the other's
    // screen, and "Get 'em" with the Slog facing it (Slog::Brain_0_ListeningToSlig; FindAbeMudOrSlig looks the way it
    // faces). "Get 'em" is the third word of the left set in AO (speak 3 here, AO's Input.cpp). Zulag 2's path 10: "possess
    // the Slig and command the Slog to follow you to the right. Have him attack the other Slig", the Slig of 2577 past the
    // tunnel of 2426..2501.)
    // (AO: and none about to set on it any more, before it was set: dead. The Rupture Farms return's path 9: Slog#4002, woken angry by
    // the lock's code said by it, ran at the energy field as it went off and died there; the Slig stood on the other's screen calling
    // it, not firing, for 6000 frames, and Abe walked onto that floor after and was shot there five times over, #5000 and #5001 lost.
    // With none to set, the Slig goes for the other itself, as without a Slog: shot if it can get to it, as before if it can't.)
    if (mSetSlog != 0 && mSetPhase < 2 && !bot.IsAe())
    {
        mNoSlogFrames = SlogAbout(world, me) ? 0 : mNoSlogFrames + 2;
        if (mNoSlogFrames >= kNoSlogFrames)
        {
            bot.Log("no Slog about to set on the other: the Slig goes for it itself");
            mSetSlog = 0;
            mSetPhase = 0;
            mLeverFrames = 0;
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    if (mSetSlog != 0 && mSetPhase < 4)
    {
        mSetFrames += 2;
        mLeverFrames -= 1;
        const s32 tx = targetAt ? targetAt->mX : target->mLive ? target->mLiveX : target->CentreX();
        const s32 ty = targetAt ? targetAt->mY : target->mLive ? target->mLiveY : target->mY2;
        const SlogAt* slog = nullptr;
        for (const SlogAt& g : world.mSlogs)
        {
            if (!g.mAsleep && std::abs(g.mY - me.mY) <= 45 && std::abs(g.mX - me.mX) <= 700 && (!slog || std::abs(g.mX - me.mX) < std::abs(slog->mX - me.mX)))
            {
                slog = &g;
            }
        }
        // (none awake, one asleep on his screen, on his floor: called till it wakes, each call 15..22 of the 25 it sleeps
        // through (AO's Slog.cpp, its sleeping brain). Zulag 3's first path, the Slog asleep at 1555.)
        const SlogAt* sleeper = nullptr;
        for (const SlogAt& g : slog ? NoneOf<SlogAt>() : world.mSlogs)
        {
            if (g.mAsleep && std::abs(g.mY - me.mY) <= 45 && nav.CameraOf(g.mX, g.mY - 5) == nav.CameraOf(me.mX, me.mY - 5))
            {
                sleeper = &g;
            }
        }
        if (sleeper && mSetPhase <= 1)
        {
            if (me.mMotion != 0)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            if (mWakeCalls++ % 20 == 0)
            {
                bot.Log("the Slig wakes the Slog asleep at " + std::to_string(sleeper->mX) + ": \"Here boy\"");
                mSetPhase = 1;
                mSetFrames = 0;
                return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        if (mSetPhase == 0)
        {
            const bool seen = slog && nav.CameraOf(slog->mX, slog->mY - 5) == nav.CameraOf(me.mX, me.mY - 5);
            if (seen || mSetFrames > 600)
            {
                bot.Log("the Slig calls the Slog: \"Here boy\"");
                mSetPhase = 1;
                mSetFrames = 0;
                return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        if (mSetPhase == 1)
        {
            const bool there = nav.CameraOf(me.mX, me.mY - 5) == nav.CameraOf(tx, ty - 5);
            const bool facing = slog && slog->mFacesLeft == (tx < slog->mX) && std::abs(slog->mX - me.mX) <= 150;
            if (there && facing && me.mMotion == 0)
            {
                bot.Log("the Slig sets the Slog at " + std::to_string(slog->mX) + " on the one at " + std::to_string(tx) + ": \"Get 'em\"");
                mSetPhase = 2;
                mSetFrames = 0;
                return TaskStep::Do(Prim::Wait(12, Btn::eSpeak3));
            }
            // (there, and the Slog not yet by it facing the other: stood, and called again now and then)
            if (there && mSetFrames > 300)
            {
                mSetFrames = 0;
                return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
            }
            if (there)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
        }
        if (mSetPhase == 2)
        {
            if (mSetFrames > 900)
            {
                bot.Log("the Slog never got the other: once more");
                mSetPhase = 1;
                mSetFrames = 0;
                return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    // (AE: one in front at full size, from a half-scale floor (Domain's take-over to shoot from behind): shot out of the screen
    // (Down + Throw) once it is the nearest thing to the Slig's x and will be when the shot goes off, no Mudokon as near
    // (BehindShotClear), as RaidStep does. Not walked after it: kept up with, the Slig never stood to fire (the Mines' path
    // 10, 2900 frames to and fro over the one of 987..1337). It stands over the place on the other's beat furthest from the
    // Mudokons on its floor, and fires as it comes by. "Use him to shoot the other in the foreground (very carefully, from
    // the right edge of the screen when the target Slig is also on the right)".)
    if (bot.IsAe() && target && !target->mHalf && me.mHalf && mLever == 0 && !mLiftReturning)
    {
        const s32 line = LineAt(nav, me.mX, me.mY, me.mHalf);
        const s32 tx = targetAt ? targetAt->mX : target->mLive ? target->mLiveX : target->CentreX();
        const s32 ty = targetAt ? targetAt->mY : target->mLive ? target->mLiveY : target->mY2;
        // (its beat as seen so far: a cell either side at least)
        if (mLeverShotAt != -1)
        {
            mLeverShotAt = -1;
            mBeatSeenMin = tx;
            mBeatSeenMax = tx;
            bot.Log("the Slig goes over the beat of the one at " + std::to_string(tx) + " in front, to shoot it from behind");
        }
        mBeatSeenMin = std::min(mBeatSeenMin, tx);
        mBeatSeenMax = std::max(mBeatSeenMax, tx);
        const s32 grid = NavGraph::GridStep(me.mHalf);
        s32 standX = me.mX;
        s32 bestClear = -1;
        for (const NavNode& n : line >= 0 ? nav.Nodes() : NoneOf<NavNode>())
        {
            if (n.mLine != line || n.mHalf != me.mHalf || n.mX < mBeatSeenMin - 2 * grid || n.mX > mBeatSeenMax + 2 * grid)
            {
                continue;
            }
            s32 clear = 1 << 20;
            for (const Entity& mud : world.mEntities)
            {
                const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
                const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
                if (mud.mKind == EntityKind::eMudokon && !mud.mGone && !mud.mHalf && std::abs(my - ty) <= 30)
                {
                    clear = std::min(clear, std::abs(mx - n.mX));
                }
            }
            if (clear > bestClear || (clear == bestClear && std::abs(n.mX - me.mX) < std::abs(standX - me.mX)))
            {
                bestClear = clear;
                standX = n.mX;
            }
        }
        const s32 dx = standX - me.mX;
        // (a walking Slig stops a cell or so after the key is let go)
        if (std::abs(dx) > 2 * grid)
        {
            mHasLastTarget = false;
            return TaskStep::Do(Prim::Wait(2, dx < 0 ? Btn::eLeft : Btn::eRight));
        }
        s32 ahead = tx;
        if (mHasLastTarget && std::abs(tx - mLastTargetX) <= 20)
        {
            ahead = tx + ((tx - mLastTargetX) * 10) / 2;
        }
        mLastTargetX = tx;
        mHasLastTarget = true;
        if (targetAt && me.mMotion == 0 && BehindShotClear(world, me, tx, ahead))
        {
            return TaskStep::Do(Prim::Wait(2, Btn::eDown | Btn::eThrow));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    // (shot first: one awake or asleep on its floor, on its screen; not as it rides a lift past it, where letting go of the
    // way it goes stops the lift)
    const bool riding = me.mMotion == 47 || me.mMotion == 48;
    const bool holdFire = mSetSlog != 0 && mSetPhase < 4;
    for (const SligAt& s : riding || holdFire ? NoneOf<SligAt>() : world.mSligs)
    {
        if (!s.mPossessed && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me.mX, me.mY - 5))
        {
            const s32 x = s.mX;
            if (mLeverShotAt != s.mX)
            {
                mLeverShotAt = s.mX;
                // (AO: the look-outs said go on for the same Slig as it walks: begun again at each step of it, it was told "look out"
                // every few frames and never shot. The Rupture Farms return's path 15, Slig#4010 walking off from 5557.)
                if (bot.IsAe() || s.mId == 0 || s.mId != mLookOutSlig)
                {
                    mDuckUntil = 0;
                    mLookOuts = 0;
                    mClearSince = -1;
                    mShotTargetFrame = -1;
                }
                mLookOutSlig = s.mId;
                bot.Log("the Slig shoots the one at " + std::to_string(s.mX) + "," + std::to_string(s.mY) + (s.mAsleep ? " (asleep)" : ""));
            }
            // (AO: from where it is, however far on the screen, facing it: a shot goes 640 (Bullet.cpp). Walked at it from
            // 275 off, it was held at 2413 by the stopper there and never fired: Zulag 2's path 10, the Slig of 2577.)
            if (!bot.IsAe())
            {
                // (saving them: not while it is still coming down onto that one's floor, off a ledge or a hoist: its height is not the
                // floor's yet, the Mudokons of the floor are not in the line as AoMudInLine has it, and the shot takes them. The Rupture
                // Farms return's path 16: Slig#9018 taken over, down off the boom machine's ledge at 3545,1179, fired at Slig#10002
                // asleep at 3412,1276 as it came down, and #10005 at 3464 between was shot four times out of four.)
                if (bot.SavesMudokons() && AoLanding(me, s.mY))
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                // (saving them: not with a Mudokon that is to live in the line of the shot, stood or sat, between it and the
                // Slig it fires at or a cell beyond: turned to face first, then "look out", and fired only after it while they
                // are down (Mudokon::Brain_9_CrouchScrub: eSlig_LookOut -> Motion_55_Duck for 60). The
                // Stock Yards' path 2, Secret Area C: from 5710,795 at the Sligs of 5660 and 5435 with #8011 at 5636 and
                // #8013 at 5512 between, both shot, a11. "If a Mudokon is in the line of fire be sure to yell Look Out".)
                // (and from where the target will be when the shot goes off: walking on, it takes it past a Mudokon now behind it)
                const s32 now = static_cast<s32>(bot.Abe().mFrame);
                if (LookOutHeld(me.mMotion, now, mLookOutAt))
                {
                    return TaskStep::Do(Prim::Wait(1, Btn::eSpeak7));
                }
                s32 ahead = x;
                if (mShotTargetFrame >= 0 && now > mShotTargetFrame && now - mShotTargetFrame <= 4)
                {
                    ahead = x + (x - mShotTargetX) * kShotLead / (now - mShotTargetFrame);
                }
                mShotTargetX = x;
                mShotTargetFrame = now;
                const s32 reachX = (ahead - me.mX) * (x - me.mX) > 0 && std::abs(ahead - me.mX) > std::abs(x - me.mX) ? ahead : x;
                if (bot.SavesMudokons() && me.mFacingLeft == (x < me.mX) && AoMudInLine(world, me, reachX + (x < me.mX ? -25 : 25), 0))
                {
                    // (walked on past one stood in the line first, before any "look out": one stood scrubbing ducks only once in a
                    // while (Brain_8_StandScrub). The Rupture Farms return's path 16: the Slig taken over at 1589 at Slig#4004 on
                    // 1289..1439, #4005 stood at 1489 between, never down in 12 look-outs; and path 15's #4005 at 5686.)
                    const s32 standX = mLookOuts == 0 && mWalkPastFrames < 120 ? AoStandPastMud(world, me, x, 0) : me.mX;
                    if (standX != me.mX)
                    {
                        if (mWalkPastFrames++ == 0)
                        {
                            bot.Log("the Slig walks on to " + std::to_string(standX) + ", past the Mudokon stood in the line of its shot");
                        }
                        return TaskStep::Do(Prim::Wait(2, standX < me.mX ? Btn::eLeft : Btn::eRight));
                    }
                    // (fired once they have all been down kClearFrames running, by AO's band from where they and the target are
                    // this frame. Only in the 45 frames after the look-out with AE's band (a ducked one in
                    // it), it never fired: the Rupture Farms return's path 15, #4004 crouched at 5585 down at 303..307 from 60
                    // frames after each look-out, by the Slig at 5635 shooting Slig#4010 at 5560.)
                    const bool clear = AoLevelShotClear(world, me, x, 0, ahead) && AoLineDucking(world, me, x, 0, ahead);
                    mClearSince = clear ? (mClearSince < 0 ? now : mClearSince) : -1;
                    // (and only just after they went down for the last look-out: one down as it is said may be at the end of an
                    // earlier duck, up again some frames on before its own (the Stock Yards' path 2, #8011 down at 781 as it was
                    // said, up at 739 nine frames on, shot), and a duck may be short (kDuckBurst): AoFireOverDuck)
                    if (mLookOuts > 0 && AoFireOverDuck(now, mLookOutAt, mClearSince))
                    {
                        return TaskStep::Do(Fire(world, me));
                    }
                    mFireFrames = 0;
                    if (me.mMotion == 0 && now >= mDuckUntil)
                    {
                        if (++mLookOuts > kLookOutTries)
                        {
                            return TaskStep::Failed("the Mudokons in the line of the Slig's shot don't duck");
                        }
                        std::string inLine;
                        for (const Entity& m : world.mEntities)
                        {
                            if (m.mKind == EntityKind::eMudokon && m.mLive && !m.mGone && m.mHalf == me.mHalf && std::abs(m.mLiveY - me.mY) <= 45)
                            {
                                inLine += " #" + std::to_string(m.mId) + "@" + std::to_string(m.mLiveX) + " top " + std::to_string(m.mLiveTop);
                            }
                        }
                        bot.Log("the Slig says \"look out\" to the Mudokons in the line of its shot at " + std::to_string(x) + " (from " + std::to_string(me.mX) + ":" + inLine + ")");
                        mDuckUntil = now + kLookOutWait;
                        mLookOutAt = now;
                        return TaskStep::Do(Prim::Wait(2, Btn::eSpeak7));
                    }
                    return TaskStep::Do(Prim::Wait(1));
                }
                mClearSince = -1;
                return TaskStep::Do(TurnOrShoot(world, me, x < me.mX));
            }
            return TaskStep::Do(Prim::Wait(2, AsSlig(me, &x)));
        }
    }
    // (AO: and the Slogs awake on its floor and screen, which come at it: the Rupture Farms return's path 18, "Go to the
    // right and slaughter all the Slogs as they charge out of their kennel. Pull the lever")
    for (const SlogAt& g : riding || holdFire || nav.Input().mIsAe ? NoneOf<SlogAt>() : world.mSlogs)
    {
        if (!g.mAsleep && std::abs(g.mY - me.mY) <= 45 && std::abs(g.mX - me.mX) <= 320 && nav.CameraOf(g.mX, g.mY - 5) == nav.CameraOf(me.mX, me.mY - 5))
        {
            const s32 x = g.mX;
            if (mLeverShotAt != g.mX)
            {
                mLeverShotAt = g.mX;
                bot.Log("the Slig shoots the Slog at " + std::to_string(g.mX) + "," + std::to_string(g.mY));
            }
            // (stood and fired as it comes: walked at, the Slig goes on into it)
            return TaskStep::Do(TurnOrShoot(world, me, x < me.mX));
        }
    }
    // (a lift ride under way: the way held till it is at the stop it is for, Slig::Motion_48_LiftDown)
    if (mLiftHold != 0)
    {
        if (std::abs(me.mY - mLiftTargetY) <= 2 || ++mLiftHoldFrames > 600)
        {
            mLiftHold = 0;
        }
        else
        {
            return TaskStep::Do(Prim::Wait(2, mLiftHold > 0 ? Btn::eDown : Btn::eUp));
        }
    }
    bool faceLeft = false;
    const s32 at = nav.NodeAt(me.mX, me.mY, me.mHalf, 30);
    s32 use = lever ? Domain::UseNode(nav, *lever, &faceLeft) : -1;
    // (AO: from the side of it it can get to, not through an electric wall that is on: Domain's take-over with a lever)
    if (lever && !bot.IsAe() && at >= 0)
    {
        bool sideLeft = false;
        const s32 side = Domain::SligUseNode(nav, world, *lever, at, 0, true, &sideLeft);
        if (side >= 0)
        {
            use = side;
            faceLeft = sideLeft;
        }
    }
    // (AO, rule 19: a lever that lets Slogs out, of a kennel on one side of it only on its floor: pulled from the end of it from which the Slig faces
    // them, not from whichever end it stands at. The Scrabanian Temple's path 3, taken over at 414 (the left end) it turned right and pulled with its back
    // to the kennel at 335, the first Slog out at pull + 13 and on it at pull + 30; from 440, facing left, all twelve were shot at 339..368.)
    s32 kennelSide = 0;
    if (lever && !bot.IsAe() && at >= 0 && !mAllOfFloor)
    {
        kennelSide = ClearSligTask::KennelSide(world, *lever);
        if (kennelSide != 0)
        {
            // the cell of its floor within the lever's box that is furthest on the side away from the kennel
            const s32 best = ClearSligTask::KennelStand(nav, *lever, at, me.mHalf, kennelSide, [&](s32 cell)
                                                       {
                                                           std::vector<s32> toCell;
                                                           return cell == at || nav.FindPath(at, cell, Domain::SligWaysPastWalls(nav, world, true, 0), toCell);
                                                       });
            if (best >= 0)
            {
                use = best;
                faceLeft = kennelSide < 0;
            }
            else
            {
                kennelSide = 0;
            }
        }
    }
    // (to shoot: to a cell level with it on its screen, which the shot above is fired from once it is there)
    if (mLiftReturning && at >= 0)
    {
        use = mLiftBack;
        faceLeft = me.mFacingLeft;
    }
    // (AO: into the kennels' zone, WalkInto: there, on as an ambush, which holds facing the kennels and shoots what they let out)
    else if (mZoneCell != 0 && at >= 0)
    {
        use = mZoneCell - 1;
        const NavNode& in = nav.Nodes()[static_cast<std::size_t>(use)];
        if (at == use || (std::abs(me.mX - in.mX) <= NavGraph::GridStep(me.mHalf) / 2 && std::abs(me.mY - in.mY) <= 12) || mLeverFrames > 3000)
        {
            bot.Log(std::string("the Slig ") + (mLeverFrames > 3000 ? "can't get into" : "is in") + " the zone at " + std::to_string(in.mX) + "," + std::to_string(in.mY) + ": on as an ambush");
            mZoneCell = 0;
            return TaskStep::Do(Prim::Wait(2));
        }
        faceLeft = me.mFacingLeft;
    }
    else if (!lever && target && at >= 0)
    {
        const s32 tx = targetAt ? targetAt->mX : target->mLive ? target->mLiveX : target->CentreX();
        const s32 ty = targetAt ? targetAt->mY : target->mLive ? target->mLiveY : target->mY2;
        const s32 tcam = nav.CameraOf(tx, ty - 5);
        std::vector<s32> toIt;
        if (nav.FindPath(at, [&nav, tx, ty, tcam](s32 x)
                         { const NavNode& c = nav.Nodes()[x];
                           return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam; },
                         Domain::SligWays(nav, world, true), toIt))
        {
            use = toIt.empty() ? at : nav.Edges()[toIt.back()].mTo;
            faceLeft = tx < nav.Nodes()[use].mX;
            mNoWayOn = 0;
        }
        // (AO, saving them: no way on to the one it was to shoot, as the lifts stand now: not stood there for it till the time is
        // up. The Rupture Farms return's path 7: Slig#3003, Lever#3011 pulled, stood at 2338,314 with Slig#8003 four floors down,
        // "2000 frames with nothing new", a22.)
        else if (!bot.IsAe() && bot.SavesMudokons() && !targetAt && NoWayOnIsTheEnd(mNoWayOn += 2))
        {
            bot.Log("the Slig has no way on to Slig#" + std::to_string(target->mId) + " from " + std::to_string(me.mX) + "," + std::to_string(me.mY));
            mLeverFrames = 3001;
            mNoWayOn = 0;
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    // (and before the lever, to the floor of another Slig it can get to near it, to shoot it there: one asleep by the way
    // wakes as it goes by, and shoots. Scrabania's path 7: "go to the right and kill the sleeping Slig. Take the elevator
    // down".)
    // (not with a Slig to shoot instead of a lever: that one is what it goes to. The Rupture Farms return's path 4, on its
    // way to the Slig of 2651 across the claw's gap, the one walked to and fro by the lift of 1439,675 for 3000 frames for
    // those on the floor under it.)
    for (const SligAt& s : at >= 0 && use >= 0 && (lever || bot.IsAe()) ? world.mSligs : NoneOf<SligAt>())
    {
        if (s.mPossessed || s.mHalf != me.mHalf || std::abs(s.mY - me.mY) <= 45 || std::abs(s.mX - me.mX) > 640)
        {
            continue;
        }
        const s32 near = nav.NodeAt(s.mX, s.mY, s.mHalf, 30);
        if (near < 0)
        {
            continue;
        }
        const s32 line = nav.Nodes()[near].mLine;
        const s32 sx = s.mX;
        std::vector<s32> toIt;
        if (nav.FindPath(at, [&nav, line, sx](s32 n)
                         { return nav.Nodes()[n].mLine == line && std::abs(nav.Nodes()[n].mX - sx) <= 150; },
                         Domain::SligWays(nav, world, true), toIt) &&
            !toIt.empty())
        {
            use = nav.Edges()[toIt.back()].mTo;
            faceLeft = sx < nav.Nodes()[use].mX;
            break;
        }
    }
    if (use < 0 || at < 0)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    // (in reach of the lever where it stands already: within its rectangle and a cell of its side it faces, AO's
    // Slig::Brain_Possessed's action, which pulls it from there; the Scrabanian Temple's path 3, the lever of 4009 at
    // 409, the half-scale Slig at 424..427 walked to and fro for 414 and never stood within half a cell of it)
    // (not with Slog kennels either side of it: from the side that leaves their Slogs as far to run as can be, walked to, see
    // Domain::KennelsAround)
    s32 kennelsMid = 0;
    const bool kennelsAround = lever && !bot.IsAe() && Domain::KennelsAround(world, *lever, &kennelsMid);
    if (lever && !bot.IsAe() && me.mX >= lever->mX1 && me.mX <= lever->mX2 && me.mY >= lever->mY1 - 12 && me.mY <= lever->mY2 + 12 && (!kennelsAround || at == use))
    {
        const s32 grid = NavGraph::GridStep(me.mHalf);
        const bool fromLeft = me.mX - lever->mX1 < grid;
        const bool fromRight = lever->mX2 - me.mX < grid;
        if ((fromLeft || fromRight) && (kennelSide == 0 || (kennelSide < 0 ? fromRight : fromLeft)))
        {
            const bool face = !fromLeft;
            if (me.mFacingLeft != face)
            {
                return TaskStep::Do(!bot.IsAe() && me.mMotion != 0 ? Prim::Wait(1) : Prim::Wait(bot.IsAe() ? 4 : 2, face ? Btn::eLeft : Btn::eRight));
            }
            // (pressed afresh, let go between: see below)
            mLeverStepWait = !mLeverStepWait;
            return TaskStep::Do(Prim::Wait(4, mLeverStepWait ? Btn::eAction : 0));
        }
    }
    const NavNode& goal = nav.Nodes()[use];
    // (within half a cell: a Slig walks in steps of about that, Slig::Motion_2_Walking)
    const s32 half = NavGraph::GridStep(me.mHalf) / 2;
    if (at == use || (std::abs(me.mX - goal.mX) <= half && std::abs(me.mY - goal.mY) <= 12))
    {
        // (facing it: the turn first; then the lever pulled, or the Slig to shoot waited for to be level with it)
        // (AO: the turn pressed only while it stands, see TurnOrShoot: held on to the turn's end it was a step, and at the
        // lever of 113 in the Rupture Farms return's path 11 it went to and fro between 1439 and 1464 for 7000 frames)
        if (me.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(!bot.IsAe() && me.mMotion != 0 ? Prim::Wait(1) : Prim::Wait(bot.IsAe() ? 4 : 2, faceLeft ? Btn::eLeft : Btn::eRight));
        }
        // (pressed afresh, and let go between: a press held on from the walk in is never a new one, which the Slig's
        // lever pull wants (Input().IsAnyPressed). The Rupture Farms return's path 18: held at 8732 by the lever of 8718
        // for 4000 frames.)
        if (bot.IsAe())
        {
            return TaskStep::Do(Prim::Wait(4, lever ? Btn::eAction : 0));
        }
        mLeverStepWait = !mLeverStepWait;
        return TaskStep::Do(Prim::Wait(4, lever && mLeverStepWait ? Btn::eAction : 0));
    }
    std::vector<s32> way;
    if (!nav.FindPath(at, use, Domain::SligWaysPastWalls(nav, world, true, 0), way) || way.empty())
    {
        return TaskStep::Do(Prim::Wait(4));
    }
    // (a walk to a cell it is within half a cell of is done: on with what follows)
    std::size_t first = 0;
    while (first + 1 < way.size() && nav.Edges()[way[first]].mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[nav.Edges()[way[first]].mTo].mX - me.mX) <= half &&
           std::abs(nav.Nodes()[nav.Edges()[way[first]].mTo].mY - me.mY) <= 12)
    {
        first++;
    }
    const NavEdge& e = nav.Edges()[way[first]];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (mLeverFrames % 200 == 0)
    {
        bot.Log("the Slig at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": " + EdgeKindName(e.mKind) + " to " + std::to_string(to.mX) + "," + std::to_string(to.mY) + " on the way to the lever");
    }
    if (e.mKind == EdgeKind::eLift)
    {
        // (on the lift: within half a cell of its middle, where a press works it, Slig::OperateLift; up or down held then
        // till it is there. Short of that, a step at a time towards the middle.)
        const s32 stop = nav.Nodes()[e.mFrom].mLiftStop;
        const s32 middle = stop >= 0 ? (nav.Input().mFeatures[static_cast<std::size_t>(stop)].mX1 + nav.Input().mFeatures[static_cast<std::size_t>(stop)].mX2) / 2 : nav.Nodes()[e.mFrom].mX;
        if (std::abs(me.mX - middle) * 2 >= NavGraph::GridStep(me.mHalf) - 2 && me.mMotion != 47 && me.mMotion != 48)
        {
            mLeverStepWait = !mLeverStepWait;
            return TaskStep::Do(mLeverStepWait ? Prim::Wait(1, me.mX > middle ? Btn::eLeft : Btn::eRight) : Prim::Wait(10));
        }
        // (AO: the first lift it rides away from his level, to be brought back for him: above)
        if (!bot.IsAe() && !lever && !mLiftReturning && mLiftBack < 0 && std::abs(bot.Abe().mY - nav.Nodes()[e.mFrom].mY) <= 30)
        {
            mLiftBack = e.mFrom;
        }
        mLiftHold = to.mY > me.mY ? 1 : -1;
        mLiftTargetY = to.mY;
        mLiftHoldFrames = 0;
        return TaskStep::Do(Prim::Wait(2, to.mY < me.mY ? Btn::eUp : Btn::eDown));
    }
    // (along, or off the end: the way it goes, at a walk; at the cell itself, a step)
    s32 x = to.mX;
    for (std::size_t k = first + 1; e.mKind == EdgeKind::eWalk && k < way.size() && nav.Edges()[way[k]].mKind == EdgeKind::eWalk && nav.Edges()[way[k]].mLeft == e.mLeft; k++)
    {
        x = nav.Nodes()[nav.Edges()[way[k]].mTo].mX;
    }
    // (AO, saving them: a hoist down at a ledge's end is walked off that end, held till it is down on the floor below,
    // where the next edge begins: Domain::SligWays. The Stock Yards' path 2: off 5649,317 to the left, "fall off the ledge
    // to the right then again to the left")
    const bool hoistOff = !bot.IsAe() && nav.Input().mSaves && e.mKind == EdgeKind::eHoistDown;
    const bool left = hoistOff ? NavGraph::FloorEndsBy(nav, e.mFrom) < 0 : e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall ? e.mLeft : x < me.mX;
    if (hoistOff && mLeverShotAt != -200000 - nav.Nodes()[e.mFrom].mX)
    {
        mLeverShotAt = -200000 - nav.Nodes()[e.mFrom].mX;
        bot.Log("the Slig walks off the ledge's end at " + std::to_string(nav.Nodes()[e.mFrom].mX) + " where he would hoist down");
    }
    if (e.mKind == EdgeKind::eWalk && std::abs(x - me.mX) <= half)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    // (onto a lift's platform a step at a time: walked, it goes on off the far side of it; and the last two cells to where
    // it is going the same, a walk going past them)
    // (AO, into the kennels' zone: a step at a time over the last cells before a screen's edge it goes over into the cell it is to stand in: stepped
    // over, it stands on the first cell of the next screen, MapFollowMe in the same frame; walked on over and let go of after, it walks on 50 px more
    // to the worst cell of that floor. The Scrabanian Temple's path 1: the Slig stood on 615 by a single step, a walk would have it at 590.)
    bool crossing = false;
    for (std::size_t k = first; mZoneCell != 0 && use == mZoneCell - 1 && k < way.size(); k++)
    {
        crossing = crossing || std::abs(nav.Nodes()[nav.Edges()[way[k]].mTo].mX - nav.Nodes()[nav.Edges()[way[k]].mFrom].mX) > 3 * NavGraph::GridStep(me.mHalf);
    }
    const bool stepped = e.mKind == EdgeKind::eWalk && crossing && way.size() - first <= 5;
    const bool last = e.mKind == EdgeKind::eWalk && ((nav.Nodes()[use].mLine == nav.Nodes()[at].mLine && std::abs(nav.Nodes()[use].mX - me.mX) <= 2 * NavGraph::GridStep(me.mHalf)) || stepped);
    // (AO: under a meat saw (a sweep, GameView) only when it won't come down while it is there: stopped short of it until
    // then. It grinds what has its middle within its box, MeatSaw::GrindUpObjects; a Slig walks some 2.8 a frame. The
    // Rupture Farms return's path 18, the saws of 6471 and 6673 on the way to the lever of 8755: the Slig ground up.)
    for (const SweepAt& saw : e.mKind == EdgeKind::eWalk && !nav.Input().mIsAe ? world.mSweeps : NoneOf<SweepAt>())
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        saw.At(0, x1, y1, x2, y2);
        // (and from far enough off for a walking Slig to stop short of it: it stops only at frame 11 of its walk,
        // Slig::Motion_2_Walking, up to 18 frames on, and then its WalkToStand, some 60 on at 2.8 a frame; and walking, it is
        // under the saw only once its middle is, MeatSaw::GrindUpObjects. The Rupture Farms return's path 18 from the Stock
        // Yards (z1/syrt.trace f=12039..12054): let go of at 6625, 38 short of the saw of 6667, it walked on for 14 frames
        // to 6664, taken there for under it (its box give or take 4) it was walked on, and ground up.)
        const s32 edge = me.mMotion == 2 ? 0 : 4;
        if (!saw.mVertical || saw.mHalf != me.mHalf || std::abs(y2 - me.mY) > 120 || (me.mX >= x1 - edge && me.mX <= x2 + edge))
        {
            continue;
        }
        const s32 near = left ? me.mX - (x2 + 4) : (x1 - 4) - me.mX;
        const s32 far = left ? me.mX - (x1 - 4) : (x2 + 4) - me.mX;
        if (near < -4 || near > 100)
        {
            continue;
        }
        const s32 kWalk = 28;
        // (with a few frames to spare either side, 2 before and 6 after (its StandToWalk is slower), and no more: the saw of
        // 6673 is out of the way 25 frames in its 40 (down at 8 a frame 65 deep, 22 frames up, path.json), and the Slig
        // takes some 20 by the margins of its box; with 6 before and 10 after it never once had a time to go, and waited
        // at 6609 till the lever's 3000 frames were up)
        const s32 t1 = std::max(0, near) * 10 / kWalk;
        const s32 t2 = far * 10 / kWalk + 6;
        if (saw.Hits(std::max(0, t1 - 2), t2, x1, me.mY - 55, x2, me.mY))
        {
            if (mLeverShotAt != -saw.mX1)
            {
                mLeverShotAt = -saw.mX1;
                bot.Log("the Slig waits for the saw at " + std::to_string(saw.mX1) + " to be up");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    // (AO: a Slog kennel on its floor ahead, not yet spent: up to it a step at a time, stopped and facing it as soon as its
    // switch is on, and held there while it lets them out, shot as they come (the Slogs shot first, above). Walked on in, a
    // walking Slig can't shoot until it has stopped, and the first was on it in 12 frames. The Rupture Farms return's path
    // 18, the kennel of 7768 its invisible switch of 7508..7740 sets going: "slaughter all the Slogs as they charge out of
    // their kennel. Pull the lever".)
    for (std::size_t i = 0; e.mKind == EdgeKind::eWalk && !nav.Input().mIsAe && i < world.mSlogSpawners.size(); i++)
    {
        const std::array<s32, 4>& sp = world.mSlogSpawners[i];
        const bool spent = i < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[i];
        const s32 dx = sp[0] - me.mX;
        if (spent || std::abs(sp[1] - me.mY) > 30 || std::abs(dx) > 300 || (dx < 0) != left)
        {
            continue;
        }
        // (not one that lets out nothing for a long while with none of its Slogs about: AO's SlogSpawner lets one out only
        // while there are fewer Slogs in the game than it lets out at a time, the ones asleep on other screens counted. The
        // Rupture Farms return's path 8, the kennel of 2390 whose switch 83 lets out one, one at a time: with the Slogs asleep
        // at 1405 and 2428 it never did, and the Slig held facing it for 20,000 frames.)
        bool about = false;
        for (const SlogAt& slog : world.mSlogs)
        {
            about = about || (!slog.mAsleep && std::abs(slog.mY - sp[1]) <= 40 && std::abs(slog.mX - sp[0]) <= 600);
        }
        mKennelIdle = about ? 0 : mKennelIdle + 1;
        if (world.Switch(sp[2], true) != 0 && mKennelIdle > 150)
        {
            if (mLeverShotAt != -100000 - sp[0])
            {
                mLeverShotAt = -100000 - sp[0];
                bot.Log("the Slog kennel at " + std::to_string(sp[0]) + " has let none out for a while: on past it");
            }
            continue;
        }
        if (world.Switch(sp[2], true) != 0)
        {
            mLeverFrames -= 2;
            if (mLeverShotAt != -1 - sp[0])
            {
                mLeverShotAt = -1 - sp[0];
                bot.Log("the Slig holds facing the Slog kennel at " + std::to_string(sp[0]) + " while it lets them out");
            }
            return TaskStep::Do(me.mFacingLeft == left ? Prim::Wait(4) : me.mMotion != 0 ? Prim::Wait(1) : Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
        }
        mLeverStepWait = !mLeverStepWait;
        return TaskStep::Do(mLeverStepWait ? Prim::Wait(1, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(10));
    }
    if (e.mKind == EdgeKind::eWalk && stepped)
    {
        // (a tap only while it stands: pressed in the middle of a step it is a walk)
        return TaskStep::Do(me.mMotion == 0 ? Prim::Wait(1, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(1));
    }
    if (e.mKind == EdgeKind::eWalk && (to.mLiftStop >= 0 || last))
    {
        mLeverStepWait = !mLeverStepWait;
        return TaskStep::Do(mLeverStepWait ? Prim::Wait(1, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(10));
    }
    // (AO, saving them: a ledge's end it is to be run off, a mine where it would come down at a walk (Domain::SligOffLedgeEnd):
    // run there along the floor up to it and off it)
    bool runOff = false;
    if (!bot.IsAe() && nav.Input().mSaves)
    {
        std::size_t k = first;
        while (k < way.size() && nav.Edges()[way[k]].mKind == EdgeKind::eWalk && nav.Edges()[way[k]].mLeft == left)
        {
            k++;
        }
        runOff = k < way.size() && nav.Edges()[way[k]].mKind == EdgeKind::eHoistDown && (NavGraph::FloorEndsBy(nav, nav.Edges()[way[k]].mFrom) < 0) == left &&
                 Domain::SligOffLedgeEnd(nav, world, nav.Edges()[way[k]]) == 1;
    }
    if (runOff && mLeverShotAt != -300000 - me.mX / 25)
    {
        mLeverShotAt = -300000 - me.mX / 25;
        bot.Log("the Slig runs off the ledge's end: a mine where it would come down at a walk");
    }
    return TaskStep::Do(Prim::Wait(2, static_cast<u32>(left ? Btn::eLeft : Btn::eRight) | (runOff ? static_cast<u32>(Btn::eRun) : 0u)));
}

} // namespace Bot
