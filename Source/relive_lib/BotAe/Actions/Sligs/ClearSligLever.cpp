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

namespace BotAe {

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

} // namespace BotAe
