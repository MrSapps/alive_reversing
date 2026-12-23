#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Another task, with any Slig that watches the place it works at got rid of first: Abe takes it over from a floor
// it can't see him on and blows it up
class ClearSligTask final : public Task
{
public:
    // What a call while waiting to take a Slig over counts against the 2400 of the chant: 20, or the 6 frames waited
    // while it is off his screen where that is counted as it is (the Brewery's path 10)
    static s32 ChantWaitUnits(bool here, bool offScreenAsItIs);
    // Whether the chant is held while the Slig to take over is off his screen (AO: it is picked 70 frames after the last frame with none on it)
    static bool ChantWhileOff(bool isAe);
    // shootIt: the entity is a Mudokon to be killed, which the Slig can do as well
    ClearSligTask(u32 entity, std::function<std::unique_ptr<Task>()> make, bool shootIt = false)
        : mEntity(entity)
        , mShootIt(shootIt)
        , mMake(std::move(make))
        , mInner(mMake())
    {
    }
    // A Slig that has woken next to Abe (he came down beside it): chant where he stands, shoot what else is on
    // its floor with it, burst it. Nothing is done after.
    static std::unique_ptr<ClearSligTask> Ambush()
    {
        auto task = std::make_unique<ClearSligTask>(0, []() -> std::unique_ptr<Task>
        {
            return nullptr;
        });
        task->mAmbush = true;
        return task;
    }
    // A Slig on the floor a flying mine comes down to: chant where he stands (out of reach of the blast), and
    // walk it into the mine. Both are gone. (The walkthrough's way with the Barracks' workers' campus: "possess
    // the sleeping Slig. Use him to blow up the Flying Mine.")
    // (AE, saving them: backNode >= 0, there first, out of the blast's reach and off the Slig's floor, and still there)
    static std::unique_ptr<ClearSligTask> IntoMine(u32 mine, s32 backNode = -1)
    {
        std::unique_ptr<ClearSligTask> task = Ambush();
        task->mMine = mine;
        task->mBackNode = backNode;
        return task;
    }
    // Which side of a lever what it lets out comes from: -1 left only, 1 right only, 0 none or both (AO, rule 19: the end a possessed Slig pulls from)
    static s32 KennelSide(const World& world, const Entity& lever);
    static s32 KennelStand(const NavGraph& nav, const Entity& lever, s32 at, bool half, s32 kennelSide, const std::function<bool(s32)>& reaches);
    ~ClearSligTask() override;
    std::string Name() const override
    {
        return mInner ? mInner->Name() : mMine ? "Walk a Slig into the flying mine" : "Take over the Slig that woke";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The Slig that would see Abe working at (x, y), or null. Asleep ones and ones not about don't count.
    static const SligAt* Watcher(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);
    // A shot of the Slig he is in gets to x on its floor: it stops at the edge of the screen shown (Bullet.cpp)
    static bool ShotReaches(const NavGraph& nav, const SligAt& me, s32 targetX);
    // What to hold as the Slig "me" to shoot what is at x on its floor, or 0 when x is null: nothing left to
    // shoot, time to burst
    static u32 AsSlig(const SligAt& me, const s32* x);
    // Where the next thing to shoot is: another Slig on its floor, then the Mudokon (if it is to die)
    // (slogs: the Slogs on its level near it too)
    // (nav: not one past a wall on its floor, which it would walk into holding the way to it till it gave up)
    static bool Target(const World& world, const SligAt& me, const Entity* mud, s32& x, bool slogs = true, const NavGraph* nav = nullptr);
    // AO: whether the alarm a shot under the claw (a security orb entity, its alarm's switch in mInputs[0]) sets off lets
    // something out: a switch that another thing of the map uses (a Slig spawner, a door). A claw read without one: yes.
    static bool AlarmLetsOut(const World& world, const Entity& claw);
    // Nothing that is to live stands in the way of a shot along the floor at what is at targetX: a Mudokon that
    // has ducked is under it. toDie is the Mudokon that may be hit, or 0
    static bool LevelShotClear(const World& world, const SligAt& me, s32 targetX, u32 toDie);
    // (AO) The same by AO's bullet: fired from some 19 over the Slig's feet (half that at half scale), it takes the nearest
    // Mudokon, Slig, Slog or Abe whose box meets the band from 15 over that to 5 under it, along the screen that way from the
    // Slig's x on (Bullet::ShootObject): one at the Slig's own place as well. A ducked Mudokon (its top some 10 over its feet) on
    // the Slig's own floor is under it, one scrubbing crouched (some 32) is not. Measured: from the Slig at 590,314 #1003 ducked
    // at top 300 was shot (the Rupture Farms return's path 16), from 795 #8011 at 781 (the Stock Yards' path 2, its floor 6
    // lower); from 316 #4004 at 303..307 was not (path 15). Judged from where the Mudokons are now, out to the further of where the target is now
    // (targetX) and where it will be when the shot goes off (aheadX), and a cell on: a target walking past a Mudokon leaves it
    // nearer the Slig than the target.
    static bool AoLevelShotClear(const World& world, const SligAt& me, s32 targetX, u32 toDie, s32 aheadX);
    // (AO) Whether every Mudokon in the line of the shot (the stretch AoLevelShotClear judges) is seen ducking for a "look out"
    // (Entity::mAct), or knocked down or dead: one low for any other reason may be up again as the shot goes off
    static bool AoLineDucking(const World& world, const SligAt& me, s32 targetX, u32 toDie, s32 aheadX);
    // (AO) Whether the "look out" keys are still to be held: the Slig taken over says it at the end of its speak motion
    // (Slig::Motion_18_GameSpeak, then GetNextMotionIncGameSpeak), and only with the speak key still held then; let go after 2
    // frames it said nothing and stood (Motion_18 -> stand, never Motion_27_SpeakLookOut). The Stock Yards' path 2: none of
    // the look-outs to #8011 and #8013 was said, they never ducked, and the Slig they waited out beat #8011 to death.
    static bool LookOutHeld(s32 motion, s32 now, s32 lookOutAt);
    // (AO, saving them) How often the Slig says "look out" to the Mudokons in the line of its shot, firing once all of them have
    // been down at once kClearFrames running (AoLevelShotClear): they duck up to 60 frames after it and stay down 60; said again
    // before they are up it keeps them crouched instead (measured: said every 30 frames, the two by the Rupture Farms return's
    // path 15's Slig#4010 sat crouched, tops 282..285, for 300 frames; said every 60, #4004 was down at 303..307 between)
    // (AO, saving them; measured once the key was held through the speak motion (LookOutHeld): the stand scrubber of the Rupture Farms
    // return's path 15, #13011, went down at "look out" and was under the shot from some 45 to 108 frames after the press. Said
    // again only once they are up.)
    static constexpr s32 kLookOutWait = 120;
    // (AO, saving them: the frames after the press to which a Mudokon that heard "look out" is under the shot, and how many look-outs
    // are said before the Mudokons in the line are taken not to duck)
    static constexpr s32 kDuckEnd = 108;
    static constexpr s32 kLookOutTries = 10;
    // (AO, saving them) Whether to fire over the Mudokons in the line of the shot: all of them down (AoLevelShotClear) and seen
    // ducking (AoLineDucking) from clearSince (-1: one is not), the frame of the last "look out" lookOutAt. Fired only from a
    // duck seen to begin after that look-out, kClearFrames on and within kDuckBurst: not by how many look-outs were said or how
    // many frames went by. The Stock Yards' path 2: with the timing 12 frames on, #8013 was shot after one look-out, low but not
    // ducking for it.
    static bool AoFireOverDuck(s32 now, s32 lookOutAt, s32 clearSince);
    // (AO) Frames from the fire key to the shot (Slig::Motion_6_Shoot's bullet frame), with some to spare: how far on a walking
    // target is judged
    static constexpr s32 kShotLead = 10;
    // (AO, saving them) Where the Slig taken over walks on to before its "look out" to shoot at what is at targetX: a cell past the
    // furthest Mudokon that is to live and stands up (not crouched) in the line of the shot, so that only crouched ones (which duck
    // at each "look out", Brain_9_CrouchScrub) are left in it; one stood ducks only once in a while (Brain_8_StandScrub). Not to
    // within 60 of the target. me.mX where there is nothing to walk past or no room.
    static s32 AoStandPastMud(const World& world, const SligAt& me, s32 targetX, u32 toDie);
    // (AO) A Mudokon that is to live on the Slig's floor, nearer along it than what is at targetX, on that side: the shot
    // takes it whatever its height (AO Bullet::ShootObject: the nearest Mudokon in the band; a scrubbing one was hit)
    static bool AoMudInLine(const World& world, const SligAt& me, s32 targetX, u32 toDie);
    // (AO) The Slig he is in still coming down onto the floor at floorY (off a ledge or a hoist), not yet stood on it: no shot yet
    static bool AoLanding(const SligAt& me, s32 floorY);
    // A shot out of the screen from the floor behind would hit what is at targetX (and will be at aheadX when it
    // goes off), not a Mudokon in front
    static bool BehindShotClear(const World& world, const SligAt& me, s32 targetX, s32 aheadX);
    // The teleporter a controlled Slig on the floor from x1 to x2 at y takes next: one that leads to a floor not
    // in seen. Null when there is none. dest is the one it comes out of.
    static const Entity* NextTeleporter(const NavGraph& nav, const World& world, s32 x1, s32 x2, s32 y, bool half, const std::vector<s32>& seen, const Entity** dest);
    // The Slig "me" he is in can be sent round by the teleporters of its floor to a Slig that keeps a Mudokon for good:
    // one awake on that Mudokon's floor, its beat all on one screen with a security orb there (never quiet to talk in,
    // and not to be chanted at from there)
    static bool RaidFromHere(const NavGraph& nav, const World& world, const SligAt& me);
    // AE, saving them: a fall off the end of the floor `line` onto one not in seen with a teleporter on it (NextTeleporter),
    // the way on for a raid (an edge, -1: none)
    static s32 RaidDrop(const NavGraph& nav, const World& world, s32 line, const std::vector<s32>& seen);

private:
    // The Slig that woke, his: first to a shut Slig lock near, for its code (Zulag 12: "possess the lower Slig and
    // talk to the Slig Voice Lock"), then burst
    std::unique_ptr<Task> mLockTask;
    // (IntoMine: the cell he goes to before he chants, -1 none, and the frames spent at it)
    s32 mBackNode = -1;
    s32 mBackFrames = 0;
    bool mLockTried = false;
    u32 mLockId = 0;
    // (AO: the frames waited, the lock open, for the Slig a spawner the lock sets going lets out, to shoot it)
    s32 mLockSpawnWait = 0;
    u32 mSetSlog = 0;
    u32 mLockFirst = 0;
    bool mLockFirstTried = false;
    s32 mAlarmLeads = 0;
    // How far the Slog set on the other Slig has got (AO): not called yet, called, set on the other, called back to be shot
    enum class SetPhase
    {
        eNotCalledYet = 0,
        eCalled = 1,
        eSetOnTheOther = 2,
        eCalledBack = 4
    };
    SetPhase mSetPhase = SetPhase::eNotCalledYet;
    // (frames with no Slog about to set on the other, SlogAbout)
    s32 mNoSlogFrames = 0;
    // (calls to wake a Slog asleep)
    s32 mWakeCalls = 0;
    s32 mSetFrames = 0;
    s32 mHereBoys = 0;
    s32 mHereWalk = 0;
    s32 mSlogShots = 0;
    // (AO: frames spent calling an awake Slog off along its level to it, to be shot)
    s32 mFarCalls = 0;
    u32 mEntity;
    bool mShootIt;
    s32 mNoWayOn = 0;
    s32 mShootFrames = 0;
    std::function<std::unique_ptr<Task>()> mMake;
    std::unique_ptr<Task> mInner;
    std::unique_ptr<GoToTask> mGo;
    // What the task is doing: the task it wraps itself, on the way to the place to chant from, chanting, or in the Slig it took over
    enum class Phase
    {
        eTheTaskItself,
        eToTheSpot,
        eChanting,
        eInTheSlig
    };
    Phase mPhase = Phase::eTheTaskItself;
    s32 mFrames = 0;
    s32 mCleared = 0;
    // A raid: a Slig that can be got at is taken over somewhere else and brought here by teleporter, to shoot
    // from the floor behind
    bool FindRaid(Bot& bot, std::function<bool(s32)>& spot) const;
    TaskStep RaidStep(Bot& bot, const SligAt& me);
    bool mRaid = false;
    // (AE, saving them: the Slig a raid came for, seen alive here: where it was last seen, and the frames spent waiting for it to come back)
    bool mSeenAlive = false;
    s32 mSeenX = 0;
    s32 mSeenY = 0;
    s32 mAwayFrames = 0;
    bool mAwayLogged = false;
public:
    // AE, saving them: what a raid does about the Slig it came for (seen alive in it) when that is no longer in reach: it is away, not gone,
    // while it is still in the world (alive, not hit), seen near where it was last seen, within a shot's range of the raider's stretch
    // x1..x2 but out of its reach. The raider then stands at the end of its stretch nearest it, facing its way, until it is in reach again:
    // at most kAwayBudget frames (two of its beats: the Mines' path 1, Slig#33009 walked 3037..3237, some 220 frames to and fro).
    struct Away
    {
        enum class Kind
        {
            eNo,    // gone, or never seen, or waited long enough: as before
            eWalk,  // walk toward mDir to the end of the stretch
            eTurn,  // turn to mDir
            eWait   // stand and watch
        };
        Kind mKind = Kind::eNo;
        bool mLeft = false;
        s32 mX = 0;
        s32 mY = 0;
    };
    static constexpr s32 kAwayBudget = 450;
    static Away AwayCheck(const std::vector<SligAt>& sligs, bool seen, s32 seenX, s32 seenY, const SligAt& me, s32 x1, s32 x2, s32 waited);
    // AO: a Slog about to set on another Slig: one alive, awake or asleep, on or near the level of the Slig he is in and within reach
    // of its call (or none: the one it was to set is dead)
    static bool SlogAbout(const World& world, const SligAt& me);
    static constexpr s32 kNoSlogFrames = 60;
    // The lever (its entity + 1) the Slig he takes over is walked to and made to pull first (Domain's take-over with a
    // lever), then as an ambush
    void PullFirst(u32 leverPlusOne)
    {
        mLever = leverPlusOne;
    }
    // AO: a second lever (+ 1) it is walked to and made to pull after that one, its Slogs shot first (Domain's take-over with
    // two kennel levers)
    void PullNext(u32 leverPlusOne)
    {
        mLever2 = leverPlusOne;
    }
    // The Slig (its entity + 1) it is walked to and made to shoot first (Domain's take-over with a Slig to shoot)
    // The frames with no way on to the Slig it is to shoot after which that is given up: a few steps' worth, a lift on its way
    // or a door that opens is there by then
    static bool NoWayOnIsTheEnd(s32 frames)
    {
        return frames > 150;
    }
    void ShootFirst(u32 sligPlusOne)
    {
        mShootSlig = sligPlusOne;
    }
    // What the take-over was for that is not done yet, "" when nothing: the lever not pulled, the mine not walked onto, and
    // (shotToo) the Slig to shoot not dead yet. Dead is the game's dead state (Entity::mGone, World::mFleechKilled): one
    // off the screen is still about.
    std::string Undone(const World& world, bool shotToo) const;
    // AO: and then this one (+ 1), walked on to from there, after any given before
    void ShootNext(u32 sligPlusOne)
    {
        if (sligPlusOne != 0)
        {
            mShootNext.push_back(sligPlusOne);
        }
    }
    // AO: the Slog (+ 1) to call with "Here boy" and set on that Slig with "Get 'em", not shot till then
    void SetSlog(u32 slogPlusOne)
    {
        mSetSlog = slogPlusOne;
    }
    // AO: the Slig lock (+ 1) it says the code of first, which lets that Slog out
    void LockFirst(u32 lockPlusOne)
    {
        mLockFirst = lockPlusOne;
    }
    // AE: the mine (its entity + 1) the Slig he takes over is walked onto first, which blows up the two of them (Domain's
    // take-over onto a mine)
    void WalkOnto(u32 minePlusOne)
    {
        mOnto = minePlusOne;
    }
    // The Slig to take over: chanted at even asleep
    void Taking(u32 slig)
    {
        mTaking = slig;
    }
    // AO: the Slig to take over comes to his screen by itself (a lever's spawner Slig walking off its own): waited for while it is
    // about, as AE's that runs off and back (ClearSligTask::Next)
    void ComesTo(bool on)
    {
        mComesTo = on;
    }
    // AO, saving them: chanted at from a shadow on the Slig's own floor, begun only with its back to him (Domain's "hidden on its floor")
    void OwnFloor(bool on)
    {
        mOwnFloor = on;
    }
    // AO, saving them: the Slig shoots every Slig of the floor it comes to, one after the other (Domain's shoot of the whole floor)
    void AllOfFloor(bool on)
    {
        mAllOfFloor = on;
    }
    // AO, saving them: the lever pulled again as each Slig over the self-closing trap door it opens comes onto it, those it
    // drops shot as they land (Domain::AoLeverDropsAlive)
    // (ids: the Sligs it is to drop, waited on while one is about off its screen)
    void DropSligs(bool on, std::vector<u32> ids = {})
    {
        mDropSligs = on;
        mDropIds = std::move(ids);
    }
    // AO, saving them: the cell (+ 1) in the trigger zone of Slog kennels it is walked to first, then as an ambush (Domain's
    // AoKennelZoneWalk)
    // (kennels: the World::KennelSwitch indices that walk is for: the take-over is not done, though its Slig is gone, until they are
    // empty: Undone)
    void WalkInto(s32 cellPlusOne, std::vector<s32> kennels = {})
    {
        mZoneCell = cellPlusOne;
        mZoneKennels = std::move(kennels);
    }
    // AO: a Slig at x over a trap door of doorX1..doorX2 on its level, facing left or not, is where a press of the lever now
    // drops it: where it will be the moment the door opens, lead pixels on from x the way it faces (the walk while the
    // pull goes on; 0 for one that stands), is on the door, or a little short of it. The lever's noise as it is pulled
    // stops a Slig walking there (AO Lever::VUpdate, the suspicious noise; Slig::Brain_Walking, Brain_GetAlertedTurn):
    // on the door then, it falls; short of it, it stands there or turns back and the door shuts again for nothing. The
    // Rupture Farms return's path 12: pulled for the Slig at 1452 four cells off, it stopped at 1514 short of the door
    // of 1552..1576 and went back, 22 times.
    static bool DropPullNow(s32 x, bool facingLeft, s32 doorX1, s32 doorX2, s32 lead)
    {
        const s32 at = facingLeft ? x - lead : x + lead;
        return facingLeft ? at >= doorX1 + 2 && at <= doorX2 + 4 : at >= doorX1 - 4 && at <= doorX2 - 2;
    }
    // AO: the pixels a Slig walks in that many frames (BeatWay's walk: 2.75 a frame)
    static s32 SligWalkPixels(s32 frames)
    {
        return frames * 275 / 100;
    }
private:
    friend struct BotTestAccess;
    bool mDropSligs = false;
    std::vector<u32> mDropIds;
    s32 mZoneCell = 0;
    std::vector<s32> mZoneKennels;
    // (the lever + 1 it pulls again for the next, the frames spent at that, DropSligs)
    u32 mDropLever = 0;
    s32 mDropFrames = 0;
    s32 mDropSincePull = 0;
    // (the words said to wake one asleep over the door, and when the last was)
    s32 mDropWakes = 0;
    s32 mDropWokeAt = -1000;
    // (where it stood and the way it faced as it pulled the lever first: back there and that way, a press now pulls it after
    // mDropLead frames, measured each time; when the last press was (-1: none waiting), the Sligs over the door then, and
    // the pulls in a row that dropped none of them)
    s32 mDropAtX = 0;
    bool mDropFaceLeft = false;
    s32 mDropLead = 18;
    s32 mDropPressAt = -1;
    bool mDropOpen = false;
    s32 mDropOver = 0;
    s32 mDropMisses = 0;
    bool DropStep(Bot& bot, const SligAt& me, TaskStep& out);
    bool mOwnFloor = false;
    s32 mBackWaits = 0;
    // (AO, from a shadow on its own floor: the Slig has been seen facing him, so its next turn away is the chant's moment)
    bool mSawItFace = false;
    bool mAllOfFloor = false;
    s32 mAllShots = 0;
    TaskStep LeverStep(Bot& bot, const SligAt& me);
    Prim TurnOrShoot(const World& world, const SligAt& me, bool left);
    static Prim TurnPress(const SligAt& me, bool left);
    static Prim TapShot(const SligAt& me);
    Prim Fire(const World& world, const SligAt& me);
    static bool KennelOnSide(const World& world, const SligAt& me, s32 side);
    // (AO: the frames fire has been held in this burst, Fire)
    s32 mFireFrames = 0;
    // (AO, saving them: the frame to which the Mudokons in the line of the shot are down after "look out", LeverStep)
    s32 mDuckUntil = 0;
    // (AO, saving them: frames walked on past a Mudokon stood in the line of the shot, AoStandPastMud)
    s32 mWalkPastFrames = 0;
    // (AO, saving them: the frame from which all the Mudokons in the line of the shot have been down, -1 while one is not; fired
    // only kClearFrames on (a crouched one's scrub dips as low for a frame or two))
    s32 mClearSince = -1;
    static constexpr s32 kClearFrames = 4;
    // (AO, saving them: the frame of the last "look out", and how long the fire key may be held once they are all down: a
    // Mudokon's duck may end some 20 frames after it began (its timer is set as it hears it, the duck waits for its scrub to
    // play out), and a shot already in the Slig's shoot animation goes off some 10 frames after the key is let go. The Stock
    // Yards' path 2: #8011 down from 28 frames after it to 47, fired at from 38 to 48, its shot as it came up. One shot is a Slig.)
    s32 mLookOutAt = -100000;
    static constexpr s32 kDuckBurst = 8;
    // (AO: the Slig the look-outs are for, and where its target was last frame, for where it will be when the shot goes off)
    u32 mLookOutSlig = 0;
    s32 mShotTargetX = 0;
    s32 mShotTargetFrame = -1;
    static bool KennelGoing(const World& world, const SligAt& me, s32* kennelX, s32 side = 0);
    u32 mLever = 0;
    u32 mLever2 = 0;
    u32 mShootSlig = 0;
    std::vector<u32> mShootNext;
    // AO: the lift stop the Slig first rode a lift away from, on Abe's level (a node, -1: none), and whether it is riding
    // it back there for him before it is burst
    s32 mLiftBack = -1;
    bool mLiftReturning = false;
    u32 mTaking = 0;
    bool mComesTo = false;
    // (the last Slog on its level it shot at: where, and when it was seen)
    s32 mSlogLastX = 0;
    // (the x of the stand it told of, for the log)
    s32 mFixedTold = -1;
    s32 mSlogLastFrame = -1;
    s32 mLeverFrames = 0;
    bool mLeverStepWait = false;
    // (AO: the hold facing a kennel with none of its Slogs about: AO's SlogSpawner lets one out only while fewer Slogs than
    // its at-a-time are in the game, the ones asleep elsewhere counted too)
    s32 mKennelIdle = 0;
    s32 mLiftHold = 0;
    s32 mLiftTargetY = 0;
    s32 mLiftHoldFrames = 0;
    s32 mLeverShotAt = 0;
    // (AE: the frames waited, chant let go of, for the Slig being taken over to come back onto his screen)
    s32 mBackWait = 0;
    // (AE: the beat of the Slig to shoot from behind, as seen so far)
    s32 mBeatSeenMin = 0;
    s32 mBeatSeenMax = 0;
    std::vector<s32> mRaidLines;
    s32 mRaidLine = -1;
    std::string mRaidWhy;
    bool mRaidLooksOnto = false;
    std::set<s32> mRaidCams;
    s32 mRaidHome = -1;
    s32 mTargetSeen = 0;
    s32 mTargetLo = 0;
    s32 mTargetHi = 0;
    s32 mAmbushX = -1;
    // (AE, saving them: the raid's Slig has shot: no looking onto further screens after that)
    bool mRaidShot = false;
    // (frames waited on that floor for a Slig hit to go down)
    s32 mHitWait = 0;
    s32 mFloorFrames = 0;
    s32 mPullTries = 0;
    s32 mPullWait = 0;
    bool mTapped = false;
    // Where the Slig to shoot from behind was a step ago, for where it will be when the shot lands
    s32 mLastTargetX = 0;
    bool mHasLastTarget = false;
    // "Look out" said to a Mudokon in the line of fire, and the frames to wait for it to duck
    s32 mLookOuts = 0;
    s32 mLookOutWait = 0;
    u32 ShootLevel(const World& world, const SligAt& me, s32 targetX, s32 frames);
    // (AO, saving them) frames held with a Mudokon in the line of fire
    s32 mAoMudHolds = 0;
    bool mGaveUp = false;
    bool mAmbush = false;
    // The flying mine the Slig is walked into (0: none), and the frames it has been walked for
    u32 mMine = 0;
    s32 mMineFrames = 0;
    // AE: the mine + 1 on a floor it is walked onto (WalkOnto), and the frames it has been walked for
    u32 mOnto = 0;
    s32 mOntoFrames = 0;
    bool mBehind = false;
    // The power to go unseen kept for the last cell before the Slig's beat: 0 not looked at, 1 to the last cell
    // off its level, 2 waiting there for its back, 3 to that cell, 4 chanting, 5 done with
    s32 mPerch = 0;
    s32 mPerchNode = -1;
    s32 mFootNode = -1;
    s32 mPerchFrames = 0;
    s32 mPerchWaits = 0;
    s32 mPerchStand = 0;
    Bot* mHeld = nullptr;
    // A sortie, when the Slig can't be taken over (a security orb) but leaves the thing's screen on its beat: to
    // a place out of its sight right by the thing (a ledge over its floor, a shadow), out to the thing once the
    // Slig has walked off the screen, and back there. 0 not looked at, 1 to that place, 2 waiting there, 3 out
    // to the thing, 4 back, 5 done
    TaskStep Sortie(Bot& bot, const std::string& lastFailed, s32 x, s32 y, bool half);
    s32 mSortie = 0;
    s32 mSortieNode = -1;
    // The frame a Slig that stays on the screen last faced where he waits (-1: not seen to yet)
    s32 mSortieFaced = -1;
    s32 mSortieWaits = 0;


    // What the pieces of Next share: what is looked at (the Slig he is in, the thing, the Slig that watches it) and what a piece finds for the ones after it
    struct Clearing final
    {
        Bot& mBot;
        const std::string& mLastFailed;
        // The thing the task is for (a lever, a door, a mine...); none in an ambush
        const Entity* mEntity{};
        // Where the thing is (or Abe, in an ambush)
        s32 mX{};
        // Where the thing is (or Abe, in an ambush): the height
        s32 mY{};
        // The screen that place is on
        s32 mCam{};
        // The Slig Abe is in; none when he is not in one
        const SligAt* mMe{};
        // The nearest Slog on the Slig's level
        const SlogAt* mNear{};
        // Whether the Slog it shoots at is to the left of the Slig
        bool mSlogIsOnTheLeft{};
        // The Slig that watches the thing; none when none does
        const SligAt* mSlig{};
        // The Slig that looks at the place where the power is kept
        const SligAt* mWatcher{};
        // The frames before the Slig can see him at the place (0: no Slig looks)
        s32 mLeft{};
        // Whether a security orb or a Glukkon on the screen stops a chant
        bool mOrb{};
        // The height of the Slig that watches
        s32 mSligY{};
        // Whether the Slig that watches is at half scale
        bool mHalf{};
        // The map of the floors
        const NavGraph* mGraph{};
        // The other Sligs awake on the screen that would shoot at a chant
        std::vector<SligAt> mOthers{};
        // Whether a Slig is on Abe's screen to take over
        bool mHere{};
    };

    // pieces of Next (written by cut_task.py from slig_next_table.py)
    // An open gate across his floor, every Slig of that floor on its far side: the lever that shuts it is pulled at
    // once, with no Slig to take over.
    std::optional<TaskStep> LeaveALeverToItsOwnTaskWhenItsGateWouldShutOnTheSligs(Clearing& clearing);
    // Where the thing to be done is (or where Abe is, in an ambush), which screen that is on, and which Slig, if any,
    // Abe is in now.
    std::optional<TaskStep> NoteWhereTheThingIsAndWhichSligIsAbe(Clearing& clearing);
    // The Slig is gone (burst or dead): back in Abe once he has come round; the task is done, or fails if what it was
    // for is not done yet.
    std::optional<TaskStep> BeBackInAbeWhenTheSligIsGone(Clearing& clearing);
    // A sortie is under way: out of the watching Slig's sight beside the thing, out to it while the Slig is off the
    // screen, and back.
    std::optional<TaskStep> GoOnWithTheSortieToTheThing(Clearing& clearing);
    // Finds the Slig that watches the thing, if there is one.
    std::optional<TaskStep> FindTheSligThatWatchesTheThing(Clearing& clearing);
    // Behind the Slig's back: its beat is known, and if it cannot see the thing before he has been there and done
    // with it, it is not counted as watching.
    std::optional<TaskStep> CountOnTheSligNotSeeingHimWhenItsBackIsTurnedLongEnough(Clearing& clearing);
    // Unseen (the power to go unseen is used): the Slig watches nothing.
    std::optional<TaskStep> IgnoreTheSligWhileHeIsUnseen(Clearing& clearing);
    // Lets go of the kept power to go unseen: it is used from where he stands, with no more waiting.
    void ReleaseThePowerToGoUnseen(Bot& bot);
    // Works out the way to the thing and the last cell of it that is level with the Slig and off its beat, where the
    // power is kept until; with no such cell it is used at once.
    std::optional<TaskStep> WorkOutWhereToKeepThePowerToGoUnseenUntil(Clearing& clearing);
    // Walks to the cell short of the Slig's level, and later from there to the last cell before its beat.
    std::optional<TaskStep> WalkToThePlaceWhereThePowerIsKept(Clearing& clearing);
    // From the cells of the place's screen and the Slig's beat: how many frames before the Slig can see him at the
    // place (it walks 2.7 pixels a frame and is some 10 frames turning: measured).
    std::optional<TaskStep> WorkOutHowLongTheSligLooksAwayFromThePlace(Clearing& clearing);
    // The chant and the rings take frames: when the Slig looks away for that long he goes to the place; after 900
    // frames of waiting the power is used from where he stands.
    std::optional<TaskStep> GoToThePlaceWhenTheSligLooksAwayLongEnough(Clearing& clearing);
    // Waits at that cell until the Slig cannot see the last cell for as long as the way there and the chant take.
    std::optional<TaskStep> WaitUntilTheSligsBackIsTurnedLongEnough(Clearing& clearing);
    // Chants for the rings of the power to come to him, waits for him to be on his feet again, and goes on unseen.
    std::optional<TaskStep> ChantForTheRingsAndUseThePower(Clearing& clearing);
    // The power is used and he is unseen: the Slig watches nothing.
    std::optional<TaskStep> IgnoreTheSligWhileTheKeptPowerIsUsed(Clearing& clearing);
    // With the power to go unseen in hand: used as late as can be, by the last cell off the Slig's level, once its
    // back is turned for long enough.
    std::optional<TaskStep> KeepThePowerToGoUnseenForTheLastCellBeforeTheSligsBeat(Clearing& clearing);
    // No Slig watches the thing: the task it wraps goes on.
    std::optional<TaskStep> GoOnWithTheTaskWhenNoSligWatches(Clearing& clearing);
    // Whether a security orb or a Glukkon is on the screen (the chant would take the Glukkon, or the orb would see
    // it), and which other Sligs awake would see a chant.
    std::optional<TaskStep> LookForWhatStopsAChantFromThere(Clearing& clearing);
    // No spot to chant from and no other Slig to take over: a Slig that never leaves its screen fails the task;
    // otherwise a sortie to a place beside the thing that the Slig does not see, or, with none, by stealth alone.
    std::optional<TaskStep> WhenNoSpotIsCloseMakeASortieOrGiveUp(Clearing& clearing);
    // The way out of the Slig's sight: to a spot close by that it cannot see from, or round by another Slig that can
    // be taken over, or by a sortie, or the power to go unseen is used where he stands.
    std::optional<TaskStep> GetOutOfTheSligsSight(Clearing& clearing);
    // Sets off: the phase is the walk to the spot, and the log says a Slig watches and is taken over first.
    std::optional<TaskStep> SetOffForTheSpotToChantFrom(Clearing& clearing);
    // No Slig watches: the task itself goes on. One watches: to a place out of its sight, or round by another Slig,
    // or by a sortie, to take it over first.
    std::optional<TaskStep> TakeASligOverFromWhereItCannotSeeHim(Clearing& clearing);
    // On the way to the place out of the Slig's sight: there, he chants; with no way there, the task goes on as
    // before, by stealth alone.
    std::optional<TaskStep> WalkToTheSpotToChantFrom(Clearing& clearing);
    // Crouched: he stands up first.
    std::optional<TaskStep> StandUpFromACrouch(Clearing& clearing);
    // The chant took a Glukkon instead of the Slig: no more of it.
    std::optional<TaskStep> GiveUpWhenTheChantTookAGlukkon(Clearing& clearing);
    // The Slig to take over is off his screen (it runs from the chant, and comes back): the chant is let go of or
    // kept up till it is back, and that wait is not counted against the chant.
    std::optional<TaskStep> WaitForTheSligToComeBackOntoTheScreen(Clearing& clearing);
    // Counts the frames of the chant while a Slig is on his screen (longer in the Brewery's Zulag 10); when it has
    // gone on too long the task fails, or goes on as before by stealth alone.
    std::optional<TaskStep> CountTheChantAndGiveUpWhenItTakesTooLong(Clearing& clearing);
    // Whether a Slig is on his screen to take over (one asleep too, where one is wanted).
    std::optional<TaskStep> LookForASligOnHisScreenToTakeOver(Clearing& clearing);
    // No Slig on his screen: after a moment the take-over is done, or it fails if what it was for is not done yet.
    std::optional<TaskStep> FinishWhenNoSligIsOnHisScreen(Clearing& clearing);
    // AO, from a shadow on its own floor: the chant is begun only with the Slig's back to him, so it waits while the
    // Slig faces him.
    std::optional<TaskStep> WaitForTheBackOfASligOfHisFloorToBeTurned(Clearing& clearing);
    // The first call after that wait is short, so the chant begins within the frames the Slig's back is turned.
    TaskStep BeginTheChantAtOnceAfterTheWait(Clearing& clearing);
    // In an ambush that is over (given up, or the Slig has been and gone): the task is done.
    std::optional<TaskStep> FinishWhenTheSligToTakeOverIsDoneWith(Clearing& clearing);
    // To where he chants from first: out of the flying mine's reach and off the Slig's floor.
    std::optional<TaskStep> GoToWhereToChantFromFirst(Clearing& clearing);
    // There: the chant begins.
    std::optional<TaskStep> BeginTheChantOfAnAmbush(Clearing& clearing);
    // He is in the Slig now: the chant is let go of first (a wait), and the task notes whether a raid is on, a Slig
    // sent round by teleporters to shoot another.
    std::optional<TaskStep> LetGoOfTheChantWhenInTheSlig(Clearing& clearing);
    // A raid is on: the Slig is taken round by teleporters, its steps are the raid's.
    std::optional<TaskStep> FollowTheRaidWhenTheSligIsSentRound(Clearing& clearing);
    // The nearest Slog on the Slig's level and screen (and for a while after one was last seen: one at a kennel door
    // drops out of sight a frame at a time).
    std::optional<TaskStep> FindTheNearestSlogOnTheSligsLevel(Clearing& clearing);
    // Notes where the nearest Slog was and at which frame, for the moment after it drops out of sight.
    std::optional<TaskStep> NoteWhereTheNearestSlogWas(Clearing& clearing);
    // AO: the kennels of the zone all face one way: the Slig stands facing that way and shoots what they let out.
    std::optional<TaskStep> StandFacingTheWayTheKennelsFace(Clearing& clearing);
    // AO: the Slog set on another and called back, the Slig under a claw whose alarm lets Sligs out: led off that
    // screen first, away from the Slog that follows it, and shot there.
    std::optional<TaskStep> LeadTheSlogOffTheScreenOfAClawsAlarmFirst(Clearing& clearing);
    // The first time, says in the log that the Slogs on the Slig's level are shot first.
    std::optional<TaskStep> SayTheSlogsAreShotFirst(Clearing& clearing);
    // AO: none in sight now: not fired at nothing, stood ready (turned to a kennel still letting them out on the
    // other side), so that it can turn at once for the next.
    std::optional<TaskStep> StandReadyForTheNextSlogWhenNoneIsInSight(Clearing& clearing);
    // AO: a Slog that is not coming at it, a kennel set going close on its other side: first away from the kennel,
    // towards the one that waits.
    std::optional<TaskStep> TurnAwayFromAKennelTowardsTheSlogThatWaits(Clearing& clearing);
    // Turned the way the Slog is, and then fires (AO: the turn is pressed only while it stands).
    std::optional<TaskStep> TurnToTheSlogAndFire(Clearing& clearing);
    // A Slog is near (or was a moment ago): the Slig turns to it and fires; AO, it waits ready for the next when none
    // is in sight.
    std::optional<TaskStep> ShootTheSlogThatComes(Clearing& clearing);
    // AO: a kennel by it that its lever set going still has Slogs to let out: the Slig is held there facing it, not
    // on to the next lever.
    std::optional<TaskStep> HoldFacingAKennelThatStillLetsSlogsOut(Clearing& clearing);
    // AO, walked into the kennels' zone: held there, whichever way it faces, while a kennel of it is not spent.
    std::optional<TaskStep> HoldInTheKennelsZoneWhileOneIsNotSpent(Clearing& clearing);
    // AO: the Slog set on the other Slig, called back and not here yet: waited for, to be shot as it comes.
    std::optional<TaskStep> WaitForTheSlogCalledBackToComeToBeShot(Clearing& clearing);
    // AO: a Slog awake off along its level, out of its shot, is called with "Here boy" to come to the Slig and be
    // shot.
    std::optional<TaskStep> CallASlogThatIsAwakeFarOffAlongTheLevel(Clearing& clearing);
    // The Slogs on the Slig's level near it, while it is up there with them, are shot first: AO, kennels let them out
    // in dozens, and the Slig holds facing them.
    std::optional<TaskStep> ShootTheSlogsOnTheSligsLevelFirst(Clearing& clearing);
    // AO: a Slig lock that shuts away the Slog to set on another: its code is said first, by the Slig.
    std::optional<TaskStep> SayTheLockCodeFirstForTheSlogBehindIt(Clearing& clearing);
    // The code is being said: that task goes on, and when it has opened the lock (or failed) the Slig goes on.
    std::optional<TaskStep> RunTheTaskThatSaysTheLockCode(Clearing& clearing);
    // A lever to pull, a Slig to shoot, a lift to ride back or a zone to walk into: that is done now (LeverStep).
    std::optional<TaskStep> GoOnToTheLeverOrTheSligToShoot(Clearing& clearing);
    // The Slig that woke is taken to a shut Slig lock near it first, and the code said.
    std::optional<TaskStep> GoToAShutSligLockNearTheSligThatWokeFirst(Clearing& clearing);
    // The lock is open: the Slig is kept for what it shoots after, not burst by the lock's task.
    std::optional<TaskStep> LetGoOfTheLockOnceItIsOpen(Clearing& clearing);
    // The lock's task goes on while it has a step; when it is done or has failed, the Slig goes on.
    std::optional<TaskStep> RunTheTaskThatSaysTheLockCodeOfTheSligThatWoke(Clearing& clearing);
    // AO: the lock is open and a spawner on the Slig's screen lets a Slig out: it is waited for and shot as it comes
    // onto this floor, before this one is burst.
    std::optional<TaskStep> WaitForTheSligTheOpenLockLetsOut(Clearing& clearing);
    // AE: walked onto a mine on a floor it can get to, by its floors and drops: the mine blows up with it.
    std::optional<TaskStep> WalkOntoAMineOnAFloorItCanGetTo(Clearing& clearing);
    // Into the flying mine, while it is there (AE, saving them: held short of it while its blast would reach Abe).
    std::optional<TaskStep> WalkIntoTheFlyingMine(Clearing& clearing);
    // Slogs up on platforms over the Slig, on its screen, are called with "Here boy" to come down to be shot.
    std::optional<TaskStep> CallDownTheSlogsOnTheirPlatforms(Clearing& clearing);
    // Shoots what it can get at on its floor, then chants again and it bursts (AO, saving them: not with a Mudokon in
    // the line).
    std::optional<TaskStep> ShootWhatItCanGetAtOnItsFloor(Clearing& clearing);
    // AO, saving them: a lever that drops Sligs alive onto its floor is kept at for the next.
    std::optional<TaskStep> KeepAtTheLeverThatDropsSligs(Clearing& clearing);
    // end of the pieces of Next


    // What the pieces of LeverStep share: the lever or the Slig it goes for, the cell the Slig stands at and the cell it walks to, and the step of the way
    struct Stepping final
    {
        Bot& mBot;
        const SligAt& mMe;
        // The lever the Slig goes to pull; none when it goes for something else
        const Entity* mLever{};
        // The Slig it is to shoot (the map's record of it: it may be off the screen); none when it has none
        const Entity* mTarget{};
        // The Slig it is to shoot as it is now; none when it is not about
        const SligAt* mTargetAt{};
        // Whether the Slig to shoot is shot already: gone, or dead and not about
        bool mShot{};
        // Where the Slig to shoot is: x
        s32 mTx{};
        // Where the Slig to shoot is: y
        s32 mTy{};
        // The nearest Slog awake on the Slig's floor
        const SlogAt* mSlog{};
        // A Slog asleep on the Slig's screen and floor, when none is awake
        const SlogAt* mSleeper{};
        // The line of the floor the Slig stands on
        s32 mLine{};
        // Where the Slig in front is: x
        s32 mSligInFrontX{};
        // Where the Slig in front is: y
        s32 mSligInFrontY{};
        // The width of a cell at the Slig's scale
        s32 mGrid{};
        // Where the Slig stands to shoot the one in front from behind
        s32 mStandX{};
        // Whether the Slig is riding a lift
        bool mRiding{};
        // Whether the Slig holds its fire while it sets a Slog on the other Slig
        bool mHoldFire{};
        // Where the Slig it shoots at is
        s32 mX{};
        // The frame of the game now
        s32 mNow{};
        // Where the Slig shot will be when the shot goes off
        s32 mAhead{};
        // How far the shot reaches
        s32 mReachX{};
        // Whether the Slig faces left at the cell it walks to
        bool mFaceLeft{};
        // The cell the Slig stands at (-1: none)
        s32 mAt{};
        // The cell it walks to (-1: none)
        s32 mUse{};
        // The side of the lever its kennel is on (0: none)
        s32 mKennelSide{};
        // Half a cell, the nearness at which it has got to a cell
        s32 mHalf{};
        // The way from where the Slig stands to the cell it walks to
        std::vector<s32> mWay{};
        // The first step of that way that is not done
        std::size_t mFirst{};
        // Where this walk along the floor ends
        s32 mXWhereTheWalkEnds{};
        // Whether the step goes to the left
        bool mLeft{};
        // Whether the last cells are crossed a step at a time
        bool mStepped{};
        // Whether this is the walk to the last cell
        bool mLast{};
        // Whether the Slig runs off the ledge's end
        bool mRunOff{};
    };

    // pieces of LeverStep (written by cut_task.py from slig_lever_table.py)
    // Counts the frame of the errand; the Slig to shoot: where it is now, and whether it has been shot (gone, or dead
    // and not about).
    std::optional<TaskStep> CountTheFrameAndFindTheSligToShoot(Stepping& stepping);
    // AO: the first lever is pulled and a second is to be: on to it (Domain's take-over with two kennel levers).
    std::optional<TaskStep> GoOnToTheSecondLever(Stepping& stepping);
    // AO: not got to in time and the plan's next steps need it: the task fails, it is not done.
    std::optional<TaskStep> FailWhenTheLeverCannotBeGotTo(Stepping& stepping);
    // The lever is pulled (or there is no getting to it): on as an ambush; AO, a lever that drops Sligs is kept for
    // the next pull.
    std::optional<TaskStep> EndTheErrandAtTheLever(Stepping& stepping);
    // AO: back at the stop it took the lift away from, or no getting there: done with it.
    std::optional<TaskStep> EndTheLiftRideBack(Stepping& stepping);
    // AO, saving them: with the one shot, the next Slig level with it on its screen that does not fire at one taken
    // over is shot, one after the other.
    std::optional<TaskStep> ShootTheNextSligOfTheFloor(Stepping& stepping);
    // AO: the Slig is shot (or cannot be got to): on to the second one that is to be shot.
    std::optional<TaskStep> GoOnToTheSecondSligToShoot(Stepping& stepping);
    // AO: with all shot, the lift it rode away from Abe's level is ridden back there first: he has no other way down.
    std::optional<TaskStep> RideTheLiftBackToWhereAbeIs(Stepping& stepping);
    // The Slig it was to shoot is shot (or cannot be got to): on as an ambush; AO, a Slog set on it is called back to
    // be shot as it comes.
    std::optional<TaskStep> EndTheErrandWhenTheOtherSligIsShot(Stepping& stepping);
    // AO: none about to set on the other Slig, before one was set: dead. With none to set, the Slig goes for the
    // other itself, as without a Slog.
    std::optional<TaskStep> GiveUpOnASlogThatIsNotAboutToSetOnTheOther(Stepping& stepping);
    // Counts the frame; where the other Slig is; the nearest Slog awake on the Slig's floor, or one asleep on its
    // screen.
    std::optional<TaskStep> FindTheSlogToSetAndTheSligItIsToGet(Stepping& stepping);
    // None awake, one asleep on its screen and floor: called with "Here boy" till it wakes.
    std::optional<TaskStep> WakeASlogThatSleeps(Stepping& stepping);
    // Waits for a Slog on this screen (or 600 frames), then calls it: "Here boy".
    std::optional<TaskStep> CallTheSlogToThisScreen(Stepping& stepping);
    // On the other Slig's screen with the Slog by it and facing the other: "Get 'em"; called again now and then while
    // it does not.
    std::optional<TaskStep> SetTheSlogOnTheOtherSlig(Stepping& stepping);
    // The Slog is set on the other Slig: waited for; after 900 frames it is called again.
    std::optional<TaskStep> WaitForTheSlogToGetTheOtherSlig(Stepping& stepping);
    // AO: a Slog to set on a Slig behind a wall it cannot shoot through: "Here boy", along after it to the other's
    // screen, and "Get 'em" with the Slog facing it.
    std::optional<TaskStep> SetASlogOnTheOtherSlig(Stepping& stepping);
    // Where the Slig in front is and the stretch of its beat seen so far: a cell either side at least.
    std::optional<TaskStep> NoteTheBeatOfTheSligInFront(Stepping& stepping);
    // The place over the other's beat furthest from the Mudokons on its floor, where the Slig stands and fires as it
    // comes by.
    std::optional<TaskStep> FindWhereToStandToShootFromBehind(Stepping& stepping);
    // Walks to that place (a walking Slig stops a cell or so after the key is let go), then fires out of the screen
    // once no Mudokon is as near.
    std::optional<TaskStep> StandThereAndShootWhenTheShotIsClear(Stepping& stepping);
    // AE: a Slig in front at full size, from a half-scale floor: shot out of the screen (down and throw) once it is
    // the nearest thing and no Mudokon is as near; the Slig stands where the Mudokons are furthest.
    std::optional<TaskStep> ShootAFullSizeSligFromBehindFromAHalfScaleFloor(Stepping& stepping);
    // Notes which Slig it shoots, and says so in the log the first time at each place; the look-outs of an earlier
    // Slig are forgotten (AO).
    std::optional<TaskStep> NoteWhichSligItShoots(Stepping& stepping, const SligAt& s);
    // Saving them: not while it is still coming down onto that Slig's floor, off a ledge or a hoist: its height is
    // not the floor's yet.
    std::optional<TaskStep> WaitWhileItComesDownOntoTheFloorOfTheSligShot(Stepping& stepping, const SligAt& s);
    // Holds the "look out" that is being said, and works out where the Slig shot will be when the shot goes off (it
    // may be walking on).
    std::optional<TaskStep> WorkOutWhereTheShotWillGo(Stepping& stepping);
    // A Mudokon is in the line of the shot: walked on past one stood in the line, "look out" said, and fired only
    // once they have all been down for a while.
    std::optional<TaskStep> LetTheMudokonsInTheLineOfTheShotDuckFirst(Stepping& stepping);
    // AO: from where it is, however far on the screen, facing it (a shot goes 640); saving them, not with a Mudokon
    // that is to live in the line of the shot.
    std::optional<TaskStep> ShootInAoWithTheMudokonsInTheLineOfTheShotKeptSafe(Stepping& stepping, const SligAt& s);
    // A Slig on its floor and screen: it is told which one is shot, and shot at (AO: after the Mudokons in the line
    // of the shot are seen to).
    std::optional<TaskStep> ShootTheSligOnItsFloor(Stepping& stepping, const SligAt& s);
    // Shoots first: a Slig, awake or asleep, on its floor and screen (not as it rides a lift past it); AO, saving
    // them: not with a Mudokon in the line of the shot, which is told "look out" first.
    std::optional<TaskStep> ShootTheSligsOnItsFloor(Stepping& stepping);
    // AO: the Slogs awake on its floor and screen, which come at it, are shot as they come, from where it stands.
    std::optional<TaskStep> ShootTheSlogsThatComeAtIt(Stepping& stepping);
    // A lift ride under way: the way is held until it is at the stop it is for.
    std::optional<TaskStep> KeepTheWayHeldWhileALiftRides(Stepping& stepping);
    // The cell the Slig stands at, and the cell by the lever (or the one it is to shoot) that it walks to, and the
    // way it faces there.
    std::optional<TaskStep> WorkOutWhichCellToWalkTo(Stepping& stepping);
    // AO: from the side of the lever it can get to, not through an electric wall that is on.
    std::optional<TaskStep> WalkToTheSideOfTheLeverItCanGetTo(Stepping& stepping);
    // AO: a lever that lets Slogs out, of a kennel on one side of it only on its floor: pulled from the end of the
    // lever from which the Slig faces them.
    std::optional<TaskStep> WalkToTheEndOfTheLeverAwayFromItsKennel(Stepping& stepping);
    // The cell to walk to: the stop of the lift it rides back, the cell of the kennels' zone it walks into, or a cell
    // level with the Slig it is to shoot.
    std::optional<TaskStep> WalkToWhereTheErrandIsDone(Stepping& stepping);
    // Before the lever, to the floor of another Slig it can get to near it, to shoot it there: one asleep by the way
    // wakes as it goes by, and shoots.
    std::optional<TaskStep> WalkToTheFloorOfAnotherSligToShootItOnTheWay(Stepping& stepping);
    // No cell to walk to, or none the Slig stands at: it waits.
    std::optional<TaskStep> WaitWhenThereIsNoCellToWalkTo(Stepping& stepping);
    // AO: in reach of the lever where it stands already (within its box, a cell from the end it faces): pulled from
    // there, turned first.
    std::optional<TaskStep> PullTheLeverFromWhereItAlreadyStands(Stepping& stepping);
    // There already (within half a cell of the cell it walks to): turned to face the lever or the Slig, then the
    // lever pulled (pressed afresh each time).
    std::optional<TaskStep> TurnAndPullAtTheEndOfTheWay(Stepping& stepping);
    // The way from where it stands to the cell it walks to, by the floors, lifts and drops a Slig can use; with none,
    // it waits.
    std::optional<TaskStep> FindTheWayOn(Stepping& stepping);
    // The first step of that way that is not done: a walk to a cell it is within half a cell of is done.
    std::optional<TaskStep> FindTheFirstStepOfTheWayThatIsNotDone(Stepping& stepping);
    // Every 200 frames the log says where the Slig is and the step it takes.
    std::optional<TaskStep> NowAndThenSayWhereTheSligIs(Stepping& stepping);
    // The step is a lift: stepped onto, to within half a cell of its middle, then up or down held till it is at the
    // stop.
    std::optional<TaskStep> StepOntoALiftAndHoldTheWay(Stepping& stepping);
    // Along the floor: how far the walk goes in the same direction.
    std::optional<TaskStep> FindHowFarThisWalkGoes(Stepping& stepping);
    // The way it goes: AO, saving them: a hoist down at a ledge's end is walked off that end, held till it is down on
    // the floor below.
    std::optional<TaskStep> WorkOutWhichWayItGoes(Stepping& stepping);
    // Within half a cell of where the walk ends: it waits.
    std::optional<TaskStep> StopWhenTheWalkIsDone(Stepping& stepping);
    // Onto a lift's platform and the last two cells a step at a time; AO, into the kennels' zone: a step at a time
    // over the cells before a screen's edge.
    std::optional<TaskStep> WorkOutHowTheLastStepsAreTaken(Stepping& stepping);
    // AO: under a meat saw only when it will not come down while the Slig is there: stopped short of it until then.
    std::optional<TaskStep> WaitForAMeatSawToBeUp(Stepping& stepping);
    // AO: a Slog kennel on its floor ahead, not spent: up to it a step at a time, held facing it while it lets them
    // out, shot as they come.
    std::optional<TaskStep> HoldFacingAKennelAheadWhileItLetsSlogsOut(Stepping& stepping);
    // A step only: a tap while it stands.
    std::optional<TaskStep> TakeASingleStep(Stepping& stepping);
    // A step at a time onto a lift's platform and to the last cell it is going to.
    std::optional<TaskStep> TakeAStepOntoALiftOrToTheLastCell(Stepping& stepping);
    // AO, saving them: a ledge's end that is to be run off, a mine where it would come down at a walk: it runs along
    // the floor up to it and off it.
    std::optional<TaskStep> RunOffALedgesEndWhereAMineWouldCatchAWalk(Stepping& stepping);
    // end of the pieces of LeverStep

public:
    // An awake Slig of the floor at (x, y) as it is to someone on that screen (AE): 0 nothing to him (asleep,
    // taken over, another floor), 1 on the screen, 2 off it but coming or standing, 3 off it and walking away:
    // it neither sees nor hears what is on the screen until it is back
    static s32 SligAbout(const NavGraph& nav, const SligAt& slig, s32 x, s32 y, bool half);
    // The place for a sortie to the thing at node `use`: the nearest cell by it (three moves at most) that a
    // Slig on that floor doesn't see, on that screen. -1: none.
    static s32 Haven(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 use);
};

} // namespace BotAe
