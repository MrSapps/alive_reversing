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

// Held at the same place a third time: off another way for a bit.
std::optional<TaskStep> FlierBombTask::TurnBackOnceHeldAtTheSamePlaceAThirdTime(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const Domain::FlierTarget*& target = fly.mTarget;
    const FlierFlight::Shot& shot = *fly.mShot;
    bool& zWatched = fly.mZWatched;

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
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            mHeldTimes = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        return SteerTo(fly, mEscapeX, mEscapeY);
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
                mState = FlierStage::eFindTheWay;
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
            return SteerTo(fly, mEscapeX, mEscapeY);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
