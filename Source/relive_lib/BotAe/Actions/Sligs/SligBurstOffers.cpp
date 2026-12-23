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
#include "Bursts/Bursts.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO, saving them: a Slig that is taken over as one of a pair, its screen's other Slig shooting it first, taken over alone where some
// action kills that other Slig first (a "hello" off its floor's end, GreetOffs): with it dead the cells it kept him out of are open, and
// the one taken over is not shot as it is. Those take-overs are made as the plain ones, with that Slig assumed dead for the cells, and
// need it dead (Mud 2) first. The Stock Yards' path 1: Slig#8007 off its floor's end, then Slig#8006 and its bomb from 5385,1276.
void Domain::Builder::SligBurstsDeadFirst()
{
    if (mNav.Input().mIsAe || !mSaves)
    {
        return;
    }
    std::set<std::pair<u32, u32>> done;
    const std::size_t count = mD.mActions.size();
    for (std::size_t i = 0; i < count; i++)
    {
        const DomainStep step = mD.mSteps[mD.mActions[i].mTag];
        if (step.mKind != StepKind::eBurstSlig || step.mPair == 0 || !done.insert({step.mEntity, step.mPair - 1}).second)
        {
            continue;
        }
        const u32 dead = step.mPair - 1;
        bool killable = false;
        for (std::size_t k = 0; k < count && !killable; k++)
        {
            const Goap::Fact fact{Key::Mud(dead), 2};
            killable = k != i && mD.mSteps[mD.mActions[k].mTag].mKind != StepKind::eBurstSlig &&
                       std::find(mD.mActions[k].mEffects.begin(), mD.mActions[k].mEffects.end(), fact) != mD.mActions[k].mEffects.end();
        }
        if (killable)
        {
            SligBursts(step.mEntity, dead);
        }
    }
}

void Domain::Builder::SligBursts(u32 onlySlig, u32 deadId)
{
    Domain& d = mD;
    // (the second pass: one Slig, the other assumed dead for the cells, and what it adds kept with that dead first)
    const std::size_t first = d.mActions.size();
    const s32 deadWas = deadId != 0 ? d.mStart.Get(Key::Mud(deadId)) : 0;
    if (deadId != 0)
    {
        d.mStart.Set(Key::Mud(deadId), 2);
    }
    struct DeadFirst
    {
        Domain& mD;
        std::size_t mFirst;
        u32 mOnly;
        u32 mDead;
        s32 mWas;
        ~DeadFirst()
        {
            if (mDead == 0)
            {
                return;
            }
            mD.mStart.Set(Key::Mud(mDead), mWas);
            std::vector<Goap::Action> keep(mD.mActions.begin(), mD.mActions.begin() + static_cast<std::ptrdiff_t>(mFirst));
            for (std::size_t k = mFirst; k < mD.mActions.size(); k++)
            {
                Goap::Action a = mD.mActions[k];
                if (mD.mSteps[a.mTag].mKind != StepKind::eBurstSlig || mD.mSteps[a.mTag].mEntity != mOnly || mD.mSteps[a.mTag].mPair != 0)
                {
                    continue;
                }
                a.mPre.push_back({Key::Mud(mDead), 2});
                a.mName += ", Slig#" + std::to_string(mDead) + " dead first";
                a.mCost += 100;
                keep.push_back(a);
            }
            mD.mActions = keep;
        }
    } deadFirst{d, first, onlySlig, deadId, deadWas};
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        void (Domain::Builder::*mAsk)(Bursts&);
    };
    static const Part kParts[] = {
        // AE, saving them: the raid on a sad Mudokon's keeper (SadKeeper): a Slig taken over from a cell to shoot it.
        {"RaidASadMudokonsKeeperInAe", &Domain::Builder::RaidASadMudokonsKeeperInAe},
        // For each Slig there is to take over: from which cells, what it is made to do, and what that needs.
        {"OfferEachSligTakenOverAndBurst", &Domain::Builder::OfferEachSligTakenOverAndBurst},
    };
    Bursts bursts{onlySlig};
    for (const Part& part : kParts)
    {
        (this->*part.mAsk)(bursts);
    }
}

void Domain::Builder::SpawnedSligTakeOvers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe)
    {
        return;
    }
    // What lets them out: a lever, or (a zone that sets a switch when he is in it, an invisible switch) the first cell he
    // stands in in the zone
    struct Trigger final
    {
        const Entity* mLever = nullptr;
        s32 mSwitch = 0;
        bool mHalf = false;
        s32 mNode = -1;
    };
    std::vector<Trigger> triggers;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch > 1 && world.Switch(lever.mSwitch) == 0)
        {
            triggers.push_back({&lever, lever.mSwitch, lever.mHalf, -1});
        }
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eSwitchZone || f.mA != 0 || f.mSwitch <= 1 || world.Switch(f.mSwitch) != 0)
        {
            continue;
        }
        // (a cell of it with no hazard, else one with a hazard that has a region of its own, which the crossings into it get
        // rid of first: the Rupture Farms return's path 2, the zone of 200 at 3448..3527,233 on the four mines of 3424..3523,
        // whose Slig#5006 "will arrive just after the blast")
        const s32 cell = ZoneTriggerCell(nav, d.mRegions, f);
        if (cell >= 0)
        {
            triggers.push_back({nullptr, f.mSwitch, nav.Nodes()[cell].mHalf, cell});
        }
    }
    for (const Trigger& t : triggers)
    {
        const s32 sw = t.mSwitch;
        for (std::size_t i = 0; i < world.mEntities.size() && i < world.mTlvs.size(); i++)
        {
            const Entity& slig = world.mEntities[i];
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mLive || slig.mSwitch != sw || slig.mHalf != t.mHalf || slig.mInputs[0] != 1 || !pTlv ||
                pTlv->mTlvType != ReliveTypes::eSligSpawner || d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            // (it comes down onto the cell he pulls from, the side of the lever that is, and waits a while before it shoots
            // at what it sees)
            // (use: where it comes down, and is back at after; at: where he is for it)
            s32 side = 0;
            s32 use = t.mLever ? SpawnLandsOn(nav, *t.mLever, slig, &side) : -1;
            // (a zone's: the cell of the floor it comes out onto nearest it, a spawner in the void past the screen's edge too:
            // Slig#5008's at 6351..6375 by the first cell of 313, 6384)
            for (std::size_t n = 0; !t.mLever && n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mHalf == slig.mHalf && std::abs(c.mY - slig.mY2) <= 30 && std::abs(c.mX - slig.CentreX()) <= 2 * NavGraph::GridStep(c.mHalf) &&
                    (use < 0 || std::abs(c.mX - slig.CentreX()) < std::abs(nav.Nodes()[use].mX - slig.CentreX())))
                {
                    use = static_cast<s32>(n);
                }
            }
            const s32 at = t.mLever ? use : t.mNode;
            if (t.mLever && (use < 0 || d.mRegions[use] < 0 || static_cast<const relive::Path_Slig*>(pTlv)->mShootOnSightDelay < 60))
            {
                continue;
            }
            // (AO: a zone's: one that comes down on his screen onto a floor that is not his and that it can't get to his from,
            // where he takes it over as it comes. The Rupture Farms return's path 15, the ledge of 214 over the floor of 313: the
            // zone of 6428..6521 lets out Slig#5008 under him; "possess the Slig who arrives on the scene ... go left and shoot
            // the Sligs in this room". Left to be, it walked the floor of 313 that was his way back for good.)
            std::vector<s32> toHim;
            if (!t.mLever && (use < 0 || nav.CameraOf(nav.Nodes()[use].mX, nav.Nodes()[use].mY - 5) != nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5) ||
                              std::abs(nav.Nodes()[use].mY - nav.Nodes()[at].mY) <= 40 || nav.FindPath(use, at, SligWays(nav, world, false), toHim)))
            {
                ChaserBurst(slig, sw, use, at);
                continue;
            }
            const auto base = [&]()
            {
                DomainStep step;
                if (t.mLever)
                {
                    step.mKind = StepKind::eUse;
                    step.mEntity = t.mLever->mId;
                    step.mOther = side == 1 ? 1 : 0;
                }
                else
                {
                    step.mKind = StepKind::eZone;
                    step.mEdge = t.mNode;
                    step.mOther = static_cast<u32>(sw);
                }
                return step;
            };
            const std::string what = t.mLever ? "Use Lever#" + std::to_string(t.mLever->mId) + " sw" + std::to_string(sw) + " on" :
                                                "Walk into the zone of switch " + std::to_string(sw) + " at " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY);
            // (not one on the screen of a security claw whose alarm lets out Sligs: the shot sets it off, Sligs come down on
            // the floors there, and the one taken over is no use against them where it has to be back for him. The Rupture
            // Farms return's path 4, the Slig of 2651 by the claw of 2514: three let out onto the floor of 774 that is his
            // way on, and he was shot there sixty times.)
            const std::set<s32> alarmCams = AlarmCams(nav, world);
            // (where it shoots each other Slig it can get to from: the cell it is walked to, and from which it can get back to
            // his floor, the lift it took down ridden back up for him (ClearSligTask): not one it can only drop down to)
            const auto reach = [&](s32 from, const Entity& other, s32* cost = nullptr) -> s32
            {
                const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                const s32 tcam = nav.CameraOf(tx, ty - 5);
                if (alarmCams.count(tcam) != 0)
                {
                    return -1;
                }
                std::vector<s32> way;
                if (!nav.FindPath(from, [&nav, tx, ty, tcam](s32 x)
                                  { const NavNode& c = nav.Nodes()[x];
                                    return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                           !WallBetween(nav, c.mX, tx, c.mY, c.mHalf); },
                                  SligWays(nav, world, false), way, cost))
                {
                    return -1;
                }
                const s32 end = way.empty() ? from : nav.Edges()[way.back()].mTo;
                std::vector<s32> back;
                if (end != use && !nav.FindPath(end, use, SligWays(nav, world, false), back))
                {
                    return -1;
                }
                return end;
            };
            std::vector<std::pair<const Entity*, s32>> targets;
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                {
                    continue;
                }
                const s32 end = reach(use, other);
                if (end < 0)
                {
                    continue;
                }
                targets.push_back({&other, end});
                DomainStep step = base();
                step.mTarget = other.mId + 1;
                add(what + ", take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" +
                        std::to_string(other.mId) + " with it",
                    {regionFact(at), {Key::Switch(sw), 0}}, {{Key::Switch(sw), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}}, 600, step);
            }
            // (and on from there to a second, a little cheaper: the guide's way has the one Slig kill all it can get to, "go right
            // and kill both the Sligs in this room. Take the elevator down ... Continue down and head right and kill the Slig
            // across the gap". Walked on after its first alone, it was burst, and the Slig of 2651 across the gap of the claw's
            // screen shot him there.)
            for (const auto& first : targets)
            {
                for (const auto& second : targets)
                {
                    if (first.first == second.first || reach(first.second, *second.first) < 0)
                    {
                        continue;
                    }
                    DomainStep step = base();
                    step.mTarget = first.first->mId + 1;
                    step.mTargetsAfter = {second.first->mId + 1};
                    add(what + ", take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" +
                            std::to_string(first.first->mId) + ", then Slig#" + std::to_string(second.first->mId) + " with it",
                        {regionFact(at), {Key::Switch(sw), 0}},
                        {{Key::Switch(sw), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(first.first->mId), 2}, {Key::Mud(second.first->mId), 2}}, 590, step);
                }
            }
            // (and all it can get to, one after the other, the nearest next each time, cheaper still: the Rupture Farms return's
            // path 4, the two by the lift's top and the two by its bottom, which the plan with two of them left to come down on
            // the floor of 774 under the lift, in his way)
            std::vector<const Entity*> chain;
            for (s32 at = use; chain.size() < targets.size();)
            {
                const Entity* next = nullptr;
                s32 nextEnd = -1;
                s32 nextCost = 0;
                for (const auto& t : targets)
                {
                    s32 cost = 0;
                    const s32 end = std::find(chain.begin(), chain.end(), t.first) == chain.end() ? reach(at, *t.first, &cost) : -1;
                    if (end >= 0 && (!next || cost < nextCost))
                    {
                        next = t.first;
                        nextEnd = end;
                        nextCost = cost;
                    }
                }
                if (!next)
                {
                    break;
                }
                chain.push_back(next);
                at = nextEnd;
            }
            if (chain.size() >= 3)
            {
                DomainStep step = base();
                step.mTarget = chain[0]->mId + 1;
                std::string names = std::to_string(chain[0]->mId);
                std::vector<Goap::Fact> gives{{Key::Switch(sw), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(chain[0]->mId), 2}};
                for (std::size_t k = 1; k < chain.size(); k++)
                {
                    step.mTargetsAfter.push_back(chain[k]->mId + 1);
                    names += ", Slig#" + std::to_string(chain[k]->mId);
                    gives.push_back({Key::Mud(chain[k]->mId), 2});
                }
                add(what + ", take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" + names + " with it",
                    {regionFact(at), {Key::Switch(sw), 0}}, gives, 580, step);
            }
        }
    }
}

// AO, saving them: a zone's Slig that starts out after him (Slig::Brain_StartChasing) and comes on his screen to the floor he
// is on, where a lever's trap door that shuts by itself is his way down (TimedTrapDoors' "and at once"): it runs after him onto
// that door, and down through it with him when it opens, where it shoots him by the Sligs he takes over there. The guide's way,
// the Rupture Farms return's path 16: "Run and jump to the ledge and possess the Slig who just ran in. Explode him then pull the
// lever to go down." Measured there: let out at 3287,213 by the zone of 172 at 3551..3645,313, it ran off its ledge to the
// door of 3537 and fell with him to 695, where "a Slig is awake next to Abe at 3537,694" shot him by Slig#9010, six times a
// seed; and alive, its spawner shut the way back east along 213 (GameView::MarkChaseSpawnEntries). Taken over as it comes from
// the zone's cell (ClearSligTask's ambush, the zone's step with mEntity) and burst, and only then the lever and through.
// (the guard is the other half of ChaserBurst's take-over: past the zone, with that to be planned, its floor waits for it.
// With none, it shut the floor for good: the Board Room's path 6, the zone of switch 66 under the spawners of 1196 and 1245 on
// 234, the only way to the end through the door down to 334 and along it, and he went back and forth between paths 6 and 11
// till he was stuck. As before the guard, it is gone through as it is.)
// (a spawner's chasing Slig dead is what its screen's floors wait on, as its burst has: ChaseSpawnSwitch and ChaseZoneSwitch. Rupture Farms'
// path 15, Slig#2002: killed by the grenade from 2587,214, the way back east along the floor of its screen still "lacked" 503002 and the rescues
// of Secret A had no way out; the return's path 16, Slig#3005: "take over as it comes and burst it" gave only the kill, and the plan for the room
// below found no way out.) One pass over every action, so that no way of killing one is left out.
void Domain::Builder::ChaseKillsOpenItsFloors()
{
    GiveChaseKillsTheirFloors(mWorld, mNav.Input().mIsAe, mD.mActions);
}

void Domain::Builder::ChaseZoneGuardsWithNoWay()
{
    if (mNav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mSwitch <= 1 || e.mInputs[0] != 1 || e.mGone)
        {
            continue;
        }
        const Goap::Fact open{Key::Switch(World::ChaseZoneSwitch(e.mId)), 1};
        bool way = mD.mStart.Has(open);
        for (const Goap::Action& a : mD.mActions)
        {
            way = way || std::find(a.mEffects.begin(), a.mEffects.end(), open) != a.mEffects.end();
        }
        if (!way)
        {
            mD.mStart.Set(open.mKey, 1);
        }
    }
}

void Domain::Builder::ChaserBurst(const Entity& slig, s32 sw, s32 use, s32 at)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe || !mSaves || use < 0 || at < 0 || world.Switch(sw) != 0)
    {
        return;
    }
    const s32 cam = nav.CameraOf(nav.Nodes()[use].mX, nav.Nodes()[use].mY - 5);
    std::vector<s32> toHim;
    if (nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5) != cam || !nav.FindPath(use, at, SligWays(nav, world, false), toHim))
    {
        return;
    }
    const Goap::Fact dead{Key::Mud(slig.mId), 2};
    std::vector<Goap::Action*> doors;
    for (Goap::Action& a : d.mActions)
    {
        if (a.mTag < 0 || a.mTag >= static_cast<s32>(d.mSteps.size()))
        {
            continue;
        }
        const DomainStep& s = d.mSteps[a.mTag];
        if (s.mKind != StepKind::eTimedDoor || s.mEdge < 0)
        {
            continue;
        }
        const NavNode& from = nav.Nodes()[nav.Edges()[s.mEdge].mFrom];
        std::vector<s32> toDoor;
        if (nav.CameraOf(from.mX, from.mY - 5) != cam || !nav.FindPath(use, nav.Edges()[s.mEdge].mFrom, SligWays(nav, world, false), toDoor) ||
            std::find(a.mPre.begin(), a.mPre.end(), dead) != a.mPre.end())
        {
            continue;
        }
        doors.push_back(&a);
    }
    // (and the plain way through the same door, the lever pulled before: the chaser is on the door all the same)
    std::vector<Goap::Action*> plain;
    for (Goap::Action& a : d.mActions)
    {
        if (a.mTag < 0 || a.mTag >= static_cast<s32>(d.mSteps.size()) || d.mSteps[a.mTag].mKind != StepKind::eCross ||
            std::find(a.mPre.begin(), a.mPre.end(), dead) != a.mPre.end())
        {
            continue;
        }
        for (const Goap::Action* door : doors)
        {
            if (d.mSteps[door->mTag].mEdge == d.mSteps[a.mTag].mEdge)
            {
                plain.push_back(&a);
                break;
            }
        }
    }
    doors.insert(doors.end(), plain.begin(), plain.end());
    const bool any = !doors.empty();
    // (chanted at from a cell of its screen it can't come back to once it is down on his floor, the nearest to the zone's: there it
    // is never level with him. Measured, path 16: chanted at from the zone's cell at 3637,313, its take-over was under way at
    // frame 101 after it was let out and its shot came at 103; from the ledge of 214, gone to as it ran off it (at 3412 by
    // frame 74), it was his at 140, and it walked the floor under him till then.)
    s32 chant = -1;
    if (any)
    {
        const std::vector<s32> costs = nav.CostsFrom(at, [](const NavEdge& e) { return e.mCost; });
        for (std::size_t n = 0; n < nav.Nodes().size() && n < costs.size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            std::vector<s32> back;
            if (costs[n] < 0 || c.mHazard || c.mHalf != slig.mHalf || nav.CameraOf(c.mX, c.mY - 5) != cam || std::abs(c.mY - nav.Nodes()[at].mY) <= 40 ||
                nav.FindPath(at, static_cast<s32>(n), SligWays(nav, world, false), back) || (chant >= 0 && costs[n] >= costs[static_cast<std::size_t>(chant)]))
            {
                continue;
            }
            chant = static_cast<s32>(n);
        }
    }
    if (chant < 0)
    {
        // (none: as before, the lever and through as it is)
        return;
    }
    for (Goap::Action* a : doors)
    {
        a->mPre.push_back(dead);
    }
    DomainStep step;
    step.mKind = StepKind::eZone;
    step.mEdge = at;
    step.mOther = static_cast<u32>(sw);
    step.mEntity = slig.mId;
    step.mLure = chant + 1;
    add("Walk into the zone of switch " + std::to_string(sw) + " at " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY) + ", take over Slig#" +
            std::to_string(slig.mId) + " it lets out and burst it",
        {regionFact(at), {Key::Switch(sw), 0}}, {{Key::Switch(sw), 1}, dead, regionFact(chant)}, 600, step);
}

} // namespace BotAe

