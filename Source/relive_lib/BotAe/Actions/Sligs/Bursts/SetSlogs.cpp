#include "OneCell.hpp"
#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include <algorithm>
#include <cstdlib>
#include <set>
#include <map>

namespace BotAe {

// (AO: or the Slog set on another Slig it can't shoot, a wall between: "Here boy", along to that one's screen,
// "Get 'em", and the Slog called back and shot. Zulag 2's path 10: "possess the Slig and command the Slog
// to follow you to the right. Have him attack the other Slig before you kill him and yourself": the Slig of
// 2577 past the tunnel of 2426..2501.)
// (the Slig that does it: the one taken over, or the second of a pair; who: the take-over's name, and the facts and cost
// it has as a burst)
void Domain::Builder::SetSlogsOnAnotherSlig(OneCell& cell, const Entity& user, const std::string& who, const std::vector<Goap::Fact>& burstGives, s32 cost)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    OneSlig& one = *cell.mOne;
    const Entity& slig = *one.mSlig;
    DomainStep& step = cell.mStep;
    std::vector<Goap::Fact>& pre = cell.mPre;
    const s32 ux = user.mLive ? user.mLiveX : user.CentreX();
    const s32 uy = user.mLive ? user.mLiveY : user.mY2;
    const s32 setFrom = !nav.Input().mIsAe ? nav.NodeAt(ux, uy, user.mHalf, 30) : -1;
    // (AO: and one the map has asleep, woken by the Slig's call)
    std::vector<Entity> slogs = setFrom >= 0 && nav.Input().mSligsPullLevers ? world.mEntities : std::vector<Entity>{};
    if (setFrom >= 0 && nav.Input().mSligsPullLevers)
    {
        slogs.insert(slogs.end(), world.mAoSlogsAsleep.begin(), world.mAoSlogsAsleep.end());
    }
    for (const Entity& slog : slogs)
    {
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mHalf != user.mHalf || slog.mInputs[3] > slog.mInputs[2])
        {
            continue;
        }
        for (const Entity& other : world.mEntities)
        {
            if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mId == user.mId || other.mGone || other.mSwitch > 1 || other.mHalf != user.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
            {
                continue;
            }
            const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
            const s32 ty = other.mLive ? other.mLiveY : other.mY2;
            const s32 tcam = nav.CameraOf(tx, ty - 5);
            std::vector<s32> way;
            if (!nav.FindPath(setFrom, [&nav, ty, tcam](s32 x)
                              { const NavNode& c = nav.Nodes()[x];
                                return std::abs(c.mY - ty) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == tcam; },
                              SligWays(nav, world, false), way))
            {
                continue;
            }
            const s32 end = way.empty() ? setFrom : nav.Edges()[way.back()].mTo;
            // (or one it mustn't shoot: under a claw whose alarm lets Sligs out, where a Slog's bite is no shot.
            // Zulag 3's path 9: "Call the Slog and lead him back to the left where you can NOW have the Slog
            // attack the Slig. Lead the Slog back to the right and kill him. Do NOT fire in the Commando room!",
            // the Slig of 1503 under the claw of 1348)
            const bool alarm = OnAlarmCam(nav, world, tx, ty);
            if (!alarm && !WallBetween(nav, nav.Nodes()[end].mX, tx, nav.Nodes()[end].mY, other.mHalf))
            {
                continue;
            }
            // (with the Slog shut away behind a Slig lock's gate: the lock's code said with the Slig first, and the
            // Slog called through. The same path: "go to the voice print machine and once again say "hi" and repeat
            // the VPIC to turn off the energy field. Call the Slog", the lock of 2338 and the Slog asleep at 2602.)
            std::vector<Goap::Fact> setGives = burstGives;
            setGives.push_back({Key::Mud(other.mId), 2});
            setGives.push_back({Key::kSlogLoose, 0});
            u32 lockFirst = 0;
            const s32 slogAt = nav.NodeAt(slog.mLive ? slog.mLiveX : slog.CentreX(), slog.mLive ? slog.mLiveY : slog.mY2, slog.mHalf, 30);
            std::vector<Goap::Fact> gates;
            if (slogAt >= 0 && !SligWay(nav, setFrom, [slogAt](s32 n)
                                        { return n == slogAt; }, &gates, nullptr).empty())
            {
                for (const Entity& lock : world.mEntities)
                {
                    if (lockFirst == 0 && lock.mKind == EntityKind::eSligLock && lock.mSwitch > 1 && world.Switch(lock.mSwitch) == 0 && world.mLockCodes.count(lock.mId) != 0 &&
                        lock.mHalf == user.mHalf && std::find(gates.begin(), gates.end(), Goap::Fact{Key::Switch(lock.mSwitch), 1}) != gates.end() &&
                        (AtSligLock(nav, lock, setFrom) || !SligWay(nav, setFrom, [&nav, &lock](s32 n)
                                                                   { return AtSligLock(nav, lock, n); }, nullptr, &world).empty()))
                    {
                        lockFirst = lock.mId + 1;
                        setGives.push_back({Key::Switch(lock.mSwitch), 1});
                    }
                }
            }
            DomainStep set = step;
            set.mTarget = other.mId + 1;
            set.mSetSlog = slog.mId + 1;
            set.mLockFirst = lockFirst;
            add(who + (lockFirst != 0 ? ", open SligLock#" + std::to_string(lockFirst - 1) + " with it" : "") + " and set Slog#" + std::to_string(slog.mId) + " on Slig#" +
                    std::to_string(other.mId),
                pre, setGives, cost, set);
        }
    }
}

} // namespace BotAe
