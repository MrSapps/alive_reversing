#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
#include "../../Use/Use.hpp"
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

#include "Going.hpp"

namespace Bot {

// Another Slig on its floor shoots it on sight, and the naked ones crawl to a locker for a gun: those first, before
// the way to the lock.
std::optional<TaskStep> SligLockTask::ShootTheSligsThatWouldShootItOnItsFloor(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = going.mMe;
    const bool& open = going.mOpen;

    // Another Slig on its floor shoots it on sight: that one first, before the way to the lock and before it
    // is burst (the walkthrough of the Barracks' Slig bunks: "talk to the Slig Lock, then shoot the other
    // Sligs"). And the naked ones that crawl along its floor to a locker for a gun: shot before they get there.
    {
        // (nothing shut between them: a slam door stops the shot)
        const auto clear = [&](s32 x)
        {
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == me->mHalf && f.mX2 >= std::min(x, me->mX) && f.mX1 <= std::max(x, me->mX) && f.mY1 <= me->mY && f.mY2 >= me->mY - 40 &&
                    f.mSwitch > 1 && (world.Switch(f.mSwitch) != 0) != f.mStartClosed)
                {
                    return false;
                }
            }
            return true;
        };
        s32 targetX = 0;
        bool target = false;
        // (from as far as it would shoot from: measured there, one that had just come by its gun at 1087 shot
        // the one he had at 889 five frames after it stood)
        if (mShot < 1500 && ClearSligTask::Target(world, *me, nullptr, targetX, !mSpareSlogs) && std::abs(targetX - me->mX) <= 380 && clear(targetX))
        {
            target = true;
        }
        for (const RockAt& crawler : world.mCrawlers)
        {
            if (!target && mShot < 1500 && crawler.mHalf == me->mHalf && std::abs(crawler.mY - me->mY) <= 20 && std::abs(crawler.mX - me->mX) <= 300 && std::abs(crawler.mX - me->mX) >= 30 && clear(crawler.mX))
            {
                target = true;
                targetX = crawler.mX;
            }
        }
        if (target)
        {
            mShot += 2;
            const bool left = targetX < me->mX;
            // (AE, saving them, the Brewery's Zulag 10: not with a Mudokon to be saved in the way of the shot: "look out" to it,
            // and it ducks under it (Mudokon's Brain_1_Chisle); one that won't is not shot through. The top floor's Slig, gone
            // after with #7001 and #8001 at their work between them: "be sure to yell 'Look out!' if he's around Mudokons
            // when you shoot him".)
            if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 10 && me->mFacingLeft == left && !ClearSligTask::LevelShotClear(world, *me, targetX, 0))
            {
                if (mLookOutWait > 0)
                {
                    mLookOutWait -= 2;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (mLookOuts < 4 && me->mMotion == 0)
                {
                    mLookOuts++;
                    mLookOutWait = 50;
                    bot.Log("the Slig says \"look out\" to the Mudokons in the way of its shot at " + std::to_string(targetX));
                    return TaskStep::Do(Prim::Wait(2, Btn::eSpeak7));
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            mLookOuts = 0;
            return TaskStep::Do(Prim::Wait(2, me->mFacingLeft == left ? static_cast<u32>(Btn::eThrow) : static_cast<u32>(left ? Btn::eLeft : Btn::eRight)));
        }
        // The lock open: before it is burst, after the naked ones of its floor that are further off (they are on
        // their way to the locker, and he has to come along this floor after)
        for (const RockAt& crawler : world.mCrawlers)
        {
            if (open && mShot < 1500 && crawler.mHalf == me->mHalf && std::abs(crawler.mY - me->mY) <= 20 && std::abs(crawler.mX - me->mX) > 300 && std::abs(crawler.mX - me->mX) <= 700 && clear(crawler.mX))
            {
                mShot += 2;
                return TaskStep::Do(Prim::Wait(2, crawler.mX < me->mX ? Btn::eLeft : Btn::eRight));
            }
        }
    }
    return std::nullopt;
}

} // namespace Bot
