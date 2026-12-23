#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

namespace BotAe {

// AO: the lock is open and a spawner on the Slig's screen lets a Slig out: it is waited for and shot as it comes onto
// this floor, before this one is burst.
std::optional<TaskStep> ClearSligTask::WaitForTheSligTheOpenLockLetsOut(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;

    // (AO: open, and a spawner on the Slig's screen that the lock sets going: its Slig waited for and shot as it comes
    // onto this floor (below), before this one is burst, as SligLockTask does. Zulag 2's start, the Slig of 1342 woke
    // and taken over: "The electricity is shut down and a Slig drops down. When he falls off the ledge shoot him then
    // kill yourself". Burst at once, the one the spawner of 547,576 let out came down onto the floor of 798 and shot
    // him on the way to the hoist at 340, the run stuck after 190 deaths.)
    const Entity* openLock = mLockId != 0 && !mLockTask ? world.Find(mLockId) : nullptr;
    if (!nav.Input().mIsAe && openLock && world.Switch(openLock->mSwitch) != 0 && mLockSpawnWait < 900)
    {
        const s32 myCam = nav.CameraOf(me->mX, me->mY - 5);
        bool spawner = false;
        s32 spawnX = 0;
        for (const Entity& e : world.mEntities)
        {
            // (gone or not: one that has let its Slig out is marked gone)
            if (e.mKind == EntityKind::eSlig && e.mSwitch == openLock->mSwitch && nav.CameraOf(e.CentreX(), e.mY2 - 5) == myCam)
            {
                spawner = true;
                spawnX = e.CentreX();
            }
        }
        bool onFloor = false;
        bool about = false;
        for (const SligAt& s : spawner ? world.mSligs : NoneOf<SligAt>())
        {
            onFloor = onFloor || (!s.mPossessed && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == myCam);
            about = about || (!s.mPossessed && nav.CameraOf(s.mX, s.mY - 5) == myCam);
        }
        if (spawner && !onFloor && (about || mLockSpawnWait < 300))
        {
            if (mLockSpawnWait == 0)
            {
                bot.Log("the Slig waits for the one the lock lets out, to shoot it");
            }
            mLockSpawnWait += 2;
            const bool left = spawnX < me->mX;
            return TaskStep::Do(me->mFacingLeft != left && me->mMotion == 0 ? Prim::Wait(2, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(2));
        }
        if (!spawner || !onFloor)
        {
            mLockSpawnWait = 900;
        }
    }
    return std::nullopt;
}

// AE: walked onto a mine on a floor it can get to, by its floors and drops: the mine blows up with it.
std::optional<TaskStep> ClearSligTask::WalkOntoAMineOnAFloorItCanGetTo(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;

    // AE: onto the mine on a floor it can get to, by its floors and drops, the mine's cell the last: it blows up with it
    // (WalkOnto). The Mines' path 2, Secret 4: "possess the Slig below and walk him onto the mine below him", off the
    // end of its floor of 1680 at 3524 onto the mine of 3511,1740. A walk stops at a floor's end: off it at a run (it
    // came down past the mine, at 3481), and back onto the mine at a walk.
    const Entity* onto = mOnto != 0 ? world.Find(mOnto - 1) : nullptr;
    if (onto && !onto->mGone && world.Switch(onto->mSwitch) == 0 && mOntoFrames < 1500)
    {
        if (mOntoFrames == 0)
        {
            bot.Log("the Slig at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " walks onto Mine#" + std::to_string(onto->mId) + " at " + std::to_string(onto->CentreX()) + "," +
                    std::to_string(onto->mY2));
        }
        mOntoFrames += 6;
        const s32 mineX = onto->CentreX();
        if (std::abs(me->mY - onto->mY2) <= 10)
        {
            return TaskStep::Do(Prim::Wait(6, mineX < me->mX ? Btn::eLeft : Btn::eRight));
        }
        const s32 at = nav.NodeAt(me->mX, me->mY, me->mHalf, 30);
        const s32 mineNode = nav.NodeAt(mineX, onto->mY2, onto->mHalf, 30);
        std::vector<s32> way;
        if (at >= 0 && mineNode >= 0 && at != mineNode && nav.FindPath(at, mineNode, Domain::SligWaysOnto(nav, world, mineNode), way) && !way.empty())
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(way[0])];
            bool drop = false;
            for (const s32 w : way)
            {
                drop = drop || nav.Edges()[static_cast<std::size_t>(w)].mKind == EdgeKind::eFall;
            }
            const bool left = nav.Nodes()[e.mTo].mX < nav.Nodes()[e.mFrom].mX || (nav.Nodes()[e.mTo].mX == nav.Nodes()[e.mFrom].mX && e.mLeft);
            return TaskStep::Do(Prim::Wait(6, static_cast<u32>(left ? Btn::eLeft : Btn::eRight) | (drop ? static_cast<u32>(Btn::eRun) : 0u)));
        }
        return TaskStep::Do(Prim::Wait(6, mineX < me->mX ? Btn::eLeft : Btn::eRight));
    }
    return std::nullopt;
}

// Into the flying mine, while it is there (AE, saving them: held short of it while its blast would reach Abe).
std::optional<TaskStep> ClearSligTask::WalkIntoTheFlyingMine(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const SligAt*& me = clearing.mMe;

    // Into the flying mine, while that is there
    if (mMine != 0 && mMineFrames < 900)
    {
        for (const BombCycle::Seen& bomb : world.mBombs)
        {
            if (bomb.mId == mMine)
            {
                mMineFrames += 6;
                // (AE, saving them, with the mine between the Slig and Abe: held 80 short of it while its blast would reach him,
                // so that it comes onto the Slig at the end of its round away from him. AirExplosion's last and widest damage
                // box is 60 either side of the mine at scale 1 (AirExplosion::VUpdate, frame 6), against his bounding box; the
                // mine goes off where it touches the Slig (MovingBomb::HitObject). The Barracks' path 5, Abe at 2212,1760 and
                // #10900 rounding 2125..2175: at 2175 its blast reaches 2235, over him.)
                const s32 bx = bomb.mX / 256;
                const AbeState& abe = bot.Abe();
                if (bot.IsAe() && bot.SavesMudokons() && (me->mX < bx) != (abe.mX < bx))
                {
                    const bool reaches = abe.mX > bx ? bx + 60 >= abe.mBoxX1 - 4 : bx - 60 <= abe.mBoxX2 + 4;
                    if (reaches && std::abs(me->mX - bx) <= 80)
                    {
                        mMineFrames -= 5;
                        return TaskStep::Do(Prim::Wait(1));
                    }
                }
                return TaskStep::Do(Prim::Wait(6, bx > me->mX ? Btn::eRight : Btn::eLeft));
            }
        }
    }
    return std::nullopt;
}

// Slogs up on platforms over the Slig, on its screen, are called with "Here boy" to come down to be shot.
std::optional<TaskStep> ClearSligTask::CallDownTheSlogsOnTheirPlatforms(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;

    // (Slogs up on their platforms over it, on its screen: "Here boy", and they come down to it, to be shot.
    // Zulag 12: "kill the Slogs, calling 'Here boy' if they're still on the upper platforms".)
    // (before what it shoots: a Slig far off along its floor kept it shooting at nothing)
    bool slogLevel = false;
    for (const SlogAt& slog : world.mSlogs)
    {
        slogLevel = slogLevel || (!me->mHalf && std::abs(slog.mY - me->mY) <= 45 && std::abs(slog.mX - me->mX) < 600);
    }
    if (mHereBoys < 24 && mFrames == 0 && !slogLevel)
    {
        for (const SlogAt& slog : world.mSlogs)
        {
            if (!me->mHalf && std::abs(slog.mX - me->mX) < 600 && std::abs(slog.mY - me->mY) <= 200 && std::abs(slog.mY - me->mY) > 45 && nav.CameraOf(slog.mX, slog.mY - 5) == nav.CameraOf(me->mX, me->mY - 5))
            {
                // (along under them first: "Go left and kill the Slogs")
                if (std::abs(slog.mX - me->mX) > 150 && mHereWalk++ < 200)
                {
                    return TaskStep::Do(Prim::Wait(6, slog.mX < me->mX ? Btn::eLeft : Btn::eRight));
                }
                if (mHereBoys++ == 0)
                {
                    bot.Log("Slogs up over the Slig: \"Here boy\"");
                }
                mShootFrames = 0;
                // (a press, then the wait for it to be heard: held, it is said once)
                if (mHereBoys % 2 == 1)
                {
                    return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
                }
                return TaskStep::Do(Prim::Wait(40));
            }
        }
    }
    return std::nullopt;
}

// Shoots what it can get at on its floor, then chants again and it bursts (AO, saving them: not with a Mudokon in the
// line).
std::optional<TaskStep> ClearSligTask::ShootWhatItCanGetAtOnItsFloor(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& entity = clearing.mEntity;
    const SligAt*& me = clearing.mMe;

    // Shoot what it can get at on its floor, then chant again and it bursts
    s32 targetX = 0;
    if (mShootFrames < 1200 && Target(world, *me, mShootIt ? entity : nullptr, targetX, true, &nav))
    {
        mShootFrames += 6;
        // (onto its screen first: a shot stops at the edge of the screen shown)
        if (nav.CameraOf(me->mX, me->mY - 5) != nav.CameraOf(targetX, me->mY - 5))
        {
            return TaskStep::Do(Prim::Wait(6, targetX < me->mX ? Btn::eLeft : Btn::eRight));
        }
        // (AO, saving them: not with a Mudokon between it and what it shoots: the shot takes the Mudokon, ducked or not
        // (AO Bullet::ShootObject). Held, facing it, till what it shoots comes nearer than the Mudokon. RuptureFarms'
        // path 16: Slig#7011 taken over at 6434,313 shot at Slig#7012 at 6734 past the scrubbing Mudokon#7006 at
        // 6685, which died each time; #7012's beat comes to 6584.)
        if (!bot.IsAe() && bot.SavesMudokons() && mAoMudHolds < 900 && AoMudInLine(world, *me, targetX, mShootIt ? mEntity : 0))
        {
            if (mAoMudHolds == 0)
            {
                bot.Log("a Mudokon between the Slig at " + std::to_string(me->mX) + " and what it shoots at " + std::to_string(targetX) + ": held till that comes nearer");
            }
            mAoMudHolds += 6;
            mShootFrames -= 6;
            const u32 aim = AsSlig(*me, &targetX);
            return TaskStep::Do(Prim::Wait(6, aim == Btn::eThrow ? 0u : aim));
        }
        const u32 hold = ShootLevel(world, *me, targetX, 6);
        return TaskStep::Do(Prim::Wait(6, hold));
    }
    return std::nullopt;
}

// AO, saving them: a lever that drops Sligs alive onto its floor is kept at for the next.
std::optional<TaskStep> ClearSligTask::KeepAtTheLeverThatDropsSligs(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const SligAt*& me = clearing.mMe;

    // (AO, saving them: a lever that drops Sligs alive onto its floor: kept at it for the next, DropStep)
    TaskStep dropped = TaskStep::Done();
    if (mDropLever != 0 && DropStep(bot, *me, dropped))
    {
        return dropped;
    }
    return std::nullopt;
}

} // namespace BotAe
