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

#include "OneLever.hpp"

namespace BotAe {

// The Slogs the map has asleep on the lever's screen dead first (its shots wake them); the Sligs spawners let out on
// the way that it shoots as they come; the pull.
std::optional<OneLeverVerdict> Domain::Builder::OfferPullingTheLeverWithTheSlogsAsleepThereAndTheSligsLetOutGone(OneLever& pulling)
{
    OneCell& cell = *pulling.mCell;
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const std::size_t& k = cell.mK;
    const std::size_t& n = cell.mN;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    s32& from = cell.mFrom;
    const Entity& lever = *pulling.mLever;
    const bool& unread = pulling.mUnread;
    const s32& use = pulling.mUse;
    DomainStep& pull = pulling.mPull;

    // (AO: with the Slogs the map has asleep on the lever's screen dead too: its shots there wake them, and they are
    // loose on the floors he goes back by. The Rupture Farms return's path 8: the Slig pulled lever 46 at 2462 and
    // woke the Slog asleep at 2428 below; on his way back to lever 85 it had him six times.)
    pulling.mPullPre = pre;
    std::vector<Goap::Fact>& pullPre = pulling.mPullPre;
    const s32 leverCam = nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog.mId)), 1};
        if (!nav.Input().mIsAe && !slog.mGone && slog.mHalf == lever.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == leverCam && !d.mStart.Has(dead) &&
            std::find(pullPre.begin(), pullPre.end(), dead) == pullPre.end())
        {
            pullPre.push_back(dead);
        }
    }
    // (AO, saving them: and the Sligs spawners let out after it on the screens of its way, ArmedChaser: it comes onto
    // each as he would, and shoots what comes out at it (ClearSligTask). The Rupture Farms return's path 18: taken
    // over from the zone of 49 at 2313,215, it shot the Slig let out at 3737 on its way to lever 84; with that
    // Slig left to be, #3006 and #5009 were led past it and he was shot at 3423 each time.)
    std::vector<Goap::Fact> pullGives{{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}};
    std::vector<s32> pullWay;
    if (mSaves && !nav.Input().mIsAe && nav.FindPath(from, use, SligWays(nav, world, false), pullWay))
    {
        std::vector<s32> on{from};
        for (s32 idx : pullWay)
        {
            on.push_back(nav.Edges()[idx].mTo);
        }
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            const Entity& out = world.mEntities[k];
            const Goap::Fact dead{Key::Mud(out.mId), 2};
            if (out.mId == slig.mId || out.mHalf != slig.mHalf || d.mStart.Has(dead) || !ArmedChaser(nav, world, k, static_cast<s32>(n)))
            {
                continue;
            }
            bool level = false;
            for (s32 c : on)
            {
                const NavNode& at = nav.Nodes()[c];
                level = level || (std::abs(at.mY - out.mY2) <= 30 && nav.CameraOf(at.mX, at.mY - 5) == nav.CameraOf(out.CentreX(), out.mY2 - 5) && !WallBetween(nav, at.mX, out.CentreX(), at.mY, at.mHalf));
            }
            if (level)
            {
                pullGives.push_back(dead);
            }
        }
    }
    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " with it",
        pullPre, pullGives, unread ? 1800 : 900, pull);
    return std::nullopt;
}

} // namespace BotAe
