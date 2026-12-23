#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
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

// Where the Slig in front is and the stretch of its beat seen so far: a cell either side at least.
std::optional<TaskStep> ClearSligTask::NoteTheBeatOfTheSligInFront(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    const Entity*& target = stepping.mTarget;
    const SligAt*& targetAt = stepping.mTargetAt;

    stepping.mLine = LineAt(nav, me.mX, me.mY, me.mHalf);
    stepping.mSligInFrontX = targetAt ? targetAt->mX : target->mLive ? target->mLiveX : target->CentreX();
    const s32& tx = stepping.mSligInFrontX;
    stepping.mSligInFrontY = targetAt ? targetAt->mY : target->mLive ? target->mLiveY : target->mY2;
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
    return std::nullopt;
}

// The place over the other's beat furthest from the Mudokons on its floor, where the Slig stands and fires as it
// comes by.
std::optional<TaskStep> ClearSligTask::FindWhereToStandToShootFromBehind(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32& line = stepping.mLine;
    const s32& ty = stepping.mSligInFrontY;

    stepping.mGrid = NavGraph::GridStep(me.mHalf);
    const s32& grid = stepping.mGrid;
    stepping.mStandX = me.mX;
    s32& standX = stepping.mStandX;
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
    return std::nullopt;
}

// Walks to that place (a walking Slig stops a cell or so after the key is let go), then fires out of the screen once
// no Mudokon is as near.
std::optional<TaskStep> ClearSligTask::StandThereAndShootWhenTheShotIsClear(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const SligAt*& targetAt = stepping.mTargetAt;
    const s32& tx = stepping.mSligInFrontX;
    const s32& grid = stepping.mGrid;
    s32& standX = stepping.mStandX;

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

// AE: a Slig in front at full size, from a half-scale floor: shot out of the screen (down and throw) once it is the
// nearest thing and no Mudokon is as near; the Slig stands where the Mudokons are furthest.
std::optional<TaskStep> ClearSligTask::ShootAFullSizeSligFromBehindFromAHalfScaleFloor(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const Entity*& target = stepping.mTarget;

    // (AE: one in front at full size, from a half-scale floor (Domain's take-over to shoot from behind): shot out of the screen
    // (Down + Throw) once it is the nearest thing to the Slig's x and will be when the shot goes off, no Mudokon as near
    // (BehindShotClear), as RaidStep does. Not walked after it: kept up with, the Slig never stood to fire (the Mines' path
    // 10, 2900 frames to and fro over the one of 987..1337). It stands over the place on the other's beat furthest from the
    // Mudokons on its floor, and fires as it comes by. "Use him to shoot the other in the foreground (very carefully, from
    // the right edge of the screen when the target Slig is also on the right)".)
    if (bot.IsAe() && target && !target->mHalf && me.mHalf && mLever == 0 && !mLiftReturning)
    {
        if (const std::optional<TaskStep> outcome = NoteTheBeatOfTheSligInFront(stepping))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = FindWhereToStandToShootFromBehind(stepping))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = StandThereAndShootWhenTheShotIsClear(stepping))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// Notes which Slig it shoots, and says so in the log the first time at each place; the look-outs of an earlier Slig
// are forgotten (AO).
std::optional<TaskStep> ClearSligTask::NoteWhichSligItShoots(Stepping& stepping, const SligAt& s)
{
    Bot& bot = stepping.mBot;

    stepping.mX = s.mX;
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
    return std::nullopt;
}

// Saving them: not while it is still coming down onto that Slig's floor, off a ledge or a hoist: its height is not
// the floor's yet.
std::optional<TaskStep> ClearSligTask::WaitWhileItComesDownOntoTheFloorOfTheSligShot(Stepping& stepping, const SligAt& s)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;

    // (saving them: not while it is still coming down onto that one's floor, off a ledge or a hoist: its height is not the
    // floor's yet, the Mudokons of the floor are not in the line as AoMudInLine has it, and the shot takes them. The Rupture
    // Farms return's path 16: Slig#9018 taken over, down off the boom machine's ledge at 3545,1179, fired at Slig#10002
    // asleep at 3412,1276 as it came down, and #10005 at 3464 between was shot four times out of four.)
    if (bot.SavesMudokons() && AoLanding(me, s.mY))
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// Holds the "look out" that is being said, and works out where the Slig shot will be when the shot goes off (it may
// be walking on).
std::optional<TaskStep> ClearSligTask::WorkOutWhereTheShotWillGo(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const s32& x = stepping.mX;

    // (saving them: not with a Mudokon that is to live in the line of the shot, stood or sat, between it and the
    // Slig it fires at or a cell beyond: turned to face first, then "look out", and fired only after it while they
    // are down (Mudokon::Brain_9_CrouchScrub: eSlig_LookOut -> Motion_55_Duck for 60). The
    // Stock Yards' path 2, Secret Area C: from 5710,795 at the Sligs of 5660 and 5435 with #8011 at 5636 and
    // #8013 at 5512 between, both shot, a11. "If a Mudokon is in the line of fire be sure to yell Look Out".)
    // (and from where the target will be when the shot goes off: walking on, it takes it past a Mudokon now behind it)
    stepping.mNow = static_cast<s32>(bot.Abe().mFrame);
    const s32& now = stepping.mNow;
    if (LookOutHeld(me.mMotion, now, mLookOutAt))
    {
        return TaskStep::Do(Prim::Wait(1, Btn::eSpeak7));
    }
    stepping.mAhead = x;
    s32& ahead = stepping.mAhead;
    if (mShotTargetFrame >= 0 && now > mShotTargetFrame && now - mShotTargetFrame <= 4)
    {
        ahead = x + (x - mShotTargetX) * kShotLead / (now - mShotTargetFrame);
    }
    mShotTargetX = x;
    mShotTargetFrame = now;
    stepping.mReachX = (ahead - me.mX) * (x - me.mX) > 0 && std::abs(ahead - me.mX) > std::abs(x - me.mX) ? ahead : x;
    return std::nullopt;
}

// A Mudokon is in the line of the shot: walked on past one stood in the line, "look out" said, and fired only once
// they have all been down for a while.
std::optional<TaskStep> ClearSligTask::LetTheMudokonsInTheLineOfTheShotDuckFirst(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const s32& x = stepping.mX;
    const s32& now = stepping.mNow;
    s32& ahead = stepping.mAhead;
    const s32& reachX = stepping.mReachX;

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
    return std::nullopt;
}

// AO: from where it is, however far on the screen, facing it (a shot goes 640); saving them, not with a Mudokon that
// is to live in the line of the shot.
std::optional<TaskStep> ClearSligTask::ShootInAoWithTheMudokonsInTheLineOfTheShotKeptSafe(Stepping& stepping, const SligAt& s)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const s32& x = stepping.mX;

    // (AO: from where it is, however far on the screen, facing it: a shot goes 640 (Bullet.cpp). Walked at it from
    // 275 off, it was held at 2413 by the stopper there and never fired: Zulag 2's path 10, the Slig of 2577.)
    if (!bot.IsAe())
    {
        if (const std::optional<TaskStep> outcome = WaitWhileItComesDownOntoTheFloorOfTheSligShot(stepping, s))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WorkOutWhereTheShotWillGo(stepping))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = LetTheMudokonsInTheLineOfTheShotDuckFirst(stepping))
        {
            return *outcome;
        }
        mClearSince = -1;
        return TaskStep::Do(TurnOrShoot(world, me, x < me.mX));
    }
    return std::nullopt;
}

// A Slig on its floor and screen: it is told which one is shot, and shot at (AO: after the Mudokons in the line of
// the shot are seen to).
std::optional<TaskStep> ClearSligTask::ShootTheSligOnItsFloor(Stepping& stepping, const SligAt& s)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& x = stepping.mX;

    if (!s.mPossessed && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me.mX, me.mY - 5))
    {
        if (const std::optional<TaskStep> outcome = NoteWhichSligItShoots(stepping, s))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = ShootInAoWithTheMudokonsInTheLineOfTheShotKeptSafe(stepping, s))
        {
            return *outcome;
        }
        return TaskStep::Do(Prim::Wait(2, AsSlig(me, &x)));
    }
    return std::nullopt;
}

// Shoots first: a Slig, awake or asleep, on its floor and screen (not as it rides a lift past it); AO, saving them:
// not with a Mudokon in the line of the shot, which is told "look out" first.
std::optional<TaskStep> ClearSligTask::ShootTheSligsOnItsFloor(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();

    // (shot first: one awake or asleep on its floor, on its screen; not as it rides a lift past it, where letting go of the
    // way it goes stops the lift)
    stepping.mRiding = me.mMotion == 47 || me.mMotion == 48;
    const bool& riding = stepping.mRiding;
    stepping.mHoldFire = mSetSlog != 0 && mSetPhase < SetPhase::eCalledBack;
    const bool& holdFire = stepping.mHoldFire;
    for (const SligAt& s : riding || holdFire ? NoneOf<SligAt>() : world.mSligs)
    {
        if (const std::optional<TaskStep> outcome = ShootTheSligOnItsFloor(stepping, s))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// AO: the Slogs awake on its floor and screen, which come at it, are shot as they come, from where it stands.
std::optional<TaskStep> ClearSligTask::ShootTheSlogsThatComeAtIt(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const bool& riding = stepping.mRiding;
    const bool& holdFire = stepping.mHoldFire;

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
    return std::nullopt;
}

} // namespace BotAe
