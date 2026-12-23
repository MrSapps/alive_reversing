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

// A lever a Mudokon stands a cell from, under a security orb: hello and work, said from its screen, and it pulls
// it. (Zulag 9's first screen: "Tell the Mudokon to 'Work' the lever, then hop off the edge of your platform".)
void Domain::Builder::MudLevers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind != EntityKind::eMudokon || mud.mGone || mud.mBlind || SickForNow(nav, world, mud) || AngryWorker(mud) || mud.mFollowing)
        {
            continue;
        }
        const s32 mx = mud.CentreX();
        const s32 cell = NavGraph::GridStep(mud.mHalf);
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mHalf != mud.mHalf || world.Switch(lever.mSwitch) != 0 || std::abs(lever.mY2 - mud.mY2) > 30)
            {
                continue;
            }
            const bool beside = (mx + cell >= lever.mX1 && mx + cell <= lever.mX2) || (mx - cell >= lever.mX1 && mx - cell <= lever.mX2);
            if (!beside)
            {
                continue;
            }
            const s32 cam = nav.CameraOf(mx, mud.mY2 - 5);
            // (where a security orb watches the lever: Abe at it is zapped, a Mudokon is not. Elsewhere he pulls it
            // himself.)
            bool orb = false;
            for (const Entity& e : world.mEntities)
            {
                orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5));
            }
            // (AE, saving them, the Brewery: or one in a cage with its lever, where no way in from outside gets him to within
            // two cells of it: told to follow him it comes up to the bars, and then works the lever. Zulag 9's second level:
            // "have the Mudokon in the cage "Follow me" one step and "Work" the lever to free himself", #6005 at 687,1660,
            // Abe kept to 587 by the bars.)
            // (and with an orb there too: Zulag 9's second executive office, #10008 by Lever#10012 on the ledge of
            // 1549..1699,1400 that nothing gets him up onto, under the half-scale orb of 1735,1468, below)
            std::set<s32> cage;
            bool caged = false;
            if (mSaves && nav.Input().mIsAe && world.mBrewery)
            {
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& node = nav.Nodes()[n];
                    if (nav.CameraOf(node.mX, node.mY - 5) == cam && node.mHalf == mud.mHalf && std::abs(node.mX - mx) <= 2 * cell && std::abs(node.mY - mud.mY2) <= 70)
                    {
                        cage.insert(d.mRegions[n]);
                    }
                }
                caged = !cage.empty();
                for (const NavEdge& e : caged ? nav.Edges() : NoneOf<NavEdge>())
                {
                    caged = caged && !(cage.count(d.mRegions[e.mTo]) != 0 && cage.count(d.mRegions[e.mFrom]) == 0);
                }
                // (or on a floor with no way onto it, NoWayOnto: then all of that is its cage)
                const s32 at = !caged ? UseNode(nav, mud, nullptr) : -1;
                if (at >= 0 && NoWayOnto(nav, at))
                {
                    caged = true;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        const NavNode& node = nav.Nodes()[n];
                        if (nav.CameraOf(node.mX, node.mY - 5) == cam && node.mHalf == mud.mHalf && std::abs(node.mY - mud.mY2) <= 30)
                        {
                            cage.insert(d.mRegions[n]);
                        }
                    }
                }
            }
            if (!orb && !caged)
            {
                continue;
            }
            // (with an orb there, from beside it as before, the cage or not: Zulag 9's first screen, #1005 over the trap door of
            // 174 told from 612,340 beside it; only the floor under its ledge is new, below)
            const bool cagedSame = caged && !orb;
            std::set<s32> regions;
            // (AE, saving them, the Brewery: caged with no floor of his by it, from the floor under its ledge, within two
            // cells: it hears him from there, and works the lever beside it (Brain_4_ListeningToAbe's Idle_7 hears him
            // anywhere on its screen; VIsObjNearby is across only). Zulag 9's second executive office: #10008 at 1637,1400
            // by Lever#10012 of 191, the floor of 1500 under it: "get the Mudokons down to the floor" through the trap
            // door 191 opens.)
            for (s32 pass = 0; pass < (caged ? 2 : 1) && regions.empty(); pass++)
            {
                const bool under = pass == 1;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& node = nav.Nodes()[n];
                    // (within two cells of it: a Mudokon that listens does as it is told only with him that near, else it
                    // comes over to him. Mudokon.cpp, Brain_4_ListeningToAbe: VIsObjNearby(two grid sizes))
                    // (caged: from outside the cage, within four)
                    const s32 reach = cagedSame && !under ? 4 * cell : 2 * cell;
                    const s32 dy = node.mY - mud.mY2;
                    if (nav.CameraOf(node.mX, node.mY - 5) == cam && node.mHalf == mud.mHalf && !node.mHazard && std::abs(node.mX - mx) <= reach && (under ? dy > 70 && dy <= 110 : std::abs(dy) <= 70) &&
                        (!(under ? caged : cagedSame) || cage.count(d.mRegions[n]) == 0) && regions.insert(d.mRegions[n]).second)
                    {
                        DomainStep step;
                        step.mKind = StepKind::eMudLever;
                        step.mEntity = mud.mId;
                        step.mOther = lever.mId;
                        step.mEdge = under ? 2 : cagedSame ? 1 : 0;
                        std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::Mud(mud.mId), 0}, {Key::Switch(lever.mSwitch), 0}};
                        // (told from under its ledge, with a Slig awake on that ledge: not till that Slig is no more. It hears
                        // him talk, comes over and beats the Mudokon to death on the way. Zulag 9's second executive office,
                        // Slig#10007 of 1574..1774,1400 and #10008 at 1637, killed six times over, s22/brew/z9b78.)
                        for (const Entity& slig : under ? world.mEntities : NoneOf<Entity>())
                        {
                            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState != 1 && slig.mHalf == mud.mHalf && std::abs(slig.mY2 - mud.mY2) <= 30 && nav.CameraOf(slig.CentreX(), slig.mY2 - 5) == cam)
                            {
                                pre.push_back({Key::Mud(slig.mId), 2});
                            }
                        }
                        add("Have Mudokon#" + std::to_string(mud.mId) + " work Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY),
                            pre, {{Key::Switch(lever.mSwitch), 1}}, 100, step);
                    }
                }
            }
        }
    }
}

void Domain::Builder::LeadBees()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const World::MountAt& mount = world.mMount;
    for (const Entity& honey : world.mEntities)
    {
        if (honey.mKind != EntityKind::eHoney || world.Switch(honey.mSwitch) != 0)
        {
            continue;
        }
        for (const Entity& nest : world.mEntities)
        {
            if (nest.mKind != EntityKind::eBeeNest || nest.mGone || nest.mSwitch <= 1)
            {
                continue;
            }
            const s32 dir = nest.CentreX() < mount.mX ? 1 : -1;
            const s32 want = mount.mX + dir * 3 * NavGraph::GridStep(false);
            s32 cell = -1;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf || c.mHazard || std::abs(c.mY - mount.mY) > 12 || (c.mX - mount.mX) * dir < 2 * NavGraph::GridStep(false) ||
                    nav.CameraOf(c.mX, c.mY - 5) != nav.CameraOf(mount.mX, mount.mY - 5))
                {
                    continue;
                }
                if (cell < 0 || std::abs(c.mX - want) < std::abs(nav.Nodes()[cell].mX - want))
                {
                    cell = n;
                }
            }
            if (cell < 0)
            {
                continue;
            }
            // (from wherever he is when they come out, at once: they are after him for only so long, BeeSwarm's chase time.
            // The way there is the task's own, at a run. Pulled at the lever of 3603,316, they were gone by the time he
            // was down by the beast crossing by crossing.)
            std::vector<Goap::Fact> pre;
            if (world.Switch(nest.mSwitch) == 0)
            {
                pre.push_back({Key::Switch(nest.mSwitch), 1});
                // (from where its lever is: there next, before anything else)
                for (const Entity& lever : world.mEntities)
                {
                    const s32 at = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == nest.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                    if (at >= 0 && pre.size() == 1)
                    {
                        pre.push_back(regionFact(at));
                    }
                }
            }
            else if (world.mBeesAfter.empty())
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eLeadBees;
            step.mEntity = honey.mId;
            step.mOther = nest.mId;
            step.mEdge = cell;
            add("Lead the bees of BeeNest#" + std::to_string(nest.mId) + " past the beast at Honey#" + std::to_string(honey.mId) + " to " + std::to_string(nav.Nodes()[cell].mX) + "," + std::to_string(nav.Nodes()[cell].mY),
                pre, {{Key::Switch(honey.mSwitch), 1}}, 300, step);
        }
        // Or the honey sack hung over it knocked down with a rock: its bees come out after him, and set upon the beast on
        // their way (HoneySack::VOnThrowableHit, then the honey is gone). From the nearest cell of its screen a throw hits
        // it from, worked out with ThrowArc; the sack's box is about it, over the top of its TLV. Paramonia's path 2,
        // measured: from the lift top at 1539,322 facing left, the lob (throw with right held) hit the sack of 1468,226 at
        // 1468,197 coming down, and it fell; thrown forward (passing 1468,245) or up (1488,232) it missed.
        for (const Entity& sack : nav.Input().mIsAe ? NoneOf<Entity>() : world.mEntities)
        {
            if (sack.mKind != EntityKind::eHoneySack || sack.mGone || std::abs(sack.mX1 - honey.CentreX()) > 150 ||
                nav.CameraOf(sack.mX1, sack.mY1) != nav.CameraOf(honey.CentreX(), honey.mY2 - 5))
            {
                continue;
            }
            const s32 cam = nav.CameraOf(sack.mX1, sack.mY1);
            s32 best = -1;
            s32 bestThrow = 0;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf != sack.mHalf || c.mHazard || nav.CameraOf(c.mX, c.mY - 5) != cam || nav.AtScreenEdge(n) || mD.mRegions[n] < 0 ||
                    std::abs(c.mX - sack.mX1) < 25 || std::abs(c.mX - sack.mX1) > 250 || c.mY < sack.mY1 || c.mY - sack.mY1 > 200 ||
                    (best >= 0 && std::abs(c.mX - sack.mX1) >= std::abs(nav.Nodes()[best].mX - sack.mX1)))
                {
                    continue;
                }
                const bool left = sack.mX1 < c.mX;
                for (const ThrowSpot::Kind kind : {ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eUp})
                {
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                    bool hit = false;
                    for (const ThrowArc::Point& p : flight.mPoints)
                    {
                        hit = hit || (std::abs(p.mX - sack.mX1) <= 14 && p.mY >= sack.mY1 - 45 && p.mY <= sack.mY1 + 2);
                    }
                    if (hit)
                    {
                        best = n;
                        bestThrow = static_cast<s32>(kind) * 2 + (left ? 1 : 0);
                        break;
                    }
                }
            }
            if (best < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eKnockSack;
            step.mEntity = sack.mId;
            step.mEdge = best;
            step.mOther = static_cast<u32>(bestThrow);
            add("Knock down HoneySack#" + std::to_string(sack.mId) + " onto the beast at Honey#" + std::to_string(honey.mId) + " from " + std::to_string(nav.Nodes()[best].mX) + "," + std::to_string(nav.Nodes()[best].mY),
                {regionFact(best)}, {{Key::Switch(honey.mSwitch), 1}}, 400, step);
            mD.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
}

void Domain::Builder::RingMuds()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // (an AO moving bomb that has gone off is gone for good: its hazard switch is on)
    for (const Entity& bomb : world.mEntities)
    {
        if (bomb.mKind == EntityKind::eMovingBomb && world.Switch(bomb.mSwitch) != 0)
        {
            d.mStart.Set(Key::Switch(bomb.mSwitch), 1);
        }
    }
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind != EntityKind::eRingMud || mud.mGone)
        {
            continue;
        }
        // (the lift kind stands on a ledge a little over its TLV's foot: Paramonia's path 2, the one of 289..315,1174 on
        // the floor at 1151)
        const s32 at = nav.NodeAt(mud.CentreX(), mud.mY2, mud.mHalf, mud.mInputs[0] == 2 ? 30 : 12);
        if (at < 0)
        {
            continue;
        }
        std::vector<Goap::Fact> gives;
        if (mud.mInputs[0] == 2)
        {
            // (AO: the lift it brings down, to its bottom stop. Paramonia's path 2, measured: its code said back, the lift of
            // 35 came down from 994 to 1275)
            for (s32 f = 0; f < static_cast<s32>(nav.Input().mFeatures.size()); f++)
            {
                const NavFeature& stop = nav.Input().mFeatures[f];
                if (stop.mKind == FeatureKind::eLiftStop && stop.mB == mud.mInputs[1] && stop.mC == 2)
                {
                    gives.push_back({Key::LiftAt(f), 1});
                }
            }
        }
        else if (mud.mInputs[0] == 1)
        {
            gives.push_back({Key::kRing, 1});
        }
        else
        {
            const s32 lever = RingMudLever(world, mud);
            if (lever > 1)
            {
                gives.push_back({Key::Switch(lever), 1});
            }
        }
        if (gives.empty())
        {
            continue;
        }
        // (from anywhere on its screen near it, the nearest cell of each region: it hears him there. Scrabania's path 2: the
        // one at 1318,800 stands against the wall at 1303, at the end of its floor; the sentry at 2628,1758 is told the
        // password from the lift across the gap)
        std::map<s32, s32> nearest;
        const s32 cam = nav.CameraOf(mud.CentreX(), mud.mY2 - 5);
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            // (of either scale: it listens for what he says, wherever on its screen he says it, Brain_2_SingSequenceIdle.
            // Scrabania's path 6, the one in the background on the ledge at 5608,704, over the bat pit from the floor.)
            if (c.mRide || c.mHazard || nav.CameraOf(c.mX, c.mY - 5) != cam || std::abs(c.mX - mud.CentreX()) > 400 || nav.AtScreenEdge(n))
            {
                continue;
            }
            const auto found = nearest.find(mD.mRegions[n]);
            if (found == nearest.end() || std::abs(c.mX - mud.CentreX()) + std::abs(c.mY - mud.mY2) < std::abs(nav.Nodes()[found->second].mX - mud.CentreX()) + std::abs(nav.Nodes()[found->second].mY - mud.mY2))
            {
                nearest[mD.mRegions[n]] = n;
            }
        }
        for (const auto& near : nearest)
        {
            const s32 stand = near.second;
            DomainStep step;
            step.mKind = StepKind::eRingMud;
            step.mEntity = mud.mId;
            step.mEdge = stand;
            // (a lever that sets going a moving bomb within the ring's reach of where he stands: with the ring in hand, for the
            // chant that has to come next. Scrabania's path 2: the sentry's lever of 41 sets the two by the lift going round
            // over its platform he tells it the password from.)
            std::vector<Goap::Fact> needs{regionFact(stand)};
            const NavNode& at = nav.Nodes()[stand];
            bool ring = false;
            for (const Entity& bomb : world.mEntities)
            {
                for (const Goap::Fact& g : bomb.mKind == EntityKind::eMovingBomb && !bomb.mGone && bomb.mInputs[0] > 1 ? gives : NoneOf<Goap::Fact>())
                {
                    ring = ring || (g.mKey == Key::Switch(bomb.mInputs[0]) && nav.CameraOf(bomb.CentreX(), bomb.mY2 - 5) == nav.CameraOf(at.mX, at.mY - 5) &&
                                    std::abs(bomb.CentreX() - at.mX) <= World::kRingReach && std::abs(bomb.mY2 - at.mY) <= World::kRingReach);
                }
            }
            if (ring)
            {
                needs.push_back({Key::kRing, 1});
            }
            add(std::string(mud.mInputs[0] == 1 ? "Get the ring from" : mud.mInputs[0] == 2 ? "Have bring down its lift" : "Have pull its lever") + " RingMud#" + std::to_string(mud.mId) + " from " + std::to_string(at.mX) + "," + std::to_string(at.mY),
                needs, gives, 200, step);
        }
    }
    // The ring's power: on each screen with bombs, from the cell nearest them in each region that is three cells or
    // more from every one of them (they go up round him)
    std::map<s32, std::vector<const Entity*>> byCamera;
    for (const Entity& e : world.mEntities)
    {
        if ((e.mKind == EntityKind::eUxb || e.mKind == EntityKind::eMine || e.mKind == EntityKind::eMovingBomb) && !e.mGone && world.Switch(e.mSwitch) == 0)
        {
            byCamera[nav.CameraOf(e.CentreX(), e.mY2 - 5)].push_back(&e);
        }
    }
    bool rings = false;
    for (const Entity& mud : world.mEntities)
    {
        rings = rings || (mud.mKind == EntityKind::eRingMud && !mud.mGone && mud.mInputs[0] == 1);
    }
    // (AO: and a ring fetched from the next path, by an exit into a path of the level with a giver, and back in the same way: the
    // Rupture Farms return's path 16, "Get some more Spirit Rings and return to clear that bomb out of the way", the giver of
    // path 18 by the way in. Dear: a path there and back.)
    for (std::size_t x = 0; !nav.Input().mIsAe && !world.mRing && !byCamera.empty() && x < nav.Exits().size(); x++)
    {
        const NavExit& exit = nav.Exits()[x];
        const NavFeature& f = nav.Input().mFeatures[exit.mFeature];
        if (exit.mNode < 0 || mD.mRegions[exit.mNode] < 0 || f.mDestPath < 0 || f.mDestPath == nav.Input().mPath || (f.mDestLevel >= 0 && f.mDestLevel != world.mRingLevel) ||
            world.mRingPaths.count(f.mDestPath) == 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eRingFetch;
        step.mEdge = static_cast<s32>(x);
        step.mOther = static_cast<u32>(f.mDestPath);
        const NavNode& at = nav.Nodes()[exit.mNode];
        add("Fetch the ring from path " + std::to_string(f.mDestPath) + " by the exit at " + std::to_string(at.mX) + "," + std::to_string(at.mY), {regionFact(exit.mNode), {Key::kRing, 0}},
            {{Key::kRing, 1}, regionFact(exit.mNode)}, kRingFetchCost, step);
        rings = true;
    }
    // (AO: and grenades fetched with none on him, by an exit into a path from which a boom machine of the level is had, and back in
    // the same way, World::mGrenadePaths: a path that wants one and has none to be had for it. The Rupture Farms return's path 16,
    // "toss a grenade down" on Slig#9010 from the ledge of 695: the only boom machine of the path is below that ledge, and the
    // only way back up from it comes up in front of that Slig. The guide brings them from path 20's.)
    for (std::size_t x = 0; !nav.Input().mIsAe && world.mRocks == 0 && !world.mRealRocks && !world.ThrowablesAreMeat() && x < nav.Exits().size(); x++)
    {
        const NavExit& exit = nav.Exits()[x];
        const NavFeature& f = nav.Input().mFeatures[exit.mFeature];
        const auto hops = world.mGrenadePaths.find(f.mDestPath);
        if (exit.mNode < 0 || mD.mRegions[exit.mNode] < 0 || f.mDestPath == nav.Input().mPath || hops == world.mGrenadePaths.end() || hops->second <= 0 ||
            (f.mDestLevel >= 0 && f.mDestLevel != world.mRingLevel))
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eGrenadeFetch;
        step.mEdge = static_cast<s32>(x);
        step.mOther = static_cast<u32>(f.mDestPath);
        // (back in where the way back comes in, World::mGrenadeBackCameras: at a way out on that camera, not always the one he left by.
        // The Rupture Farms return's path 16, out by the west exit into path 18 and back from it at 6784,213 in the east, past the
        // drop of 3512,314: #1003 and #4005 in the west were not to be had after, seed 2)
        std::vector<std::pair<s32, s32>> ways;
        for (const NavExit& in : nav.Exits())
        {
            if (in.mNode >= 0 && mD.mRegions[static_cast<std::size_t>(in.mNode)] >= 0)
            {
                ways.push_back({in.mNode, nav.Input().mFeatures[in.mFeature].mCamera});
            }
        }
        const auto backCams = world.mGrenadeBackCameras.find(f.mDestPath);
        const s32 back = Domain::GrenadeLanding(exit.mNode, f.mCamera, ways, backCams != world.mGrenadeBackCameras.end() ? backCams->second : std::set<s32>{});
        if (back < 0)
        {
            continue;
        }
        const NavNode& at = nav.Nodes()[exit.mNode];
        add("Fetch grenades from path " + std::to_string(f.mDestPath) + " on by the exit at " + std::to_string(at.mX) + "," + std::to_string(at.mY), {regionFact(exit.mNode), {Key::kRocks, 0}},
            {{Key::kRocks, 1}, regionFact(back)}, kGrenadeFetchCost * hops->second, step);
    }
    for (const auto& screen : rings || world.mRing ? byCamera : std::map<s32, std::vector<const Entity*>>{})
    {
        std::vector<Goap::Fact> gives{{Key::kRing, 0}};
        // (what goes up: its bombs, and the UXBs of the screen that are about disarmed too (an Entity gone, World::mUxbs off), as
        // the ring sets off a UXB whatever its state, AO UXB::VTakeDamage: only Abe's and a Mudokon's touch spare a disarmed one)
        std::vector<const Entity*> blown = screen.second;
        for (const Entity& e : world.mEntities)
        {
            bool off = false;
            for (const UxbAt& uxb : e.mKind == EntityKind::eUxb && e.mGone && nav.CameraOf(e.CentreX(), e.mY2 - 5) == screen.first ? world.mUxbs : NoneOf<UxbAt>())
            {
                off = off || (uxb.mOff && uxb.mHalf == e.mHalf && uxb.mX >= e.mX1 - 6 && uxb.mX <= e.mX2 + 6 && uxb.mY >= e.mY1 - 10 && uxb.mY <= e.mY2 + 10);
            }
            if (off)
            {
                blown.push_back(&e);
            }
        }
        // (and the Sligs that stand within the reach of those: they go up with them, as SleeperMines has a mine's blast take a
        // Slig asleep by it, though the ring itself does a Slig nothing, AO Slig::VTakeDamage. The Rupture Farms return's path
        // 16, Slig#7012 between the disarmed UXBs of 6486 and 6534: "chant to blow up all the bombs and the Slig")
        for (const Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || ShrykullSpawnerNotOut(world, slig) || world.Switch(World::HazardSwitch(slig.mId)) != 0)
            {
                continue;
            }
            bool hit = false;
            for (const Entity* e : blown)
            {
                hit = hit || (e->mKind != EntityKind::eMovingBomb && e->mHalf == slig.mHalf &&
                              InBlast(e->CentreX(), e->mY2, slig.mLive ? slig.mLiveX : slig.CentreX(), slig.mLive ? slig.mLiveY : slig.mY2, slig.mHalf));
            }
            if (hit)
            {
                gives.push_back({Key::Mud(slig.mId), 2});
                gives.push_back({Key::Switch(World::HazardSwitch(slig.mId)), 1});
            }
        }
        // (moving bombs that wait for a switch to set them going, the real one: as still as mines until then, or set going first, so
        // that the chant has them where they have gone. Scrabania's path 2, the two by its bottom lift: "When both
        // mines are together on the right furthest from you chant", once the sentry has pulled the lever of 41)
        std::vector<Goap::Fact> starts;
        for (const Entity* e : screen.second)
        {
            gives.push_back({Key::Switch(e->mSwitch), 1});
            if (e->mKind == EntityKind::eMovingBomb && e->mInputs[0] > 1 && world.Switch(e->mInputs[0], true) == 0)
            {
                starts.push_back({Key::Switch(e->mInputs[0]), 1});
            }
        }
        for (const bool started : {false, true})
        {
        if (started && starts.empty())
        {
            continue;
        }
        std::map<s32, std::pair<s32, s32>> best;
        std::map<s32, s32> entries;
        for (s32 node = 0; node < static_cast<s32>(nav.Nodes().size()); node++)
        {
            const NavNode& at = nav.Nodes()[node];
            // (in the way of one of the screen's own moving bombs is no matter: that comes to him and goes up with the chant)
            bool ownBomb = false;
            for (const Entity* e : at.mHazard && at.mClear >= 0 ? screen.second : std::vector<const Entity*>{})
            {
                ownBomb = ownBomb || (e->mKind == EntityKind::eMovingBomb && nav.Input().mFeatures[at.mClear].mSwitch == e->mSwitch);
            }
            // (not by a screen's edge: he can't stop there, NavGraph::AtScreenEdge; but come to from the screen past it,
            // there he stops, and from where it is the only cell out of the blasts: Scrabania's path 8, the end of the mines'
            // floor at 2663, come back to from the sentry's screen, "head back and wait for the mine to stop on the left side
            // of the screen and chant")
            // (a lift's platform too, where lifts are planned on (NavInput::mLiftsStay): Scrabania's path 2, the two bombs the
            // sentry's lever sets going are chanted at from the lift it is told the password from)
            if (at.mRide || (at.mHazard && !ownBomb) || at.mLow || (at.mLiftStop >= 0 && !nav.Input().mLiftsStay) || nav.CameraOf(at.mX, at.mY - 5) != screen.first)
            {
                continue;
            }
            // (three cells or more from the bombs that stay where they are. The ring's pulse only gets a moving bomb some
            // 200 off, so where one is further than that the cell is only had on its track, where it comes to him: the
            // chant waits for it, ChantWithRing. Scrabania's path 2, "head right and chant to eliminate the mine": onto its
            // floor by the lever of 58, where his coming sets it going.)
            // (and further from the moving bombs that wait to be set going: theirs is an air explosion, World::kBombClear)
            s32 nearest = 100000;
            bool outOfReach = false;
            bool byStill = false;
            for (const Entity* e : blown)
            {
                if (e->mKind == EntityKind::eMovingBomb && !started && e->mInputs[0] > 1 && world.Switch(e->mInputs[0], true) == 0)
                {
                    // (and as far as a mine's blast on the floor: Scrabania's path 2, from 2413,1658, 71 along and 31 down from
                    // the still one of 2305..2379,1689 by the bottom lift (102, just past kBombClear), he went up with it every
                    // time, 30 deaths. "When both mines are together on the right furthest from you chant": set going first.)
                    const s32 scale = at.mHalf ? 2 : 1;
                    byStill = byStill || std::abs(e->CentreX() - at.mX) + std::abs(e->mY2 - at.mY) < World::kBombClear ||
                              (std::abs(e->CentreX() - at.mX) <= 116 / scale && std::abs(e->mY2 - at.mY) <= 53 / scale);
                }
                else if (e->mKind != EntityKind::eMovingBomb)
                {
                    nearest = std::min(nearest, std::abs(e->CentreX() - at.mX) + std::abs(e->mY2 - at.mY));
                    // (out of the reach of what they go up in, GroundExplosion: 113 either way and 50 up and down at its
                    // biggest, of where he is (GroundExplosion::DealDamageRect tests the place of what it hits, not its box),
                    // and a few pixels more. Scrabania's path 4: from 3362,801, 89 off the mines of 3451..3525, he went up
                    // with them; path 8: the mines of 2353..2552 chanted at from the end of their floor at 2663, 123 off.)
                    const s32 scale = at.mHalf ? 2 : 1;
                    byStill = byStill || (std::abs(e->CentreX() - at.mX) <= 116 / scale && std::abs(e->mY2 - at.mY) <= 53 / scale);
                }
                else if (!ownBomb && (std::abs(e->CentreX() - at.mX) > World::kRingReach || std::abs(e->mY2 - at.mY) > World::kRingReach))
                {
                    outOfReach = true;
                }
            }
            if (nearest < 3 * NavGraph::GridStep(at.mHalf) || byStill)
            {
                continue;
            }
            // (on a bomb's track, the chant is had from where he steps onto it: the walk there is the chant task's own, so
            // that it is chanted at as soon as it comes, ChantWithRing)
            s32 entry = node;
            for (const NavEdge& in : nav.Edges())
            {
                entry = ownBomb && in.mTo == node && !nav.Nodes()[in.mFrom].mHazard && in.mKind == EdgeKind::eWalk ? in.mFrom : entry;
            }
            if (ownBomb && entry == node)
            {
                continue;
            }
            const s32 score = (outOfReach ? 100000 : 0) + std::min(nearest, 99999);
            const auto found = best.find(mD.mRegions[entry]);
            if (found == best.end() || score < found->second.first)
            {
                best[mD.mRegions[entry]] = {score, node};
                entries[mD.mRegions[entry]] = entry;
            }
        }
        for (const auto& from : best)
        {
            const s32 cell = from.second.second;
            DomainStep step;
            step.mKind = StepKind::eRingBlast;
            step.mEdge = cell;
            std::vector<Goap::Fact> needs{regionFact(entries[from.first]), {Key::kRing, 1}};
            needs.insert(needs.end(), started ? starts.begin() : starts.end(), starts.end());
            BlastAsides(blown, needs);
            add("Blow up the bombs of screen " + std::to_string(screen.first) + " with the ring from " + std::to_string(nav.Nodes()[cell].mX) + "," + std::to_string(nav.Nodes()[cell].mY) + (started ? " once they go" : ""),
                needs, gives, 250, step);
        }
        }
    }
}

} // namespace BotAe
