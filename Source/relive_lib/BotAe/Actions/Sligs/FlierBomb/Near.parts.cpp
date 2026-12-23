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

// Where it is going; whether it is covered where it is.
std::optional<TaskStep> FlierBombTask::FindWhereItIsGoingAndWhetherItIsCovered(Flying& fly)
{
    const NavGraph& nav = *fly.mNav;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierFlight::Shot& shot = *fly.mShot;

    fly.mGoalX = shot.mWaitX;
    fly.mGoalY = shot.mWaitY;
    // (arrived at a stop: his whole box in a cover of its cell, as the stops are made; the measured box of one animation frame may be
    // wider than the box a stop is made for)
    fly.mHereStop = false;
    bool& hereStop = fly.mHereStop;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        hereStop = hereStop || (f.mKind == FeatureKind::eZCover && FlierFlight::ZStopOkCell(FlierFlight::CoverBox{f.mX1, f.mY1, f.mX2, f.mY2}, bx, by, nav.Input().mCamW, nav.Input().mCamH));
    }
    fly.mHereCovered = Covered(fly, bx, by) || hereStop;
    return std::nullopt;
}

// A look over the edge of the next screen: until its Slig is in the world, then back to the stop.
std::optional<TaskStep> FlierBombTask::LookOverTheEdgeOfTheNextScreen(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    // a look over the edge of the next screen: until its Slig is in the world, then back to the stop
    if (mCrossLooking)
    {
        mCrossLookFrames++;
        if (!UnseenCamOf(fly, mCrossLookCam) || mCrossLookFrames > 25)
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
            return SteerTo(fly, mCrossLookX, mCrossLookY);
        }
    }
    return std::nullopt;
}

// The first point of the way is reached: the next.
std::optional<TaskStep> FlierBombTask::TakeTheFirstPointOfTheWayWhenItIsReached(Flying& fly)
{
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    if (!mCrossRoute.empty() && std::abs(mCrossRoute.front().first - bx) <= 12 && std::abs(mCrossRoute.front().second - by) <= 12)
    {
        mCrossRoute.erase(mCrossRoute.begin());
    }
    return std::nullopt;
}

} // namespace BotAe
