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

// Each Slig that is awake, not taken over and near: where it stands, and the security orbs on its screen or the
// thing's.
void Domain::Builder::FindTheSligsThatWatchAndTheOrbsOverThem(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    const NavNode& at = nav.Nodes()[node];
    bool& watched = offering.mWatched;
    std::set<u32>& orbs = offering.mOrbs;
    std::vector<std::pair<s32, s32>>& watchers = offering.mWatchers;

    for (const SligAt& slig : world.Threats())
    {
        if (slig.mAsleep || slig.mPossessed || slig.mHalf != at.mHalf || std::abs(slig.mY - at.mY) > 45 || std::abs(slig.mX - at.mX) >= 450)
        {
            continue;
        }
        watchers.push_back({slig.mX, slig.mY});
        for (const Entity& orb : world.mEntities)
        {
            if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone &&
                (nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(slig.mX, slig.mY - 5) || nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(at.mX, at.mY - 5)))
            {
                orbs.insert(orb.mId);
            }
            // (its screen or the thing's: its beat may cross both)
            watched = watched || (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone &&
                                  (nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(slig.mX, slig.mY - 5) || nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(at.mX, at.mY - 5)));
        }
    }
}

// Whether the power to go unseen is to be had: in hand, or a lock that gives it is on a way from where he is.
void Domain::Builder::FindWhetherThePowerToGoUnseenIsToBeHad(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;

    // (taking it over from the next screen, which has no orb, was tried: its beat has it
    // there some 50 frames at a time, and a chant needs more)
    // (only where the power to go unseen is to be had: in a path with no lock that gives it
    // there is nothing to wait for, and the thing is used as it always was. The Mines' path
    // 10: the Slig by the well at 1404,339 wakes as he lands, and with this asked for the
    // levers there were never pulled.)
    offering.mPower = world.mInvisCharge || world.mInvisible || world.mInvisComing;
    bool& power = offering.mPower;
    for (const Entity& lock : world.mEntities)
    {
        // (one there is a way to from where he is, shut or not: FeeCo's Executive Offices, whose one
        // lock is a well back from the lever a Slig watches under an orb, and wells go one way)
        if (lock.mKind != EntityKind::eSlapLock || lock.mInputs[0] <= 0 || power)
        {
            continue;
        }
        const s32 lockNode = UseNode(nav, lock, nullptr);
        if (abeNode < 0 || lockNode < 0)
        {
            power = true;
            continue;
        }
        std::vector<char> seen(nav.Nodes().size(), 0);
        std::vector<s32> open{abeNode};
        seen[abeNode] = 1;
        while (!open.empty() && !power)
        {
            const s32 cur = open.back();
            open.pop_back();
            power = cur == lockNode;
            for (s32 k = 0; k < nav.Nodes()[cur].mEdgeCount; k++)
            {
                const s32 to = nav.Edges()[nav.Nodes()[cur].mFirstEdge + k].mTo;
                if (!seen[to])
                {
                    seen[to] = 1;
                    open.push_back(to);
                }
            }
        }
    }
}

// A path with a boom machine he can get to: the orb is blown up first and the Sligs are taken over as anywhere.
void Domain::Builder::FindWhetherABoomMachineCanBlowTheOrbUp(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    const s32& node = offering.mNode;

    // (or, in a path with a boom machine, with that orb blown up first: then the Sligs are taken
    // over as anywhere. The walkthrough of the Barracks' Slig bunks: "throw the grenade forward on
    // the fifth beep to blow up the Chant Protector along with the Slig. Possess and kill the
    // bottom Sligs, then go down to pull the lever".)
    offering.mBoom = false;
    bool& boom = offering.mBoom;
    for (const Entity& machine : world.mEntities)
    {
        // (one he can get to as things are, or from the thing: the Barracks' path 1 has its
        // machine behind the gate this very lever opens, and the lever was never pulled)
        const s32 machineNode = machine.mKind == EntityKind::eRockSack && machine.mInputs[1] == 2 && !machine.mGone ? UseNode(nav, machine, nullptr) : -1;
        boom = boom || (machineNode >= 0 && (d.mRegions[machineNode] == d.mRegions[node] || (abeNode >= 0 && d.mRegions[machineNode] == d.mRegions[abeNode]) || world.mRocks > 0));
    }
}

// Watched: unseen if he can be; else with the Sligs a grenade is thrown at dead, and the orbs blown up where there
// are none.
void Domain::Builder::GoUnseenOrBlowTheOrbAndTheSligsUp(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::vector<Goap::Fact>& pre = offering.mPre;
    bool& watchedOrb = offering.mWatchedOrb;
    bool& watched = offering.mWatched;
    std::set<u32>& orbs = offering.mOrbs;
    std::vector<std::pair<s32, s32>>& watchers = offering.mWatchers;
    bool& power = offering.mPower;
    bool& boom = offering.mBoom;

    if (watched && power)
    {
        pre.push_back({Key::kInvisNow, 1});
        watchedOrb = true;
    }
    else if (watched && boom)
    {
        // (or, where each of those Sligs is one a grenade is thrown at, with them dead: that is
        // what the grenades are for, and the orb is nothing to him then. The Barracks' path 1:
        // the wheel at the top, watched by the Slig the second grenade is for, had the plan
        // throw a third at the orb, which missed every time.)
        std::vector<Goap::Fact> dead;
        const std::vector<GrenadeTarget> targets = GrenadeTargets(nav.Input(), world, &nav);
        for (const auto& w : watchers)
        {
            const GrenadeTarget* is = nullptr;
            for (const GrenadeTarget& t : targets)
            {
                if (!is && std::abs(t.mFloorY - w.second) <= 10 && w.first >= t.mLineX1 - 30 && w.first <= t.mLineX2 + 30)
                {
                    is = &t;
                }
            }
            if (!is)
            {
                dead.clear();
                break;
            }
            dead.push_back({Key::Switch(World::HazardSwitch(is->mSlig)), 1});
        }
        if (!dead.empty())
        {
            pre.insert(pre.end(), dead.begin(), dead.end());
        }
        for (u32 orb : orbs)
        {
            if (dead.empty())
            {
                pre.push_back({Key::Switch(World::HazardSwitch(orb)), 1});
            }
        }
    }
}

// At a place a Slig watches, with a security orb on its screen (no chant there): unseen, or with the Sligs and the
// orb blown up first.
void Domain::Builder::GoUnseenWhereASligWatchesUnderAnOrb(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& pre = offering.mPre;

    // At a place a Slig watches, a security orb on its screen (no chant there, so it is not taken
    // over): unseen (the Mudanchee trial: "turn invisible and climb up. Go right and slap the 2
    // Ghost Locks")
    if (node >= 0 && std::find(pre.begin(), pre.end(), Goap::Fact{Key::kInvisNow, 1}) == pre.end() && !(entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0))
    {
        const NavNode& at = nav.Nodes()[node];
        offering.mWatched = false;
        offering.mOrbs = {};
        offering.mWatchers = {};
        FindTheSligsThatWatchAndTheOrbsOverThem(offering);
        FindWhetherThePowerToGoUnseenIsToBeHad(offering);
        FindWhetherABoomMachineCanBlowTheOrbUp(offering);
        GoUnseenOrBlowTheOrbAndTheSligsUp(offering);
    }
}

} // namespace Bot
