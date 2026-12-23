#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// Zulag 2: Lever#2002 is pulled, on to the lever after.
std::optional<TaskStep> FlierBombTask::GoOnFromLever2002ToTheLeverAfterInZulagTwo(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const FlownAt& flown = *fly.mFlown;

    if (mSecondFirst && mLever == 2002 && flown.mLive && mPhase != 3)
    {
        mSecondFirst = false;
        mLever = mLeverAfter;
        mLeverKnown = false;
        mShot = 0;
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        mWay.clear();
        mCorner = 0;
        bot.Log("Lever#2002 is pulled: on to Lever#" + std::to_string(mLever));
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// Zulag 2: the mines are got, on to the lever (and Lever#2002 on the way).
std::optional<TaskStep> FlierBombTask::GoOnFromTheMinesToTheLeverInZulagTwo(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;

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
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        mWay.clear();
        mCorner = 0;
        bot.Log("the mines are got: on to Lever#" + std::to_string(mLever));
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// A pen's lever is pulled: its Mudokon is waited for to drop before the flying Slig is burst.
std::optional<TaskStep> FlierBombTask::WaitForAPensMudokonToDropOnceItsLeverIsPulled(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& lever = fly.mLever;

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
    return std::nullopt;
}

// Zulag 2: #2005's lever pulled, on to Lever#2002 before it is burst.
std::optional<TaskStep> FlierBombTask::GoOnToLever2002BeforeItIsBurstInZulagTwo(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;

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
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            mWay.clear();
            mCorner = 0;
            bot.Log("the lever is pulled: on to Lever#2002 with the flying Slig before it is burst");
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

// Zulag 2: Lever#2002 pulled, on to the Sligs over the portal for the pair.
std::optional<TaskStep> FlierBombTask::GoOnToTheSligsOverThePortalAfterLever2002InZulagTwo(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;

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
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        mWay.clear();
        mCorner = 0;
        bot.Log("Lever#2002 is pulled: on to the Sligs with the flying Slig before it is burst");
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// Saving them: kept only when the plan's very next step is its own; otherwise the flight is done.
std::optional<TaskStep> FlierBombTask::FinishWhenThePlansNextStepIsItsOwn(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const Entity*& lever = fly.mLever;
    const Entity*& lock = fly.mLock;

    // (saving them: kept only when the plan's very next step is its own. With steps of Abe's between, he stood in his trance
    // at 1137,980 (the Barracks' path 7, lock #9002, then wheel #9000, then the Sligs) and "walk from 1137,980 stuck". Burst,
    // the spawner goes off and the replan pulls its lever again if a flying Slig is still wanted.)
    const std::string spawnerName = "FlierSpawner#" + std::to_string(mSpawner) + " ";
    if (mPhase != 3 && (bot.SavesMudokons() ? bot.PlanNext(spawnerName) : bot.PlanLater(spawnerName)))
    {
        bot.Log(std::string(mOrb ? "the orb is gone" : lock ? "the lock is open" : lever ? "the lever is pulled" : "no Slig left for it") + ": the flying Slig is kept for what the plan has for it next");
        return TaskStep::Done();
    }
    return std::nullopt;
}

// After a grenade at the orb the chant is held a while for the other flying Slig about; then the flying Slig is burst
// by the chant.
std::optional<TaskStep> FlierBombTask::HoldTheChantForTheOtherFlyingSligThenBurstByIt(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& lock = fly.mLock;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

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
    return std::nullopt;
}

} // namespace BotAe
