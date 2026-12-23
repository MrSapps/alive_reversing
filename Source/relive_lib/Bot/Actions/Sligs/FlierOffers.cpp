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

namespace Bot {

// AE, saving them, in FeeCo: a Mudokon not yet saved on the floor of this Slig, near enough for a fart's blast at it. The
// lobby's Secret 26: the fart from 1687,360 at Slig#23005 went off at 2145,433 and killed a Mudokon of 2062..2112,460.
static bool FeecoMudokonsBy(const NavGraph& nav, const World& world, bool saves, const Entity& slig)
{
    if (!nav.Input().mIsAe || !saves || !world.mFeecoLobby || slig.mKind != EntityKind::eSlig)
    {
        return false;
    }
    for (const Entity& m : world.mEntities)
    {
        const s32 mx = m.mLive ? m.mLiveX : m.CentreX();
        const s32 my = m.mLive ? m.mLiveY : m.mY2;
        if (m.mKind == EntityKind::eMudokon && !m.mGone && m.mHalf == slig.mHalf && std::abs(my - slig.mY2) <= 40 && mx >= slig.mBeatMin - 150 && mx <= slig.mBeatMax + 150)
        {
            return true;
        }
    }
    return false;
}

// A Brew drunk and its fart taken along: to a flying Slig, by a mine, under a Slig
void Domain::Builder::Farts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A Brew can also be drunk and taken along: the fart it gives is then made where a flying Slig can be got at
    // from (the cells he comes into a region at, out of that Slig's own stretch and with no orb on the screen),
    // and until the Slig is dead nothing is crossed into the stretch its track goes along.
    d.mStart.Set(Key::kBrew, world.mBrew ? 1 : 0);
    {
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            const s32 at = brew.mKind == EntityKind::eBrew && !brew.mGone ? UseNode(nav, brew, nullptr) : -1;
            if (at < 0)
            {
                continue;
            }
            machines = true;
            DomainStep drink;
            drink.mKind = StepKind::eDrink;
            drink.mEntity = brew.mId;
            for (s32 k = 0; k < std::min(brew.mState, 8); k++)
            {
                add("Drink at Brew#" + std::to_string(brew.mId), {regionFact(at), {Key::kBrew, 0}, {Key::BrewsUsed(brew.mId), k}}, {{Key::kBrew, 1}, {Key::BrewsUsed(brew.mId), k + 1}}, 150, drink);
            }
        }
        const std::size_t crossings = d.mActions.size();
        for (const Entity& flier : world.mEntities)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            std::vector<std::pair<s32, s32>> ends;
            if (flier.mKind == EntityKind::eFlier && world.Switch(flier.mSwitch))
            {
                d.mStart.Set(Key::Switch(flier.mSwitch), 1);
            }
            if (!machines || flier.mKind != EntityKind::eFlier || flier.mGone || world.mFleechKilled.count(flier.mId) != 0 || !FlierTrack(nav.Input(), flier.CentreX(), (flier.mY1 + flier.mY2) / 2, x1, y1, x2, y2, &ends))
            {
                continue;
            }
            // (not one with a security orb on its screen: the Brew is for the orb, and the flying Slig is taken over
            // once that is gone. Terminal 5: its machine has two Brews, and both went on the flying Slig under
            // the Chant Protector, the first one missing.)
            bool underOrb = false;
            for (const Entity& e : world.mEntities)
            {
                underOrb = underOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mCamera == flier.mCamera);
            }
            if (underOrb)
            {
                continue;
            }
            const auto inZone = [&](s32 node)
            {
                const NavNode& n = nav.Nodes()[node];
                return n.mHalf == flier.mHalf && n.mX >= x1 - 50 && n.mX <= x2 + 50 && n.mY >= y1 - 60 && n.mY <= y2 + 140;
            };
            const Goap::Fact dead{Key::Switch(flier.mSwitch), 1};
            const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), flier.mHalf, nullptr);
            std::set<s32> regions;
            for (std::size_t ai = 0; ai < crossings; ai++)
            {
                const DomainStep s = d.mSteps[d.mActions[ai].mTag];
                if (s.mKind != StepKind::eCross || s.mEdge < 0)
                {
                    continue;
                }
                const s32 node = nav.Edges()[s.mEdge].mTo;
                const NavNode& n = nav.Nodes()[node];
                if (n.mHalf != flier.mHalf || inZone(node) || !regions.insert(d.mRegions[node]).second)
                {
                    continue;
                }
                bool orb = false;
                for (const Entity& e : world.mEntities)
                {
                    orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), (e.mY1 + e.mY2) / 2) == nav.CameraOf(n.mX, n.mY - 20));
                }
                std::vector<FartFlight::Point> corners;
                s32 length = 0;
                s32 bestLen = -1;
                for (const std::pair<s32, s32>& end : ends)
                {
                    if (!orb && FartFlight::Route(nav.Input(), n.mHalf, {n.mX, n.mY - 28}, {end.first, end.second - 20}, kFartReach / 2, corners, &length, &gates) && (bestLen < 0 || length < bestLen))
                    {
                        bestLen = length;
                    }
                }
                if (bestLen < 0)
                {
                    regions.erase(d.mRegions[node]);
                    continue;
                }
                DomainStep bomb;
                bomb.mKind = StepKind::eFartBomb;
                bomb.mEntity = flier.mId;
                bomb.mEdge = node;
                add("Fly a fart from " + std::to_string(n.mX) + "," + std::to_string(n.mY) + " to FlyingSlig#" + std::to_string(flier.mId), {regionFact(node), {Key::kBrew, 1}}, {dead, {Key::kBrew, 0}}, 500 + bestLen / 3, bomb);
            }
        }
    }

    // The fart a Brew gives can also be left by a mine: made two cells from it with his back to it, it hangs there
    // and goes off 220 frames later, by which time he is well away. For where an orb watches the screen (no
    // chanting, so no flying it): Feeco's lobby.
    for (const Entity& mine : world.mEntities)
    {
        if (mine.mKind != EntityKind::eMine || mine.mGone)
        {
            continue;
        }
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            machines = machines || (brew.mKind == EntityKind::eBrew && !brew.mGone);
        }
        const s32 cell = NavGraph::GridStep(mine.mHalf);
        for (s32 side = -1; machines && side <= 1; side += 2)
        {
            const s32 stand = nav.NodeAt(mine.CentreX() + side * 2 * cell, mine.mY2, mine.mHalf, 12);
            const s32 between = nav.NodeAt(mine.CentreX() + side * cell, mine.mY2, mine.mHalf, 12);
            if (stand < 0 || between < 0 || nav.Nodes()[stand].mHazard || nav.Nodes()[stand].mLine != nav.Nodes()[between].mLine)
            {
                continue;
            }
            DomainStep drop;
            drop.mKind = StepKind::eFartBomb;
            drop.mEntity = mine.mId;
            drop.mEdge = stand;
            add("Leave a fart by Mine#" + std::to_string(mine.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), {regionFact(stand), {Key::kBrew, 1}}, {{Key::Switch(mine.mSwitch), 1}, {Key::kBrew, 0}}, 450, drop);
        }
    }

    // And under a Slig that stands on a floor a little over his (Feeco's lobby: the one on the platform by the
    // door at 2162,900, from the floor 80 under it): the blast reaches 60 up from 28 over his feet. Until it is
    // dead nothing is crossed onto its floor near it, as with one a fart is flown at.
    for (const Entity& slig : world.mEntities)
    {
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            machines = machines || (brew.mKind == EntityKind::eBrew && !brew.mGone);
        }
        if (!machines || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        s32 fy = 0;
        const s32 feet = slig.mY2 - 4;
        if (nav.FloorBelow(slig.CentreX(), feet + 20, slig.mHalf, &fy) < 0 || fy - feet < 30 || fy - feet > 84)
        {
            continue;
        }
        const s32 stand = nav.NodeAt(slig.CentreX(), fy, slig.mHalf, 14);
        if (stand < 0 || nav.Nodes()[stand].mHazard)
        {
            continue;
        }
        const Goap::Fact dead{Key::Mud(slig.mId), 2};
        for (Goap::Action& a : d.mActions)
        {
            const DomainStep& s = d.mSteps[a.mTag];
            s32 node = -1;
            if (s.mKind == StepKind::eExit && s.mEdge >= 0)
            {
                node = nav.Exits()[s.mEdge].mNode;
            }
            else if (s.mKind == StepKind::eCross && s.mEdge >= 0)
            {
                node = nav.Edges()[s.mEdge].mTo;
            }
            else if (s.mKind == StepKind::eRocks || s.mKind == StepKind::eUse)
            {
                // (and what is done standing on its floor: the bone bag by that door, where it shot him six
                // times over. The walkthrough: the fart, "clear out until it blows", then "hit the Bone Sack".)
                const Entity* thing = world.Find(s.mEntity);
                node = thing ? UseNode(nav, *thing, nullptr) : -1;
            }
            if (node >= 0 && nav.Nodes()[node].mHalf == slig.mHalf && std::abs(nav.Nodes()[node].mY - feet) <= 30 && std::abs(nav.Nodes()[node].mX - slig.CentreX()) <= kFartSligZone)
            {
                a.mPre.push_back(dead);
            }
        }
        DomainStep drop;
        drop.mKind = StepKind::eFartBomb;
        drop.mEntity = slig.mId;
        drop.mEdge = stand;
        add("Leave a fart under Slig#" + std::to_string(slig.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), {regionFact(stand), {Key::kBrew, 1}}, {dead, {Key::kBrew, 0}}, 450, drop);
    }
}

// Flying Sligs: the levers under their tracks, and taking them over
void Domain::Builder::Fliers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    // A lever under the track of a flying Slig that is about, or of one its own switch lets out of a spawner: he
    // stands still for the pull with it over him, so that is dear (where a flying Slig of his own can pull it for
    // him, below, that is the way). The Barracks' path 14: the levers of switches 208 and 214 on the long floor.
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& use = d.mSteps[a.mTag];
        const Entity* lever = use.mKind == StepKind::eUse ? world.Find(use.mEntity) : nullptr;
        if (!nav.Input().mIsAe || !lever || lever->mKind != EntityKind::eLever)
        {
            continue;
        }
        const auto over = [&](s32 fx, s32 fy)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            if (!FlierTrack(nav.Input(), fx, fy, x1, y1, x2, y2, nullptr, nullptr, 3) || lever->CentreX() < x1 - 60 || lever->CentreX() > x2 + 60 || lever->mY2 < y1 || lever->mY2 > y2 + 120)
            {
                return false;
            }
            // (not where the track only just comes onto the lever's screen, 60 of it or less: it sees what is
            // on the screen it is on itself, and is there a few frames of its round. The lever of 208 at 1564,
            // on the screen from 1500, with the track of the flying Slig of 1186 to 1551.)
            const s32 camW = nav.Input().mCamW;
            const s32 lo = (lever->CentreX() / camW) * camW;
            return std::min(x2, lo + camW - 1) - std::max(x1, lo) > 60;
        };
        bool under = false;
        for (const FlierAt& f : world.mFliers)
        {
            under = under || (f.mHalf == lever->mHalf && over(f.mX, f.mY - 15));
        }
        for (const Entity& spawner : world.mEntities)
        {
            // (one that is on has let its flying Slig out already, seen yet or not; and one the lever's switch
            // goes to, whichever way: turned over it lets out another)
            bool lets = spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && spawner.mHalf == lever->mHalf && world.Switch(spawner.mSwitch) != 0 && world.mNoFlier.count(spawner.mId) == 0;
            for (const Goap::Fact& e : a.mEffects)
            {
                lets = lets || (spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && spawner.mHalf == lever->mHalf && e.mKey == Key::Switch(spawner.mSwitch));
            }
            if (lets)
            {
                under = under || over(spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2);
            }
        }
        if (under)
        {
            a.mCost += 1500;
        }
    }
    // (AE, saving them, the Brewery: a lever he has no use of himself, on no floor he stands on, pulled by a flying Slig all
    // the same. Those first, in a pass of their own, so that a spawner such a lever turns on is planned with it. Zulag 2:
    // "fly past the lower electric gate and go down to pull a lever", Lever#14001 of switch 4 at 1687,1440, which turns on
    // spawner #2005 whose flying Slig opens the cage of #13002, #13003 and #13010, "can't be had from here".)
    const bool bareLevers = mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mZulag2;
    std::set<u32> barePulled;
    for (s32 pass = bareLevers ? 0 : 1; pass < 2; pass++)
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eFlierSpawner || world.mNoFlier.count(spawner.mId) != 0)
        {
            continue;
        }
        // (a spawner that a switch turns on, off now, with something to do that turns it on: that first)
        bool turnedOn = spawner.mSwitch <= 1 || world.Switch(spawner.mSwitch) != 0;
        bool canTurnOn = false;
        // (what turns it on done already, its switch not yet through the timer between them: as good as on.
        // The Barracks' path 14: planned on the frame the lever of 210 was pulled, with 213 still off, the
        // flying Slig was not to be had and he went for the next lever himself.)
        bool onItsWay = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(spawner.mSwitch), 1}) != a.mEffects.end())
            {
                canTurnOn = true;
                const Goap::Fact& own = a.mEffects.front();
                onItsWay = onItsWay || (own.mKey != Key::Switch(spawner.mSwitch) && own.mKey >= Key::Switch(0) && own.mKey < Key::Switch(256) && world.Switch(static_cast<s32>(own.mKey - Key::Switch(0))) == own.mValue);
            }
        }
        // (nor with a flying Slig of the map's by it to be had: two of them are one too many. Terminal 5: its
        // spawner on, the one taken over met the other at 20 pixels and the grenade for it burst both.)
        bool mapFlier = false;
        const Entity* ownFlier = nullptr;
        for (const Entity& flier : world.mEntities)
        {
            if (!ownFlier && flier.mKind == EntityKind::eFlier && !flier.mGone && flier.mHalf == spawner.mHalf && world.mFleechKilled.count(flier.mId) == 0 && world.Switch(flier.mSwitch) == 0 &&
                std::abs(flier.CentreX() - spawner.CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner.mY1 + spawner.mY2) / 2) <= 1000)
            {
                ownFlier = &flier;
            }
            mapFlier = mapFlier || (flier.mKind == EntityKind::eFlier && !flier.mGone && flier.mHalf == spawner.mHalf && world.mFleechKilled.count(flier.mId) == 0 && world.Switch(flier.mSwitch) == 0 &&
                                    std::abs(flier.CentreX() - spawner.CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner.mY1 + spawner.mY2) / 2) <= 1000);
        }
        const bool wantsOn = !turnedOn && canTurnOn && !onItsWay && !mapFlier;
        // (AE, saving them, the Brewery: one off with nothing in the plan to turn it on, and no flying Slig of the map's by it:
        // nothing to be had of it. Zulag 2's spawner #2005, of switch 4 that a lever only a flying Slig gets to turns on: had
        // pull the lever by the Mudokons' cage, he waited 3,300 frames for it, and the path was given up.)
        // (Zulag 2: but not one whose flying Slig is out and about: the timer of the lever of 3 turns switch 6 on and off
        // again, and the two it let out chase him left to where he takes one over, "run left from the flying Sligs")
        bool outAbout = false;
        for (const FlierAt& f : bareLevers ? world.mFliers : NoneOf<FlierAt>())
        {
            outAbout = outAbout || (f.mEntity == 0 && f.mHalf == spawner.mHalf && std::abs(f.mX - spawner.CentreX()) + std::abs(f.mY - (spawner.mY1 + spawner.mY2) / 2) <= 1500);
        }
        if (mSaves && nav.Input().mIsAe && world.mBrewery && !turnedOn && !canTurnOn && !onItsWay && !mapFlier && !outAbout)
        {
            continue;
        }
        // The cells he can get to without going onto the floor of any of those Sligs
        const std::vector<FlierTarget> targets = FlierTargets(nav.Input(), world, spawner);
        // (where he stands on the floor of one of them there is no bombing it from, but a lever or a lock the
        // flying Slig is wanted for is another matter: then nothing is kept off)
        bool onTheirs = false;
        const auto guarded = [&nav, &targets, &onTheirs](s32 node)
        {
            if (onTheirs)
            {
                return false;
            }
            for (const FlierTarget& target : targets)
            {
                if (OnFlierTargetsFloor(nav, target, node))
                {
                    return true;
                }
            }
            return false;
        };
        std::vector<u8> reach(nav.Nodes().size(), 0);
        if (abeNode < 0)
        {
            continue;
        }
        onTheirs = guarded(abeNode);
        std::vector<s32> open{abeNode};
        reach[abeNode] = 1;
        // (how each cell was come to: the cell before it, and the edge if it was one)
        std::vector<std::pair<s32, s32>> cameBy(nav.Nodes().size(), {-1, -1});
        while (!open.empty())
        {
            const s32 at = open.back();
            open.pop_back();
            // (the cells of a region are walked between without an edge)
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                if (!reach[n] && d.mRegions[n] == d.mRegions[at] && !guarded(static_cast<s32>(n)))
                {
                    reach[n] = 1;
                    cameBy[n] = {at, -1};
                    open.push_back(static_cast<s32>(n));
                }
            }
            for (std::size_t ei = 0; ei < nav.Edges().size(); ei++)
            {
                const NavEdge& edge = nav.Edges()[ei];
                // (not through what is shut as things are: the place to take it over from is one he can get to now)
                // (but into the stretch of the flying Slig that is to be taken over: that is where it is had)
                s32 sw = 0;
                s32 value = 0;
                if (edge.mFrom == at && !reach[edge.mTo] && nav.Condition(edge, &sw, &value) && world.Switch(sw) != value && !(ownFlier && sw == ownFlier->mSwitch))
                {
                    continue;
                }
                if (edge.mFrom == at && !reach[edge.mTo] && !guarded(edge.mTo))
                {
                    reach[edge.mTo] = 1;
                    cameBy[edge.mTo] = {at, static_cast<s32>(ei)};
                    open.push_back(edge.mTo);
                }
            }
        }
        // (not by its own track only, though it is off: the Barracks' path 7 has one flying about already by
        // a spawner that is off, and that one is taken over from a screen of its own track)
        // (AE, saving them, Zulag 2: from where its own flying Slig is had, not one of the others' about: #2005's was
        // looked for at 1887,1140 for the flying Sligs of #7002 and #7003 that fly there, where he took over one of theirs
        // and it never got past #2005's to Lever#13000 (14000 frames, z2/runs/r19_s1); from 2487,459 on #2005's own track
        // it was had and pulled the lever)
        s32 spot = nav.Input().mIsAe && nav.Input().mSaves && nav.Input().mZulag2 ? FlierSpot(nav, world, spawner, reach, true) : -1;
        if (spot < 0)
        {
            spot = FlierSpot(nav, world, spawner, reach, false);
        }
        // (no place for it but on screens with security orbs: from one of those once its orb is gone, where
        // something here gets rid of that orb. Terminal 5: the Chant Protector over the Brew machine's screen is
        // blown up with a fart, and the flying Slig taken over from that screen then.)
        s32 orbGone = 0;
        if (spot < 0)
        {
            for (const Entity& orb : world.mEntities)
            {
                if (orb.mKind != EntityKind::eSecurityOrb || orb.mGone || spot >= 0)
                {
                    continue;
                }
                // (a Brew machine about: a fart is flown at an orb, further on)
                bool can = false;
                for (const Entity& brew : world.mEntities)
                {
                    can = can || (brew.mKind == EntityKind::eBrew && !brew.mGone);
                }
                if (!can)
                {
                    continue;
                }
                World without = world;
                for (Entity& e : without.mEntities)
                {
                    e.mGone = e.mGone || e.mId == orb.mId;
                }
                spot = FlierSpot(nav, without, spawner, reach, false);
                orbGone = spot >= 0 ? World::HazardSwitch(orb.mId) : 0;
            }
        }
        if (spot < 0)
        {
            continue;
        }
        // The way to that place goes into the stretch of the flying Slig to be had: he is to be at the way in, the
        // step goes on from there by itself, and what is done with it sees it gone (it is burst at the end).
        // Terminal 5: the one under the Chant Protector, whose grenades got him on the mines' floor six times in
        // a row.
        std::vector<Goap::Fact> flierGone;
        s32 wayIn = spot;
        if (ownFlier)
        {
            flierGone.push_back({Key::Switch(ownFlier->mSwitch), 1});
            for (s32 at = spot; at >= 0 && cameBy[at].first >= 0; at = cameBy[at].first)
            {
                s32 sw = 0;
                s32 value = 0;
                if (cameBy[at].second >= 0 && nav.Condition(nav.Edges()[cameBy[at].second], &sw, &value) && sw == ownFlier->mSwitch && world.Switch(sw) != value)
                {
                    wayIn = cameBy[at].first;
                }
            }
        }
        // (the levers he has no use of himself, as above: once for each spawner, in the first pass it is planned in)
        if (bareLevers && barePulled.insert(spawner.mId).second)
        {
            // (Zulag 2: had from the region of the cell on the spawner's own screen furthest from it, by its lever, when it is
            // taken over a screen and more off (FlierSpot): the run left to there, with its flying Sligs after him, is the step's
            // own, one go-to at a run with nothing to stop for between the rows of mines. Planned as crossings, he stood at
            // the end of each, and the grenades got him at 2712 and 2337.)
            s32 from = wayIn;
            const s32 ownCam = nav.CameraOf(spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2);
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (std::abs(nav.Nodes()[static_cast<std::size_t>(spot)].mX - spawner.CentreX()) > nav.Input().mCamW && reach[n] && !node.mHazard && !node.mLow && node.mTrapDoor < 0 && node.mLiftStop < 0 &&
                    node.mHalf == spawner.mHalf && nav.CameraOf(node.mX, node.mY - 5) == ownCam &&
                    (from == wayIn || node.mX < nav.Nodes()[static_cast<std::size_t>(from)].mX))
                {
                    from = static_cast<s32>(n);
                }
            }
            BareLeverPulls(spawner, spot, from, wantsOn, orbGone, flierGone);
        }
        if (pass == 0)
        {
            continue;
        }
        // One step for those that can be got at as things are, and one for each that something has to be opened
        // for first
        std::vector<Goap::Fact> gives;
        std::string names;
        DomainStep bomb;
        bomb.mKind = StepKind::eFlierBomb;
        bomb.mEntity = spawner.mId;
        bomb.mEdge = spot;
        const std::string from = " with the flying Slig of FlierSpawner#" + std::to_string(spawner.mId) + " from " + std::to_string(nav.Nodes()[spot].mX) + "," + std::to_string(nav.Nodes()[spot].mY);
        // (AE, saving them, the Brewery: a grenade's blast at a mine sets off the mines by it too, AirExplosion's 60 to
        // each side, Mine::VTakeDamage. Zulag 2's rows of mines 25 apart at 1975..2149, 2400..2474 and 2775..2849,
        // "blow up ... all of the mines": the ones between others have no place to be thrown at from, and his own
        // way past them, which the pair's needs, was never had.)
        const auto blastGives = [&](const FlierTarget& target)
        {
            std::vector<Goap::Fact> also;
            for (const Entity& other : target.mMine && bareLevers ? world.mEntities : NoneOf<Entity>())
            {
                if (other.mKind == EntityKind::eMine && !other.mGone && other.mId != target.mSlig && other.mHalf == spawner.mHalf && std::abs(other.mY2 - target.mFloorY) <= 20 &&
                    std::abs(other.CentreX() - target.mX) <= FartFlight::kBlastX)
                {
                    also.push_back({Key::Switch(World::HazardSwitch(other.mId)), 1});
                }
            }
            return also;
        };
        for (const FlierTarget& target : targets)
        {
            if (onTheirs)
            {
                break;
            }
            // (its floor is a stretch nothing is crossed into until it is dead: GameView::BuildNavInput)
            const Goap::Fact dead{Key::Switch(World::HazardSwitch(target.mSlig)), 1};
            const std::vector<Goap::Fact> blast = blastGives(target);
            if (!target.mShots.empty())
            {
                gives.push_back(dead);
                for (const Goap::Fact& f : blast)
                {
                    if (std::find(gives.begin(), gives.end(), f) == gives.end())
                    {
                        gives.push_back(f);
                    }
                }
                names += " #" + std::to_string(target.mSlig);
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(wayIn)};
            for (const std::pair<s32, s32>& need : target.mNeeds)
            {
                pre.push_back({Key::Switch(need.first), need.second});
            }
            if (orbGone != 0)
            {
                pre.push_back({Key::Switch(orbGone), 1});
            }
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            std::vector<Goap::Fact> killed{dead};
            killed.insert(killed.end(), blast.begin(), blast.end());
            add("Bomb Slig #" + std::to_string(target.mSlig) + from + " once the way to it is open", pre, killed, 800, bomb);
        }
        if (!gives.empty())
        {
            std::vector<Goap::Fact> pre{regionFact(wayIn)};
            if (orbGone != 0)
            {
                pre.push_back({Key::Switch(orbGone), 1});
            }
            gives.insert(gives.end(), flierGone.begin(), flierGone.end());
            // (its spawner off, and a lever for it: on first. Terminal 5: each flying Slig that is burst turns
            // the spawner off again.)
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            add("Bomb Sligs" + names + from, pre, gives, 800, bomb);
        }
        // A lever it can fly to it pulls for him: what his own pull of it needs and gives, but for where he
        // stands. (The Barracks' path 1: "the right lever deactivates the electric walls and opens the door",
        // on a floor he can't get to.)
        std::vector<s32> which;
        // (AE, saving them, the Brewery: not the electric walls a zone turns on and off, FlierGates)
        const std::vector<NavLine> shut = bareLevers ? FlierGates(nav.Input(), spawner.mHalf, &world, &which) : FartFlight::Gates(nav.Input(), spawner.mHalf, &world, &which);
        const s32 fromX = spawner.CentreX();
        const s32 fromY = (spawner.mY1 + spawner.mY2) / 2;
        // (AE, saving them, the Brewery's path 3 (Zulag 8): a lever it gets to once gates something here opens are open, as
        // well as one it gets to as things are: FlierOpens)
        const bool pens = mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mPath == 3;
        const std::vector<std::pair<s32, s32>> penSlogs = pens ? PenSlogs(world) : std::vector<std::pair<s32, s32>>{};
        // (and first a lever he has no use of himself, on no floor of his, pulled by the flying Slig all the same: the gate it
        // opens is then one something here opens for the others. Zulag 8's Lever#7001 of switch 23 on the top of the wall at
        // 825..850,460, for the slam door at 975,340 between the pens of 22 and 21, "pulling levers to open gates".)
        for (const Entity& lever : pens ? world.mEntities : NoneOf<Entity>())
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mSwitch >= 256 || lever.mHalf != spawner.mHalf || world.Switch(lever.mSwitch) != 0 ||
                std::abs(lever.CentreX() - fromX) + std::abs(lever.mY2 - fromY) > 2 * kFlierReach)
            {
                continue;
            }
            bool own = false;
            for (const Goap::Action& a : d.mActions)
            {
                own = own || (d.mSteps[a.mTag].mKind == StepKind::eUse && d.mSteps[a.mTag].mEntity == lever.mId);
            }
            if (own || (wantsOn && lever.mSwitch == spawner.mSwitch))
            {
                continue;
            }
            bool way = false;
            for (s32 side = 0; side < 2 && !way; side++)
            {
                const FlierFlight::Shot pull = FlierLeverPull(nav.Input(), world, lever, side == 1);
                std::vector<std::pair<s32, s32>> corners;
                way = FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, pull.mX, pull.mY, &shut, corners, &world);
            }
            std::map<s32, s32> set = FlierOpens(nav.Input(), world, spawner.mHalf, d.mActions);
            set.erase(lever.mSwitch);
            if (way)
            {
                set.clear();
            }
            else if (!FlierOpensWay(nav.Input(), world, spawner.mHalf, fromX, fromY, lever, set))
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(wayIn), {Key::Switch(lever.mSwitch), 0}};
            for (const auto& [sw, value] : set)
            {
                pre.push_back({Key::Switch(sw), value});
            }
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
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
        const std::map<s32, s32> opens = pens ? FlierOpens(nav.Input(), world, spawner.mHalf, d.mActions) : std::map<s32, s32>{};
        for (const Entity& lever : world.mEntities)
        {
            // (as far as a Slig it bombs: Zulag 11's at 1962,1200, the way on, "go up after the door marked 'A', kill
            // the flying Slig and pull the lever", 1,940 from where it is let out)
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mHalf != spawner.mHalf || std::abs(lever.CentreX() - fromX) + std::abs(lever.mY2 - fromY) > 2 * kFlierReach)
            {
                continue;
            }
            bool way = false;
            for (s32 side = 0; side < 2 && !way; side++)
            {
                const FlierFlight::Shot pull = FlierLeverPull(nav.Input(), world, lever, side == 1);
                std::vector<std::pair<s32, s32>> corners;
                way = FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, pull.mX, pull.mY, &shut, corners, &world);
            }
            // (the switches those gates want, but none the lever's own pull sets: Zulag 8's pen levers, past the gate of
            // switch 27 that the lever by the spawner opens, "have him pull the right lever to drop the gate")
            std::vector<Goap::Fact> opened;
            if (!way && !opens.empty())
            {
                std::map<s32, s32> set = opens;
                set.erase(lever.mSwitch);
                for (const Goap::Action& a : d.mActions)
                {
                    for (const Goap::Fact& e : d.mSteps[a.mTag].mKind == StepKind::eUse && d.mSteps[a.mTag].mEntity == lever.mId ? a.mEffects : std::vector<Goap::Fact>{})
                    {
                        if (e.mKey >= Key::Switch(0) && e.mKey < Key::Switch(256))
                        {
                            set.erase(static_cast<s32>(e.mKey - Key::Switch(0)));
                        }
                    }
                }
                way = FlierOpensWay(nav.Input(), world, spawner.mHalf, fromX, fromY, lever, set);
                for (const auto& [sw, value] : way ? set : std::map<s32, s32>{})
                {
                    opened.push_back({Key::Switch(sw), value});
                }
            }
            const std::string own = "Use " + std::string(EntityKindName(lever.mKind)) + "#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " o";
            const std::size_t count = d.mActions.size();
            for (std::size_t ai = 0; way && ai < count; ai++)
            {
                const DomainStep own_step = d.mSteps[d.mActions[ai].mTag];
                const std::string name = d.mActions[ai].mName;
                if (own_step.mKind != StepKind::eUse || own_step.mEntity != lever.mId || (name != own + "n" && name != own + "ff"))
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(wayIn)};
                for (const Goap::Fact& fact : d.mActions[ai].mPre)
                {
                    if (fact.mKey != Key::kRegion)
                    {
                        pre.push_back(fact);
                    }
                }
                for (const Goap::Fact& fact : opened)
                {
                    if (std::find_if(pre.begin(), pre.end(), [&fact](const Goap::Fact& p) { return p.mKey == fact.mKey; }) == pre.end())
                    {
                        pre.push_back(fact);
                    }
                }
                if (wantsOn)
                {
                    // (and not the lever that turns it on, with the flying Slig it lets out)
                    if (std::find(d.mActions[ai].mEffects.begin(), d.mActions[ai].mEffects.end(), Goap::Fact{Key::Switch(spawner.mSwitch), 1}) != d.mActions[ai].mEffects.end())
                    {
                        continue;
                    }
                    pre.push_back({Key::Switch(spawner.mSwitch), 1});
                }
                DomainStep pull;
                pull.mKind = StepKind::eFlierPull;
                pull.mEntity = spawner.mId;
                pull.mOther = lever.mId;
                pull.mEdge = spot;
                std::vector<Goap::Fact> effects = d.mActions[ai].mEffects;
                effects.insert(effects.end(), flierGone.begin(), flierGone.end());
                if (orbGone != 0)
                {
                    pre.push_back({Key::Switch(orbGone), 1});
                }
                // (AE, saving them, the Brewery's path 3: a pen's lever once the Slogs of the floor under the pens are got.
                // The grenades for them go off as far as 113 either side, and a Mudokon dropped from the pen of 22 stands at
                // 962, 97 from the Slogs of 1059.)
                for (std::size_t i = 0; IsPenLever(nav.Input(), world, lever) && i < penSlogs.size(); i++)
                {
                    if (penSlogs[i].first <= kPensRight + 150)
                    {
                        pre.push_back({Key::PenSlogs(static_cast<s32>(i)), 1});
                    }
                }
                const std::size_t before = d.mActions.size();
                add("Have the flying Slig of FlierSpawner#" + std::to_string(spawner.mId) + " pull " + name.substr(4), pre, effects, FlierErrandCost(spawner.CentreX(), spawner.mY2, lever.CentreX(), lever.mY2), pull);
                if (d.mActions.size() > before)
                {
                    d.mActions.back().mOrderKey = FlierErrandCost(spawner.CentreX(), spawner.mY2, lever.CentreX(), lever.mY2);
                }
            }
        }
        // (AE, saving them, the Brewery's path 3: the Slogs of the floor, each stretch of them got with the flying Slig's
        // grenades (FlierBombTask::SetSlogBurst, Domain::SlogTargets): the Mudokons dropped from the pens are led over that
        // floor (PenDrops). Zulag 8: "take him back along your path, killing the Sloggie and Slogs". Burst over them it was no
        // use: a flying Slig burst by the chant (FlyingSlig::BlowUp) makes no blast.)
        for (std::size_t i = 0; i < penSlogs.size(); i++)
        {
            // (over it, or a little to a side where a wall is too near for the flying Slig's side)
            const s32 by = penSlogs[i].second - 25;
            s32 bx = penSlogs[i].first;
            std::map<s32, s32> set = opens;
            bool near = false;
            for (const s32 off : {0, -20, 20, -40, 40})
            {
                std::vector<std::pair<s32, s32>> corners;
                if (!near && FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, penSlogs[i].first + off, by, &shut, corners, &world))
                {
                    near = true;
                    bx = penSlogs[i].first + off;
                    set.clear();
                }
            }
            for (const s32 off : {0, -20, 20, -40, 40})
            {
                std::map<s32, s32> tried = opens;
                if (!near && FlierOpensWayTo(nav.Input(), world, spawner.mHalf, fromX, fromY, {{penSlogs[i].first + off, by}}, tried))
                {
                    near = true;
                    bx = penSlogs[i].first + off;
                    set = tried;
                }
            }
            if (!near)
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(wayIn)};
            for (const auto& [sw, value] : set)
            {
                pre.push_back({Key::Switch(sw), value});
            }
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            std::vector<Goap::Fact> effects{{Key::PenSlogs(static_cast<s32>(i)), 1}};
            effects.insert(effects.end(), flierGone.begin(), flierGone.end());
            DomainStep slogBurst;
            slogBurst.mKind = StepKind::eFlierPull;
            slogBurst.mEntity = spawner.mId;
            slogBurst.mOther = 0;
            slogBurst.mEdge = spot;
            slogBurst.mGroup = {static_cast<u32>(bx), static_cast<u32>(penSlogs[i].second)};
            add("Have the flying Slig of FlierSpawner#" + std::to_string(spawner.mId) + " throw at the Slogs at " + std::to_string(bx) + "," + std::to_string(penSlogs[i].second), pre, effects, 700, slogBurst);
        }
        // (AE, saving them, the Barracks: a security orb on the screen of a bird portal, flown under and burst by. The
        // blast takes the orb with it (SecurityOrb::VTakeDamage dies of any), and the chant at that portal is not
        // zapped then. The Bombing Range, path 14: #4005/#4009/#6002/#6003 at portal #5002 of 1212,1500 under orb
        // #5001 of 1275,1360, "can't be had from here" for want of it. "Pull the lever to drop the Mudokons and
        // release another flying Slig. Blow him and yourself up.")
        for (const Entity& orb : world.mEntities)
        {
            if (!nav.Input().mSaves || !nav.Input().mIsAe || !world.mBarracks || orb.mKind != EntityKind::eSecurityOrb || orb.mGone || orb.mHalf != spawner.mHalf ||
                std::abs(orb.mX1 - fromX) + std::abs(orb.mY1 - fromY) > 2 * kFlierReach || static_cast<s32>(World::HazardSwitch(orb.mId)) == orbGone)
            {
                continue;
            }
            bool portal = false;
            for (const Entity& p : world.mEntities)
            {
                portal = portal || (p.mKind == EntityKind::eBirdPortal && !p.mGone && p.mRescuePortal && p.mHalf == orb.mHalf && nav.CameraOf(p.CentreX(), p.mY2 - 5) == nav.CameraOf(orb.mX1, orb.mY1));
            }
            std::vector<std::pair<s32, s32>> corners;
            if (!portal || !FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, orb.mX1, orb.mY1 + 30, &shut, corners, &world))
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(wayIn)};
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            if (orbGone != 0)
            {
                pre.push_back({Key::Switch(orbGone), 1});
            }
            DomainStep burst;
            burst.mKind = StepKind::eFlierPull;
            burst.mEntity = spawner.mId;
            burst.mOther = orb.mId;
            burst.mEdge = spot;
            std::vector<Goap::Fact> effects{{Key::Switch(World::HazardSwitch(orb.mId)), 1}};
            effects.insert(effects.end(), flierGone.begin(), flierGone.end());
            add("Burst the flying Slig of FlierSpawner#" + std::to_string(spawner.mId) + " by SecurityOrb#" + std::to_string(orb.mId), pre, effects, 700, burst);
        }
        // A Slig lock it can fly into the box of: it says the code back as one that walks does. (The Barracks'
        // Slig bunks: "possess the flying Slig... Talk to the Slig Lock".)
        for (const Entity& lock : world.mEntities)
        {
            if (lock.mKind != EntityKind::eSligLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0 || world.mLockCodes.count(lock.mId) == 0 || lock.mHalf != spawner.mHalf ||
                std::abs(lock.CentreX() - fromX) + std::abs((lock.mY1 + lock.mY2) / 2 - fromY) > kFlierReach)
            {
                continue;
            }
            std::vector<std::pair<s32, s32>> corners;
            if (!FlierWay(nav.Input(), spawner.mHalf, fromX, fromY, lock.CentreX(), (lock.mY1 + lock.mY2) / 2, &shut, corners, &world))
            {
                continue;
            }
            DomainStep speak;
            speak.mKind = StepKind::eFlierLock;
            speak.mEntity = spawner.mId;
            speak.mOther = lock.mId;
            speak.mEdge = spot;
            // (with the spawner turned on, as for a lever: the Barracks' Slig Bunks, the flying Slig lost and its
            // spawner off again, "have Abe climb up here and pull the lever")
            std::vector<Goap::Fact> pre{regionFact(spot)};
            if (wantsOn)
            {
                pre.push_back({Key::Switch(spawner.mSwitch), 1});
            }
            add("Open SligLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with the flying Slig of FlierSpawner#" + std::to_string(spawner.mId), pre, {{Key::Switch(lock.mSwitch), 1}}, 900, speak);
        }
    }
    if (mSaves && nav.Input().mIsAe && world.mBarracks && nav.Input().mPath == 14)
    {
        SecretFlierPulls();
    }
}

void Domain::Builder::SecretFlierPulls()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    for (const Entity& flier : world.mEntities)
    {
        // (its hazard switch is no help: one not yet about has it on. Nor its being gone from the map: once taken over and
        // flown off its place it is, and the lever of 61 after the one of 70 was never planned, s20/runs/d11s2. One about
        // is where it is now.)
        // (the one he is in is World::mFlown, of no id: his, if on its screen)
        const FlierAt* live = nullptr;
        for (const FlierAt& f : world.mFliers)
        {
            live = f.mEntity == flier.mId ? &f : live;
        }
        const bool flown = world.mFlown.mLive && world.mFlown.mHalf == flier.mHalf &&
                           nav.CameraOf(world.mFlown.mX100 / 100, world.mFlown.mY100 / 100) == nav.CameraOf(flier.CentreX(), flier.mY2 - 5);
        if (flier.mKind != EntityKind::eFlier || (flier.mGone && !live && !flown) || world.mFleechKilled.count(flier.mId) != 0)
        {
            continue;
        }
        // (not one by a spawner, on its screen: Builder::Fliers sees to those)
        bool spawned = false;
        for (const Entity& e : world.mEntities)
        {
            spawned = spawned || (e.mKind == EntityKind::eFlierSpawner && e.mHalf == flier.mHalf && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(flier.CentreX(), flier.mY2 - 5));
        }
        const s32 fromX = live ? live->mX : flier.mGone && flown ? world.mFlown.mX100 / 100 : flier.CentreX();
        const s32 fromY = live ? live->mY : flier.mGone && flown ? world.mFlown.mY100 / 100 : (flier.mY1 + flier.mY2) / 2;
        const s32 spot = SecretFlierSpot(nav, flier);
        if (spawned || spot < 0)
        {
            continue;
        }
        // The levers: near, off, each with what the ones before it set
        std::map<s32, s32> set;
        std::vector<const Entity*> levers;
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mSwitch >= 256 || lever.mHalf != flier.mHalf || world.Switch(lever.mSwitch) != 0 ||
                std::abs(lever.CentreX() - fromX) + std::abs(lever.mY2 - fromY) > 2 * kFlierReach)
            {
                continue;
            }
            // (his own pulls of them are on floors behind the electric walls the second turns off: the plan sees to which)
            levers.push_back(&lever);
        }
        std::vector<const Entity*> done;
        for (bool more = true; more;)
        {
            more = false;
            for (const Entity* lever : levers)
            {
                if (std::find(done.begin(), done.end(), lever) != done.end())
                {
                    continue;
                }
                std::map<s32, s32> with;
                for (const Entity* before : done)
                {
                    with[before->mSwitch] = 1;
                }
                World w = world;
                for (const auto& [sw, value] : with)
                {
                    w.mSwitches[sw] = static_cast<s8>(value);
                }
                const std::vector<NavLine> shut = FartFlight::Gates(nav.Input(), flier.mHalf, &w);
                bool way = false;
                for (s32 side = 0; side < 2 && !way; side++)
                {
                    const FlierFlight::Shot pull = FlierLeverPull(nav.Input(), world, *lever, side == 1);
                    std::vector<std::pair<s32, s32>> corners;
                    way = FlierWay(nav.Input(), flier.mHalf, fromX, fromY, pull.mX, pull.mY, &shut, corners, &w);
                }
                if (!way)
                {
                    continue;
                }
                // (only the ones it can't do without)
                if (!with.empty())
                {
                    FlierOpensWay(nav.Input(), world, flier.mHalf, fromX, fromY, *lever, with);
                }
                std::vector<Goap::Fact> pre{regionFact(spot), {Key::Switch(lever->mSwitch), 0}};
                for (const auto& [sw, value] : with)
                {
                    pre.push_back({Key::Switch(sw), value});
                }
                DomainStep pull;
                pull.mKind = StepKind::eFlierPull;
                pull.mEntity = flier.mId;
                pull.mOther = lever->mId;
                pull.mEdge = spot;
                add("Have the flying Slig of FlierSpawner#" + std::to_string(flier.mId) + " pull Lever#" + std::to_string(lever->mId) + " sw" + std::to_string(lever->mSwitch) + " on (the map's flying Slig)", pre, {{Key::Switch(lever->mSwitch), 1}}, kSecretFlierCost, pull);
                done.push_back(lever);
                more = true;
            }
        }
    }
}

// A Brew machine, its farts flown to mines, Sligs and orbs
void Domain::Builder::BrewMachines()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A Brew machine: the fart he has after a Brew can be flown through the air to a mine or a Slig and set off
    // there (FartFlight), from where he drank it. Not with an orb on the machine's screen: it is flown by
    // chanting. And until a Slig the fart can get to is dead, nothing is crossed onto its floor near it.
    for (const Entity& brew : world.mEntities)
    {
        if (brew.mKind != EntityKind::eBrew || brew.mGone)
        {
            continue;
        }
        const s32 at = UseNode(nav, brew, nullptr);
        // (with an orb on the machine's screen, once that is gone: a fart got there by other means, say. Zulag 9's
        // sixth level, "fart while on the edge and move all the way right before it explodes, taking out the Chant
        // Protector ... Drink more brews and fly your farts up the shaft". Planned with it there, the farts at the
        // Sligs up the shaft were not known of until it was gone, and there was no way out.)
        std::vector<Goap::Fact> orbsGone;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mCamera == brew.mCamera)
            {
                orbsGone.push_back({Key::Switch(World::HazardSwitch(e.mId)), 1});
            }
        }
        if (at < 0)
        {
            continue;
        }
        const NavNode& stand = nav.Nodes()[at];
        const FartFlight::Point from{stand.mX, stand.mY - 28};
        // (an orb with a flying Slig under it is what the Brew is for: nothing else until that orb is gone. A
        // machine has only so many: Terminal 5's two went on two mines, and the Chant Protector stayed.)
        u32 orbFirst = 0;
        for (const Entity& flier : world.mEntities)
        {
            for (const Entity& orbOver : world.mEntities)
            {
                if (orbFirst == 0 && flier.mKind == EntityKind::eFlier && !flier.mGone && world.Switch(flier.mSwitch) == 0 && orbOver.mKind == EntityKind::eSecurityOrb && !orbOver.mGone && orbOver.mCamera == flier.mCamera)
                {
                    orbFirst = orbOver.mId;
                }
            }
        }
        for (const Entity& target : world.mEntities)
        {
            if (orbFirst != 0 && target.mId != orbFirst)
            {
                continue;
            }
            const bool mine = target.mKind == EntityKind::eMine;
            const bool slig = target.mKind == EntityKind::eSlig && world.mFleechKilled.count(target.mId) == 0;
            // (AE, saving them, in FeeCo: not at one with another Slig on its screen, as below)
            if (slig && (FeecoScreenMate(nav, world, mSaves, target) || FeecoMudokonsBy(nav, world, mSaves, target)))
            {
                continue;
            }
            // (or a security orb: gone, he can chant on its screen. Terminal 5: "Fart and possess it, and fly it up
            // top to blow up the Chant Protector on the screen above".)
            const bool orbTarget = target.mKind == EntityKind::eSecurityOrb;
            if ((!mine && !slig && !orbTarget) || target.mGone || (target.mHalf != stand.mHalf && !orbTarget))
            {
                continue;
            }
            // (an orb hangs: to just under it)
            const FartFlight::Point to{target.CentreX(), orbTarget ? target.mY2 + 14 : target.mY2 - 25};
            // (not where the blast, or the mine's own, would get him)
            if (std::abs(to.mX - stand.mX) < 150 && std::abs(to.mY - stand.mY) < 150)
            {
                continue;
            }
            // Round every gate and trap door if it can be, else through the ones that can be opened, with them
            // open first
            std::vector<FartFlight::Point> corners;
            s32 length = 0;
            std::vector<Goap::Fact> pre{regionFact(at), {Key::kBrew, 0}};
            pre.insert(pre.end(), orbsGone.begin(), orbsGone.end());
            std::vector<s32> which;
            const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), stand.mHalf, nullptr, &which);
            if (!FartFlight::Route(nav.Input(), stand.mHalf, from, to, kFartReach, corners, &length, &gates))
            {
                if (!FartFlight::Route(nav.Input(), stand.mHalf, from, to, kFartReach, corners, &length))
                {
                    continue;
                }
                bool can = true;
                for (std::size_t g = 0; g < gates.size(); g++)
                {
                    if (FartFlight::Through(from, corners, gates[g]))
                    {
                        const NavFeature& f = nav.Input().mFeatures[which[g]];
                        can = can && f.mSwitch > 1;
                        pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                    }
                }
                if (!can)
                {
                    continue;
                }
            }
            DomainStep bomb;
            bomb.mKind = StepKind::eFartBomb;
            bomb.mEntity = target.mId;
            bomb.mOther = brew.mId;
            const Goap::Fact done = mine ? Goap::Fact{Key::Switch(target.mSwitch), 1} : orbTarget ? Goap::Fact{Key::Switch(World::HazardSwitch(target.mId)), 1} : Goap::Fact{Key::Mud(target.mId), 2};
            if (slig)
            {
                for (Goap::Action& a : d.mActions)
                {
                    const DomainStep& s = d.mSteps[a.mTag];
                    s32 node = -1;
                    if (s.mKind == StepKind::eExit && s.mEdge >= 0)
                    {
                        node = nav.Exits()[s.mEdge].mNode;
                    }
                    else if (s.mKind == StepKind::eCross && s.mEdge >= 0)
                    {
                        node = nav.Edges()[s.mEdge].mTo;
                    }
                    // (onto its floor, not along it: Zulag 9's sixth level, "When the Slig passes you, sneak right to
                    // the shadow beside the SoulStorm Brew Machine")
                    const bool along = s.mKind == StepKind::eCross && s.mEdge >= 0 && node >= 0 && std::abs(nav.Nodes()[nav.Edges()[s.mEdge].mFrom].mY - nav.Nodes()[node].mY) <= 10;
                    if (node >= 0 && !along && nav.Nodes()[node].mHalf == target.mHalf && std::abs(nav.Nodes()[node].mY - target.mY2) <= 30 &&
                        std::abs(nav.Nodes()[node].mX - target.CentreX()) <= kFartSligZone)
                    {
                        a.mPre.push_back(done);
                        mFartFirst.push_back({static_cast<std::size_t>(&a - d.mActions.data()), done});
                    }
                }
            }
            // (a mine's blast at it sets off the other mines it reaches too: the fart's own blast, 60 to each side.
            // A mine's going off sets off no other, Mine::VTakeDamage. FeeCo's Terminal 2: the four by its door at
            // 1275..1350,440, "blow up the mines preventing you from reaching the door" with one Brew, were planned
            // a Brew each, and the machine's three were not enough.)
            std::vector<Goap::Fact> gives{done};
            for (const Entity& other : mine ? world.mEntities : NoneOf<Entity>())
            {
                if (other.mKind == EntityKind::eMine && !other.mGone && other.mId != target.mId && other.mHalf == target.mHalf && other.mSwitch > 1 && std::abs(other.mY2 - target.mY2) <= 20 &&
                    std::abs(other.CentreX() - target.CentreX()) <= FartFlight::kBlastX)
                {
                    gives.push_back({Key::Switch(other.mSwitch), 1});
                }
            }
            // (it drinks there: one of the machine's Brews)
            for (s32 k = 0; k < std::min(brew.mState, 8); k++)
            {
                std::vector<Goap::Fact> preK = pre;
                preK.push_back({Key::BrewsUsed(brew.mId), k});
                std::vector<Goap::Fact> givesK = gives;
                givesK.push_back({Key::BrewsUsed(brew.mId), k + 1});
                add("Fly a fart from " + std::string(EntityKindName(brew.mKind)) + "#" + std::to_string(brew.mId) + " to " + EntityKindName(target.mKind) + "#" + std::to_string(target.mId), preK, givesK, 400 + length / 3, bomb);
            }
        }
    }
    // And at a security orb with the Brew in him, from wherever a fart gets to it: the machine may be where none
    // does. (The brewery's first hub: "drink a Brew, then go back down to the bottom ... Fart and possess it, then
    // blow up the Chant Protector on the screen with the Glukkon". The machine is at the top of the lift's
    // shaft, which the lift he rode up fills.) Not from the orb's own screen, nor any other orb's: it is flown
    // by chanting.
    {
        bool machines = false;
        for (const Entity& brew : world.mEntities)
        {
            machines = machines || (brew.mKind == EntityKind::eBrew && !brew.mGone);
        }
        // (or the Brew in him now, the machine's last: Zulag 12, the one drunk for the Slig by the last wheel)
        machines = machines || world.mBrew;
        const std::size_t before = d.mActions.size();
        std::set<u32> zoned;
        // (and at a Slig the same way: Zulag 12, "drink one last brew, but save your fart for later ... Go right
        // along the bottom and stop on the first empty screen. Now, fart and possess it, fly it right under the
        // tunnel and blow up the Slig", the one by the wheel at 1750,860, out of a fart's reach from the machine)
        for (const Entity& orb : world.mEntities)
        {
            const bool isSlig = orb.mKind == EntityKind::eSlig && orb.mSwitch <= 1 && orb.mState != 1;
            if (!machines || (orb.mKind != EntityKind::eSecurityOrb && !isSlig) || orb.mGone)
            {
                continue;
            }
            // (AE, saving them, in FeeCo: not at one with another Slig on its screen. The lobby's Secret 26: from 1812,460 at
            // the Slig of 1562..1712,460, 31 starts measured, none lived: the fart's noise turns one that faces away, and
            // the other shoots)
            if (isSlig && (FeecoScreenMate(nav, world, mSaves, orb) || FeecoMudokonsBy(nav, world, mSaves, orb)))
            {
                continue;
            }
            const FartFlight::Point to{orb.CentreX(), isSlig ? orb.mY2 - 25 : orb.mY2 + 14};
            std::set<s32> regions;
            for (std::size_t ai = 0; ai < before; ai++)
            {
                const DomainStep s2 = d.mSteps[d.mActions[ai].mTag];
                if (s2.mKind != StepKind::eCross || s2.mEdge < 0)
                {
                    continue;
                }
                s32 node = nav.Edges()[s2.mEdge].mTo;
                // (at a Slig: from the place of that region nearest it on its floor, no nearer than its blast: a fart
                // only lasts so long. Zulag 12: from 812,980 the one by the last wheel at 1800 was not got.)
                // (and at an orb from the place of that region nearest it that is not on an orb's screen, where the
                // chant that flies the fart is zapped: Zulag 12's fart for the orb at 4005 from 1262,480 was lost)
                if (regions.count(d.mRegions[node]) == 0)
                {
                    s32 nearest = -1;
                    for (s32 m = 0; m < static_cast<s32>(nav.Nodes().size()); m++)
                    {
                        const NavNode& c = nav.Nodes()[m];
                        if (d.mRegions[m] != d.mRegions[node] || c.mHazard || c.mLow || c.mLiftStop >= 0 || c.mHalf != orb.mHalf || (isSlig && std::abs(c.mY - orb.mY2) > 30) || std::abs(c.mX - to.mX) < 180)
                        {
                            continue;
                        }
                        bool onOrbScreen = false;
                        for (const Entity& e : world.mEntities)
                        {
                            onOrbScreen = onOrbScreen || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), (e.mY1 + e.mY2) / 2) == nav.CameraOf(c.mX, c.mY - 20));
                        }
                        if (onOrbScreen)
                        {
                            continue;
                        }
                        if (nearest < 0 || std::abs(c.mX - to.mX) < std::abs(nav.Nodes()[nearest].mX - to.mX))
                        {
                            nearest = m;
                        }
                    }
                    if (nearest >= 0 && (isSlig || std::abs(nav.Nodes()[nearest].mX - to.mX) + std::abs(nav.Nodes()[nearest].mY - to.mY) < std::abs(nav.Nodes()[node].mX - to.mX) + std::abs(nav.Nodes()[node].mY - to.mY)))
                    {
                        node = nearest;
                    }
                }
                const NavNode& n = nav.Nodes()[node];
                if (n.mHazard || n.mLow || n.mLiftStop >= 0 || regions.count(d.mRegions[node]) != 0 || (std::abs(to.mX - n.mX) < 150 && std::abs(to.mY - n.mY) < 150))
                {
                    continue;
                }
                bool watched = false;
                for (const Entity& e : world.mEntities)
                {
                    watched = watched || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), (e.mY1 + e.mY2) / 2) == nav.CameraOf(n.mX, n.mY - 20));
                }
                std::vector<FartFlight::Point> corners;
                s32 length = 0;
                // (round every gate if it can be, else through the ones a switch opens, with them open first: "Pull
                // the lever on the upper ledge again to drop the barrier. Fart and possess it")
                std::vector<Goap::Fact> pre{regionFact(node), {Key::kBrew, 1}};
                std::vector<s32> which;
                const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), n.mHalf, nullptr, &which);
                const FartFlight::Point from{n.mX, n.mY - 28};
                // (nor in the sweep of a motion detector's beam: the fart and the chant for it are not keeping still,
                // and a Greeter that a beam sees him in comes and zaps him. Zulag 12: "go left very carefully past
                // the Greeter's motion sensors. Climb up to the SoulStorm Brew Machine, drink one, fart and possess
                // it", not from by the Greeter's beams at 1637,480.)
                // (and the Greeters' floors near where the map has them: their beams are not seen from off their
                // screen. Zulag 12's at 1637 and 1712 on the floor at 480.)
                for (const Entity& e : world.mEntities)
                {
                    watched = watched || (e.mKind == EntityKind::eGreeter && e.mHalf == n.mHalf && std::abs(e.mY2 - n.mY) <= 30 && std::abs(e.CentreX() - n.mX) <= 250);
                }
                for (const BeamAt& b : world.mBeams)
                {
                    const s32 margin = b.mDrift256 != 0 ? 100 : 60;
                    watched = watched || (b.mHalf == n.mHalf && n.mY >= b.mY1 - 10 && n.mY <= b.mY2 + 60 && n.mX >= b.mMinX - margin && n.mX <= b.mMaxX + margin);
                }
                // (AE, saving them, in FeeCo: nor on the floor of an awake Slig with another on its screen, as Secret 26's
                // lobby: from 1862,360 at the orb of 2166, the Slig of 1587..1712,360 turned to him in the fart's 30 frames
                // and shot, four times in four)
                for (const Entity& e : world.mEntities)
                {
                    watched = watched || (e.mKind == EntityKind::eSlig && e.mHalf == n.mHalf && std::abs(e.mY2 - n.mY) <= 10 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(n.mX, n.mY - 5) && FeecoScreenMate(nav, world, mSaves, e));
                }
                if (watched)
                {
                    continue;
                }
                if (!FartFlight::Route(nav.Input(), n.mHalf, from, to, kFartReach / 2, corners, &length, &gates))
                {
                    if (!FartFlight::Route(nav.Input(), n.mHalf, from, to, kFartReach / 2, corners, &length))
                    {
                        continue;
                    }
                    bool can = true;
                    for (std::size_t g = 0; g < gates.size(); g++)
                    {
                        if (FartFlight::Through(from, corners, gates[g]))
                        {
                            const NavFeature& f = nav.Input().mFeatures[which[g]];
                            can = can && f.mSwitch > 1;
                            pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
                        }
                    }
                    if (!can)
                    {
                        continue;
                    }
                }
                // (one place a region, but not one whose way needs a gate opened while another of that region may
                // not: Zulag 12's first place of the region by the wheel, at 662,980, has its fart through the
                // tunnel's door)
                if (pre.size() <= 2)
                {
                    regions.insert(d.mRegions[node]);
                }
                DomainStep bomb;
                bomb.mKind = StepKind::eFartBomb;
                bomb.mEntity = orb.mId;
                bomb.mEdge = node;
                if (isSlig)
                {
                    if (n.mHalf != orb.mHalf)
                    {
                        continue;
                    }
                    // (flown from there, not left under it: FartBombTask::kFlyFrom)
                    bomb.mOther = 0xFFFFFFFFu;
                    // (not from a stand in the open on the floor it walks, on its screen: the flight takes some 330 frames. The
                    // Brewery's path 17, from 1337,980 to the Slig of 1412..1562: shot at 1287,980 on the way there.)
                    if (!(nav.Input().mSaves && FartStandInItsSight(n, orb.mY2, nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(orb.CentreX(), orb.mY2 - 5))))
                    {
                        add("Fly a fart from " + std::to_string(n.mX) + "," + std::to_string(n.mY) + " to Slig#" + std::to_string(orb.mId), pre, {{Key::Mud(orb.mId), 2}, {Key::kBrew, 0}}, 500 + length / 3, bomb);
                    }
                    // (and, as for one a fart from the machine gets, the ways onto its floor by it need it dead: the
                    // plan then drinks before it goes down, where the machine is out of reach)
                    if (zoned.insert(orb.mId).second)
                    {
                        for (std::size_t ai = 0; ai < before; ai++)
                        {
                            Goap::Action& a = d.mActions[ai];
                            const DomainStep& s3 = d.mSteps[a.mTag];
                            s32 into = -1;
                            if (s3.mKind == StepKind::eExit && s3.mEdge >= 0)
                            {
                                into = nav.Exits()[s3.mEdge].mNode;
                            }
                            else if (s3.mKind == StepKind::eCross && s3.mEdge >= 0)
                            {
                                into = nav.Edges()[s3.mEdge].mTo;
                            }
                            // (and what is used from there: Zulag 12's wheel at 1750,860 is turned from its floor,
                            // the Slig's, which is walked onto inside a region)
                            else if (s3.mKind == StepKind::eUse && s3.mEntity != 0)
                            {
                                const Entity* used = world.Find(s3.mEntity);
                                into = used ? UseNode(nav, *used, nullptr) : -1;
                            }
                            // (a thing used may be up a hoist from its floor: Zulag 12's wheel at 1750,860)
                            const s32 over = s3.mKind == StepKind::eUse ? 120 : 30;
                            // (onto its floor, not along it from where he is on it already: Zulag 9's sixth level, "When
                            // the Slig passes you, sneak right to the shadow beside the SoulStorm Brew Machine", the Brew
                            // for that fart there by the Slig's back)
                            const bool along = s3.mKind == StepKind::eCross && s3.mEdge >= 0 && into >= 0 && std::abs(nav.Nodes()[nav.Edges()[s3.mEdge].mFrom].mY - nav.Nodes()[into].mY) <= 10;
                            if (into >= 0 && !along && nav.Nodes()[into].mHalf == orb.mHalf && nav.Nodes()[into].mY <= orb.mY2 + 30 && nav.Nodes()[into].mY >= orb.mY2 - over &&
                                std::abs(nav.Nodes()[into].mX - orb.CentreX()) <= kFartSligZone)
                            {
                                a.mPre.push_back({Key::Mud(orb.mId), 2});
                                mFartFirst.push_back({ai, {Key::Mud(orb.mId), 2}});
                            }
                        }
                    }
                    continue;
                }
                add("Fly a fart from " + std::to_string(n.mX) + "," + std::to_string(n.mY) + " to SecurityOrb#" + std::to_string(orb.mId), pre, {{Key::Switch(World::HazardSwitch(orb.mId)), 1}, {Key::kBrew, 0}}, 500 + length / 3, bomb);
            }
        }
    }
}

} // namespace Bot
