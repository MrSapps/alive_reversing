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

#include "OneSlig.hpp"

namespace BotAe {

// AE, saving them: a half-scale Slig taken over from a cell of its screen off its floor, walked to over a Slig in
// front that walks among Mudokons, and made to shoot it out of the screen.
std::optional<OneSligVerdict> Domain::Builder::OfferShootingASligInFrontFromBehindInAe(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;
    std::vector<Goap::Fact>& orbs = one.mOrbs;

    // (AE, with Mudokons to save: or, a half-scale one, taken over from a cell of its screen off its floor, walked along
    // its floor to over a Slig in front that walks among Mudokons, and made to shoot it out of the screen (Down + Throw,
    // Bullet.cpp's ePossessedSligZBullet_1: the nearest bigger thing within a cell of its x on the screen),
    // ClearSligTask::LeverStep. The Mines' path 10: "possess the Slig in the background with you ... Use him to shoot
    // the other in the foreground (very carefully, from the right edge of the screen when the target Slig is also on the
    // right)", the Slig of 1287 among the four blind Mudokons, where the car stops; left, it shot him as he got out of the
    // car. From the ledge of 1055..1120,560, 40 over the Slig's floor: at half scale that is a floor of its own, which
    // the take-overs above, at 40 whatever the scale, don't count.)
    const s32 behindAt = nav.Input().mIsAe && mSaves && slig.mHalf ? nav.NodeAt(sx, sy, true, 30) : -1;
    s32 behindX1 = sx;
    s32 behindX2 = sx;
    for (const NavNode& c : behindAt >= 0 ? nav.Nodes() : NoneOf<NavNode>())
    {
        if (c.mHalf && c.mLine == nav.Nodes()[behindAt].mLine)
        {
            behindX1 = std::min(behindX1, c.mX);
            behindX2 = std::max(behindX2, c.mX);
        }
    }
    for (const Entity& other : behindAt >= 0 ? world.mEntities : NoneOf<Entity>())
    {
        if (other.mKind != EntityKind::eSlig || other.mGone || other.mSwitch > 1 || other.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
        {
            continue;
        }
        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
        const s32 tcam = nav.CameraOf(tx, ty - 5);
        if (tx < behindX1 - 25 || tx > behindX2 + 25 || ty <= sy || nav.CameraOf(std::max(behindX1, std::min(behindX2, tx)), sy - 5) != tcam)
        {
            continue;
        }
        bool among = false;
        for (const Entity& mud : world.mEntities)
        {
            among = among || (mud.mKind == EntityKind::eMudokon && !mud.mGone && !mud.mHalf && std::abs(mud.mY2 - ty) <= 30 && nav.CameraOf(mud.CentreX(), mud.mY2 - 5) == tcam &&
                              !d.mStart.Has({Key::Mud(mud.mId), 1}) && !d.mStart.Has({Key::Mud(mud.mId), 2}));
        }
        std::set<s32> from;
        for (std::size_t n = 0; among && n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (!node.mHalf || node.mRide || node.mHazard || node.mLow || nav.AtScreenEdge(static_cast<s32>(n)) || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mY - sy) <= 20 ||
                d.mRegions[n] < 0 || !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}};
            pre.insert(pre.end(), orbs.begin(), orbs.end());
            DomainStep shoot;
            shoot.mKind = StepKind::eBurstSlig;
            shoot.mEntity = slig.mId;
            shoot.mEdge = static_cast<s32>(n);
            shoot.mTarget = other.mId + 1;
            add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot Slig#" + std::to_string(other.mId) + " from behind with it",
                pre, {{Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}}, 900, shoot);
            mShotFromBehind.insert(other.mId);
            mShootsFromBehind.insert(slig.mId);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
