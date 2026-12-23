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

// On a leg of the way through the air: steered along it, held where the Sligs would see it.
std::optional<TaskStep> FlierBombTask::FlyTheLegOfTheWayThroughTheAir(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& tx = fly.mTx;
    const s32& ty = fly.mTy;
    const s32& goalX = fly.mGoalX;
    const s32& goalY = fly.mGoalY;
    const bool& hereCovered = fly.mHereCovered;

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
                return SteerTo(fly, bx, by);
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
            return mCrossCorners.empty() ? SteerTo(fly, mCrossX, mCrossY) : SteerTo(fly, mCrossCorners.front().first, mCrossCorners.front().second);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
