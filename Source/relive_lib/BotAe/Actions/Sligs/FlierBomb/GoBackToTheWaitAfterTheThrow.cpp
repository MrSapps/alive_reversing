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

// Thrown: back to where it waited until it has gone off, then whether the Slig is still there.
std::optional<TaskStep> FlierBombTask::GoBackToTheWaitAfterTheThrow(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const Domain::FlierTarget*& target = fly.mTarget;
    const SligAt*& live = fly.mLive;
    const FlierFlight::Shot& shot = *fly.mShot;
    const s32& fuse = fly.mFuse;

    if (mState == FlierStage::eBackToTheWait)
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
                mState = FlierStage::eFindTheWay;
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
            mState = FlierStage::eFindTheWay;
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
                return SteerTo(fly, shot.mWaitX, shot.mWaitY - Domain::kRiseOverBlast);
            }
            const s32 camW = nav.Input().mCamW;
            const s32 room = shot.mFaceLeft ? camW - 20 - shot.mWaitX % camW : shot.mWaitX % camW - 20;
            back = std::max(0, std::min(back, room));
        }
        return SteerTo(fly, shot.mWaitX + (shot.mFaceLeft ? back : -back), shot.mWaitY);
    }
    return std::nullopt;
}

} // namespace BotAe
