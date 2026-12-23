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

// Where the flying Slig is going, across, and the screen it is on.
std::optional<TaskStep> FlierBombTask::FindWhereItIsGoingAndWhichScreen(Flying& fly)
{
    const NavGraph& nav = *fly.mNav;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const Entity*& lock = fly.mLock;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    fly.mGoalX = orb ? orb->mX1 : lock ? lock->CentreX() : lever->CentreX();
    fly.mMyCam = nav.CameraOf(bx, by - 20);
    return std::nullopt;
}

// Another flying Slig on another screen whose track crosses the way: the one to ambush.
std::optional<TaskStep> FlierBombTask::FindTheOtherFlyingSligThatCouldBeAmbushed(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& goalX = fly.mGoalX;
    const s32& myCam = fly.mMyCam;

    fly.mPrey = nullptr;
    const FlierAt*& prey = fly.mPrey;
    fly.mPreyKey = {};
    std::array<s32, 4>& preyKey = fly.mPreyKey;
    std::vector<NavLine>& preyTrack = fly.mPreyTrack;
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
        const bool waitedFor = (mAmbush == 1 || mAmbush == 2) && SameTrack(key, mAmbushKey);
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
            done = done || SameTrack(key, was);
        }
        if (!done && (!prey || std::abs(f.mX - bx) < std::abs(prey->mX - bx)))
        {
            prey = &f;
            preyKey = key;
            preyTrack = lines;
        }
    }
    return std::nullopt;
}

// The ambush is done: back the way it came.
std::optional<TaskStep> FlierBombTask::GoBackFromTheAmbush(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    // (done with: back to where it left its way for this, and on from there. From where it waited the way on
    // had it pushing at a line by the other's nest for a thousand frames.)
    if (mAmbush == 3)
    {
        if (++mAmbushFrames > 300 || (std::abs(mAmbushFromX - bx) <= 6 && std::abs(mAmbushFromY - by) <= 6))
        {
            mAmbush = 0;
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
        }
        else
        {
            std::vector<std::pair<s32, s32>> corners;
            const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
            Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, mAmbushFromX, mAmbushFromY, &gatesNow, corners, &bot.GetWorld());
            return corners.empty() ? SteerTo(fly, mAmbushFromX, mAmbushFromY) : SteerTo(fly, corners[0].first, corners[0].second);
        }
    }
    return std::nullopt;
}

// The prey is gone or moved to another track: the ambush is let go.
std::optional<TaskStep> FlierBombTask::LetTheAmbushGoWhenThePreyIsGone(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const FlierAt*& prey = fly.mPrey;
    std::array<s32, 4>& preyKey = fly.mPreyKey;

    if ((mAmbush == 1 || mAmbush == 2) && (!prey || !SameTrack(preyKey, mAmbushKey)))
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
    return std::nullopt;
}

// Waiting for the prey where it will pass, and a grenade at it when it is in the way.
std::optional<TaskStep> FlierBombTask::WaitForThePreyAndThrowAtIt(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const FlierAt*& prey = fly.mPrey;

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
            return corners.empty() ? SteerTo(fly, mAmbushX, mAmbushY) : SteerTo(fly, corners[0].first, corners[0].second);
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
                if (ClearTo(fly, bx, by, left, t, gx, gy) && std::abs(gx - fx) <= 14 && gy >= fy - 22 && gy <= fy + 8 && std::abs(gx - bx) >= 65)
                {
                    mAmbush = 2;
                    bot.Log("the other flying Slig at " + std::to_string(prey->mX) + "," + std::to_string(prey->mY) + ": a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " to meet it in " + std::to_string(t) + " frames");
                    return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
                }
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
