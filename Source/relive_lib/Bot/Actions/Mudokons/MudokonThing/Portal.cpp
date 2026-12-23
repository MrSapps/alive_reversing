#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../Recruit.hpp"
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

// AE, saving them, the Brewery: the cells any edge at all, whatever shuts it, takes him to from where he is
static std::vector<char> Reached(const NavGraph& nav, s32 abeNode)
{
    std::vector<char> seen(nav.Nodes().size(), 0);
    if (abeNode < 0)
    {
        return seen;
    }
    std::vector<s32> todo{abeNode};
    seen[static_cast<std::size_t>(abeNode)] = 1;
    while (!todo.empty())
    {
        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(todo.back())];
        todo.pop_back();
        for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount; i++)
        {
            const s32 to = nav.Edges()[static_cast<std::size_t>(i)].mTo;
            if (!seen[static_cast<std::size_t>(to)])
            {
                seen[static_cast<std::size_t>(to)] = 1;
                todo.push_back(to);
            }
        }
    }
    return seen;
}

// Whether none of those is that cell
static bool OutOfReach(const NavGraph& nav, s32 abeNode, s32 node)
{
    return abeNode >= 0 && node >= 0 && !Reached(nav, abeNode)[static_cast<std::size_t>(node)];
}

// A fall that waits on a trap door's switch: through it once it is open
static bool TrapDrop(const NavGraph& nav, const NavEdge& e)
{
    s32 sw = 0;
    s32 value = 0;
    if (e.mKind != EdgeKind::eFall || !nav.Condition(e, &sw, &value) || sw <= 1)
    {
        return false;
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eTrapDoor && f.mSwitch == sw && value == (f.mStartClosed ? 1 : 0))
        {
            return true;
        }
    }
    return false;
}

// How far the portal is (dearer for a way round that goes off the far end of its floor, AO) and the nearest so far is
// kept.
void Domain::Builder::WorkOutHowFarThePortalIsAndKeepTheNearest(Rescuing& rescuing, const Entity& portal)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const bool& aoSaves = rescuing.mAoSaves;
    const Entity*& best = rescuing.mBest;
    s32& bestDist = rescuing.mBestDist;
    std::vector<s32>& bestAcross = rescuing.mBestAcross;
    std::vector<s32>& across = rescuing.mAcross;
    const bool& ownWay = rescuing.mOwnWay;

    s32 dist = std::abs(portal.CentreX() - entity.CentreX()) + std::abs(portal.mY2 - entity.mY2) * 4 + (across.empty() || ownWay ? 0 : 2000);
    // (AO, saving them: its way there goes well out of the straight line, off the far end of its floor and back: that way's
    // length, AoWayDetour. The Stock Yards' path 2: #10007, 225 from portal 8015, is led off the west end of its ledge past
    // #9006 (a mine under the east end) and was taken first for its 225; #9006 was then left for a second trip past a Slig
    // woken on the first.)
    if (aoSaves)
    {
        dist += AoWayDetour(nav, across, entity.CentreX(), portal.CentreX());
    }
    if (!best || dist < bestDist)
    {
        best = &portal;
        bestDist = dist;
        bestAcross = across;
    }
}

// In another region, or in its own joined by ways it has not: by a way it walks, with what shuts that way open (a way
// that goes as the switches are now, in the Brewery).
void Domain::Builder::WorkOutWhatEachEdgeCostsOnTheWayAcross(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const bool& aoSaves = rescuing.mAoSaves;
    const bool& ownWay = rescuing.mOwnWay;

    // (the Brewery: a way that goes as the switches are now before one that wants them changed. Zulag 9's shaft,
    // trap door 194 left open after #2011 was led down through it: #1005's way was still the one over it shut, and
    // nothing at hand shuts it, "can't be had from here" with the way down through it open, s22/brew/z9h86)
    const bool asNow = (mSaves && nav.Input().mIsAe && world.mBrewery) || ownWay;
    rescuing.mMudCost = [&nav, &world, asNow, aoSaves, this, &rescuing](const NavEdge& e)
    {
        if (!(e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift || IsAHoistDownOntoAnotherScreenItIsCalledOff(rescuing, e)))
        {
            return -1;
        }
        s32 sw = 0;
        s32 value = 0;
        return e.mCost + (asNow && nav.Condition(e, &sw, &value) && sw > 1 && (world.Switch(sw) ? 1 : 0) != value ? 1000 : 0) + (aoSaves && AoTimedTrapFall(nav, e) ? 5000 : 0) +
               (aoSaves && AoFollowerLandsOnBomb(nav, world, e) ? kLandOnBombCost : 0);
    };
}

// Each bird portal of a rescue on its floor: a blind one is walked to a stretch at a time; any other if it can walk
// there, by its own region or across; the nearest is kept.
void Domain::Builder::ConsiderEachBirdPortalOfARescue(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = rescuing.mNode;
    std::vector<bool>& walks = rescuing.mWalks;
    const Entity*& best = rescuing.mBest;
    std::vector<s32>& blindWay = rescuing.mBlindWay;
    const NavGraph::EdgeCost& mudCost = rescuing.mMudCost;

    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind != EntityKind::eBirdPortal || !portal.mRescuePortal || portal.mHalf != entity.mHalf)
        {
            continue;
        }
        if (entity.mBlind)
        {
            // It is walked there a stretch at a time, see RescueTask::LeadBlind
            std::vector<s32> way;
            if (!(portal.mInputs[1] > 1 && world.Switch(portal.mInputs[1])) && BlindWay(nav, world, node, portal, false, way, mSaves && nav.Input().mIsAe) && (!best || way.size() < blindWay.size()))
            {
                best = &portal;
                blindWay = way;
            }
            continue;
        }
        // Gone for good (the switch that does it is often the rescue it was put there for)
        if (portal.mInputs[1] > 1 && world.Switch(portal.mInputs[1]))
        {
            continue;
        }
        const s32 pnode = UseNode(nav, portal, nullptr);
        if (pnode < 0 || !walks[pnode])
        {
            continue;
        }
        // (in another region: by a way it walks, with what shuts that way open. Bonewerkz' first annex:
        // the trap door the levers shut is its bridge to the portal.)
        rescuing.mAcross = {};
        std::vector<s32>& across = rescuing.mAcross;
        // (AO, saving them: in one region too: the region is his, joined by ways it has not (a hoist up and along a ledge
        // over what shuts its floor), and its own way's switches were wanted only while something else split the region.
        // RuptureFarms' path 16, #7006 of 6685 to the portal of 5400 past the electric wall of 26 and UXB#6001: wanted with
        // the Slig of its floor alive, not once it was burst, and "the Mudokon keeps wandering off", aosa/s2. The way open
        // as things are before one that wants something changed.)
        rescuing.mOwnWay = mSaves && !nav.Input().mIsAe && d.mRegions[pnode] == d.mRegions[node];
        const bool& ownWay = rescuing.mOwnWay;
        if (d.mRegions[pnode] != d.mRegions[node] || ownWay)
        {
            WorkOutWhatEachEdgeCostsOnTheWayAcross(rescuing);
            if (!nav.FindPath(node, pnode, mudCost, across))
            {
                // (ownWay: no way of walks, falls and lifts alone (a hop over something on its floor): as before)
                if (!ownWay)
                {
                    continue;
                }
                across.clear();
            }
        }
        WorkOutHowFarThePortalIsAndKeepTheNearest(rescuing, portal);
    }
}

// The nearest bird portal of a rescue on its floor that it can be led to (a blind one is walked a stretch at a time),
// with the way there.
void Domain::Builder::FindThePortalItIsLedTo(Rescuing& rescuing)
{
    rescuing.mBest = nullptr;
    rescuing.mBestDist = 0;
    rescuing.mBestAcross = {};
    rescuing.mBlindWay = {};
    ConsiderEachBirdPortalOfARescue(rescuing);
}

// What the rescue makes true: it saved, or killed where it is led (AE, killing them), and its switch on.
void Domain::Builder::WorkOutWhatTheRescueGives(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;

    // (AE, killing them: led as for a rescue, it is killed where it is had (RescueTask hands it to a KillTask once it follows):
    // dead, not saved. Not one whose rescue sets a switch: that one is saved, the way on can need it.)
    const bool killedLed = mKills && mSaves && nav.Input().mIsAe && entity.mSwitch <= 1;
    rescuing.mEffects = std::vector<Goap::Fact>{{Key::Mud(entity.mId), killedLed ? 2 : 1}};
    std::vector<Goap::Fact>& effects = rescuing.mEffects;
    if (entity.mSwitch > 1)
    {
        effects.push_back({Key::Switch(entity.mSwitch), 1});
    }
}

// AE, saving them: on a ledge he has no way up onto, told from under it, where a fall off it lands on its screen.
void Domain::Builder::WorkOutWhereItIsToldFromOnALedgeInTheBarracksOrBrewery(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;

    // (AE, saving them, the Barracks: on a ledge he has no way up onto, told from under it, where a fall off it lands on its
    // screen, and it comes down to him as it follows (RescueTask, RecruitTask::SetRemote). Block 1's lone #4018 on the
    // ledge of 1237..1262,340: "go back one screen to the right, and from safety tell the lone Mudokon there to Follow me".)
    // (and the Brewery: Zulag 9's second executive office, #10008 and #10014 on the ledge of 1549..1699,1400 over the floor
    // of 1500, its way down the trap door of 191 that one of them opens with Lever#10012: "Have Abe go right, get the
    // Mudokons down to the floor, then lead them left and chant them free")
    rescuing.mAskFrom = node;
    s32& askFrom = rescuing.mAskFrom;
    if (mSaves && nav.Input().mIsAe && (world.mBarracks || world.mBrewery) && !entity.mBlind)
    {
        const s32 region = d.mRegions[node];
        bool wayIn = false;
        for (const NavEdge& e : nav.Edges())
        {
            wayIn = wayIn || (d.mRegions[e.mTo] == region && d.mRegions[e.mFrom] != region);
        }
        wayIn = wayIn && !(world.mBrewery && NoWayOnto(nav, node));
        // (the Brewery: nor where the ways in are all from cells he can't get to himself whatever is shut, and a trap door
        // drops it to him: asked from under it, on any screen, once the trap door is open (a flying Slig pulls its lever).
        // Zulag 2's pair over the trap door of 7 at 1812,980, Zulag 8's four over theirs at 620, "can't be had from here".)
        const bool trapOnly = wayIn && world.mBrewery && nav.Input().mZulag2 && OutOfReach(nav, mAbeNode, node);
        wayIn = wayIn && !trapOnly;
        if (!wayIn)
        {
            const s32 cam = nav.CameraOf(nav.Nodes()[node].mX, nav.Nodes()[node].mY - 5);
            const s32 scale = nav.Nodes()[node].mHalf ? 2 : 1;
            s32 bestFall = -1;
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& to = nav.Nodes()[e.mTo];
                const s32 drop = (to.mY - nav.Nodes()[e.mFrom].mY) * scale;
                if (e.mKind == EdgeKind::eFall && d.mRegions[e.mFrom] == region && d.mRegions[e.mTo] != region && drop > 0 && drop <= 200 && !to.mHazard &&
                    (trapOnly ? TrapDrop(nav, e) : nav.CameraOf(to.mX, to.mY - 5) == cam) && (bestFall < 0 || std::abs(to.mX - best->CentreX()) < std::abs(nav.Nodes()[bestFall].mX - best->CentreX())))
                {
                    bestFall = e.mTo;
                }
            }
            if (bestFall >= 0)
            {
                askFrom = bestFall;
            }
        }
    }
}

} // namespace Bot
