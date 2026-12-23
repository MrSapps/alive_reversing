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

// AE, saving them: the orb is blown up by the flying Slig's grenade, from beside it and over it, never from under it.
std::optional<TaskStep> FlierBombTask::BlowUpTheOrbWithAGrenadeInAE(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    if (orb && bot.IsAe() && bot.SavesMudokons() && !mOrbGrenadeGaveUp)
    {
        // (AE, saving them: the orb is blown up by the flying Slig's grenade, which explodes on what it touches (orbs can explode);
        // a chant makes no blast, only Abe's own chant zaps. From beside it and over it, never from under it, the Barracks' path 14:
        // chanted from 1274,1390 under the orb at 1275,1360 it was left standing, from one pixel off it was not.)
        if (!mOrbThrowSet)
        {
            mOrbThrowSet = true;
            mOrbThrowFound = false;
            const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
            // (saving them: the side of the orb with no other flying Slig of the half within 250 of the place, else his own side.
            // nec/f_m11: it chose the foe's side, and the foe hung there)
            s32 firstSide = bx < orb->mX1 ? -1 : 1;
            if (bot.SavesMudokons())
            {
                const auto foeNear = [&](s32 side)
                {
                    for (const FlierAt& f : world.mFliers)
                    {
                        if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) &&
                            std::abs(f.mX - (orb->mX1 + side * 60)) <= 250 && std::abs(f.mY - (orb->mY1 - 40)) <= 250)
                        {
                            return true;
                        }
                    }
                    return false;
                };
                if (foeNear(firstSide) && !foeNear(-firstSide))
                {
                    firstSide = -firstSide;
                }
            }
            mOrbThrowFound = FlierFlight::OrbThrowPlace(orb->mX1, orb->mY1, firstSide,
                                                        [&](s32 tx, s32 ty) {
                                                            std::vector<std::pair<s32, s32>> corners;
                                                            return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesNow, corners, &bot.GetWorld());
                                                        },
                                                        mOrbThrowX, mOrbThrowY, mOrbThrowLeft);
        }
        if (mOrbThrowFound)
        {
            const s32 nowFrame = static_cast<s32>(bot.Abe().mFrame);
            if (mOrbThrownAt > nowFrame)
            {
                mOrbThrownAt = -1000;
            }
            if (mOrbThrows > 0 && nowFrame - mOrbThrownAt < 60)
            {
                return SteerTo(fly, mOrbThrowX, mOrbThrowY, mOrbThrowLeft ? Btn::eRight : Btn::eLeft);
            }
            if (mOrbThrows >= 4)
            {
                mOrbGrenadeGaveUp = true;
                bot.Log("SecurityOrb#" + std::to_string(mOrb) + " is still there after 4 grenades");
                return TaskStep::Do(Prim::Wait(1));
            }
            const bool left = orb->mX1 < bx;
            const bool slow = std::abs(flown.mVelX100) <= 60 && std::abs(flown.mVelY100) <= 60;
            const bool there = slow && flown.mMotion == 0 && flown.mCanThrow && FlierFlight::GrenadeMeets(bx, by, left, 25, orb->mX1, orb->mY1, 8);
            mOrbFacing = there && flown.mFacingLeft == left ? mOrbFacing + 1 : 0;
            if (there && mOrbFacing >= 3)
            {
                bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": a grenade at SecurityOrb#" + std::to_string(mOrb));
                mOrbThrows++;
                mOrbThrownAt = nowFrame;
                mOrbGrenaded = true;
                mOrbFacing = 0;
                return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
            }
            if (there && flown.mFacingLeft != left)
            {
                return TaskStep::Do(Prim::Wait(1, left ? Btn::eLeft : Btn::eRight));
            }
            if (there)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return SteerTo(fly, mOrbThrowX, mOrbThrowY, mOrbThrowLeft ? Btn::eRight : Btn::eLeft);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
