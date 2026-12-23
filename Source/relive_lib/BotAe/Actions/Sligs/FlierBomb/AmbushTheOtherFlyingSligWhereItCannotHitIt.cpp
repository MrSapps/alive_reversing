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

// Where it waits for the other without being hit: a place it cannot hit from, out of its fire.
std::optional<TaskStep> FlierBombTask::AmbushTheOtherFlyingSligWhereItCannotHitIt(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& spawner = fly.mSpawner;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const FlierAt*& foe = fly.mFoe;
    const bool& cagePatrolFoe = fly.mCagePatrolFoe;

    // (thrown at from 80 too: it hangs still at 2493,311 and no place 100 off and more is to be flown to under the roof
    // there; from 2576,302 the grenade comes down on it, and at 100 was never thrown, z2/runs/d57_s1)
    // (AE, saving them, the Brewery: from 76 too, waited for at its height as it comes: from no nearer than 100 it was never
    // thrown at, came on to 77 and got this one, Zulag 9's path 9 (#1001's, the one of 1193,712), nec/f_m6. Not Zulag 2: from
    // 79 at the one of 2384,1126 #7002's was lost all the same, and its spawner left off, nec/f_m7)
    // (AE, saving them: one that faces him on his screen is after him whether it moves this frame or not. Never in its line of
    // fire; got from where it comes to rest, 92..100 in front of it and a little over its level, his grenade meeting it in
    // 11..15 frames with its burst 62 or more off him. Zulag 2: waited for at its level it hit him at 80 off, brtw_s1.)
    if (bot.SavesMudokons() && FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0) && !cagePatrolFoe && foe->mFacingLeft == (bx < foe->mX))
    {
        const std::vector<NavLine> gatesAmbush = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
        const auto reachableAmbush = [&](s32 tx, s32 ty)
        {
            std::vector<std::pair<s32, s32>> cornersAmbush;
            return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesAmbush, cornersAmbush, &bot.GetWorld());
        };
        const std::vector<NavLine> trackAmbush = FlierFlight::FoeTrack(nav.Input().mLines, foe->mX, foe->mY);
        const std::vector<std::pair<s32, s32>>& lostAtsAmbush = bot.FlierLostAts();
        const auto safeAmbush = [&](s32 tx, s32 ty)
        {
            return !FlierFlight::FoeCanHit(trackAmbush, tx, ty) && !Bot::PlaceWasLost(lostAtsAmbush, tx, ty);
        };
        const s32 restX = FlierFlight::FoeRestX(foe->mX, foe->mVelX);
        s32 ax = 0;
        s32 ay = 0;
        const bool leftToFoe = foe->mX < bx;
        // (and when no place out of its fire is to be had, and the lever gives another flying Slig, ours is spent on it: the nearest
        // place that meets it, in its fire or not, then thrown from. A foe killed is a foe killed for good, and the lever brings the next.)
        const bool fromSpawner = spawner && spawner->mKind == EntityKind::eFlierSpawner;
        if (FlierFlight::FoeAmbushPlace(restX, foe->mY, foe->mFacingLeft, reachableAmbush, ax, ay, safeAmbush) ||
            (Bot::FlierMaySpend(fromSpawner, true) && FlierFlight::FoeAmbushPlace(restX, foe->mY, foe->mFacingLeft, reachableAmbush, ax, ay)))
        {
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            if (std::abs(ax - bx) + std::abs(ay - by) > 12)
            {
                std::vector<std::pair<s32, s32>> corners;
                Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, ax, ay, &gatesAmbush, corners, &bot.GetWorld());
                if (mFoeSaid != 7)
                {
                    mFoeSaid = 7;
                    bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing him: to meet it at " + std::to_string(ax) + "," + std::to_string(ay) + " from " + std::to_string(bx) + "," + std::to_string(by));
                }
                return corners.empty() ? SteerTo(fly, ax, ay) : SteerTo(fly, corners[0].first, corners[0].second);
            }
            // (there: turned to it as soon as still, and thrown when it is at rest or about to be, at all three speeds)
            if (still && flown.mMotion == 0 && flown.mFacingLeft != leftToFoe)
            {
                return TaskStep::Do(Prim::Wait(1, leftToFoe ? Btn::eLeft : Btn::eRight));
            }
            bool meets = flown.mCanThrow && flown.mFacingLeft == leftToFoe && std::abs(foe->mVelX) < 4 * 256;
            s32 meetFrames = 0;
            for (const s32 speed : {500, 570, 640})
            {
                s32 frames = 0;
                s32 burstOff = 0;
                meets = meets && FlierFlight::GrenadeMeetsBox(bx, by, flown.mFacingLeft, speed, restX, foe->mY, frames, burstOff) && burstOff >= FlierFlight::kBurstLeast;
                meetFrames = std::max(meetFrames, frames);
            }
            if (meets)
            {
                mFoeThrown++;
                mFoeWatchEntity = foe->mEntity;
                mFoeWatchX = foe->mX;
                mFoeWatchY = foe->mY;
                mFoeWatchAt = static_cast<s32>(bot.Abe().mFrame);
                mFoeSaid = 3;
                mFoeThrowAt = static_cast<s32>(bot.Abe().mFrame);
                mFoeThrowX = bx;
                mFoeThrowY = by;
                bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing him: a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " to meet it in " + std::to_string(meetFrames) + " frames");
                return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
            }
            return SteerTo(fly, ax, ay);
        }
        if (FlierFlight::InFoeFire(foe->mX, foe->mY, foe->mFacingLeft, bx, by) || !safeAmbush(bx, by))
        {
            // (out of its fire by the shortest way: the nearest place round it that is reachable and not in it)
            s32 bestCost = -1;
            s32 ox = bx;
            s32 oy = by;
            for (s32 dx = -200; dx <= 200; dx += 20)
            {
                for (s32 dy = -80; dy <= 120; dy += 20)
                {
                    const s32 cx = bx + dx;
                    const s32 cy = by + dy;
                    const s32 cost = std::abs(dx) + std::abs(dy);
                    if ((bestCost < 0 || cost < bestCost) && !FlierFlight::InFoeFire(foe->mX, foe->mY, foe->mFacingLeft, cx, cy) && safeAmbush(cx, cy) && reachableAmbush(cx, cy))
                    {
                        bestCost = cost;
                        ox = cx;
                        oy = cy;
                    }
                }
            }
            if (bestCost > 0)
            {
                std::vector<std::pair<s32, s32>> corners;
                Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, ox, oy, &gatesAmbush, corners, &bot.GetWorld());
                if (mFoeSaid != 8)
                {
                    mFoeSaid = 8;
                    bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing him: out of its fire at " + std::to_string(bx) + "," + std::to_string(by) + ", to " + std::to_string(ox) + "," + std::to_string(oy));
                }
                return corners.empty() ? SteerTo(fly, ox, oy) : SteerTo(fly, corners[0].first, corners[0].second);
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
