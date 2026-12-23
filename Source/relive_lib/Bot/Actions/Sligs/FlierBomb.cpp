#include <cmath>
#include "../TaskBase.hpp"
#include "FlierBomb.hpp"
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

FlierBombTask::~FlierBombTask() = default;

// Whether the stretch from (x1, y1) to (x2, y2), widened by a flying Slig's half width (20) sideways, meets the upright
// wall at wx from wy1 down to wy2
static bool FlierWallAhead(s32 x1, s32 y1, s32 x2, s32 y2, s32 wx, s32 wy1, s32 wy2)
{
    if (std::max(y1, y2) < wy1 || std::min(y1, y2) > wy2)
    {
        return false;
    }
    return std::min(x1, x2) - 20 <= wx && std::max(x1, x2) + 20 >= wx;
}

TaskStep FlierBombTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* spawner = world.Find(mSpawner);
    if (!spawner)
    {
        return TaskStep::Failed("no such entity");
    }
    mFromSpawner = spawner->mKind == EntityKind::eFlierSpawner && bot.IsAe() && bot.SavesMudokons();
    // (found anew every so often and when one is dead: a way through the air for every place to throw from is
    // a lot to look for)
    if (mTargetsIn <= 0 || mKilled != world.mFleechKilled.size() || mState == 4)
    {
        // (a Slig a grenade has missed where it stood still, away from where the map puts it: where it stood. Zulag
        // 11's at 1762, thrown at at 1660 where it starts.)
        World here = world;
        for (Entity& e : here.mEntities)
        {
            const auto shift = mStoodAt.find(e.mId);
            if (shift != mStoodAt.end())
            {
                const s32 dx = shift->second - e.CentreX();
                e.mX1 += dx;
                e.mX2 += dx;
            }
        }
        // (Zulag 2's first flying Slig, the mines first: all of them, as the guide has it, the row of 1975..2149 too, 1354 from
        // the spawner of #7002)
        mTargets = Domain::FlierTargets(nav.Input(), here, *spawner, mBombFirst && !mBombFirstDone ? 1500 : 0);
        // (AE, saving them, the Brewery's path 3: for the Slogs of a stretch of the floor under Zulag 8's pens, and only
        // them, thrown at as mines are. "Take him back along your path, killing the Sloggie and Slogs".)
        if (mBurstX != 0)
        {
            mTargets = Domain::SlogTargets(nav.Input(), world, mBurstX, mBurstY);
        }
        mTargetsIn = 30;
        mKilled = world.mFleechKilled.size();
    }
    mTargetsIn--;
    std::vector<Domain::FlierTarget> targets = mTargets;
    // (the ones that can be got at as things are, and have not been given up on)
    targets.erase(std::remove_if(targets.begin(), targets.end(), [this](const Domain::FlierTarget& t)
                                 { return t.mShots.empty() || std::find(mGivenUp.begin(), mGivenUp.end(), t.mSlig) != mGivenUp.end(); }),
                  targets.end());
    const FlownAt& flown = world.mFlown;
    if (++mFrames > 15000)
    {
        // (the flying Slig burst first: left in it, Abe stood in his trance at the spawner and nothing he was told to do
        // after got done. Zulag 9 (Brewery path 9), the flying Slig held in cover at 1598,1474 by the Sligs of the
        // background on its way to the lever at 2008,1173, and "walk from 762,460 stuck" for the rest of the run.)
        if (flown.mLive && mGiveUpChants < 600)
        {
            if (mGiveUpChants++ == 0)
            {
                bot.Log("the Sligs are still there after 15000 frames: bursting the flying Slig");
            }
            return TaskStep::Do(Prim::Wait(1, Btn::eChant));
        }
        return TaskStep::Failed("the Sligs are still there after 15000 frames");
    }
    // With a lever to pull: that is all it is for, and it is done when the lever's switch has changed
    const Entity* lever = mLever ? world.Find(mLever) : nullptr;
    if (mLever && !lever)
    {
        return TaskStep::Failed("no such lever");
    }
    if (lever && !mLeverKnown)
    {
        mLeverKnown = true;
        mLeverWas = world.Switch(lever->mSwitch);
    }
    // With a security orb to burst it by: that, and it is done when the orb is gone
    const Entity* orb = mOrb ? world.Find(mOrb) : nullptr;
    if (orb && orb->mGone)
    {
        orb = nullptr;
    }
    // The one flying Slig does all a flying Slig is wanted for before it is burst (there may be no other): sent
    // for the Sligs, a Slig lock that is shut and near is opened first; sent for a lock, the Sligs are bombed
    // after. (The walkthrough of the Barracks' Slig bunks: "Talk to the Slig Lock... then fly your Slig all
    // the way to the bottom, then left, then up the middle of this area. Kill the Sligs along the way".)
    if (!mLock && !mLever && !mOrb && flown.mLive)
    {
        for (const Entity& e : world.mEntities)
        {
            if (!mLock && e.mKind == EntityKind::eSligLock && e.mSwitch > 1 && world.Switch(e.mSwitch) == 0 && world.mLockCodes.count(e.mId) != 0 && e.mHalf == flown.mHalf &&
                std::abs(e.CentreX() - flown.mX100 / 100) + std::abs((e.mY1 + e.mY2) / 2 - flown.mY100 / 100) <= 1200)
            {
                std::vector<std::pair<s32, s32>> corners;
                const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                if (Domain::FlierWay(nav.Input(), flown.mHalf, flown.mX100 / 100, flown.mY100 / 100, e.CentreX(), (e.mY1 + e.mY2) / 2, &gatesNow, corners, &bot.GetWorld()))
                {
                    mLock = e.mId;
                    bot.Log("SligLock#" + std::to_string(e.mId) + " is shut and the flying Slig can get to it: that first");
                }
            }
        }
    }
    // With a Slig lock: that until it is open
    const Entity* lockEntity = mLock ? world.Find(mLock) : nullptr;
    const auto code = world.mLockCodes.find(mLock);
    if (mLock && (!lockEntity || code == world.mLockCodes.end()))
    {
        return TaskStep::Failed("no such lock");
    }
    const Entity* lock = lockEntity && world.Switch(lockEntity->mSwitch) == 0 ? lockEntity : nullptr;
    const bool nothingLeft = mOrb ? !orb : mLock ? !lock && targets.empty() : lever ? world.Switch(lever->mSwitch) != mLeverWas : targets.empty();
    // (burst for a lever it did not get pulled, below: that is the end of it)
    if (!flown.mLive && lever && !nothingLeft && mShot >= 8 && mGiveUpChants > 0)
    {
        return TaskStep::Failed("the flying Slig does not get the lever pulled");
    }
    // (what could kill it, as it was in the last frames it lived: a Slig in its shoot motion, the other flying Slig after him. At a loss,
    // what is known of the killer is logged: Zulag 11's losses were put down to the Sligs of the background and to the other one
    // without a word of which)
    if (flown.mLive)
    {
        const s32 seenAt = static_cast<s32>(bot.Abe().mFrame);
        for (const SligAt& sl : world.mSligs)
        {
            if (sl.mShooting && !sl.mPossessed)
            {
                // (since when it has been shooting: a new spell when it was not the frame before)
                mSeenShootSince = seenAt - mSeenShootAt > 1 ? seenAt : mSeenShootSince;
                mSeenShootAt = seenAt;
                mSeenShootX = sl.mX;
                mSeenShootY = sl.mY;
                mSeenShootZ = sl.mZShoot;
            }
        }
        for (const FlierAt& f : world.mFliers)
        {
            if (f.mBrain == FlierBrain::eChasing || f.mBrain == FlierBrain::eSawHim)
            {
                mSeenFoeSince = seenAt - mSeenFoeAt > 1 ? seenAt : mSeenFoeSince;
                mSeenFoeAt = seenAt;
                mSeenFoeX = f.mX;
                mSeenFoeY = f.mY;
                mSeenFoeBrain = static_cast<s32>(f.mBrain);
            }
        }
        mSeenFlownAt = seenAt;
        mSeenFlownX = flown.mX100 / 100;
        mSeenFlownY = flown.mY100 / 100;
    }
    if (!flown.mLive)
    {
        // Abe: before it is his, or after it is gone
        if (mPhase == 2 || mPhase == 3)
        {
            if (mPhase == 3 && mOrb && orb && bot.SavesMudokons() && !mOrbStillSaid)
            {
                mOrbStillSaid = true;
                bot.Log("burst and SecurityOrb#" + std::to_string(mOrb) + " is still there");
            }
            // (gone on its way to an orb after what it was for was done: done, as it would have been had it been burst
            // there. The Barracks' path 14: got by the flying Slig of the portal's screen, five rewinds running for
            // want of another, and #3006 lost with them.)
            if (mPhase == 2 && mOrbAfter)
            {
                bot.Log("the flying Slig is gone on its way to SecurityOrb#" + std::to_string(mOrb) + ", after what it was for: done once he is himself again");
            }
            else if (mPhase == 2)
            {
                mLost++;
                bot.NoteFlierSeenGone();
                {
                    const s32 goneAt = static_cast<s32>(bot.Abe().mFrame);
                    std::string killer = "no Slig in its shoot motion nor the other flying Slig after him within 30 frames";
                    if (goneAt - mSeenShootAt <= 30)
                    {
                        killer = std::string(mSeenShootZ ? "a Slig of the background" : "a Slig") + " at " + std::to_string(mSeenShootX) + "," + std::to_string(mSeenShootY) + " in its shoot motion for " + std::to_string(mSeenShootAt - mSeenShootSince + 1) + " frames, from " + std::to_string(goneAt - mSeenShootSince) + " frames before";
                    }
                    else if (goneAt - mSeenFoeAt <= 30)
                    {
                        killer = std::string("the other flying Slig at ") + std::to_string(mSeenFoeX) + "," + std::to_string(mSeenFoeY) + (mSeenFoeBrain == 3 ? " chasing" : " that had seen him") + ", seen from " + std::to_string(goneAt - mSeenFoeSince) + " frames before";
                    }
                    bot.Log("the flying Slig is gone: " + std::to_string(mLost) + " lost, last at " + std::to_string(mSeenFlownX) + "," + std::to_string(mSeenFlownY) + " " + std::to_string(goneAt - mSeenFlownAt) + " frames before: " + killer);
                }
                if (mCrossLeg && bot.SavesMudokons())
                {
                    bot.NoteFlierLostHop(mCrossFromX, mCrossFromY, mCrossX, mCrossY);
                    bot.Log("the hop from " + std::to_string(mCrossFromX) + "," + std::to_string(mCrossFromY) + " to " + std::to_string(mCrossX) + "," + std::to_string(mCrossY) + " lost it: not flown again");
                }
                mLostAt = bot.Abe().mFrame;
                if (bot.SavesMudokons() && mLastFlownSet)
                {
                    bot.NoteFlierLostAt(mLastFlownX, mLastFlownY);
                }
            }
            mPhase = 4;
            mAfter = 0;
            mState = 0;
            mWay.clear();
        }
        if (mPhase == 4)
        {
            if (++mAfter < 45 || !bot.Abe().Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mPhase = 0;
        }
        if (nothingLeft || mOrbAfter)
        {
            return mGivenUp.empty() ? TaskStep::Done() : TaskStep::Failed("the flying Slig's grenades don't get every Slig");
        }
        if (mLost > 8)
        {
            return TaskStep::Failed("nine flying Sligs lost and the Sligs are still there");
        }
        if (bot.AbeNode() != mSpot)
        {
            // (into the stretch of the flying Slig that is to be had: its own, by the spawner)
            for (const Entity& flier : world.mEntities)
            {
                if (spawner && flier.mKind == EntityKind::eFlier && !flier.mGone && flier.mHalf == spawner->mHalf && world.Switch(flier.mSwitch) == 0 &&
                    std::abs(flier.CentreX() - spawner->CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner->mY1 + spawner->mY2) / 2) <= 1000)
                {
                    bot.LetDanger(flier.mSwitch, bot.Abe().mFrame + 3);
                    // (and in a hurry: it throws at where he stops)
                    bot.RunFor(20);
                    break;
                }
            }
            TaskStep step;
            if (!mGo)
            {
                mGo = GoToNode(mSpot);
            }
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        // (come up the hoist to it he may hang from it still, out of the flying Slig's sight: up, there is no
        // chanting from a ledge's edge)
        if (bot.Abe().mMove == Move::eHang)
        {
            return TaskStep::Do(Prim::Wait(3, Btn::eUp));
        }
        // (rolled in under something to get here: up, there is no chanting crouched. Terminal 5: "roll left under
        // the crates and stand up".)
        if (bot.Abe().mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!bot.Abe().Settled() && mPhase != 1)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // One on his screen to chant at (the spawner makes it as he stands here)
        const s32 cam = nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
        bool about = false;
        for (const FlierAt& f : world.mFliers)
        {
            about = about || nav.CameraOf(f.mX, f.mY - 20) == cam;
        }
        // (the chant is kept up a while when it flies off the screen: it comes round again, and a chant begun
        // anew each time is never done before it is gone)
        if (!about && (mPhase != 1 || ++mAway > 300))
        {
            mPhase = 0;
            // (one that was lost: the next is not waited for as long. And none to be had from this spawner is
            // kept: what it was wanted for is then done another way, or not)
            // (a spawner makes one a time, and is off again when that one is dead: with none about there is none
            // to wait for until its switch is on again, which is the plan's to see to. Terminal 5: lost on the
            // way to a lever three screens off, and its lever at 1187,460 has to be pulled anew.)
            // (and in the Brewery with none lost by this task: the one before burst or lost, the plan thought it on still. Zulag 11
            // in the full run c41: burst after 15000 frames held in cover, then 3000 frames waited, "no flying Slig came to be taken
            // over", and the spawner written off for good)
            // (AE, saving them, the Brewery: after one is lost, whatever other flying Slig is about off his screen: it is none of this
            // spawner's, which waits for its switch. Zulag 9's path 9: #1001's lost to the one of 1193,712, that one still about, and
            // he waited 900 frames for none instead of pulling Lever#1004 (sw55, a toggle) anew, nec/f_m8. After 400 frames: Zulag 2's
            // #7002 is made again 192 frames after it is lost, its switch set again by something else, and given up at 90 there was
            // no plan for the path, nec/f_m9)
            // (not Zulag 2's: no lever of his sets #2005's again, and the rewind after 900 frames is what got #13000 pulled, nec/f_m10)
            // (saving them, none about either: the same 400. Zulag 2's #7002 lost to the other flying Slig, which was gone too,
            // was given up 175 frames after, 17 short of the 192 the game takes to set its switch again, nec/f_m5)
            const bool othersOnly = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && !bot.Nav().Input().mZulag2 && mLost > 0;
            const s32 spawnerOffWait = SpawnerOffWait(bot.SavesMudokons(), !world.mFliers.empty(), othersOnly);
            if (spawner && spawner->mSwitch > 1 && world.Switch(spawner->mSwitch) == 0 && (mLost > 0 || (bot.IsAe() && bot.SavesMudokons() && world.mBrewery)) && spawnerOffWait >= 0 && mWaits > spawnerOffWait)
            {
                // (the last one gone is a loss whoever had it: both of Zulag 2's were lost, the second to the first's grenade)
                const u32 lostAt = mLost > 0 ? mLostAt : bot.FliersGoneAt();
                if (bot.SavesMudokons() && lostAt != 0)
                {
                    bot.NoteFlierLoss(lostAt);
                }
                return TaskStep::Failed("the flying Slig was lost and its spawner is off again", FailWhy::eOther, FailFlag::kSpawnerOff);
            }
            // (AE, saving them, the Barracks' path 14, Secret 20: the map's flying Slig, of no spawner, is not had again. Lost (the
            // moving mine lever 70 lets go meets it on its track at 604..700,377, some 50 frames after the pull,
            // s20/runs/n14s2), the secret is given up at once (Bot: its Mudokons), not rewound to and lost again 8 times)
            if (mLost > 0 && spawner && spawner->mKind == EntityKind::eFlier && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && bot.Nav().Input().mPath == 14)
            {
                return TaskStep::Failed("the map's flying Slig was lost", FailWhy::eMapFlierLost);
            }
            if (++mWaits > (mLost > 0 ? 900 : 3000))
            {
                // (the one he had was lost and no other came: taken back to before that, as a Mudokon a task
                // can't do without is. The Barracks' Slig bunks: his flying Slig met the other one of that
                // room four frames otherwise than in the run before, was lost, and with the spawner written
                // off there was no plan left for the path.)
                if (mLost > 0 && mLostAt != 0)
                {
                    bot.WantLossRewind(mLostAt);
                    return TaskStep::Failed("the flying Slig was lost and no other came");
                }
                bot.NoFlier(mSpawner);
                return TaskStep::Failed("no flying Slig came to be taken over");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        if (about)
        {
            mAway = 0;
        }
        if (mPhase != 1)
        {
            mPhase = 1;
            bot.Log("a flying Slig is about: chanting to take it over");
        }
        return TaskStep::Do(Prim::Wait(1, Btn::eChant));
    }

    // The flying Slig
    mWaits = 0;
    if (mPhase != 2 && mPhase != 3)
    {
        mPhase = 2;
        mState = 0;
        mCrossLeg = false;
        mCrossLooking = false;
        mCrossRouteGoal = 0;
        mLeverDash = false;
        mDashHang = false;
        mLeverHold = 0;
        bot.Log("in the flying Slig at " + std::to_string(flown.mX100 / 100) + "," + std::to_string(flown.mY100 / 100) + ": " + (orb ? "SecurityOrb#" + std::to_string(mOrb) + " to burst it by" : lever ? "Lever#" + std::to_string(mLever) + " to pull" : std::to_string(targets.size()) + " Sligs to get"));
        // (the chant let go first, or it would burst)
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AE, saving them, the Brewery's Zulag 2: the first flying Slig, #7002's or #7003's, taken over for Lever#10000, gets the
    // mines in its reach first, while it is by its spawner: "Use him to blow up the other Slig ... and all of the mines, then
    // fly left past Abe. Fly past the lower electric gate and go down to pull a lever". The row of 2783..2849 is in no
    // other's reach and Abe has no grenades in the path; burst at #10000, there was none left for it and the pair #2004
    // and #2006, who need it gone, were "can't be had" for good, z2/runs/r40_s1.)
    const bool zulag2 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2;
    if (zulag2 && !mBombFirst && mPhase == 2 && mLever == 10000 && (mSpawner == 7002 || mSpawner == 7003) && lever && world.Switch(lever->mSwitch) == 0)
    {
        mBombFirst = true;
        mLeverAfter = mLever;
        mLever = 0;
        mLeverKnown = false;
        mTargetsIn = 0;
        mShot = 0;
        mState = 0;
        mLegFrames = 0;
        mWay.clear();
        mCorner = 0;
        bot.Log("the mines in reach first, then Lever#10000");
        return TaskStep::Do(Prim::Wait(1));
    }
    const s32 bx = flown.mX100 / 100;
    const s32 by = flown.mY100 / 100;
    mLastFlownX = bx;
    mLastFlownY = by;
    mLastFlownSet = true;
    const bool still = flown.mVelX100 == 0 && flown.mVelY100 == 0;
    if (nothingLeft || mPhase == 3)
    {
        if (mSecondFirst && mLever == 2002 && flown.mLive && mPhase != 3)
        {
            mSecondFirst = false;
            mLever = mLeverAfter;
            mLeverKnown = false;
            mShot = 0;
            mState = 0;
            mLegFrames = 0;
            mWay.clear();
            mCorner = 0;
            bot.Log("Lever#2002 is pulled: on to Lever#" + std::to_string(mLever));
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mBombFirst && !mBombFirstDone && flown.mLive && mPhase != 3)
        {
            mBombFirstDone = true;
            mGivenUp.clear();
            mLever = mLeverAfter;
            // (and Lever#2002 on the way, sw7, the trap door the pair #2004/#2006 drop through: "At the end ... pull the
            // lever". Pulled by #2005's after the cage, its spawner was off and nothing turned it on again.)
            const Entity* second = world.Find(2002);
            if (second && second->mKind == EntityKind::eLever && world.Switch(second->mSwitch) == 0)
            {
                mLever = 2002;
                mSecondFirst = true;
            }
            mLeverKnown = false;
            mTargetsIn = 0;
            mShot = 0;
            mState = 0;
            mLegFrames = 0;
            mWay.clear();
            mCorner = 0;
            bot.Log("the mines are got: on to Lever#" + std::to_string(mLever));
            return TaskStep::Do(Prim::Wait(1));
        }
        // (not burst with more for it to do in the plan: the next step finds him in it. The Barracks' path 14:
        // the levers of 214 and 208 with the one flying Slig the lever of 210 lets out.)
        // (nor once its Sligs are got: Zulag 11, the lever at 2008,1173 after the three Sligs of floor 1400, by the
        // flying Slig at 1931,1400 by it. Burst there, the next one came from 1056,425 past the Sligs of the
        // background and was shot each time.)
        // (AE, saving them, the Brewery's path 3: a pen's lever pulled, its Mudokon waited for to drop, which its timer does a
        // little after. Planned again at once, the trap door still shut, the lever was pulled back each time.)
        if (lever && mPhase != 3 && mPenWait < 240 && Domain::IsPenLever(nav.Input(), world, *lever))
        {
            bool up = false;
            for (const Entity& e : world.mEntities)
            {
                up = up || (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && std::abs(e.mLiveX - (lever->CentreX() + 49)) <= 30 && e.mLiveY <= 650);
            }
            if (up)
            {
                if (mPenWait++ == 0)
                {
                    bot.Log("the lever is pulled: its Mudokon waited for to drop");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        // (AE, saving them, Zulag 2: #2005's, its lever pulled, on to Lever#2002 before it is burst, if that is still to pull.
        // Burst, its spawner turns switch 4 off and there is no flying Slig left for #2002's trap door, which the pair #2004
        // and #2006 drop through to their portal (z2/runs/d2.end.json); the cage's plan has no step for #2002, the pair's
        // other needs (the mine rows, switch 5) not being met then.)
        // (Kept from #13000 itself, before the cage: burst there, the flying Slig on its round by #13000 was left, and its
        // grenades got the cage's three as he chanted at 2512,459, z2/runs/f52_s1/s2. Kept, it blows that one up on the way,
        // "by the Mudokons in the cage, pull the lever, and blow up the other flying Slig", below.)
        if (lever && flown.mLive && mPhase != 3 && !mOnToSecond && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 && mSpawner == 2005)
        {
            const Entity* second = world.Find(2002);
            if (second && second->mKind == EntityKind::eLever && second->mId != mLever && world.Switch(second->mSwitch) == 0)
            {
                mOnToSecond = true;
                // (and the one by #13000 is not let be from before: waited for ten seconds on the way to #13000, it was still let
                // be as this one flew past it to #2002, and it got it, z2/runs/f53_s1)
                mFoeIgnoreFrames = 0;
                mFoeWaitFrames = 0;
                mLever = second->mId;
                mLeverKnown = false;
                mShot = 0;
                mState = 0;
                mLegFrames = 0;
                mWay.clear();
                mCorner = 0;
                bot.Log("the lever is pulled: on to Lever#2002 with the flying Slig before it is burst");
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        // (and with #2002 pulled, on to the Sligs it is to bomb for the pair too, #4001 and #4002 over their portal, as the plan
        // for them has it: "Have the flying Slig of FlierSpawner#2005 pull Lever#2002 sw7 on, ..., Bomb Sligs #4001 #4002
        // with the flying Slig of FlierSpawner#2005", z2/runs/f20_s1)
        if (lever && flown.mLive && mPhase != 3 && mOnToSecond && !mOnToSligs && mLever == 2002 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2)
        {
            mOnToSligs = true;
            mLever = 0;
            mLeverKnown = false;
            mTargetsIn = 0;
            mShot = 0;
            mState = 0;
            mLegFrames = 0;
            mWay.clear();
            mCorner = 0;
            bot.Log("Lever#2002 is pulled: on to the Sligs with the flying Slig before it is burst");
            return TaskStep::Do(Prim::Wait(1));
        }
        // (saving them: kept only when the plan's very next step is its own. With steps of Abe's between, he stood in his trance
    // at 1137,980 (the Barracks' path 7, lock #9002, then wheel #9000, then the Sligs) and "walk from 1137,980 stuck". Burst,
    // the spawner goes off and the replan pulls its lever again if a flying Slig is still wanted.)
    const std::string spawnerName = "FlierSpawner#" + std::to_string(mSpawner) + " ";
    if (mPhase != 3 && (bot.SavesMudokons() ? bot.PlanNext(spawnerName) : bot.PlanLater(spawnerName)))
        {
            bot.Log(std::string(mOrb ? "the orb is gone" : lock ? "the lock is open" : lever ? "the lever is pulled" : "no Slig left for it") + ": the flying Slig is kept for what the plan has for it next");
            return TaskStep::Done();
        }
        // (AE, saving them, the Barracks: burst by a security orb on the screen of a bird portal it can get to rather
        // than where it is, which the Domain plans as a step of its own (Domain::Builder::Fliers) but the plan of the
        // moment may not have. The Barracks' path 14: let out for the door's switch 218, it pulled the lever of 214 and
        // was burst there, and the orb #5001 over portal #5002 was left with no flying Slig to be had again.)
        if (mPhase != 3 && !mOrb && bot.IsAe() && bot.SavesMudokons() && world.mBarracks)
        {
            const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
            for (const Entity& e : world.mEntities)
            {
                if (mOrb || e.mKind != EntityKind::eSecurityOrb || e.mGone || e.mHalf != flown.mHalf)
                {
                    continue;
                }
                bool portal = false;
                for (const Entity& p : world.mEntities)
                {
                    portal = portal || (p.mKind == EntityKind::eBirdPortal && !p.mGone && p.mRescuePortal && p.mHalf == e.mHalf && nav.CameraOf(p.CentreX(), p.mY2 - 5) == nav.CameraOf(e.mX1, e.mY1));
                }
                // (or one on the screen of a Slig its grenades were given up on: with the orb gone, Abe takes that one over
                // from under its floor. The Barracks' path 7: Slig#5005 walks 787..837 on floor 620 under the orb of
                // 933,704, the way to Suite B is past it, and he died twelve times jumping by it.)
                bool given = false;
                for (const SligAt& s : mGivenUp.empty() ? std::vector<SligAt>{} : world.mSligs)
                {
                    given = given || (!s.mPossessed && s.mHalf == e.mHalf && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(e.mX1, e.mY1));
                }
                portal = portal || given;
                std::vector<std::pair<s32, s32>> corners;
                // (from a little way out too, where it hangs tucked in under a ledge's end: the legs to it are found so)
                bool reach = portal && Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld());
                for (s32 dy = 15; given && !reach && dy <= 30; dy += 15)
                {
                    reach = Domain::FlierWay(nav.Input(), flown.mHalf, bx, by + dy, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld()) ||
                            Domain::FlierWay(nav.Input(), flown.mHalf, bx + dy, by, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld()) ||
                            Domain::FlierWay(nav.Input(), flown.mHalf, bx - dy, by, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld()) ||
                            Domain::FlierWay(nav.Input(), flown.mHalf, bx, by - dy, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld());
                }
                if (reach)
                {
                    mOrb = e.mId;
                    mOrbAfter = true;
                    mOrbThrowSet = false;
                    mOrbThrows = 0;
                    mOrbGrenadeGaveUp = false;
                    mOrbGrenaded = false;
                    mOrbStillSaid = false;
                    mShot = 0;
                    mState = 0;
                    mLegFrames = 0;
                    mSince = 0;
                    bot.Log(std::string(lock ? "the lock is open" : lever ? "the lever is pulled" : "no Slig left for it") + ": on to SecurityOrb#" + std::to_string(e.mId) + " at " + std::to_string(e.mX1) + "," + std::to_string(e.mY1) + (given ? " over a Slig given up on" : " over a bird portal's screen") + ", to be burst by it");
                }
            }
            if (mOrb)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        // (AE, saving them: the orb got by a grenade, the chant held a while for the other flying Slig about, its blast being the
        // chant's only use now: the other one is left to come by and the chant is not wasted on a screen it will shoot)
        if (mPhase != 3 && mOrb && mOrbGrenaded && bot.IsAe() && bot.SavesMudokons() && mBurstWait < 450)
        {
            const FlierAt* other = nullptr;
            for (const FlierAt& f : world.mFliers)
            {
                if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && std::abs(f.mX - bx) < 400 && std::abs(f.mY - by) < 200)
                {
                    other = &f;
                }
            }
            if (other)
            {
                if (mBurstWait++ == 0)
                {
                    bot.Log("the orb is gone: the chant held for the other flying Slig at " + std::to_string(other->mX) + "," + std::to_string(other->mY) + " to come by");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (mPhase != 3)
        {
            mPhase = 3;
            bot.Log(std::string(mOrb ? "the orb is gone" : lock ? "the lock is open" : lever ? "the lever is pulled" : "no Slig left for it") + ": bursting the flying Slig");
        }
        mLastHeld = 0;
        return TaskStep::Do(Prim::Wait(1, Btn::eChant));
    }
    const Domain::FlierTarget* target = nullptr;
    for (const Domain::FlierTarget& t : targets)
    {
        if (t.mSlig == mTarget && !lock && !lever && !orb)
        {
            target = &t;
        }
    }
    // A lever is pulled like a grenade is thrown: flown to a place by it, facing it, and action there. From its
    // left first, then from its right (FlierFlight::LeverPull).
    FlierFlight::Shot pull;
    if (lock)
    {
        // (in the middle of its box, come at from one side and then from the other)
        pull.mX = lock->CentreX();
        pull.mY = (lock->mY1 + lock->mY2) / 2;
        pull.mFaceLeft = mShot % 2 == 0;
        pull.mLandX = pull.mX;
        pull.mWaitX = pull.mX;
        pull.mWaitY = pull.mY;
        if (mShot >= 8)
        {
            return TaskStep::Failed("the flying Slig does not get to the lock");
        }
    }
    else if (lever && !orb)
    {
        pull = Domain::FlierLeverPull(nav.Input(), world, *lever, mShot % 2 == 1);
        // (Zulag 2's first flying Slig: #2002 not pulled from either side, on to Lever#10000 all the same; failed, the
        // flying Slig was lost with #10000 not pulled and he was shut in at 1887,1140 for good, z2/runs/r45_s1)
        if (mShot >= 8 && mSecondFirst && flown.mLive)
        {
            mSecondFirst = false;
            mLever = mLeverAfter;
            mLeverKnown = false;
            mShot = 0;
            mState = 0;
            mLegFrames = 0;
            mWay.clear();
            mCorner = 0;
            bot.Log("Lever#2002 is not pulled: on to Lever#" + std::to_string(mLever));
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mShot >= 8)
        {
            // (AE, saving them, the Brewery's path 3: burst first, not left in it: he stood in his trance at the spawner and
            // every walk after was stuck. Zulag 8, the lever of 27 at 2963.)
            if (flown.mLive && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 3 && mGiveUpChants < 600)
            {
                if (mGiveUpChants++ == 0)
                {
                    bot.Log("the flying Slig does not get the lever pulled: bursting it");
                }
                return TaskStep::Do(Prim::Wait(1, Btn::eChant));
            }
            return TaskStep::Failed("the flying Slig does not get the lever pulled");
        }
    }
    else if (orb)
    {
        // (under it, inside the blast of its bursting: an air explosion's reaches 60 either side and 60 up from a
        // little over it, SecurityOrb::VTakeDamage dies of any. The orb is drawn from its place up.)
        pull.mX = orb->mX1;
        pull.mY = orb->mY1 + 30;
        pull.mFaceLeft = mShot % 2 == 0;
        pull.mLandX = pull.mX;
        pull.mWaitX = pull.mX;
        pull.mWaitY = pull.mY;
        if (mShot >= 8)
        {
            return TaskStep::Failed("the flying Slig does not get to the orb");
        }
    }
    else if (!target)
    {
        if (mTarget != 0 && !mRetarget)
        {
            bot.Log("the grenade got Slig#" + std::to_string(mTarget));
        }
        mRetarget = false;
        // The nearest next; last one whose place is on the screen with no Slig there to be seen: it has gone off on
        // its beat, and one nearer its place is another's. (Zulag 11: once the one at 1712 was got, Slig#7000 of
        // 1662 was off by 1937, and grenades went down at 1662 for it.)
        const auto score = [&](const Domain::FlierTarget& t)
        {
            s32 d = std::abs(t.mX - bx) + std::abs(t.mFloorY - by);
            if (!t.mMine && nav.CameraOf(t.mX, t.mFloorY - 5) == nav.CameraOf(bx, by))
            {
                bool there = false;
                for (const SligAt& sl : world.mSligs)
                {
                    there = there || (sl.mSeen && !sl.mPossessed && sl.mHalf == flown.mHalf && std::abs(sl.mY - t.mFloorY) <= 25 && std::abs(sl.mX - t.mX) <= 150);
                }
                d += there ? 0 : 100000;
            }
            // (Zulag 2's first flying Slig, the mines first: those in its spawner's usual reach before the row of 1975..2149,
            // which takes it left past where #7003's comes at it: the first for #4001 there, it was lost, z2/runs/r44_s1)
            if (t.mMine && mBombFirst && !mBombFirstDone && std::abs(t.mX - spawner->CentreX()) + std::abs(t.mFloorY - (spawner->mY1 + spawner->mY2) / 2) > 1200)
            {
                d += 50000;
            }
            // (AE, saving them, the Brewery's Zulag 2: a mine thrown at from nowhere with room over it to rise out of the
            // blast last. Mine#4002 from 1895,1180, under the floor of 1800..1975 at 1140: the mines' blast reached it
            // there, 8 frames after the grenade, z2/runs/t32; from 2095, with the others gone, there is room.)
            if (t.mMine && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2)
            {
                bool room = false;
                for (const FlierFlight::Shot& s : t.mShots)
                {
                    room = room || Domain::FlierRoomAbove(nav.Input(), flown.mHalf, s.mWaitX, s.mWaitY);
                }
                d += room ? 0 : 50000;
            }
            return d;
        };
        for (const Domain::FlierTarget& t : targets)
        {
            if (!target || score(t) < score(*target))
            {
                target = &t;
            }
        }
        mTarget = target->mSlig;
        mShot = 0;
        mRounds = 0;
        mState = 0;
        mLegFrames = 0;
        mHasLastSlig = false;
    }
    // The Slig itself, if it is to be seen: it walks its floor
    const SligAt* live = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (target && s.mSeen && !s.mPossessed && s.mHalf == flown.mHalf && std::abs(s.mY - target->mFloorY) <= 25 && std::abs(s.mX - target->mX) <= 150 && (!live || std::abs(s.mX - target->mX) < std::abs(live->mX - target->mX)))
        {
            live = &s;
        }
    }
    // (none there: one of its floor further off that is no nearer another of the Sligs still to get, gone off
    // there on its beat. Zulag 11: Slig#7000 of 1662 walks to 1937 once the one by it is got.)
    for (const SligAt& s : world.mSligs)
    {
        if (!target || live == &s || !s.mSeen || s.mPossessed || s.mHalf != flown.mHalf || std::abs(s.mY - target->mFloorY) > 25 || std::abs(s.mX - target->mX) <= 150 || (live && std::abs(live->mX - target->mX) <= 150))
        {
            continue;
        }
        bool other = false;
        for (const Domain::FlierTarget& t : mTargets)
        {
            other = other || (t.mSlig != target->mSlig && !t.mMine && std::abs(t.mFloorY - target->mFloorY) <= 25 && std::abs(s.mX - t.mX) < std::abs(s.mX - target->mX));
        }
        if (!other && (!live || std::abs(s.mX - target->mX) < std::abs(live->mX - target->mX)))
        {
            live = &s;
        }
    }
    // (found off its place: its places to throw from are worked out again for where it is now. Zulag 11: the last
    // of the three walking 1934..2012, grenades still planned for its place at 1662)
    if (target && live && std::abs(live->mX - target->mX) > 150 && mStoodAt[mTarget] != live->mX && std::abs(mStoodAt[mTarget] - live->mX) > 60)
    {
        mStoodAt[mTarget] = live->mX;
        mTargetsIn = 0;
        mShot = 0;
        mState = 0;
        mLegFrames = 0;
        bot.Log("Slig#" + std::to_string(mTarget) + " is off its place, at " + std::to_string(live->mX) + ": thrown at there");
        return TaskStep::Do(Prim::Wait(1));
    }
    if (target && mShot >= target->mShots.size())
    {
        mShot = 0;
        if (++mRounds >= 3)
        {
            bot.Log("no grenade gets Slig#" + std::to_string(mTarget) + ": left");
            mGivenUp.push_back(mTarget);
            bot.NoBomb(mTarget);
            mTarget = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    const FlierFlight::Shot& shot = target ? target->mShots[mShot] : pull;
    const s32 fuse = shot.mFrames;
    // What is held now is not seen in its speed until the frame after next (measured: the run in to where it
    // waits went 10 pixels too far with each frame's buttons chosen for the speed it had then). So the buttons
    // are chosen for where it will be once the ones held last frame have had their effect. keep: never the
    // button that would turn it round (the way it is not to face).
    const u32 pending = mLastHeld;
    mLastHeld = 0;
    // (AE, saving them, Zulag 2: never down onto the rows of mines on its floor. r16: the first flying Slig taken over there,
    // held at 2104,1153, went down onto the mine of 2100..2149 at 2107,1226 and was blown up)
    const bool overMines = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2;
    const auto steerTo = [this, &flown, &world, overMines, pending](s32 x, s32 y, u32 never = 0)
    {
        if (overMines)
        {
            const s32 fx = flown.mX100 / 100;
            for (const Entity& mine : world.mEntities)
            {
                if (mine.mKind == EntityKind::eMine && !mine.mGone && mine.mHalf == flown.mHalf && std::max(fx, x) + 35 >= mine.mX1 && std::min(fx, x) - 35 <= mine.mX2)
                {
                    y = std::min(y, mine.mY1 - 35);
                }
            }
        }
        s32 velX = flown.mVelX100;
        s32 velY = flown.mVelY100;
        FlierFlight::Step(velX, velY, pending);
        mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, x, y) & ~never;
        // (never faster than three pixels a frame: at its top speed it is past a corner before it has turned,
        // and off what it flies into it bounces as fast as it came. Measured in the Barracks' path 1, where
        // it went to and fro for good in a pocket between two floors.)
        if (velX > kFlierPace)
        {
            mLastHeld &= ~static_cast<u32>(Btn::eRight);
        }
        if (velX < -kFlierPace)
        {
            mLastHeld &= ~static_cast<u32>(Btn::eLeft);
        }
        if (velY > kFlierPace)
        {
            mLastHeld &= ~static_cast<u32>(Btn::eDown);
        }
        if (velY < -kFlierPace)
        {
            mLastHeld &= ~static_cast<u32>(Btn::eUp);
        }
        return TaskStep::Do(Prim::Wait(1, mLastHeld));
    };
    if (mFrames % 300 == 0)
    {
        bot.Log("the flying Slig is at " + std::to_string(bx) + "," + std::to_string(by) + " going " + std::to_string(flown.mVelX100) + "," + std::to_string(flown.mVelY100) + ", state " + std::to_string(mState) + (lever ? " for the lever from " : " for Slig#" + std::to_string(mTarget) + " from ") + std::to_string(shot.mX) + "," + std::to_string(shot.mY));
    }
    // Another flying Slig on its screen, on the way to a lock: that one bombs the one he flies as soon as it
    // faces it (CanChase: on the screen shown and facing what he controls; measured in the Barracks' path 7,
    // lost 58 frames after it came up into the other's shaft). So it keeps behind the other, a hundred off at its
    // height, and where there is no getting behind it stays where it is with its own height to the other's;
    // and it throws when its grenade would meet the other on its way (thrown 5 over its point at 5.7 a frame
    // One on the next screen on the way is waited for from this one: it sees and bombs only what is on the screen
    // shown, which is the one of the flying Slig he flies (CanChase). So from a place on this screen where a
    // grenade's flight (FlierFlight::GrenadeAt, followed until it meets a line) comes onto the other's track 70
    // or more away, and thrown when the other will be where the grenade is. The Barracks' path 14: the one of
    // 786 to 1071 over the lever of 214, from over the ledge at 697,1385; met on its own screen it won as
    // often as not.
    if (lock || lever || orb)
    {
        const s32 goalX = orb ? orb->mX1 : lock ? lock->CentreX() : lever->CentreX();
        const s32 myCam = nav.CameraOf(bx, by - 20);
        const auto clearTo = [&](s32 x, s32 y, bool left, s32 frames, s32& gx, s32& gy)
        {
            s32 lastX = x;
            s32 lastY = y - 5;
            for (s32 t = 1; t <= frames; t++)
            {
                FlierFlight::GrenadeAt(x, y, left, t, gx, gy);
                if (Domain::SightBlocked(nav.Input(), flown.mHalf, lastX, lastY, gx, gy, true))
                {
                    return false;
                }
                lastX = gx;
                lastY = gy;
            }
            return true;
        };
        // (AE, saving them, the Barracks' path 14, Secret 20: lever 70 lets the moving bomb of 424,369 out of its pocket by the slam
        // door of 500..524,340 (sw70: no grenade gets in before), and it goes at 6 a frame up to 313, along to 607, down to 377, on
        // through the gap of 625..675,340..400 to 700, down and along the floor to the Mudokons. Up the column of 606 after the
        // pull the flying Slig met it there 79 frames on, s20/runs/m14_s2. So first, at its top speed, through that gap ahead of
        // it to 742,357 at the right of its screen, and a grenade at it head on as it comes along 377 (a grenade goes off on what
        // it touches that can blow up, Grenade::OnCollision_InstantExplode, and its blast takes a moving bomb, MovingBomb::
        // VTakeDamage). Kept on its screen: off the screen shown, a grenade does not go off.)
        // (then the moving bomb of sw76, parked at the end of its track at 1673,459 over the floor the Mudokons are led along to
        // the bird portal of 1713: left alive it is made again at 974,314 when Abe's screen takes it in, and with 76 on it comes
        // straight down the column of 975 and blew up by him at 962,480, i15_s2. A grenade at it from the corridor under the
        // block of 1625..1675,380..400 (from over that block it comes down on the block): thrown from 1565,416 (from 1571,397 it hit the side of that block at 389) it comes down by
        // it at 1652..1678 or meets it, 90 and more off the flying Slig, and over 100 off the Mudokons of 1775..1824.)
        if (lever && spawner->mKind == EntityKind::eFlier && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && nav.Input().mPath == 14 &&
            mInterceptFrames >= 400 && mPhase75 == 0 && mParkKill < 2 && world.Switch(lever->mSwitch) == 0)
        {
            // (and first the one of sw75 parked at the end of its track at 1348,464 under the block of 1325..1350,340..420: Abe
            // walks the floor under it to 1512 and it took him at 1312, i15_s2. From 1225,395 a grenade comes down by it at 1320..
            // 1347 or meets it, under that block's foot at 420, 95 and more off the flying Slig.)
            struct ParkedBomb final
            {
                s32 mX;
                s32 mY;
                s32 mThrowX;
                s32 mThrowY;
                s32 mFromX;
                s32 mToX;
            };
            static constexpr ParkedBomb kParked[2] = {{1348, 464, 1225, 395, 1100, 1300}, {1673, 459, 1565, 416, 1480, 1640}};
            const ParkedBomb& target = kParked[mParkTarget];
            const RockAt* parked = nullptr;
            for (const RockAt& m : world.mAeMovingBombs)
            {
                if (m.mMotion == 0 && !m.mHalf && std::abs(m.mX - target.mX) <= 15 && std::abs(m.mY - target.mY) <= 15)
                {
                    parked = &m;
                }
            }
            if (mParkKill == 1)
            {
                mParkKillFrames++;
                if ((!parked && mParkKillFrames > 10) || mParkKillFrames > 90)
                {
                    // (AE, saving them: a bomb looked for and not seen gone is not gone on from: the grenade that did not get it, bounced
                    // off what was short of it (1573,414: 1585,400, 1623,397, back to 1609,427 in b14_s2t), is thrown again from a place
                    // the arc clears, up to three throws, as one that missed is not thrown from twice.)
                    if (FlierFlight::ThrowAgain(parked != nullptr, mParkTries))
                    {
                        bot.Log("the parked moving bomb at " + std::to_string(target.mX) + "," + std::to_string(target.mY) + " still there after the grenade from " + std::to_string(mParkThrowX) + "," + std::to_string(mParkThrowY) + ": thrown at again from a place that clears");
                        mParkMissed.push_back({mParkThrowX, mParkThrowY});
                        mParkTries++;
                        mParkKill = 0;
                        mParkKillFrames = 0;
                        mParkFacing = 0;
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    bot.Log("the parked moving bomb at " + std::to_string(target.mX) + "," + std::to_string(target.mY) + (parked ? " still there after the grenade" : " gone") + ": on for the lever");
                    mParkTarget++;
                    mParkMissed.clear();
                    mParkTries = 0;
                    mParkKill = mParkTarget >= 2 ? 2 : 0;
                    mParkKillFrames = 0;
                    mParkFacing = 0;
                    mState = 0;
                    mLegFrames = 0;
                    mWay.clear();
                    mCorner = 0;
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            if (parked && bx >= target.mFromX && bx <= target.mToX && by >= 330 && by <= 470)
            {
                // (the usual place, or where a grenade comes down by the bomb with its arc clear of the lines, and not where one missed from)
                const auto arcClear = [&](s32 x, s32 y)
                {
                    s32 gx = 0;
                    s32 gy = 0;
                    return clearTo(x, y, false, 18, gx, gy);
                };
                s32 kThrowX = target.mThrowX;
                s32 kThrowY = target.mThrowY;
                if (bot.SavesMudokons())
                {
                    FlierFlight::ParkedBombSpot(target.mThrowX, target.mThrowY, parked->mX, parked->mY, mParkMissed, mParkTries, arcClear, kThrowX, kThrowY);
                }
                if (mParkKillFrames == 0)
                {
                    bot.Log("the moving bomb parked at " + std::to_string(parked->mX) + "," + std::to_string(parked->mY) + ": a grenade at it from " + std::to_string(kThrowX) + "," + std::to_string(kThrowY) + " first");
                }
                mParkKillFrames++;
                // (AE, saving them: or wherever the grenade comes down by the bomb, not only from the spot steered to: it came to rest
                // 11 right of it and hung there 300 frames, the only way nearer left being the one stripped below, nec/f_m5)
                const bool slow = std::abs(flown.mVelX100) <= 60 && std::abs(flown.mVelY100) <= 60;
                const bool missedFrom = bot.SavesMudokons() && FlierFlight::NearMissed(mParkMissed, bx, by);
                const bool there = slow && !missedFrom && ((std::abs(bx - kThrowX) <= 8 && std::abs(by - kThrowY) <= 6) || (bot.SavesMudokons() && FlierFlight::GrenadeComesDownBy(bx, by, false, 18, parked->mX, parked->mY, 20, 20) && arcClear(bx, by)));
                mParkFacing = flown.mFacingLeft ? 0 : mParkFacing + 1;
                if (there && mParkFacing >= 3)
                {
                    s32 gx = 0;
                    s32 gy = 0;
                    FlierFlight::GrenadeAt(bx, by, false, 18, gx, gy);
                    bot.Log("a grenade at the parked moving bomb from " + std::to_string(bx) + "," + std::to_string(by) + ", down by " + std::to_string(gx) + "," + std::to_string(gy) + (arcClear(bx, by) ? "" : " (the arc meets a line)"));
                    mParkKill = 1;
                    mParkKillFrames = 0;
                    mParkThrowX = bx;
                    mParkThrowY = by;
                    return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                }
                // (there facing left, turned by a press of left on the way: a tap of right turns it, 1569,415 in i15_s2)
                if (there && flown.mFacingLeft && (mParkKillFrames % 12) == 0)
                {
                    return TaskStep::Do(Prim::Wait(1, Btn::eRight));
                }
                if (there)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                if (mParkKillFrames > 300)
                {
                    bot.Log("not at the place for a grenade at the parked moving bomb: on for the lever");
                    mParkTarget++;
                    mParkKill = mParkTarget >= 2 ? 2 : 0;
                    mParkKillFrames = 0;
                    mParkFacing = 0;
                }
                else
                {
                    s32 velX = flown.mVelX100;
                    s32 velY = flown.mVelY100;
                    FlierFlight::Step(velX, velY, mLastHeld);
                    mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, kThrowX, kThrowY);
                    // (never pressing left near it: pressed left it turns)
                    if (std::abs(bx - kThrowX) <= 12 && std::abs(by - kThrowY) <= 20 && (mLastHeld & Btn::eLeft) != 0)
                    {
                        mLastHeld &= ~static_cast<u32>(Btn::eLeft);
                    }
                    return TaskStep::Do(Prim::Wait(1, mLastHeld));
                }
            }
        }
        if (lever && spawner->mKind == EntityKind::eFlier && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && nav.Input().mPath == 14 &&
            world.Switch(70) != 0 && world.Switch(lever->mSwitch) == 0 && (mInterceptFrames < 400 || mPhase75 > 0))
        {
            // The fastest moving bomb on the move, from where each was a frame ago
            const RockAt* fast = nullptr;
            s32 fastVX = 0;
            s32 fastVY = 0;
            for (const RockAt& m : world.mAeMovingBombs)
            {
                if (m.mMotion != 0 || m.mHalf != flown.mHalf)
                {
                    continue;
                }
                for (const RockAt& p : mInterceptPrev)
                {
                    const s32 vx = m.mX - p.mX;
                    const s32 vy = m.mY - p.mY;
                    if (std::abs(vx) + std::abs(vy) <= 12 && std::abs(vx) + std::abs(vy) > std::abs(fastVX) + std::abs(fastVY))
                    {
                        fast = &m;
                        fastVX = vx;
                        fastVY = vy;
                    }
                }
            }
            mInterceptPrev = world.mAeMovingBombs;
            mInterceptFrames++;
            if (mInterceptFrames == 1)
            {
                bot.Log("lever 70 pulled: ahead of its moving bomb through the gap of 625..675 to 742,357, to meet it with a grenade");
            }
            // (then the moving bombs the invisible switches on the way to lever 61 set going, each set going on purpose with the
            // flying Slig out of its way until it is past. The one of 715,318 (sw75; switch 778..829,301..384) goes along 319, down to
            // 340 and through the tunnel of 834..950 to the column of 929 at 4.7 a frame: it caught the flying Slig, at 3, at 930,340,
            // i15_s2; set going from under its switch, the flying Slig under the tunnel's track. The one of 974,314 (sw76; switch
            // 874..1024,382..403 after the tunnel) comes down the column of 975 and goes off right along 441: it met the flying Slig
            // going down by it; set going from the tunnel's end, which it keeps 50 off.)
            struct TrapStep final
            {
                s32 mX;
                s32 mY;
                // 0: go there; 1: there until the switch is on; 2: there until the bomb is past
                s32 mKind;
            };
            struct Trap final
            {
                s32 mParkX;
                s32 mParkY;
                s32 mSwitch;
                s32 mPastX;
                s32 mPastY;
                TrapStep mSteps[4];
                s32 mCount;
            };
            static constexpr Trap kTraps[2] = {
                {715, 318, 75, 925, 420, {{812, 425, 0}, {812, 358, 1}, {812, 432, 2}, {0, 0, 0}}, 3},
                {974, 314, 76, 1060, 430, {{812, 341, 0}, {925, 341, 0}, {925, 374, 1}, {925, 341, 2}}, 4},
            };
            if (mPhase75 > 0)
            {
                const s32 trapIdx = (mPhase75 - 1) / 10;
                const s32 stepIdx = (mPhase75 - 1) % 10;
                const Trap& trap = kTraps[trapIdx];
                const TrapStep& step = trap.mSteps[stepIdx];
                bool live = false;
                s32 best = 16;
                for (const RockAt& m : world.mAeMovingBombs)
                {
                    const s32 d = std::abs(m.mX - mBomb75X) + std::abs(m.mY - mBomb75Y);
                    if (m.mMotion == 0 && !m.mHalf && d < best)
                    {
                        best = d;
                        mBomb75NextX = m.mX;
                        mBomb75NextY = m.mY;
                        live = true;
                    }
                }
                if (live)
                {
                    mBomb75X = mBomb75NextX;
                    mBomb75Y = mBomb75NextY;
                }
                mPhase75Frames++;
                bool next = false;
                if (step.mKind == 0)
                {
                    next = std::abs(bx - step.mX) <= 8 && std::abs(by - step.mY) <= 8;
                }
                else if (step.mKind == 1)
                {
                    if (world.Switch(trap.mSwitch) != 0 || mPhase75Frames > 120)
                    {
                        bot.Log("the invisible switch of " + std::to_string(trap.mSwitch) + (world.Switch(trap.mSwitch) != 0 ? " on" : " not on") + " from " + std::to_string(bx) + "," + std::to_string(by) + ": out of the way of its moving bomb, at " + std::to_string(mBomb75X) + "," + std::to_string(mBomb75Y));
                        next = true;
                    }
                }
                else if (!live || (mBomb75X >= trap.mPastX && mBomb75Y >= trap.mPastY) || mPhase75Frames > 400)
                {
                    bot.Log("the moving bomb of " + std::to_string(trap.mSwitch) + (!live ? " gone" : " past, at " + std::to_string(mBomb75X) + "," + std::to_string(mBomb75Y)));
                    next = true;
                }
                if (next)
                {
                    mPhase75Frames = 0;
                    if (stepIdx + 1 < trap.mCount)
                    {
                        mPhase75++;
                    }
                    else
                    {
                        // The next trap whose bomb is still parked, or on for the lever
                        mPhase75 = 0;
                        for (s32 t = trapIdx + 1; t < 2 && mPhase75 == 0; t++)
                        {
                            for (const RockAt& m : world.mAeMovingBombs)
                            {
                                if (m.mMotion == 0 && !m.mHalf && std::abs(m.mX - kTraps[t].mParkX) <= 20 && std::abs(m.mY - kTraps[t].mParkY) <= 20 && world.Switch(kTraps[t].mSwitch) == 0)
                                {
                                    mPhase75 = t * 10 + 1;
                                    mBomb75X = m.mX;
                                    mBomb75Y = m.mY;
                                }
                            }
                        }
                        bot.Log(mPhase75 != 0 ? "on to the moving bomb of " + std::to_string(kTraps[(mPhase75 - 1) / 10].mSwitch) : std::string("the moving bombs on the way are past: on for the lever"));
                        if (mPhase75 == 0)
                        {
                            mInterceptFrames = 400;
                            mState = 0;
                            mLegFrames = 0;
                            mWay.clear();
                            mCorner = 0;
                        }
                    }
                    return TaskStep::Do(Prim::Wait(1));
                }
                s32 velX = flown.mVelX100;
                s32 velY = flown.mVelY100;
                FlierFlight::Step(velX, velY, mLastHeld);
                mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, step.mX, step.mY);
                return TaskStep::Do(Prim::Wait(1, mLastHeld));
            }
            if (mInterceptThrown)
            {
                // (after the throw: where it is until the bomb is gone, or past)
                if (!fast && mInterceptFrames > mInterceptThrownAt + 10)
                {
                    bool parked75 = false;
                    for (const RockAt& m : world.mAeMovingBombs)
                    {
                        if (m.mMotion == 0 && !m.mHalf && std::abs(m.mX - 715) <= 20 && std::abs(m.mY - 318) <= 20 && world.Switch(75) == 0)
                        {
                            parked75 = true;
                            mBomb75X = m.mX;
                            mBomb75Y = m.mY;
                        }
                    }
                    bot.Log(std::string("the moving bomb is gone: ") + (parked75 ? "the one of 75 set going from under its switch first" : "on for the lever"));
                    mInterceptFrames = parked75 ? mInterceptFrames : 400;
                    mPhase75 = parked75 ? 1 : 0;
                    mPhase75Frames = 0;
                    return TaskStep::Do(Prim::Wait(1));
                }
                else if (mInterceptFrames > mInterceptThrownAt + 120)
                {
                    bot.Log("the moving bomb is still about after the grenade: on for the lever");
                    mInterceptFrames = 400;
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            const s32 hy = 400;
            // (facing right, on the next screen: it is met as it comes along the floor of 455 under it and goes up the
            // column of 834. Met head on along 377 the flying Slig was still on its way there when it went by, i15_s2.)
            // Where it will be t frames on, at 6 a frame: along 455 to 834, then up
            const bool onFloor = fast && fastVX > 0 && std::abs(fastVY) <= 1 && std::abs(fast->mY - 455) <= 6 && fast->mX >= 690 && fast->mX <= 834;
            const bool upColumn = fast && fastVY < 0 && std::abs(fastVX) <= 1 && std::abs(fast->mX - 834) <= 4 && fast->mY > 357;
            if ((onFloor || upColumn) && flown.mCanThrow && !flown.mFacingLeft)
            {
                for (s32 t = 6; t <= 22; t++)
                {
                    s32 mx = fast->mX;
                    s32 my = fast->mY;
                    s32 left = 6 * t;
                    if (onFloor)
                    {
                        const s32 along = std::min(left, 834 - mx);
                        mx += along;
                        left -= along;
                    }
                    my -= left;
                    if (my < 360)
                    {
                        break;
                    }
                    s32 gx = 0;
                    s32 gy = 0;
                    FlierFlight::GrenadeAt(bx, by + FlierFlight::kBody, false, t, gx, gy);
                    s32 ex = 0;
                    s32 ey = 0;
                    // (on the floor run only: its blast there, 38 up from it, is short of the flying Slig's box over it. Met up the
                    // column of 834 at 397, it took the flying Slig at 772 with it, i15_s2. Or the grenade down on the floor by it:
                    // its own blast takes it there.)
                    const bool meets = std::abs(gx - mx) <= 8 && std::abs(gy - my) <= 10;
                    const bool landsBy = gy >= 470 && std::abs(gx - mx) <= 22;
                    // (from the floor's height the grenade comes down past 834, i15_s2: so up the column too, from 72 or
                    // more off; at 62 off, from 772, the blast took the flying Slig)
                    // (from the first screen only, 90 or more off: off the screen shown its grenade still goes off, and the blast
                    // missed it nowhere nearer. Not on the floor run: from 737 a grenade at random speed came down 21 past it.)
                    if (mx == 834 && meets && gx - bx >= 90 && bx >= 736 &&
                        clearTo(bx, by + FlierFlight::kBody, false, t - 1, ex, ey))
                    {
                        mInterceptThrown = true;
                        mInterceptThrownAt = mInterceptFrames;
                        bot.Log("a grenade at the moving bomb at " + std::to_string(fast->mX) + "," + std::to_string(fast->mY) + " from " + std::to_string(bx) + "," + std::to_string(by) + ", to meet it at " + std::to_string(mx) + "," + std::to_string(my) + " in " + std::to_string(t));
                        return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                    }
                }
            }
            // (to 728..748 from its left, never pressing left there: pressed left it turns, and turned back it was off the place
            // each time with no throw, i15_s2. Then crept right a tap every other frame, under a pixel a frame stopping dead each
            // time, facing right for the throw, from 86 or more off the column of 834: at 74 and 75 off the bomb's blast,
            // AirExplosion's 60 to either side on its sixth frame, took it.)
            static constexpr s32 kWay[3][2] = {{612, 372}, {700, 372}, {735, 400}};
            while (mInterceptLeg < 2 && std::abs(bx - kWay[mInterceptLeg][0]) <= 12 && std::abs(by - kWay[mInterceptLeg][1]) <= 12)
            {
                mInterceptLeg++;
            }
            const bool slow = std::abs(flown.mVelX100) <= 100 && std::abs(flown.mVelY100) <= 100;
            if (mInterceptLeg == 2 && bx >= 727 && slow)
            {
                if (flown.mVelX100 != 0 || flown.mVelY100 != 0)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                u32 held = by < hy - 3 ? static_cast<u32>(Btn::eDown) : by > hy + 3 ? static_cast<u32>(Btn::eUp) : 0u;
                // (to 739..744: at 732,399 the bomb took it as it turned down at 699,377, 33 across and 32 down, i15_s2; 35 clear of
                // that column, 35 over its floor run of 455, and 90 off the column of 834)
                if (flown.mFacingLeft || (bx < 739 && (mInterceptFrames & 1) == 0))
                {
                    held |= static_cast<u32>(Btn::eRight);
                }
                return TaskStep::Do(Prim::Wait(1, held));
            }
            const s32 tx = kWay[mInterceptLeg][0];
            const s32 ty = kWay[mInterceptLeg][1];
            if (mInterceptFrames % 5 == 1)
            {
                bot.Log("to 732,400 from " + std::to_string(bx) + "," + std::to_string(by) + " by " + std::to_string(tx) + "," + std::to_string(ty) + (fast ? ", the bomb at " + std::to_string(fast->mX) + "," + std::to_string(fast->mY) : ""));
            }
            // (its top speed: no cap of kFlierPace here, the bomb is at 6 a frame; braking for each leg: carried on up past the
            // gap's height to 330, it was met on the bomb's way along 313, i15_s2)
            s32 velX = flown.mVelX100;
            s32 velY = flown.mVelY100;
            FlierFlight::Step(velX, velY, mLastHeld);
            mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, tx, ty);
            if (mInterceptLeg == 2)
            {
                mLastHeld &= ~static_cast<u32>(Btn::eLeft);
            }
            return TaskStep::Do(Prim::Wait(1, mLastHeld));
        }
        const FlierAt* prey = nullptr;
        std::array<s32, 4> preyKey{};
        const auto sameTrack = [](const std::array<s32, 4>& a, const std::array<s32, 4>& b)
        {
            return a[0] <= b[2] + 10 && b[0] <= a[2] + 10 && a[1] <= b[3] + 10 && b[1] <= a[3] + 10;
        };
        std::vector<NavLine> preyTrack;
        for (const FlierAt& f : world.mFliers)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            std::vector<NavLine> lines;
            if (f.mHalf != flown.mHalf || nav.CameraOf(f.mX, f.mY - 20) == myCam || !Domain::FlierTrack(nav.Input(), f.mX, f.mY - 15, x1, y1, x2, y2, nullptr, &lines, 3))
            {
                continue;
            }
            // (near enough to be waited for; and the one that is waited for wherever it is on its track. The
            // Barracks' path 14: 470 off when the place was found, it flew on to the far end of its track, was
            // taken for gone six frames later and never waited for again.)
            const std::array<s32, 4> key{x1, y1, x2, y2};
            const bool waitedFor = (mAmbush == 1 || mAmbush == 2) && sameTrack(key, mAmbushKey);
            if (!waitedFor && (std::abs(f.mX - bx) > 500 || std::abs(f.mY - by) > 300))
            {
                continue;
            }
            // (its track over the way from here to where he is going)
            if (x2 + 60 < std::min(bx, goalX) || x1 - 60 > std::max(bx, goalX))
            {
                continue;
            }
            bool done = false;
            for (const std::array<s32, 4>& was : mAmbushed)
            {
                done = done || sameTrack(key, was);
            }
            if (!done && (!prey || std::abs(f.mX - bx) < std::abs(prey->mX - bx)))
            {
                prey = &f;
                preyKey = key;
                preyTrack = lines;
            }
        }
        if (prey && mAmbush == 0)
        {
            // A place for it: on this screen, a grenade from it on the other's track, on the other's screen
            const bool left = prey->mX < bx;
            const s32 camW = nav.Input().mCamW;
            const s32 edge = left ? (bx / camW) * camW : (bx / camW + 1) * camW - 1;
            const s32 preyCam = nav.CameraOf(prey->mX, prey->mY - 20);
            bool found = false;
            // (the stretch of its track it is on now is one it flies: that one first, then any)
            std::size_t on = 0;
            s64 onFar = -1;
            for (std::size_t i = 0; i < preyTrack.size(); i++)
            {
                const NavLine& line = preyTrack[i];
                const s64 lx = line.mX2 - line.mX1;
                const s64 ly = line.mY2 - line.mY1;
                const s64 sq = lx * lx + ly * ly;
                s64 k = sq == 0 ? 0 : ((prey->mX - line.mX1) * lx + (prey->mY - 15 - line.mY1) * ly) * 1000 / sq;
                k = std::max<s64>(0, std::min<s64>(1000, k));
                const s64 dx = line.mX1 + lx * k / 1000 - prey->mX;
                const s64 dy = line.mY1 + ly * k / 1000 - (prey->mY - 15);
                if (onFar < 0 || dx * dx + dy * dy < onFar)
                {
                    onFar = dx * dx + dy * dy;
                    on = i;
                }
            }
            for (s32 pass = 0; pass < 2 && !found; pass++)
            for (s32 back = 5; back <= 110 && !found; back += 5)
            {
                for (s32 y = prey->mY - 160; y <= prey->mY + 80 && !found; y += 5)
                {
                    const s32 x = left ? edge + back : edge - back;
                    for (s32 t = 18; t >= 8 && !found; t--)
                    {
                        s32 gx = 0;
                        s32 gy = 0;
                        if (!clearTo(x, y, left, t, gx, gy) || std::abs(gx - x) < 70 || nav.CameraOf(gx, gy) != preyCam)
                        {
                            continue;
                        }
                        for (std::size_t li = 0; li < preyTrack.size(); li++)
                        {
                            if (pass == 0 && li != on)
                            {
                                continue;
                            }
                            const NavLine& line = preyTrack[li];
                            // (the flying Slig is drawn, and hit, some 15 under its track)
                            const s64 lx = line.mX2 - line.mX1;
                            const s64 ly = line.mY2 - line.mY1;
                            const s64 sq = lx * lx + ly * ly;
                            s64 k = sq == 0 ? 0 : ((gx - line.mX1) * lx + (gy - 15 - line.mY1) * ly) * 1000 / sq;
                            k = std::max<s64>(0, std::min<s64>(1000, k));
                            const s64 dx = line.mX1 + lx * k / 1000 - gx;
                            const s64 dy = line.mY1 + ly * k / 1000 - (gy - 15);
                            std::vector<std::pair<s32, s32>> corners;
                            const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                            if (dx * dx + dy * dy <= 100 && Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, x, y, &gatesNow, corners, &bot.GetWorld()))
                            {
                                found = true;
                                mAmbushX = x;
                                mAmbushY = y;
                                break;
                            }
                        }
                    }
                }
            }
            if (found)
            {
                mAmbush = 1;
                mAmbushFrames = 0;
                mAmbushFromX = bx;
                mAmbushFromY = by;
                mAmbushKey = preyKey;
                bot.Log("another flying Slig at " + std::to_string(prey->mX) + "," + std::to_string(prey->mY) + " on the next screen: waited for from " + std::to_string(mAmbushX) + "," + std::to_string(mAmbushY) + " on this one, with a grenade");
            }
            else
            {
                mAmbushed.push_back(preyKey);
            }
        }
        // (done with: back to where it left its way for this, and on from there. From where it waited the way on
        // had it pushing at a line by the other's nest for a thousand frames.)
        if (mAmbush == 3)
        {
            if (++mAmbushFrames > 300 || (std::abs(mAmbushFromX - bx) <= 6 && std::abs(mAmbushFromY - by) <= 6))
            {
                mAmbush = 0;
                mState = 0;
                mLegFrames = 0;
            }
            else
            {
                std::vector<std::pair<s32, s32>> corners;
                const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, mAmbushFromX, mAmbushFromY, &gatesNow, corners, &bot.GetWorld());
                return corners.empty() ? steerTo(mAmbushFromX, mAmbushFromY) : steerTo(corners[0].first, corners[0].second);
            }
        }
        if ((mAmbush == 1 || mAmbush == 2) && (!prey || !sameTrack(preyKey, mAmbushKey)))
        {
            // (gone, or on this screen now: what follows deals with that)
            if (mAmbush == 2 || !prey)
            {
                bot.Log("the flying Slig waited for is gone");
            }
            mAmbushed.push_back(mAmbushKey);
            mAmbush = 3;
            mAmbushFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        mPreyWatch.See(bot.Abe().mFrame, mAmbush == 1 || mAmbush == 2 ? prey : nullptr);
        if ((mAmbush == 1 || mAmbush == 2) && prey)
        {
            const bool left = prey->mX < mAmbushX;
            if (++mAmbushFrames > 1200)
            {
                bot.Log("the flying Slig waited for did not come by in 1200 frames");
                mAmbushed.push_back(mAmbushKey);
                mAmbush = 3;
                mAmbushFrames = 0;
            }
            else if (std::abs(mAmbushX - bx) > 4 || std::abs(mAmbushY - by) > 4 || !still)
            {
                std::vector<std::pair<s32, s32>> corners;
                const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, mAmbushX, mAmbushY, &gatesNow, corners, &bot.GetWorld());
                return corners.empty() ? steerTo(mAmbushX, mAmbushY) : steerTo(corners[0].first, corners[0].second);
            }
            else if (flown.mMotion == 0 && flown.mFacingLeft != left)
            {
                return TaskStep::Do(Prim::Wait(1, left ? Btn::eLeft : Btn::eRight));
            }
            else
            {
                for (s32 t = 8; t <= 18 && flown.mCanThrow && flown.mMotion == 0; t++)
                {
                    s32 gx = 0;
                    s32 gy = 0;
                    // (where it will be: as it was a round ago, once it has been seen to go round. Straight on
                    // from where it is it was never where the grenade came down, on a track that turns: 1,200
                    // frames by the Barracks' lever of 214 without a throw.)
                    s32 fx = prey->mX + prey->mVelX * t / 256;
                    s32 fy = prey->mY + prey->mVelY * t / 256;
                    bool faces = false;
                    mPreyWatch.Ahead(t, fx, fy, faces);
                    if (clearTo(bx, by, left, t, gx, gy) && std::abs(gx - fx) <= 14 && gy >= fy - 22 && gy <= fy + 8 && std::abs(gx - bx) >= 65)
                    {
                        mAmbush = 2;
                        bot.Log("the other flying Slig at " + std::to_string(prey->mX) + "," + std::to_string(prey->mY) + ": a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " to meet it in " + std::to_string(t) + " frames");
                        return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                    }
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    // along and 6 up, a pixel a frame more down each frame), no nearer than its blast leaves it alone.
    // (and on the way to a lever: the Barracks' path 14, where the one over the lever of 214 bombed it as it hung
    // by that lever)
    // (and on the way to Sligs to bomb: Zulag 11, "blow up the other flying Slig", whose round down the shaft at
    // 1195..1400 bombed the one taken over each time it came by)
    if (lock || lever || orb || !targets.empty())
    {
        // (thrown at another flying Slig: held where it threw from while the grenade comes down, and not thrown
        // again. Zulag 11: the one by the lever got by the first, it flew on into where the second came down.)
        const s32 nowFrame = static_cast<s32>(bot.Abe().mFrame);
        if (mFoeThrowAt > nowFrame)
        {
            mFoeThrowAt = -1000;
        }
        // (the foe a grenade was thrown at, seen gone within 90 frames of it, is killed: counted only then, from what the game shows
        // of it, and what is known of the throw logged. 36 grenades were thrown at Zulag 11's with no word of one that got it.)
        if (mFoeWatchAt > nowFrame)
        {
            mFoeWatchAt = -1000;
        }
        if (nowFrame - mFoeWatchAt < 90 && nowFrame - mFoeWatchAt >= 8)
        {
            bool there = false;
            for (const FlierAt& f : world.mFliers)
            {
                there = there || (mFoeWatchEntity != 0 ? f.mEntity == mFoeWatchEntity : (std::abs(f.mX - mFoeWatchX) <= 400 && std::abs(f.mY - mFoeWatchY) <= 250 && f.mX != bx));
            }
            if (!there)
            {
                bot.NoteFoeKilled(mFoeWatchEntity);
                mFoeWatchAt = -1000;
                bot.Log("the other flying Slig last seen at " + std::to_string(mFoeWatchX) + "," + std::to_string(mFoeWatchY) + " is gone " + std::to_string(nowFrame - mFoeThrowAt) + " frames after the grenade from " + std::to_string(mFoeThrowX) + "," + std::to_string(mFoeThrowY) + ": killed");
            }
        }
        if (mFoeCrossUntil > nowFrame + 100)
        {
            mFoeCrossUntil = 0;
        }
        if (nowFrame - mFoeThrowAt < kFoeGrenadeFrames)
        {
            return steerTo(mFoeThrowX, mFoeThrowY);
        }
        // (AE, saving them: a flying Slig on its round, a patrol with no Slig bound near its track to pause at, laps its closed track like a
        // clock, 6 pixels a frame, and sees him only on his screen facing his side with nothing between. It throws only from a stand-off of
        // its track. So: wait where it has no stand-off and never sees him, and throw the frame a grenade is where it will be. The foe
        // is made when its screen has been shown once. Zulag 11: from the tunnel over its right shaft, left off the tunnel's wall and down
        // the shaft as it climbs it: the grenade and the foe gone together, ours alive, f1048675.)
        if (bot.IsAe() && bot.SavesMudokons() && flown.mLive && !flown.mHalf && RoundBlockApplies(orb != nullptr) && nowFrame >= mRoundNoneUntil)
        {
            const auto camOf = [&nav](s32 x, s32 y)
            {
                return nav.CameraOf(x, y);
            };
            // (a Slig of the background on a screen near: the crossing owns the moves, FlierFlight::ZCross)
            bool zNearHere = false;
            for (const Entity& e : world.mEntities)
            {
                zNearHere = zNearHere || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf && std::abs(e.CentreX() - bx) <= nav.Input().mCamW + 100 && std::abs(e.mY2 - by) <= nav.Input().mCamH + 100);
            }
            const std::vector<NavLine>& allLines = nav.Input().mLines;
            std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>> bounds;
            for (const World::Box& box : world.mSligBounds)
            {
                bounds.push_back({{box.mX1, box.mY1}, {box.mX2, box.mY2}});
            }
            std::vector<std::pair<s32, s32>> muds;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive)
                {
                    muds.push_back({e.mLiveX, e.mLiveY});
                }
            }
            const s32 camWRound = std::max<s32>(1, nav.Input().mCamW);
            const s32 camHRound = std::max<s32>(1, nav.Input().mCamH);
            // (the one on its round that is about: its track closed and unbounded)
            const FlierAt* round = nullptr;
            bool otherFlier = false;
            for (const FlierAt& f : world.mFliers)
            {
                if (f.mEntity == 0 || bot.FoeKilled(f.mEntity) || f.mHalf != flown.mHalf)
                {
                    continue;
                }
                // (only one on a screen next to his: the one on the errand's way, not the next errand's)
                if (std::abs(f.mX / camWRound - bx / camWRound) > 1 || std::abs(f.mY / camHRound - by / camHRound) > 1)
                {
                    continue;
                }
                const std::vector<NavLine> track = FlierFlight::FoeTrack(allLines, f.mX, f.mY);
                if (f.mBrain == FlierBrain::eRound && !FlierFlight::TrackBounded(track, bounds, f.mHalf))
                {
                    round = &f;
                }
                else
                {
                    otherFlier = true;
                }
            }
            const std::vector<NavLine> gatesRound = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
            const auto reachableRound = [&](s32 tx, s32 ty)
            {
                std::vector<std::pair<s32, s32>> cornersRound;
                return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesRound, cornersRound, &bot.GetWorld());
            };
            // (along the way FlierWay gives, a corner at a time: the one he is flying to is kept until he is within 10 of it, and the way
            // from where he is begins at his own point, so the corners within 10 of him are not flown to: else he hangs between two)
            const auto flyTo = [&](s32 tx, s32 ty)
            {
                if (mRoundFlyValid && mRoundFlyDestX == tx && mRoundFlyDestY == ty && std::abs(mRoundFlyX - bx) + std::abs(mRoundFlyY - by) > 10)
                {
                    return steerTo(mRoundFlyX, mRoundFlyY);
                }
                std::vector<std::pair<s32, s32>> cornersRound;
                Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesRound, cornersRound, &bot.GetWorld());
                mRoundFlyValid = true;
                mRoundFlyDestX = tx;
                mRoundFlyDestY = ty;
                mRoundFlyX = tx;
                mRoundFlyY = ty;
                for (const auto& corner : cornersRound)
                {
                    if (std::abs(corner.first - bx) + std::abs(corner.second - by) > 10)
                    {
                        mRoundFlyX = corner.first;
                        mRoundFlyY = corner.second;
                        break;
                    }
                }
                return steerTo(mRoundFlyX, mRoundFlyY);
            };
            // (and one the map has that is not made yet, for its screen has not been shown: to a place on it. Only one on a screen next to
            // his: the next errand's is not his now)
            const Entity* unmade = nullptr;
            if (!round)
            {
                for (const Entity& e : world.mEntities)
                {
                    if (e.mKind == EntityKind::eFlier && !e.mGone && !bot.FoeKilled(e.mId) && e.mHalf == flown.mHalf && std::abs(e.mX1 / camWRound - bx / camWRound) <= 1 && std::abs(e.mY1 / camHRound - by / camHRound) <= 1)
                    {
                        const std::vector<NavLine> track = FlierFlight::FoeTrack(allLines, e.mX1, e.mY1 + FlierFlight::kBody);
                        std::vector<FlierFlight::FoePose> probe;
                        if (!track.empty() && !FlierFlight::TrackBounded(track, bounds, e.mHalf) && FlierFlight::FoeRound(allLines, e.mX1, e.mY1 + FlierFlight::kBody, 6 * 256, 0, false, 6, 400, probe))
                        {
                            unmade = &e;
                        }
                    }
                }
            }
            if (!round && !unmade)
            {
                mRoundSince = -1;
                mRoundHold = false;
                mRoundNoHold = false;
                mRoundLogged = false;
                mRoundGoUntil = -1;
                mRoundSaid = 0;
            }
            if (round || unmade)
            {
                if (mRoundSince < 0 || mRoundSince > nowFrame)
                {
                    mRoundSince = nowFrame;
                    mRoundHold = false;
                }
                // (a foe not thrown at in 1500 frames is left to the rest of the errand)
                if (nowFrame - mRoundSince > 1500)
                {
                    bot.Log("the flying Slig on its round: no throw in 1500 frames, left to the other ways");
                    mRoundNoneUntil = nowFrame + 3000;
                    mRoundSince = -1;
                    return steerTo(bx, by);
                }
            }
            if (unmade && !round && !zNearHere)
            {
                // (the nearest place on its screen, one with no stand-off of its track if there is one)
                const std::vector<NavLine> track = FlierFlight::FoeTrack(allLines, unmade->mX1, unmade->mY1 + FlierFlight::kBody);
                const s32 cam = nav.CameraOf(unmade->mX1, unmade->mY1);
                if (nav.CameraOf(bx, by - FlierFlight::kBody) != cam)
                {
                    s32 bestCost = -1;
                    s32 sx = 0;
                    s32 sy = 0;
                    for (s32 dy = -300; dy <= 300; dy += 20)
                    {
                        for (s32 dx = -300; dx <= 300; dx += 20)
                        {
                            const s32 cx = bx + dx;
                            const s32 cy = by + dy;
                            const s32 cost = std::abs(dx) + std::abs(dy) + (FlierFlight::FoeStandOff(track, cx, cy, nullptr) ? 150 : 0);
                            if ((bestCost < 0 || cost < bestCost) && nav.CameraOf(cx, cy - FlierFlight::kBody) == cam && reachableRound(cx, cy))
                            {
                                bestCost = cost;
                                sx = cx;
                                sy = cy;
                            }
                        }
                    }
                    if (bestCost >= 0)
                    {
                        if (mRoundSaid != 1)
                        {
                            mRoundSaid = 1;
                            bot.Log("the flying Slig of #" + std::to_string(unmade->mId) + " is not made until its screen is shown: to " + std::to_string(sx) + "," + std::to_string(sy));
                        }
                        return flyTo(sx, sy);
                    }
                }
                else
                {
                    // (on its screen, and not there yet: a frame for it)
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            std::vector<FlierFlight::FoePose> poses;
            if (round && FlierFlight::FoeRound(allLines, round->mX, round->mY, round->mVelX, round->mVelY, round->mFacingLeft, round->mTopSpeed, 700, poses))
            {
                const std::vector<NavLine> track = FlierFlight::FoeTrack(allLines, round->mX, round->mY);
                s32 lap = 2;
                for (const NavLine& l : track)
                {
                    lap += static_cast<s32>(std::lround(std::sqrt(static_cast<double>(l.mX2 - l.mX1) * (l.mX2 - l.mX1) + static_cast<double>(l.mY2 - l.mY1) * (l.mY2 - l.mY1)) / static_cast<double>(round->mTopSpeed)));
                }
                if (zNearHere)
                {
                    // (the crossing owns the moves here: its round is only given to it, for the leg to a lever)
                    mFoePoses = poses;
                    mFoeAt = nowFrame;
                    mFoeLap = lap;
                    mRoundNoneUntil = nowFrame + 10;
                }
                else
                {
                    if (mRoundFoe != round->mEntity)
                    {
                        mRoundFoe = round->mEntity;
                        mRoundHold = false;
                        mRoundNoHold = false;
                        mRoundLogged = false;
                        mRoundGoUntil = -1;
                    }
                    if (!mRoundHold && !mRoundNoHold)
                    {
                        mRoundHold = FlierFlight::HoldForRound(allLines, track, poses, lap, camOf, reachableRound, bx, by, muds, mRoundX, mRoundY, mRoundLeft);
                        // (never held in the open on a screen with a Slig of the background: he is shot there)
                        if (mRoundHold)
                        {
                            bool sligThere = false;
                            for (const SligAt& sl : world.mSligs)
                            {
                                sligThere = sligThere || (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(mRoundX, mRoundY));
                            }
                            std::vector<FlierFlight::CoverBox> coversHere;
                            for (const NavFeature& f : nav.Input().mFeatures)
                            {
                                if (f.mKind == FeatureKind::eZCover)
                                {
                                    coversHere.push_back({f.mX1, f.mY1, f.mX2, f.mY2});
                                }
                            }
                            if (!FlierFlight::HoldAllowedOnScreen(sligThere, coversHere, mRoundX, mRoundY, std::max(flown.mBoxLeft, flown.mBoxRight) + 2, flown.mBoxOver + 4, flown.mBoxUnder + 4))
                            {
                                mRoundHold = false;
                            }
                        }
                        mRoundNoHold = !mRoundHold;
                        if (mRoundNoHold)
                        {
                            bot.Log("the flying Slig on its round: no place to hold at that it never sees, with no stand-off of its track, from which a grenade meets it");
                        }
                    }
                    if (!mRoundHold)
                    {
                        // (no place to hold: its round is given to the crossing, for the leg to a lever, and this block is not asked for 30 frames)
                        mFoePoses = poses;
                        mFoeAt = nowFrame;
                        mFoeLap = lap;
                        mRoundNoneUntil = nowFrame + 30;
                    }
                    if (mRoundHold)
                    {
                        if (!mRoundLogged)
                        {
                            mRoundLogged = true;
                            bot.Log("the flying Slig on its round at " + std::to_string(round->mX) + "," + std::to_string(round->mY) + ": held for at " + std::to_string(mRoundX) + "," + std::to_string(mRoundY) + ", thrown " + (mRoundLeft ? "left" : "right"));
                        }
                        if (std::abs(bx - mRoundX) > 9 || std::abs(by - mRoundY) > 9)
                        {
                            return flyTo(mRoundX, mRoundY);
                        }
                        if (flown.mMotion == 0 && flown.mFacingLeft != mRoundLeft)
                        {
                            return TaskStep::Do(Prim::Wait(1, mRoundLeft ? Btn::eLeft : Btn::eRight));
                        }
                        s32 mf = 0;
                        s32 mx = 0;
                        s32 my = 0;
                        if (flown.mCanThrow && flown.mFacingLeft == mRoundLeft && FlierFlight::ThrowMeetsRound(allLines, bx, by, mRoundLeft, poses, 0, muds, mf, mx, my) && FlierFlight::ThrowMeetsRound(allLines, bx, by, mRoundLeft, poses, -3, muds, mf, mx, my) &&
                            FlierFlight::ThrowMeetsRound(allLines, bx, by, mRoundLeft, poses, 3, muds, mf, mx, my))
                        {
                            mFoeThrown++;
                            mFoeWatchEntity = round->mEntity;
                            mFoeWatchX = round->mX;
                            mFoeWatchY = round->mY;
                            mFoeWatchAt = nowFrame;
                            mFoeThrowAt = nowFrame;
                            mFoeThrowX = bx;
                            mFoeThrowY = by;
                            bot.Log("the flying Slig on its round at " + std::to_string(round->mX) + "," + std::to_string(round->mY) + ": a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " meets it in " + std::to_string(mf) + " frames at " + std::to_string(mx) + "," + std::to_string(my));
                            return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                        }
                        return TaskStep::Do(Prim::Wait(1));
    }
                }
            }
        }
        const s32 myCam = nav.CameraOf(bx, by - 20);
        const FlierAt* foe = nullptr;
        for (const FlierAt& f : world.mFliers)
        {
            // (on the way to a lever, not one behind it: it is flown away from. The Barracks' path 14: the
            // one the lever of 214 lets out at 786, with the next lever the other way.)
            const s32 goal = orb ? orb->mX1 : lever ? lever->CentreX() : bx;
            // (but not one that faces this way at the lever's height: the way up to the lever is into its sight.
            // Zulag 11: the one at 2129,1140 by the lever at 1962,1200, "kill the flying Slig and pull the lever".)
            // (on the way to an orb the same, with no lever's height to mind: the Barracks' path 14, the one the lever of
            // 214 lets out at 846,1416, kept under for at the lever until it got the one he flew, five times running)
            const bool watches = lever && !orb && f.mFacingLeft == (bx < f.mX) && std::abs(f.mY - lever->mY2) < 90;
            // (AE, saving them, Zulag 2: #2005's, kept on from Lever#13000 to #2002, blows up the one on its round by #13000 though
            // it is behind it: left, its grenades got the cage's three as he chanted, z2/runs/f52_s1/s2. Its round goes from 2100 to
            // 2500 at 340: flown past it on the way to #2002, unbombed, it got this one, z2/runs/f53_s1)
            const bool cagePatrol = mOnToSecond && mSpawner == 2005 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 &&
                                    f.mX >= 2050 && f.mX <= 2650 && f.mY >= 250 && f.mY <= 460;
            if ((lever || orb) && !watches && !cagePatrol && (f.mX - bx) * (goal - bx) < 0 && std::abs(f.mX - bx) > 60)
            {
                continue;
            }
            if (bot.FoeKilled(f.mEntity))
            {
                continue;
            }
            if (f.mHalf == flown.mHalf && nav.CameraOf(f.mX, f.mY - 20) == myCam &&
                (!foe || std::abs(f.mX - bx) + std::abs(f.mY - by) < std::abs(foe->mX - bx) + std::abs(foe->mY - by)))
            {
                foe = &f;
            }
        }
        // (AE, saving them, the Barracks: on the way to an orb to burst by, another flying Slig on the orb's screen and none
        // there for it to be waited for from (FlierTask's next-screen wait found no place on this one): held on the screen
        // before, out of its sight (it sees only the screen shown), until it is past the orb going away from it, then straight
        // to the orb with no more heed of it. The Barracks' path 14: the one of 1186..1551 over portal #5002, met on its
        // screen it shot him at the orb of 1275,1360 every time.)
        if (orb && bot.IsAe() && bot.SavesMudokons() && world.mBarracks)
        {
            const s32 camW = nav.Input().mCamW;
            const s32 orbCam = nav.CameraOf(orb->mX1, orb->mY1);
            const FlierAt* guard = nullptr;
            for (const FlierAt& f : world.mFliers)
            {
                if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && nav.CameraOf(f.mX, f.mY - 20) == orbCam)
                {
                    guard = &f;
                }
            }
            // (not while the chant is held at the orb for the other: that is what it is there for)
            if (mOrbDash && mBurstWait == 0 && ++mOrbDashFrames > 400)
            {
                mOrbDash = false;
            }
            if (guard && !mOrbDash && myCam != orbCam && std::abs(orb->mX1 / camW - bx / camW) == 1 && mOrbHold < 2400)
            {
                const s32 side = orb->mX1 - bx;
                const s32 past = guard->mX - orb->mX1;
                const bool away = past * side > 0 && std::abs(past) >= 150 && (guard->mVelX == 0 || (guard->mVelX > 0) == (past > 0));
                if (away)
                {
                    mOrbDash = true;
                    mOrbDashFrames = 0;
                    mState = 0;
                    mLegFrames = 0;
                    bot.Log("the other flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " is past the orb going away: to the orb at once");
                }
                else
                {
                    if (mOrbHold++ == 0)
                    {
                        mOrbHoldX = bx;
                        mOrbHoldY = by;
                        bot.Log("another flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " on the orb's screen: held at " + std::to_string(bx) + "," + std::to_string(by) + " out of its sight until it is past the orb going away");
                    }
                    mState = 0;
                    mLegFrames = 0;
                    return steerTo(mOrbHoldX, mOrbHoldY);
                }
            }
        }
        // (AE, saving them, the Brewery's path 9 (Zulag 11): on the way to the lever at 2008,1173, the other flying Slig on its round
        // over it (1950..2130 at 1120..1180) sees only the screen shown and bombs the one he flies as soon as it faces it there.
        // Met on its screen, under its height, it got the one he flew two times in two in the full run c41, and the pull of Lever#9005
        // was given up with the path's 6 Mudokons. As for the Barracks' orb above: held on the screen next to the lever's, out of its
        // sight, until it is 150 or more past the lever going away, then to the lever at once with no more heed of it.)
        // A flying Slig of the map (not a spawner's) that sits on the lever's screen while his flier is on it, and his flier can be made again
        // (a spawner's): met point-blank, held beside it until it or he is gone (its own grenade takes both), 600 frames at most; then he
        // counts as spent and the spawner's next one does the errand
        if (lever && !orb && bot.SavesMudokons() && mFromSpawner && !mLeverDash)
        {
            const s32 leverCamM = nav.CameraOf(lever->CentreX(), (lever->mY1 + lever->mY2) / 2);
            const FlierAt* sitter = nullptr;
            for (const FlierAt& f : world.mFliers)
            {
                if (f.mHalf == flown.mHalf && f.mEntity != 0 && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && nav.CameraOf(f.mX, f.mY - 20) == leverCamM)
                {
                    sitter = &f;
                }
            }
            if (sitter && myCam == leverCamM)
            {
                if (std::abs(sitter->mX - mMeetSitX) <= 12 && std::abs(sitter->mY - mMeetSitY) <= 12)
                {
                    mMeetSitFrames++;
                }
                else
                {
                    mMeetSitX = sitter->mX;
                    mMeetSitY = sitter->mY;
                    mMeetSitFrames = 0;
                }
                if ((FlierFlight::FoeSits(0, mMeetSitFrames) || mMeetFrames > 0) && mMeetFrames < FlierFlight::kMeetFrames)
                {
                    const std::pair<s32, s32> place = FlierFlight::MeetPlace(sitter->mX, sitter->mY, bx);
                    if (mMeetFrames++ == 0)
                    {
                        bot.Log("the other flying Slig sits at " + std::to_string(sitter->mX) + "," + std::to_string(sitter->mY) + ": met at " + std::to_string(place.first) + "," + std::to_string(place.second) + ", held there until one of the two is gone");
                    }
                    mState = 0;
                    mLegFrames = 0;
                    return steerTo(place.first, place.second);
                }
            }
            else if (!sitter)
            {
                mMeetSitFrames = 0;
            }
        }
        if (lever && !orb && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 9)
        {
            const s32 camW = std::max(1, nav.Input().mCamW);
            const s32 camH = std::max(1, nav.Input().mCamH);
            const s32 leverX = lever->CentreX();
            const s32 leverY = (lever->mY1 + lever->mY2) / 2;
            const s32 leverCam = nav.CameraOf(leverX, leverY);
            const FlierAt* guard = nullptr;
            for (const FlierAt& f : world.mFliers)
            {
                if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && nav.CameraOf(f.mX, f.mY - 20) == leverCam)
                {
                    guard = &f;
                }
            }
            if (mLeverDash && ++mLeverDashFrames > 400)
            {
                mLeverDash = false;
            }
            const bool next = std::abs(leverX / camW - bx / camW) <= 1 && std::abs(leverY / camH - (by - 20) / camH) <= 1;
            if (guard && !mLeverDash && myCam != leverCam && next && mLeverHold < 2400)
            {
                const s32 past = guard->mX - leverX;
                const bool away = std::abs(past) >= 150 && guard->mVelX != 0 && (guard->mVelX > 0) == (past > 0);
                if (away)
                {
                    mLeverDash = true;
                    mLeverDashFrames = 0;
                    mState = 0;
                    mLegFrames = 0;
                    bot.Log("the other flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " is past the lever going away: to the lever at once");
                }
                else
                {
                    if (mLeverHold++ == 0)
                    {
                        mLeverHoldX = bx;
                        mLeverHoldY = by;
                        bot.Log("another flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " on the lever's screen: held at " + std::to_string(bx) + "," + std::to_string(by) + " out of its sight until it is past the lever going away");
                    }
                    mState = 0;
                    mLegFrames = 0;
                    return steerTo(mLeverHoldX, mLeverHoldY);
                }
            }
        }
        if (mDashHang && (++mDashHangFrames > 500 || !mLeverDash))
        {
            mDashHang = false;
            mLeverDash = false;
        }
        if (mOrbDash || mLeverDash)
        {
            foe = nullptr;
        }
        // (AE, saving them, Zulag 2: one waited for that never comes is let be after ten seconds, for twenty. r18: the one
        // of #2005 at 1738,884, over the ceiling of 1600..1650,900 that the flying Slig taken over was held under at
        // 1614,922, out of reach of a grenade from there; waited for 14000 frames until the task gave up)
        if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2)
        {
            if (mFoeIgnoreFrames > 0)
            {
                mFoeIgnoreFrames--;
                foe = nullptr;
            }
            else if (!foe)
            {
                mFoeWaitFrames = 0;
            }
            // (kept on from #13000, the one by it is waited for longer: it is to be got before the cage)
            else if (++mFoeWaitFrames > (mOnToSecond && mSpawner == 2005 ? 3000 : 600))
            {
                mFoeWaitFrames = 0;
                mFoeIgnoreFrames = 1200;
                bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " waited for ten seconds: let be");
                foe = nullptr;
            }
        }
        // (AE, saving them: another flying Slig that hangs still, facing him or not, is thrown at from beside it and not waited for
        // to turn or to come, nor passed: Barracks' path 14, the one over the orb hung for 13,700 frames with him backing off to
        // where he was; Brewery's Zulag 2, passed after ten seconds it was lost 20 frames on. nec/f_m11)
        const auto foeHangStep = [&](const FlierAt& f, TaskStep& out) -> bool
        {
            if (!bot.SavesMudokons())
            {
                return false;
            }
            // (a place over its stand-off, once found, is kept to while it is about: it moves to its stand-off and the hang count restarts)
            const bool overOn = mFoeHangOver && mFoeHangFound && mFoeHangSet;
            if (!overOn)
            {
                if (std::abs(f.mX - mFoeHungX) <= 12 && std::abs(f.mY - mFoeHungY) <= 12)
                {
                    mFoeHung++;
                }
                else
                {
                    mFoeHung = 0;
                    mFoeHungX = f.mX;
                    mFoeHungY = f.mY;
                    mFoeHangSet = false;
                }
            }
            if ((!overOn && !FoeHangs(mFoeHung)) || mFoeSitThrows >= 4)
            {
                return false;
            }
            if (!mFoeHangSet)
            {
                mFoeHangSet = true;
                const std::vector<NavLine> gatesHang = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                const std::vector<NavLine> trackHang = FlierFlight::FoeTrack(nav.Input().mLines, f.mX, f.mY);
                const std::vector<std::pair<s32, s32>>& lostAtsHang = bot.FlierLostAts();
                const bool fireRules = FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0);
                const auto safeHang = [&](s32 tx, s32 ty)
                {
                    return !fireRules || (!FlierFlight::FoeCanHit(trackHang, tx, ty) && !Bot::PlaceWasLost(lostAtsHang, tx, ty));
                };
                const auto reachableHang = [&](s32 tx, s32 ty)
                {
                    std::vector<std::pair<s32, s32>> cornersHang;
                    return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesHang, cornersHang, &bot.GetWorld());
                };
                // (behind it first: in front of it is its line of fire)
                const s32 behind = f.mFacingLeft ? 1 : -1;
                // (AE, saving them: first from over its stand-off, where it comes to by itself and its grenades go under him: a place
                // out of its reach to wait at, and the throw at it when it is there. Zulag 2's Lever#13000, nec/f_pm7)
                mFoeHangOver = fireRules && FlierFlight::FoeOverPlace(trackHang, reachableHang, mFoeHangPlaceX, mFoeHangPlaceY, mFoeOverSX, mFoeOverSY, [&](s32 tx, s32 ty)
                                                                      { return Bot::PlaceWasLost(lostAtsHang, tx, ty); });
                mFoeHangFound = mFoeHangOver ||
                                FlierFlight::FoeThrowPlace(f.mX, f.mY, f.mFacingLeft, behind, 80, reachableHang, mFoeHangPlaceX, mFoeHangPlaceY, safeHang) ||
                                FlierFlight::FoeThrowPlace(f.mX, f.mY, f.mFacingLeft, -behind, 80, reachableHang, mFoeHangPlaceX, mFoeHangPlaceY, safeHang);
            }
            if (!mFoeHangFound)
            {
                // (no place to throw at it from that it can not hit: on to the lever at once, as for one past it going away, and not
                // waited for in its stand-off. Zulag 2: all eight tries at #13000's hung at 2279 and flew into the band, brtw f1b)
                if (lever && !mLeverDash)
                {
                    mLeverDash = true;
                    mDashHang = true;
                    mDashHangFrames = 0;
                    mState = 0;
                    mLegFrames = 0;
                    bot.Log("another flying Slig at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + " hangs and no place to throw from is out of its reach: to the lever at once");
                }
                return false;
            }
            const s32 px = mFoeHangPlaceX;
            const s32 py = mFoeHangPlaceY;
            const bool leftToIt = (mFoeHangOver ? mFoeOverSX : f.mX) < px;
            if (std::abs(px - bx) + std::abs(py - by) > 12)
            {
                if (mFoeSaid != 6)
                {
                    mFoeSaid = 6;
                    bot.Log("another flying Slig at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + " hangs there: to " + std::to_string(px) + "," + std::to_string(py) + " for a grenade");
                }
                mState = 0;
                mLegFrames = 0;
                std::vector<std::pair<s32, s32>> corners;
                const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                if (Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, px, py, &gatesNow, corners, &bot.GetWorld()) && !corners.empty())
                {
                    out = steerTo(corners[0].first, corners[0].second);
                }
                else
                {
                    out = steerTo(px, py);
                }
                return true;
            }
            mState = 0;
            mLegFrames = 0;
            if (still && flown.mMotion == 0 && flown.mFacingLeft != leftToIt)
            {
                out = TaskStep::Do(Prim::Wait(1, leftToIt ? Btn::eLeft : Btn::eRight));
                return true;
            }
            const s32 nowHang = static_cast<s32>(bot.Abe().mFrame);
            // (from over its stand-off: not before it is at it, and at rest)
            const bool foeAtStandOff = !mFoeHangOver || (std::abs(f.mX - mFoeOverSX) <= 8 && std::abs(f.mY - (mFoeOverSY + FlierFlight::kBody)) <= 8 && std::abs(f.mVelX) < 256);
            if (still && flown.mMotion == 0 && flown.mCanThrow && flown.mFacingLeft == leftToIt && foeAtStandOff && nowHang - mFoeThrowAt >= kFoeGrenadeFrames)
            {
                mFoeSitThrows++;
                mFoeThrown++;
                mFoeWatchEntity = f.mEntity;
                mFoeWatchX = f.mX;
                mFoeWatchY = f.mY;
                mFoeWatchAt = static_cast<s32>(bot.Abe().mFrame);
                mFoeSaid = 3;
                mFoeThrowAt = nowHang;
                mFoeThrowX = bx;
                mFoeThrowY = by;
                bot.Log("another flying Slig at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + " hangs there: a grenade from " + std::to_string(bx) + "," + std::to_string(by));
                out = TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                return true;
            }
            out = steerTo(px, py);
            return true;
        };
        // (AE, saving them, a lever's errand: never at rest where the other flying Slig can hit him. Where it goes to throw at him
        // is a place of its track by his point (FoeStandOff), and a place the port says it can hit him from is left for the nearest
        // one it cannot, 20 clear of it, back along the way he came first: every branch below then waits, turns and throws from a
        // clear place. A place it was lost at counts as one it can hit from. Zulag 2's Lever#13000: waited at 2285,329 at the
        // tunnel's mouth, it threw from over him 13 frames after he came in; all eight tries, nec/f_pm7)
        if (foe && bot.SavesMudokons() && FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0) && static_cast<s32>(bot.Abe().mFrame) >= mFoeCrossUntil)
        {
            const std::vector<NavLine> trackClear = FlierFlight::FoeTrack(nav.Input().mLines, foe->mX, foe->mY);
            const std::vector<std::pair<s32, s32>>& lostAtsClear = bot.FlierLostAts();
            const auto lostClear = [&](s32 tx, s32 ty)
            {
                return Bot::PlaceWasLost(lostAtsClear, tx, ty);
            };
            const bool atHangPlace = mFoeHangFound && mFoeHangSet && std::abs(mFoeHangPlaceX - bx) + std::abs(mFoeHangPlaceY - by) <= 12;
            if (!atHangPlace && (FlierFlight::FoeCanHit(trackClear, bx, by) || lostClear(bx, by)))
            {
                const std::vector<NavLine> gatesClear = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                const auto reachableClear = [&](s32 tx, s32 ty)
                {
                    std::vector<std::pair<s32, s32>> cornersClear;
                    return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesClear, cornersClear, &bot.GetWorld());
                };
                s32 cx = bx;
                s32 cy = by;
                // (on another screen than its own where there is one to be had: it sees only the one shown, and one it does not see
                // goes back to its round)
                const s32 foeCam = nav.CameraOf(foe->mX, foe->mY - 20);
                const auto reachableOut = [&](s32 tx, s32 ty)
                {
                    return nav.CameraOf(tx, ty - 20) != foeCam && reachableClear(tx, ty);
                };
                if (FlierFlight::FoeClearPlace(trackClear, bx, by, foe->mX, reachableOut, cx, cy, lostClear) || FlierFlight::FoeClearPlace(trackClear, bx, by, foe->mX, reachableClear, cx, cy, lostClear))
                {
                    mFoeBackOff = nav.CameraOf(cx, cy - 20) != foeCam;
                    mFoeBackX = cx;
                    mFoeBackY = cy;
                    mFoeBackFrames = 0;
                    std::vector<std::pair<s32, s32>> corners;
                    Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, cx, cy, &gatesClear, corners, &bot.GetWorld());
                    if (mFoeClearSaid != 1)
                    {
                        mFoeClearSaid = 1;
                        bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " could hit him at " + std::to_string(bx) + "," + std::to_string(by) + ": out of its reach at " + std::to_string(cx) + "," + std::to_string(cy));
                    }
                    mState = 0;
                    mLegFrames = 0;
                    return corners.empty() ? steerTo(cx, cy) : steerTo(corners[0].first, corners[0].second);
                }
            }
        }
        // (one on its round by the lever that faces it: kept out of its height, under it, until it has its back to
        // it; then on to the lever, which it is left alone for. Zulag 11: waited for at its height, the one on its
        // round over the lever at 1962,1200 shot it.)
        if (foe && lever && !orb && std::abs(foe->mY - lever->mY2) < 90 && foe->mFacingLeft == (bx < foe->mX))
        {
            TaskStep hangStep;
            if (foeHangStep(*foe, hangStep))
            {
                return hangStep;
            }
            // (AE, saving them, Zulag 2: #2005's on its way to #13000, the one on its round there hung facing it at 2058,341
            // with this one at 1980,328 over the tunnel's floor, no way under it: waited for 600 frames, let be, and gone on
            // into its sight, it was lost in every full run (c70_full, f_s20). A grenade at it from there instead, as kept on
            // from #13000 (from 80: from 2576,302 the grenade met it at 2493,311).)
            const bool patrolFoe = mSpawner == 2005 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 &&
                                   foe->mX >= 2050 && foe->mX <= 2650 && foe->mY >= 250 && foe->mY <= 460;
            // (turned to face it, to throw)
            if (patrolFoe && still && flown.mMotion == 0 && flown.mFacingLeft != (foe->mX < bx) && std::abs(foe->mX - bx) >= 76)
            {
                return TaskStep::Do(Prim::Wait(1, foe->mX < bx ? Btn::eLeft : Btn::eRight));
            }
            if (patrolFoe && flown.mCanThrow && flown.mFacingLeft == (foe->mX < bx) && std::abs(foe->mX - bx) >= 76)
            {
                for (s32 t = 3; t <= 18; t++)
                {
                    s32 gx = 0;
                    s32 gy = 0;
                    FlierFlight::GrenadeAt(bx, by, flown.mFacingLeft, t, gx, gy);
                    const s32 fx = foe->mX + foe->mVelX * t / 256;
                    const s32 fy = foe->mY + foe->mVelY * t / 256;
                    if (std::abs(gx - fx) <= 16 && gy >= fy - 22 && gy <= fy + 8)
                    {
                        mFoeThrown++;
                        mFoeWatchEntity = foe->mEntity;
                        mFoeWatchX = foe->mX;
                        mFoeWatchY = foe->mY;
                        mFoeWatchAt = static_cast<s32>(bot.Abe().mFrame);
                        mFoeSaid = 3;
                        mFoeThrowAt = static_cast<s32>(bot.Abe().mFrame);
                        mFoeThrowX = bx;
                        mFoeThrowY = by;
                        bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " on its round by the lever faces it: a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " to meet it in " + std::to_string(t) + " frames");
                        return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                    }
                }
            }
            if (mFoeSaid != 5)
            {
                mFoeSaid = 5;
                bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " on its round by the lever faces it: under its height until it turns");
            }
            mState = 0;
            mLegFrames = 0;
            // (that one held where it is: steered down to under it at 1980,328 it was on the floor there in
            // Motion_19_DownKnockback the whole time, and could never throw, f_z2a)
            if (patrolFoe)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return steerTo(bx, std::max(by, foe->mY + 70));
        }
        if (foe)
        {
            TaskStep hangStep;
            if (foeHangStep(*foe, hangStep))
            {
                return hangStep;
            }
            // (AE, saving them, Zulag 2: the one by #13000, to be got before the cage by #2005's kept on from there)
            const bool cagePatrolFoe = mOnToSecond && mSpawner == 2005 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 &&
                                       foe->mX >= 2050 && foe->mX <= 2650 && foe->mY >= 250 && foe->mY <= 460;
            // (thrown at from 80 too: it hangs still at 2493,311 and no place 100 off and more is to be flown to under the roof
            // there; from 2576,302 the grenade comes down on it, and at 100 was never thrown, z2/runs/d57_s1)
            // (AE, saving them, the Brewery: from 76 too, waited for at its height as it comes: from no nearer than 100 it was never
            // thrown at, came on to 77 and got this one, Zulag 9's path 9 (#1001's, the one of 1193,712), nec/f_m6. Not Zulag 2: from
            // 79 at the one of 2384,1126 #7002's was lost all the same, and its spawner left off, nec/f_m7)
            // (AE, saving them: one that faces him on his screen is after him whether it moves this frame or not. Never in its line of
            // fire; got from where it comes to rest, 92..100 in front of it and a little over its level, his grenade meeting it in
            // 11..15 frames with its burst 62 or more off him. Zulag 2: waited for at its level it hit him at 80 off, brtw_s1.)
            if (bot.SavesMudokons() && FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0) && !cagePatrolFoe && foe->mFacingLeft == (bx < foe->mX))
            {
                const std::vector<NavLine> gatesAmbush = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                const auto reachableAmbush = [&](s32 tx, s32 ty)
                {
                    std::vector<std::pair<s32, s32>> cornersAmbush;
                    return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesAmbush, cornersAmbush, &bot.GetWorld());
                };
                const std::vector<NavLine> trackAmbush = FlierFlight::FoeTrack(nav.Input().mLines, foe->mX, foe->mY);
                const std::vector<std::pair<s32, s32>>& lostAtsAmbush = bot.FlierLostAts();
                const auto safeAmbush = [&](s32 tx, s32 ty)
                {
                    return !FlierFlight::FoeCanHit(trackAmbush, tx, ty) && !Bot::PlaceWasLost(lostAtsAmbush, tx, ty);
                };
                const s32 restX = FlierFlight::FoeRestX(foe->mX, foe->mVelX);
                s32 ax = 0;
                s32 ay = 0;
                const bool leftToFoe = foe->mX < bx;
                // (and when no place out of its fire is to be had, and the lever gives another flying Slig, ours is spent on it: the nearest
                // place that meets it, in its fire or not, then thrown from. A foe killed is a foe killed for good, and the lever brings the next.)
                const bool fromSpawner = spawner && spawner->mKind == EntityKind::eFlierSpawner;
                if (FlierFlight::FoeAmbushPlace(restX, foe->mY, foe->mFacingLeft, reachableAmbush, ax, ay, safeAmbush) ||
                    (Bot::FlierMaySpend(fromSpawner, true) && FlierFlight::FoeAmbushPlace(restX, foe->mY, foe->mFacingLeft, reachableAmbush, ax, ay)))
                {
                    mState = 0;
                    mLegFrames = 0;
                    if (std::abs(ax - bx) + std::abs(ay - by) > 12)
                    {
                        std::vector<std::pair<s32, s32>> corners;
                        Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, ax, ay, &gatesAmbush, corners, &bot.GetWorld());
                        if (mFoeSaid != 7)
                        {
                            mFoeSaid = 7;
                            bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing him: to meet it at " + std::to_string(ax) + "," + std::to_string(ay) + " from " + std::to_string(bx) + "," + std::to_string(by));
                        }
                        return corners.empty() ? steerTo(ax, ay) : steerTo(corners[0].first, corners[0].second);
                    }
                    // (there: turned to it as soon as still, and thrown when it is at rest or about to be, at all three speeds)
                    if (still && flown.mMotion == 0 && flown.mFacingLeft != leftToFoe)
                    {
                        return TaskStep::Do(Prim::Wait(1, leftToFoe ? Btn::eLeft : Btn::eRight));
                    }
                    bool meets = flown.mCanThrow && flown.mFacingLeft == leftToFoe && std::abs(foe->mVelX) < 4 * 256;
                    s32 meetFrames = 0;
                    for (const s32 speed : {500, 570, 640})
                    {
                        s32 frames = 0;
                        s32 burstOff = 0;
                        meets = meets && FlierFlight::GrenadeMeetsBox(bx, by, flown.mFacingLeft, speed, restX, foe->mY, frames, burstOff) && burstOff >= FlierFlight::kBurstLeast;
                        meetFrames = std::max(meetFrames, frames);
                    }
                    if (meets)
                    {
                        mFoeThrown++;
                        mFoeWatchEntity = foe->mEntity;
                        mFoeWatchX = foe->mX;
                        mFoeWatchY = foe->mY;
                        mFoeWatchAt = static_cast<s32>(bot.Abe().mFrame);
                        mFoeSaid = 3;
                        mFoeThrowAt = static_cast<s32>(bot.Abe().mFrame);
                        mFoeThrowX = bx;
                        mFoeThrowY = by;
                        bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing him: a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " to meet it in " + std::to_string(meetFrames) + " frames");
                        return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                    }
                    return steerTo(ax, ay);
                }
                if (FlierFlight::InFoeFire(foe->mX, foe->mY, foe->mFacingLeft, bx, by) || !safeAmbush(bx, by))
                {
                    // (out of its fire by the shortest way: the nearest place round it that is reachable and not in it)
                    s32 bestCost = -1;
                    s32 ox = bx;
                    s32 oy = by;
                    for (s32 dx = -200; dx <= 200; dx += 20)
                    {
                        for (s32 dy = -80; dy <= 120; dy += 20)
                        {
                            const s32 cx = bx + dx;
                            const s32 cy = by + dy;
                            const s32 cost = std::abs(dx) + std::abs(dy);
                            if ((bestCost < 0 || cost < bestCost) && !FlierFlight::InFoeFire(foe->mX, foe->mY, foe->mFacingLeft, cx, cy) && safeAmbush(cx, cy) && reachableAmbush(cx, cy))
                            {
                                bestCost = cost;
                                ox = cx;
                                oy = cy;
                            }
                        }
                    }
                    if (bestCost > 0)
                    {
                        std::vector<std::pair<s32, s32>> corners;
                        Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, ox, oy, &gatesAmbush, corners, &bot.GetWorld());
                        if (mFoeSaid != 8)
                        {
                            mFoeSaid = 8;
                            bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing him: out of its fire at " + std::to_string(bx) + "," + std::to_string(by) + ", to " + std::to_string(ox) + "," + std::to_string(oy));
                        }
                        return corners.empty() ? steerTo(ox, oy) : steerTo(corners[0].first, corners[0].second);
                    }
                }
            }
            const s32 throwFrom = cagePatrolFoe ? 80 : bot.IsAe() && bot.SavesMudokons() && world.mBrewery && !nav.Input().mZulag2 ? 76 : kFoeThrowFrom;
            if (flown.mCanThrow && flown.mFacingLeft == (foe->mX < bx))
            {
                for (s32 t = 3; t <= 18; t++)
                {
                    s32 gx = 0;
                    s32 gy = 0;
                    FlierFlight::GrenadeAt(bx, by, flown.mFacingLeft, t, gx, gy);
                    const s32 fx = foe->mX + foe->mVelX * t / 256;
                    const s32 fy = foe->mY + foe->mVelY * t / 256;
                    if (std::abs(gx - fx) <= 16 && gy >= fy - 22 && gy <= fy + 8 && std::abs(fx - bx) >= throwFrom)
                    {
                        mFoeThrown++;
                        mFoeWatchEntity = foe->mEntity;
                        mFoeWatchX = foe->mX;
                        mFoeWatchY = foe->mY;
                        mFoeWatchAt = static_cast<s32>(bot.Abe().mFrame);
                        mFoeSaid = 3;
                        mFoeThrowAt = static_cast<s32>(bot.Abe().mFrame);
                        mFoeThrowX = bx;
                        mFoeThrowY = by;
                        bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + ": a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " to meet it in " + std::to_string(t) + " frames");
                        return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                    }
                }
            }
            // (the way to the lock is found anew when it is gone)
            mState = 0;
            mLegFrames = 0;
            // (AE, saving them, Zulag 2: the one by #13000, to be got before the cage by #2005's kept on from there, is gone round
            // to from the side it is on, whichever way it faces: facing it at 2466,370 from 2540,316 it was waited for to turn for
            // 3000 frames and never did, nor shot, and it got this one as it flew past to #2002, z2/runs/f54_s1)
            const bool east = cagePatrolFoe ? bx > foe->mX : foe->mFacingLeft;
            const bool behind = cagePatrolFoe || (bx > foe->mX) == east;
            const u32 towards = foe->mX < bx ? Btn::eLeft : Btn::eRight;
            if (behind)
            {
                // (as near behind it as a grenade thrown from there comes down on it, and above it if need be: from
                // 100 behind at its height the grenade had fallen past it. Zulag 11's by the lever, never thrown at.)
                s32 px = foe->mX + (east ? 100 : -100);
                s32 py = foe->mY;
                bool found = false;
                // (no nearer than 100: its blast reaches it, Zulag 11's thrown at from 60, and the blast of the other
                // as it goes up, from 78: the grenade gets it at the near side of its box, 31 on from it. From 110, so
                // that got to as near as it is gone to it is not under 100 still.)
                for (s32 dx = 110; dx <= 180 && !found; dx += 10)
                {
                    for (s32 dy = 0; dy >= -70 && !found; dy -= 10)
                    {
                        const s32 cx = foe->mX + (east ? dx : -dx);
                        const s32 cy = foe->mY + dy;
                        for (s32 t = 3; t <= 18 && !found; t++)
                        {
                            s32 gx = 0;
                            s32 gy = 0;
                            FlierFlight::GrenadeAt(cx, cy, east, t, gx, gy);
                            if (std::abs(gx - foe->mX) <= 12 && gy >= foe->mY - 18 && gy <= foe->mY + 4)
                            {
                                found = true;
                                px = cx;
                                py = cy;
                            }
                        }
                    }
                }
                std::vector<std::pair<s32, s32>> corners;
                const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                if (std::abs(px - bx) + std::abs(py - by) > 12 && Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, px, py, &gatesNow, corners, &bot.GetWorld()))
                {
                    if (mFoeSaid != 1)
                    {
                        mFoeSaid = 1;
                        bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + ": behind it, to " + std::to_string(px) + "," + std::to_string(py));
                    }
                    return corners.empty() ? steerTo(px, py) : steerTo(corners[0].first, corners[0].second);
                }
                // (there: held there, facing it, for the throw above as it comes right. Let go to wait at its height,
                // it was gone back to that place and back again, and never thrown.)
                if (found && std::abs(px - bx) + std::abs(py - by) <= 12)
                {
                    if (still && flown.mMotion == 0 && flown.mFacingLeft != (foe->mX < bx))
                    {
                        return TaskStep::Do(Prim::Wait(1, towards));
                    }
                    return steerTo(px, py);
                }
            }
            // In front of it, and it is not coming at him (then it is waited for with a grenade, at about its
            // height): back off its screen, and round to come onto it from behind where it was
            const bool coming = (foe->mVelX > 0) == (bx > foe->mX) && foe->mVelX != 0;
            if (!behind && !coming && mHasSafe && (!FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0) ? !(bot.SavesMudokons() && std::abs(mSafeX - bx) + std::abs(mSafeY - by) <= 12) : !bot.SavesMudokons()))
            {
                if (mFoeSaid != 4)
                {
                    mFoeSaid = 4;
                    bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing " + (foe->mFacingLeft ? "left" : "right") + ": in front of it at " + std::to_string(bx) + "," + std::to_string(by) + ", back to " + std::to_string(mSafeX) + "," + std::to_string(mSafeY));
                }
                mFoeX = foe->mX;
                mFoeLeft = foe->mFacingLeft;
                mFoeRound = true;
                mFoeRoundFrames = 0;
                return steerTo(mSafeX, mSafeY);
            }
            if (mFoeSaid != 2)
            {
                mFoeSaid = 2;
                bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + (behind ? ": no way behind it, staying at " : ": coming at him, waited for at ") + std::to_string(bx) + "," + std::to_string(by));
            }
            // (where it is, about the other's height if that is a way off, and facing it)
            if (still && flown.mMotion == 0 && flown.mFacingLeft != (foe->mX < bx) && std::abs(foe->mX - bx) > 30)
            {
                return TaskStep::Do(Prim::Wait(1, towards));
            }
            // (the one by #13000 from where it is, not gone down to its height: from 2572,305 a grenade comes down on it at 2470,358,
            // from 343 it falls past, and it got this one there, z2/runs/f55_s1)
            if (cagePatrolFoe)
            {
                return steerTo(bx, by);
            }
            return steerTo(bx, std::abs(foe->mX - bx) >= 45 ? foe->mY - 15 : by);
        }
        // (AE, saving them, a lever's errand: backed off out of the other's sight, he stays there while it is still about the stretch
        // of its stand-offs ahead, for no more than 900 frames: it neither chases nor throws at one it does not see, and goes back to
        // its round. Let go, the stretch is crossed with no more heed of its reach for 100 frames, at full speed)
        if (mFoeBackOff && bot.SavesMudokons() && FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0))
        {
            const s32 dirOn = lever ? (lever->CentreX() >= bx ? 1 : -1) : 1;
            bool about = false;
            for (const FlierAt& f : world.mFliers)
            {
                if (f.mHalf != flown.mHalf || (std::abs(f.mX - bx) <= 20 && std::abs(f.mY - by) <= 20))
                {
                    continue;
                }
                const std::vector<NavLine> trackAhead = FlierFlight::FoeTrack(nav.Input().mLines, f.mX, f.mY);
                for (s32 off = 0; off <= 160 && !about; off += 10)
                {
                    for (const s32 dy : {0, 20})
                    {
                        std::vector<std::pair<s32, s32>> places;
                        FlierFlight::FoeStandOff(trackAhead, bx + dirOn * off, by + dy, &places);
                        for (const auto& s : places)
                        {
                            about = about || (std::abs(f.mX - s.first) <= 70 && std::abs(f.mY - (s.second + FlierFlight::kBody)) <= 50);
                        }
                    }
                }
            }
            if (about && ++mFoeBackFrames <= 900)
            {
                std::vector<std::pair<s32, s32>> corners;
                const std::vector<NavLine> gatesBack = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, mFoeBackX, mFoeBackY, &gatesBack, corners, &bot.GetWorld());
                mState = 0;
                mLegFrames = 0;
                return corners.empty() ? steerTo(mFoeBackX, mFoeBackY) : steerTo(corners[0].first, corners[0].second);
            }
            mFoeBackOff = false;
            mFoeCrossUntil = static_cast<s32>(bot.Abe().mFrame) + 100;
            bot.Log("out of its sight he waited for the other flying Slig to go from the stretch ahead " + std::string(about ? "(not gone after 900 frames)" : "(gone)") + ": on, crossed at once");
        }
        mFoeSaid = 0;
        mFoeHung = 0;
        mFoeHangSet = false;
        mFoeHangOver = false;
        mFoeClearSaid = 0;
        if (!mFoeRound)
        {
            mSafeX = bx;
            mSafeY = by;
            mHasSafe = true;
        }
        else
        {
            // Off its screen: along to the column just behind where it was, and on from there
            const s32 column = mFoeX + (mFoeLeft ? 3 : -3);
            std::vector<std::pair<s32, s32>> corners;
            const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
            if (++mFoeRoundFrames > 400 || (std::abs(column - bx) <= 4 && still) || !Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, column, mSafeY, &gatesNow, corners, &bot.GetWorld()))
            {
                mFoeRound = false;
                mState = 0;
                mLegFrames = 0;
            }
            else
            {
                return corners.empty() ? steerTo(column, mSafeY) : steerTo(corners[0].first, corners[0].second);
            }
        }
    }
    if (mState == 4)
    {
        // Thrown: back to where it waited (and back from where the grenade comes down: the blast reaches the
        // flying Slig where it threw from) until it has gone off, then whether the Slig is still there
        // (dead is when the map says so, which is when what is left of it is gone: that it is not to be seen
        // is not enough, a Slig of a screen that is not the one shown isn't either)
        if (lever)
        {
            // (pulled: it goes to the lever by itself and pulls. Still not after three seconds: again)
            if (++mSince > 90)
            {
                bot.Log("the lever is not pulled from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY) + ": again");
                mShot++;
                mState = 0;
                mLegFrames = 0;
            }
            // (pressed again every few frames while it hangs there: the game takes the press only on a frame
            // it is in its idle motion, which is some frames after it has come to rest)
            if (mSince % 6 == 0 && still && flown.mMotion == 0 && flown.mFacingLeft == shot.mFaceLeft && std::abs(shot.mX - bx) <= 8 && std::abs(shot.mY - by) <= 8)
            {
                return TaskStep::Do(Prim::Wait(1, Btn::eAction));
            }
            // (turned away from it by the last touch that put it in place: round again. The Barracks' path 14:
            // at 971 for 967 it was sent a frame left, turned, and hung with its back to the lever.)
            if (mSince % 6 == 3 && still && flown.mMotion == 0 && flown.mFacingLeft != shot.mFaceLeft && std::abs(shot.mX - bx) <= 8 && std::abs(shot.mY - by) <= 8)
            {
                return TaskStep::Do(Prim::Wait(1, shot.mFaceLeft ? Btn::eLeft : Btn::eRight));
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        // (where a Slig of the background is there and it threw from in front of a crate: from there again, when
        // the Slig comes back under where it comes down. Elsewhere it is seen. Zulag 11: Slig#7000 walks
        // 1662..1762, and the throw for it where it stood was from 1820,1440, out in the open.)
        const s32 side = std::max(mBoxSeen.mBoxLeft, mBoxSeen.mBoxRight);
        bool coveredThrow = false;
        bool zHere = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            coveredThrow = coveredThrow || (f.mKind == FeatureKind::eZCover && f.mX1 <= shot.mWaitX - side - 2 && shot.mWaitX + side + 2 <= f.mX2 && f.mY1 <= shot.mWaitY - mBoxSeen.mBoxOver - 4 && shot.mWaitY + mBoxSeen.mBoxUnder + 4 <= f.mY2);
        }
        for (const SligAt& sl : world.mSligs)
        {
            zHere = zHere || (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(bx, by));
        }
        if (++mSince > fuse + 25 && (live || mSince > fuse + 150))
        {
            bot.Log("the grenade from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY) + " did not get Slig#" + std::to_string(mTarget) + (live ? " (it is at " + std::to_string(live->mX) + "," + std::to_string(live->mY) + ", motion " + std::to_string(live->mMotion) + ")" : " (it is not to be seen)") + ": from somewhere else");
            if (!live && target && nav.CameraOf(target->mX, target->mFloorY - 5) == nav.CameraOf(bx, by))
            {
                // (not there to be seen: gone off on its beat. Another first, and this one found again later)
                bot.Log("Slig#" + std::to_string(mTarget) + " is not where it was: another first");
                mTarget = 0;
                mRetarget = true;
            }
            else if (live && target && coveredThrow && zHere && mZRetries < 6)
            {
                mZRetries++;
                bot.Log("from the same place in front of the crate again, for when it is back under it");
            }
            else if (live && live->mMotion == 0 && target && std::abs(live->mX - target->mX) > 30 && mStoodAt.count(mTarget) == 0)
            {
                mStoodAt[mTarget] = live->mX;
                mTargetsIn = 0;
                mShot = 0;
                bot.Log("Slig#" + std::to_string(mTarget) + " stands at " + std::to_string(live->mX) + ": thrown at there from now on");
            }
            else
            {
                mShot++;
            }
            mState = 0;
            mLegFrames = 0;
        }
        // (no further back than it is still in front of the crate it threw from, where a Slig of the background is
        // there to see it: Zulag 11, back to 1815 from the throw at 1781, out of the crate at 1737..1834, and
        // shot by the one walking 1631..1688)
        s32 back = kFlierBack;
        bool zThere = false;
        for (const SligAt& sl : world.mSligs)
        {
            zThere = zThere || (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(bx, by));
        }
        const auto inCover = [&nav, this](s32 x, s32 y)
        {
            const s32 side = std::max(mBoxSeen.mBoxLeft, mBoxSeen.mBoxRight);
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind == FeatureKind::eZCover && f.mX1 <= x - side - 2 && x + side + 2 <= f.mX2 && f.mY1 <= y - mBoxSeen.mBoxOver - 4 && y + mBoxSeen.mBoxUnder + 4 <= f.mY2)
                {
                    return true;
                }
            }
            return false;
        };
        if (zThere && inCover(shot.mWaitX, shot.mWaitY))
        {
            // (with 10 either way for how far it goes past where it is steered to: Zulag 11, sent back to 1618 it
            // came to rest at 1608, out of the crate at 1587..1686, and was shot)
            while (back > 0 && !(inCover(shot.mWaitX + (shot.mFaceLeft ? back : -back) - 10, shot.mWaitY) && inCover(shot.mWaitX + (shot.mFaceLeft ? back : -back) + 10, shot.mWaitY)))
            {
                back -= 5;
            }
            back = std::max(back, 0);
        }
        // (AE, saving them, the Brewery's Zulag 2: not back off the screen it threw on, with 20 to spare. The game's
        // screen goes with the flying Slig, and a grenade off it does not go off: Mine#4001 at 2137, thrown at from
        // 2245 and back to 2280 on the next screen, three times and still there; Mine#4002 from 1879, back to 1844,
        // z2/runs/r31_s1, d31_b.json.)
        if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2)
        {
            // (and from a mine: up out of its blast, 113 to either side and 50 up from it, where there is room. Mine#4002
            // from 1896,1180 and not back: the flying Slig died in the blast 8 frames after the grenade, z2/runs/t32.)
            if (target && target->mMine && Domain::FlierRoomAbove(nav.Input(), flown.mHalf, shot.mWaitX, shot.mWaitY))
            {
                return steerTo(shot.mWaitX, shot.mWaitY - Domain::kRiseOverBlast);
            }
            const s32 camW = nav.Input().mCamW;
            const s32 room = shot.mFaceLeft ? camW - 20 - shot.mWaitX % camW : shot.mWaitX % camW - 20;
            back = std::max(0, std::min(back, room));
        }
        return steerTo(shot.mWaitX + (shot.mFaceLeft ? back : -back), shot.mWaitY);
    }
    // A Slig shoots what is on its level and in front of it
    const auto seenAt = [&world, &flown, bx](s32 y)
    {
        for (const SligAt& s : world.mSligs)
        {
            if (s.mSeen && !s.mAsleep && !s.mPossessed && s.mHalf == flown.mHalf && y <= s.mY + FlierFlight::kLevelUnder && y >= s.mY - FlierFlight::kLevelOver && s.mFacingLeft == (bx < s.mX))
            {
                return true;
            }
        }
        return false;
    };
    const auto backAt = [&world, &flown, bx](s32 y)
    {
        for (const SligAt& s : world.mSligs)
        {
            if (s.mSeen && !s.mAsleep && !s.mPossessed && s.mHalf == flown.mHalf && y <= s.mY + FlierFlight::kLevelUnder && y >= s.mY - FlierFlight::kLevelOver && s.mFacingLeft != (bx < s.mX))
            {
                return true;
            }
        }
        return false;
    };
    if (mState == 3)
    {
        // Up (or down) to where it throws from, and thrown the moment it is there
        // (when it can: not in the frames it ends its climb in, when the game takes no notice of the button)
        const s32 fromX = shot.mX + (shot.mFaceLeft ? -mNearer : mNearer) + mAimShift;
        if (lock)
        {
            // In its box and at rest: it says "Hi", and then the code back to it
            const bool in = bx >= lock->mX1 + 6 && bx <= lock->mX2 - 6 && by >= lock->mY1 + 2 && by <= lock->mY2 - 2;
            if (in && std::abs(shot.mX - bx) <= 25 && std::abs(shot.mY - by) <= 12)
            {
                if (lock->mState != mLockState)
                {
                    mLockState = lock->mState;
                    bot.Log("SligLock#" + std::to_string(mLock) + ": state " + std::to_string(lock->mState) + ", the flying Slig at " + std::to_string(bx) + "," + std::to_string(by));
                }
                mSince = 0;
                const u32 say = SligLockTask::Say(lock->mState, code->second, still && flown.mMotion == 0, mHi, mSaid);
                return TaskStep::Do(Prim::Wait(2, say));
            }
            if (++mSince > 300)
            {
                mShot++;
                mState = 0;
                mLegFrames = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            return steerTo(shot.mX, shot.mY);
        }
        if (orb && bot.IsAe() && bot.SavesMudokons() && !mOrbGrenadeGaveUp)
        {
            // (AE, saving them: the orb is blown up by the flying Slig's grenade, which explodes on what it touches (orbs can explode);
            // a chant makes no blast, only Abe's own chant zaps. From beside it and over it, never from under it, the Barracks' path 14:
            // chanted from 1274,1390 under the orb at 1275,1360 it was left standing, from one pixel off it was not.)
            if (!mOrbThrowSet)
            {
                mOrbThrowSet = true;
                mOrbThrowFound = false;
                const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                // (saving them: the side of the orb with no other flying Slig of the half within 250 of the place, else his own side.
                // nec/f_m11: it chose the foe's side, and the foe hung there)
                s32 firstSide = bx < orb->mX1 ? -1 : 1;
                if (bot.SavesMudokons())
                {
                    const auto foeNear = [&](s32 side)
                    {
                        for (const FlierAt& f : world.mFliers)
                        {
                            if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) &&
                                std::abs(f.mX - (orb->mX1 + side * 60)) <= 250 && std::abs(f.mY - (orb->mY1 - 40)) <= 250)
                            {
                                return true;
                            }
                        }
                        return false;
                    };
                    if (foeNear(firstSide) && !foeNear(-firstSide))
                    {
                        firstSide = -firstSide;
                    }
                }
                mOrbThrowFound = FlierFlight::OrbThrowPlace(orb->mX1, orb->mY1, firstSide,
                                                            [&](s32 tx, s32 ty) {
                                                                std::vector<std::pair<s32, s32>> corners;
                                                                return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesNow, corners, &bot.GetWorld());
                                                            },
                                                            mOrbThrowX, mOrbThrowY, mOrbThrowLeft);
            }
            if (mOrbThrowFound)
            {
                const s32 nowFrame = static_cast<s32>(bot.Abe().mFrame);
                if (mOrbThrownAt > nowFrame)
                {
                    mOrbThrownAt = -1000;
                }
                if (mOrbThrows > 0 && nowFrame - mOrbThrownAt < 60)
                {
                    return steerTo(mOrbThrowX, mOrbThrowY, mOrbThrowLeft ? Btn::eRight : Btn::eLeft);
                }
                if (mOrbThrows >= 4)
                {
                    mOrbGrenadeGaveUp = true;
                    bot.Log("SecurityOrb#" + std::to_string(mOrb) + " is still there after 4 grenades");
                    return TaskStep::Do(Prim::Wait(1));
                }
                const bool left = orb->mX1 < bx;
                const bool slow = std::abs(flown.mVelX100) <= 60 && std::abs(flown.mVelY100) <= 60;
                const bool there = slow && flown.mMotion == 0 && flown.mCanThrow && FlierFlight::GrenadeMeets(bx, by, left, 25, orb->mX1, orb->mY1, 8);
                mOrbFacing = there && flown.mFacingLeft == left ? mOrbFacing + 1 : 0;
                if (there && mOrbFacing >= 3)
                {
                    bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": a grenade at SecurityOrb#" + std::to_string(mOrb));
                    mOrbThrows++;
                    mOrbThrownAt = nowFrame;
                    mOrbGrenaded = true;
                    mOrbFacing = 0;
                    return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                }
                if (there && flown.mFacingLeft != left)
                {
                    return TaskStep::Do(Prim::Wait(1, left ? Btn::eLeft : Btn::eRight));
                }
                if (there)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                return steerTo(mOrbThrowX, mOrbThrowY, mOrbThrowLeft ? Btn::eRight : Btn::eLeft);
            }
        }
        if (orb)
        {
            // (there, within its blast: burst)
            // (AE, saving them, the Barracks: another flying Slig about, the chant held until it will be in the blast,
            // and it dies with the orb. (A flying Slig chanted out of only gibs, FlyingSlig::BlowUp: no AirExplosion, and the orb
            // zaps only for Abe's own chant, so this chant does not burst the orb; a grenade does, above.) The Barracks' path 14: burst under orb #5001 with the one of 1186..1551 left, it shot every
            // Mudokon led onto its screen for portal #5002. "Release another flying Slig. Blow him and yourself up.")
            if (std::abs(shot.mX - bx) <= 20 && std::abs(shot.mY - by) <= 20 && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && mBurstWait < 450)
            {
                const FlierAt* other = nullptr;
                for (const FlierAt& f : world.mFliers)
                {
                    if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && std::abs(f.mX - bx) < 400 && std::abs(f.mY - by) < 200)
                    {
                        other = &f;
                    }
                }
                if (other)
                {
                    const s32 fx = other->mX + other->mVelX * 21 / 256;
                    const s32 fy = other->mY + other->mVelY * 21 / 256;
                    const bool inBlast = std::abs(fx - bx) <= 50 && fy - (by - 5) >= -50 && fy - (by - 5) <= 25 && std::abs(other->mX - bx) <= 110;
                    if (!inBlast)
                    {
                        if (mBurstWait++ == 0)
                        {
                            bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": the chant held until the other flying Slig at " + std::to_string(other->mX) + "," + std::to_string(other->mY) + " will be in the blast");
                        }
                        return steerTo(shot.mX, shot.mY);
                    }
                    bot.Log("the other flying Slig at " + std::to_string(other->mX) + "," + std::to_string(other->mY) + " going " + std::to_string(other->mVelX) + "," + std::to_string(other->mVelY) + " will be in the blast: the chant");
                }
            }
            if (std::abs(shot.mX - bx) <= 20 && std::abs(shot.mY - by) <= 20)
            {
                bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": bursting the flying Slig by SecurityOrb#" + std::to_string(mOrb) + " at " + std::to_string(orb->mX1) + "," + std::to_string(orb->mY1));
                mPhase = 3;
                mLastHeld = 0;
                return TaskStep::Do(Prim::Wait(1, Btn::eChant));
            }
            if (++mSince > 300)
            {
                mShot++;
                mState = 0;
                mLegFrames = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            return steerTo(shot.mX, shot.mY);
        }
        if (lever)
        {
            // (action, at rest: the game looks for a lever only then)
            if (std::abs(fromX - bx) <= 6 && std::abs(shot.mY - by) <= 6 && still && flown.mMotion == 0 && flown.mFacingLeft == shot.mFaceLeft)
            {
                bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + " (motion " + std::to_string(flown.mMotion) + ", facing " + (flown.mFacingLeft ? "left" : "right") + "): action, for Lever#" + std::to_string(mLever) + " at " + std::to_string(lever->CentreX()) + "," + std::to_string(lever->mY2 - 4));
                mState = 4;
                mSince = 0;
                return TaskStep::Do(Prim::Wait(1, Btn::eAction));
            }
            // (turned the other way, or past it: out and in again)
            if (++mSince > 90 || (still && flown.mMotion == 0 && flown.mFacingLeft != shot.mFaceLeft))
            {
                mState = 0;
                mLegFrames = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            // (never a press the other way than it faces: that turns it round, and a lever is only pulled
            // facing it)
            return steerTo(fromX, shot.mY, shot.mFaceLeft ? Btn::eRight : Btn::eLeft);
        }
        // (and only as the Slig will be where it comes down: one that walks a beat is waited for. Zulag 11's at 1662,
        // thrown at as soon as he was there, was never under the grenade.)
        // (or a little under it, once it has got no nearer to it: something over it keeps it from there. The
        // Barracks' path 1, to throw from 2040,472 at the Slig of 1937, held at 484 for 15,000 frames and again.)
        const bool atHeight = std::abs(shot.mY - by) <= 3 || (mStallsAt >= 1 && mStallShot == mShot && by > shot.mY && by - shot.mY <= 16);
        if (std::abs(fromX - bx) <= 4 && atHeight && flown.mFacingLeft == shot.mFaceLeft && flown.mCanThrow && mAimWaits < 600)
        {
            const s32 landX = shot.mLandX + bx - shot.mX;
            const SligAt* live = nullptr;
            for (const SligAt& sl : world.mSligs)
            {
                if (!sl.mPossessed && std::abs(sl.mY - target->mFloorY) <= 30 && std::abs(sl.mX - target->mX) <= 250 && (!live || std::abs(sl.mX - landX) < std::abs(live->mX - landX)))
                {
                    live = &sl;
                }
            }
            if (live)
            {
                const s32 ahead = live->mX + (live->mMotion == 2 ? (live->mFacingLeft ? -1 : 1) * fuse * 12 / 5 : 0);
                if (std::abs(ahead - landX) > 15)
                {
                    if (mAimWaits++ == 0)
                    {
                        bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": waiting for Slig#" + std::to_string(mTarget) + " to come under " + std::to_string(landX));
                    }
                    // (one stood still a while somewhere else: over to where it stands, the grenade thrown as from the
                    // place planned. Zulag 11's at 1762, stood there as the grenade came down at 1660.)
                    // (not into the sight of another Slig level with it: there, the one on the ledge at 1688,1420. With
                    // none, the grenade is thrown where planned, and a miss has it thrown at where its Slig stood.)
                    bool watched = false;
                    const s32 newX = bx + live->mX - landX;
                    for (const SligAt& sl : world.mSligs)
                    {
                        watched = watched || (&sl != live && !sl.mPossessed && !sl.mAsleep && sl.mHalf == flown.mHalf && by <= sl.mY + FlierFlight::kLevelUnder + 20 && by >= sl.mY - FlierFlight::kLevelOver - 20 &&
                                              std::abs(sl.mX - newX) < 375);
                        // (nor out from in front of its crate with a Slig of the background on the screen)
                        watched = watched || (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(bx, by));
                    }
                    if (!watched && live->mMotion == 0 && mAimWaits % 90 == 0 && std::abs(mAimShift + live->mX - landX) <= 160)
                    {
                        mAimShift += live->mX - landX;
                        bot.Log("Slig#" + std::to_string(mTarget) + " stands at " + std::to_string(live->mX) + ": the throw moved by " + std::to_string(mAimShift));
                    }
                    return steerTo(fromX, shot.mY);
                }
            }
        }
        if (std::abs(fromX - bx) <= 4 && atHeight && flown.mFacingLeft == shot.mFaceLeft && flown.mCanThrow)
        {
            mAimWaits = 0;
            bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": a grenade for Slig#" + std::to_string(mTarget) + ", to come down at " + std::to_string(shot.mLandX + bx - shot.mX) + " in " + std::to_string(fuse) + " frames");
            mState = 4;
            mSince = 0;
            return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
        }
        if (++mSince > 90)
        {
            mState = 0;
            mLegFrames = 0;
        }
        return steerTo(fromX, shot.mY);
    }
    // The way to where it waits is found anew every so often from where it is: it drifts as it is taken over, and
    // off a straight leg it can come up under a ledge it then pushes at for good
    if (mState == 1 && ++mLegFrames >= 40)
    {
        mState = 0;
    }
    if (mState == 0)
    {
        // (not the electric walls a zone it is in turns on and off: waited at, below)
        const std::vector<NavLine> gates = Domain::FlierGates(nav.Input(), flown.mHalf, &world);
        // (to a little way out from where it waits: it faces the way it flies, so it is to come to that place
        // flying at the Slig)
        // (a lever pulled from nearer in, Domain::FlierLeverPull: a shorter run in)
        const s32 runIn = lever && !orb && std::abs(shot.mX - lever->CentreX()) < FlierFlight::kLeverAlong ? Domain::kNearRunIn : kFlierRunIn;
        bool way = Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, shot.mWaitX + (shot.mFaceLeft ? runIn : -runIn), shot.mWaitY, &gates, mWay, &bot.GetWorld());
        // (AE, saving them: none from where it hangs, tucked in under the end of a ledge, but one from a little way out:
        // out there first. The Barracks' path 7: waiting at 867,642 under the ledge of 620 for Slig#5005, there was no way
        // from there to anywhere, every throw of all three rounds was given up in six frames, and Slig#5005 was left.)
        static const s32 kNudges[8][2] = {{0, 15}, {15, 0}, {-15, 0}, {0, -15}, {0, 30}, {30, 0}, {-30, 0}, {0, -30}};
        for (s32 i = 0; !way && bot.IsAe() && bot.SavesMudokons() && i < 8; i++)
        {
            const s32 nx = bx + kNudges[i][0];
            const s32 ny = by + kNudges[i][1];
            if (Domain::FlierWay(nav.Input(), flown.mHalf, nx, ny, shot.mWaitX + (shot.mFaceLeft ? runIn : -runIn), shot.mWaitY, &gates, mWay, &bot.GetWorld()))
            {
                way = true;
                mWay.insert(mWay.begin(), {nx, ny});
                bot.Log("no way through the air from " + std::to_string(bx) + "," + std::to_string(by) + ", but one from " + std::to_string(nx) + "," + std::to_string(ny) + ": out there first");
            }
        }
        if (!way)
        {
            bot.Log("no way through the air from " + std::to_string(bx) + "," + std::to_string(by) + " to " + std::to_string(shot.mWaitX) + "," + std::to_string(shot.mWaitY));
            mShot++;
            mLegFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        mCorner = 0;
        mState = 1;
        if (mLegFrames == 0)
        {
            mHeld = 0;
            mStuck = 0;
            bot.Log((target ? "Slig#" + std::to_string(mTarget) + " at " + std::to_string(target->mX) + "," + std::to_string(target->mFloorY) : "Lever#" + std::to_string(mLever)) + ": " + std::to_string(mWay.size()) + " legs to " + std::to_string(shot.mWaitX) + "," + std::to_string(shot.mWaitY) + ", to throw from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY));
        }
        mLegFrames = 0;
    }
    if (mState == 1)
    {
        // (the last leg is the run in to where it waits)
        const bool last = mCorner >= mWay.size();
        const s32 tx = last ? shot.mWaitX : mWay[mCorner].first;
        const s32 ty = last ? shot.mWaitY : mWay[mCorner].second;
        // (the last corner is where the run in begins: from rest there, so that it comes to the place slowly
        // and the right way round)
        const bool runIn = mCorner + 1 == mWay.size();
        if (!last && std::abs(tx - bx) <= (runIn ? 5 : 10) && std::abs(ty - by) <= (runIn ? 5 : 10) && (!runIn || still))
        {
            mCorner++;
            mLegFrames = 0;
            mRunInFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (last || runIn)
        {
            mLegFrames = 0;
        }
        // (AE, saving them, the Brewery: an electric wall on its leg that the zone it is in turns on and off by turns (some
        // 31 frames each way, InvisibleSwitch::VUpdate): held short of it until it has just gone off, then through. Zulag 2:
        // "fly past the lower electric gate and go down to pull a lever", the walls of switch 8 at 1637 and 1712.)
        // The wall kills where it stands, its TLV's left (ElectricWall: its x, 4 to each side), not its box's middle: with the
        // flying Slig's half width (20) and a few to spare, a flying Slig whose middle is within kWallReach of it when it comes
        // on is electrocuted. Measured in r16: the flying Slig from 2134 to Lever#10000 crossed the wall of 1625 at 3 a frame
        // from 1687, where it had just gone off; it came on with it at 1624 and the flying Slig died at 1575 17 frames on.
        // So: not into the wall's reach unless it is out of it on the far side, at kFlierPace from its speed now (and two
        // frames before what is held tells), a frame before the wall comes on again; until then held 12 short of its reach
        // (held at 60 short, at 1704 for the wall of 1625, it never had the time from there).
        if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2)
        {
            static const s32 kWallReach = 27;
            static const s32 kWallOffFrames = 31;
            const s32 dir = tx < bx - 2 ? -1 : (tx > bx + 2 ? 1 : 0);
            bool inside = false;
            s32 nearest = 1 << 20;
            s32 far = 0;
            s32 holdX = bx;
            bool on = false;
            s32 offFor = 0;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind != FeatureKind::eBarrier || !f.mBeam || f.mHalf != flown.mHalf || by < f.mY1 - 80 || by > f.mY2 + 10 || !Domain::ZoneCycled(nav, f.mSwitch, (f.mX1 + f.mX2) / 2, f.mY1))
                {
                    continue;
                }
                const s32 wx = f.mX1;
                if (std::abs(bx - wx) > 300)
                {
                    continue;
                }
                const bool wallOn = (world.Switch(f.mSwitch) != 0) != f.mStartClosed;
                // (how long it has been off, each wall for itself: one of a zone's walls may start on and another off, and
                // they go on and off by turns. Zulag 2's of switch 8 at 1625 (off) and 1700 (on): through 1625 just as it
                // went off, the time of that one was taken for 1700, off for some 30 frames already, and it came on as the
                // flying Slig got there, z2/runs/t33.)
                const s32 wallOff = wallOn ? 0 : mWallOff[wx] + 1;
                mWallOff[wx] = wallOff;
                if (std::abs(bx - wx) < kWallReach)
                {
                    inside = true;
                }
                else if (dir != 0 && (wx - bx) * dir > 0 && std::abs(wx - bx) - kWallReach < nearest)
                {
                    nearest = std::abs(wx - bx) - kWallReach;
                    far = std::abs(wx - bx) + kWallReach;
                    holdX = wx - dir * (kWallReach + 12);
                    on = wallOn;
                    offFor = wallOff;
                }
            }
            if (!inside && dir != 0 && nearest <= 60)
            {
                // (frames to be out past it: from its speed now, 0.4 a frame more, to kFlierPace)
                s32 v = std::min(kFlierPace, std::max(0, flown.mVelX100 * dir));
                s32 gone = 2 * v;
                s32 frames = 2;
                while (gone < far * 100 && frames < 200)
                {
                    v = std::min(kFlierPace, v + 40);
                    gone += v;
                    frames++;
                }
                if (on || frames + 1 > kWallOffFrames - offFor)
                {
                    if (mFrames % 60 == 0)
                    {
                        bot.Log("the flying Slig waits at " + std::to_string(bx) + "," + std::to_string(by) + " for the electric wall a zone turns on and off");
                    }
                    mLegFrames = 0;
                    return steerTo(holdX, by);
                }
            }
        }
        if (last && ++mRunInFrames > 90)
        {
            // (not there after three seconds: past it, or turned round. Out and in again)
            mState = 0;
            mLegFrames = 1;
            return TaskStep::Do(Prim::Wait(1));
        }
        // (a little past it will do: it is not steered back, which would turn it round)
        if (last && still && std::abs(tx - bx) <= 6 && std::abs(ty - by) <= 3)
        {
            mState = 2;
            mSince = 0;
            mHeld = 0;
            mHasLastSlig = false;
            return TaskStep::Do(Prim::Wait(1));
        }
        // The Sligs of the background shoot it anywhere on their screen while they face it, unless it is wholly in
        // front of a crate (Slig::ToZShoot, Bullet::InZBulletCover). From cover it goes on into the open only while
        // none of them on that screen faces where it goes, and caught in the open by one it goes back to the cover it
        // came from. Zulag 11: "Hide from the Sligs in the background by staying in front of crates as you move to
        // the right" (the one standing at 1417,1399, the one walking 1631..1688,1420).
        mZClock++;
        for (const SligAt& sl : world.mSligs)
        {
            if (!sl.mZShoot || sl.mPossessed)
            {
                continue;
            }
            // (which way it faces, 2 while it turns: how long it keeps facing each way is its own, wherever the
            // flying Slig is)
            const s32 face = sl.mMotion == 5 ? 2 : sl.mFacingLeft ? 0 : 1;
            // (known by its screen and its floor: the Sligs have no id here, and one of the background to a floor of
            // a screen is what there is)
            ZWatch& w = mZWatch[static_cast<u32>(nav.CameraOf(sl.mX, sl.mY - 5)) * 4096u + static_cast<u32>(sl.mY & 4095)];
            if (w.mSince < 0)
            {
                w.mSince = mZClock;
                w.mFace = face;
                w.mWhole = false;
            }
            else if (w.mFace != face)
            {
                if (w.mFace < 2)
                {
                    w.mHasEnd[w.mFace] = true;
                    w.mEndX[w.mFace] = sl.mX;
                }
                if (w.mFace < 2 && w.mWhole && (w.mLeast[w.mFace] < 0 || mZClock - w.mSince < w.mLeast[w.mFace]))
                {
                    w.mLeast[w.mFace] = mZClock - w.mSince;
                }
                w.mFace = face;
                w.mSince = mZClock;
                w.mWhole = true;
            }
        }
        bool zCovered = false;
        bool zWatched = false;
        {
            // (its box as it is now, moved to there; a margin for the bob and the turn)
            // (the most of each way it has been seen to reach: its box goes with its frames, 44..52 over its point as it
            // bobs, and a frame of it out of the cover is a frame it is seen)
            // (from the start the most it has: its box goes to 31 either side, 36 over and 13 under its point, and a place met as
            // covered with a smaller one was not once the box had grown. Zulag 11: held at 1620,1431, out of the crate by 1 px.)
            mBoxSeen.mBoxLeft = std::max({mBoxSeen.mBoxLeft, world.mFlown.mBoxLeft, FlierFlight::kZBoxSide});
            mBoxSeen.mBoxRight = std::max({mBoxSeen.mBoxRight, world.mFlown.mBoxRight, FlierFlight::kZBoxSide});
            mBoxSeen.mBoxOver = std::max({mBoxSeen.mBoxOver, world.mFlown.mBoxOver, FlierFlight::kZBoxOver});
            mBoxSeen.mBoxUnder = std::max({mBoxSeen.mBoxUnder, world.mFlown.mBoxUnder, FlierFlight::kZBoxUnder});
            const FlownAt& fl = mBoxSeen;
            // (and anywhere on a screen with no Sligs of the background, nor one within 40. Zulag 11: the way up to the
            // lever at 1962,1200 was all "in the open", and no plan was found.)
            // (the screens of the Sligs of the background: those the map has of the other size from the flying Slig,
            // and those seen there. Not every screen with crates: Zulag 11's screen over the shaft to the lever has
            // crates and none of them.)
            std::vector<s32> crateCams;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf)
                {
                    crateCams.push_back(nav.CameraOf(e.CentreX(), e.mY2 - 5));
                }
            }
            for (const SligAt& sl : world.mSligs)
            {
                if (sl.mZShoot && !sl.mPossessed)
                {
                    crateCams.push_back(nav.CameraOf(sl.mX, sl.mY - 5));
                }
            }
            const auto covered = [&nav, &fl, &crateCams](s32 x, s32 y)
            {
                bool crates = false;
                for (const s32 dx : {-40, 0, 40})
                {
                    crates = crates || std::find(crateCams.begin(), crateCams.end(), nav.CameraOf(x + dx, y)) != crateCams.end();
                }
                if (!crates)
                {
                    return true;
                }
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    if (f.mKind == FeatureKind::eZCover && f.mX1 <= x - std::max(fl.mBoxLeft, fl.mBoxRight) - 2 && x + std::max(fl.mBoxLeft, fl.mBoxRight) + 2 <= f.mX2 &&
                        f.mY1 <= y - fl.mBoxOver - 4 && y + fl.mBoxUnder + 4 <= f.mY2)
                    {
                        return true;
                    }
                }
                return false;
            };
            const auto faced = [&nav, &world](s32 x, s32 y)
            {
                for (const SligAt& sl : world.mSligs)
                {
                    if (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(x, y) && sl.mFacingLeft == (x < sl.mX))
                    {
                        return true;
                    }
                }
                return false;
            };
            const s32 nx = bx + std::max(-20, std::min(20, tx - bx));
            const s32 ny = by + std::max(-20, std::min(20, ty - by));
            zCovered = covered(bx, by);
            for (const SligAt& sl : world.mSligs)
            {
                zWatched = zWatched || (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(bx, by));
            }
            // The crossing: one owner of every move on a screen with a Slig of the background (FlierFlight::ZCross). A leg is begun at a
            // stop (his whole box in a cover) when the Sligs known give the time, and flown to the next stop whatever they do; a screen
            // whose Slig is in the map and not in the world is looked at over its edge first. Nothing else moves him here.
            // (how long each keeps its back to it, from what it has been seen to do: a Slig that stands turns
            // to and fro on a timer, Zulag 11's at 1417,1399 away for 142..168 frames and back for 13; one that
            // walks a beat as its walk and pause. The least seen yet, and none known until one whole time
            // away has been seen.)
            // (the least of the frames each has its back to it yet; -1 for one that faces it or is not known)
            // (which way it has to face: its back to every place flown in the open, all to one side of it; one
            // flown past in the open sees it from one side or the other, -1. Zulag 11's walking 1631..1688,
            // from the cover over it at 1619..1654 to the one at 1769.)
            const auto backFor = [&](const std::vector<s32>& on, s32 x1, s32 x2, s32 fromX, s32 toX)
            {
                s32 least = 100000;
                for (const SligAt& sl : world.mSligs)
                {
                    if (sl.mPossessed || sl.mAsleep || !sl.mZShoot || std::find(on.begin(), on.end(), nav.CameraOf(sl.mX, sl.mY - 5)) == on.end())
                    {
                        continue;
                    }
                    // (its back to it: facing right with it to the left of it, and the other way about)
                    // (not looking at all in its pause at the end of its beat, nor in the turn after it, some
                    // 10: past it then, or under it, or whichever way it faces. Zulag 11: flown past the one at
                    // 1417 as it stood there facing right, and not shot.)
                    const s32 quiet = sl.mZLooks ? 0 : sl.mPauseLeftNow + 10;
                    const auto it = mZWatch.find(static_cast<u32>(nav.CameraOf(sl.mX, sl.mY - 5)) * 4096u + static_cast<u32>(sl.mY & 4095));
                    // (flown past it in the open: only from behind it, as it faces the way it flies, until it is
                    // by it; then off from it at speed its shots go behind it (Bullet, eZBullet_3: aimed twice
                    // its speed and 16 a shot back from its point, and its box goes 17 back). Zulag 11: past the
                    // one at 1417 facing right, flown on right at 3 a frame, and not got.)
                    if (x1 <= sl.mX + 10 && x2 >= sl.mX - 10)
                    {
                        const bool right = toX > fromX;
                        const s32 face = sl.mFacingLeft ? 0 : 1;
                        const s32 by = std::abs(sl.mX - fromX) / 3 + 10;
                        s32 has = -1;
                        if (!sl.mZLooks)
                        {
                            has = quiet;
                        }
                        else if (face == (right ? 1 : 0) && it != mZWatch.end() && it->second.mFace == face && it->second.mLeast[face] >= 0)
                        {
                            has = BackLeft(it->second.mWhole, it->second.mLeast[face], mZClock - it->second.mSince, it->second.mHasEnd[face] || sl.mBeatMax > sl.mBeatMin, sl.mX, sl.mBeatMax > sl.mBeatMin ? (face == 1 ? sl.mBeatMax : sl.mBeatMin) : it->second.mEndX[face]);
                        }
                        // (or in cover again before the first of its bullets that can touch him: it faces him from the frame he is past it, and
                        // its burst is not aimed, FlierFlight::ZBulletBonus. Zulag 11's at 1417: the cover at 1437 is 9 frames on.)
                        const s32 after = (right ? toX - sl.mX : sl.mX - toX) / 3 + FlierFlight::kZMargin;
                        const bool past = (right ? toX > sl.mX + 40 : toX < sl.mX - 40) || ((right ? toX > sl.mX : toX < sl.mX) && after <= FlierFlight::ZBulletBonus(sl.mZShootDelay, sl.mZShots));
                        // (else from the frame it first sees him, the earlier of its turn to him and his crossing it, to the first bullet that can touch)
                        const s32 firstSees = has >= 0 ? std::min(has, std::abs(sl.mX - fromX) / 3) : 0;
                        least = std::min(least, past && has >= by ? 100000 : firstSees + FlierFlight::ZBulletBonus(sl.mZShootDelay, sl.mZShots));
                        continue;
                    }
                    const s32 back = x2 < sl.mX ? 1 : 0;
                    const bool known = it != mZWatch.end() && it->second.mLeast[back] >= 0;
                    s32 left = -1;
                    if (sl.mZLooks)
                    {
                        left = known && it->second.mFace == back ? BackLeft(it->second.mWhole, it->second.mLeast[back], mZClock - it->second.mSince, it->second.mHasEnd[back] || sl.mBeatMax > sl.mBeatMin, sl.mX, sl.mBeatMax > sl.mBeatMin ? (back == 1 ? sl.mBeatMax : sl.mBeatMin) : it->second.mEndX[back]) : -1;
                    }
                    else
                    {
                        // (facing it in the pause, only what is left of the pause: as that ends it looks before it
                        // turns, Brain_33_Paused. Zulag 11: from the crate at 1411..1534 down to the one at
                        // 1459..1635, out of both for a few frames as the Slig at 1417 stood facing it, and shot as
                        // its pause ran out. Facing it in the turn after the pause, it turns its back; facing away,
                        // it turns to it after.)
                        const s32 face = sl.mFacingLeft ? 0 : 1;
                        left = face != back ? (sl.mPauseLeftNow > 0 ? sl.mPauseLeftNow : known ? quiet + it->second.mLeast[back] : quiet) : quiet;
                    }
                    // (its first bullet that can touch him, not its first look: a burst is not aimed, FlierFlight::ZBulletBonus)
                    least = std::min(least, left >= 0 ? left + FlierFlight::ZBulletBonus(sl.mZShootDelay, sl.mZShots) : left);
                }
                return least;
            };
            bool nearZ = false;
            for (const Entity& e : world.mEntities)
            {
                nearZ = nearZ || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf && std::abs(e.CentreX() - bx) <= nav.Input().mCamW + 100 && std::abs(e.mY2 - by) <= nav.Input().mCamH + 100);
            }
            for (const SligAt& sl : world.mSligs)
            {
                nearZ = nearZ || (sl.mZShoot && !sl.mPossessed && std::abs(sl.mX - bx) <= nav.Input().mCamW + 100 && std::abs(sl.mY - by) <= nav.Input().mCamH + 100);
            }
            if (nearZ) // (how to cross a screen with a Slig of the background does not depend on what is wanted)
            {
                const s32 goalX = shot.mWaitX;
                const s32 goalY = shot.mWaitY;
                // (arrived at a stop: his whole box in a cover of its cell, as the stops are made; the measured box of one animation frame may be
                // wider than the box a stop is made for)
                bool hereStop = false;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    hereStop = hereStop || (f.mKind == FeatureKind::eZCover && FlierFlight::ZStopOkCell(FlierFlight::CoverBox{f.mX1, f.mY1, f.mX2, f.mY2}, bx, by, nav.Input().mCamW, nav.Input().mCamH));
                }
                const bool hereCovered = covered(bx, by) || hereStop;
                // (a Slig of the background in the map and not seen yet on a screen)
                const auto unseenCamOf = [&](s32 cam)
                {
                    // (looked at once: it is known as far as it can be)
                    if (std::find(mCrossLooked.begin(), mCrossLooked.end(), cam) != mCrossLooked.end())
                    {
                        return false;
                    }
                    for (const SligAt& sl : world.mSligs)
                    {
                        if (sl.mZShoot && !sl.mPossessed && nav.CameraOf(sl.mX, sl.mY - 5) == cam)
                        {
                            return false;
                        }
                    }
                    for (const Entity& e : world.mEntities)
                    {
                        if (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam)
                        {
                            return true;
                        }
                    }
                    return false;
                };
                struct LegInfo final
                {
                    s32 mOpen = 0;
                    std::vector<s32> mCams;
                    s32 mX1 = 1 << 30;
                    s32 mX2 = -(1 << 30);
                    s32 mEndX = 0;
                    bool mUnseen = false;
                    s32 mEdge = 0;
                    s32 mEdgeCam = 0;
                    s32 mLength = 0;
                    // the screens it is in the open on
                    std::vector<s32> mOpenCams;
                    s32 mEndCam = 0;
                    s32 mStartCam = 0;
                };
                // (along a way through the air: the points it goes by, from where it begins)
                const auto legInfo = [&](const std::vector<std::pair<s32, s32>>& pts)
                {
                    LegInfo li;
                    li.mEndX = pts.front().first;
                    const s32 startCam = nav.CameraOf(pts.front().first, pts.front().second);
                    s32 along = 0;
                    for (std::size_t k = 1; k < pts.size(); k++)
                    {
                        const s32 ax = pts[k - 1].first;
                        const s32 ay = pts[k - 1].second;
                        const s32 cx = pts[k].first;
                        const s32 cy = pts[k].second;
                        const s32 len = std::max(std::abs(cx - ax), std::abs(cy - ay));
                        for (s32 d = 4; d <= len; d += 4)
                        {
                            const s32 qx = ax + (cx - ax) * d / len;
                            const s32 qy = ay + (cy - ay) * d / len;
                            const s32 qCam = nav.CameraOf(qx, qy);
                            if (!li.mUnseen && qCam != startCam && unseenCamOf(qCam))
                            {
                                li.mUnseen = true;
                                li.mEdge = along + d;
                                li.mEdgeCam = qCam;
                            }
                            if (covered(qx, qy))
                            {
                                continue;
                            }
                            li.mOpen += 4;
                            if (std::find(li.mOpenCams.begin(), li.mOpenCams.end(), qCam) == li.mOpenCams.end())
                            {
                                li.mOpenCams.push_back(qCam);
                            }
                            li.mX1 = std::min(li.mX1, qx);
                            li.mX2 = std::max(li.mX2, qx);
                            li.mEndX = qx;
                            for (const s32 dx : {-40, 0, 40})
                            {
                                const s32 cam = nav.CameraOf(qx + dx, qy);
                                if (std::find(li.mCams.begin(), li.mCams.end(), cam) == li.mCams.end())
                                {
                                    li.mCams.push_back(cam);
                                }
                            }
                        }
                        along += len;
                    }
                    li.mLength = along;
                    li.mEndCam = nav.CameraOf(pts.back().first, pts.back().second);
                    li.mStartCam = startCam;
                    return li;
                };
                // a look over the edge of the next screen: until its Slig is in the world, then back to the stop
                if (mCrossLooking)
                {
                    mCrossLookFrames++;
                    if (!unseenCamOf(mCrossLookCam) || mCrossLookFrames > 25)
                    {
                        mCrossLooked.push_back(mCrossLookCam);
                        bot.Log("in the open at " + std::to_string(bx) + "," + std::to_string(by) + ": looked " + std::to_string(mCrossLookFrames) + " frames, back to the stop at " + std::to_string(mCrossBackX) + "," + std::to_string(mCrossBackY));
                        mCrossLooking = false;
                        mCrossCorners.clear();
                        mCrossLeg = true;
                        mCrossX = mCrossBackX;
                        mCrossY = mCrossBackY;
                        mCrossFromX = bx;
                        mCrossFromY = by;
                        mCrossFrames = 0;
                    }
                    else
                    {
                        return steerTo(mCrossLookX, mCrossLookY);
                    }
                }
                // a leg begun is flown to its stop: never back, no waiting, no new plan on the way
                if (mCrossLeg)
                {
                    mCrossFrames++;
                    if (mCrossFrames == 1)
                    {
                        mCrossMarkX = bx;
                        mCrossMarkY = by;
                    }
                    else if (mCrossFrames % FlierFlight::kZStuckFrames == 0)
                    {
                        const s32 moved = std::max(std::abs(bx - mCrossMarkX), std::abs(by - mCrossMarkY));
                        if (FlierFlight::ZNoProgress(moved, FlierFlight::kZStuckFrames))
                        {
                            // (the way it was given is not flown: the cells it is pressed against are priced out and the way looked for again)
                            const s32 tx = mCrossCorners.empty() ? mCrossX : mCrossCorners.front().first;
                            const s32 ty = mCrossCorners.empty() ? mCrossY : mCrossCorners.front().second;
                            const s32 dx = tx - bx;
                            const s32 dy = ty - by;
                            const bool alongX = std::abs(dx) >= std::abs(dy);
                            for (const NavLine& l : FlierFlight::ZBlockLines(bx, by, alongX ? (dx < 0 ? -1 : 1) : 0, alongX ? 0 : (dy < 0 ? -1 : 1)))
                            {
                                mCrossBlocks.push_back(l);
                            }
                            bot.Log("no progress for " + std::to_string(FlierFlight::kZStuckFrames) + " frames at " + std::to_string(bx) + "," + std::to_string(by) + " towards " + std::to_string(tx) + "," + std::to_string(ty) + ": the way is looked for again with that cell shut");
                            mCrossLeg = false;
                            mCrossSaid = 0;
                            mCrossRouteGoal = -1;
                            return steerTo(bx, by);
                        }
                        mCrossMarkX = bx;
                        mCrossMarkY = by;
                    }
                    const bool atAim = std::abs(mCrossX - bx) <= 12 && std::abs(mCrossY - by) <= 12;
                    if (atAim && (hereCovered || (mCrossX == goalX && mCrossY == goalY)))
                    {
                        mCrossLeg = false;
                        mCrossSaid = 0;
                        mCrossBlocks.clear();
                        if (hereCovered)
                        {
                            bot.Log("in cover at " + std::to_string(bx) + "," + std::to_string(by) + ": the leg is flown");
                        }
                    }
                    else if (mCrossFrames > 500)
                    {
                        mCrossLeg = false;
                    }
                    else
                    {
                        // (along the corners of the way through the air, the ones within 10 of him passed: the first is at his own point)
                        while (!mCrossCorners.empty() && std::abs(mCrossCorners.front().first - bx) <= 10 && std::abs(mCrossCorners.front().second - by) <= 10)
                        {
                            mCrossCorners.erase(mCrossCorners.begin());
                        }
                        return mCrossCorners.empty() ? steerTo(mCrossX, mCrossY) : steerTo(mCrossCorners.front().first, mCrossCorners.front().second);
                    }
                }
                // the way from here to the place, stop by stop (the stops: the covers' places aimed at the place, 8 inside)
                if (mCrossRouteGoal != goalX * 4096 + goalY || std::abs(mCrossRouteX - bx) > 20 || std::abs(mCrossRouteY - by) > 20)
                {
                    mCrossRouteGoal = goalX * 4096 + goalY;
                    mCrossRouteX = bx;
                    mCrossRouteY = by;
                    mCrossRoute.clear();
                    std::vector<std::pair<s32, s32>> nodes{{bx, by}, {goalX, goalY}};
                    for (const NavFeature& f : nav.Input().mFeatures)
                    {
                        if (f.mKind != FeatureKind::eZCover || f.mX2 < std::min(bx, goalX) - 300 || f.mX1 > std::max(bx, goalX) + 300 || f.mY2 < std::min(by, goalY) - 300 || f.mY1 > std::max(by, goalY) + 300)
                        {
                            continue;
                        }
                        const FlierFlight::CoverBox cb{f.mX1, f.mY1, f.mX2, f.mY2};
                        // (not on the level of a Slig of the floors: a crate hides him from the ones of the background only; the place is
                        // moved up or down out of its level where the cover is tall enough)
                        const auto onLevelAt = [&](s32 px, s32 py)
                        {
                            bool on = false;
                            for (const SligAt& sl : world.mSligs)
                            {
                                on = on || (!sl.mAsleep && !sl.mPossessed && !sl.mZShoot && sl.mHalf == flown.mHalf && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(px, py) &&
                                            py >= sl.mY - FlierFlight::kLevelOver - 4 && py <= sl.mY + FlierFlight::kLevelUnder + 4);
                            }
                            for (const Domain::FlierTarget& t : mTargets)
                            {
                                on = on || (!t.mMine && nav.CameraOf(t.mX, t.mFloorY - 5) == nav.CameraOf(px, py) && py >= t.mFloorY - FlierFlight::kLevelOver - 4 && py <= t.mFloorY + FlierFlight::kLevelUnder + 4);
                            }
                            return on;
                        };
                        // (two places in a cover: the one aimed at the goal, and the one aimed at where he is, so that a leg into the cover is no longer
                        // than it has to be and a hop inside it, in cover, takes him on)
                        std::vector<std::pair<s32, s32>> placedHere;
                        for (const std::pair<s32, s32>& aim : FlierFlight::ZAims(cb, goalX, goalY, bx, by))
                        {
                            const s32 ax = aim.first;
                            const s32 ay = aim.second;
                            bool placed = false;
                            for (s32 d = 0; d <= 160 && !placed; d += 4)
                            {
                                for (const s32 sign : {1, -1})
                                {
                                    const s32 py = ay + sign * d;
                                    if (!placed && !onLevelAt(ax, py) && FlierFlight::ZStopOkCell(cb, ax, py, nav.Input().mCamW, nav.Input().mCamH) && FlierFlight::ZStopClear(nav.Input().mLines, ax, py))
                                    {
                                        bool dup = false;
                                        for (const auto& q : placedHere)
                                        {
                                            dup = dup || (std::abs(q.first - ax) <= 16 && std::abs(q.second - py) <= 16);
                                        }
                                        if (!dup)
                                        {
                                            nodes.push_back({ax, py});
                                            placedHere.push_back({ax, py});
                                        }
                                        placed = true;
                                    }
                                }
                            }
                        }
                    }
                    std::vector<NavLine> crossGates = Domain::FlierGates(nav.Input(), flown.mHalf, &world);
                    crossGates.insert(crossGates.end(), mCrossBlocks.begin(), mCrossBlocks.end());
                    std::map<s32, s32> legs;
                    const auto legCost = [&](s32 a, s32 b)
                    {
                        if (a == b || b == 0)
                        {
                            return -1;
                        }
                        const s32 key = a * 64 + b;
                        const auto it = legs.find(key);
                        if (it != legs.end())
                        {
                            return it->second;
                        }
                        std::vector<std::pair<s32, s32>> corners;
                        s32 cost = -1;
                        const auto& na = nodes[static_cast<std::size_t>(a)];
                        const auto& nb = nodes[static_cast<std::size_t>(b)];
                        if (Domain::FlierWay(nav.Input(), flown.mHalf, na.first, na.second, nb.first, nb.second, &crossGates, corners, &world))
                        {
                            std::vector<std::pair<s32, s32>> pts{na};
                            pts.insert(pts.end(), corners.begin(), corners.end());
                            pts.push_back(nb);
                            const LegInfo lc = legInfo(pts);
                            // (in the open only on the screens of its two ends: else it is no leg)
                            cost = FlierFlight::ZOpenOnlyOnEnds(lc.mOpenCams, lc.mStartCam, lc.mEndCam) ? FlierFlight::ZLegCost(lc.mLength, lc.mOpen) : -1;
                        }
                        legs[key] = cost;
                        return cost;
                    };
                    {
                        std::string dbg;
                        for (s32 k = 2; k < static_cast<s32>(nodes.size()); k++)
                        {
                            dbg += " [" + std::to_string(nodes[static_cast<std::size_t>(k)].first) + "," + std::to_string(nodes[static_cast<std::size_t>(k)].second) + " from here " + std::to_string(legCost(0, k)) + " to goal " + std::to_string(legCost(k, 1)) + "]";
                        }
                        bot.Log("the crossing stops:" + dbg + " direct " + std::to_string(legCost(0, 1)));
                    }
                    const std::vector<s32> way = FlierFlight::ZRoute(static_cast<s32>(nodes.size()), 0, 1, legCost);
                    for (std::size_t k = 1; k < way.size(); k++)
                    {
                        mCrossRoute.push_back(nodes[static_cast<std::size_t>(way[k])]);
                    }
                    {
                        std::string text;
                        for (const auto& r : mCrossRoute)
                        {
                            text += " " + std::to_string(r.first) + "," + std::to_string(r.second);
                        }
                        bot.Log("the crossing from " + std::to_string(bx) + "," + std::to_string(by) + " to " + std::to_string(goalX) + "," + std::to_string(goalY) + ": " + std::to_string(nodes.size() - 2) + " stops, by:" + text);
                    }
                }
                if (!mCrossRoute.empty() && std::abs(mCrossRoute.front().first - bx) <= 12 && std::abs(mCrossRoute.front().second - by) <= 12)
                {
                    mCrossRoute.erase(mCrossRoute.begin());
                }
                if (!mCrossRoute.empty())
                {
                    const s32 nextX = mCrossRoute.front().first;
                    const s32 nextY = mCrossRoute.front().second;
                    std::vector<NavLine> crossGatesNow = Domain::FlierGates(nav.Input(), flown.mHalf, &world);
                    crossGatesNow.insert(crossGatesNow.end(), mCrossBlocks.begin(), mCrossBlocks.end());
                    std::vector<std::pair<s32, s32>> legPts{{bx, by}};
                    {
                        std::vector<std::pair<s32, s32>> legCorners;
                        Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, nextX, nextY, &crossGatesNow, legCorners, &world);
                        legPts.insert(legPts.end(), legCorners.begin(), legCorners.end());
                        legPts.push_back({nextX, nextY});
                    }
                    const LegInfo li = legInfo(legPts);
                    FlierFlight::ZCrossIn in;
                    in.mOpenFrames = li.mOpen / 3;
                    in.mBack = li.mOpen > 0 ? backFor(li.mCams, li.mX1, li.mX2, bx, li.mEndX) : 100000;
                    in.mUnseenAhead = li.mUnseen;
                    in.mEdgeDist = li.mEdge;
                    // (not in cover: nothing to wait in)
                    in.mLegBegun = !hereCovered;
                    // (to a lever, with the other flying Slig's round known: as it turns its back)
                    if (lever && !orb && nextX == goalX && nextY == goalY && static_cast<s32>(bot.Abe().mFrame) - mFoeAt < 120 && !mFoePoses.empty())
                    {
                        const s32 shift = std::min<s32>(static_cast<s32>(bot.Abe().mFrame) - mFoeAt, static_cast<s32>(mFoePoses.size()) - 1);
                        const std::vector<FlierFlight::FoePose> poses(mFoePoses.begin() + shift, mFoePoses.end());
                        const s32 start = FlierFlight::FirstUnseenStart(nav.Input().mLines, poses, bx, by, goalX, goalY, 3, 25, std::max<s32>(1, mFoeLap), [&nav](s32 x, s32 y)
                                                                         { return nav.CameraOf(x, y); });
                        in.mFoeGo = start < 0 ? -1 : start == 0 ? 1 : 0;
                    }
                    const FlierFlight::ZMove move = FlierFlight::ZCross(in);
                    if (move == FlierFlight::ZMove::eLook)
                    {
                        mCrossLooking = true;
                        mCrossLookFrames = 0;
                        mCrossLookCam = li.mEdgeCam;
                        // (the point 3 px over the edge along the way)
                        s32 left = li.mEdge + 3;
                        mCrossLookX = nextX;
                        mCrossLookY = nextY;
                        for (std::size_t k = 1; k < legPts.size(); k++)
                        {
                            const s32 segLen = std::max<s32>(1, std::max(std::abs(legPts[k].first - legPts[k - 1].first), std::abs(legPts[k].second - legPts[k - 1].second)));
                            if (left <= segLen)
                            {
                                mCrossLookX = legPts[k - 1].first + (legPts[k].first - legPts[k - 1].first) * left / segLen;
                                mCrossLookY = legPts[k - 1].second + (legPts[k].second - legPts[k - 1].second) * left / segLen;
                                break;
                            }
                            left -= segLen;
                        }
                        // (back to the stop's aim, 8 inside its cover: not to the edge it was met at)
                        mCrossBackX = bx;
                        mCrossBackY = by;
                        for (const NavFeature& f : nav.Input().mFeatures)
                        {
                            const FlierFlight::CoverBox cb{f.mX1, f.mY1, f.mX2, f.mY2};
                            if (f.mKind == FeatureKind::eZCover && FlierFlight::ZStopOk(cb, bx, by))
                            {
                                FlierFlight::ZAim(cb, bx, by, mCrossBackX, mCrossBackY);
                                break;
                            }
                        }
                        bot.Log("in cover at " + std::to_string(bx) + "," + std::to_string(by) + ": look over the edge of the next screen at " + std::to_string(mCrossLookX) + "," + std::to_string(mCrossLookY) + " for its Slig of the background");
                        return steerTo(mCrossLookX, mCrossLookY);
                    }
                    if (move == FlierFlight::ZMove::eFly)
                    {
                        mCrossCorners.clear();
                        Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, nextX, nextY, &crossGatesNow, mCrossCorners, &world);
                        mCrossLeg = true;
                        mCrossX = nextX;
                        mCrossY = nextY;
                        mCrossFromX = bx;
                        mCrossFromY = by;
                        mCrossFrames = 0;
                        mCrossSaid = 0;
                        {
                            std::string cs;
                            for (const auto& c : mCrossCorners)
                            {
                                cs += " " + std::to_string(c.first) + "," + std::to_string(c.second);
                            }
                            bot.Log("the way through the air:" + cs);
                        }
                        bot.Log(std::string(hereCovered ? "in cover" : "in the open") + " at " + std::to_string(bx) + "," + std::to_string(by) + ": over to " + std::to_string(nextX) + "," + std::to_string(nextY) + ", " + std::to_string(li.mOpen) + " in the open, " + std::to_string(in.mOpenFrames) +
                                " frames; the Sligs give " + std::to_string(in.mBack) + (in.mFoeGo >= 0 ? ", the other flying Slig has its back" : ""));
                        return mCrossCorners.size() > 1 ? steerTo(mCrossCorners[1].first, mCrossCorners[1].second) : steerTo(nextX, nextY);
                    }
                    if (mCrossSaid++ % 600 == 0)
                    {
                        bot.Log("in cover at " + std::to_string(bx) + "," + std::to_string(by) + ": waiting for the Sligs of the background: " + std::to_string(li.mOpen) + " in the open to " + std::to_string(nextX) + "," + std::to_string(nextY) + ", " + std::to_string(in.mOpenFrames) + " frames, they give " + std::to_string(in.mBack) + (in.mFoeGo == 0 ? ", the other flying Slig sees the way" : ""));
                    }
                    return steerTo(bx, by);
                }
            }
        }
        // Off every Slig's level now, the next leg is not begun while it leads onto the level of one that faces
        // this way: it waits where it is for its back
        if (!seenAt(by) && mHeld < 600)
        {
            bool onto = false;
            s32 first = 0;
            for (s32 k = 1; k <= 10 && !onto; k++)
            {
                onto = seenAt(by + (ty - by) * k / 10);
                first = k;
            }
            if (onto)
            {
                if (mHeld++ == 0)
                {
                    bot.Log("a Slig faces this way on the level the way goes through: waiting at " + std::to_string(bx) + "," + std::to_string(by) + " for its back");
                }
                // (as near its level as it can wait unseen, less what it drifts: from far off the way through
                // that level takes longer than a Slig that walks a short beat has its back turned. The Barracks'
                // path 7: from 170 under, 60 frames, and the Slig at 837,620 was round again after 60)
                mSawFace = true;
                mBackWait = 0;
                const s32 near = first - 2;
                if (near >= 1 && std::abs(ty - by) * near / 10 >= 12)
                {
                    return steerTo(bx + (tx - bx) * near / 10, by + (ty - by) * near / 10);
                }
                return steerTo(bx, by);
            }
            // One on a level the leg goes through that has its back this way, and for how long is not known: it
            // may be about to turn (the one at 837,620 stands 36 frames, and the way down past it took 40).
            // Waited for until it has faced this way and turned its back again: then all of that time is ahead.
            s32 back = 0;
            for (s32 k = 1; k <= 10 && back == 0; k++)
            {
                back = backAt(by + (ty - by) * k / 10) ? k : 0;
            }
            if (back != 0 && !mSawFace && mBackWait < 400)
            {
                if (mBackWait++ == 0)
                {
                    bot.Log("a Slig has its back this way on the level the way goes through: waiting at " + std::to_string(bx) + "," + std::to_string(by) + " until it has turned round and back");
                }
                const s32 near = back - 2;
                if (near >= 1 && std::abs(ty - by) * near / 10 >= 12)
                {
                    return steerTo(bx + (tx - bx) * near / 10, by + (ty - by) * near / 10);
                }
                return steerTo(bx, by);
            }
            if (back == 0)
            {
                mSawFace = false;
                mBackWait = 0;
            }
        }
        mHeld = 0;
        // (held at the same place a third time: off another way for a bit, see below, and the way found anew from
        // where that gets it. The Barracks' path 14: taken over at 494,1412 under the cage, it pushed at
        // 480,1412 for a thousand frames.)
        if (mEscape > 0)
        {
            mEscape--;
            if (std::abs(mEscapeX - bx) <= 6 && std::abs(mEscapeY - by) <= 6)
            {
                mEscape = 0;
            }
            if (mEscape == 0)
            {
                mState = 0;
                mLegFrames = 0;
                mHeldTimes = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            return steerTo(mEscapeX, mEscapeY);
        }
        // (no nearer where it is going in 200 frames, though it moves: to and fro before a gap its top does not
        // clear. The same way out. The Barracks' path 14: at 670,1480 before the way under the ledge at 700,
        // 40 high, for 2,500 frames.)
        {
            const s32 left = std::abs(shot.mWaitX - bx) + std::abs(shot.mWaitY - by);
            // (not from cover on the screen of a Slig of the background: out of it, it is shot before it is back.
            // Zulag 11, from 1622,1440 down to 1621,1484 under the one at 1584,1420, which turned and shot.)
            if (zWatched)
            {
                mProgressFrames = 0;
            }
            if (mProgressFrames == 0 || left + 40 < mProgressLeft)
            {
                mProgressFrames = 1;
                mProgressLeft = left;
            }
            else if (++mProgressFrames > 200)
            {
                // (the third time for the same place: from another. The Barracks' path 1, to 2040,472 for Slig#11010
                // it got no nearer than 485, for 15,000 frames and again.)
                mStallsAt = mStallShot == mShot ? mStallsAt + 1 : 1;
                mStallShot = mShot;
                if (mStallsAt >= 3 && target && mShot + 1 < static_cast<s32>(target->mShots.size()))
                {
                    bot.Log("the flying Slig gets no nearer to " + std::to_string(shot.mWaitX) + "," + std::to_string(shot.mWaitY) + ": thrown at Slig#" + std::to_string(mTarget) + " from another place");
                    mShot++;
                    mStallsAt = 0;
                    mState = 0;
                    mLegFrames = 0;
                    mProgressFrames = 0;
                    return TaskStep::Do(Prim::Wait(1));
                }
                static const s32 kWays[4][2] = {{0, 45}, {-40, 40}, {-45, 0}, {0, -45}};
                const s32 way = shot.mFaceLeft ? -1 : 1;
                mEscapeX = bx + kWays[mEscapes % 4][0] * way;
                mEscapeY = by + kWays[mEscapes % 4][1];
                // (AE, saving them, Zulag 2: not down onto a mine's floor by one still there: held at 2387,1178 after #5002's
                // blast, it went down to 2387,1223 by Mine#5001 at 2462,1240 and was lost, and with it #10000, the cage and the
                // pair, nec/c66_full)
                for (s32 tries = 0; tries < 3 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 && mEscapeY > by; tries++)
                {
                    bool nearMine = false;
                    for (const Entity& e : world.mEntities)
                    {
                        nearMine = nearMine || (e.mKind == EntityKind::eMine && !e.mGone && e.mHalf == flown.mHalf && std::abs(e.CentreX() - mEscapeX) <= 130 && e.mY2 >= mEscapeY && e.mY2 - mEscapeY < 45);
                    }
                    if (!nearMine)
                    {
                        break;
                    }
                    mEscapes++;
                    mEscapeX = bx + kWays[mEscapes % 4][0] * way;
                    mEscapeY = by + kWays[mEscapes % 4][1];
                }
                mEscapes++;
                mEscape = 40;
                mUnstick = 0;
                mProgressFrames = 0;
                bot.Log("the flying Slig is no nearer in 200 frames at " + std::to_string(bx) + "," + std::to_string(by) + ": off to " + std::to_string(mEscapeX) + "," + std::to_string(mEscapeY) + " and on from there");
                return steerTo(mEscapeX, mEscapeY);
            }
        }
        // Pushing at something (the end of a ledge its side is under): along to where it is going first
        if (std::abs(bx - mLastX) + std::abs(by - mLastY) <= 1)
        {
            mStuck++;
        }
        else
        {
            mStuck = 0;
        }
        mLastX = bx;
        mLastY = by;
        if (mStuck > 25)
        {
            mUnstick = 25;
            mStuck = 0;
            bot.Log("the flying Slig is held at " + std::to_string(bx) + "," + std::to_string(by) + ": along first");
            mHeldTimes = std::abs(bx - mHeldX) + std::abs(by - mHeldY) <= 8 ? mHeldTimes + 1 : 1;
            mHeldX = bx;
            mHeldY = by;
            // (a third time: off another way, down first, then down and back, back, up; and the way found anew
            // from where that gets it. It was under the end of a wall, 500,1400, which its top was against.)
            if (mHeldTimes >= 3)
            {
                static const s32 kWays[4][2] = {{0, 45}, {-40, 40}, {-45, 0}, {0, -45}};
                const s32 way = shot.mFaceLeft ? -1 : 1;
                mEscapeX = bx + kWays[mEscapes % 4][0] * way;
                mEscapeY = by + kWays[mEscapes % 4][1];
                // (AE, saving them, Zulag 2: not down onto a mine's floor by one still there: held at 2387,1178 after #5002's
                // blast, it went down to 2387,1223 by Mine#5001 at 2462,1240 and was lost, and with it #10000, the cage and the
                // pair, nec/c66_full)
                for (s32 tries = 0; tries < 3 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 && mEscapeY > by; tries++)
                {
                    bool nearMine = false;
                    for (const Entity& e : world.mEntities)
                    {
                        nearMine = nearMine || (e.mKind == EntityKind::eMine && !e.mGone && e.mHalf == flown.mHalf && std::abs(e.CentreX() - mEscapeX) <= 130 && e.mY2 >= mEscapeY && e.mY2 - mEscapeY < 45);
                    }
                    if (!nearMine)
                    {
                        break;
                    }
                    mEscapes++;
                    mEscapeX = bx + kWays[mEscapes % 4][0] * way;
                    mEscapeY = by + kWays[mEscapes % 4][1];
                }
                mEscapes++;
                mEscape = 40;
                mUnstick = 0;
                bot.Log("held there a third time: off to " + std::to_string(mEscapeX) + "," + std::to_string(mEscapeY) + " and on from there");
                return steerTo(mEscapeX, mEscapeY);
            }
        }
        if (mUnstick > 0 && !last)
        {
            mUnstick--;
            return steerTo(std::abs(tx - bx) > 20 ? tx : bx + (shot.mFaceLeft ? -40 : 40), by);
        }
        if (last)
        {
            // (on the run in never a press the other way than it is to face: that turns it round)
            return steerTo(tx, ty, shot.mFaceLeft ? Btn::eRight : Btn::eLeft);
        }
        return steerTo(tx, ty);
    }
    // Where it waits: facing the Slig, until nothing sees it where it throws from and the grenade would come
    // down where the Slig will be
    if (std::abs(shot.mWaitX - bx) > 6 || std::abs(shot.mWaitY - by) > 6)
    {
        mState = 0;
        mLegFrames = 1;
        return steerTo(shot.mWaitX, shot.mWaitY);
    }
    if (flown.mFacingLeft != shot.mFaceLeft)
    {
        // (it turns by flying that way: out and in again)
        mState = 0;
        mLegFrames = 1;
        return TaskStep::Do(Prim::Wait(1));
    }
    // (and an orb, which there is no Slig for: target is null. The Barracks' path 14, the dash to the orb of 1275 put
    // it back to state 0, and it came here.)
    if (lever || lock || orb)
    {
        mNearer = 0;
        mState = 3;
        mSince = 0;
        return steerTo(shot.mX, shot.mY);
    }
    // (the frames it takes from here to there are a few more for the Slig to walk in)
    const s32 rise = std::abs(shot.mY - shot.mWaitY) / 4 + (shot.mY != shot.mWaitY ? 4 : 0);
    s32 sligX = target->mX;
    if (live)
    {
        sligX = live->mX + (mHasLastSlig ? (live->mX - mLastSligX) * (fuse + rise) : 0);
        mLastSligX = live->mX;
        mHasLastSlig = true;
    }
    // (not for its back: it is on the Slig's level for the few frames it takes to go up, throw and come down
    // again, which is less than a Slig takes to turn and shoot. Measured in the Barracks' path 1: thrown at
    // once it was not shot at, waiting for a back it never got one long enough.)
    // (from nearer the Slig if it stands further on than the grenade comes down)
    const s32 further = shot.mFaceLeft ? shot.mLandX - sligX : sligX - shot.mLandX;
    mNearer = std::max(0, std::min(shot.mNearer, further));
    const s32 lands = shot.mLandX + (shot.mFaceLeft ? -mNearer : mNearer);
    if (++mSince < 600 && std::abs(sligX - lands) > kFlierBlast)
    {
        return steerTo(shot.mWaitX, shot.mWaitY);
    }
    mState = 3;
    mSince = 0;
    return steerTo(shot.mX + (shot.mFaceLeft ? -mNearer : mNearer), shot.mY);
}

} // namespace Bot
