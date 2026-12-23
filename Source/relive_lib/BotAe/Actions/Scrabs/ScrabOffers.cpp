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

void Domain::Builder::ScrabThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (entity.mGone || world.mScrabsKilled.count(entity.mId) != 0)
    {
        d.mStart.Set(Key::Mud(entity.mId), 2);
        return;
    }
    if (world.mScrabParked.count(entity.mId) != 0)
    {
        return;
    }
    // A floor of Scrabs with gates that foot switches open, and one that a foot switch shuts again:
    // from a ledge over it one Scrab is taken over, made to kill the rest and the Fleeches down
    // there, and walked in behind the gate that shuts
    const s32 under = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 30);
    if (under < 0)
    {
        return;
    }
    const s32 line = nav.Nodes()[under].mLine;
    bool trap = false;
    for (const Entity& f : world.mEntities)
    {
        const s32 at = f.mKind == EntityKind::eFootSwitch && f.mOp == 1 ? nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30) : -1;
        trap = trap || (at >= 0 && nav.Nodes()[at].mLine == line);
    }
    if (!trap)
    {
        return;
    }
    std::vector<Goap::Fact> gives;
    for (const Entity& other : world.mEntities)
    {
        const s32 at = other.mKind == EntityKind::eScrab || other.mKind == EntityKind::eFleech || other.mKind == EntityKind::eFootSwitch ? nav.NodeAt(other.CentreX(), other.mY2, other.mHalf, 30) : -1;
        if (at < 0 || nav.Nodes()[at].mLine != line)
        {
            continue;
        }
        if (other.mKind == EntityKind::eFootSwitch)
        {
            // (the gates that are only ever opened; the trap's ends shut)
            bool shutAgain = false;
            for (const Entity& off : world.mEntities)
            {
                shutAgain = shutAgain || (off.mKind == EntityKind::eFootSwitch && off.mSwitch == other.mSwitch && off.mOp == 1);
            }
            if (other.mOp == 0 && !shutAgain)
            {
                gives.push_back({Key::Switch(other.mSwitch), 1});
            }
        }
        else
        {
            gives.push_back({Key::Mud(other.mId), 2});
        }
    }
    // It has to be one that can get out to the rest: every shut gate between it and another of them
    // with the foot switch that opens it on this Scrab's side
    bool getsOut = true;
    for (const Entity& other : world.mEntities)
    {
        const s32 at = (other.mKind == EntityKind::eScrab || other.mKind == EntityKind::eFleech) && other.mId != entity.mId ? nav.NodeAt(other.CentreX(), other.mY2, other.mHalf, 30) : -1;
        if (at < 0 || nav.Nodes()[at].mLine != line)
        {
            continue;
        }
        for (const NavFeature& gate : nav.Input().mFeatures)
        {
            const s32 gx = (gate.mX1 + gate.mX2) / 2;
            if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || std::abs(gate.mY2 - entity.mY2) > 30 || gx <= std::min(entity.CentreX(), other.CentreX()) || gx >= std::max(entity.CentreX(), other.CentreX()) || world.Switch(gate.mSwitch) == (gate.mStartClosed ? 1 : 0))
            {
                continue;
            }
            bool opens = false;
            for (const Entity& sw : world.mEntities)
            {
                opens = opens || (sw.mKind == EntityKind::eFootSwitch && sw.mSwitch == gate.mSwitch && sw.mOp == (gate.mStartClosed ? 0 : 1) && (sw.CentreX() < gx) == (entity.CentreX() < gx));
            }
            getsOut = getsOut && opens;
        }
    }
    if (!getsOut)
    {
        return;
    }
    std::set<s32> from;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& spot = nav.Nodes()[n];
        if (spot.mHalf == entity.mHalf && spot.mY < entity.mY2 - 60 && spot.mY > entity.mY2 - 200 && nav.CameraOf(spot.mX, spot.mY - 5) == nav.CameraOf(entity.CentreX(), entity.mY2 - 5) && from.insert(d.mRegions[n]).second)
        {
            step.mKind = StepKind::eScrabRampage;
            step.mEdge = static_cast<s32>(n);
            add("Clear the floor with " + name + " from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), {regionFact(static_cast<s32>(n))}, gives, 2000, step);
        }
    }
}

// A cell in a shut gate itself (the gate's middle): got to from neither side. The Mudanchee vault's path 2: the cell at
// 287 in the gate at 275..300 was taken for one the Scrab shut in right of it got to, and the stretch left of the gate
// never clear; the shutting was planned again and again, x/w7b/b8.
static bool InShutGate(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == n.mHalf && std::abs(f.mY2 - n.mY) * (n.mHalf ? 2 : 1) <= 30 && (f.mX1 + f.mX2) / 2 == n.mX &&
            world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0))
        {
            return true;
        }
    }
    return false;
}

void Domain::Builder::Scrabs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // Scrabs got out of the way without a Scrab's death: lured off the end of their floor (the Mudanchee vault's
    // path 5: "hang again until the Scrab runs over to you, pull back up as he falls over the edge"), and shut in
    // behind a gate by its lever ("pull the lever when the Scrab moves to the right to trap him by the door").
    // What either makes safe is a stretch of floor (ScrabZone); whatever has to be done from a cell a Scrab can
    // get at him on now wants its stretch clear first, where there is a way to clear it.
    {
        std::vector<LooseScrab> loose = LooseScrabs(world);
        // (AO: those that wait before they strike are lured off too: the Scrabanian Temple's path 7, "when the Scrab
        // chases you run to the right ledge and jump up", the one on the lever's ledge, 45 frames' wait)
        for (const LooseScrab& waits : nav.Input().mIsAe ? std::vector<LooseScrab>() : LooseScrabs(world, true))
        {
            loose.push_back(waits);
        }
        const auto reached = [&](s32 node)
        {
            const NavNode& n = nav.Nodes()[node];
            return ScrabReaches(nav, world, n.mX, n.mY, n.mHalf);
        };
        // (and for what wants its stretch clear, AO: the ones that wait before they strike too, still)
        const auto reachedAny = [&](s32 node)
        {
            const NavNode& n = nav.Nodes()[node];
            return ScrabReaches(nav, world, n.mX, n.mY, n.mHalf, true, nullptr, nullptr, nullptr, !nav.Input().mIsAe);
        };
        const auto scrabsIn = [&](s32 zone)
        {
            s32 count = 0;
            for (const LooseScrab& scrab : loose)
            {
                const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
                count += at >= 0 && ScrabZone(nav, at) == zone ? 1 : 0;
            }
            return count;
        };
        std::set<s32> clearable;
        std::set<s32> bellsClearable;
        std::set<s32> landings;
        std::set<s32> tops;
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mKind != EdgeKind::eHoistUp || !tops.insert(e.mTo).second)
            {
                continue;
            }
            const s32 landing = LureLanding(nav, e.mTo);
            const s32 zone = ScrabZone(nav, e.mTo);
            if (landing < 0 || scrabsIn(zone) == 0 || reached(e.mFrom))
            {
                continue;
            }
            const NavNode& t = nav.Nodes()[e.mTo];
            DomainStep step;
            step.mKind = StepKind::eScrabLure;
            step.mEdge = e.mTo;
            add("Lure the Scrabs off the ledge at " + std::to_string(t.mX) + "," + std::to_string(t.mY), {regionFact(e.mFrom)}, {{Key::ScrabClear(zone), 1}, regionFact(e.mTo)}, 400, step);
            clearable.insert(zone);
            landings.insert(ScrabZone(nav, landing));
        }
        for (std::size_t fi = 0; fi < nav.Input().mFeatures.size(); fi++)
        {
            const NavFeature& f = nav.Input().mFeatures[fi];
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1)
            {
                continue;
            }
            const s32 step2 = NavGraph::GridStep(f.mHalf);
            const s32 nl = nav.NodeAt(f.mX1 - step2 / 2, f.mY2, f.mHalf, 30);
            const s32 nr = nav.NodeAt(f.mX2 + step2 / 2, f.mY2, f.mHalf, 30);
            if (nl < 0 || nr < 0)
            {
                continue;
            }
            const s32 zl = ScrabZone(nav, nl);
            const s32 zr = ScrabZone(nav, nr);
            // (AE, saving them: and one on a floor walked onto from the gate's, a lift's platform or the floor past it.
            // The Mudanchee vault's path 2, Secret 15: Scrab #6006 on the lift or left of it as he came in by the portal
            // was in neither stretch, no plan until it walked back right, 60 to 200 frames of the 888 the drills over the
            // Mudokons leave, and one of them cut down: nec/sa15s1, nec/pen2)
            s32 nearGate = 0;
            if (nav.Input().mIsAe && nav.Input().mSaves && scrabsIn(zl) + scrabsIn(zr) == 0)
            {
                std::set<s32> walked{nl};
                std::vector<s32> todo{nl};
                while (!todo.empty())
                {
                    const s32 n = todo.back();
                    todo.pop_back();
                    for (const NavEdge& e : nav.Edges())
                    {
                        if (e.mKind == EdgeKind::eWalk && e.mFrom == n && walked.insert(e.mTo).second)
                        {
                            todo.push_back(e.mTo);
                        }
                    }
                }
                for (const LooseScrab& scrab : loose)
                {
                    const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
                    nearGate += at >= 0 && walked.count(at) ? 1 : 0;
                }
            }
            if (zl == zr || (scrabsIn(zl) + scrabsIn(zr) + nearGate == 0 && !landings.count(zl) && !landings.count(zr)))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mSwitch != f.mSwitch || lever.mOp != 2)
                {
                    continue;
                }
                const s32 at = UseNode(nav, lever, nullptr);
                if (at < 0 || ScrabZone(nav, at) == zl || ScrabZone(nav, at) == zr)
                {
                    continue;
                }
                for (s32 side = 0; side < 2; side++)
                {
                    // side 1: the Scrabs left of the gate, the stretch right of it clear
                    DomainStep step;
                    step.mKind = StepKind::eScrabPen;
                    step.mEntity = lever.mId;
                    step.mOther = static_cast<u32>(fi);
                    step.mEdge = side;
                    add("Shut the Scrabs in " + std::string(side ? "left" : "right") + " of the gate at " + std::to_string((f.mX1 + f.mX2) / 2) + "," + std::to_string(f.mY2) + " with Lever#" + std::to_string(lever.mId),
                        {regionFact(at)}, {{Key::ScrabClear(side ? zr : zl), 1}, {Key::ScrabClear(side ? zl : zr), 0}, {Key::Switch(f.mSwitch), f.mStartClosed ? 0 : 1}}, 600, step);
                    clearable.insert(side ? zr : zl);
                }
            }
        }
        // AO: a Scrab on a lift's platform, sent away on it by a lever that sets the lift's mover going (and back empty
        // with it again: LiftMover.cpp takes the lift back when its switch goes off). The Scrabanian Temple's door 8:
        // "Pull the lever in this little alcove to lower the elevator (and the Scrab) down below ... pull the lever to
        // raise the elevator back up. If the Scrab is still on it then lower it and try again".
        for (const AoScrabLift& l : AoScrabLifts(nav, world))
        {
            DomainStep step;
            step.mKind = StepKind::eScrabLift;
            step.mEntity = l.mLever;
            step.mEdge = l.mCell;
            // (1: one waited for to step on it, ScrabLiftTask's lure)
            step.mOther = l.mStop >= 0 ? 1 : 0;
            std::vector<Goap::Fact> pre{regionFact(l.mUse)};
            if (l.mStop >= 0)
            {
                const NavFeature& stop = nav.Input().mFeatures[l.mStop];
                // (with the lever off, its mover lets the lift down to the stop, and pulled on it takes the Scrab up with
                // it. Not brought down by riding it: the mover takes it back up as he steps off. The Scrabanian Temple's
                // door 6, lever 184 left on from opening the well of 185.)
                const Entity* lever = world.Find(l.mLever);
                if (lever && !world.LiftAtStop(stop.mX1, stop.mX2, nav.Nodes()[l.mCell].mY, stop.mA != 0))
                {
                    pre.push_back(world.Switch(lever->mSwitch) != 0 ? Goap::Fact{Key::Switch(lever->mSwitch), 0} : Goap::Fact{Key::LiftAt(l.mStop), 1});
                }
            }
            std::vector<Goap::Fact> gives{{Key::ScrabClear(l.mZone), 1}};
            for (const s32 z : l.mZones)
            {
                if (z != l.mZone && z >= 0)
                {
                    gives.push_back({Key::ScrabClear(z), 1});
                    bellsClearable.insert(z);
                    mBellsClearable.insert(z);
                }
            }
            add("Send the Scrab on the lift at " + std::to_string(nav.Nodes()[l.mCell].mX) + "," + std::to_string(nav.Nodes()[l.mCell].mY) + " away with Lever#" + std::to_string(l.mLever), pre, gives, 500, step);
            clearable.insert(l.mZone);
            if (l.mStop >= 0)
            {
                mBellsClearable.insert(l.mZone);
            }
        }
        // As things stand: a stretch is clear when a Scrab can get at none of its cells
        // (the stretches a Scrab sent away on a lift walks are only wanted clear for the bells rung on them: crossed
        // onto, they are the way to the lever it is sent away with)
        std::set<s32> stand = clearable;
        stand.insert(bellsClearable.begin(), bellsClearable.end());
        for (s32 zone : stand)
        {
            bool clear = true;
            for (std::size_t i = 0; i < nav.Nodes().size() && clear; i++)
            {
                clear = ScrabZone(nav, static_cast<s32>(i)) != zone || !reachedAny(static_cast<s32>(i)) || (mSaves && nav.Input().mIsAe && InShutGate(nav, world, static_cast<s32>(i)));
            }
            d.mStart.Set(Key::ScrabClear(zone), clear ? 1 : 0);
        }
        // What is done from a cell: there with no Scrab that can get at him
        for (std::size_t i = 0; i < d.mActions.size() && !clearable.empty(); i++)
        {
            const DomainStep& st = d.mSteps[d.mActions[i].mTag];
            s32 node = -1;
            switch (st.mKind)
            {
                case StepKind::eCross:
                    node = nav.Edges()[st.mEdge].mFrom;
                    // (AO: onto it from where none can get at him, OntoAoScrabFloor: where it leads)
                    if (!nav.Input().mIsAe && !reached(node))
                    {
                        node = nav.Edges()[st.mEdge].mTo;
                    }
                    break;
                case StepKind::eUse:
                case StepKind::eScrabPen:
                {
                    const Entity* entity = world.Find(st.mEntity);
                    node = entity ? UseNode(nav, *entity, nullptr) : -1;
                    break;
                }
                case StepKind::eExit:
                    node = nav.Exits()[st.mEdge].mNode;
                    break;
                // (and the bells rung from a cell: the Scrabanian Temple's door 6, rung under the Scrab, which was led off
                // its floor but not sent away, and was on him)
                case StepKind::eBells:
                    node = st.mEdge;
                    break;
                default:
                    break;
            }
            // (the bells whatever the Scrab is doing now: one led off and back again is on him as he chants)
            if (node >= 0 && (reachedAny(node) || st.mKind == StepKind::eBells) && (clearable.count(ScrabZone(nav, node)) || (st.mKind == StepKind::eBells && bellsClearable.count(ScrabZone(nav, node)))))
            {
                d.mActions[i].mPre.push_back({Key::ScrabClear(ScrabZone(nav, node)), 1});
            }
        }
    }
}

} // namespace BotAe
