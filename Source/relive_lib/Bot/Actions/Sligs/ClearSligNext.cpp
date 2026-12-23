#include <cmath>
#include "../TaskBase.hpp"
#include "ClearSlig.hpp"
#include "../../Moves/GoTo.hpp"
#include "SligLock.hpp"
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

TaskStep ClearSligTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* entity = mAmbush ? nullptr : world.Find(mEntity);
    if (mAmbush)
    {
        if (mGaveUp || mCleared >= 1)
        {
            return TaskStep::Done();
        }
        // (to where he chants from first: out of the flying mine's reach and off the Slig's floor. The chant wakes a Slig
        // asleep, and the one of the Barracks' path 5, 25 from him on his floor at 1987, turned and shot him before he had
        // it; the walkthrough chants from the raised platform over it.)
        if (mPhase == 0 && mBackNode >= 0)
        {
            if (++mBackFrames > 900)
            {
                return TaskStep::Failed("never got to where to take the Slig over from");
            }
            if (!mGo && mBackFrames == 1)
            {
                mGo = GoToNode(mBackNode);
                mGo->NoBombSlig();
            }
            TaskStep go;
            if (!RunGo(mGo, bot, lastFailed, go))
            {
                return go;
            }
            if (go.mKind == TaskStep::Kind::eFailed)
            {
                return TaskStep::Failed("no way to where to take the Slig over from: " + go.mWhy, go);
            }
            if (abe.mMove != Move::eIdle)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", out of the flying mine's reach and off the Slig's floor: the chant");
            mBackNode = -1;
        }
        if (mPhase == 0)
        {
            mPhase = 2;
            mFrames = 0;
        }
    }
    else if (!entity || mGaveUp || mCleared >= 2)
    {
        return mInner->Next(bot, lastFailed);
    }
    // The lever of an open gate across his floor, with every Slig of that floor on the gate's far side: pulled at
    // once, it shuts the gate on them. (He has come down beside it for that, GoToTask.)
    if (entity && entity->mKind == EntityKind::eLever)
    {
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mStartClosed || f.mSwitch != entity->mSwitch || f.mSwitch <= 1 || f.mHalf != abe.mHalfScale || std::abs(f.mY1 - abe.mY) > 30 || world.Switch(f.mSwitch) != 0)
            {
                continue;
            }
            const s32 gateX = (f.mX1 + f.mX2) / 2;
            bool beyond = (entity->CentreX() - gateX) * (abe.mX - gateX) > 0;
            for (const SligAt& slig : world.mSligs)
            {
                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == abe.mHalfScale && std::abs(slig.mY - abe.mY) <= 30 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5))
                {
                    beyond = beyond && (slig.mX - gateX) * (abe.mX - gateX) < 0;
                }
            }
            if (beyond)
            {
                return mInner->Next(bot, lastFailed);
            }
        }
    }
    const s32 x = !entity ? abe.mX : entity->mLive ? entity->mLiveX : entity->CentreX();
    const s32 y = !entity ? abe.mY : entity->mLive ? entity->mLiveY : entity->mY2;
    const s32 cam = nav.CameraOf(x, y - 5);

    const SligAt* me = nullptr;
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mPossessed)
        {
            me = &slig;
        }
    }
    if (me)
    {
        // In the Slig: let go of the chant first
        if (mPhase != 3)
        {
            mPhase = 3;
            mFrames = 0;
            mShootFrames = 0;
            mLookOuts = 0;
            mLookOutWait = 0;
            mGo.reset();
            bot.Log("in the Slig at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
            // (AE, with every Mudokon to save: one taken where it woke, with teleporters on its floor, is sent round by them
            // to the Slig that keeps a Mudokon for good under an orb, as a raid is (RaidStep). The Mines' path 1: the Slig of
            // 812,1140 woke as he came out of the well onto the ledge of 1062,1240 and was burst there, and #33006 under the
            // Slig of 3012..3287 was given up. The walkthrough: "possess that Slig in the foreground. Have him go through the
            // same teleporter ... try to shoot the Slig in the foreground (down + O)".)
            if (mAmbush && !mMine && bot.IsAe() && bot.SavesMudokons() && RaidFromHere(nav, world, *me))
            {
                mRaid = true;
                mRaidLines.clear();
                mRaidLine = -1;
                bot.Log("it has teleporters on its floor, and a Slig keeps a Mudokon for good: sent round to shoot it");
            }
            return TaskStep::Do(Prim::Wait(45));
        }
        if (mRaid)
        {
            return RaidStep(bot, *me);
        }
        // (and before the lever or the Slig it is to shoot too, at either scale: the Scrabanian Temple's path 3, the lever of
        // 4009 lets the Slogs out of the kennel at the half-scale Slig, "Pull the lever to light the torch then start firing
        // like crazy to take out the rampaging hordes of Slogs coming at you")
        // (the Slogs on its level near it first, while it is up there with them: Zulag 12's woke on the ledge at
        // 862,880, by the platforms at 859 the two that kept the well out were on, and down by the lock it was
        // under them)
        // (AO: a kennel lets out up to 33, the Rupture Farms return's path 18: longer at it; and up to 99 and then 24 more,
        // the Rupture Farms return's path 11's two kennel levers: longer still)
        if (mAmbush && !mMine && !mLockTried && mSlogShots < (nav.Input().mIsAe ? 1500 : 30000) && !(mSetSlog != 0 && mSetPhase < 4))
        {
            const SlogAt* near = nullptr;
            for (const SlogAt& slog : world.mSlogs)
            {
                const s32 scale = me->mHalf ? 2 : 1;
                // (the Slog set on another and called back: from further, as it comes back from there)
                const s32 reach = mSetSlog != 0 ? 1200 : 600;
                if (std::abs(slog.mY - me->mY) * scale <= 45 && std::abs(slog.mX - me->mX) * scale < reach && (!near || std::abs(slog.mX - me->mX) < std::abs(near->mX - me->mX)))
                {
                    near = &slog;
                }
            }
            // (and for a while after one was last seen: one at the kennel's door drops out of sight a frame at a time, and
            // turned away then for the Slig it was to shoot, the Slig was the next one's)
            if (near)
            {
                mSlogLastX = near->mX;
                mSlogLastFrame = static_cast<s32>(abe.mFrame);
            }
            // (AO: stood where it faces one way for every kennel's Slog, Domain::AoKennelFixedFacing: it never turns, and shoots at what it is
            // shown with single shots, from whichever side. The Scrabanian Temple's path 1: at the mouth of the right kennel, 7 px in front of
            // where its Slogs come out, facing the left one, the Slog behind runs past and needs 23 frames to bite, the left one's 45, and a shot
            // takes 12.)
            bool fixedLeft = false;
            const bool fixed = !nav.Input().mIsAe && !mZoneKennels.empty() && Domain::AoKennelFixedFacing(world, mZoneKennels, me->mX, &fixedLeft);
            if (fixed && (near || (mSlogLastFrame >= 0 && static_cast<s32>(abe.mFrame) - mSlogLastFrame < 60)))
            {
                if (mFixedTold != me->mX)
                {
                    mFixedTold = me->mX;
                    bot.Log("the Slig stands at " + std::to_string(me->mX) + " facing " + (fixedLeft ? "left" : "right") + ": every kennel's Slog needs more frames to bite than a shot takes, no turning");
                }
                mFireFrames = 0;
                if (me->mFacingLeft != fixedLeft)
                {
                    return TaskStep::Do(TurnPress(*me, fixedLeft));
                }
                return TaskStep::Do(near ? TapShot(*me) : Prim::Wait(2));
            }
            if (near || (mSlogLastFrame >= 0 && static_cast<s32>(abe.mFrame) - mSlogLastFrame < 60))
            {
                // (AO: the Slog set on another and called back, the Slig under a claw whose alarm lets Sligs out: led off that
                // screen first, away from the Slog that follows it, and shot there. Zulag 3's path 9: "Lead the Slog back to
                // the right and kill him. Do NOT fire in the Commando room!")
                if (mSetSlog != 0 && mAlarmLeads < 600 && Domain::OnAlarmCam(nav, world, me->mX, me->mY))
                {
                    if (mAlarmLeads++ % 150 == 0)
                    {
                        bot.Log("the Slig leads the Slog off the claw's screen before it shoots");
                    }
                    const bool away = near ? near->mX < me->mX : mSlogLastX < me->mX;
                    return TaskStep::Do(Prim::Wait(2, away ? Btn::eRight : Btn::eLeft));
                }
                if (mSlogShots == 0)
                {
                    bot.Log("Slogs on the Slig's level: shot first");
                }
                // (AO: none in sight now: not fired at nothing, stood ready, so that it can turn at once for the next. Two
                // kennels either side: "shoot the Slog coming in from the left with a SINGLE shot. Turn and shoot the Slog now
                // coming from behind you", the Rupture Farms return's path 11, the lever of 113. Still firing left at the one
                // it had shot, it turned for the one from the right too late and that one got it.)
                if (!near && !nav.Input().mIsAe)
                {
                    mFireFrames = 0;
                    // (and turned already to a kennel still letting them out on the other side from the one it shot: they
                    // come out one at a time, the game's count of Slogs being for them all, and the next from the other. The
                    // same lever: from the kennel of 1683, 190 off, the Slog was on it before it had turned.)
                    s32 otherX = 0;
                    const bool lastLeft = mSlogLastX < me->mX;
                    // (or one there not set going yet: the second kennel by the lever of 113 has a timer of its own, 30
                    // frames, and its first Slog came out as the Slig was still turning for it, rf/exp/br_s3.txt)
                    const s32 otherSide = lastLeft ? 1 : -1;
                    if ((KennelGoing(world, *me, &otherX, otherSide) || KennelOnSide(world, *me, otherSide)) && me->mFacingLeft != (otherSide < 0))
                    {
                        return TaskStep::Do(TurnPress(*me, otherSide < 0));
                    }
                    return TaskStep::Do(Prim::Wait(2));
                }
                const bool left = mSlogLastX < me->mX;
                // (AO: one that is not coming at it, a kennel set going close on its other side: first away from the kennel,
                // towards the one that waits, so that what the kennel lets out has as far to run once that one is shot,
                // as the one shot is what lets the next out. The Rupture Farms return's path 11, camera 3: taken over at
                // 3612, 100 from the kennel of 3709, with the Slog waiting under the ledge at 3369; walked to 3362 first
                // by hand (rf/exp/br_k10.txt), it shot all 33.)
                s32 kennelX = 0;
                if (!nav.Input().mIsAe && near && near->mMotion != 2 && near->mMotion != 7 && std::abs(near->mX - me->mX) > 120 &&
                    KennelGoing(world, *me, &kennelX, left ? 1 : -1) && std::abs(kennelX - me->mX) < 250)
                {
                    mFireFrames = 0;
                    if (me->mFacingLeft != left)
                    {
                        return TaskStep::Do(TurnPress(*me, left));
                    }
                    return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
                }
                if (me->mFacingLeft != left)
                {
                    // (AO: pressed only while it stands, and let go while it turns or ends what it was at: held on to the turn's
                    // end, the press is a step that way. The Rupture Farms return's path 11: turned from the lever of 114 to
                    // the Slogs with right held through the pull and the turn, it stepped towards them instead of shooting and
                    // the first got it.)
                    // (and held through a lever's pull, to turn the moment it is done: TurnPress)
                    if (!nav.Input().mIsAe)
                    {
                        return TaskStep::Do(TurnPress(*me, left));
                    }
                    return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
                }
                return TaskStep::Do(nav.Input().mIsAe ? Prim::Wait(2, Btn::eThrow) : Fire(world, *me));
            }
            // (AO: and while a kennel by it that its lever set going still has Slogs to let out: held there facing it, not on
            // to the next lever nor burst, in the gaps between them. The Rupture Farms return's path 11: on to the lever of 113
            // with the kennel of 99 at 2660 still letting them out, the Slig was got from behind there by those that came on.)
            s32 kennelX = 0;
            // (the one on the other side from the Slog it shot last first, as above)
            const s32 otherSide = mSlogLastFrame < 0 ? 0 : mSlogLastX < me->mX ? 1 : -1;
            if (!nav.Input().mIsAe && (KennelGoing(world, *me, &kennelX, otherSide) || KennelGoing(world, *me, &kennelX)))
            {
                if (mLeverShotAt != -2 - kennelX)
                {
                    mLeverShotAt = -2 - kennelX;
                    bot.Log("the Slig holds facing the Slog kennel at " + std::to_string(kennelX) + " till it has let them all out");
                }
                mSlogShots += 1;
                const bool left = kennelX < me->mX;
                // (not turned for a kennel of a stand that faces one way for all of them)
                bool stoodLeft = false;
                if (!mZoneKennels.empty() && Domain::AoKennelFixedFacing(world, mZoneKennels, me->mX, &stoodLeft))
                {
                    return TaskStep::Do(me->mFacingLeft == stoodLeft ? Prim::Wait(2) : TurnPress(*me, stoodLeft));
                }
                return TaskStep::Do(me->mFacingLeft == left ? Prim::Wait(2) : TurnOrShoot(world, *me, left));
            }
            // (AO, walked into the kennels' zone: held there, whichever the way it faces, while a kennel of it is not spent: their switch is on a few
            // frames after the Slig is in, and till then none is going. The Scrabanian Temple's path 1: stepped over the screen's edge onto the zone's
            // last cell it was at once in the burst below, "chant", and out of the Slig before a Slog came.)
            bool unspent = false;
            for (const s32 k : mZoneKennels)
            {
                const std::size_t i = static_cast<std::size_t>(k);
                unspent = unspent || !(i < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[i]);
            }
            if (!nav.Input().mIsAe && unspent && mZoneCell == 0)
            {
                bool stoodLeft = false;
                if (Domain::AoKennelFixedFacing(world, mZoneKennels, me->mX, &stoodLeft) && me->mFacingLeft != stoodLeft)
                {
                    return TaskStep::Do(TurnPress(*me, stoodLeft));
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            // (AO: the Slog set on the other Slig, called back and not here yet: waited for, to be shot as it comes, not left
            // loose after him. Zulag 2's path 10: burst at once, the Slog came after him from 3337 and drove him up onto the
            // ledge over and over.)
            if (mSetSlog != 0 && mSetPhase == 4 && mLever == 0 && mShootSlig == 0 && mSetFrames < 900)
            {
                mSetFrames += 2;
                if (mSetFrames % 300 == 0)
                {
                    return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            // (AO: one awake off along its level, out of its shot: "Here boy" from where it stands, and it comes to the Slig
            // (AO Slog::Brain_1_Idle: it listens to whoever says it), to be shot as it comes. The Paramonian Temple's path 1:
            // the Slog of 2526 ran after him onto the screen before, and left loose there it met him at the foot of the well
            // at 1389 over and over.)
            if (!nav.Input().mIsAe && mSetSlog == 0 && mFarCalls < 600)
            {
                // (and only one it could walk to along its floors: not one in a pen or on a floor of its own)
                bool far = false;
                const s32 meAt = nav.NodeAt(me->mX, me->mY, me->mHalf, 30);
                for (const SlogAt& slog : world.mSlogs)
                {
                    // (the nearest cell of its level: one off a screen's edge stands in the gap between the cells of two
                    // screens, as the one at 640 between 615 and 1264)
                    s32 slogAt = -1;
                    for (std::size_t c = 0; c < nav.Nodes().size(); c++)
                    {
                        const NavNode& n = nav.Nodes()[c];
                        if (n.mHalf == me->mHalf && std::abs(n.mY - slog.mY) <= 30 && std::abs(n.mX - slog.mX) <= 100 &&
                            (slogAt < 0 || std::abs(n.mX - slog.mX) < std::abs(nav.Nodes()[slogAt].mX - slog.mX)))
                        {
                            slogAt = static_cast<s32>(c);
                        }
                    }
                    std::vector<s32> way;
                    far = far || (!slog.mAsleep && meAt >= 0 && slogAt >= 0 && std::abs(slog.mY - me->mY) * (me->mHalf ? 2 : 1) <= 45 &&
                                  nav.FindPath(meAt, slogAt, Domain::SligWays(nav, world, false), way));
                }
                if (far)
                {
                    if (mFarCalls == 0)
                    {
                        bot.Log("a Slog awake off along the Slig's level: \"Here boy\", to be shot as it comes");
                    }
                    mFarCalls += 2;
                    if (mFarCalls % 120 == 2)
                    {
                        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
                    }
                    return TaskStep::Do(Prim::Wait(2));
                }
            }
        }
        // (AO: a Slig lock that shuts away the Slog to set on another: its code said first, and the Slig kept for the Slog
        // (LockFirst). Zulag 3's path 9: "go to the voice print machine and once again say "hi" and repeat the VPIC to turn
        // off the energy field. Call the Slog")
        if (mLockFirst != 0 && !mLockFirstTried)
        {
            mLockFirstTried = true;
            const Entity* lock = world.Find(mLockFirst - 1);
            if (lock && world.Switch(lock->mSwitch) == 0 && mTaking != 0)
            {
                bot.Log("the Slig is his: to SligLock#" + std::to_string(lock->mId) + " for its code first, for the Slog behind it");
                auto lockTask = std::make_unique<SligLockTask>(lock->mId, mTaking, 0u, bot.AbeNode() >= 0 ? bot.AbeNode() : 0);
                // (the Slog behind it not shot as it comes onto the lock's screen: it shot the one asleep at 2602)
                lockTask->SpareSlogs();
                mLockTask = std::move(lockTask);
                mLockId = lock->mId;
            }
        }
        if (mLockFirst != 0 && mLockTask)
        {
            const Entity* lock = world.Find(mLockId);
            TaskStep step = TaskStep::Done();
            if (lock && world.Switch(lock->mSwitch) == 0)
            {
                step = mLockTask->Next(bot, lastFailed);
            }
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return step;
            }
            bot.Log(lock && world.Switch(lock->mSwitch) != 0 ? "the Slig lock is open: on with the Slig" : "the Slig lock was not opened");
            mLockTask.reset();
        }
        if (mLever != 0 || mShootSlig != 0 || mLiftReturning || mZoneCell != 0)
        {
            return LeverStep(bot, *me);
        }
        // (the Slig that woke: to a shut Slig lock near it first, and its code said)
        if (mAmbush && !mMine && !mLockTried)
        {
            mLockTried = true;
            const Entity* best = nullptr;
            for (const Entity& lock : world.mEntities)
            {
                if (lock.mKind == EntityKind::eSligLock && lock.mSwitch > 1 && world.Switch(lock.mSwitch) == 0 && world.mLockCodes.count(lock.mId) != 0 && lock.mHalf == me->mHalf && std::abs(lock.CentreX() - me->mX) < 900 && std::abs(lock.mY2 - me->mY) < 200)
                {
                    best = &lock;
                }
            }
            const Entity* mine = nullptr;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == me->mHalf && (!mine || std::abs(e.CentreX() - me->mX) < std::abs(mine->CentreX() - me->mX)))
                {
                    mine = &e;
                }
            }
            if (best && mine)
            {
                bot.Log("the Slig that woke is his: to SligLock#" + std::to_string(best->mId) + " for its code first");
                mLockTask = std::make_unique<SligLockTask>(best->mId, mine->mId, 0u, bot.AbeNode() >= 0 ? bot.AbeNode() : 0);
                mLockId = best->mId;
            }
        }
        // (open: the Slig is kept for what it shoots after, not burst by the lock's task)
        if (mLockTask && mLockId != 0 && world.Find(mLockId) && world.Switch(world.Find(mLockId)->mSwitch) != 0)
        {
            bot.Log("the Slig lock is open: on with the Slig");
            mLockTask.reset();
        }
        if (mLockTask)
        {
            const TaskStep step = mLockTask->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return step;
            }
            bot.Log(step.mKind == TaskStep::Kind::eDone ? "the Slig lock is open" : "the Slig lock was not opened");
            mLockTask.reset();
        }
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
        // (AO, saving them: a lever that drops Sligs alive onto its floor: kept at it for the next, DropStep)
        TaskStep dropped = TaskStep::Done();
        if (mDropLever != 0 && DropStep(bot, *me, dropped))
        {
            return dropped;
        }
        mFrames += 20;
        if (mFrames > 600)
        {
            return TaskStep::Failed("the Slig wouldn't burst");
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    if (mPhase == 3)
    {
        // It is gone: back in Abe, when he has come round
        if (abe.mMove != Move::eIdle && ++mFrames < 700)
        {
            return TaskStep::Do(Prim::Wait(10));
        }
        mPhase = 0;
        mCleared++;
        mRaid = false;
        // (one gone with the lever it was to pull not pulled yet: not done, the plan's next steps need that lever. The Rupture
        // Farms return's path 18 from the Stock Yards: ground up by the saw of 6667 on its way to lever 84, the take-over was
        // taken for done, and he went back and forth between paths 18 and 19 to the end.)
        // (AE: and one gone with the mine it was walked onto still there: the same)
        // (AO, saving them: and one gone with the Slig it was to shoot still about: the same. Scrabania's path 1: walked off the
        // ledge of 3487,317 it went down the pit past the floor of 696; "done", and the hoist down onto the beat of Slig#2005, alive,
        // was the way out, a23.)
        const std::string undone = mAmbush ? Undone(world, !bot.IsAe() && bot.SavesMudokons()) : std::string();
        if (!undone.empty())
        {
            return TaskStep::Failed("the Slig was gone before it " + undone, FailWhy::eOther);
        }
        if (mAmbush)
        {
            bot.Log(mMine ? "the Slig is gone, into the flying mine or burst" : "the Slig that woke is gone");
            return TaskStep::Done();
        }
        mInner = mMake();
        bot.Log("the Slig watching " + mInner->Name() + " is gone");
        return Next(bot, "");
    }

    if (mSortie > 0 && mSortie < 5 && mPhase == 0 && !mAmbush)
    {
        return Sortie(bot, lastFailed, x, y, entity->mHalf);
    }
    const SligAt* slig = mAmbush ? nullptr : Watcher(nav, world, x, y, entity->mHalf);
    if (mPhase == 0 && slig)
    {
        // Behind its back: its beat is known, and it can't be where it sees the thing before Abe has got there
        // and done with it
        s32 camX1 = x;
        s32 camX2 = x;
        while (camX1 > x - 2000 && nav.CameraOf(camX1 - 25, y - 5) == cam)
        {
            camX1 -= 25;
        }
        while (camX2 < x + 2000 && nav.CameraOf(camX2 + 25, y - 5) == cam)
        {
            camX2 += 25;
        }
        s32 left = 100000;
        for (const SligAt& other : world.mSligs)
        {
            if (!other.mAsleep && !other.mPossessed && other.mHalf == entity->mHalf && std::abs(other.mY - y) <= 45 && std::abs(nav.AlongX(other.mX, other.mHalf) - nav.AlongX(x, other.mHalf)) < 450)
            {
                left = std::min(left, Domain::FramesUntilSees(nav, other, x, camX1 - 25, camX2 + 25));
            }
        }
        s32 need = std::abs(abe.mX - x) * 10 / (entity->mHalf ? 12 : 24) + 40;
        // (and out of its sight again after, where there is somewhere near to be: at a run, and 40 for the climb
        // or the jump up. The Barracks' path 9: its three locks one after the other left him at the last of
        // them as the Slig came back.)
        if (bot.IsAe() && !mBehind)
        {
            const s32 use = Domain::UseNode(nav, *entity, nullptr);
            const s32 haven = use >= 0 ? Haven(nav, bot.EdgeCostFn(false, false, true), use) : -1;
            if (haven >= 0)
            {
                need += std::abs(nav.Nodes()[haven].mX - x) * 10 / (entity->mHalf ? 30 : 60) + 40;
            }
        }
        if (std::abs(abe.mY - y) <= 45 && abe.mHalfScale == entity->mHalf && left >= need)
        {
            if (!mBehind)
            {
                mBehind = true;
                bot.Log("the Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " can't see " + mInner->Name() + " for " + std::to_string(left) + " frames, " + std::to_string(need) + " are needed: behind its back");
            }
            slig = nullptr;
        }
        else if (mBehind)
        {
            // (begun: seen through)
            slig = nullptr;
        }
    }
    // Unseen it watches nothing
    // (and with the power used for this very thing: for as long as it lasts)
    if (mPhase == 0 && world.mInvisible && (mPerch == 0 || mPerch == 5))
    {
        slig = nullptr;
    }
    // With the power to go unseen in hand, or its rings on their way: used as late as can be. It lasts some 440
    // frames, and what the Mudanchee trial has him do unseen takes all of them. So to the last cell of the way
    // that is off the Slig's level, there until its back is turned for long enough, then on to the last cell
    // before its beat and unseen from there.
    if (mPhase == 0 && (slig || mPerch != 0) && mPerch != 5 && entity)
    {
        const auto release = [&]()
        {
            bot.HoldInvis(false);
            mHeld = nullptr;
            mGo.reset();
            mPerch = 5;
        };
        if (mPerch == 0)
        {
            const s32 useNode = Domain::UseNode(nav, *entity, nullptr);
            std::vector<s32> way;
            mPerchNode = -1;
            mFootNode = bot.AbeNode();
            if ((world.mInvisCharge || world.mInvisComing) && !world.mInvisible && slig->mBeatMax > slig->mBeatMin && bot.AbeNode() >= 0 && useNode >= 0 &&
                std::abs(abe.mY - slig->mY) > 45 && nav.FindPath(bot.AbeNode(), useNode, bot.EdgeCostFn(), way))
            {
                s32 frames = 0;
                for (s32 edge : way)
                {
                    const NavEdge& e = nav.Edges()[edge];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    const bool level = to.mHalf == slig->mHalf && std::abs(to.mY - slig->mY) <= 45;
                    // (it turns a cell and a half short of the ends of its zone: measured, at 1437 and 1637 in
                    // a zone from 1400 to 1676)
                    if (level && to.mX >= slig->mBeatMin + 30 && to.mX <= slig->mBeatMax - 30)
                    {
                        break;
                    }
                    // (measured: a hoist is 60 frames, a hop with the turn to it 40, a cell walked 9)
                    const s32 cells = std::max(1, std::abs(to.mX - nav.Nodes()[e.mFrom].mX) / NavGraph::GridStep(to.mHalf));
                    frames += e.mKind == EdgeKind::eHoistUp ? 60 : e.mKind == EdgeKind::eHop ? 40 : e.mKind == EdgeKind::eWalk ? 9 * cells : 2 * Domain::RunFrames(nav, e);
                    if (level)
                    {
                        mPerchNode = e.mTo;
                        mPerchFrames = frames;
                    }
                    else if (mPerchNode < 0)
                    {
                        mFootNode = e.mTo;
                        frames = 0;
                    }
                }
            }
            if (mPerchNode < 0)
            {
                mPerch = 5;
            }
            else
            {
                bot.HoldInvis(true);
                mHeld = &bot;
                mPerch = 1;
                mPerchWaits = 0;
                mGo = GoToNode(mFootNode);
                bot.Log("the power to go unseen is kept until " + std::to_string(nav.Nodes()[mPerchNode].mX) + "," + std::to_string(nav.Nodes()[mPerchNode].mY) + ", the last cell before the Slig's beat (" + std::to_string(slig->mBeatMin) + " to " + std::to_string(slig->mBeatMax) + "): to " +
                        std::to_string(nav.Nodes()[mFootNode].mX) + "," + std::to_string(nav.Nodes()[mFootNode].mY) + " first");
            }
        }
        if (mPerch == 1 || mPerch == 3)
        {
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                bot.Log("not got there: " + step.mWhy);
                release();
            }
            else
            {
                mPerch++;
            }
        }
        if (mPerch == 2)
        {
            // Until it can't see that cell for as long as the way there and the chant take
            const NavNode& perch = nav.Nodes()[mPerchNode];
            s32 perchX1 = perch.mX;
            s32 perchX2 = perch.mX;
            const s32 perchCam = nav.CameraOf(perch.mX, perch.mY - 5);
            while (perchX1 > perch.mX - 2000 && nav.CameraOf(perchX1 - 25, perch.mY - 5) == perchCam)
            {
                perchX1 -= 25;
            }
            while (perchX2 < perch.mX + 2000 && nav.CameraOf(perchX2 + 25, perch.mY - 5) == perchCam)
            {
                perchX2 += 25;
            }
            const SligAt* watcher = slig ? slig : Watcher(nav, world, x, y, entity->mHalf);
            // (it sees him there when it is on that screen and faces him. It walks 2.7 pixels a frame and is some
            // 10 frames turning: measured.)
            s32 left = 0;
            if (watcher)
            {
                const s32 turnLo = watcher->mBeatMin + 37;
                const s32 turnHi = watcher->mBeatMax - 37;
                const bool perchLeft = perch.mX < watcher->mX;
                if (watcher->mFacingLeft == perchLeft)
                {
                    // Coming this way: when it is on his screen
                    left = perchLeft ? std::max(0, watcher->mX - (perchX2 + 25)) * 10 / 27 : std::max(0, (perchX1 - 25) - watcher->mX) * 10 / 27;
                }
                else if (perchLeft)
                {
                    left = (std::max(0, turnHi - watcher->mX) + std::max(0, turnHi - (perchX2 + 25))) * 10 / 27 + 10;
                }
                else
                {
                    left = (std::max(0, watcher->mX - turnLo) + std::max(0, (perchX1 - 25) - turnLo)) * 10 / 27 + 10;
                }
            }
            // (and the chant: he is unseen some 15 frames into it)
            const s32 need = mPerchFrames + 25;
            // (and the rings there by then)
            if (!watcher || left < need || !world.mInvisCharge)
            {
                if (++mPerchWaits > 900)
                {
                    bot.Log("the Slig's back was never turned for long enough: unseen from here");
                    release();
                }
                else
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            else
            {
                bot.Log("the Slig can't see " + std::to_string(perch.mX) + "," + std::to_string(perch.mY) + " for " + std::to_string(left) + " frames, " + std::to_string(need) + " are needed: there now");
                mPerch = 3;
                mGo = GoToNode(mPerchNode);
                mGo->SetHurry(true);
                TaskStep step;
                if (!RunGo(mGo, bot, lastFailed, step))
                {
                    return step;
                }
            }
        }
        if (mPerch == 4)
        {
            // (its rings still on their way to him)
            if (!world.mInvisible && world.mInvisComing && !world.mInvisCharge && ++mPerchWaits < 300)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!world.mInvisible && world.mInvisCharge && ++mPerchWaits < 1100)
            {
                return TaskStep::Do(Prim::Wait(1, Btn::eChant));
            }
            // (on his feet again first: what comes next is a run from a stand)
            // (the chant's own motion shows a frame or two after the button)
            if (world.mInvisible && (++mPerchStand <= 3 || abe.mMove != Move::eIdle || !abe.Settled()) && mPerchStand < 60)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("unseen from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
            release();
            return mInner->Next(bot, "");
        }
        if (mPerch == 5 && world.mInvisible)
        {
            slig = nullptr;
        }
    }
    if (mPhase == 0)
    {
        if (!slig)
        {
            return mInner->Next(bot, lastFailed);
        }
        // No chanting with a security orb on the screen
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        // (nor with a Glukkon on it: the chant takes the Glukkon before any Slig, Abe::FindObjectToPossess. Zulag 9's
        // third executive office: he chanted at the Slig under 1637,879 for 2400 frames in the Glukkon.)
        for (const GlukkonAt& g : world.mGlukkons)
        {
            orb = orb || (!g.mPossessed && nav.CameraOf(g.mX, g.mY - 5) == cam);
        }
        const s32 sligY = slig->mY;
        const bool half = slig->mHalf;
        const NavGraph* graph = &nav;
        // (AO, saving them: nor on the level of another Slig awake on that screen, ChantSeenBy: it shoots him as he chants. The
        // Stock Yards' path 1, Secret B: down off the Mudokons' floor to 5722,1276 to chant at the Slig of 1174, shot there by the
        // one of the floor of 1276 across the pit, every try.)
        std::vector<SligAt> others;
        for (const SligAt& o : !bot.IsAe() && bot.SavesMudokons() ? world.mSligs : NoneOf<SligAt>())
        {
            if (&o != slig)
            {
                others.push_back(o);
            }
        }
        const auto spot = [graph, cam, sligY, half, others](s32 n)
        {
            const NavNode& node = graph->Nodes()[n];
            return node.mHalf == half && std::abs(node.mY - sligY) > 45 && graph->CameraOf(node.mX, node.mY - 5) == cam && !GoToTask::ChantSeenBy(*graph, others, node);
        };
        // Only a spot close by: a long way round leads past whatever else is about
        // (and not with the power to go unseen in hand: the chant would spend that and take no Slig)
        std::vector<s32> way;
        bool close = !orb && !world.mInvisCharge && !world.mInvisComing && !world.mInvisible && bot.AbeNode() >= 0 && nav.FindPath(bot.AbeNode(), spot, bot.EdgeCostFn(), way);
        for (s32 edge : way)
        {
            close = close && std::abs(nav.Nodes()[nav.Edges()[edge].mTo].mX - x) < 600;
        }
        std::function<bool(s32)> raidSpot;
        // With the power to go unseen in hand, and on the Slig's own level (no place off it to keep it for):
        // unseen from where he stands, and the thing done so. The Barracks' path 9: the ring of its first
        // ghost lock is what the other two are slapped under.
        if ((world.mInvisCharge || world.mInvisComing) && !world.mInvisible && mPerch != 4)
        {
            bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + ", and the power to go unseen is in hand: unseen from here");
            mPerch = 4;
            mPerchWaits = 0;
            return Next(bot, "");
        }
        if (close)
        {
            mGo = std::make_unique<GoToTask>("out of the Slig's sight", spot);
        }
        else if (FindRaid(bot, raidSpot))
        {
            // Another Slig, one that can be got at, and teleporters from its floor
            mRaid = true;
            mRaidLines.clear();
            mRaidLine = -1;
            mGo = std::make_unique<GoToTask>("to where another Slig can be taken over", raidSpot);
        }
        else
        {
            // A shadow on its own floor is no good. Measured: IsInInvisibleZone is false for anyone while Abe
            // chants, so a Slig that faces him on his screen and floor shoots, panicking or not. It panics at
            // the chant, runs off the screen and shoots on its way back, about 2 frames before the 90 + 30
            // frames of chanting with it on screen are up.
            // Not taken over, then: out to the thing while the Slig is off the screen, from right by it. Not where
            // its beat is all on that screen: it is never off it. (Zulag 9's first screen, the lever of 174 on the
            // floor a Slig walks between 512 and 576 for good: waited for 6000 frames, then pulled, and shot.)
            const s32 thingCam = nav.CameraOf(x, y - 5);
            // (AE, saving them: one of the other scale, a floor behind, while he is not yet on the thing's floor: on to it,
            // the timing behind its back is for when he is there. Bonewerkz' Secret 22: the half-scale Slig of 442..595,430
            // behind the two of 562 and 687,360, refused from the raid's cell of 756,328: "when the remaining rear Slig goes
            // left, walk to the left Mudokon, say Sorry".)
            if (bot.IsAe() && bot.SavesMudokons() && slig->mHalf != entity->mHalf && (std::abs(abe.mY - y) > 45 || abe.mHalfScale != entity->mHalf))
            {
                return mInner->Next(bot, lastFailed);
            }
            if (mSortie == 0 && slig->mBeatMax > slig->mBeatMin && nav.CameraOf(slig->mBeatMin, slig->mY - 5) == thingCam && nav.CameraOf(slig->mBeatMax, slig->mY - 5) == thingCam)
            {
                return TaskStep::Failed("a Slig that can't be taken over watches " + mInner->Name() + " and never leaves its screen", FailWhy::eOther, FailFlag::kNeverLeavesItsScreen);
            }
            const s32 use = bot.IsAe() && mSortie == 0 ? Domain::UseNode(nav, *entity, nullptr) : -1;
            // (by the map, with the gates as they will be once the thing is used: what else makes a move dear
            // or barred is for when it is made)
            const s32 own = entity->mSwitch;
            mSortieNode = use >= 0 ? Haven(nav, [&nav, &world, own](const NavEdge& e) -> s32
                                           {
                                               s32 gate = 0;
                                               s32 open = 0;
                                               if (nav.Condition(e, &gate, &open) && (gate == own ? world.Switch(gate) == open : world.Switch(gate) != open))
                                               {
                                                   return -1;
                                               }
                                               return e.mCost + 1;
                                           }, use)
                                   : -1;
            if (mSortieNode >= 0)
            {
                mSortie = 1;
                bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + " and can't be taken over: from " + std::to_string(nav.Nodes()[mSortieNode].mX) + "," + std::to_string(nav.Nodes()[mSortieNode].mY) + " while it is off the screen");
                return Sortie(bot, lastFailed, x, y, entity->mHalf);
            }
            bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + ", and there is nowhere near to chant from");
            mGaveUp = true;
            return mInner->Next(bot, lastFailed);
        }
        mPhase = 1;
        mFrames = 0;
        bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + ": taking it over first");
    }
    if (mPhase == 1)
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            // Nowhere to chant from: as before, by stealth alone
            bot.Log("no place to chant from: " + step.mWhy);
            mGaveUp = true;
            mPhase = 0;
            mInner = mMake();
            return mInner->Next(bot, "");
        }
        mPhase = 2;
        mFrames = 0;
    }
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    // (what the chant took was a Glukkon, not the Slig: no more of it)
    for (const GlukkonAt& g : world.mGlukkons)
    {
        if (g.mPossessed)
        {
            mGaveUp = true;
            mPhase = 0;
            return TaskStep::Failed("the chant took a Glukkon, not the Slig");
        }
    }
    // (AE, with Mudokons to save, the Slig the plan takes over awake and off his screen: the chant is let go of till it is back, and that wait is not
    // counted against the chant. It runs from a chant, and comes back. The Mines' path 10, the Slig of 938 that wakes as he
    // goes by it to the ledge of 1055,560: "possess the Slig in the background with you. If he runs off-screen, just wait for
    // him to come back and try again as soon as he shows himself.")
    // (AO: one that comes to him, ComesTo: the Rupture Farms return's path 7, Slig#9008 off the lift and along the floor of 1274 to
    // the screen of the ledge of 1464,1173 he waits on)
    if (((bot.IsAe() && bot.SavesMudokons()) || (!bot.IsAe() && (mComesTo || bot.SavesMudokons()) && mBackWait < 1200)) && mAmbush && mTaking != 0 && mBackWait < 3000)
    {
        bool targetHere = false;
        bool targetAbout = false;
        for (const SligAt& s : world.mSligs)
        {
            if (s.mId == mTaking && !s.mPossessed)
            {
                targetAbout = true;
                targetHere = nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5);
            }
        }
        const Entity* taking = world.Find(mTaking);
        if (!targetHere && taking && !taking->mGone && (targetAbout || taking->mLive || mBackWait > 0))
        {
            if (mBackWait == 0)
            {
                bot.Log("the Slig to take over is off the screen: waiting for it to come back");
            }
            mBackWait += 6;
            // (AO, saving them: the chant is kept up while it is off the screen. Abe::Motion_150_Chant picks the Slig 70 frames after the last frame
            // with none on his screen, and holds it 30 more on it, so it has to be on the screen for those 100 frames from where it comes on:
            // chanting from before it does, a beat that has it on for 108 frames takes it, begun as it comes on it is let go of 30 frames short.
            // The Stock Yards' path 1, Slig#8006 off 5378 to 5585 and back: let go of every pass, 2000 frames.)
            return TaskStep::Do(ChantWhileOff(bot.IsAe()) ? Prim::Wait(6, Btn::eChant) : Prim::Wait(6));
        }
    }
    // Chant while it is on this screen: it takes a couple of seconds of it being there
    const bool zulag10 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 10 && !mAmbush;
    // (the Brewery's Zulag 10 (path 10): the time the Slig is off his screen counted as it goes by. The Slig of the top
    // floor walks 2187..2850 over three screens, and from 2262,460 it was given up 1150 frames in, "never came", and he
    // went up onto its floor and was shot, three times each for #7001 and #8001. It runs from the chant and back, and is
    // taken on some of its passes only: 7200 of them, about 2.5 times as long. Seed 1 had it on its first pass by, seed 2
    // not in 2580 frames.)
    {
        bool hereNow = false;
        for (const SligAt& s : world.mSligs)
        {
            hereNow = hereNow || (!(s.mAsleep && mMine == 0 && (mTaking == 0 || s.mId != mTaking)) && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
        }
        mFrames += ChantWaitUnits(hereNow, zulag10);
    }
    // (AO, one the plan takes over: a second go at it. The Rupture Farms return's path 18 from the Stock Yards: the first
    // chant at Slig#11006 from 2313,215 ran 240 frames and ended with no Slig his, and the second was given up 137 frames in.)
    // (AE, saving them, the Barracks: as long. Block 1, the half-scale Sligs of 860..1061 under the cover of 912..1014: they
    // walk on and off the screen, and Slig#5009's chant from 1087,420 was given up at 400 with the Slig his 60 frames
    // later. "Possess the Sligs and kill them".)
    // (and the Brewery's path 15, Secret 27: the Slig of 1462..1770 taken over from the floor of 340 is on his screen only
    // for the right end of its beat and runs from the chant; at 400 it was given up twice and the trip with it, s27 build 11)
    const bool secret27 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 15;
    const s32 chantFor = secret27 ? 2000 : (!bot.IsAe() && mTaking != 0) || (bot.IsAe() && bot.SavesMudokons() && world.mBarracks) ? 800 : 400;
    if (mAmbush && mFrames > chantFor)
    {
        // (AO: and the chant let go of and seen out first. Once Abe::Motion_150_Chant has picked the Slig it takes it with
        // the chant let go of, 30 frames on: given up on then, the Slig was his as the plan went on without it, every walk
        // of the next step walked the Slig, and he stood at 2313,215 in his trance for good, "walk from 2313,215 stuck".
        // Taken, it is the Slig's run after all, above.)
        if (!bot.IsAe() && abe.mMotion == 150 && mFrames <= chantFor + 400)
        {
            if (mFrames <= chantFor + 20)
            {
                bot.Log("the Slig was not taken over: the chant let go of and seen out");
            }
            return TaskStep::Do(Prim::Wait(10));
        }
        return TaskStep::Failed("the Slig was not taken over");
    }
    if (mFrames > (zulag10 ? 7200 : 2400))
    {
        mGaveUp = true;
        mPhase = 0;
        mInner = mMake();
        bot.Log("the Slig never came to be taken over");
        return mInner->Next(bot, "");
    }
    bool here = false;
    const s32 abeCam = nav.CameraOf(abe.mX, abe.mY - 5);
    for (const SligAt& s : world.mSligs)
    {
        // (one asleep is taken over as well as one awake: only looked for where it is wanted)
        // (and one asleep that the plan takes over: Scrabania's path 8, the Slig asleep at 1528 chanted at from the background)
        if ((s.mAsleep && mMine == 0 && (mTaking == 0 || s.mId != mTaking)) || nav.CameraOf(s.mX, s.mY - 5) != abeCam)
        {
            continue;
        }
        here = true;
    }
    if (mAmbush && !here)
    {
        // (it isn't listed for a moment as it is taken: not given up on at once)
        // (and with no Slig on his screen to take over, what the take-over was for not done yet is a failure, not done: the
        // Slig to shoot is shot only when the game has it dead, not when it has walked off the screen. RuptureFarms' path 16:
        // Slig#7012 burst, "Take over Slig#7012 ... and shoot Slig#6005 with it" was done as #6005 walked off the screen, and
        // he walked into #6005 on the next crossing four times.)
        if (++mFloorFrames > 25)
        {
            const std::string undone = Undone(world, !bot.IsAe() && bot.SavesMudokons());
            if (!undone.empty())
            {
                return TaskStep::Failed("no Slig on his screen to take over, and none has " + undone);
            }
            // (AO, saving them: nor is the Slig the plan takes over, still about, done with: it was never his. RuptureFarms
            // return's path 16: "Take over Slig#2001 and burst it from 2538,213" with #2001 off his screen was done every 150
            // frames, and the plan that had it dead was made again to the frame cap, x5a.)
            const Entity* taken = !bot.IsAe() && bot.SavesMudokons() && mTaking != 0 ? world.Find(mTaking) : nullptr;
            if (taken && !taken->mGone && world.mFleechKilled.count(taken->mId) == 0)
            {
                return TaskStep::Failed("no Slig on his screen to take over: Slig#" + std::to_string(taken->mId) + " was never his");
            }
            return TaskStep::Done();
        }
        return TaskStep::Do(Prim::Wait(6));
    }
    // (AO, from a shadow on its own floor: begun only with its back to him. Walking towards him it shoots at the first Ohm,
    // shadow or not: Slig::Brain_Walking, "VIsFacingMe && kEventAbeOhm -> ToShoot". Once begun it is kept up: it is in its
    // panic by then.)
    if (mOwnFloor && here && abe.mMotion != 150)
    {
        for (const SligAt& s : world.mSligs)
        {
            const bool facesHim = s.mFacingLeft == (abe.mX < s.mX);
            // (or with its back turned, how long for not known: its next turn away is waited for. The pen's half is 47
            // frames, the take-over 100: begun 30 frames before its turn, he was shot at 5346,213, six times, a11.)
            if (s.mId == mTaking && !s.mPossessed && !s.mAsleep && std::abs(s.mY - abe.mY) <= 40 && (facesHim || !mSawItFace))
            {
                mSawItFace = mSawItFace || facesHim;
                if (mBackWaits++ == 0)
                {
                    bot.Log("the Slig of his floor faces him: the chant waits for its back");
                }
                if (mBackWaits > 600)
                {
                    return TaskStep::Failed("the Slig's back was never turned");
                }
                // (the wait counts for the frames it is, not the 20 of a chant's)
                mFrames = std::max(0, mFrames - 19);
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    // (the first call after the wait is short, so the chant begins within the frames its back is turned)
    if (mOwnFloor && here && mBackWaits > 0 && abe.mMotion != 150)
    {
        mFrames = std::max(0, mFrames - 18);
        return TaskStep::Do(Prim::Wait(2, Btn::eChant));
    }
    return TaskStep::Do(here ? Prim::Wait(20, Btn::eChant) : Prim::Wait(6));
}

} // namespace Bot
