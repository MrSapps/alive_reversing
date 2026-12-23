#include "Flying.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../FartFlight.hpp"
#include "../../TaskBase.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotAe {

// (AE, saving them: another flying Slig that hangs still, facing him or not, is thrown at from beside it and not waited for
// to turn or to come, nor passed: Barracks' path 14, the one over the orb hung for 13,700 frames with him backing off to
// where he was; Brewery's Zulag 2, passed after ten seconds it was lost 20 frames on. nec/f_m11)
bool FlierBombTask::FoeHangStep(Flying& fly, const FlierAt& f, TaskStep& out)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32 bx = fly.mBx;
    const s32 by = fly.mBy;
    const Entity* const lever = fly.mLever;
    const bool still = fly.mStill;
    if (!bot.SavesMudokons())
    {
        return false;
    }
    // (a place over its stand-off, once found, is kept to while it is about: it moves to its stand-off and the hang count restarts)
    const bool overOn = mFoeHangOver && mFoeHangFound && mFoeHangSet;
    if (!overOn)
    {
        if (std::abs(f.mX - mFoeHungX) <= 12 && std::abs(f.mY - mFoeHungY) <= 12)
        {
            mFoeHung++;
        }
        else
        {
            mFoeHung = 0;
            mFoeHungX = f.mX;
            mFoeHungY = f.mY;
            mFoeHangSet = false;
        }
    }
    if ((!overOn && !FoeHangs(mFoeHung)) || mFoeSitThrows >= 4)
    {
        return false;
    }
    if (!mFoeHangSet)
    {
        mFoeHangSet = true;
        const std::vector<NavLine> gatesHang = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
        const std::vector<NavLine> trackHang = FlierFlight::FoeTrack(nav.Input().mLines, f.mX, f.mY);
        const std::vector<std::pair<s32, s32>>& lostAtsHang = bot.FlierLostAts();
        const bool fireRules = FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0);
        const auto safeHang = [&](s32 tx, s32 ty)
        {
            return !fireRules || (!FlierFlight::FoeCanHit(trackHang, tx, ty) && !Bot::PlaceWasLost(lostAtsHang, tx, ty));
        };
        const auto reachableHang = [&](s32 tx, s32 ty)
        {
            std::vector<std::pair<s32, s32>> cornersHang;
            return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesHang, cornersHang, &bot.GetWorld());
        };
        // (behind it first: in front of it is its line of fire)
        const s32 behind = f.mFacingLeft ? 1 : -1;
        // (AE, saving them: first from over its stand-off, where it comes to by itself and its grenades go under him: a place
        // out of its reach to wait at, and the throw at it when it is there. Zulag 2's Lever#13000, nec/f_pm7)
        mFoeHangOver = fireRules && FlierFlight::FoeOverPlace(trackHang, reachableHang, mFoeHangPlaceX, mFoeHangPlaceY, mFoeOverSX, mFoeOverSY, [&](s32 tx, s32 ty)
                                                              { return Bot::PlaceWasLost(lostAtsHang, tx, ty); });
        mFoeHangFound = mFoeHangOver ||
                        FlierFlight::FoeThrowPlace(f.mX, f.mY, f.mFacingLeft, behind, 80, reachableHang, mFoeHangPlaceX, mFoeHangPlaceY, safeHang) ||
                        FlierFlight::FoeThrowPlace(f.mX, f.mY, f.mFacingLeft, -behind, 80, reachableHang, mFoeHangPlaceX, mFoeHangPlaceY, safeHang);
    }
    if (!mFoeHangFound)
    {
        // (no place to throw at it from that it can not hit: on to the lever at once, as for one past it going away, and not
        // waited for in its stand-off. Zulag 2: all eight tries at #13000's hung at 2279 and flew into the band, brtw f1b)
        if (lever && !mLeverDash)
        {
            mLeverDash = true;
            mDashHang = true;
            mDashHangFrames = 0;
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            bot.Log("another flying Slig at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + " hangs and no place to throw from is out of its reach: to the lever at once");
        }
        return false;
    }
    const s32 px = mFoeHangPlaceX;
    const s32 py = mFoeHangPlaceY;
    const bool leftToIt = (mFoeHangOver ? mFoeOverSX : f.mX) < px;
    if (std::abs(px - bx) + std::abs(py - by) > 12)
    {
        if (mFoeSaid != 6)
        {
            mFoeSaid = 6;
            bot.Log("another flying Slig at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + " hangs there: to " + std::to_string(px) + "," + std::to_string(py) + " for a grenade");
        }
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        std::vector<std::pair<s32, s32>> corners;
        const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
        if (Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, px, py, &gatesNow, corners, &bot.GetWorld()) && !corners.empty())
        {
            out = SteerTo(fly, corners[0].first, corners[0].second);
        }
        else
        {
            out = SteerTo(fly, px, py);
        }
        return true;
    }
    mState = FlierStage::eFindTheWay;
    mLegFrames = 0;
    if (still && flown.mMotion == 0 && flown.mFacingLeft != leftToIt)
    {
        out = TaskStep::Do(Prim::Wait(1, leftToIt ? Btn::eLeft : Btn::eRight));
        return true;
    }
    const s32 nowHang = static_cast<s32>(bot.Abe().mFrame);
    // (from over its stand-off: not before it is at it, and at rest)
    const bool foeAtStandOff = !mFoeHangOver || (std::abs(f.mX - mFoeOverSX) <= 8 && std::abs(f.mY - (mFoeOverSY + FlierFlight::kBody)) <= 8 && std::abs(f.mVelX) < 256);
    if (still && flown.mMotion == 0 && flown.mCanThrow && flown.mFacingLeft == leftToIt && foeAtStandOff && nowHang - mFoeThrowAt >= kFoeGrenadeFrames)
    {
        mFoeSitThrows++;
        mFoeThrown++;
        mFoeWatchEntity = f.mEntity;
        mFoeWatchX = f.mX;
        mFoeWatchY = f.mY;
        mFoeWatchAt = static_cast<s32>(bot.Abe().mFrame);
        mFoeSaid = 3;
        mFoeThrowAt = nowHang;
        mFoeThrowX = bx;
        mFoeThrowY = by;
        bot.Log("another flying Slig at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + " hangs there: a grenade from " + std::to_string(bx) + "," + std::to_string(by));
        out = TaskStep::Do(Prim::Wait(1, Btn::eThrow));
        return true;
    }
    out = SteerTo(fly, px, py);
    return true;
}

} // namespace BotAe
