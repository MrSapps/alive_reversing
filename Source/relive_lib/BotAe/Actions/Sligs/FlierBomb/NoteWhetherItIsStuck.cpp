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

// Not moving: counted, and told when it is stuck.
std::optional<TaskStep> FlierBombTask::NoteWhetherItIsStuck(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierFlight::Shot& shot = *fly.mShot;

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
            return SteerTo(fly, mEscapeX, mEscapeY);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
