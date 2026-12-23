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

// A lever not pulled yet that the Slig can get to; one whose switch nothing known reads is a way of last resort
// (dear).
std::optional<OneLeverVerdict> Domain::Builder::TakeTheLeverTheSligCanGetToAndBeginThePullStep(OneLever& pulling)
{
    OneCell& cell = *pulling.mCell;
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    DomainStep& step = cell.mStep;
    s32& from = cell.mFrom;
    const Entity& lever = *pulling.mLever;

    if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || world.Switch(lever.mSwitch) != 0 || lever.mHalf != slig.mHalf)
    {
        return OneLeverVerdict::eSkipThisLever;
    }
    // (AO, saving them: a lever whose switch nothing known reads, SwitchIsRead, is a way of last resort: the walk
    // to it is likely for nothing, and its take-over outbid the ones that shoot at once. The Rupture Farms
    // return's path 15, Lever#12011 of switch 61: "pull Lever#12011 sw61 with it, then shoot Slig#12013" in
    // every plan. Not left out: what reads a switch is not all known. Scrabania's path 7, Lever#17003 of
    // switch 52, pulled by Slig#15000, is the only way on there, and left out he was stuck with 33.)
    pulling.mUnread = !nav.Input().mIsAe && mSaves && !SwitchIsRead(nav, world, lever.mSwitch);
    pulling.mUse = SligUseNode(nav, world, lever, from, 0, false, nullptr);
    const s32& use = pulling.mUse;
    if (use < 0)
    {
        return OneLeverVerdict::eSkipThisLever;
    }
    pulling.mPull = step;
    DomainStep& pull = pulling.mPull;
    pull.mOther = lever.mId + 1;
    return std::nullopt;
}

// AO, saving them: pulled again as each Slig over the self-closing trap door it opens comes onto it, shot as they
// land.
std::optional<OneLeverVerdict> Domain::Builder::OfferPullingItAgainForEachSligItDropsAlive(OneLever& pulling)
{
    OneCell& cell = *pulling.mCell;
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const NavNode& node = *cell.mNode;
    const Entity& lever = *pulling.mLever;
    const s32& use = pulling.mUse;
    DomainStep& pull = pulling.mPull;
    std::vector<Goap::Fact>& pullPre = pulling.mPullPre;

    // (AO, saving them: and pulled again as each Slig over the self-closing trap door it opens comes onto it, the
    // Sligs it drops alive onto its floor shot as they land (ClearSligTask::DropSligs). The Rupture Farms return's
    // path 12: "Possess him then go start pulling the lever on the left to drop the Sligs above you down to your
    // level. Shoot them as they land. Repeat until everyone is dead including yourself.")
    s32 dropDoor = -1;
    const std::vector<u32> dropped = AoLeverDropsAlive(nav, world, lever, use, &dropDoor);
    if (!dropped.empty())
    {
        DomainStep drops = pull;
        drops.mDropSligs = true;
        std::vector<Goap::Fact> dropGives{{Key::Mud(slig.mId), 2}};
        std::string names;
        for (const u32 id : dropped)
        {
            if (!d.mStart.Has({Key::Mud(id), 2}))
            {
                dropGives.push_back({Key::Mud(id), 2});
                names += " #" + std::to_string(id);
                drops.mGroup.push_back(id);
            }
        }
        const NavFeature& df = nav.Input().mFeatures[static_cast<std::size_t>(dropDoor)];
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and drop the Sligs" + names + " through the trap door at " +
                std::to_string((df.mX1 + df.mX2) / 2) + "," + std::to_string(df.mY1) + " with Lever#" + std::to_string(lever.mId) + ", shot as they land",
            pullPre, dropGives, 1100, drops);
    }
    return std::nullopt;
}

// AO: on from a lever that sets a Slog kennel going to another such, once the first has let out all it has.
std::optional<OneLeverVerdict> Domain::Builder::OfferPullingTheNextLeverOfAKennelAfterThisOne(OneLever& pulling)
{
    OneCell& cell = *pulling.mCell;
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    const Entity& lever = *pulling.mLever;
    const s32& use = pulling.mUse;
    DomainStep& pull = pulling.mPull;

    // (AO: and on from a lever that sets a Slog kennel going to another such, once the first has let out all it
    // has: both are its to pull, as Abe's pulls are dear (UseThing). The Rupture Farms return's path 11: "Let your
    // gun cool down then head to the left. Pull the lever in this room from the right side and shoot the Slog
    // coming in from the left", the lever of 114 and then the one of 113 past the wall 114 turns off.)
    for (const Entity& next : !nav.Input().mIsAe && SetsKennel(world, lever) ? world.mEntities : NoneOf<Entity>())
    {
        if (next.mId == lever.mId || next.mGone || next.mHalf != slig.mHalf || world.Switch(next.mSwitch) != 0 || !SetsKennel(world, next))
        {
            continue;
        }
        if (SligUseNode(nav, world, next, use, lever.mSwitch, false, nullptr) < 0)
        {
            continue;
        }
        DomainStep both = pull;
        both.mLever2 = next.mId + 1;
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " and then Lever#" + std::to_string(next.mId) + " sw" + std::to_string(next.mSwitch) + " with it",
            pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Switch(next.mSwitch), 1}}, 950, both);
    }
    return std::nullopt;
}

// AO: on from any lever to another it can get to after (only where sparing is planned): the Slig taken over is spent
// with the first pull.
std::optional<OneLeverVerdict> Domain::Builder::OfferPullingAnyOtherLeverItCanGetToAfterIt(OneLever& pulling)
{
    OneCell& cell = *pulling.mCell;
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const NavNode& node = *cell.mNode;
    const Entity& lever = *pulling.mLever;
    const s32& use = pulling.mUse;
    DomainStep& pull = pulling.mPull;
    std::vector<Goap::Fact>& pullPre = pulling.mPullPre;

    // (AO: and on from any lever to another it can get to after: the Slig taken over is spent with the first pull, and
    // where it is the only way to a second lever another goal wants (a door's errand), a plan that pulls the first alone
    // leaves that one for good. Only PlanSparingWantedSligs plans with it (Key::kSparing): planned freely, Zulag 3's path 7
    // had Slig#8004 pull 132 and 74 for Mudokon#8007, and the chant at 1464,1173 was turned back from by the reflex off a
    // floor over and over, st r8a. The Rupture Farms return's path 8: Abe's pull of Lever#2007 (85) given up to the
    // Slogs, Slig#4003 pulled it for Mudokon#2006's rescue, and Lever#3003 (46, the door of path 14) was out of reach
    // after: back and forth between paths 8 and 4 to the end, b91.)
    for (const Entity& next : !nav.Input().mIsAe ? world.mEntities : NoneOf<Entity>())
    {
        if (next.mKind != EntityKind::eLever || next.mId == lever.mId || next.mGone || next.mSwitch <= 1 || next.mSwitch == lever.mSwitch || next.mHalf != slig.mHalf ||
            world.Switch(next.mSwitch) != 0 || (SetsKennel(world, lever) && SetsKennel(world, next)))
        {
            continue;
        }
        if (SligUseNode(nav, world, next, use, lever.mSwitch, false, nullptr) < 0)
        {
            continue;
        }
        std::vector<Goap::Fact> bothPre = pullPre;
        bothPre.push_back({Key::kSparing, 1});
        const s32 nextCam = nav.CameraOf(next.CentreX(), next.mY2 - 5);
        for (const Entity& slog : world.mAoSlogsAsleep)
        {
            const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog.mId)), 1};
            if (!slog.mGone && slog.mHalf == next.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == nextCam && !d.mStart.Has(dead) &&
                std::find(bothPre.begin(), bothPre.end(), dead) == bothPre.end())
            {
                bothPre.push_back(dead);
            }
        }
        DomainStep both = pull;
        both.mLever2 = next.mId + 1;
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " and then Lever#" + std::to_string(next.mId) + " sw" + std::to_string(next.mSwitch) + " with it",
            bothPre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Switch(next.mSwitch), 1}}, kSligTwoLeversCost, both);
    }
    return std::nullopt;
}

// On from the lever to where another Slig is level with it on its screen, and shoot that, a little cheaper than the
// pull alone.
std::optional<OneLeverVerdict> Domain::Builder::OfferShootingASligLevelWithTheLeverAfterPullingIt(OneLever& pulling)
{
    OneCell& cell = *pulling.mCell;
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    const Entity& lever = *pulling.mLever;
    const s32& use = pulling.mUse;
    DomainStep& pull = pulling.mPull;

    // (and on from the lever to where another Slig is level with it on its screen, and shoot that, a little cheaper
    // than the pull alone: the Slig taken over is spent either way, and a Slig the plan has no use for dead
    // now may well be in the way of what comes after, which a plan for the lever alone doesn't see: the
    // Scrabanian Temple's path 3, "Pull the lever to light the torch ... Now go right and kill the lone Slig
    // then end your own miserable life", the Slig that watches the hand stone)
    for (const Entity& other : world.mEntities)
    {
        if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
        {
            continue;
        }
        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
        const s32 tcam = nav.CameraOf(tx, ty - 5);
        std::vector<s32> on;
        if (!nav.FindPath(use, [&nav, tx, ty, tcam](s32 x)
                          { const NavNode& c = nav.Nodes()[x];
                            return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                   (nav.Input().mIsAe || !WallBetween(nav, c.mX, tx, c.mY, c.mHalf)); },
                          SligWays(nav, world, false), on))
        {
            continue;
        }
        DomainStep both = pull;
        both.mTarget = other.mId + 1;
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " with it, then shoot Slig#" + std::to_string(other.mId),
            pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Mud(other.mId), 2}}, 890, both);
    }
    return std::nullopt;
}

} // namespace BotAe
