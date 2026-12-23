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

// Where it will be on its round: waited for where it never sees him, thrown at when it passes under the grenade.
std::optional<TaskStep> FlierBombTask::WaitForTheRoundAndThrowAtIt(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& nowFrame = fly.mNowFrame;
    const std::function<s32(s32, s32)>& camOf = fly.mCamOf;
    bool& zNearHere = fly.mZNearHere;
    const std::vector<NavLine>& allLines = fly.mAllLines;
    std::vector<std::pair<s32, s32>>& muds = fly.mMuds;
    const FlierAt*& round = fly.mRound;
    const std::function<bool(s32, s32)>& reachableRound = fly.mReachableRound;
    const std::function<TaskStep(s32, s32)>& flyTo = fly.mFlyTo;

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
    return std::nullopt;
}

} // namespace BotAe
