#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "DomainHelpers.hpp"

namespace Bot {

s32 Domain::RunFrames(const NavGraph& nav, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    const s32 cells = std::abs(to.mX - from.mX) / std::max(1, NavGraph::GridStep(from.mHalf));
    switch (e.mKind)
    {
        case EdgeKind::eWalk:
        case EdgeKind::eRoll:
            return 4 * std::max(1, cells);
        case EdgeKind::eFall:
        case EdgeKind::eHoistDown:
            return 21;
        case EdgeKind::eHoistUp:
            return 40;
        case EdgeKind::eHop:
            return 16;
        case EdgeKind::eRunJump:
            return 9 + 4 * cells;
        case EdgeKind::eWell:
            return 40;
        default:
            return std::max(6, e.mCost);
    }
}

bool Domain::WantedAsItIs(const Goap::State& start, const Goap::Fact& goal, const std::vector<Goap::Action>& actions, bool spare, const std::vector<Goap::Action>* others, bool usedOnly)
{
    const Goap::Fact asItIs{goal.mKey, 0};
    std::vector<Goap::Fact> uses;
    for (const Goap::Action& a : actions)
    {
        bool needs = false;
        bool same = false;
        bool more = false;
        for (const Goap::Fact& p : a.mPre)
        {
            needs = needs || p == asItIs;
        }
        // (nor led out of a blast's reach and left there, Key::Aside: the Rupture Farms return's path 16, #10005 by Mine#10011
        // was "something else needs it as it is" for its own lead aside, and the mine in the way of its portal never went)
        // (not a step on its own way to its portal: led somewhere and left there for it, Key::LedDown, him with it. AO, saving
        // them: the Rupture Farms return's path 12, #1003 led onto the trap door of 123 and dropped (TrapGathers) was "something
        // else needs it as it is" for that very lead)
        const bool isMud = goal.mKey >= Key::Mud(0) && goal.mKey < Key::LedDown(0);
        const u32 mud = isMud ? goal.mKey - Key::Mud(0) : 0;
        for (const Goap::Fact& e : a.mEffects)
        {
            same = same || e == goal;
            more = more || (e.mKey != asItIs.mKey && !(isMud && (e.mKey == Key::kRegion || e.mKey == Key::LedDown(mud) || e.mKey == Key::Aside(mud))));
        }
        if (needs && !same && more)
        {
            if (!spare)
            {
                return true;
            }
            for (const Goap::Fact& e : a.mEffects)
            {
                if (e.mKey != asItIs.mKey)
                {
                    Goap::AddOnce(uses, e);
                }
            }
        }
    }
    if (uses.empty())
    {
        return false;
    }
    // (AE, with every Mudokon to save: what it is wanted for is had another way too, after it is saved. The Mines' path 1:
    // #33001 by the lever of the teleporter of 115 under the orb of 3267, "Have Mudokon#33001 work Lever#33011", was left
    // for that for good, and Abe pulls that lever himself too. The walkthrough: "the third through the bird portal on the
    // far right".)
    const Goap::Plan plan = Goap::Planner::Find(start, {goal}, actions);
    if (!plan.mFound)
    {
        return true;
    }
    const Goap::State after = Goap::Planner::Apply(start, plan, actions);
    // (usedOnly: what it is wanted for matters only as far as the way out does. FeeCo's path 5, the last time: "Work together
    // SwitchLogic#7006 sw159" takes the blind #2006 and #2007, and 159 only opens the floor at 1012..1062,1240, not on the way
    // out (the door of 151's wheel, and the train's beyond the gate their rescues open). They were left there for it. The
    // walkthrough: "Have them "Follow me" to the right and fall to the bottom level, then chant to save all four".)
    const Goap::Fact leave{Key::kExited, 1};
    if (usedOnly && Goap::Planner::Find(start, {leave}, actions).mFound)
    {
        if (Goap::Planner::Find(after, {leave}, others ? *others : actions).mFound)
        {
            return false;
        }
        // (from where he is now, not where the rescue leaves him: from the portal's floor the way back up to this one is round
        // through the level's other paths, which this path's actions don't have. c62's full run: called down from the ledge at
        // 2137,620, the blind #2006 #2007 were "something else needs it as it is" there, for sw159's floor to the train, the
        // way out by Lever#2016's gate not seen from the portal's floor at 1987,880; and he went round by path 10 all the same.)
        Goap::State back = after;
        back.Set(Key::kRegion, start.Get(Key::kRegion));
        return !Goap::Planner::Find(back, {leave}, others ? *others : actions).mFound;
    }
    // (and with no way out of this path known at all, the level left through its other paths: nothing here is kept for it.
    // c58's full run, the lobby (path 2) given up: from path 5 "the way out of the level from this path is shut", and the
    // blind #2006 #2007 were left for sw159 for good ("something else needs it as it is"), the way out by path 10 all the same.)
    if (usedOnly)
    {
        return false;
    }
    for (const Goap::Fact& use : uses)
    {
        if (!after.Has(use) && !Goap::Planner::Find(after, {use}, others ? *others : actions).mFound)
        {
            return true;
        }
    }
    return false;
}

bool Domain::Strands(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<Goap::Fact>& others)
{
    if (!plan.mFound || plan.mSteps.empty())
    {
        return false;
    }
    // a try strands him only when it loses a way out he had: with none known before it (the exit has no plan, which is
    // when the tries are made at all), going on where it leads is how a way out is found (any's Mudomo vault 12: three
    // slap locks down a one-way hoist open the exit, rf/plan_any.md)
    if (Goap::Planner::Short(start, {{Key::kExited, 1}}, actions) < 0)
    {
        return false;
    }
    const Goap::State then = Goap::Planner::Apply(start, plan, actions);
    if (then.Get(Key::kRegion) == start.Get(Key::kRegion))
    {
        return false;
    }
    if (Goap::Planner::Short(then, {{Key::kRegion, start.Get(Key::kRegion)}}, actions) >= 0 || Goap::Planner::Short(then, {{Key::kExited, 1}}, actions) >= 0)
    {
        return false;
    }
    for (const Goap::Fact& other : others)
    {
        if (then.Get(other.mKey) != other.mValue && Goap::Planner::Short(then, {other}, actions) >= 0)
        {
            return false;
        }
    }
    return true;
}

std::vector<Goap::Fact> Domain::GuessedWay(const Goap::State& start, const Goap::Plan& guessed, const std::vector<Goap::Action>& guessActions, const std::vector<Goap::Action>& actions)
{
    Goap::State at = start;
    std::size_t k = 0;
    for (; k < guessed.mSteps.size(); k++)
    {
        const Goap::Action& g = guessActions[static_cast<std::size_t>(guessed.mSteps[k])];
        bool here = false;
        for (const Goap::Action& a : actions)
        {
            here = here || (a.mName == g.mName && a.mPre == g.mPre && a.mEffects == g.mEffects);
        }
        if (!here)
        {
            break;
        }
        for (const Goap::Fact& f : g.mEffects)
        {
            at.Set(f.mKey, f.mValue);
        }
    }
    if (k == 0 || k == guessed.mSteps.size() || at.Get(Key::kRegion) == start.Get(Key::kRegion))
    {
        return {};
    }
    return {{Key::kRegion, at.Get(Key::kRegion)}};
}

// The state with the switches of the chase spawners' Sligs (ChaseSpawnSwitch, ChaseZoneSwitch) that the actions ask for on: their Sligs dead or gone.
static Goap::State WithChaseSpawnersGone(const Goap::State& state, const std::vector<Goap::Action>& by)
{
    Goap::State gone = state;
    for (const Goap::Action& a : by)
    {
        for (const Goap::Fact& f : a.mPre)
        {
            if (f.mKey >= Key::Switch(World::ChaseSpawnSwitch(0)) && f.mKey < Key::Switch(World::DoorSwitch(0)) && f.mValue == 1)
            {
                gone.Set(f.mKey, 1);
            }
        }
    }
    return gone;
}

bool Domain::StrandsSaves(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<std::vector<Goap::Fact>>& others,
                          const std::vector<Goap::Action>* reach)
{
    const std::vector<Goap::Action>& by = reach ? *reach : actions;
    if (!plan.mFound || plan.mSteps.empty())
    {
        return false;
    }
    const Goap::State then = Goap::Planner::Apply(start, plan, actions);
    // (the switches the plan sets, put back as they were: what a door it shuts takes away comes back with them)
    Goap::State unswitched = then;
    for (const Goap::Fact& f : then.Facts())
    {
        if (f.mKey >= Key::Switch(0) && f.mKey < Key::Mud(0) && start.Get(f.mKey) != f.mValue)
        {
            unswitched.Set(f.mKey, start.Get(f.mKey));
        }
    }
    const Goap::State spawnersGone = WithChaseSpawnersGone(unswitched, by);
    for (const std::vector<Goap::Fact>& other : others)
    {
        // (by the estimate first, then a plan for it found from start: one the estimate reaches but no plan does strands nothing.
        // The Rupture Farms return's path 16: #10000 had an estimate and no plan.)
        // (and only by a switch it sets: with them as they were there is a way again. A way that is one way only, or a Slig it kills,
        // is the planner's to weigh: the Rupture Farms return's path 16, #1003's plan that the estimate said left #4005 none,
        // and #4005 was rescued after it all the same. But a way back that waits on a chase spawner's Slig is his to deal with from
        // where he stands: the return's path 15, #1003's way west and the floor back east along 213 shut by the spawner of 4009,
        // which left #18022 and #18023 in the east that were his, all but two games of the seeds.)
        if (!other.empty() && !then.HasAll(other) && !start.HasAll(other) && Goap::Planner::Short(start, other, by) >= 0 && Goap::Planner::Short(then, other, by) < 0 &&
            (Goap::Planner::Short(unswitched, other, by) >= 0 || Goap::Planner::Short(spawnersGone, other, by) >= 0) && Goap::Planner::Find(start, other, by).mFound)
        {
            return true;
        }
    }
    return false;
}

bool Domain::LeavesAtHand(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<std::vector<Goap::Fact>>& others)
{
    if (!plan.mFound || plan.mSteps.empty())
    {
        return false;
    }
    const Goap::State then = Goap::Planner::Apply(start, plan, actions);
    for (const std::vector<Goap::Fact>& other : others)
    {
        if (other.empty() || then.HasAll(other) || start.HasAll(other))
        {
            continue;
        }
        bool atHand = false;
        for (const Goap::Action& a : actions)
        {
            if (!start.HasAll(a.mPre))
            {
                continue;
            }
            Goap::State after = start;
            for (const Goap::Fact& f : a.mEffects)
            {
                after.Set(f.mKey, f.mValue);
            }
            if (after.HasAll(other))
            {
                atHand = true;
                break;
            }
        }
        if (atHand && Goap::Planner::Short(then, other, actions) < 0)
        {
            return true;
        }
    }
    return false;
}

bool Domain::NearWay(const NavGraph& nav, const std::vector<s32>& way)
{
    if (static_cast<s32>(way.size()) > kNearWayEdges)
    {
        return false;
    }
    for (s32 idx : way)
    {
        if (nav.Edges()[static_cast<std::size_t>(idx)].mKind == EdgeKind::ePortal)
        {
            return false;
        }
    }
    return true;
}

bool Domain::SwitchIsRead(const NavGraph& nav, const World& world, s32 sw)
{
    if (world.mLevelWants.count(sw) != 0)
    {
        return true;
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mSwitch == sw && f.mKind != FeatureKind::eSwitchZone)
        {
            return true;
        }
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mSwitch == sw && e.mKind != EntityKind::eLever && e.mKind != EntityKind::eFootSwitch)
        {
            return true;
        }
    }
    return false;
}

// Everything that can be made true from the start, never mind the order or what it undoes
struct Reach final
{
    std::vector<bool> mReached;
    std::set<s32> mRegions;
    std::set<std::pair<u32, s32>> mFacts;
    const Goap::State* mStart = nullptr;

    bool Holds(const Goap::Fact& f) const
    {
        if (f.mKey == Key::kRegion)
        {
            return mRegions.count(f.mValue) != 0;
        }
        return mFacts.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && mStart->Get(f.mKey) == 0);
    }
};

static Reach MakeReach(const Domain& d)
{
    Reach r;
    r.mStart = &d.mStart;
    r.mReached.assign(d.mActions.size(), false);
    r.mRegions.insert(d.mStart.Get(Key::kRegion));
    for (const Goap::Fact& f : d.mStart.Facts())
    {
        r.mFacts.insert({f.mKey, f.mValue});
    }
    bool grew = true;
    while (grew)
    {
        grew = false;
        for (std::size_t i = 0; i < d.mActions.size(); i++)
        {
            if (r.mReached[i])
            {
                continue;
            }
            bool ok = true;
            for (const Goap::Fact& p : d.mActions[i].mPre)
            {
                ok = ok && r.Holds(p);
            }
            if (d.mActions[i].mSpend.mKey)
            {
                bool some = false;
                for (const auto& f : r.mFacts)
                {
                    some = some || (f.first == d.mActions[i].mSpend.mKey && f.second > 0);
                }
                ok = ok && some;
            }
            if (!ok)
            {
                continue;
            }
            r.mReached[i] = true;
            grew = true;
            for (const Goap::Fact& e : d.mActions[i].mEffects)
            {
                if (e.mKey == Key::kRegion)
                {
                    r.mRegions.insert(e.mValue);
                }
                else
                {
                    r.mFacts.insert({e.mKey, e.mValue});
                }
            }
        }
    }
    return r;
}

std::vector<s32> Domain::ReachableRegions() const
{
    const Reach r = MakeReach(*this);
    return std::vector<s32>(r.mRegions.begin(), r.mRegions.end());
}

std::vector<Goap::Fact> Domain::Reachable() const
{
    const Reach r = MakeReach(*this);
    // Only what some action is waiting for: a switch nothing needs is best left alone (it may well set off a trap)
    std::vector<Goap::Fact> out;
    for (const auto& f : r.mFacts)
    {
        if (mStart.Get(f.first) == f.second)
        {
            continue;
        }
        bool wanted = false;
        for (const Goap::Action& a : mActions)
        {
            // (not by the action that only undoes it: a lever's other way)
            bool undoes = false;
            for (const Goap::Fact& e : a.mEffects)
            {
                undoes = undoes || e.mKey == f.first;
            }
            for (const Goap::Fact& p : a.mPre)
            {
                wanted = wanted || (!undoes && p.mKey == f.first && p.mValue == f.second);
            }
        }
        if (wanted)
        {
            out.push_back({f.first, f.second});
        }
    }
    return out;
}

std::string Domain::Frontier() const
{
    const Reach r = MakeReach(*this);
    s32 cells = 0;
    for (s32 region : mRegions)
    {
        cells += r.mRegions.count(region + 1) ? 1 : 0;
    }
    std::string out = "in reach: " + std::to_string(r.mRegions.size()) + " regions, " + std::to_string(cells) + " of " + std::to_string(mRegions.size()) + " cells.";
    // What stands at the edge of that
    s32 listed = 0;
    for (std::size_t i = 0; i < mActions.size() && listed < 8; i++)
    {
        if (r.mReached[i] || mActions[i].mPre.empty() || !r.Holds(mActions[i].mPre[0]))
        {
            continue;
        }
        for (const Goap::Fact& p : mActions[i].mPre)
        {
            if (!r.Holds(p))
            {
                out += " Blocked: " + mActions[i].mName + " needs " + (p.mKey >= 1000000 ? "Mudokon#" + std::to_string(p.mKey - 1000000) : p.mKey >= 1000 ? "switch " + std::to_string(p.mKey - 1000) : "fact " + std::to_string(p.mKey)) + "=" + std::to_string(p.mValue) + ".";
                listed++;
            }
        }
    }
    return out;
}

std::vector<Goap::Fact> Domain::FrontierSwitches() const
{
    const Reach r = MakeReach(*this);
    std::vector<Goap::Fact> out;
    for (std::size_t i = 0; i < mActions.size(); i++)
    {
        if (r.mReached[i] || mActions[i].mPre.empty() || !r.Holds(mActions[i].mPre[0]))
        {
            continue;
        }
        for (const Goap::Fact& p : mActions[i].mPre)
        {
            if (!r.Holds(p) && p.mKey >= Key::Switch(0) && p.mKey < Key::Mud(0))
            {
                out.push_back(p);
            }
        }
    }
    return out;
}

SideTrip Domain::WeighSideTrip(const NavGraph& nav, const World& world, s32 entryNode, const std::function<bool(const NavFeature&)>& leadsOn)
{
    SideTrip trip;
    // Everything that can be got to, shut doors and all: what opens them isn't looked into from here
    const std::vector<s32> costs = nav.CostsFrom(entryNode, [](const NavEdge& e)
                                                 { return e.mCost; });
    const auto inReach = [&costs](s32 node)
    {
        return node >= 0 && costs[node] >= 0;
    };
    bool portal[2] = {false, false};
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eBirdPortal && e.mRescuePortal && inReach(UseNode(nav, e, nullptr)))
        {
            portal[e.mHalf ? 1 : 0] = true;
        }
    }
    for (const Entity& e : world.mEntities)
    {
        // (nor a sick one he can't cure yet)
        if (e.mKind != EntityKind::eMudokon || e.mGone || SickForNow(nav, world, e))
        {
            continue;
        }
        trip.mThere++;
        const s32 node = UseNode(nav, e, nullptr);
        if (inReach(node))
        {
            trip.mMudokons++;
            trip.mRescuable += portal[e.mHalf ? 1 : 0] ? 1 : 0;
        }
        else if (nav.Input().mIsAe && node >= 0)
        {
            // AE: one on a floor he can't get to, that walks (or drops) to a portal, with a cell he can get to on its
            // screen and on the portal's: talked to and chanted for from there (Domain::PlanFromBelow, the chant in
            // MudokonThing). The Mines' path 7, all twelve of them.
            const auto seen = [&](s32 x, s32 y)
            {
                for (std::size_t i = 0; i < nav.Nodes().size(); i++)
                {
                    if (inReach(static_cast<s32>(i)) && nav.CameraOf(nav.Nodes()[i].mX, nav.Nodes()[i].mY - 5) == nav.CameraOf(x, y - 5))
                    {
                        return true;
                    }
                }
                return false;
            };
            bool saved = false;
            for (const Entity& p : seen(e.CentreX(), e.mY2) ? world.mEntities : NoneOf<Entity>())
            {
                std::vector<s32> way;
                const s32 pnode = p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && p.mHalf == e.mHalf && !saved ? UseNode(nav, p, nullptr) : -1;
                saved = saved || (pnode >= 0 && seen(p.CentreX(), p.mY2) && nav.FindPath(node, pnode, [](const NavEdge& edge)
                                                                              { return edge.mKind == EdgeKind::eWalk || edge.mKind == EdgeKind::eFall ? edge.mCost : -1; }, way));
            }
            trip.mRescuable += saved ? 1 : 0;
        }
    }
    for (const NavExit& x : nav.Exits())
    {
        if ((x.mNode < 0 || inReach(x.mNode)) && (!leadsOn || leadsOn(nav.Input().mFeatures[x.mFeature])))
        {
            trip.mWayBack = true;
        }
    }
    return trip;
}

} // namespace Bot
