#include "../../Domain.hpp"
#include "../TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../Planner/DomainHelpers.hpp"

namespace BotAe {

// The locks Fleeches guard that can be got at by leading them off
void Domain::Builder::FleechLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::map<u32, FleechLure>& lures = mLures;
    std::set<s32>& letOut = mLetOut;
    // The locks Fleeches guard that can be got at by leading them off, worked out first: a lever that lets them
    // out for that may be pulled with them awake behind its gate
    for (const Entity& entity : world.mEntities)
    {
        const s32 node = entity.mKind == EntityKind::eSlapLock && !entity.mGone && world.mLocksSlapped.count(entity.mId) == 0 ? UseNode(nav, entity, nullptr) : -1;
        FleechLure lure;
                // Or led off: got to follow him away from it and come back to by another way (the walkthrough's
        // way with the first of the Mudanchee vaults)
        if (entity.mKind == EntityKind::eSlapLock && node >= 0)
        {
            std::vector<s32> homes;
            bool guarded = false;
            for (const Entity& f : world.mEntities)
            {
                if (f.mKind != EntityKind::eFleech || f.mGone || world.mFleechKilled.count(f.mId) != 0 || f.mHalf != entity.mHalf)
                {
                    continue;
                }
                const s32 scale = f.mHalf ? 2 : 1;
                const s32 at = nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30);
                // (one on the lock's floor within reach of whoever stands at it guards it as well)
                guarded = guarded || (std::abs(f.CentreX() - entity.CentreX()) <= 40 && std::abs(f.mY2 - entity.mY2) <= 120) || (at >= 0 && nav.Nodes()[at].mLine == nav.Nodes()[node].mLine && std::abs(f.CentreX() - nav.Nodes()[node].mX) * scale <= 150);
                if (at >= 0 && std::abs(f.CentreX() - entity.CentreX()) * scale <= 300 && std::abs(f.mY2 - entity.mY2) * scale <= 240)
                {
                    homes.push_back(at);
                }
            }
            if (guarded && !homes.empty())
            {
                const s32 own = entity.mInputs[1] > 1 ? entity.mInputs[1] : -1;
                const auto cost = [&nav, &world](s32 on, s32 open)
                {
                    return [&nav, &world, on, open](const NavEdge& e) -> s32
                    {
                        s32 condSwitch = 0;
                        s32 condValue = 0;
                        if (nav.Condition(e, &condSwitch, &condValue) && condSwitch != open && (condSwitch == on ? 1 : world.Switch(condSwitch)) != condValue)
                        {
                            return -1;
                        }
                        return std::max(1, e.mCost);
                    };
                };
                lure = LureFleeches(nav, world, homes, node, cost(-1, -1), cost(own, -1));
                // Shut in with it they cannot be led anywhere: with the barrier that keeps them in opened
                // first (the walkthrough: "pull the lever on the ground and lead the Fleeches on a chase")
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    if (lure.mFound || f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1 || f.mHalf != entity.mHalf || world.Switch(f.mSwitch) == (f.mStartClosed ? 1 : 0))
                    {
                        continue;
                    }
                    // (from where he lets them out)
                    s32 lever = -1;
                    for (const Entity& l : world.mEntities)
                    {
                        if (l.mKind == EntityKind::eLever && l.mSwitch == f.mSwitch && lever < 0)
                        {
                            lever = UseNode(nav, l, nullptr);
                        }
                    }
                    lure = LureFleeches(nav, world, homes, node, cost(-1, f.mSwitch), cost(own, f.mSwitch), f.mSwitch, lever);
                    lure.mSwitch = f.mSwitch;
                    lure.mValue = f.mStartClosed ? 1 : 0;
                }
            }
        }
        if (lure.mFound)
        {
            lures[entity.mId] = lure;
            if (lure.mSwitch > 1)
            {
                letOut.insert(lure.mSwitch);
            }
        }
    }
}

// The Fleeches a Scrab can be taken over and walked to
void Domain::Builder::FleechScrabs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::set<u32>& huntable = mHuntable;
    std::set<s32>& huntGates = mHuntGates;
    // The Fleeches a Scrab can be taken over and walked to: the ones on the floor of its floor, with every gate
    // between open (the walkthrough's way with the Mudanchee vault's fifth: "possess the Scrab in the background.
    // Have him go right, kill the Fleeches, then return all the way to the left"). Chanted for from a place on its
    // screen that no Scrab gets to. Not where foot switches make a trap of the floor: that is the rampage's.
    for (const Entity& scrab : world.mEntities)
    {
        if (scrab.mKind != EntityKind::eScrab || scrab.mGone || world.mScrabsKilled.count(scrab.mId) != 0)
        {
            continue;
        }
        const ScrabAt* own = world.ScrabOf(scrab.mId);
        const s32 sx = own ? own->mX : scrab.CentreX();
        const s32 sy = own ? own->mY : scrab.mY2;
        const s32 under = nav.NodeAt(sx, sy, scrab.mHalf, 30);
        if (under < 0)
        {
            continue;
        }
        const s32 line = nav.Nodes()[under].mLine;
        const s32 scale = scrab.mHalf ? 2 : 1;
        const auto onLine = [&](const Entity& e)
        {
            const s32 at = e.mHalf == scrab.mHalf ? nav.NodeAt(e.CentreX(), e.mY2, e.mHalf, 30) : -1;
            return at >= 0 && nav.Nodes()[at].mLine == line;
        };
        bool trap = false;
        for (const Entity& f : world.mEntities)
        {
            trap = trap || (f.mKind == EntityKind::eFootSwitch && onLine(f));
        }
        std::vector<Goap::Fact> gates;
        std::vector<Goap::Fact> dead;
        std::vector<u32> group;
        std::vector<s32> ways;
        for (const Entity& f : world.mEntities)
        {
            if (trap || f.mKind != EntityKind::eFleech || f.mGone || f.mInputs[1] != 0 || world.mFleechKilled.count(f.mId) != 0 || !onLine(f) || WallBetween(nav, sx, f.CentreX(), sy, scrab.mHalf))
            {
                continue;
            }
            bool way = true;
            std::vector<Goap::Fact> open;
            for (const NavFeature& g : nav.Input().mFeatures)
            {
                const s32 gx = (g.mX1 + g.mX2) / 2;
                if (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mHalf == scrab.mHalf && std::abs(g.mY2 - sy) * scale <= 30 && gx > std::min(sx, f.CentreX()) && gx < std::max(sx, f.CentreX()))
                {
                    way = way && g.mSwitch > 1;
                    open.push_back({Key::Switch(g.mSwitch), g.mStartClosed ? 1 : 0});
                    ways.push_back(g.mSwitch);
                }
            }
            if (!way)
            {
                continue;
            }
            dead.push_back({Key::Mud(f.mId), 2});
            group.push_back(f.mId);
            for (const Goap::Fact& g : open)
            {
                if (std::find(gates.begin(), gates.end(), g) == gates.end())
                {
                    gates.push_back(g);
                }
            }
        }
        if (dead.empty())
        {
            continue;
        }
        // (from any screen its floor is on: it wanders, and comes to where it sees him. One it is not on now is dearer.)
        const s32 cam = nav.CameraOf(sx, sy - 5);
        std::set<s32> cams;
        for (const NavNode& on : nav.Nodes())
        {
            if (on.mLine == line)
            {
                cams.insert(nav.CameraOf(on.mX, on.mY - 5));
            }
        }
        std::set<std::pair<s32, s32>> from;
        bool any = false;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& spot = nav.Nodes()[n];
            if (spot.mLow || spot.mHazard || spot.mLine == line || cams.count(nav.CameraOf(spot.mX, spot.mY - 5)) == 0 || ScrabReaches(nav, world, spot.mX, spot.mY, spot.mHalf, false))
            {
                continue;
            }
            // (nor on the floor of any other Scrab, one that waits before it strikes among them)
            bool scrabs = false;
            for (const Entity& other : world.mEntities)
            {
                const s32 at = other.mKind == EntityKind::eScrab && !other.mGone && other.mHalf == spot.mHalf ? nav.NodeAt(other.CentreX(), other.mY2, other.mHalf, 30) : -1;
                scrabs = scrabs || (at >= 0 && nav.Nodes()[at].mLine == spot.mLine);
            }
            if (scrabs || !from.insert({d.mRegions[n], nav.CameraOf(spot.mX, spot.mY - 5)}).second)
            {
                continue;
            }
            DomainStep hunt;
            hunt.mKind = StepKind::eScrabHunt;
            hunt.mEntity = scrab.mId;
            hunt.mEdge = static_cast<s32>(n);
            // (not with the power to go unseen in hand: the chant would spend it)
            std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}};
            pre.insert(pre.end(), gates.begin(), gates.end());
            add("Have Scrab#" + std::to_string(scrab.mId) + " kill the Fleeches of its floor from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), pre, dead, nav.CameraOf(spot.mX, spot.mY - 5) == cam || nav.CameraOf(spot.mX, spot.mY - 5) == nav.CameraOf(scrab.CentreX(), scrab.mY2 - 5) ? 900 : 3000, hunt);
            any = true;
        }
        if (any)
        {
            huntable.insert(group.begin(), group.end());
            huntGates.insert(ways.begin(), ways.end());
        }
    }
}

void Domain::Builder::FleechThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (entity.mGone || world.mFleechKilled.count(entity.mId) != 0)
    {
        d.mStart.Set(Key::Mud(entity.mId), 2);
        return;
    }
    // A Scrab on the floor under it, a gate between the two, and that gate's lever on a ledge the
    // Scrab can't get to: from there the Scrab is taken over and made to kill it
    s32 floorY = 0;
    // (it hangs from the underside of a ledge: the floor is the one under that)
    if (nav.FloorBelow(entity.CentreX(), entity.mY1 + 20, entity.mHalf, &floorY) < 0)
    {
        return;
    }
    for (const Entity& scrab : world.mEntities)
    {
        // (the one on that floor a screen or so off, not one that happens to be at the same height elsewhere)
        if (scrab.mKind != EntityKind::eScrab || scrab.mGone || scrab.mHalf != entity.mHalf || std::abs(scrab.mY2 - floorY) > 30 || std::abs(scrab.CentreX() - entity.CentreX()) > 500)
        {
            continue;
        }
        for (const NavFeature& gate : nav.Input().mFeatures)
        {
            const s32 gateX = (gate.mX1 + gate.mX2) / 2;
            if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mHalf != entity.mHalf || std::abs(gate.mY2 - floorY) > 30 || gateX < std::min(scrab.CentreX(), entity.CentreX()) || gateX > std::max(scrab.CentreX(), entity.CentreX()))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                const s32 at = lever.mKind == EntityKind::eLever && lever.mSwitch == gate.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                if (at >= 0 && nav.Nodes()[at].mY < floorY - 60)
                {
                    step.mKind = StepKind::eScrabKill;
                    step.mOther = scrab.mId;
                    step.mEdge = static_cast<s32>(lever.mId);
                    add("Have Scrab#" + std::to_string(scrab.mId) + " kill " + name + " from Lever#" + std::to_string(lever.mId), {regionFact(at)}, {{Key::Mud(entity.mId), 2}}, 900, step);
                }
            }
        }
    }
}

// AE, saving them: Fleeches fried with a lever's electric wall that only flashes (Domain::WallFleeches): one action
// that lets them out, leads them back through the wall and pulls the lever as they come. It gives what it opens on
// the way: the gate beyond them, and the foot switch on the way over the top whose clocks open the gates on the
// Mudokons' side. Those Mudokons are rescued only once the Fleeches are dead.
void Domain::Builder::WallFries()
{
    if (!mNav.Input().mIsAe || !mSaves)
    {
        return;
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        WallFry fry;
        if (lever.mKind != EntityKind::eLever || !WallFleeches(mNav, mWorld, lever, &fry))
        {
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(fry.mStand)};
        std::vector<Goap::Fact> gives{regionFact(fry.mStand)};
        std::vector<Goap::Fact> dead;
        for (u32 id : fry.mFleeches)
        {
            pre.push_back({Key::Mud(id), 0});
            dead.push_back({Key::Mud(id), 2});
        }
        gives.insert(gives.end(), dead.begin(), dead.end());
        if (fry.mFarLever != 0)
        {
            gives.push_back({Key::Switch(fry.mFarSwitch), 1});
        }
        if (fry.mPlate > 1)
        {
            gives.push_back({Key::Switch(fry.mPlate), 1});
        }
        for (s32 sw : fry.mClocked)
        {
            gives.push_back({Key::Switch(sw), 1});
        }
        DomainStep step;
        step.mKind = StepKind::eWallFry;
        step.mEntity = lever.mId;
        add("Fry the Fleeches with Lever#" + std::to_string(lever.mId) + "'s electric wall", pre, gives, 800, step);
        for (Goap::Action& a : mD.mActions)
        {
            const DomainStep& s = mD.mSteps[a.mTag];
            if (s.mKind != StepKind::eRescue || std::find(fry.mMuds.begin(), fry.mMuds.end(), s.mEntity) == fry.mMuds.end())
            {
                continue;
            }
            for (const Goap::Fact& f : dead)
            {
                if (std::find(a.mPre.begin(), a.mPre.end(), f) == a.mPre.end())
                {
                    a.mPre.push_back(f);
                }
            }
        }
    }
}

// AE, saving them, the Brewery: a lever whose trap door drops a Mudokon by a bird portal and whose gates let Fleeches out
// (Domain::FleechDrops): one action that gathers the Mudokons of the portal's floor by its gate, pulls the lever, chants
// them all in at once, and then drops the Fleeches through the trap door as they come up after him and shuts them in by
// the portal. Zulag 9's second part (path 21): the lever's Mudokon was "can't be had from here" (the lever waited on the
// Fleeches dead), the path was given up as a side trip, and on the way out through it the Fleeches let out by the gate
// on the door's floor had him 20 times, and the wired Mudokons with him died in the electric walls.
void Domain::Builder::FleechDropRescues()
{
    if (!mNav.Input().mIsAe || !mSaves || !mWorld.mBrewery)
    {
        return;
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        FleechDrop drop;
        if (lever.mKind != EntityKind::eLever || !FleechDrops(mNav, mWorld, lever, &drop))
        {
            continue;
        }
        const Goap::Fact off{Key::Switch(lever.mSwitch), 0};
        std::vector<Goap::Fact> pre{regionFact(drop.mGather), off, {Key::Mud(drop.mDropped), 0}};
        std::vector<Goap::Fact> gives{regionFact(drop.mStand), off, {Key::Mud(drop.mDropped), 1}};
        for (u32 id : drop.mMuds)
        {
            pre.push_back({Key::Mud(id), 0});
            gives.push_back({Key::Mud(id), 1});
        }
        for (u32 id : drop.mFleeches)
        {
            pre.push_back({Key::Mud(id), 0});
            gives.push_back({Key::Mud(id), 2});
        }
        DomainStep step;
        step.mKind = StepKind::eFleechDrop;
        step.mEntity = lever.mId;
        add("Rescue the Mudokons of Lever#" + std::to_string(lever.mId) + " via BirdPortal#" + std::to_string(drop.mPortal) + " and drop its Fleeches", pre, gives, 1500, step);
    }
}

} // namespace BotAe
