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

void Domain::Builder::SwitchLogicThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
    // Done already: nothing to plan, and the Mudokons it took are free again
    if (world.Switch(entity.mSwitch) == (entity.mOp == 1 ? 0 : 1))
    {
        // (a tasks door's "all on" is no switch of the game's: it is not among the ones read)
        if (entity.mSwitch >= 256)
        {
            d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        }
        return;
    }
    // (one that only follows another switch is set with it: see add)
    if (entity.mHoldOnly)
    {
        return;
    }
    // AE, with Mudokons to save: wheels on a floor he can't get to, worked from the floor under it (PlanFromBelow).
    // He goes between the lever that drops them, the cells over them on their screen and that floor: one region.
    if (mSaves && nav.Input().mIsAe)
    {
        Team below;
        std::vector<Goap::Fact> belowPre;
        if (PlanFromBelow(nav, world, entity, mAbeNode, below, belowPre))
        {
            const Entity* lever = below.mLever ? world.Find(below.mLever) : nullptr;
            const s32 leverNode = lever ? UseNode(nav, *lever, nullptr) : -1;
            if (!lever || (leverNode >= 0 && d.mRegions[leverNode] == d.mRegions[below.mLead]))
            {
                s32 drops = 0;
                for (u32 id : below.mMuds)
                {
                    const Entity* mud = world.Find(id);
                    s32 mx = 0;
                    s32 my = 0;
                    if (mud)
                    {
                        MudAt(*mud, mx, my);
                    }
                    drops += mud && below.mDrop >= 0 && nav.NodeAt(mx, my, mud->mHalf, 30) >= 0 && nav.Nodes()[nav.NodeAt(mx, my, mud->mHalf, 30)].mLine != nav.Nodes()[nav.Edges()[below.mDrop].mTo].mLine ? 1 : 0;
                }
                belowPre.insert(belowPre.begin(), regionFact(below.mLead));
                step.mKind = StepKind::eTogether;
                add("Work together " + name + " sw" + std::to_string(entity.mSwitch) + " from " + std::to_string(nav.Nodes()[below.mLead].mX) + "," + std::to_string(nav.Nodes()[below.mLead].mY) + " under their floor, " +
                        std::to_string(drops) + " of them dropped onto it first",
                    belowPre, {{Key::Switch(entity.mSwitch), entity.mOp == 1 ? 0 : 1}}, 1500 + 800 * drops, step);
                return;
            }
        }
    }
    Team team;
    std::vector<Goap::Fact> teamPre;
    if (PlanTogether(nav, world, entity, team, teamPre))
    {
        const Entity* wheel = world.Find(team.mAbeWheel);
        teamPre.insert(teamPre.begin(), regionFact(UseNode(nav, *wheel, nullptr)));
        // (one of the team that works a lever in anger is sorried first: it follows no one as it is, and the
        // switch of its lever, which the wheels may want one way, is turned over and over until then. Zulag 5's
        // Mudokon at lever 139 on the ledge over the Sloggies' pit: "Bring the Mudokon here to the wheels".)
        for (u32 id : team.mMuds)
        {
            const Entity* mud = world.Find(id);
            const Goap::Fact calm{Key::Calm(id), 1};
            if (mud && AngryWorker(*mud) && std::find(teamPre.begin(), teamPre.end(), calm) == teamPre.end())
            {
                teamPre.push_back(calm);
            }
        }
        // Drills along the floor the Mudokons are brought by, that a lever stops or slows: that first. A
        // Mudokon is not timed under a drill as he is. (The brewery's third Zulag: "pulling the levers
        // to stop most of the drills ... The drills move slow enough now that you can lead the whole
        // group past them". Led back as they ran, the first one was drilled.)
        {
            s32 x1 = wheel->CentreX();
            s32 x2 = wheel->CentreX();
            for (u32 id : team.mMuds)
            {
                if (const Entity* mud = world.Find(id))
                {
                    x1 = std::min(x1, mud->mLive ? mud->mLiveX : mud->CentreX());
                    x2 = std::max(x2, mud->mLive ? mud->mLiveX : mud->CentreX());
                }
            }
            for (const Entity& drill : world.mEntities)
            {
                if (drill.mKind != EntityKind::eDrill || drill.mGone || drill.mInputs[0] != 1 || drill.mSwitch <= 1 || drill.mHalf != wheel->mHalf || std::abs(drill.mY2 - wheel->mY2) > 40 ||
                    drill.CentreX() < x1 || drill.CentreX() > x2)
                {
                    continue;
                }
                bool lever = false;
                for (const Entity& l : world.mEntities)
                {
                    lever = lever || (l.mKind == EntityKind::eLever && l.mSwitch == drill.mSwitch);
                }
                const Goap::Fact stopped{Key::Switch(drill.mSwitch), drill.mInputs[1] ? 1 : 0};
                if (lever && std::find(teamPre.begin(), teamPre.end(), stopped) == teamPre.end())
                {
                    teamPre.push_back(stopped);
                }
            }
            // And the ones by them that come down each time a lever is pulled, with a Mudokon at that
            // lever pulling it in anger: sorry to him first ("hop across and say Sorry to each of the top
            // Mudokons": the Mudokons of that Zulag sit between two pairs of such drills, and Abe was
            // drilled talking to them).
            for (const Entity& drill : world.mEntities)
            {
                if (drill.mKind != EntityKind::eDrill || drill.mGone || drill.mInputs[0] != 2 || drill.mSwitch <= 1 || drill.mHalf != wheel->mHalf || std::abs(drill.mY2 - wheel->mY2) > 40 ||
                    drill.CentreX() < x1 - 100 || drill.CentreX() > x2 + 100)
                {
                    continue;
                }
                for (const Entity& l : world.mEntities)
                {
                    if (l.mKind != EntityKind::eLever || l.mSwitch != drill.mSwitch)
                    {
                        continue;
                    }
                    for (const Entity& mud : world.mEntities)
                    {
                        const Goap::Fact calm{Key::Calm(mud.mId), 1};
                        if (AngryWorker(mud) && mud.CentreX() >= l.mX1 - 30 && mud.CentreX() <= l.mX2 + 30 && std::abs(mud.mY2 - l.mY2) < 30 && std::find(teamPre.begin(), teamPre.end(), calm) == teamPre.end())
                        {
                            teamPre.push_back(calm);
                        }
                    }
                }
            }
        }
        step.mKind = StepKind::eTogether;
        add("Work together " + name + " sw" + std::to_string(entity.mSwitch), teamPre, {{Key::Switch(entity.mSwitch), entity.mOp == 1 ? 0 : 1}}, 600, step);
        return;
    }
    // Several wheels that only count while they turn have to be turned at once: without Mudokons for
    // them there's nothing to do. (Ones that stay on are turned one after the other.)
    s32 wheelInputs = 0;
    for (s32 input : entity.mInputs)
    {
        for (const Entity& w : world.mEntities)
        {
            wheelInputs += input > 1 && w.mKind == EntityKind::eWorkWheel && w.mSwitch == input && w.mHoldOnly ? 1 : 0;
        }
    }
    if (wheelInputs >= 2)
    {
        return;
    }
    // (AE save_all: nor wheels whose logic wants them all on within a short while, a multi switch controller that sets its
    // inputs off again once that is past (MultiSwitchController::WaitingForAllOn): he can't turn two of them in time on his
    // own. Necrum's path 3, five wheels within 60 frames: with its sick Mudokons left out, he went round them one by one
    // and back to the first for 30,000 frames.)
    s32 wheelsOn = 0;
    const bool inTime = mSaves && nav.Input().mIsAe && entity.mSwitch < 256 && entity.mState > 0 && entity.mState <= kLeversTogether;
    for (s32 input : entity.mInputs)
    {
        for (const Entity& w : inTime ? world.mEntities : NoneOf<Entity>())
        {
            wheelsOn += input > 1 && w.mKind == EntityKind::eWorkWheel && w.mSwitch == input ? 1 : 0;
        }
    }
    if (wheelsOn >= 2)
    {
        return;
    }
    std::vector<Goap::Fact> pre;
    for (s32 input : entity.mInputs)
    {
        // 0 is no switch and 1 is the one that is always on
        if (input > 1)
        {
            const Goap::Fact fact{Key::Switch(input), 1};
            bool have = false;
            for (const Goap::Fact& p : pre)
            {
                have = have || p == fact;
            }
            if (!have)
            {
                pre.push_back(fact);
            }
        }
    }
    step.mKind = StepKind::eLogic;
    {
        std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), entity.mOp == 1 ? 0 : 1}};
        // (a tasks door with its hubs all on sets its own switch too: the Barracks' path 14, whose
        // door's 218 is what the hub's door to the war room wants of it)
        // (only where every hub is a lever's: with that switch in the plan the block is planned as
        // one thing, and the blocks whose hubs are wheels and locks were got through one switch at
        // a time, in an order the one plan does not keep. The Barracks' path 7 so planned went to
        // take its flying Slig over from 1287,620 first, and died there. To be mended there.)
        bool levers = true;
        for (s32 input : entity.mInputs)
        {
            bool lever = input <= 1;
            for (const Entity& l : world.mEntities)
            {
                lever = lever || (l.mKind == EntityKind::eLever && l.mSwitch == input);
            }
            levers = levers && lever;
        }
        if (levers && entity.mSwitch >= 256 && entity.mState > 1 && entity.mState < 256)
        {
            gives.push_back({Key::Switch(entity.mState), 1});
        }
        add(name + " sw" + std::to_string(entity.mSwitch), pre, gives, 1, step);
    }
}

void Domain::Builder::MineCarThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    Domain& d = mD;
    // From where it stands to either end of each of its floors that has a floor to get out on: which
    // of them it can get to is found by driving
    const s32 carX = entity.mLive ? entity.mLiveX : entity.CentreX();
    const s32 carY = entity.mLive ? entity.mLiveY : entity.mY2;
    const s32 node = nav.NodeAt(carX, carY, entity.mHalf, 30);
    if (node < 0)
    {
        return;
    }
    const s32 cell = NavGraph::GridStep(entity.mHalf);
    // The slam doors and the like across its floors have to be open
    std::vector<Goap::Fact> open = {regionFact(node)};
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eBarrier || f.mHalf != entity.mHalf || f.mSwitch <= 1)
        {
            continue;
        }
        for (const NavLine& line : nav.Input().mLines)
        {
            if (line.mType == kMineCarFloor && line.mY1 >= f.mY1 && line.mY1 <= f.mY2 && f.mX2 >= std::min(line.mX1, line.mX2) && f.mX1 <= std::max(line.mX1, line.mX2))
            {
                open.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                break;
            }
        }
    }
    // (AE, saving them: the UXBs on its floor that it is driven over on the way along that floor are blown up by it, as good
    // as turned off. The Mines' path 5: the three of 3237..3287 by the portal of 3312, "use the car to blow up the three
    // UXBs on the right by the bird portal". Without it they were turned off on foot, and he died at them a dozen times.
    // (RideCarTask stops short of one with a blind Mudokon past it and turns that one off on foot.))
    const auto ridden = [&](s32 from, s32 dest)
    {
        std::vector<Goap::Fact> gives{regionFact(dest)};
        const NavNode& a = nav.Nodes()[from];
        const NavNode& b = nav.Nodes()[dest];
        if (!mSaves || !nav.Input().mIsAe || a.mLine != b.mLine)
        {
            return gives;
        }
        for (const Entity& uxb : mWorld.mEntities)
        {
            const s32 ux = uxb.CentreX();
            if (uxb.mKind == EntityKind::eUxb && !uxb.mGone && uxb.mHalf == entity.mHalf && uxb.mSwitch > 1 && std::abs(uxb.mY2 - a.mY) <= 12 && ux > std::min(a.mX, b.mX) &&
                ux < std::max(a.mX, b.mX) + cell / 2 && (ux - a.mX) * (b.mX - a.mX) > 0)
            {
                gives.push_back({Key::Switch(uxb.mSwitch), 1});
            }
        }
        return gives;
    };
    // (AE, saving them: not from where it stands towards a blind Mudokon just behind it, a few cells off on its floor: one led
    // behind the car to be out of its way. The car stops for him at once and he is to be led past it, back the way he was
    // led from, which the UXBs there shut. The Mines' path 5: #9000 led back to 2212 from the car of 2287, then "Ride to
    // 1412,720" planned to go round to the portal of 3312 another way, failed ten times over 30,000 frames.)
    const auto towardLed = [&](s32 dest)
    {
        const NavNode& at = nav.Nodes()[node];
        const s32 dir = nav.Nodes()[dest].mX > at.mX ? 1 : -1;
        for (const Entity& mud : mSaves && nav.Input().mIsAe ? mWorld.mEntities : NoneOf<Entity>())
        {
            s32 mx = 0;
            s32 my = 0;
            MudAt(mud, mx, my);
            if (mud.mKind == EntityKind::eMudokon && mud.mBlind && !mud.mGone && mud.mHalf == entity.mHalf && !d.mStart.Has({Key::Mud(mud.mId), 1}) && std::abs(my - at.mY) <= 25 &&
                (mx - at.mX) * dir > 0 && std::abs(mx - at.mX) <= 4 * cell)
            {
                return true;
            }
        }
        return false;
    };
    std::set<s32> to;
    std::vector<s32> ends;
    for (const NavLine& line : nav.Input().mLines)
    {
        if (line.mType != kMineCarFloor)
        {
            continue;
        }
        for (s32 end = 0; end < 2; end++)
        {
            const s32 x = end == 0 ? std::min(line.mX1, line.mX2) + cell / 2 : std::max(line.mX1, line.mX2) - cell / 2;
            const s32 dest = nav.NodeAt(x, line.mY1 + (entity.mHalf ? 10 : 20), entity.mHalf, 12);
            if (dest < 0 || nav.Nodes()[dest].mHazard || d.mRegions[dest] == d.mRegions[node] || !to.insert(d.mRegions[dest]).second)
            {
                continue;
            }
            ends.push_back(dest);
            if (towardLed(dest))
            {
                continue;
            }
            step.mKind = StepKind::eRide;
            step.mEdge = dest;
            add("Ride " + name + " to " + std::to_string(nav.Nodes()[dest].mX) + "," + std::to_string(nav.Nodes()[dest].mY), open, ridden(node, dest), 600 + (std::abs(nav.Nodes()[dest].mX - carX) + std::abs(nav.Nodes()[dest].mY - carY)) / 6, step);
        }
    }
    // With Mudokons to save: to the stretches of its floors between their ends too, walled off for him on foot, that it comes
    // down into and is got out of (RideCarTask stops it short of the blind Mudokons there): to the cell of each that is
    // furthest from it, so it is driven through the stretch. The Mines' path 5: the floor of 1912..3337 between the walls of
    // 1900 and 3350, with #9000, #10005 and #10006, and their portal at 3312 past three UXBs ("use the car to blow up the
    // three UXBs on the right by the bird portal. Bring all 3 blind Mudokons to the bird portal and chant"): with the ends
    // alone they could never be had.
    std::map<s32, s32> stretch;
    for (const NavLine& line : mSaves ? nav.Input().mLines : NoneOf<NavLine>())
    {
        if (line.mType != kMineCarFloor)
        {
            continue;
        }
        const s32 lx1 = std::min(line.mX1, line.mX2);
        const s32 lx2 = std::max(line.mX1, line.mX2);
        const s32 floorY = line.mY1 + (entity.mHalf ? 10 : 20);
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            const s32 region = d.mRegions[n];
            if (c.mHalf != entity.mHalf || c.mHazard || c.mLow || std::abs(c.mY - floorY) > 12 || c.mX < lx1 || c.mX > lx2 || region < 0 || region == d.mRegions[node] || to.count(region) != 0)
            {
                continue;
            }
            // (AE: where it can stand: its middle no nearer a wall of its track across that floor than 13. Driven at the wall
            // it goes up it, from 13 short of it (measured: the wall of 1375, gone up at 1362). The Mines' path 5, the stretch
            // of 3312..3337 by the portal, with the wall of 3325: ridden "to 3337,720", it went up the wall and away.)
            bool byWall = false;
            for (const NavLine& wall : nav.Input().mIsAe ? nav.Input().mLines : NoneOf<NavLine>())
            {
                byWall = byWall || (wall.mType == (entity.mHalf ? kMineCarFloor + 4 : kMineCarFloor + 1) && wall.mX1 == wall.mX2 && std::abs(c.mX - wall.mX1) < 13 &&
                                    floorY - 20 >= std::min(wall.mY1, wall.mY2) && floorY - 20 <= std::max(wall.mY1, wall.mY2));
            }
            if (byWall)
            {
                continue;
            }
            const auto it = stretch.find(region);
            if (it == stretch.end() || std::abs(c.mX - carX) > std::abs(nav.Nodes()[it->second].mX - carX))
            {
                stretch[region] = static_cast<s32>(n);
            }
        }
    }
    for (const auto& [region, dest] : stretch)
    {
        if (towardLed(dest))
        {
            continue;
        }
        step.mKind = StepKind::eRide;
        step.mEdge = dest;
        add("Ride " + name + " to " + std::to_string(nav.Nodes()[dest].mX) + "," + std::to_string(nav.Nodes()[dest].mY), open, ridden(node, dest), 600 + (std::abs(nav.Nodes()[dest].mX - carX) + std::abs(nav.Nodes()[dest].mY - carY)) / 6, step);
    }
    // (and on from such a stretch, where the car was left: one he gets into on foot only off the car's floors is all the
    // car's, as he can't be there without it. The rides above are from where it is now alone, so with a Mudokon saved in
    // the stretch the way on was never seen: the path 5 portal of 3312, after which the car goes on up to 3937,200. The
    // domain made once he is there has the car where it is.)
    const auto onCarFloor = [&nav, &entity](const NavNode& c)
    {
        for (const NavLine& line : nav.Input().mLines)
        {
            if (line.mType == kMineCarFloor && c.mHalf == entity.mHalf && std::abs(c.mY - (line.mY1 + (entity.mHalf ? 10 : 20))) <= 12 && c.mX >= std::min(line.mX1, line.mX2) && c.mX <= std::max(line.mX1, line.mX2))
            {
                return true;
            }
        }
        return false;
    };
    // (AE: not counting a way in from a region that has no way into it: the Mines' path 5, the floor of 1437..2012,460 under
    // the ceiling the car hangs from, whose only way in on foot is the fall from the ledge of 1412,360, which nothing leads
    // to. With it counted the car was never ridden on from there, and the three blind Mudokons on it were "the way out needs
    // it as it is". The walkthrough: "Press square to drop down and crush the Slig ... lead the Mudokons to the right to
    // chant them free. Get back in the mine car and turn down the corner".)
    std::set<s32> enterable;
    for (const NavEdge& e : nav.Input().mIsAe ? mEdges : NoneOf<NavEdge>())
    {
        if (d.mRegions[e.mTo] != d.mRegions[e.mFrom])
        {
            enterable.insert(d.mRegions[e.mTo]);
        }
    }
    for (const auto& [region, from] : stretch)
    {
        bool carOnly = true;
        for (const NavEdge& e : mEdges)
        {
            const bool noWayIn = nav.Input().mIsAe && d.mRegions[e.mFrom] != d.mRegions[node] && enterable.count(d.mRegions[e.mFrom]) == 0;
            carOnly = carOnly && !(d.mRegions[e.mTo] == region && d.mRegions[e.mFrom] != region && !onCarFloor(nav.Nodes()[e.mFrom]) && !noWayIn);
        }
        std::vector<s32> onTo = ends;
        for (const auto& [other, dest] : stretch)
        {
            onTo.push_back(dest);
        }
        for (const s32 dest : carOnly ? onTo : std::vector<s32>())
        {
            if (d.mRegions[dest] == region)
            {
                continue;
            }
            std::vector<Goap::Fact> pre = open;
            pre[0] = regionFact(from);
            step.mKind = StepKind::eRide;
            step.mEdge = dest;
            add("Ride " + name + " on from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY) + " to " + std::to_string(nav.Nodes()[dest].mX) + "," + std::to_string(nav.Nodes()[dest].mY), pre, ridden(from, dest),
                600 + (std::abs(nav.Nodes()[dest].mX - nav.Nodes()[from].mX) + std::abs(nav.Nodes()[dest].mY - nav.Nodes()[from].mY)) / 6, step);
        }
    }
}

// A Slig that walks over a trap door a lever opens
void Domain::Builder::TrapDoorSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // Slogs on the floor under a pull ring, between the trap doors it opens: they are let out after him from a
    // floor over them and shut away by a slam door, then come running back at him at the ring over a trap door
    // (SlogRingTask). Gone for good, with the danger of their floor.
    for (const Entity& ring : world.mEntities)
    {
        if (ring.mKind != EntityKind::ePullRing || ring.mGone || ring.mSwitch <= 1)
        {
            continue;
        }
        const s32 at = UseNode(nav, ring, nullptr);
        if (at < 0)
        {
            continue;
        }
        const NavNode& under = nav.Nodes()[at];
        bool doors = false;
        bool onDoor = false;
        for (const NavFeature& door : nav.Input().mFeatures)
        {
            if (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == under.mHalf && std::abs(door.mY1 - under.mY) < 40)
            {
                doors = true;
                onDoor = onDoor || (under.mX >= door.mX1 - 12 && under.mX <= door.mX2 + 12);
            }
        }
        if (!doors || onDoor)
        {
            continue;
        }
        // (one action for each Slog of that floor: those further off once what is shut between them and the trap
        // doors is open. Zulag 5's Slog by the bone sack, let out by lever 140: "toss down a bone, then climb down
        // and get under the pull ring ... pull the ring to send him crashing down.")
        std::vector<std::pair<Goap::Fact, std::vector<Goap::Fact>>> each;
        for (const Entity& slog : world.mEntities)
        {
            if (slog.mKind != EntityKind::eSlog || slog.mGone || world.mFleechKilled.count(slog.mId) != 0 || slog.mHalf != under.mHalf || std::abs(slog.mY2 - under.mY) > 40 || std::abs(slog.CentreX() - under.mX) > 600)
            {
                continue;
            }
            // (by the nearest such ring to it only: Zulag 5's Sloggies are the pit ring's, not the Sligs')
            bool nearer = false;
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind == EntityKind::ePullRing && other.mId != ring.mId && !other.mGone && other.mHalf == ring.mHalf && std::abs(other.CentreX() - slog.CentreX()) < std::abs(ring.CentreX() - slog.CentreX()))
                {
                    const s32 ou = UseNode(nav, other, nullptr);
                    nearer = nearer || (ou >= 0 && std::abs(nav.Nodes()[ou].mY - under.mY) < 40);
                }
            }
            if (nearer)
            {
                continue;
            }
            std::vector<Goap::Fact> opens;
            s32 nearestOpen = -1;
            if (std::abs(slog.CentreX() - under.mX) > 200)
            {
                // (the nearest of the ring's trap doors on its side)
                s32 doorEdge = under.mX;
                for (const NavFeature& door : nav.Input().mFeatures)
                {
                    if (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == under.mHalf && std::abs(door.mY1 - under.mY) < 40 && (door.mX1 - under.mX) * (slog.CentreX() - under.mX) > 0)
                    {
                        doorEdge = slog.CentreX() < under.mX ? door.mX1 : door.mX2;
                    }
                }
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 fx = (f.mX1 + f.mX2) / 2;
                    if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == under.mHalf && f.mY1 <= under.mY + 4 && f.mY2 >= under.mY - 40 && fx > std::min(slog.CentreX(), doorEdge) && fx < std::max(slog.CentreX(), doorEdge))
                    {
                        opens.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                        if (nearestOpen < 0 || std::abs(fx - slog.CentreX()) < std::abs(nearestOpen - slog.CentreX()))
                        {
                            nearestOpen = fx;
                            mReleases.erase(std::remove_if(mReleases.begin(), mReleases.end(), [&](const Release& r) { return r.mSlog == slog.mId; }), mReleases.end());
                            mReleases.push_back({slog.mId, opens.back(), under.mY, under.mHalf});
                        }
                    }
                }
            }
            each.push_back({{Key::Switch(World::HazardSwitch(slog.mId)), 1}, opens});
        }
        // (from the nearest cell over the floor on the ring's screen)
        s32 over = -1;
        const s32 cam = nav.CameraOf(under.mX, under.mY - 5);
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf == under.mHalf && !node.mHazard && node.mY <= under.mY - 60 && node.mY >= under.mY - 160 && nav.CameraOf(node.mX, node.mY - 5) == cam &&
                (over < 0 || std::abs(node.mX - under.mX) < std::abs(nav.Nodes()[over].mX - under.mX)))
            {
                over = static_cast<s32>(n);
            }
        }
        if (each.empty() || over < 0)
        {
            continue;
        }
        DomainStep drop;
        drop.mKind = StepKind::eSlogRing;
        drop.mEntity = ring.mId;
        drop.mEdge = at;
        // (the near ones together, as one; each further one by itself)
        std::vector<Goap::Fact> near;
        for (const auto& one : each)
        {
            if (one.second.empty())
            {
                near.push_back(one.first);
            }
        }
        if (!near.empty())
        {
            add("Drop the Slogs through the trap doors of PullRing#" + std::to_string(ring.mId), {regionFact(over)}, near, 900, drop);
        }
        for (const auto& one : each)
        {
            if (!one.second.empty())
            {
                std::vector<Goap::Fact> pre{regionFact(over)};
                pre.insert(pre.end(), one.second.begin(), one.second.end());
                // (straight after it is let out: Run() ties Key::Released to that)
                pre.push_back({Key::Released(one.first.mKey - Key::Switch(World::HazardSwitch(0))), 1});
                // (with a bone to toss it over the far trap door with, where there are any: SlogRingTask)
                const bool bones = !world.ThrowablesAreMeat();
                // (mOther 1: by the bone over the far trap door, SlogRingTask)
                DomainStep farDrop = drop;
                farDrop.mOther = bones ? 1 : 0;
                // (cheap: it is rid of for good, where a bone keeps it only for a while)
                add("Drop Slog " + std::to_string(one.first.mKey - Key::Switch(World::HazardSwitch(0))) + " through the trap doors of PullRing#" + std::to_string(ring.mId), pre, {one.first, {Key::Mud(one.first.mKey - Key::Switch(World::HazardSwitch(0))), 2}}, 40, farDrop);
                if (bones)
                {
                    d.mActions.back().mSpend = {Key::kRocks, 1};
                }
            }
        }
    }
    // A Slig that walks over a trap door a lever opens: the lever is pulled as it is on the door, and until it
    // has gone down nothing is crossed onto its floor near there (AO's Rupture Farms, path 16: the Slig at
    // 3600,313 that walks over the trap door at 3539, and the lever on the ledge over it)
    for (const Entity& lever : world.mEntities)
    {
        // (or a pull ring over their own floor, between the doors: Zulag 5, "Sneak on the next screen behind the
        // Sligs to the middle. Pull the ring when they're over the trapdoors to drop them to their doom.")
        if ((lever.mKind != EntityKind::eLever && lever.mKind != EntityKind::ePullRing) || lever.mGone || lever.mSwitch <= 1)
        {
            continue;
        }
        const s32 at = UseNode(nav, lever, nullptr);
        for (std::size_t fi = 0; at >= 0 && fi < nav.Input().mFeatures.size(); fi++)
        {
            const NavFeature& door = nav.Input().mFeatures[fi];
            // (or under a meat saw the lever brings down: path 18's second screen)
            // (the lever's own switch, or one a timer sets off it: the Barracks' first path, where Lever#7005's 157
            // opens the trap door on 156 the guard by the well stands on)
            bool sets = door.mSwitch == lever.mSwitch;
            for (const Entity& logic : world.mEntities)
            {
                sets = sets || (door.mKind == FeatureKind::eTrapDoor && logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mSwitch == door.mSwitch && logic.mInputs[0] == lever.mSwitch);
            }
            if ((door.mKind != FeatureKind::eTrapDoor && door.mKind != FeatureKind::eSaw) || !sets)
            {
                continue;
            }
            const s32 dx = (door.mX1 + door.mX2) / 2;
            for (const Entity& slig : world.mEntities)
            {
                const bool sameFloor = std::abs(nav.Nodes()[at].mY - door.mY1) < 40;
                const bool ringBeside = lever.mKind == EntityKind::ePullRing && sameFloor && (nav.Nodes()[at].mX < door.mX1 - 12 || nav.Nodes()[at].mX > door.mX2 + 12);
                // (AO, saving them: one asleep as well, whose beat is known: a word wakes it (AO Slig::Brain_Sleeping:
                // kEventSpeaking on its screen), SligDropTask, and it walks its beat)
                const bool wakeable = !nav.Input().mIsAe && nav.Input().mSaves && slig.mBeatMax > slig.mBeatMin;
                if (slig.mKind != EntityKind::eSlig || slig.mGone || world.mFleechKilled.count(slig.mId) != 0 || (slig.mState == 1 && !wakeable) || slig.mHalf != door.mHalf || std::abs(slig.mY2 - door.mY1) > 40 || std::abs(slig.CentreX() - dx) > 250 || (sameFloor && !ringBeside))
                {
                    continue;
                }
                // (not one whose beat never takes it over the door: Zulag 1's Slig #2004 walks 1025..1224, the doors
                // are at 851 and 951, and "the Slig never was on the trap door" was tried for ever)
                if (slig.mBeatMax > slig.mBeatMin && (door.mX2 < slig.mBeatMin - 10 || door.mX1 > slig.mBeatMax + 10))
                {
                    continue;
                }
                // (AO, saving them: nor one whose beat turns before the door: it stays short of its right bound's left edge
                // (AO Slig::Brain_Walking). RuptureFarms' path 16: the Slig of bounds 6377 and 6597..6621 turns at 6584, the
                // door starts past that, and "the trap door did not take the Slig" twice over 4000 frames, aosa/s2.)
                if (!nav.Input().mIsAe && nav.Input().mSaves && !AoBeatReaches(slig, door.mX1, door.mX2))
                {
                    continue;
                }
                // (AO, saving them: nor through a door it comes down alive under, onto a floor 180 or less below: it lands and
                // shoots (AO Slig::Motion_7_Falling). The Rupture Farms return's path 12, the trap door of 1564,214 over the floor
                // of 315 the lever is on: "drop the Sligs above you down to your level. Shoot them as they land", with a Slig
                // taken over, AoLeverDropsAlive.)
                if (!nav.Input().mIsAe && nav.Input().mSaves && door.mKind == FeatureKind::eTrapDoor && AoTrapDropDepth(nav, static_cast<s32>(fi)) <= 180)
                {
                    continue;
                }
                DomainStep drop;
                drop.mKind = StepKind::eSligDrop;
                drop.mEntity = lever.mId;
                drop.mOther = slig.mId;
                drop.mEdge = static_cast<s32>(fi);
                // (AE, saving them, in FeeCo: down onto the floor of another Slig of its screen it lives on, off its own
                // floor (its hazard), to be taken over there with the other: the lobby's Secret 26, "pull the ring when the
                // Slig is over the trapdoor ... possess both Sligs from up here")
                const Entity* mate = FeecoScreenMate(nav, world, mSaves, slig);
                const bool toMate = mate && mate->mY2 - door.mY1 > 40 && mate->mY2 - door.mY1 < 160;
                const Goap::Fact down = toMate ? Goap::Fact{Key::Switch(World::HazardSwitch(slig.mId)), 1} : Goap::Fact{Key::Mud(slig.mId), 2};
                // (through a door a timer opens it is not let down at all: see below)
                if (door.mSwitch == lever.mSwitch)
                add(std::string(door.mKind == FeatureKind::eSaw ? "Saw Slig#" : "Drop Slig#") + std::to_string(slig.mId) + (door.mKind == FeatureKind::eSaw ? " with the meat saw at " : " through the trap door at ") + std::to_string(dx) + "," + std::to_string(door.mY1) + " with Lever#" + std::to_string(lever.mId), {regionFact(at)}, {down}, 400, drop);
                for (Goap::Action& a : d.mActions)
                {
                    const DomainStep& s = d.mSteps[a.mTag];
                    // (where a timer opens the door, the lever is not pulled while the Slig is there to come
                    // down: it lands alive on the floor under the door, which is the lever's, and walks it from
                    // then on. The Barracks' first path: pulled as the guard at 1962,1400 turned its back, with a
                    // cell sneaked to the hoist at 2187 and up it at once, he got away; but the Slig then
                    // walks the floor the way on goes over, and every way past it measured there killed him.
                    // The walkthrough does it; the way past the guard into the well behind it needs no lever.)
                    if (door.mSwitch != lever.mSwitch && s.mKind == StepKind::eUse && s.mEntity == lever.mId)
                    {
                        a.mPre.push_back(down);
                        continue;
                    }
                    // (and no way out is taken that goes from the lever along its floor near there: where a
                    // hoist joins the lever's ledge and that floor they are one region, with nothing to cross)
                    // (a saw's only so far: a trap door's floor has always been another region)
                    if (door.mKind == FeatureKind::eSaw && s.mKind == StepKind::eExit && s.mEdge >= 0)
                    {
                        std::vector<s32> way;
                        if (nav.FindPath(at, nav.Exits()[s.mEdge].mNode, [](const NavEdge& e) -> s32
                                         { return e.mCost; },
                                         way))
                        {
                            for (const s32 e : way)
                            {
                                const NavNode& to = nav.Nodes()[nav.Edges()[e].mTo];
                                if (to.mHalf == door.mHalf && std::abs(to.mY - door.mY1) <= 30 && std::abs(to.mX - dx) <= 450)
                                {
                                    a.mPre.push_back(down);
                                    break;
                                }
                            }
                        }
                        continue;
                    }
                    if (s.mKind != StepKind::eCross || s.mEdge < 0)
                    {
                        continue;
                    }
                    const NavNode& from = nav.Nodes()[nav.Edges()[s.mEdge].mFrom];
                    const NavNode& to = nav.Nodes()[nav.Edges()[s.mEdge].mTo];
                    // (FeeCo's, down onto the other's floor: its beat on its own floor is kept off till then, from any floor,
                    // but for the ring's cell and the shadows, the way to the ring: the lobby's Secret 26, along the floor
                    // of 1587..1712,360 from 1737 he was shot, "drop down ... into the shadows ... hoist up ... pull the ring")
                    if (toMate)
                    {
                        if (to.mHalf == door.mHalf && std::abs(to.mY - door.mY1) <= 30 && to.mX >= slig.mBeatMin - 12 && to.mX <= slig.mBeatMax + 12 && !to.mHidden &&
                            nav.Edges()[s.mEdge].mTo != at)
                        {
                            a.mPre.push_back(down);
                        }
                        continue;
                    }
                    if (to.mHalf == door.mHalf && std::abs(to.mY - door.mY1) <= 30 && std::abs(to.mX - dx) <= 450 && std::abs(from.mY - door.mY1) > 30)
                    {
                        a.mPre.push_back(down);
                    }
                }
            }
        }
    }
    // The Sligs over a pull ring's trap doors whose open floor is kept off until they are all down (GameView's
    // MarkRingSligs): that is so once each has gone down
    for (const Entity& ring : world.mEntities)
    {
        std::vector<Goap::Fact> each;
        for (const Entity& slig : world.mEntities)
        {
            if (ring.mKind == EntityKind::ePullRing && slig.mKind == EntityKind::eSlig && slig.mInputs[4] == static_cast<s32>(ring.mId) + 1 && !slig.mGone && world.mFleechKilled.count(slig.mId) == 0)
            {
                each.push_back({Key::Mud(slig.mId), 2});
            }
        }
        const Goap::Fact down{Key::Switch(World::HazardSwitch(ring.mId)), 1};
        if (ring.mKind != EntityKind::ePullRing)
        {
            continue;
        }
        if (world.Switch(World::HazardSwitch(ring.mId)))
        {
            d.mStart.Set(down.mKey, 1);
            continue;
        }
        DomainStep logic;
        logic.mKind = StepKind::eLogic;
        add("The Sligs over the trap doors of PullRing#" + std::to_string(ring.mId) + " are down", each, {down}, 1, logic);
    }
}

// A trap door that shuts by itself
void Domain::Builder::TimedTrapDoors()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A trap door that shuts by itself and puts its switch back (TrapDoor.cpp: open for its stay-open time, 60
    // frames in FeeCo's path 9): what it opens is not a thing to cross some time after its lever, but at once,
    // by the quickest way, as one thing to do. ("Pull the lever before climbing back up. You have to run to make
    // it through the trapdoor in time.")
    {
        std::set<s32> timed;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            // (AO, saving them, as well: the door is shut again 20 frames and two animations after its switch, TrapDoor.cpp,
            // and a lever and then an unhurried way to it never got through: RuptureFarms' path 15, the ring of 8534 and the
            // door of 8646, "Cross fall 8632,316->8657,794 ... shut by 5" 49 and 63 frames after the pull; path 16, switch
            // 15, the same, a5. "Run, jump or do whatever it takes to get inside this trap door before it closes.")
            if ((nav.Input().mIsAe || nav.Input().mSaves) && f.mKind == FeatureKind::eTrapDoor && f.mB > 0 && f.mSwitch > 1)
            {
                timed.insert(f.mSwitch);
            }
        }
        // (those a lever opens: one that a zone he walks into opens is crossed as it was. The Barracks' path
        // 14 has both.)
        // (AE, in a run that saves Mudokons: or one a lever opens through the switches it sets going, of which the door's
        // is not the first. The Mines' path 4, Secret 6: the lever at 3587,720 sets 170, which opens the trap door of 172
        // at 3450 for a while: "pull the lever and run into the gap yourself to join them". Its timer turns the door's
        // switch over, whichever way the lever goes: the door has put that back as it shut, and the planned value of a
        // switch that follows another is not what it is by then.)
        const bool anyEffect = mSaves && nav.Input().mIsAe;
        const auto opensIt = [anyEffect](const Goap::Action& a, s32 sw, s32 value, bool anyValue)
        {
            for (std::size_t k = 0; k < a.mEffects.size() && (k == 0 || anyEffect); k++)
            {
                if (a.mEffects[k].mKey == Key::Switch(sw) && (anyValue || k > 0 || a.mEffects[k].mValue == value))
                {
                    return true;
                }
            }
            return false;
        };
        for (auto it = timed.begin(); it != timed.end();)
        {
            bool lever = false;
            for (const Goap::Action& a : d.mActions)
            {
                lever = lever || (d.mSteps[a.mTag].mKind == StepKind::eUse && opensIt(a, *it, 0, true));
            }
            it = lever ? std::next(it) : timed.erase(it);
        }
        std::vector<Goap::Action> through;
        for (std::size_t i = 0; !timed.empty() && i < d.mActions.size();)
        {
            const DomainStep& step = d.mSteps[d.mActions[i].mTag];
            s32 sw = 0;
            s32 open = 0;
            if (step.mKind == StepKind::eCross && step.mEdge >= 0 && nav.Condition(nav.Edges()[step.mEdge], &sw, &open) && timed.count(sw) != 0 && world.Switch(sw) != open)
            {
                through.push_back(d.mActions[i]);
                // (AO: the plain crossing stays, for any that works today; not a run into it, NavGraph::RunIntoTrap: from as far
                // back as that is begun, the door has shut again before he is there, and he runs on over it. RuptureFarms' path 16,
                // lever 3002 and the door of 3539: "Use Lever#3002 sw15 on, Cross fall 3412,313->3612,695", on over it to 4486.)
                if (nav.Input().mIsAe || nav.Edges()[step.mEdge].mRunIn)
                {
                    d.mActions.erase(d.mActions.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
            }
            i++;
        }
        const std::size_t count = d.mActions.size();
        std::map<s32, std::vector<s32>> fromLever;
        for (const Goap::Action& cross : through)
        {
            const DomainStep crossStep = d.mSteps[cross.mTag];
            s32 sw = 0;
            s32 open = 0;
            nav.Condition(nav.Edges()[crossStep.mEdge], &sw, &open);
            for (std::size_t i = 0; i < count; i++)
            {
                const Goap::Action lever = d.mActions[i];
                const DomainStep leverStep = d.mSteps[lever.mTag];
                if (leverStep.mKind != StepKind::eUse || !opensIt(lever, sw, open, false))
                {
                    continue;
                }
                // (from where the lever is pulled to where the crossing starts by some way at all: the Mines' path 7,
                // the lever of 106 on the walkway at 1237,640 over a trap door that only the Mudokons' floor under it
                // comes to, planned as his way down to their wheels)
                const Entity* leverEntity = world.Find(leverStep.mEntity);
                const s32 leverNode = leverEntity ? UseNode(nav, *leverEntity, nullptr) : -1;
                if (leverNode >= 0)
                {
                    auto known = fromLever.find(leverNode);
                    if (known == fromLever.end())
                    {
                        known = fromLever.emplace(leverNode, nav.CostsFrom(leverNode, [](const NavEdge& e)
                                                                          { return e.mCost; }))
                                    .first;
                    }
                    if (known->second[nav.Edges()[crossStep.mEdge].mFrom] < 0)
                    {
                        continue;
                    }
                    // (AO, saving them: not where a way with no lever goes to the same cell, the door as it stands: shut it is a
                    // floor, and opening it to hop it is never the way. RuptureFarms' path 16, switch 27: the hurried lever
                    // and hop put him on the awake Slig's floor, over the safe way a5 went.)
                    if (!nav.Input().mIsAe && mSaves)
                    {
                        const NavEdge& crossing = nav.Edges()[crossStep.mEdge];
                        const auto asItStands = [&nav, &world, &crossing](const NavEdge& e) -> s32
                        {
                            s32 gateSwitch = 0;
                            s32 gateValue = 0;
                            if (&e == &crossing || (nav.Condition(e, &gateSwitch, &gateValue) && world.Switch(gateSwitch) != gateValue))
                            {
                                return -1;
                            }
                            return e.mCost;
                        };
                        std::vector<s32> without;
                        if (nav.FindPath(leverNode, crossing.mTo, asItStands, without))
                        {
                            continue;
                        }
                    }
                }
                std::vector<Goap::Fact> pre = lever.mPre;
                for (const Goap::Fact& fact : cross.mPre)
                {
                    if (fact.mKey != Key::kRegion && fact.mKey != Key::Switch(sw))
                    {
                        pre.push_back(fact);
                    }
                }
                DomainStep both;
                both.mKind = StepKind::eTimedDoor;
                both.mEntity = leverStep.mEntity;
                both.mEdge = crossStep.mEdge;
                // (the value the lever is used for: its own switch's, the door's where that is the first)
                both.mOther = static_cast<u32>(lever.mEffects[0].mValue);
                add(lever.mName + " and at once " + cross.mName, pre, cross.mEffects, lever.mCost + cross.mCost - (nav.Input().mIsAe ? 0 : 100), both);
            }
        }
    }
}

void Domain::Builder::GuardedLevers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::map<u32, std::vector<u32>> guarded;
    // (and of those, the lever on the beat of one Slig with a shadow beside it: pulled from there behind its back,
    // BackPullTask)
    std::map<u32, std::pair<u32, s32>> behind;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mGone)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        // (or a Glukkon there: the chant takes it, not the Slig, Abe::FindObjectToPossess. Zulag 9's third executive
        // office, the lever of 189 on the beat of the Slig at 1612..1762: "Possess the Glukkon, then ... tell a Slig
        // below to "C'mere" and "Do it" to pull the lever below.")
        const bool glukkon = GlukkonOn(nav, world, cam, 0);
        if (!orb && !glukkon)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            // (the lever on its beat itself: one beside the beat is pulled as it walks off, ClearSligTask's sortie)
            // (or, with no beat known for it, one that stands right by the lever: Zulag 9's sixth level, the Slig
            // kept between two enemy stoppers at 587 beside the lever of 178)
            const s32 sx = slig.CentreX();
            const bool byIt = slig.mBeatMax <= slig.mBeatMin && std::abs(sx - lever.CentreX()) <= 75 && nav.CameraOf(sx, slig.mY2 - 5) == cam;
            // (asleep or not, the one right by it: the pull wakes it)
            // (one a spawner over that floor has let out too, its switch on: whether it is down yet or not, it
            // walks the floor it drops onto. There, the one 187 lets out with the Glukkon.)
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch > 1 && world.Switch(slig.mSwitch) != 0)
            {
                if (slig.mHalf == lever.mHalf && slig.mY2 < lever.mY2 && nav.CameraOf(sx, lever.mY2 - 5) == cam && std::abs(sx - lever.CentreX()) <= 200)
                {
                    guarded[lever.mId].push_back(slig.mId);
                }
                continue;
            }
            // (nor one on the far side of a gate that this lever shuts, between it and the lever: shut, it keeps it
            // off. FeeCo's Executive Offices, the lever of 17 by the slam door at 1975 with the two Sligs beyond it,
            // "pull it, all while the Sligs are at the left side, raising a slamdoor to prevent them from shooting you")
            bool shutOff = false;
            const s32 slx = slig.mLive ? slig.mLiveX : sx;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 gx = (f.mX1 + f.mX2) / 2;
                // (where it is now or where its beat takes it: the way to the lever is timed for it to be beyond)
                const s32 farX = lever.CentreX() > gx ? std::min(slx, slig.mBeatMax > slig.mBeatMin ? slig.mBeatMin : slx) : std::max(slx, slig.mBeatMax > slig.mBeatMin ? slig.mBeatMax : slx);
                shutOff = shutOff || (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch == lever.mSwitch && f.mHalf == lever.mHalf && std::abs(f.mY2 - lever.mY2) <= 40 && world.Switch(f.mSwitch) == (f.mStartClosed ? 1 : 0) &&
                                      gx > std::min(farX, lever.CentreX()) && gx < std::max(farX, lever.CentreX()));
            }
            if (shutOff)
            {
                continue;
            }
            // (the Glukkon there is for those a spawner lets out, above: a Slig of the map's under it is taken over
            // or got by as it was)
            // (on its floor: half as far at half scale. Zulag 4's second part, the Sligs on the ledge at 329 over the
            // lever of 172 at 369, "Sneak to the lever and pull it, then sneak back a bit and hoist up to each ledge
            // as they turn away")
            if (orb && slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && (slig.mState != 1 || byIt) && slig.mHalf == lever.mHalf && std::abs(slig.mY2 - lever.mY2) <= (lever.mHalf ? 20 : 40) &&
                (byIt || (slig.mBeatMax > slig.mBeatMin && nav.CameraOf(slig.mBeatMin, slig.mY2 - 5) == cam && nav.CameraOf(slig.mBeatMax, slig.mY2 - 5) == cam && lever.mX2 >= slig.mBeatMin && lever.mX1 <= slig.mBeatMax)))
            {
                guarded[lever.mId].push_back(slig.mId);
                // (a shadow a cell or two from where it is pulled, on its floor, with the beat going on past the lever
                // away from it: FeeCo's Executive Offices, the lever of 14 on the beat at 1725..1800 of the Slig above
                // the teleporter, "When the top Slig turns away, sneak ahead one step, pull the lever, turn and sneak
                // back one step, all before he turns back around")
                const s32 use = UseNode(nav, lever, nullptr);
                const s32 cell = NavGraph::GridStep(lever.mHalf);
                for (std::size_t n = 0; !byIt && use >= 0 && n < nav.Nodes().size(); n++)
                {
                    const NavNode& shade = nav.Nodes()[n];
                    const NavNode& at = nav.Nodes()[use];
                    const s32 off = shade.mX - at.mX;
                    const s32 beyond = off < 0 ? slig.mBeatMax - at.mX : at.mX - slig.mBeatMin;
                    if (static_cast<s32>(n) != use && shade.mLine == at.mLine && (shade.mHidden || shade.mHiddenStill) && !shade.mHazard && std::abs(off) <= 2 * cell && beyond >= 2 * cell &&
                        (behind.count(lever.mId) == 0 || std::abs(off) < std::abs(nav.Nodes()[behind[lever.mId].second].mX - at.mX)))
                    {
                        behind[lever.mId] = {slig.mId, static_cast<s32>(n)};
                    }
                }
            }
        }
    }
    if (guarded.empty())
    {
        return;
    }
    // (once that Slig is no more it is a lever like any other: a fart flown to it, say. Zulag 9's sixth level, the
    // lever of 175 by the well: "Possess the Slig and explode him. ... Pull the lever by the well".)
    const std::size_t count = d.mActions.size();
    for (std::size_t ai = 0; ai < count; ai++)
    {
        const DomainStep step = d.mSteps[d.mActions[ai].mTag];
        const auto it = step.mKind == StepKind::eUse ? guarded.find(step.mEntity) : guarded.end();
        if (it == guarded.end())
        {
            continue;
        }
        // (the one Slig of it gone or not: from the shadow behind its back)
        const auto back = behind.find(step.mEntity);
        if (back != behind.end() && it->second.size() == 1 && step.mOther == 0)
        {
            Goap::Action a = d.mActions[ai];
            DomainStep pull = step;
            pull.mKind = StepKind::eBackPull;
            pull.mOther = back->second.first;
            pull.mEdge = back->second.second;
            add(a.mName + " from the shadow at " + std::to_string(mNav.Nodes()[pull.mEdge].mX) + " behind Slig#" + std::to_string(pull.mOther) + "'s back", a.mPre, a.mEffects, a.mCost + 200, pull);
        }
        for (u32 slig : it->second)
        {
            d.mActions[ai].mPre.push_back({Key::Mud(slig), 2});
        }
    }
}

// AO's bells (ChimeLock): taken over with the chant from anywhere on their screen, and their code rung on them. The song
// has to be learned first (its stone, a hand stone that sets the bells' password switch): bells that come in without it
// count no notes. (Monsaic Lines: "Use the Stone to learn the Bell Song", "chant to possess the bells and open the
// door".)
void Domain::Builder::ChimeLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eChimeLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(lock.mX1, lock.mY1 + 40);
        // (AO: not from the floor of a Paramite that patrols it where there is somewhere else: the chant and the song take
        // a while, and one that follows him there pairs up with it. The Paramonian Temple's path 4, camera 6: rung from
        // 1539,1757, the one that came after him from camera 7 and the one of 1456 went for him together, six deaths; from
        // the ledge of 1077..1406,1660 over it, out of their way, the bells were his (d23/e4.txt).)
        const auto paramiteFloor = [&world](const NavNode& at)
        {
            for (const Entity& para : world.mEntities)
            {
                if (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mInputs[5] != 0 && para.mHalf == at.mHalf && std::abs(para.mInputs[5] - at.mY) <= 10 &&
                    at.mX >= para.mInputs[6] && at.mX <= para.mInputs[7])
                {
                    return true;
                }
            }
            return false;
        };
        bool elsewhere = false;
        for (std::size_t n = 0; n < nav.Nodes().size() && !nav.Input().mIsAe; n++)
        {
            const NavNode& at = nav.Nodes()[n];
            elsewhere = elsewhere || (!at.mHazard && !at.mLow && mD.mRegions[n] >= 0 && nav.CameraOf(at.mX, at.mY - 5) == cam && !paramiteFloor(at));
        }
        // (keyed by region * 2, + 1 for a cell on such a floor: those are kept, at a higher cost, for where the somewhere
        // else is not to be got to. The Paramonian Temple's path 2: 1289,320 is out of reach (region 12, past the door),
        // and the bells were never rung; from 1464 and 1439, with the door's Paramite drawn off, they were (d1/h/u1.txt))
        std::map<s32, s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& at = nav.Nodes()[n];
            if (at.mHazard || at.mLow || nav.CameraOf(at.mX, at.mY - 5) != cam)
            {
                continue;
            }
            const s32 key = d.mRegions[n] * 2 + (elsewhere && paramiteFloor(at) ? 1 : 0);
            // (the nearest no loose Scrab gets at him on before the nearest of all: the bells are rung from anywhere
            // on their screen, one that waits before it strikes counted too. The Scrabanian Temple's path 6: from the ledge at 697 over the floor the Scrab
            // of 4426 walks.)
            const auto it = from.find(key);
            const bool scrabbed = ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, true, nullptr, nullptr, nullptr, true);
            const bool itScrabbed = it != from.end() && ScrabReaches(nav, world, nav.Nodes()[it->second].mX, nav.Nodes()[it->second].mY, nav.Nodes()[it->second].mHalf, true, nullptr, nullptr, nullptr, true);
            if (it == from.end() || (itScrabbed && !scrabbed) || (itScrabbed == scrabbed && std::abs(at.mX - lock.mX1) < std::abs(nav.Nodes()[it->second].mX - lock.mX1)))
            {
                from[key] = static_cast<s32>(n);
            }
        }
        for (const auto& at : from)
        {
            DomainStep step;
            step.mKind = StepKind::eBells;
            step.mEntity = lock.mId;
            step.mEdge = at.second;
            std::vector<Goap::Fact> pre{regionFact(at.second)};
            if (lock.mInputs[0] > 1)
            {
                pre.push_back({Key::Switch(lock.mInputs[0]), 1});
            }
            // (AO: rung from a stretch a Scrab sent away on a lift walks, with it sent away, Scrabs(): the Scrabanian
            // Temple's door 6, rung under the Scrab, which was led off its floor but not sent away, and was on him)
            const s32 zone = ScrabZone(nav, at.second);
            if (mBellsClearable.count(zone))
            {
                pre.push_back({Key::ScrabClear(zone), 1});
            }
            add("Ring the bells of ChimeLock#" + std::to_string(lock.mId) + " from " + std::to_string(nav.Nodes()[at.second].mX) + "," + std::to_string(nav.Nodes()[at.second].mY), pre,
                {{Key::Switch(lock.mSwitch), 1}}, (at.first & 1) != 0 ? 900 : 300, step);
        }
    }
}

// A sentry (AO's SlingMudokon) is got past by saying its password back to it, from out of its reach on its floor: it
// is gone then. (Monsaic Lines: "Mimic his calls ("high, high, fart") to pass.")
void Domain::Builder::Sentries()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& sentry : world.mEntities)
    {
        // (one that is gone, as things stand)
        if (sentry.mKind == EntityKind::eSentry && world.Switch(sentry.mSwitch) != 0)
        {
            d.mStart.Set(Key::Switch(sentry.mSwitch), 1);
        }
        if (sentry.mKind != EntityKind::eSentry || sentry.mGone)
        {
            continue;
        }
        const s32 scale = sentry.mHalf ? 2 : 1;
        const s32 cam = nav.CameraOf(sentry.CentreX(), sentry.mY2 - 5);
        std::map<s32, s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& at = nav.Nodes()[n];
            const s32 off = std::abs(at.mX - sentry.CentreX()) * scale;
            if (at.mHalf != sentry.mHalf || std::abs(at.mY - sentry.mY2) * scale > 10 || nav.CameraOf(at.mX, at.mY - 5) != cam || off <= kSentryReach + 25 || off > kSentryReach + 100 || at.mHazard)
            {
                continue;
            }
            // (the nearest such cell of each region)
            const auto it = from.find(d.mRegions[n]);
            if (it == from.end() || off < std::abs(nav.Nodes()[it->second].mX - sentry.CentreX()) * scale)
            {
                from[d.mRegions[n]] = static_cast<s32>(n);
            }
        }
        for (const auto& at : from)
        {
            DomainStep step;
            step.mKind = StepKind::ePassword;
            step.mEntity = sentry.mId;
            step.mEdge = at.second;
            add("Say the password to Sentry#" + std::to_string(sentry.mId) + " from " + std::to_string(nav.Nodes()[at.second].mX) + "," + std::to_string(nav.Nodes()[at.second].mY), {regionFact(at.second)},
                {{Key::Switch(sentry.mSwitch), 1}}, 300, step);
        }
    }
}

// AE, for a run that saves Mudokons: Sligs drawn to a door and taken over from its far end (Domain::DoorDraw). And every way
// onto their floor (cut off from the rest, Start()) with them dead.
void Domain::Builder::DoorDraws()
{
    const NavGraph& nav = mNav;
    Domain& d = mD;
    for (const DoorDraw& draw : mDoorDraws)
    {
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(draw.mEdge)];
        if (d.mRegions[e.mFrom] < 0)
        {
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(e.mFrom)};
        std::vector<Goap::Fact> effects;
        std::string name = "Draw ";
        for (std::size_t k = 0; k < draw.mSligs.size(); k++)
        {
            name += (k > 0 ? " and Slig#" : "Slig#") + std::to_string(draw.mSligs[k]);
            pre.push_back({Key::Mud(draw.mSligs[k]), 0});
            effects.push_back({Key::Mud(draw.mSligs[k]), 2});
        }
        const NavNode& at = nav.Nodes()[e.mFrom];
        DomainStep step;
        step.mKind = StepKind::eDoorDraw;
        step.mEdge = draw.mEdge;
        step.mEntity = draw.mSligs[0];
        step.mOther = draw.mSligs.size() > 1 ? draw.mSligs[1] + 1 : 0;
        add(name + " to the door at " + std::to_string(at.mX) + "," + std::to_string(at.mY) + " and take them over", pre, effects, 900, step);
    }
    for (Goap::Action& action : d.mActions)
    {
        if (mDoorDraws.empty())
        {
            break;
        }
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(action.mTag)];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(st.mEdge)];
        for (const DoorDraw& draw : mDoorDraws)
        {
            if (nav.Nodes()[e.mTo].mLine != draw.mLine || nav.Nodes()[e.mFrom].mLine == draw.mLine)
            {
                continue;
            }
            for (const u32 id : draw.mSligs)
            {
                const Goap::Fact dead{Key::Mud(id), 2};
                if (std::find(action.mPre.begin(), action.mPre.end(), dead) == action.mPre.end())
                {
                    action.mPre.push_back(dead);
                }
            }
        }
    }
}

void Domain::Builder::BareLeverPulls(const Entity& spawner, s32 spot, s32 wayIn, bool wantsOn, s32 orbGone, const std::vector<Goap::Fact>& flierGone)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32 fromX = spawner.CentreX();
    const s32 fromY = (spawner.mY1 + spawner.mY2) / 2;
    // Whether it flies there with the switches as in w
    const auto flies = [&](const World& w, const Entity& lever)
    {
        const std::vector<NavLine> shut = FlierGates(nav.Input(), spawner.mHalf, &w);
        for (s32 side = 0; side < 2; side++)
        {
            const FlierFlight::Shot pull = FlierFlight::LeverPull(lever.CentreX(), lever.mY2 - 4, side == 1);
            std::vector<std::pair<s32, s32>> corners;
            if (FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, pull.mX, pull.mY, &shut, corners, &w))
            {
                return true;
            }
        }
        return false;
    };
    // The gates shut now that something here opens (each switch to the one value that opens all of its shut ones): with those
    // open, if that is what it takes, and then only those of them it can't do without. Zulag 2: the slam doors of 5 in front
    // of spawners #7002 and #7003, opened as the lever of 3 lets their flying Sligs out.
    std::map<s32, s32> opens;
    std::set<s32> torn;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mHalf != spawner.mHalf || (f.mKind != FeatureKind::eBarrier && f.mKind != FeatureKind::eTrapDoor) || f.mSwitch <= 1 || (world.Switch(f.mSwitch) != 0) == f.mStartClosed)
        {
            continue;
        }
        const s32 value = f.mStartClosed ? 1 : 0;
        const auto it = opens.find(f.mSwitch);
        if (it != opens.end() && it->second != value)
        {
            torn.insert(f.mSwitch);
        }
        opens[f.mSwitch] = value;
    }
    for (auto it = opens.begin(); it != opens.end();)
    {
        bool given = false;
        for (const Goap::Action& a : d.mActions)
        {
            given = given || std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(it->first), it->second}) != a.mEffects.end();
        }
        it = torn.count(it->first) != 0 || !given ? opens.erase(it) : std::next(it);
    }
    const auto with = [&world](const std::map<s32, s32>& set)
    {
        World w = world;
        for (const auto& [sw, value] : set)
        {
            if (sw > 1 && sw < 256)
            {
                w.mSwitches[sw] = static_cast<s8>(value);
            }
            if (w.mGatesGone.count(sw) != 0)
            {
                w.mGatesGone[sw] = value;
            }
        }
        return w;
    };
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mHalf != spawner.mHalf || world.Switch(lever.mSwitch) != 0 ||
            std::abs(lever.CentreX() - fromX) + std::abs(lever.mY2 - fromY) > 2 * kFlierReach)
        {
            continue;
        }
        // (and only one he has no use of: the others are pulled for him as he would pull them, Fliers)
        bool own = false;
        for (const Goap::Action& a : d.mActions)
        {
            own = own || (d.mSteps[a.mTag].mKind == StepKind::eUse && d.mSteps[a.mTag].mEntity == lever.mId);
        }
        if (own)
        {
            continue;
        }
        std::map<s32, s32> need;
        bool way = flies(world, lever);
        if (!way && !opens.empty())
        {
            std::map<s32, s32> set = opens;
            set.erase(lever.mSwitch);
            way = flies(with(set), lever);
            for (auto it = set.begin(); way && it != set.end();)
            {
                std::map<s32, s32> fewer = set;
                fewer.erase(it->first);
                if (flies(with(fewer), lever))
                {
                    set = fewer;
                    it = set.begin();
                }
                else
                {
                    ++it;
                }
            }
            need = set;
        }
        if (!way)
        {
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(wayIn), {Key::Switch(lever.mSwitch), 0}};
        for (const auto& [sw, value] : need)
        {
            pre.push_back({Key::Switch(sw), value});
        }
        if (wantsOn)
        {
            // (not the lever that turns it on, with the flying Slig it lets out)
            if (lever.mSwitch == spawner.mSwitch)
            {
                continue;
            }
            pre.push_back({Key::Switch(spawner.mSwitch), 1});
        }
        if (orbGone != 0)
        {
            pre.push_back({Key::Switch(orbGone), 1});
        }
        std::vector<Goap::Fact> effects{{Key::Switch(lever.mSwitch), 1}};
        effects.insert(effects.end(), flierGone.begin(), flierGone.end());
        DomainStep pull;
        pull.mKind = StepKind::eFlierPull;
        pull.mEntity = spawner.mId;
        pull.mOther = lever.mId;
        pull.mEdge = spot;
        add("Have the flying Slig of FlierSpawner#" + std::to_string(spawner.mId) + " pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " on, a lever of no floor of his", pre, effects, 700, pull);
    }
}

// Foot switches that turn a gate over
void Domain::Builder::FootSwitchGates()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A foot switch that turns a gate over each time it is stepped on (the second Mudomo vault's locks, each
    // between two of them and two gates: in over one, which shuts him in with the lock, and out over the other):
    // stepping on it is a thing to do like pulling a lever
    for (const Entity& plate : world.mEntities)
    {
        if (plate.mKind != EntityKind::eFootSwitch || plate.mGone || plate.mOp != 2 || plate.mSwitch <= 1)
        {
            continue;
        }
        bool gate = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            // (an electric wall too: Zulag 13's at 1375, off by the plate at 1300..1324 that toggles switch 118)
            gate = gate || (f.mKind == FeatureKind::eBarrier && (f.mSolid || f.mBeam) && f.mSwitch == plate.mSwitch);
        }
        const s32 on = nav.NodeAt(plate.CentreX(), plate.mY2, plate.mHalf, 30);
        if (!gate || on < 0)
        {
            continue;
        }
        // (either way: it turns over each time, so a plan may shut the gates with one and open them again with
        // another. In over one and shut in with the lock, and out over the other: as planned only the way the
        // switch is now, the way out was never there to plan.)
        for (s32 now = 0; now <= 1; now++)
        {
            DomainStep stepOn;
            stepOn.mKind = StepKind::eStepOn;
            stepOn.mEntity = plate.mId;
            stepOn.mEdge = on;
            // (the switch as it is to be after, plus one: the task is done when it is so)
            stepOn.mOther = static_cast<u32>((now ? 0 : 1) + 1);
            add("Step on FootSwitch#" + std::to_string(plate.mId) + " sw" + std::to_string(plate.mSwitch) + (now ? " off" : " on"), {regionFact(on), {Key::Switch(plate.mSwitch), now}}, {{Key::Switch(plate.mSwitch), now ? 0 : 1}, {Key::kPlate, static_cast<s32>(plate.mId)}}, 60, stepOn);
        }
    }
    // (and a gate that is shut is opened from the one of them nearest to it: on the way from another he would
    // step on that one too, and shut it again. Measured there: in and out of the cell at 1287 four times.)
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& s = d.mSteps[a.mTag];
        if (s.mKind != StepKind::eCross || s.mEdge < 0 || nav.Edges()[s.mEdge].mFeature < 0)
        {
            continue;
        }
        const NavFeature& f = nav.Input().mFeatures[nav.Edges()[s.mEdge].mFeature];
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1 || (world.Switch(f.mSwitch) == 0) != f.mStartClosed)
        {
            continue;
        }
        // (of those on the side he comes from: one behind the gate can't be stepped on before it. Zulag 13's slam door
        // at 1600,1120 is opened by the plate at 1650 behind it, or by those of the floor under it at 1550 and 1750.)
        const s32 gx = (f.mX1 + f.mX2) / 2;
        const s32 fromX = nav.Nodes()[nav.Edges()[s.mEdge].mFrom].mX;
        const Entity* nearest = nullptr;
        for (const Entity& plate : world.mEntities)
        {
            // (and near it: a vault's lock is between two of them, a cell or two off its gates. Not from in the
            // gate's own cell, which has no side.)
            if (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mOp == 2 && plate.mSwitch == f.mSwitch && plate.mHalf == f.mHalf && std::abs(plate.mY2 - f.mY2) <= 30 &&
                (plate.CentreX() < gx) == (fromX < gx) && std::abs(fromX - gx) > 6 && std::abs(plate.CentreX() - gx) <= 4 * NavGraph::GridStep(f.mHalf) &&
                (!nearest || std::abs(plate.CentreX() - gx) < std::abs(nearest->CentreX() - gx)))
            {
                nearest = &plate;
            }
        }
        if (nearest)
        {
            a.mPre.push_back({Key::kPlate, static_cast<s32>(nearest->mId)});
        }
    }
}

// A lift a mover brings to a stop while its switch is on, ridden off since with the switch still on: brought back with
// a wheel of that switch that sets it off again when turned long enough, turned that long and then for a moment
// (LiftMover: off, it goes back the other way; on, to the stop again). Zulag 14: "Blow up the Slig and bring Abe down
// here, using the wheel to call the lift", wheel 4004 of switch 40 by the lift at 1525..1600,460.
// AE, saving them all: a chant opens the portal for every Mudokon of its screen that can make for it, and those
// across a trap door that is open walk into it. So a rescue at a portal whose other Mudokons are chanted for from
// below (on floors he can't get to) wants what each of those wants first, the switches all their rescues need.
// Bonewerkz' Secret 23: #15004 and #15003 chanted for from 2712,1240 with the trap door of 113 open, and #15005,
// #15012, #15013 went down it ("a Mudokon died", three). The walkthrough: "Pull yourself up, pull the lever, then
// chant to save the Mudokons above".
void Domain::Builder::PortalScreenChants()
{
    if (!mSaves || !mNav.Input().mIsAe)
    {
        return;
    }
    const std::string via = " via BirdPortal#";
    const auto parse = [&via](const std::string& name, std::string& mud, std::string& portal)
    {
        const std::size_t at = name.find(via);
        if (name.rfind("Rescue Mudokon#", 0) != 0 || at == std::string::npos)
        {
            return false;
        }
        mud = name.substr(0, at);
        portal = name.substr(at + via.size());
        portal = portal.substr(0, portal.find(' '));
        return true;
    };
    const auto isSwitch = [](const Goap::Fact& f)
    {
        return f.mKey >= Key::Switch(0) && f.mKey < Key::Switch(256);
    };
    // portal -> Mudokon -> the switches all its rescues need; and the Mudokons chanted for
    std::map<std::string, std::map<std::string, std::vector<Goap::Fact>>> needs;
    std::set<std::pair<std::string, std::string>> chanted;
    for (const Goap::Action& a : mD.mActions)
    {
        std::string mud;
        std::string portal;
        if (!parse(a.mName, mud, portal))
        {
            continue;
        }
        if (a.mName.find(" by a chant from ") != std::string::npos)
        {
            chanted.insert({portal, mud});
        }
        std::vector<Goap::Fact> sw;
        for (const Goap::Fact& f : a.mPre)
        {
            if (isSwitch(f))
            {
                sw.push_back(f);
            }
        }
        auto& byMud = needs[portal];
        const auto it = byMud.find(mud);
        if (it == byMud.end())
        {
            byMud[mud] = sw;
            continue;
        }
        std::vector<Goap::Fact> common;
        for (const Goap::Fact& f : it->second)
        {
            if (std::find(sw.begin(), sw.end(), f) != sw.end())
            {
                common.push_back(f);
            }
        }
        it->second = common;
    }
    std::set<u32> trapSwitches;
    for (const NavFeature& f : mNav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eTrapDoor && f.mSwitch > 1 && f.mSwitch < 256)
        {
            trapSwitches.insert(Key::Switch(f.mSwitch));
        }
    }
    for (Goap::Action& a : mD.mActions)
    {
        std::string mud;
        std::string portal;
        if (!parse(a.mName, mud, portal) || chanted.count({portal, mud}) == 0)
        {
            continue;
        }
        for (const auto& other : needs[portal])
        {
            if (other.first == mud || chanted.count({portal, other.first}) == 0)
            {
                continue;
            }
            for (const Goap::Fact& f : other.second)
            {
                bool clash = false;
                for (const Goap::Fact& p : a.mPre)
                {
                    clash = clash || p.mKey == f.mKey;
                }
                // (only a trap door's switch that something other than a rescue sets as wanted, a lever: the chanted ones walk
                // to the portal over it. Any switch at all made every rescue of the Mines' path 7 wait on the others' rescue
                // switches, which open the trap doors they are dropped through, and the path was given up with its 12.)
                bool byOther = false;
                for (std::size_t k = 0; k < mD.mActions.size() && !byOther && trapSwitches.count(f.mKey) != 0; k++)
                {
                    const Goap::Action& o = mD.mActions[k];
                    byOther = o.mName.rfind("Rescue ", 0) != 0 && std::find(o.mEffects.begin(), o.mEffects.end(), f) != o.mEffects.end();
                }
                if (!clash && byOther)
                {
                    a.mPre.push_back(f);
                }
            }
        }
    }
}

void Domain::Builder::LiftCalls()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    for (s32 f = 0; f < static_cast<s32>(nav.Input().mFeatures.size()); f++)
    {
        const NavFeature& stop = nav.Input().mFeatures[f];
        bool isStop = false;
        s32 stopY = 0;
        for (const NavNode& n : nav.Nodes())
        {
            if (n.mLiftStop == f)
            {
                isStop = true;
                stopY = n.mY;
            }
        }
        if (!isStop || stop.mSwitch <= 1 || stop.mA || world.LiftAtStop(stop.mX1, stop.mX2, stopY, false))
        {
            continue;
        }
        // AE, and only as a last resort (World::mCallLifts): with the lever of its mover, pulled by Abe until the lift comes and
        // stays (LiftCallByLever), whichever way its switch is. (The lever is otherwise only a switch to set: which way a mover
        // sends the lift for it is not the planner's. Zulag 10, the lift at 1962, sent back up by a rewind with switch 74 on.)
        for (const Entity& lever : nav.Input().mIsAe && world.mCallLifts ? world.mEntities : NoneOf<Entity>())
        {
            const s32 node = lever.mKind == EntityKind::eLever && lever.mSwitch == stop.mSwitch && !lever.mGone ? UseNode(nav, lever, nullptr) : -1;
            if (node < 0 || mD.mRegions[node] < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eLiftCall;
            step.mEntity = lever.mId;
            step.mEdge = f;
            add("Call the lift back to " + std::to_string(stop.mX1) + ".." + std::to_string(stop.mX2) + "," + std::to_string(stopY) + " with Lever#" + std::to_string(lever.mId), {regionFact(node), {Key::LiftAt(f), 0}}, {{Key::LiftAt(f), 1}}, 250, step);
        }
        if (world.Switch(stop.mSwitch) == 0)
        {
            continue;
        }
        for (const Entity& wheel : world.mEntities)
        {
            const s32 node = wheel.mKind == EntityKind::eWorkWheel && wheel.mSwitch == stop.mSwitch && wheel.mInputs[1] > 0 && !wheel.mHoldOnly ? UseNode(nav, wheel, nullptr) : -1;
            if (node < 0 || mD.mRegions[node] < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eLiftCall;
            step.mEntity = wheel.mId;
            step.mEdge = f;
            add("Bring the lift back to " + std::to_string(stop.mX1) + ".." + std::to_string(stop.mX2) + "," + std::to_string(stopY) + " with WorkWheel#" + std::to_string(wheel.mId), {regionFact(node), {Key::LiftAt(f), 0}}, {{Key::LiftAt(f), 1}}, 200, step);
        }
    }
}

} // namespace BotAe
