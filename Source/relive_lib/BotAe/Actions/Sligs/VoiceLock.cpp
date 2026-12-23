#include <cmath>
#include "../TaskBase.hpp"
#include "FlierBomb.hpp"
#include "VoiceLock.hpp"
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

VoiceLockTask::~VoiceLockTask() = default;

// The Slig the Glukkon has along, by GlukkonOrders::mFollowX where that is known (within 60 of it, and the nearest one of its
// screen, as "Hey" is heard by that one alone; null otherwise), else GlukkonsSlig
const SligAt* VoiceLockTask::OrderedSlig(const NavGraph& nav, const World& world, const GlukkonAt& me, const GlukkonOrders& orders)
{
    const SligAt* nearest = GlukkonsSlig(nav, world, me);
    if (orders.mFollowX < 0 || !nearest)
    {
        return nearest;
    }
    return std::abs(nearest->mX - orders.mFollowX) <= 60 ? nearest : nullptr;
}

// A Mudokon in the line of the shots of a Slig at x1 at one at x2 on that floor: a shot takes the first thing it meets
static bool MudInLine(const World& world, s32 x1, s32 x2, s32 y, bool half)
{
    for (const Entity& mud : world.mEntities)
    {
        const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
        const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
        if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mHalf == half && std::abs(my - y) <= 30 && mx >= std::min(x1, x2) - 40 && mx <= std::max(x1, x2) + 40)
        {
            return true;
        }
    }
    return false;
}

// AE, saving them: a Mudokon on the floor of y ahead of x by more than slack the way dir, on the screen cam. A shot takes the
// first thing it meets ahead on the screen shown (Bullet::ShootObject), and "Kill 'em" is 25 frames of shots: with the one it
// was for dead, the next goes on to what is behind it. Zulag 14's floor 1400: told from 787 with the Sligs at 859 and 912 walking
// its way, the shots killed both and then Mudokon#14001 scrubbing at 912 (b20/d19). The shots are at the height of a scrubbing
// Mudokon's head (its box from 1365, one ducked from 1386): one between the two shot at 870 and 1012 lived (c48), by luck.
static bool MudAhead(const NavGraph& nav, const World& world, s32 x, s32 dir, s32 slack, s32 y, bool half, s32 cam)
{
    for (const Entity& mud : world.mEntities)
    {
        const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
        const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
        if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mHalf == half && std::abs(my - y) <= 30 && (mx - x) * dir > slack && nav.CameraOf(mx, my - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

// A Slog awake on the Glukkon's floor near it: it has a Slig shoot it ("Kill 'em": Slig.cpp, 25 frames of
// shooting the way the Slig faces, which is at the Glukkon it follows and so at what comes at it from beyond).
// Nothing else is done while one is about. False when there is none. (Bonewerkz' Executive Office: "and 'Kill
// 'em', meaning the Slog".)
// spawnX: where more Slogs come from one after another (a spawner whose lever has been pulled), or 0. With that
// the order is given over and over, Slog in sight or not: by the time one is seen it is too late. (Measured: a
// Slog is on the Glukkon 33 frames after it appears 250 px off, the shots come 15 after the order and the Slig
// takes the next order 30 after its last shot.)
const SligAt* VoiceLockTask::SligToShoot(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt* with, const SligAt* only)
{
    const SligAt* found = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (with && &s != with && (!only || &s == only) && !s.mPossessed && !s.mAsleep && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 20 &&
            nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me.mX, me.mY - 5) && Domain::FloorOpen(nav.Input(), world, s.mX, me.mX, me.mY + 4, me.mHalf) && std::abs(s.mX - with->mX) > 30)
        {
            found = &s;
        }
    }
    return found;
}

bool VoiceLockTask::Zulag14Stands(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt& with, s32 way)
{
    const s32 camW = nav.Input().mCamW;
    const s32 cam = nav.CameraOf(me.mX, me.mY - 5);
    // Itself far enough onto the screen for its Slig, which comes up to it, to have the room behind it, and a Mudokon ahead
    // of it there. (By where its Slig is, that was never so: it is up to 60 back as it walks, p4/runs/r3_s3.)
    const s32 room = way > 0 ? me.mX - (me.mX / camW) * camW : (me.mX / camW + 1) * camW - me.mX;
    if (room < kZulag14Room + 20 || nav.CameraOf(with.mX, with.mY - 5) != cam || !MudAhead(nav, world, me.mX, way, 30, me.mY, me.mHalf, cam))
    {
        return false;
    }
    // None behind it there
    if (MudAhead(nav, world, std::min(me.mX * way, with.mX * way) * way, -way, -20, me.mY, me.mHalf, cam))
    {
        return false;
    }
    // Sligs of its floor about
    for (const SligAt& s : world.mSligs)
    {
        if (&s != &with && !s.mPossessed && !s.mAsleep && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 20 && std::abs(s.mX - me.mX) <= 600)
        {
            return true;
        }
    }
    return false;
}

bool VoiceLockTask::Zulag14HoldsFire(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt& with, s32 way)
{
    const s32 camW = nav.Input().mCamW;
    const s32 cam = nav.CameraOf(me.mX, me.mY - 5);
    const s32 room = way > 0 ? with.mX - (with.mX / camW) * camW : (with.mX / camW + 1) * camW - with.mX;
    return room < kZulag14Room && nav.CameraOf(with.mX, with.mY - 5) == cam && MudAhead(nav, world, me.mX, way, 40, me.mY, me.mHalf, cam);
}

bool VoiceLockTask::Zulag14SligByMudokon(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt& with)
{
    const s32 cam = nav.CameraOf(me.mX, me.mY - 5);
    for (const SligAt& s : world.mSligs)
    {
        if (&s == &with || s.mPossessed || s.mAsleep || s.mHalf != me.mHalf || std::abs(s.mY - me.mY) > 20 || nav.CameraOf(s.mX, s.mY - 5) != cam)
        {
            continue;
        }
        for (const Entity& mud : world.mEntities)
        {
            const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
            const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mHalf == me.mHalf && std::abs(my - me.mY) <= 30 && std::abs(mx - s.mX) <= kZulag14SligByMud)
            {
                return true;
            }
        }
    }
    return false;
}

// The trap door a voice lock opens on its Glukkon's floor, with an awake Slig of that floor and screen across it from
// the lock's box: that Slig is called over it once it is open, and falls through. (Zulag 9's second executive office:
// "Tell the Glukkon Voice Lock to "Do it" to drop the trapdoor, then tell the Slig to "C'mere" and fall through it.")
// Gives the door, and the side of it (-1 left, 1 right) the Glukkon stands on.
static const NavFeature* LureDoor(const NavGraph& nav, const World& world, const Entity& lock, const GlukkonAt& me, s32& side)
{
    for (const NavFeature& door : nav.Input().mFeatures)
    {
        if (door.mKind != FeatureKind::eTrapDoor || door.mSwitch != lock.mSwitch || door.mHalf != me.mHalf || std::abs(door.mY1 - me.mY) > 30 || door.mX2 < lock.mX1 || door.mX1 > lock.mX2)
        {
            continue;
        }
        for (const SligAt& slig : world.mSligs)
        {
            // (on its screen or walking its beat just off it: called once it is back)
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != me.mHalf || std::abs(slig.mY - me.mY) > 30 || std::abs(slig.mX - (door.mX1 + door.mX2) / 2) > 450)
            {
                continue;
            }
            // (the box has room beside the door on the side away from the Slig)
            side = slig.mX > door.mX2 ? -1 : slig.mX < door.mX1 ? 1 : 0;
            const s32 room = side < 0 ? door.mX1 - lock.mX1 : lock.mX2 - door.mX2;
            if (side != 0 && room >= 20)
            {
                return &door;
            }
        }
    }
    return nullptr;
}

TaskStep VoiceLockTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const Entity* lock = world.Find(mLock);
    if (!lock)
    {
        return TaskStep::Failed("no such entity");
    }
    if (!mWasKnown)
    {
        mWasKnown = true;
        mWas = world.Switch(lock->mSwitch) != 0;
    }
    const GlukkonAt* me = nullptr;
    const GlukkonAt* any = nullptr;
    for (const GlukkonAt& g : world.mGlukkons)
    {
        me = g.mPossessed ? &g : me;
        any = &g;
    }
    // (a mine it is walked onto: its end is no death of his)
    if (me && lock->mKind == EntityKind::eMine)
    {
        bot.LetGlukkonGo();
    }
    if ((world.Switch(lock->mSwitch) != 0) != mWas)
    {
        // (a teleporter that it stands in takes it away as its switch changes: done once it is where that goes,
        // or after a while)
        bool leaves = false;
        for (const Entity& tele : world.mEntities)
        {
            leaves = leaves || (tele.mKind == EntityKind::eTeleporter && tele.mSwitch == lock->mSwitch && tele.mX1 <= lock->mX2 && tele.mX2 >= lock->mX1 && std::abs(tele.mY2 - lock->mY2) <= 30);
        }
        const bool there = me && (me->mX < lock->mX1 - 50 || me->mX > lock->mX2 + 50 || std::abs(me->mY - lock->mY2) > 60) && me->mMotion == 0;
        if (leaves && !there && (mLeft += 4) < 600)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        // (the door it opened between it and a Slig: "Hey", then "Come here" until the Slig is down through it)
        s32 side = 0;
        if (me && mLure < 900 && world.Switch(lock->mSwitch) != 0 && LureDoor(bot.Nav(), world, *lock, *me, side))
        {
            mLure += 3;
            // (turned to it, by a tap: a Slig only listens to a Glukkon that faces it, Slig::NearOrFacingActiveChar.
            // Held, the turn goes on into a step.)
            if (me->mMotion != 0)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            if (me->mFacingLeft != (side > 0))
            {
                return TaskStep::Do(Prim::Wait(1, side > 0 ? Btn::eLeft : Btn::eRight));
            }
            // (heard on the screen only)
            bool onScreen = false;
            for (const SligAt& slig : world.mSligs)
            {
                onScreen = onScreen || (!slig.mPossessed && !slig.mAsleep && std::abs(slig.mY - me->mY) <= 30 && bot.Nav().CameraOf(slig.mX, slig.mY - 5) == bot.Nav().CameraOf(me->mX, me->mY - 5));
            }
            if (!onScreen)
            {
                return TaskStep::Do(Prim::Wait(3));
            }
            if (mLure % 90 == 3)
            {
                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": \"Come here\" to the Slig across the open trap door");
                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
            }
            if (mLure % 90 == 45)
            {
                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
            }
            return TaskStep::Do(Prim::Wait(3));
        }
        return TaskStep::Done();
    }
    if (me)
    {
        // (AE, saving them, the Brewery's path 15: not while it is still to clear the floor of 460 (below), whose way left goes
        // through the box: walked through it after the first Slig was shot, it said "Do it" there with three left, s27 build 18)
        const bool floorFirst = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Nav().Input().mPath == 15 && !me->mHalf && std::abs(me->mY - 460) <= 20 && mFloorPhase < 3;
        const bool inBox = !floorFirst && me->mX >= lock->mX1 + 3 && me->mX <= lock->mX2 - 3 && me->mY >= lock->mY1 && me->mY <= lock->mY2 + 4;
        // (with a Slig across the door the lock opens: off the door first, on the box's side away from the Slig)
        s32 side = 0;
        const NavFeature* lure = inBox && me->mMotion == 0 ? LureDoor(bot.Nav(), world, *lock, *me, side) : nullptr;
        // (a cell back from it where the box has room: a step too many in the turn to the Slig is not into the hole)
        const s32 back = lure && (side < 0 ? lure->mX1 - lock->mX1 : lock->mX2 - lure->mX2) >= 45 ? 30 : 8;
        if (lure && (side < 0 ? me->mX > lure->mX1 - back : me->mX < lure->mX2 + back) && (mWalked += 2) < 1500)
        {
            mInBox = 0;
            return TaskStep::Do(Prim::Wait(2, side < 0 ? Btn::eLeft : Btn::eRight));
        }
        if (!inBox)
        {
            mInBox = 0;
            if ((mWalked += 2) > 1500)
            {
                return TaskStep::Failed("the Glukkon did not get to the voice lock");
            }
            // The way there, a cell at a time (Domain::GlukkonWay): where it is now, and the cell after
            // (a Slog that comes at it first)
            {
                TaskStep guard;
                if (GlukkonGuard(bot, *me, mOrdersGiven, guard))
                {
                    return guard;
                }
                // (and the Slig it has had along, left behind: Zulag 14's stood on the lift it had worked at 437,1400
                // and the Glukkon went on without it, "Go down and bring the Slig to the right")
                if (mOrdersGiven.mFollow && GlukkonRecall(bot, *me, mOrdersGiven, guard))
                {
                    return guard;
                }
            }
            // Another Slig of its floor ahead, and the one it has along close behind it: that one shoots it, as it
            // would a Slog. They are in Abe's way when he is himself again. ("He can 'Kill 'em' too as long as you're
            // there." FeeCo's Executive Offices: the Slig of the floor under the hand panel, left alive, shot Abe
            // as he came back onto its screen, where it starts with its face to him.)
            // (and no step on in front of it until its last order to shoot has run out: gone on at once, Aslik was
            // shot by it as Phleg had been)
            {
                const s32 now = static_cast<s32>(bot.Abe().mFrame);
                if (mOrdersGiven.mOrderFrame > now)
                {
                    mOrdersGiven.mOrderFrame = -1000;
                }
                if (now - mOrdersGiven.mOrderFrame <= 50)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            if (mOrdersGiven.mFollow && mKills < 900)
            {
                const SligAt* with = VoiceLockTask::OrderedSlig(bot.Nav(), world, *me, mOrdersGiven);
                // (AE, saving them, Zulag 14 (path 4), floor 1400 on the lock's screen: its Slig taken as with it up to 100 back, as
                // it is when it walks: seeds 2 and 3 with the path 2 work, it was 70 back at 1262, where the Glukkon was to stand
                // for the floor's two Sligs (Zulag14Stands), so it walked on to the lock, and they shot Abe on his way to 1500
                // hundreds of times)
                const bool zulag14Lock = with && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Nav().Input().mPath == 4 && std::abs(me->mY - kZulag14FloorY) <= 20 &&
                                         bot.Nav().CameraOf((lock->mX1 + lock->mX2) / 2, me->mY - 5) == bot.Nav().CameraOf(me->mX, me->mY - 5) &&
                                         bot.Nav().CameraOf(with->mX, with->mY - 5) == bot.Nav().CameraOf(me->mX, me->mY - 5);
                if (with && (std::abs(with->mX - me->mX) <= 60 || (zulag14Lock && std::abs(with->mX - me->mX) <= 100)))
                {
                    bool blocked = false;
                    // (AE, saving them, the Brewery: none shot with a Mudokon anywhere ahead of its Slig on the screen, nor waited for
                    // there; "Walk past the Mudokons, then kill the Sligs that walk in here": see below)
                    const bool spare = bot.IsAe() && bot.SavesMudokons() && world.mBrewery;
                    const s32 myCam = bot.Nav().CameraOf(me->mX, me->mY - 5);
                    for (const SligAt& s : world.mSligs)
                    {
                        if (spare && MudAhead(bot.Nav(), world, with->mX, s.mX >= with->mX ? 1 : -1, 5, me->mY, me->mHalf, myCam))
                        {
                            continue;
                        }
                        // (one it would shoot but for a Mudokon in the line: waited for, it walks its beat and comes
                        // in between, and the shot stops at it)
                        // (or off its screen for now, on its floor not far off: it walks back onto it)
                        blocked = blocked || (&s != with && !s.mPossessed && !s.mAsleep && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 20 && std::abs(s.mX - me->mX) <= 600 &&
                                              Domain::FloorOpen(bot.Nav().Input(), world, s.mX, me->mX, me->mY + 4, me->mHalf) && std::abs(s.mX - with->mX) > 30 &&
                                              (MudInLine(world, with->mX, s.mX, me->mY, me->mHalf) || bot.Nav().CameraOf(s.mX, s.mY - 5) != bot.Nav().CameraOf(me->mX, me->mY - 5)));
                    }
                    if (blocked && mClearWaits < 1500)
                    {
                        if (mClearWaits == 0)
                        {
                            bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": a Slig of its floor with a Mudokon in the line of the shots, or off its screen: waits for a clear shot");
                        }
                        mClearWaits += 2;
                        mWalked = std::max(0, mWalked - 2);
                    }
                    // (Zulag 14 (path 4): none shot on the way to where it stands for them, Zulag14HoldsFire. Shot from
                    // 1162 at one at 1125, its Slig stayed there, the Glukkon went on, and the other was left, p4/runs/r2_s1)
                    // Nor on the screen before the lock's while a Mudokon is on it: shot from 892 at one at 812, Mudokon#14001
                    // at 912 died every time, p4/runs/r4_s3. Only floor 1400: not the Glukkon's floor 980, Mudokon#11005's.
                    const bool zulag14Floor = spare && bot.Nav().Input().mPath == 4 && std::abs(me->mY - kZulag14FloorY) <= 20;
                    const bool lockScreen = bot.Nav().CameraOf((lock->mX1 + lock->mX2) / 2, me->mY - 5) == myCam;
                    // (nor while another of the floor's Sligs is by a Mudokon: with one at 1312, by Mudokon#15003 scrubbing
                    // there, one at 1203 was shot from 1237, and #15003 died, every time, p4/runs/r6_s4, as in nec/c56_full)
                    const bool holdFire = zulag14Floor &&
                                          (lockScreen ? Zulag14HoldsFire(bot.Nav(), world, *me, *with, (lock->mX1 + lock->mX2) / 2 >= me->mX ? 1 : -1) ||
                                                            Zulag14SligByMudokon(bot.Nav(), world, *me, *with)
                                                      : MudAhead(bot.Nav(), world, me->mX, 1, -100000, me->mY, me->mHalf, myCam));
                    // (and none with a Mudokon by its Slig, either side: scrubbing at 1312 by the Slig there, shot at one at
                    // 1281, it died, p4/runs/r3_s3)
                    const std::vector<SligAt> none;
                    for (const SligAt& s : holdFire ? none : world.mSligs)
                    {
                        // (not with a Mudokon in the line of its shots: Zulag 14, three shot at 912, 987 and 1312 of
                        // floor 1400, "Walk past the Mudokons, then kill the Sligs that walk in here")
                        if (&s != with && !s.mPossessed && !s.mAsleep && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 20 && bot.Nav().CameraOf(s.mX, s.mY - 5) == bot.Nav().CameraOf(me->mX, me->mY - 5) &&
                            Domain::FloorOpen(bot.Nav().Input(), world, s.mX, me->mX, me->mY + 4, me->mHalf) && std::abs(s.mX - with->mX) > 30 &&
                            (spare ? !MudAhead(bot.Nav(), world, with->mX, s.mX >= with->mX ? 1 : -1, zulag14Floor ? -20 : 5, me->mY, me->mHalf, myCam) : !MudInLine(world, with->mX, s.mX, me->mY, me->mHalf)) &&
                            // (Zulag 14: its Slig standing, not still on the run up to it: told while it ran up from 1125 to
                            // 1237, facing right, it shot that way, and Mudokon#15003 at 1312 died, p4/runs/r8_s4)
                            (!zulag14Floor || with->mMotion == 0))
                        {
                            TaskStep guard;
                            mOrdersGiven.mHey = true;
                            // (Zulag 14 (path 4): that one, the one with no Mudokon ahead, and not the last of the floor's:
                            // shot in its place, Mudokon#15003 behind it died, every time, nec/c56_full f=898,487)
                            const bool zulag14 = spare && bot.Nav().Input().mPath == 4;
                            if (GlukkonGuard(bot, *me, mOrdersGiven, guard, s.mX, zulag14 ? &s : nullptr))
                            {
                                mKills += 2;
                                // (nor is the time it stands while they are shot)
                                mWalked = std::max(0, mWalked - 2);
                                return guard;
                            }
                        }
                    }
                    if (blocked && mClearWaits > 0 && mClearWaits < 1500)
                    {
                        return TaskStep::Do(Prim::Wait(2));
                    }
                    // (AE, saving them, the Brewery: past all the Mudokons of its screen, by 60, on the way to the lock, with Sligs
                    // of its floor still about: it stands there for them to walk in front of its Slig. Walked on, the two of floor
                    // 1400 came on behind it and were left alive, and they shot Abe at 962 on his way to 1500, 40+ deaths, b20 fe2/d1)
                    // (not where it holds its fire, Zulag 14's screen before the lock's: it stood 1,500 frames at 1056, past
                    // the two Mudokons there, for nothing, p4/runs/r5_s3)
                    if (spare && mClearWaits < 1500 && !holdFire)
                    {
                        const s32 way = (lock->mX1 + lock->mX2) / 2 >= me->mX ? 1 : -1;
                        bool sligs = false;
                        for (const SligAt& s : world.mSligs)
                        {
                            sligs = sligs || (&s != with && !s.mPossessed && !s.mAsleep && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 20 && std::abs(s.mX - me->mX) <= 600);
                        }
                        bool passed = false;
                        for (const Entity& mud : world.mEntities)
                        {
                            const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
                            const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
                            passed = passed || (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mHalf == me->mHalf && std::abs(my - me->mY) <= 30 && (me->mX - mx) * way > 0 && bot.Nav().CameraOf(mx, my - 5) == myCam);
                        }
                        if (sligs && passed && !MudAhead(bot.Nav(), world, me->mX, way, -60, me->mY, me->mHalf, myCam) && bot.Nav().CameraOf(me->mX + way * 40, me->mY - 5) == myCam)
                        {
                            if (mStood == 0)
                            {
                                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": past the Mudokons of its screen, Sligs of its floor about: stands for them to walk in front of its Slig");
                            }
                            mStood += 2;
                            mClearWaits += 2;
                            mWalked = std::max(0, mWalked - 2);
                            return TaskStep::Do(Prim::Wait(2));
                        }
                    }
                    // (Zulag 14 (path 4), floor 1400: the Mudokon at 1312 scrubs on the lock's screen, and the floor ends at its
                    // drop to the lock before the Glukkon is 60 past it. It stands short of it instead, with room behind its
                    // Slig on that screen and no Mudokon there, for the two Sligs of the floor to walk in behind it, where they
                    // are shot with no Mudokon in the line (the shots stop at the screen's edge). Walked on, one was left at
                    // 1362 and shot Abe on the floor 97 times (p4/runs/r1_s1); shot towards the Mudokon, it died, nec/c56_full.)
                    if (zulag14Floor && lockScreen && mSligWaits < kZulag14SligWait)
                    {
                        const s32 way = (lock->mX1 + lock->mX2) / 2 >= me->mX ? 1 : -1;
                        // (its Slig stood too near the screen's edge for its shots (Zulag14HoldsFire): on a cell, for it to come
                        // up after it. Seed 1 with the path 2 work: it stood at 1237 with its Slig at 1212, 87 onto the screen,
                        // 4,000 frames with none shot, then walked on to the lock, and Abe was shot on his way to 1500: STUCK.)
                        const s32 camW = bot.Nav().Input().mCamW;
                        const s32 withRoom = way > 0 ? with->mX - (with->mX / camW) * camW : (with->mX / camW + 1) * camW - with->mX;
                        if (mZ14StepFrom < 0 && mSligWaits >= 300 && with->mMotion == 0 && withRoom < kZulag14Room && bot.Nav().CameraOf(with->mX, with->mY - 5) == myCam)
                        {
                            mZ14StepFrom = me->mX;
                            bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": its Slig at " + std::to_string(with->mX) + " too near the screen's edge to shoot: on a cell");
                        }
                        const bool stepping = mZ14StepFrom >= 0 && std::abs(me->mX - mZ14StepFrom) < 25;
                        if (!stepping && Zulag14Stands(bot.Nav(), world, *me, *with, way))
                        {
                            if (mSligWaits == 0)
                            {
                                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": a Mudokon ahead on its screen, room behind its Slig, Sligs of its floor about: stands for them to walk in behind it");
                            }
                            mSligWaits += 2;
                            mWalked = std::max(0, mWalked - 2);
                            return TaskStep::Do(Prim::Wait(2));
                        }
                    }
                }
            }
            std::vector<s32> nodes;
            std::vector<bool> hops;
            std::vector<bool> lifts;
            // (AE, saving them, the Brewery's path 15, Secret 27: the Sligs of the floor of 460 that would see Abe on his way back
            // for the ring shot first, by one the Glukkon has along, and that one run into the gap at the floor's left end:
            // "Get a Slig and have him shoot all the others as you move left. Go to the end and hop over the gap, then make the
            // Slig run and fall into it. Return to the tear extractor machine and talk to the Glukkon Voice Lock". Left alive,
            // they shot him on his way back, or he waited for them for good, s27 builds 7 to 12.)
            s32 floorTo = -1;
            const bool secret27 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Nav().Input().mPath == 15 && !me->mHalf && std::abs(me->mY - 460) <= 20;
            if (secret27 && mFloorPhase < 3)
            {
                mWalked = 0;
                // (20000: at 9000 two of the four were still about, the Glukkon having waited for its own Slig on its beat, s27 build 23)
                if ((mFloorFrames += 2) > 20000)
                {
                    mFloorPhase = 3;
                    bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": the Sligs of its floor not all shot in time: on to the lock");
                }
                // (its Slig: by its id where the game has one for it, else the one nearest where it was last, within 60: the ids of
                // live Sligs were all 0 here, and the one it had along was taken for one to shoot and called again, s27 build 16)
                const SligAt* follower = nullptr;
                const SligAt* other = nullptr;
                for (const SligAt& s : world.mSligs)
                {
                    if (mFloorPhase == 0 || s.mPossessed || s.mHalf || std::abs(s.mY - me->mY) > 20)
                    {
                        continue;
                    }
                    const bool byId = mFloorSlig != 0 && s.mId == mFloorSlig;
                    const bool byPlace = mFloorSlig == 0 && std::abs(s.mX - mFloorSligX) <= 60 && (!follower || std::abs(s.mX - mFloorSligX) < std::abs(follower->mX - mFloorSligX));
                    if (byId || byPlace)
                    {
                        follower = &s;
                    }
                }
                if (follower)
                {
                    mFloorSligX = follower->mX;
                }
                mOrdersGiven.mFollowX = follower ? follower->mX : -1;
                for (const SligAt& s : world.mSligs)
                {
                    if (&s == follower || s.mPossessed || s.mHalf || std::abs(s.mY - me->mY) > 20)
                    {
                        continue;
                    }
                    if (!other || std::abs(s.mX - me->mX) < std::abs(other->mX - me->mX))
                    {
                        other = &s;
                    }
                }
                s32 otherX = other ? other->mX : -1;
                // (and those whose screens aren't loaded, where they were last or the map starts them: one comes on as it gets onto
                // its screen. Not by whether they are loaded: taken for none left, the Glukkon went to the lock with two of them
                // alive, s27 build 17)
                for (const Entity& e : other ? NoneOf<Entity>() : world.mEntities)
                {
                    const s32 ex = e.mLive ? e.mLiveX : e.CentreX();
                    if (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch <= 1 && !e.mHalf && std::abs(e.mY2 - me->mY) <= 20 && (mFloorSlig == 0 || e.mId != mFloorSlig) &&
                        !(follower && std::abs(ex - follower->mX) <= 40) && (otherX < 0 || std::abs(ex - me->mX) < std::abs(otherX - me->mX)))
                    {
                        otherX = ex;
                    }
                }
                if (mFloorPhase == 1 && !follower)
                {
                    bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": its Slig is not with it any more: another called");
                    mFloorPhase = 0;
                    mFloorSlig = 0;
                    mOrdersGiven.mFollow = false;
                    mOrdersGiven.mHey = false;
                }
                if (mFloorPhase == 0 && otherX < 0)
                {
                    mFloorPhase = 3;
                    bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": no Slig of its floor left to shoot: on to the lock");
                }
                if (mFloorPhase == 1 && otherX < 0)
                {
                    mFloorPhase = 2;
                    bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": the other Sligs of its floor shot: over the gap at its left end, its Slig after it");
                }
                if (mFloorPhase == 0)
                {
                    const SligAt* near = GlukkonsSlig(bot.Nav(), world, *me);
                    if (near && std::abs(near->mX - me->mX) <= 250)
                    {
                        if (me->mMotion != 0 || mOrdersGiven.mQuiet > 0)
                        {
                            mOrdersGiven.mQuiet = std::max(0, mOrdersGiven.mQuiet - 2);
                            return TaskStep::Do(Prim::Wait(2));
                        }
                        if (me->mFacingLeft != (near->mX < me->mX) && std::abs(near->mX - me->mX) > 12)
                        {
                            return TaskStep::Do(Prim::Wait(1, near->mX < me->mX ? Btn::eLeft : Btn::eRight));
                        }
                        if (near->mMotion != 0)
                        {
                            return TaskStep::Do(Prim::Wait(2));
                        }
                        if (!mOrdersGiven.mHey)
                        {
                            mOrdersGiven.mHey = true;
                            mOrdersGiven.mQuiet = 50;
                            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
                        }
                        bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": \"Come here\" to the Slig at " + std::to_string(near->mX) + ", to have it shoot the others of the floor");
                        mOrdersGiven.mFollow = true;
                        mOrdersGiven.mQuiet = 60;
                        mFloorSlig = near->mId;
                        mFloorSligX = near->mX;
                        mFloorPhase = 1;
                        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
                    }
                    floorTo = otherX;
                }
                else if (mFloorPhase == 1)
                {
                    // (its own gone back to its beat, as it does after its shots: to it, for it to be the Slig nearest the
                    // Glukkon and called again (GlukkonRecall), not the next one of the floor, which would hear the "Hey".
                    // Slig#3008 went back to 1387..1787 after "Kill 'em", the Glukkon stayed at 1462 by the Slig of 1205..1420
                    // and the clearing ran out of time with two left, s27 build 23)
                    if (follower && std::abs(follower->mX - me->mX) > 60)
                    {
                        if (VoiceLockTask::OrderedSlig(bot.Nav(), world, *me, mOrdersGiven) != follower || std::abs(follower->mX - me->mX) > 250)
                        {
                            floorTo = follower->mX;
                        }
                        else
                        {
                            // (the nearest, and on its screen: "Hey", then "Come here", once it and the Glukkon stand)
                            if (me->mMotion != 0 || mOrdersGiven.mQuiet > 0)
                            {
                                mOrdersGiven.mQuiet = std::max(0, mOrdersGiven.mQuiet - 2);
                                return TaskStep::Do(Prim::Wait(2));
                            }
                            if (me->mFacingLeft != (follower->mX < me->mX))
                            {
                                return TaskStep::Do(Prim::Wait(1, follower->mX < me->mX ? Btn::eLeft : Btn::eRight));
                            }
                            if (follower->mMotion != 0)
                            {
                                return TaskStep::Do(Prim::Wait(2));
                            }
                            if (!mFloorHey)
                            {
                                mFloorHey = true;
                                mOrdersGiven.mQuiet = 50;
                                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
                            }
                            mFloorHey = false;
                            mOrdersGiven.mQuiet = 60;
                            bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": \"Come here\" again to its own Slig, back on its beat at " + std::to_string(follower->mX));
                            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
                        }
                    }
                    else if (other && bot.Nav().CameraOf(other->mX, other->mY - 5) == bot.Nav().CameraOf(me->mX, me->mY - 5) && std::abs(other->mX - me->mX) <= 300)
                    {
                        return TaskStep::Do(Prim::Wait(2));
                    }
                    else
                    {
                        floorTo = otherX;
                    }
                }
                else if (mFloorPhase == 2)
                {
                    if (me->mX > 450)
                    {
                        floorTo = 437;
                    }
                    else if (!follower || mFloorCalls > 900)
                    {
                        mFloorPhase = 3;
                        bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + (follower ? ": its Slig did not come over the gap: on to the lock" : ": its Slig is down the gap: on to the lock"));
                    }
                    else
                    {
                        // ("Hey", then "Come here", over and over: it runs at the Glukkon and into the gap)
                        mFloorCalls += 3;
                        if (me->mMotion == 0 && me->mFacingLeft != (follower->mX < me->mX))
                        {
                            return TaskStep::Do(Prim::Wait(1, follower->mX < me->mX ? Btn::eLeft : Btn::eRight));
                        }
                        if (mFloorCalls % 90 == 3)
                        {
                            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
                        }
                        if (mFloorCalls % 90 == 48)
                        {
                            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
                        }
                        return TaskStep::Do(Prim::Wait(3));
                    }
                }
            }
            if (secret27 && mFloorPhase >= 3)
            {
                mOrdersGiven.mFollowX = -1;
            }
            const bool wayFound = floorTo >= 0 ? Domain::GlukkonWayTo(bot.Nav(), world, me->mX, me->mY, me->mHalf, floorTo - 30, floorTo + 30, 460, nullptr, &nodes, &hops, &lifts)
                                               : Domain::GlukkonWay(bot.Nav(), world, me->mX, me->mY, me->mHalf, *lock, nullptr, &nodes, &hops, &lifts);
            // (no way over the gap for it, from 887: on to the lock with its Slig, which is the one Sligs of the floor left, s27 build 19)
            if (floorTo >= 0 && !wayFound && mFloorPhase == 2)
            {
                mFloorPhase = 3;
                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": no way over the gap: on to the lock with its Slig");
                return TaskStep::Do(Prim::Wait(2));
            }
            if (floorTo >= 0 && wayFound && nodes.size() < 2)
            {
                // (there: it waits for the Slig to come on)
                return TaskStep::Do(Prim::Wait(2));
            }
            if (!wayFound || nodes.size() < 2)
            {
                // (in the air, or between cells: it comes to rest first)
                if ((mLost += 2) > 200)
                {
                    return TaskStep::Failed("the Glukkon has no way to the voice lock");
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            mLost = 0;
            // (the time it is given is for a walk that gets no nearer: each cell nearer the lock than it has been yet
            // starts it again. Zulag 14's goes to the far end of the floor for the Slig its help calls, back, down a
            // lift, and waits for a clear shot at the two Sligs of floor 1400 on the way.)
            if (mNearest < 0 || static_cast<s32>(nodes.size()) < mNearest)
            {
                mNearest = static_cast<s32>(nodes.size());
                mWalked = 0;
            }
            // A lift on the way, which a Slig has to work: one is told to come along before it sets off ("then make
            // him follow you to the right"). A Slig a screen back does not hear it from the lift.
            // (or with a Slig by it that listens, which it has along for what Sligs lie ahead: see below)
            // (not one a voice lock works for it: VoiceLift)
            bool liftOnWay = false;
            for (std::size_t i = 0; i < lifts.size() && i < nodes.size(); i++)
            {
                liftOnWay = liftOnWay || (lifts[i] && !VoiceLift(bot.Nav(), world, nodes[i]) && !(i > 0 && VoiceLift(bot.Nav(), world, nodes[i - 1])) && !(i + 1 < nodes.size() && VoiceLift(bot.Nav(), world, nodes[i + 1])));
            }
            const SligAt* near = GlukkonsSlig(bot.Nav(), world, *me);
            // (only where the way goes on to another screen on which the map has a Slig on its floor under a security
            // orb: those are the ones Abe cannot take over himself when he comes by. Had along for any way, the Slig
            // was at the Glukkon's side at the next lever and not at the lever: the Barracks' war room.)
            bool sligsAhead = false;
            for (std::size_t i = 1; near && i < nodes.size() && !sligsAhead; i++)
            {
                const NavNode& on = bot.Nav().Nodes()[nodes[i]];
                const s32 cam = bot.Nav().CameraOf(on.mX, on.mY - 5);
                if (cam == bot.Nav().CameraOf(me->mX, me->mY - 5))
                {
                    continue;
                }
                bool orb = false;
                bool slig = false;
                for (const Entity& e : world.mEntities)
                {
                    orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && bot.Nav().CameraOf(e.mX1, e.mY1) == cam);
                    slig = slig || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == on.mHalf && std::abs(e.mY2 - on.mY) <= 30 && bot.Nav().CameraOf(e.CentreX(), e.mY2 - 5) == cam);
                }
                sligsAhead = orb && slig;
            }
            // (the Slig help calls is made by a spawner only with its screen the one shown: with help called and none
            // come, to that screen first. Zulag 14: "At the very right end, shout Help! and get the Slig to follow you
            // back left to the lift", the spawner of 43 at 1775,780; called from 687,980, none came.)
            bool toHelp = false;
            if (!mOrdersGiven.mFollow && liftOnWay && !near)
            {
                const s32 myCam = bot.Nav().CameraOf(me->mX, me->mY - 5);
                for (const Entity& spawner : world.mEntities)
                {
                    if (toHelp || spawner.mKind != EntityKind::eSlig || spawner.mGone || spawner.mSwitch <= 1 || spawner.mHalf != me->mHalf || world.Switch(spawner.mSwitch) == 0 ||
                        std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), spawner.mSwitch) == world.mGlukkonHelp.end())
                    {
                        continue;
                    }
                    const s32 land = Domain::SligNode(bot.Nav(), spawner);
                    if (land < 0 || bot.Nav().CameraOf(bot.Nav().Nodes()[land].mX, bot.Nav().Nodes()[land].mY - 5) == myCam)
                    {
                        continue;
                    }
                    const NavNode& at = bot.Nav().Nodes()[land];
                    std::vector<s32> helpNodes;
                    std::vector<bool> helpHops;
                    std::vector<bool> helpLifts;
                    if (Domain::GlukkonWayTo(bot.Nav(), world, me->mX, me->mY, me->mHalf, at.mX - 100, at.mX + 100, at.mY, nullptr, &helpNodes, &helpHops, &helpLifts) && helpNodes.size() >= 2 &&
                        std::find(helpLifts.begin(), helpLifts.end(), true) == helpLifts.end())
                    {
                        if (!mToHelp)
                        {
                            mToHelp = true;
                            bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": to the screen of the spawner of " + std::to_string(spawner.mSwitch) + " at " + std::to_string(at.mX) + "," + std::to_string(at.mY) + ", whose Slig its help calls");
                        }
                        toHelp = true;
                        // (the walk there and back is no walk to the lock that gets nowhere: the time for that
                        // starts again from here)
                        mWalked = 0;
                        nodes = helpNodes;
                        hops = helpHops;
                        lifts = helpLifts;
                    }
                }
            }
            if (!toHelp && !mOrdersGiven.mFollow && (liftOnWay || (near && sligsAhead && std::abs(near->mX - me->mX) <= 150)))
            {
                if (me->mMotion != 0 || mOrdersGiven.mQuiet > 0)
                {
                    mOrdersGiven.mQuiet = std::max(0, mOrdersGiven.mQuiet - 2);
                    return TaskStep::Do(Prim::Wait(2));
                }
                const SligAt* slig = GlukkonsSlig(bot.Nav(), world, *me);
                if (!slig)
                {
                    mOrdersGiven.mQuiet = 150;
                    mOrdersGiven.mHey = false;
                    bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": a lift on the way and no Slig: calls for help");
                    return TaskStep::Do(Prim::Wait(3, Btn::eSpeak7));
                }
                if (me->mFacingLeft != (slig->mX < me->mX) && std::abs(slig->mX - me->mX) > 12)
                {
                    return TaskStep::Do(Prim::Wait(2, slig->mX < me->mX ? Btn::eLeft : Btn::eRight));
                }
                if (slig->mMotion != 0)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (!mOrdersGiven.mHey)
                {
                    mOrdersGiven.mHey = true;
                    mOrdersGiven.mQuiet = 50;
                    return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
                }
                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": \"Come here\" to the Slig at " + std::to_string(slig->mX) + ", to have it along to the lift");
                mOrdersGiven.mFollow = true;
                mOrdersGiven.mQuiet = 60;
                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
            }
            if (lifts[1])
            {
                TaskStep ride;
                GlukkonRide(bot, *me, nodes[0], mOrdersGiven, ride);
                return ride;
            }
            const NavNode& next = bot.Nav().Nodes()[nodes[1]];
            const bool left = next.mX < me->mX;
            const u32 dir = left ? Btn::eLeft : Btn::eRight;
            if (hops[1])
            {
                // A jump: from a stand in the middle of the cell, with its face that way
                const NavNode& here = bot.Nav().Nodes()[nodes[0]];
                if (me->mMotion != 0)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (std::abs(me->mX - here.mX) > 4)
                {
                    return TaskStep::Do(Prim::Wait(2, me->mX < here.mX ? Btn::eRight : Btn::eLeft));
                }
                if (me->mFacingLeft != left)
                {
                    return TaskStep::Do(Prim::Wait(2, dir));
                }
                // (a summoned one: a Slig of its floor behind it is told to come first, and runs into the gap after
                // it. "Have him follow you to the next screen, and hop over the gap to make the Slig run through it
                // and fall to his death." Left behind, the second one's Slig walked the floor Abe was on.)
                if (!world.mGlukkonSpawn.empty() && mGapCalls < 2)
                {
                    const SligAt* behind = nullptr;
                    for (const SligAt& s : world.mSligs)
                    {
                        if (!s.mPossessed && !s.mAsleep && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 20 && (s.mX < me->mX) != left && std::abs(s.mX - me->mX) <= 300)
                        {
                            behind = &s;
                        }
                    }
                    if (behind)
                    {
                        mGapCalls++;
                        bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": \"Come here\" to the Slig at " + std::to_string(behind->mX) + " before the jump");
                        return TaskStep::Do(Prim::Wait(mGapCalls == 1 ? 3 : 20, mGapCalls == 1 ? Btn::eSpeak1 : Btn::eSpeak2));
                    }
                }
                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": a jump to " + std::to_string(next.mX));
                return TaskStep::Do(Prim::Wait(3, dir | Btn::eHop));
            }
            // (a walk: let go of in the cell before the one it is to stand in, unless the way goes on the same
            // way on foot: it walks a cell at a time)
            const bool on = nodes.size() > 2 && !hops[2] && (bot.Nav().Nodes()[nodes[2]].mX < next.mX) == left && bot.Nav().Nodes()[nodes[2]].mY >= next.mY - 5;
            const s32 dx = next.mX - me->mX;
            return TaskStep::Do(Prim::Wait(2, on || std::abs(dx) > 14 ? dir : 0u));
        }
        if (!mSaid)
        {
            mSaid = true;
            bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": at the voice lock");
        }
        // (the lock says "Hey" as he comes into its box and takes his for 150 frames; 30 after it, it says
        // "What?" and takes "Do it" for 60)
        mInBox += 3;
        if (mInBox == 45)
        {
            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
        }
        if (mInBox == 120)
        {
            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak4));
        }
        if (mInBox > 300)
        {
            mInBox = 0;
            if (++mTries > 4)
            {
                return TaskStep::Failed("the voice lock did not open");
            }
        }
        return TaskStep::Do(Prim::Wait(3));
    }
    // Abe
    if (!any)
    {
        // (in his trance with none to be seen: the one he is in is on its way through a teleporter)
        if (bot.Abe().mMotion == 112 && (mLeft += 4) < 1500)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        // (one a switch that is on calls in: on its way. Zulag 1's comes a while after the lever at 2400.)
        bool coming = false;
        for (const GlukkonSpawn& spawn : world.mGlukkonSpawn)
        {
            coming = coming || world.Switch(spawn.mSwitch) != 0;
        }
        if (coming && (mLeft += 4) < 600)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        return TaskStep::Failed("no Glukkon about");
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    // (with the Glukkon on his screen and no Slig to see him, chanted for from where he is: the chant takes one
    // anywhere on the screen. Zulag 1: the one the lever at 2400 calls comes in right under him, and the way to the
    // place planned for, past the Slig of its floor, flipped with the screen shown, and he ran to and fro.)
    const NavGraph& nav = bot.Nav();
    // (only in a path whose Glukkon a lever calls in: elsewhere the place planned for is where it was, and the run
    // from the Mines went another way at FeeCo's Executive Offices)
    const bool onScreen = !world.mGlukkonSpawn.empty() && nav.CameraOf(any->mX, any->mY - 5) == nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
    // (and on with the chant once it is begun there)
    const bool here = onScreen && ((mChanted > 0 && mChantHere) || (bot.Abe().mMove == Move::eIdle && SligSeesIn(bot, bot.Abe().mX, bot.Abe().mY, bot.Abe().mHalfScale) >= 60));
    mChantHere = here;
    if (mFrom >= 0 && bot.AbeNode() != mFrom && !here)
    {
        if (bot.AbeNode() < 0)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        mGo = GoToNode(mFrom);
        return Next(bot, "");
    }
    if ((mChanted += 20) > 900)
    {
        return TaskStep::Failed("the chant took no Glukkon");
    }
    return TaskStep::Do(Prim::Wait(20, Btn::eChant));
}

} // namespace BotAe
