#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"

namespace Bot {

// Sligs that shoot him at the thing, or that are woken by it: they have to be dead first, and the plain use of it is
// no use then.
void Domain::Builder::FindTheSligsThatMustBeDeadBeforeItIsUsed(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& sligGuards = offering.mSligGuards;
    bool& wakes = offering.mWakes;

    {
        const NavNode& at = nav.Nodes()[node];
        const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
        bool orb = false;
        orb = orb || world.OrbOnScreen(nav, cam);
        for (const Entity& slig : orb && !world.mInvisCharge ? world.mEntities : NoneOf<Entity>())
        {
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 && slig.mBeatMax > slig.mBeatMin &&
                nav.CameraOf(slig.mBeatMin, sy - 5) == cam && nav.CameraOf(slig.mBeatMax, sy - 5) == cam && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                sligGuards.push_back({Key::Mud(slig.mId), 2});
            }
            // (AO: one asleep right by it, which the pull wakes, and it shoots him where he stands: dead first, and no plain
            // use at all. Zulag 2's path 3, the lever of 2500 with the Slig asleep at 2531 on it, under the claw of 2327.)
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            if (!nav.Input().mIsAe && slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState == 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 &&
                std::abs(sx - at.mX) <= 3 * NavGraph::GridStep(at.mHalf) && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                sligGuards.push_back({Key::Mud(slig.mId), 2});
                wakes = true;
            }
        }
        // (AO: switch 120 on wakes every Slig asleep, each as its screen comes up: Slig::Brain_Sleeping. Dead first, and
        // no plain use. Paramonia's path 1: the lever of 3376 pulled first, the Slig asleep at 2513 was awake as he came
        // onto its screen, by the rock sack and the bomb the walkthrough has kill it, and shot him; with the plain use
        // only dearer, it was still the one taken.)
        for (const Entity& slig : !nav.Input().mIsAe && entity.mSwitch == 120 ? world.mEntities : NoneOf<Entity>())
        {
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState == 1 && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                Goap::AddOnce(sligGuards, {Key::Mud(slig.mId), 2});
                wakes = true;
            }
        }
        // (AE, saving them, in FeeCo: an awake Slig whose beat is on its floor and screen, with another Slig on that screen:
        // gone first, and no plain use. The lobby's Secret 26, Lever#22014 at 1637,460 under the Slig of 1562..1712,460 and
        // the one of 1587..1712,360: pulled first from the shadows, shot at 1653..1800,460 eighteen times. "With both Sligs
        // on the ground, you can safely possess them each in turn and kill them. Go down to the ground and pull the lever.")
        for (const Entity& slig : mSaves && nav.Input().mIsAe && world.mFeeco ? world.mEntities : NoneOf<Entity>())
        {
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 && slig.mBeatMax > slig.mBeatMin &&
                nav.CameraOf(slig.mBeatMin, sy - 5) == cam && nav.CameraOf(slig.mBeatMax, sy - 5) == cam && !d.mStart.Has({Key::Mud(slig.mId), 2}) && FeecoScreenMate(nav, world, mSaves, slig))
            {
                Goap::AddOnce(sligGuards, {Key::Mud(slig.mId), 2});
                wakes = true;
            }
        }
    }
}

} // namespace Bot
