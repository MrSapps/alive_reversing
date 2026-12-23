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

// The target of the lock, lever or orb pull; otherwise the nearest Slig still to get.
std::optional<TaskStep> FlierBombTask::ChooseWhatToFlyTo(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& spawner = fly.mSpawner;
    std::vector<Domain::FlierTarget>& targets = fly.mTargets;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const Entity*& lock = fly.mLock;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    fly.mTarget = nullptr;
    const Domain::FlierTarget*& target = fly.mTarget;
    for (const Domain::FlierTarget& t : targets)
    {
        if (t.mSlig == mTarget && !lock && !lever && !orb)
        {
            target = &t;
        }
    }
    // A lever is pulled like a grenade is thrown: flown to a place by it, facing it, and action there. From its
    // left first, then from its right (FlierFlight::LeverPull).
    FlierFlight::Shot& pull = fly.mPull;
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
            mState = FlierStage::eFindTheWay;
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
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        mHasLastSlig = false;
    }
    return std::nullopt;
}

} // namespace BotAe
