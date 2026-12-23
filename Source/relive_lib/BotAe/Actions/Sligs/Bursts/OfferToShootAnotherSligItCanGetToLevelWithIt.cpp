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

// Or walked to where another Slig is level with it on its screen, within the 200 of a shot, and made to shoot it,
// across a gap too.
std::optional<OneCellVerdict> Domain::Builder::OfferToShootAnotherSligItCanGetToLevelWithIt(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    DomainStep& step = cell.mStep;
    const std::size_t& burst = cell.mBurst;
    s32& from = cell.mFrom;

    // Or walked to where another Slig is level with it on its screen, within the 200 of a shot
    // (ClearSligTask::AsSlig), and made to shoot it, across a gap too:
    // one he can't get past himself. Scrabania's path 8: "Possess the Slig and have him head to the right
    // until he can shoot another Slig across the gap."
    for (const Entity& other : from >= 0 ? world.mEntities : NoneOf<Entity>())
    {
        if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
        {
            continue;
        }
        // (AO, saving them: not one asleep of its own floor with a Mudokon between them, AoMudBetween: woken by the chant,
        // it shoots back, and the gunfire takes it. The Rupture Farms return's path 16: Slig#10002 asleep at 3412,1276 taken over to shoot
        // Slig#10016 at 3587, #10005 at 3462 shot four times out of four.)
        if (!nav.Input().mIsAe && mSaves && other.mState == 1 && AoMudBetween(world, slig, other))
        {
            continue;
        }
        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
        const s32 tcam = nav.CameraOf(tx, ty - 5);
        std::vector<s32> way;
        if (!nav.FindPath(from, [&nav, tx, ty, tcam](s32 x)
                          { const NavNode& c = nav.Nodes()[x];
                            return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                       (nav.Input().mIsAe || !WallBetween(nav, c.mX, tx, c.mY, c.mHalf)); },
                          SligWays(nav, world, false), way))
        {
            continue;
        }
        DomainStep shoot = step;
        shoot.mTarget = other.mId + 1;
        // (AO, saving them: and the others level with that one on its screen that don't fire at a Slig taken over
        // (shoot_possessed_sligs off): shot one after the other from where it stands, "drop down and waste them")
        std::vector<Goap::Fact> gives{{Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}};
        std::string names;
        for (const Entity& more : !nav.Input().mIsAe && mSaves ? world.mEntities : NoneOf<Entity>())
        {
            if (more.mKind == EntityKind::eSlig && more.mId != slig.mId && more.mId != other.mId && !more.mGone && more.mSwitch <= 1 && more.mHalf == other.mHalf &&
                !d.mStart.Has({Key::Mud(more.mId), 2}) && std::abs((more.mLive ? more.mLiveY : more.mY2) - ty) <= 30 &&
                nav.CameraOf(more.mLive ? more.mLiveX : more.CentreX(), ty - 5) == tcam && more.mInputs[kSligShootsPossessed] == 0 && other.mInputs[kSligShootsPossessed] == 0)
            {
                gives.push_back({Key::Mud(more.mId), 2});
                names += " and Slig#" + std::to_string(more.mId);
            }
        }
        shoot.mAllOfFloor = !names.empty();
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot Slig#" + std::to_string(other.mId) + names + " with it",
            pre, gives, 900, shoot);
        // (it bursts all the same after: taken over only to burst it, a Slig it could shoot is a waste, so that
        // costs more. Scrabania's path 8: looking about, the Slig asleep at 1528 was burst, and with it went the
        // only way to the guard of the gap to path 9. Left for if the shot keeps failing.)
        d.mActions[burst].mCost = std::max(d.mActions[burst].mCost, d.mActions.back().mCost + 1);
    }
    return std::nullopt;
}

} // namespace BotAe
