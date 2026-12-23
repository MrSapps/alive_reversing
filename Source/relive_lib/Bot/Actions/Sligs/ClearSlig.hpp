#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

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
    s32 mSetPhase = 0;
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
    // 0 the task itself, 1 to the spot, 2 chanting, 3 in the Slig
    s32 mPhase = 0;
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

public:
    // An awake Slig of the floor at (x, y) as it is to someone on that screen (AE): 0 nothing to him (asleep,
    // taken over, another floor), 1 on the screen, 2 off it but coming or standing, 3 off it and walking away:
    // it neither sees nor hears what is on the screen until it is back
    static s32 SligAbout(const NavGraph& nav, const SligAt& slig, s32 x, s32 y, bool half);
    // The place for a sortie to the thing at node `use`: the nearest cell by it (three moves at most) that a
    // Slig on that floor doesn't see, on that screen. -1: none.
    static s32 Haven(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 use);
};

} // namespace Bot
