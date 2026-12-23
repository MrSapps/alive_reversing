#include <cmath>
#include "../TaskBase.hpp"
#include "FlierBomb.hpp"
#include "../../Moves/GoTo.hpp"
#include "SligLever.hpp"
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

// A step of the Glukkon he is in along its way to the cell at (x, y): false when it is there
static bool GlukkonStep(Bot& bot, const GlukkonAt& me, s32 x, s32 y, s32& lost, GlukkonOrders& orders, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    if (std::abs(me.mX - x) <= 5 && std::abs(me.mY - y) <= 12)
    {
        return false;
    }
    if (GlukkonGuard(bot, me, orders, step))
    {
        return true;
    }
    if (GlukkonRecall(bot, me, orders, step))
    {
        return true;
    }
    std::vector<s32> nodes;
    std::vector<bool> hops;
    std::vector<bool> lifts;
    if (!Domain::GlukkonWayTo(nav, bot.GetWorld(), me.mX, me.mY, me.mHalf, x - 5, x + 5, y, nullptr, &nodes, &hops, &lifts) || nodes.size() < 2)
    {
        // (in the air, or between cells: it comes to rest first)
        lost += 2;
        step = lost > 300 ? TaskStep::Failed("the Glukkon has no way to " + std::to_string(x) + "," + std::to_string(y)) : TaskStep::Do(Prim::Wait(2));
        return true;
    }
    lost = 0;
    if (lifts[1])
    {
        GlukkonRide(bot, me, nodes[0], orders, step);
        return true;
    }
    const NavNode& next = nav.Nodes()[nodes[1]];
    const bool left = next.mX < me.mX;
    const u32 dir = left ? Btn::eLeft : Btn::eRight;
    if (hops[1])
    {
        // A jump: from a stand in the middle of the cell, with its face that way
        const NavNode& here = nav.Nodes()[nodes[0]];
        if (me.mMotion != 0)
        {
            step = TaskStep::Do(Prim::Wait(2));
        }
        else if (std::abs(me.mX - here.mX) > 4)
        {
            step = TaskStep::Do(Prim::Wait(2, me.mX < here.mX ? Btn::eRight : Btn::eLeft));
        }
        else if (me.mFacingLeft != left)
        {
            step = TaskStep::Do(Prim::Wait(2, dir));
        }
        else
        {
            bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": a jump to " + std::to_string(next.mX));
            step = TaskStep::Do(Prim::Wait(3, dir | Btn::eHop));
        }
        return true;
    }
    // (a walk: let go of in the cell before the one it is to stand in, unless the way goes on the same way on
    // foot: it walks a cell at a time)
    const bool on = nodes.size() > 2 && !hops[2] && (nav.Nodes()[nodes[2]].mX < next.mX) == left && nav.Nodes()[nodes[2]].mY >= next.mY - 5;
    step = TaskStep::Do(Prim::Wait(2, on || std::abs(next.mX - me.mX) > 14 ? dir : 0u));
    return true;
}

// A lever whose switch opens a gate of its floor that is shut now, with Sligs awake beyond it: where the gate is
static bool GateOnSligs(const NavGraph& nav, const World& world, const Entity& lever, s32& gateX)
{
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mSwitch != lever.mSwitch || f.mSwitch <= 1 || f.mHalf != lever.mHalf || std::abs(f.mY1 - lever.mY2) > 30 ||
            (world.Switch(f.mSwitch) != 0) == f.mStartClosed)
        {
            continue;
        }
        const s32 gx = (f.mX1 + f.mX2) / 2;
        for (const SligAt& s : world.mSligs)
        {
            if (!s.mPossessed && !s.mAsleep && s.mHalf == lever.mHalf && std::abs(s.mY - lever.mY2) <= 30 && (s.mX - gx) * (lever.CentreX() - gx) < 0 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(gx, lever.mY2 - 5))
            {
                gateX = gx;
                return true;
            }
        }
    }
    return false;
}

bool SligLeverTask::SligIntoHole(Bot& bot, const Entity& lever, const GlukkonAt& me, TaskStep& step)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32 cell = NavGraph::GridStep(me.mHalf);
    const s32 cam = nav.CameraOf(me.mX, me.mY - 5);
    if (!mHoleSet)
    {
        mHoleSet = true;
        bool drops = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eTrapDoor && f.mSwitch == lever.mSwitch && f.mHalf == me.mHalf && f.mY1 < me.mY - 30 && f.mY1 > me.mY - 200 && nav.CameraOf((f.mX1 + f.mX2) / 2, f.mY1 - 5) == cam)
            {
                drops = true;
                // (under it and on past it, on the Glukkon's floor, the way away from the lever: the Slig called from there
                // walks out over it)
                const bool right = (f.mX1 + f.mX2) / 2 > lever.CentreX();
                const s32 x = right ? f.mX2 + cell : f.mX1 - cell;
                const s32 node = nav.NodeAt(x, me.mY, me.mHalf, 12);
                if (node >= 0 && std::abs(nav.Nodes()[node].mX - x) <= cell)
                {
                    mDropX = nav.Nodes()[node].mX;
                    mDropY = f.mY1;
                }
            }
        }
        s32 best = -1;
        for (const NavFeature& f : drops ? nav.Input().mFeatures : NoneOf<NavFeature>())
        {
            if (f.mKind != FeatureKind::eTrapDoor || f.mHalf != me.mHalf || std::abs(f.mY1 - me.mY) > 12 || f.mSwitch <= 1 || world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0))
            {
                continue;
            }
            bool death = false;
            for (const NavFeature& g : nav.Input().mFeatures)
            {
                death = death || (g.mKind == FeatureKind::eDeathDrop && g.mX1 <= f.mX1 && g.mX2 >= f.mX2 && g.mY1 > f.mY1);
            }
            // (it stands past the hole on the side away from the Glukkon, on that floor)
            const bool leftOf = (f.mX1 + f.mX2) / 2 < me.mX;
            const s32 x = leftOf ? f.mX1 - cell / 2 - 1 : f.mX2 + cell / 2 + 1;
            const s32 node = nav.NodeAt(x, me.mY, me.mHalf, 12);
            if (!death || node < 0 || std::abs(nav.Nodes()[node].mX - x) > cell || (best >= 0 && std::abs(x - me.mX) >= std::abs(mHoleX - me.mX)))
            {
                continue;
            }
            best = node;
            mHoleX = nav.Nodes()[node].mX;
            mHoleY = nav.Nodes()[node].mY;
        }
        if (best >= 0)
        {
            bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": Lever#" + std::to_string(lever.mId) + " drops a Slig onto its floor: to be called after it into the hole by " + std::to_string(mHoleX));
        }
    }
    if (mHoleX == 0)
    {
        return false;
    }
    if ((mHoleFrames += 2) > 4000)
    {
        bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": the Slig never went into the hole");
        return false;
    }
    // The Slig of its floor nearest it
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mPossessed && !s.mAsleep && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 20 && std::abs(s.mX - me.mX) < 400 && (!slig || std::abs(s.mX - me.mX) < std::abs(slig->mX - me.mX)))
        {
            slig = &s;
        }
    }
    if (!slig)
    {
        // (still to come down: up on the floor of the lever's trap door, called down through it from past it below.
        // Measured: left to itself, Slig#10007 hadn't come down 600 frames on, s22/brew/z9h81.)
        const SligAt* up = nullptr;
        for (const SligAt& s : mHolePhase == 0 && mDropX != 0 ? world.mSligs : NoneOf<SligAt>())
        {
            if (!s.mPossessed && !s.mAsleep && s.mHalf == me.mHalf && std::abs(s.mY - mDropY) <= 20 && nav.CameraOf(s.mX, s.mY - 5) == cam)
            {
                up = &s;
            }
        }
        if (up)
        {
            if (GlukkonStep(bot, me, mDropX, me.mY, mLost, mOrdersGiven, step))
            {
                return true;
            }
            if (me.mMotion != 0)
            {
                step = TaskStep::Do(Prim::Wait(2));
                return true;
            }
            // (facing it: it hears "Hey" only from one that faces it, Slig::HeardGlukkonToListenTo. Measured: called with
            // its back to the Slig at 1662,1400 from 1762,1499, 4000 frames, s22/brew/z9h82)
            if (me.mFacingLeft != (up->mX < me.mX) && std::abs(up->mX - me.mX) > 12)
            {
                step = TaskStep::Do(Prim::Wait(2, up->mX < me.mX ? Btn::eLeft : Btn::eRight));
                return true;
            }
            const s32 now = static_cast<s32>(bot.Abe().mFrame);
            if (now - mHoleSaidAt >= 60)
            {
                if (mHoleSaidAt < 0)
                {
                    bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": calls the Slig at " + std::to_string(up->mX) + " down through the trap door");
                }
                mHoleSaidAt = now;
                const bool hey = (now / 60) % 3 == 0;
                step = TaskStep::Do(Prim::Wait(3, hey ? Btn::eSpeak1 : Btn::eSpeak2));
                return true;
            }
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
        if (mHolePhase == 0 && mHoleFrames < 600)
        {
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
        bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + (mHolePhase == 0 ? ": no Slig came down" : ": the Slig is down the hole"));
        return false;
    }
    if (me.mMotion != 0 && mHolePhase != 2)
    {
        step = TaskStep::Do(Prim::Wait(2));
        return true;
    }
    const s32 frame = static_cast<s32>(bot.Abe().mFrame);
    switch (mHolePhase)
    {
        case 0: // "Hey", facing it
            if (me.mFacingLeft != (slig->mX < me.mX) && std::abs(slig->mX - me.mX) > 12)
            {
                step = TaskStep::Do(Prim::Wait(2, slig->mX < me.mX ? Btn::eLeft : Btn::eRight));
                return true;
            }
            if (slig->mMotion != 0)
            {
                step = TaskStep::Do(Prim::Wait(2));
                return true;
            }
            mHolePhase = 1;
            mHoleSaidAt = frame;
            step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
            return true;
        case 1: // "Come here"
            if (frame - mHoleSaidAt < 50)
            {
                step = TaskStep::Do(Prim::Wait(2));
                return true;
            }
            bot.Log("the Glukkon at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + ": \"Come here\" to the Slig at " + std::to_string(slig->mX) + ", then over the hole");
            mHolePhase = 2;
            mHoleSaidAt = frame;
            step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
            return true;
        default: // over the hole and beyond, "Come here" again now and then
        {
            if (GlukkonStep(bot, me, mHoleX, mHoleY, mLost, mOrdersGiven, step))
            {
                return true;
            }
            if (me.mMotion != 0)
            {
                step = TaskStep::Do(Prim::Wait(2));
                return true;
            }
            if (me.mFacingLeft != (slig->mX < me.mX) && std::abs(slig->mX - me.mX) > 12)
            {
                step = TaskStep::Do(Prim::Wait(2, slig->mX < me.mX ? Btn::eLeft : Btn::eRight));
                return true;
            }
            if (frame - mHoleSaidAt >= 60)
            {
                mHoleSaidAt = frame;
                step = TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
                return true;
            }
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
    }
}

TaskStep SligLeverTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lever = world.Find(mLever);
    if (!lever || mStand < 0)
    {
        return TaskStep::Failed("no such entity");
    }
    if (!mWasKnown)
    {
        mWasKnown = true;
        mWas = world.Switch(lever->mSwitch) != 0;
    }
    const GlukkonAt* me = nullptr;
    for (const GlukkonAt& g : world.mGlukkons)
    {
        me = g.mPossessed ? &g : me;
    }
    if ((world.Switch(lever->mSwitch) != 0) != mWas)
    {
        // A lever that sets Slogs on it (a spawner on its switch): the Slig is told to shoot, over and over, from
        // the moment it is pulled until none has been about for a while. (Bonewerkz' Executive Office: "then
        // immediately start saying 'Kill 'em' over and over again, until all the Slogs are dead". Measured: the
        // first is on Director Phleg 40 frames after the lever.)
        bool spawns = false;
        bool spent = true;
        s32 spawnX = 0;
        for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
        {
            if (world.mSlogSpawners[i][2] == lever->mSwitch)
            {
                spawns = true;
                spawnX = world.mSlogSpawners[i][0];
                spent = spent && i < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[i];
            }
        }
        if (!spawns && mGateX != 0 && me)
        {
            // The Sligs the gate was shut on come through it: shot as they come, until none is left
            const SligAt* with = GlukkonsSlig(nav, world, *me);
            bool others = false;
            for (const SligAt& s : world.mSligs)
            {
                others = others || (with && &s != with && !s.mPossessed && !s.mAsleep && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 20 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me->mX, me->mY - 5) &&
                                    std::abs(s.mX - with->mX) > 30);
            }
            mClear = others ? 0 : mClear + 2;
            if (with && (others || mClear < 120) && (mFrames += 2) < 3000)
            {
                TaskStep guard;
                return others && GlukkonGuard(bot, *me, mOrdersGiven, guard, mGateX) ? guard : TaskStep::Do(Prim::Wait(2));
            }
            if (mClear >= 120)
            {
                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": the Sligs the gate was shut on are dead");
            }
            return TaskStep::Done();
        }
        // (AE, saving them all, the Brewery: a trap door of the lever over the Glukkon's floor drops the Sligs on it down
        // there, awake, where he has to go by: the one that comes down is called after the Glukkon to an open trap door on
        // that floor with a death drop under it, the Glukkon over it and beyond, and it walks in. Zulag 9's second
        // executive office: "Tell the Slig to move to beside the lever, pull it, then follow you through the gap to the
        // floor. Bring him left and make him fall into the same hole by saying "C'mere" from the other side". Left on
        // the floor of 1500 by the door, Slig#10007 shot him on his way out, s22/brew/z9h80.)
        if (!spawns && mGateX == 0 && me && bot.IsAe() && bot.SavesMudokons() && world.mBrewery)
        {
            TaskStep hole;
            if (SligIntoHole(bot, *lever, *me, hole))
            {
                return hole;
            }
        }
        if (!spawns)
        {
            return TaskStep::Done();
        }
        if (!me)
        {
            // (lost to the Slogs: no lever pulled for it)
            return (mLost += 4) > 200 ? TaskStep::Failed("the Glukkon is lost to the lever's Slogs") : TaskStep::Do(Prim::Wait(4));
        }
        bool about = false;
        for (const SlogAt& slog : world.mSlogs)
        {
            about = about || (std::abs(slog.mY - me->mY) <= 30 && std::abs(slog.mX - me->mX) < 400);
        }
        // (all dead: the spawner has let out its last and none is about for a moment; or none for a long while.
        // Not waited out: what the lever starts besides, drills, comes down on it meanwhile.)
        mClear = about ? 0 : mClear + 2;
        // (the last one dead: no more orders, and one that is still to be acted on is let run out: the Slig shoots
        // 33 frames after it at the latest, for 15. Measured: off at once, a cell in front of the Slig, Director
        // Phleg was shot by it; after 60 frames whatever, the drill over him had him as he set off.)
        bool wait = mClear < kSlogsGone;
        if (spent && !about)
        {
            const SligAt* slig = GlukkonsSlig(nav, world, *me);
            const s32 now = bot.Abe().mFrame;
            const bool pending = mOrdersGiven.mOrderFrame > mOrdersGiven.mFireFrame && now - mOrdersGiven.mOrderFrame <= kLastShots;
            wait = slig && (pending || slig->mMotion == 6 || mClear < 4);
            if (wait)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (wait)
        {
            TaskStep guard;
            return GlukkonGuard(bot, *me, mOrdersGiven, guard, spawnX) ? guard : TaskStep::Do(Prim::Wait(2));
        }
        bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": no Slog for " + std::to_string(mClear) + " frames" + (spent ? " and no more to come" : "") + ": they are all dead");
        return TaskStep::Done();
    }
    if (!me && mFrom >= 0 && bot.Abe().mMotion != 112)
    {
        // (to the cell it is taken over from, unless he is on its screen now)
        const bool onScreen = !world.mGlukkons.empty() && nav.CameraOf(world.mGlukkons[0].mX, world.mGlukkons[0].mY - 5) == nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
        if (!onScreen && bot.AbeNode() != mFrom)
        {
            if (!mGo)
            {
                mGo = GoToNode(mFrom);
            }
            TaskStep go;
            if (!RunGo(mGo, bot, lastFailed, go))
            {
                return go;
            }
            if (go.mKind == TaskStep::Kind::eFailed)
            {
                return go;
            }
        }
    }
    if (!me)
    {
        // (not in one yet. From off its floor, at a run: that floor is its Sligs'. "In the office, immediately run
        // right and jump up to the ledge." Measured: gone for the lever on it first, he was on the ledge with the
        // Slig that drops in there still in the air; 17 frames later in the day it was down and shot him.)
        if (!mPerched && !world.mGlukkons.empty())
        {
            const GlukkonAt& g = world.mGlukkons[0];
            if (!mGo && std::abs(bot.Abe().mY - g.mY) <= 30 && bot.Abe().mMotion != 112)
            {
                const s32 floorY = g.mY;
                const s32 cam = nav.CameraOf(g.mX, g.mY - 5);
                mGo = std::make_unique<GoToTask>("up off the Glukkon's floor", [&bot, floorY, cam](s32 n)
                                                 {
                                                     const NavNode& node = bot.Nav().Nodes()[n];
                                                     return node.mY <= floorY - 50 && bot.Nav().CameraOf(node.mX, node.mY - 5) == cam;
                                                 });
                mGo->SetHurry(true);
            }
            TaskStep go;
            if (!RunGo(mGo, bot, lastFailed, go))
            {
                return go;
            }
            mPerched = true;
        }
        if (!world.mGlukkons.empty() && (mChanted += 20) <= 900)
        {
            if (mChanted == 20)
            {
                bot.Log("taking over the Glukkon at " + std::to_string(world.mGlukkons[0].mX) + "," + std::to_string(world.mGlukkons[0].mY) + " to have a Slig pull #" + std::to_string(mLever));
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        return (mLost += 4) > 600 ? TaskStep::Failed("he is in no Glukkon") : TaskStep::Do(Prim::Wait(4));
    }
    if ((mFrames += 2) > 6000)
    {
        return TaskStep::Failed("no Slig pulled the lever");
    }
    // (a lever that lets Slogs out: the Glukkon stands on the side of it away from them, where the Slig is to pull
    // it from. "Standing to the right of the lever and facing left.")
    if (!mStandSet)
    {
        mStandSet = true;
        const s32 cell = NavGraph::GridStep(lever->mHalf);
        // (or one that opens a gate with Sligs behind it: from the side of the lever away from the gate, so that the
        // Slig that pulls it faces them as they come through, and shoots them as it would Slogs. FeeCo's Executive
        // Offices: "He can 'Kill 'em' too as long as you're there". Left alive, they shot Abe on his way back.)
        s32 gateX = 0;
        if (GateOnSligs(nav, world, *lever, gateX))
        {
            const s32 wantX = lever->CentreX() + (gateX < lever->CentreX() ? cell : -cell);
            const s32 node = nav.NodeAt(wantX, lever->mY2, lever->mHalf, 12);
            if (node >= 0 && std::abs(nav.Nodes()[node].mX - wantX) <= cell / 2)
            {
                mStand = node;
                mGateX = gateX;
            }
        }
        for (const std::array<s32, 4>& sp : world.mSlogSpawners)
        {
            if (sp[2] == lever->mSwitch && std::abs(sp[1] - lever->mY2) <= 30)
            {
                const s32 wantX = lever->CentreX() + (sp[0] < lever->CentreX() ? cell : -cell);
                const s32 node = nav.NodeAt(wantX, lever->mY2, lever->mHalf, 12);
                if (node >= 0 && std::abs(nav.Nodes()[node].mX - wantX) <= cell / 2)
                {
                    mStand = node;
                }
            }
        }
    }
    const NavNode& stand = nav.Nodes()[mStand];
    TaskStep step;
    if (GlukkonStep(bot, *me, stand.mX, stand.mY, mLost, mOrdersGiven, step))
    {
        return step;
    }
    if (me->mMotion != 0)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    // The Slig of this floor that is nearest, with nothing shut between
    const SligAt* slig = GlukkonsSlig(nav, world, *me);
    // (AE, saving them: not one that has something shut between it and a lever on its floor: told "Come here" it never gets
    // there. The Barracks' war room: a Slig brought along stood at 737 with the Glukkon, the lever of 6008 at 637 behind
    // the slam door at 687; "Come here" to it for 6000 frames, over and over, and no call for help for the one behind it.)
    if (slig && bot.IsAe() && bot.SavesMudokons() && std::abs(stand.mY - lever->mY2) <= 40 && !Domain::FloorOpen(nav.Input(), world, slig->mX, lever->CentreX(), me->mY + 4, me->mHalf))
    {
        if (mShutSaid != static_cast<s32>(slig->mX))
        {
            mShutSaid = static_cast<s32>(slig->mX);
            bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": the Slig at " + std::to_string(slig->mX) + " has something shut between it and the lever: another one");
        }
        slig = nullptr;
    }
    // (or one beyond what is shut that has the lever on its side: it hears him through a gate, and the lever is
    // what it is wanted for. The Barracks' war room: the Slig at 662 behind the gate with Lever#6008, told "Do it"
    // from 737. With only those he can get to counted, he called for help there for 90,000 frames.)
    for (const SligAt& s : world.mSligs)
    {
        if (!slig && !s.mPossessed && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 20 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me->mX, me->mY - 5) &&
            Domain::FloorOpen(nav.Input(), world, s.mX, lever->CentreX(), me->mY + 4, me->mHalf))
        {
            slig = &s;
        }
    }
    // (or, from over the lever's floor, the one of that floor on its screen nearest the lever: "Come here" brings
    // it along under the Glukkon, past the lever, where it stops. Or from under it: Zulag 9's second executive
    // office, "Tell the Slig to move to beside the lever, pull it", the Glukkon on the floor below.)
    if (!slig && std::abs(stand.mY - lever->mY2) > 40)
    {
        for (const SligAt& s : world.mSligs)
        {
            if (!s.mPossessed && !s.mAsleep && s.mHalf == me->mHalf && std::abs(s.mY - lever->mY2) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me->mX, me->mY - 5) &&
                (!slig || std::abs(s.mX - lever->CentreX()) < std::abs(slig->mX - lever->CentreX())))
            {
                slig = &s;
            }
        }
    }
    if (mQuiet > 0)
    {
        mQuiet -= 2;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (!slig)
    {
        // None: a call for help makes one
        mSaid = 1;
        mQuiet = 150;
        bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": calls for help");
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak7));
    }
    // (it hears "Hey" from one that faces it, standing still: Slig::HeardGlukkonToListenTo)
    if (me->mFacingLeft != (slig->mX < me->mX) && std::abs(slig->mX - me->mX) > 12)
    {
        return TaskStep::Do(Prim::Wait(2, slig->mX < me->mX ? Btn::eLeft : Btn::eRight));
    }
    if (slig->mMotion != 0)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    // "Hey", then "Come here" until it is a cell from the lever, then "Do it"
    bool atLever = std::abs(std::abs(slig->mX - lever->CentreX()) - NavGraph::GridStep(me->mHalf)) <= 8;
    // (a lever that lets Slogs out: pulled from the side of it away from where they come, so that the Slig faces
    // them as it has done, with the Glukkon behind it or in its cell. "Stand at the left edge of the new platform
    // with the Slig." Measured: pulled from the Slogs' side, its back to them, Director Phleg was eaten.)
    for (const std::array<s32, 4>& sp : world.mSlogSpawners)
    {
        if (sp[2] == lever->mSwitch && std::abs(sp[1] - me->mY) <= 30)
        {
            atLever = atLever && (slig->mX < lever->CentreX()) != (sp[0] < lever->CentreX());
        }
    }
    mOrders++;
    if (mSaid != 2 && mSaid != 3)
    {
        mSaid = 2;
        mQuiet = 50;
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
    }
    if (!atLever)
    {
        // (log only: every 300 frames, which Slig it waits on, for a task that hangs)
        if (bot.IsAe() && bot.SavesMudokons() && (mWaitSaidFrame < 0 || bot.Abe().mFrame - mWaitSaidFrame >= 300))
        {
            mWaitSaidFrame = bot.Abe().mFrame;
            bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": Slig at " + std::to_string(slig->mX) + " (motion " + std::to_string(slig->mMotion) + ") for Lever#" +
                    std::to_string(mLever) + " at " + std::to_string(lever->CentreX()) + ", said " + std::to_string(mSaid) + ", orders " + std::to_string(mOrders));
        }
        mSaid = mOrders % 4 == 0 ? 0 : 3;
        mQuiet = 60;
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
    }
    // (with the Slig in its own cell, which hears it whichever way it faces: its face to where the Slogs will come
    // from first, which is the way it goes on from here when they are dead, with drills coming down on it.
    // Measured at the last lever of Bonewerkz' Executive Office: the drills had Director Phleg 30 frames after
    // the last of 49 Slogs, 12 of which went on turning round.)
    for (const std::array<s32, 4>& sp : world.mSlogSpawners)
    {
        if (sp[2] == lever->mSwitch && std::abs(sp[1] - me->mY) <= 30 && std::abs(slig->mX - me->mX) <= 12 && me->mFacingLeft != (sp[0] < me->mX))
        {
            mOrders--;
            return TaskStep::Do(Prim::Wait(2, sp[0] < me->mX ? Btn::eLeft : Btn::eRight));
        }
    }
    bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": \"Do it\" to the Slig at " + std::to_string(slig->mX));
    mSaid = 0;
    mQuiet = 90;
    // (it listens from here on: no "Hey" before what it is told next)
    mOrdersGiven.mHey = true;
    return TaskStep::Do(Prim::Wait(3, Btn::eSpeak4));
}

} // namespace BotAe
