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

// The Barracks: burst by a security orb on the screen of a bird portal it can get to.
std::optional<TaskStep> FlierBombTask::GoOnToASecurityOrbByABirdPortalInTheBarracks(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& lock = fly.mLock;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    // (AE, saving them, the Barracks: burst by a security orb on the screen of a bird portal it can get to rather
    // than where it is, which the Domain plans as a step of its own (Domain::Builder::Fliers) but the plan of the
    // moment may not have. The Barracks' path 14: let out for the door's switch 218, it pulled the lever of 214 and
    // was burst there, and the orb #5001 over portal #5002 was left with no flying Slig to be had again.)
    if (mPhase != 3 && !mOrb && bot.IsAe() && bot.SavesMudokons() && world.mBarracks)
    {
        const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
        for (const Entity& e : world.mEntities)
        {
            if (mOrb || e.mKind != EntityKind::eSecurityOrb || e.mGone || e.mHalf != flown.mHalf)
            {
                continue;
            }
            bool portal = false;
            for (const Entity& p : world.mEntities)
            {
                portal = portal || (p.mKind == EntityKind::eBirdPortal && !p.mGone && p.mRescuePortal && p.mHalf == e.mHalf && nav.CameraOf(p.CentreX(), p.mY2 - 5) == nav.CameraOf(e.mX1, e.mY1));
            }
            // (or one on the screen of a Slig its grenades were given up on: with the orb gone, Abe takes that one over
            // from under its floor. The Barracks' path 7: Slig#5005 walks 787..837 on floor 620 under the orb of
            // 933,704, the way to Suite B is past it, and he died twelve times jumping by it.)
            bool given = false;
            for (const SligAt& s : mGivenUp.empty() ? std::vector<SligAt>{} : world.mSligs)
            {
                given = given || (!s.mPossessed && s.mHalf == e.mHalf && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(e.mX1, e.mY1));
            }
            portal = portal || given;
            std::vector<std::pair<s32, s32>> corners;
            // (from a little way out too, where it hangs tucked in under a ledge's end: the legs to it are found so)
            bool reach = portal && Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld());
            for (s32 dy = 15; given && !reach && dy <= 30; dy += 15)
            {
                reach = Domain::FlierWay(nav.Input(), flown.mHalf, bx, by + dy, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld()) ||
                        Domain::FlierWay(nav.Input(), flown.mHalf, bx + dy, by, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld()) ||
                        Domain::FlierWay(nav.Input(), flown.mHalf, bx - dy, by, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld()) ||
                        Domain::FlierWay(nav.Input(), flown.mHalf, bx, by - dy, e.mX1, e.mY1 + 30, &gatesNow, corners, &bot.GetWorld());
            }
            if (reach)
            {
                mOrb = e.mId;
                mOrbAfter = true;
                mOrbThrowSet = false;
                mOrbThrows = 0;
                mOrbGrenadeGaveUp = false;
                mOrbGrenaded = false;
                mOrbStillSaid = false;
                mShot = 0;
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                mSince = 0;
                bot.Log(std::string(lock ? "the lock is open" : lever ? "the lever is pulled" : "no Slig left for it") + ": on to SecurityOrb#" + std::to_string(e.mId) + " at " + std::to_string(e.mX1) + "," + std::to_string(e.mY1) + (given ? " over a Slig given up on" : " over a bird portal's screen") + ", to be burst by it");
            }
        }
        if (mOrb)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
