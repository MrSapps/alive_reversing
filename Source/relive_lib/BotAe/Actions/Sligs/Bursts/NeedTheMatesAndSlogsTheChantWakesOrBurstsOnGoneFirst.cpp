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

#include "OneCell.hpp"

namespace BotAe {

// What the take-over needs: his region, the Slig not yet taken over, the orbs, the Sligs level with the cell, those
// of a chain nearer than this one, the Slogs asleep on the screen dead; the begun step.
std::optional<OneCellVerdict> Domain::Builder::NeedTheMatesAndSlogsTheChantWakesOrBurstsOnGoneFirst(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    std::vector<Goap::Fact>& offFloorMates = one.mOffFloorMates;
    std::vector<const Entity*>& zOthers = one.mZOthers;
    std::vector<Goap::Fact>& orbs = one.mOrbs;
    SwapSpot& swap = one.mSwap;
    const std::size_t& n = cell.mN;
    const NavNode& node = *cell.mNode;
    const s32& nodeCam = cell.mNodeCam;
    const bool& ownFloorHidden = cell.mOwnFloorHidden;
    std::vector<u32>& levelSligs = cell.mLevelSligs;
    s32& hopFrom = cell.mHopFrom;
    const bool& windowStand = cell.mWindowStand;
    const bool& swapStand = cell.mSwapStand;

    // (a window stand is where a hop over the gap hangs him: from the region the hop is from, and in the region of the rim after)
    cell.mPre = {regionFact(windowStand && hopFrom >= 0 ? hopFrom : static_cast<s32>(n)), {Key::Mud(slig.mId), 0}};
    std::vector<Goap::Fact>& pre = cell.mPre;
    pre.insert(pre.end(), orbs.begin(), orbs.end());
    for (const Goap::Fact& f : offFloorMates)
    {
        if (std::find(pre.begin(), pre.end(), f) == pre.end())
        {
            pre.push_back(f);
        }
    }
    for (const u32 id : levelSligs)
    {
        if (std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(id), 2}) == pre.end())
        {
            pre.push_back({Key::Mud(id), 2});
        }
    }
    const auto far = [&node](const Entity& e)
    {
        const s32 dx = (e.mLive ? e.mLiveX : e.CentreX()) - node.mX;
        const s32 dy = (e.mLive ? e.mLiveY : e.mY2) - node.mY;
        return dx * dx + dy * dy;
    };
    for (const Entity* other : zOthers)
    {
        if (far(*other) <= far(slig))
        {
            pre.push_back({Key::Mud(other->mId), 2});
        }
    }
    // (AO: and the Slogs the map has asleep on the screen chanted on dead first: the chant wakes them, and they
    // come for him. The Rupture Farms return's path 8, the Slog of 3449 under the Slig of 3512: chanted at from
    // 3337, it woke and had him. "When you reach the next sleeping Slog do the same thing you did before".)
    // (not one whose floor is below a ledge he chants from: woken, it jumps up at him under the ledge and gets
    // nowhere. Zulag 3's first path, "turn and run to the right and jump to the ledge. Everyone is awake ...
    // Possess the Slig and have the Slog follow you": measured by hand (rfr/h13c.txt), chanting at 1514,694 the
    // Slog of 1555,796 woke and did Slog_JumpUpwards under him, and the Slig was his.)
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (!nav.Input().mIsAe && !slog.mGone && slog.mHalf == node.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == nodeCam && !d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}) &&
            node.mY >= slog.mY2 - 60)
        {
            pre.push_back({Key::Switch(World::HazardSwitch(slog.mId)), 1});
        }
    }
    DomainStep& step = cell.mStep;
    step.mKind = StepKind::eBurstSlig;
    step.mEntity = slig.mId;
    step.mEdge = static_cast<s32>(n);
    step.mOwnFloor = ownFloorHidden;
    step.mSwap = swapStand ? swap.mEdge + 1 : 0;
    step.mWindow = windowStand;
    return std::nullopt;
}

} // namespace BotAe
