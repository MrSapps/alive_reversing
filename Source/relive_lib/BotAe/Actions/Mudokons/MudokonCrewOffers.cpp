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

// AE, saving them, the Brewery: blind Mudokons whose way to their portal goes down over floors of Slogs, with slam doors
// across them that pen the Slogs: each led as far as the lift down to the first of those floors and left there
// (Key::LedDown, RescueTask::LeadTo), then all of them together down over the Slogs' floors (BlindEscortTask). The way
// down drops off ledges no way leads back up to: led one at a time, the Slogs were penned on the wrong side of their
// doors for the next. Their rescues as planned before wanted every door open with every Slog at a bone, which Abe's own
// way down undoes for good. Zulag 7, path 6: "Slog floors: blind ones to the right edge of the lift, Abe on the left edge,
// All o' ya, Follow me, throw a bone down ... pull the ring as the Slog goes for the 2nd bone", s22/brew/z7b2.
void Domain::Builder::BlindSlogEscorts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe || !world.mBrewery)
    {
        return;
    }
    const auto onSlogFloor = [&nav, &world](s32 n)
    {
        const NavNode& node = nav.Nodes()[n];
        for (const Entity& slog : world.mEntities)
        {
            if (slog.mKind == EntityKind::eSlog && !slog.mGone && slog.mHalf == node.mHalf && slog.mInputs[3] > slog.mInputs[2] && std::abs(slog.mInputs[4] - node.mY) <= 5 && node.mX >= slog.mInputs[2] && node.mX <= slog.mInputs[3])
            {
                return true;
            }
        }
        for (const World::SlogFloor& f : world.mSlogFloors)
        {
            if (f.mHalf == node.mHalf && std::abs(f.mFloorY - node.mY) <= 5 && node.mX >= f.mX1 && node.mX <= f.mX2)
            {
                return true;
            }
        }
        return false;
    };
    struct Group final
    {
        std::vector<u32> mMuds;
        s32 mCost = 0;
    };
    std::map<std::pair<u32, s32>, Group> groups;
    std::set<u32> escorted;
    const std::size_t count = d.mActions.size();
    for (std::size_t i = 0; i < count; i++)
    {
        const Goap::Action rescue = d.mActions[i];
        const DomainStep st = d.mSteps[rescue.mTag];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        const Entity* portal = mud ? world.Find(st.mOther) : nullptr;
        if (!mud || !mud->mBlind || mud->mGone || !portal || escorted.count(mud->mId) != 0)
        {
            continue;
        }
        // (from where it is now, as MudokonThing has it)
        const s32 node = UseNode(nav, *mud, nullptr);
        std::vector<s32> way;
        if (node < 0 || !BlindWay(nav, world, node, *portal, false, way, true))
        {
            continue;
        }
        std::size_t k = 0;
        while (k < way.size() && !onSlogFloor(nav.Edges()[way[k]].mTo))
        {
            k++;
        }
        if (k == way.size())
        {
            continue;
        }
        // (gathered on the floor it gets onto the lift down to it from, not on the lift, which goes off with him: back over
        // the cells of lifts on its way, and a cell short of an end it drops off. Zulag 7: it fell from 1362,460 onto the lift
        // at 1387,620, gathered there it went back up with him; 1337,460.)
        std::size_t cut = k;
        while (cut > 0 && nav.Nodes()[nav.Edges()[way[cut]].mFrom].mLiftStop >= 0)
        {
            cut--;
        }
        if (cut > 0 && nav.Edges()[way[cut]].mKind == EdgeKind::eFall && nav.Edges()[way[cut - 1]].mKind == EdgeKind::eWalk && nav.Nodes()[nav.Edges()[way[cut - 1]].mFrom].mLiftStop < 0)
        {
            cut--;
        }
        const s32 stage = nav.Edges()[way[cut]].mFrom;
        if (d.mRegions[stage] < 0)
        {
            continue;
        }
        // Its lead there: the rescue's wants, less what only the way on from there wants
        std::vector<Goap::Fact> later;
        for (std::size_t j = cut; j < way.size(); j++)
        {
            s32 sw = 0;
            s32 value = 0;
            if (nav.Condition(nav.Edges()[way[j]], &sw, &value))
            {
                later.push_back({Key::Switch(sw), value});
            }
        }
        std::vector<Goap::Fact> before;
        for (std::size_t j = 0; j < cut; j++)
        {
            s32 sw = 0;
            s32 value = 0;
            if (nav.Condition(nav.Edges()[way[j]], &sw, &value))
            {
                before.push_back({Key::Switch(sw), value});
            }
        }
        std::vector<Goap::Fact> leadPre;
        bool lifted = false;
        for (std::size_t j = 0; j < cut; j++)
        {
            lifted = lifted || nav.Edges()[way[j]].mKind == EdgeKind::eLift;
        }
        for (std::size_t p = 0; p < rescue.mPre.size(); p++)
        {
            const Goap::Fact& f = rescue.mPre[p];
            if (p == 0)
            {
                // (from where it gets onto its first lift, as its rescue has it, else from the stage)
                leadPre.push_back(lifted ? f : regionFact(stage));
                continue;
            }
            if (std::find(later.begin(), later.end(), f) != later.end() && std::find(before.begin(), before.end(), f) == before.end())
            {
                continue;
            }
            leadPre.push_back(f);
        }
        leadPre.push_back({Key::LedDown(mud->mId), 0});
        // (there already: led there)
        const NavNode& at = nav.Nodes()[node];
        const NavNode& stageAt = nav.Nodes()[stage];
        // (it stops some way short of where wait is said for: a cell either side on that floor does)
        if (node == stage || (at.mLine == stageAt.mLine && std::abs(at.mX - stageAt.mX) <= NavGraph::GridStep(at.mHalf)))
        {
            d.mStart.Set(Key::LedDown(mud->mId), 1);
        }
        DomainStep lead;
        lead.mKind = StepKind::eLeadOff;
        lead.mEntity = mud->mId;
        lead.mOther = portal->mId;
        // (a cell, as -(cell + 1): to there only, RescueTask::LeadTo)
        lead.mEdge = -(stage + 1);
        add("Lead Mudokon#" + std::to_string(mud->mId) + " to the lift at " + std::to_string(stageAt.mX) + "," + std::to_string(stageAt.mY) + " down to the Slogs' floors", leadPre, {{Key::LedDown(mud->mId), 1}}, rescue.mCost, lead);
        Group& g = groups[{portal->mId, stage}];
        g.mMuds.push_back(mud->mId);
        g.mCost += rescue.mCost;
        escorted.insert(mud->mId);
    }
    if (escorted.empty())
    {
        return;
    }
    // (their rescues alone, with every door open and every Slog at a bone at once, are not to be had)
    for (std::size_t i = 0; i < d.mActions.size();)
    {
        const DomainStep& st = d.mSteps[d.mActions[i].mTag];
        if (st.mKind == StepKind::eRescue && escorted.count(st.mEntity) != 0)
        {
            d.mActions.erase(d.mActions.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        i++;
    }
    for (const auto& [key, g] : groups)
    {
        std::vector<Goap::Fact> pre{regionFact(key.second)};
        std::vector<Goap::Fact> gives;
        std::string names;
        for (const u32 id : g.mMuds)
        {
            pre.push_back({Key::LedDown(id), 1});
            pre.push_back({Key::Mud(id), 0});
            gives.push_back({Key::Mud(id), 1});
            names += " #" + std::to_string(id);
        }
        DomainStep escort;
        escort.mKind = StepKind::eBlindEscort;
        escort.mEntity = key.first;
        escort.mEdge = key.second;
        escort.mGroup = g.mMuds;
        const NavNode& stageAt = nav.Nodes()[key.second];
        add("Lead the blind Mudokons" + names + " from the lift at " + std::to_string(stageAt.mX) + "," + std::to_string(stageAt.mY) + " down over the Slogs' floors to BirdPortal#" + std::to_string(key.first), pre, gives, g.mCost, escort);
    }
}

// AE, saving them, the Brewery's path 9 (Zulag 11): sick Mudokons in pairs on the floors beside a lift that no one calls,
// the lift their only way down to the floor the way on to their portal leaves from (off its edge, no way back up). A
// rescue of one pair takes the lift down there with him for good: "can't be had" for the rest, 2 of 6 saved every run.
// The guide's way: each pair above, cured with a ring, is ridden down the lift with him and left by the edge with a
// wait, and he rides back up for the next ring (Key::LedDown, SickGatherTask); then all of them, the bottom pair cured,
// are led on together (eSickGroup, SickGroupTask). Their rescues one at a time are left as the dearest way.
void Domain::Builder::SickGathers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe || !world.mBrewery || nav.Input().mPath != 9)
    {
        return;
    }
    struct Sick final
    {
        std::size_t mAction = 0;
        u32 mMud = 0;
        u32 mPortal = 0;
        s32 mNode = -1;
    };
    std::vector<Sick> sick;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        const DomainStep& st = d.mSteps[d.mActions[i].mTag];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        if (!mud || !mud->mSick || mud->mBlind || mud->mGone || mud->mRingGiver || d.mStart.Has({Key::Mud(mud->mId), 1}))
        {
            continue;
        }
        const s32 x = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 y = mud->mLive ? mud->mLiveY : mud->mY2;
        const s32 node = nav.NodeAt(x, y, mud->mHalf, 30);
        if (node < 0 || d.mRegions[node] < 0)
        {
            continue;
        }
        sick.push_back({i, mud->mId, st.mOther, node});
    }
    if (sick.size() < 3)
    {
        return;
    }
    // The lift by them: its bottom stop is the floor the way on leaves from, its top the one he comes back up to (not the floor
    // of the lowest of them: on the way on from there, after a death, the ones led off its edge are lower, and the group was
    // planned no more: seed 1, the plain rescue of #5000 from 1262,1440 left two behind)
    s32 liftLow = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        bool by = false;
        for (const Sick& s : sick)
        {
            by = by || (c.mHalf == nav.Nodes()[s.mNode].mHalf && std::abs(c.mX - nav.Nodes()[s.mNode].mX) <= 200 && std::abs(c.mY - nav.Nodes()[s.mNode].mY) <= 10);
        }
        if (c.mLiftStop >= 0 && by && (liftLow < 0 || c.mY > nav.Nodes()[liftLow].mY))
        {
            liftLow = static_cast<s32>(n);
        }
    }
    if (liftLow < 0)
    {
        return;
    }
    const NavNode& lowLift = nav.Nodes()[liftLow];
    const NavFeature& lowStop = nav.Input().mFeatures[lowLift.mLiftStop];
    s32 top = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mLiftStop >= 0 && NavGraph::SameShaft(nav.Input().mFeatures[c.mLiftStop], lowStop) && std::abs(c.mX - lowLift.mX) <= 10 && (top < 0 || c.mY < nav.Nodes()[top].mY))
        {
            top = static_cast<s32>(n);
        }
    }
    // Where the ones brought down are left: the cell of the bottom stop's floor furthest from the lift, on the line beside it
    s32 beside = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mLiftStop < 0 && c.mHalf == lowLift.mHalf && std::abs(c.mY - lowLift.mY) <= 10 && std::abs(c.mX - lowLift.mX) <= 150 &&
            (beside < 0 || std::abs(c.mX - lowLift.mX) < std::abs(nav.Nodes()[beside].mX - lowLift.mX)))
        {
            beside = static_cast<s32>(n);
        }
    }
    if (beside < 0)
    {
        return;
    }
    const NavNode& lowAt = nav.Nodes()[beside];
    s32 stage = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mLine == lowAt.mLine && c.mLiftStop < 0 && !c.mHazard && (stage < 0 || std::abs(c.mX - lowLift.mX) > std::abs(nav.Nodes()[stage].mX - lowLift.mX)))
        {
            stage = static_cast<s32>(n);
        }
    }
    if (top < 0 || stage < 0 || top == liftLow || d.mRegions[top] < 0)
    {
        return;
    }
    const NavFeature& topStop = nav.Input().mFeatures[nav.Nodes()[top].mLiftStop];
    const bool liftUp = world.LiftAtStop(topStop.mX1, topStop.mX2, nav.Nodes()[top].mY, topStop.mA != 0);
    // The pairs above, by floor
    std::map<s32, std::vector<u32>> above;
    std::vector<u32> all;
    for (const Sick& s : sick)
    {
        all.push_back(s.mMud);
        const NavNode& at = nav.Nodes()[s.mNode];
        if (at.mHalf == lowAt.mHalf && at.mY < lowAt.mY - 10)
        {
            above[at.mY].push_back(s.mMud);
        }
    }
    // (none above any more: the group alone, all of them gathered down there)
    const NavNode& stageAt = nav.Nodes()[stage];
    for (const auto& [y, muds] : above)
    {
        std::vector<Goap::Fact> pre{regionFact(top), {Key::kHealing, 1}};
        std::vector<Goap::Fact> gives{{Key::kHealing, 0}};
        if (!liftUp)
        {
            pre.push_back({Key::LiftAt(nav.Nodes()[top].mLiftStop), 1});
        }
        std::string names;
        for (const u32 id : muds)
        {
            pre.push_back({Key::LedDown(id), 0});
            gives.push_back({Key::LedDown(id), 1});
            names += " #" + std::to_string(id);
        }
        DomainStep gather;
        gather.mKind = StepKind::eSickGather;
        gather.mEdge = stage;
        gather.mOther = static_cast<u32>(top);
        gather.mEntity = muds[0];
        gather.mGroup = muds;
        add("Bring the sick Mudokons" + names + " down the lift to " + std::to_string(stageAt.mX) + "," + std::to_string(stageAt.mY) + " and leave them there", pre, gives, 600, gather);
    }
    // All together from there: the rescue of one down there (a sick one, if any is left, so that it is cured with them)
    const Sick* lead = nullptr;
    for (const Sick& s : sick)
    {
        const std::vector<Goap::Fact>& wants = d.mActions[s.mAction].mPre;
        const NavNode& at = nav.Nodes()[s.mNode];
        if (at.mHalf == lowAt.mHalf && at.mY >= lowAt.mY - 10 && (!lead || std::find(wants.begin(), wants.end(), Goap::Fact{Key::kHealing, 1}) != wants.end()))
        {
            lead = &s;
        }
    }
    if (!lead)
    {
        return;
    }
    const Goap::Action rescue = d.mActions[lead->mAction];
    std::vector<Goap::Fact> pre = rescue.mPre;
    std::vector<Goap::Fact> gives = rescue.mEffects;
    std::string names;
    for (const u32 id : all)
    {
        names += " #" + std::to_string(id);
        if (id == lead->mMud)
        {
            continue;
        }
        pre.push_back({Key::Mud(id), 0});
        gives.push_back({Key::Mud(id), 1});
    }
    for (const auto& [y, muds] : above)
    {
        for (const u32 id : muds)
        {
            pre.push_back({Key::LedDown(id), 1});
        }
    }
    s32 cost = rescue.mCost;
    for (const Sick& s : sick)
    {
        d.mActions[s.mAction].mCost += 20000;
    }
    DomainStep group;
    group.mKind = StepKind::eSickGroup;
    group.mEntity = lead->mMud;
    group.mOther = lead->mPortal;
    group.mEdge = stage;
    group.mGroup = all;
    add("Lead the Mudokons" + names + " from " + std::to_string(stageAt.mX) + "," + std::to_string(stageAt.mY) + " to BirdPortal#" + std::to_string(lead->mPortal) + " together", pre, gives, cost, group);
}

// AE, saving them, FeeCo's path 5 (the Main Lobby, last time): the upper pair of the four blind Mudokons, #2006 and #2007 on
// the ledge of 2062..2112,620 (or the lift of 2125..2200 beside it). Their way to the portal at 880 is the lower pair's: off
// the right end of the floor of 1912..1962,720 into the shaft of the lift of 1975..2051 once it is up at 619. Off the ledge
// they walk onto that lift where it is down at 720 and on to that floor. Told to follow with the lift up, they fell past it
// to 980 and were lost; led as from where they stood ("from 2187 left to 1962,720"), they stopped on the lift. Measured
// (lo/ex3, ex6): Abe at 2037,720 on the lift, facing right, hello and follow me reach the ledge one nearest, which follows
// him down to 1912,720. The walkthrough: "Go to the lower pair of blind Mudokons ... then move all 4 onto the right lift".
// Each led down (Key::LedDown, BlindLedgeTask) and then saved as the lower pair are.
void Domain::Builder::FeecoBlindLedge()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe || !world.mFeeco || !nav.Input().mFeeco || nav.Input().mPath != 5)
    {
        return;
    }
    const s32 stage = nav.NodeAt(1912, 720, false, 10);
    const s32 call = nav.NodeAt(2037, 720, false, 10);
    if (stage < 0 || call < 0 || nav.Nodes()[call].mLiftStop < 0)
    {
        return;
    }
    std::vector<u32> muds;
    std::vector<u32> lower;
    std::string names;
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[a.mTag];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        if (!mud || mud->mKind != EntityKind::eMudokon || !mud->mBlind || mud->mGone)
        {
            continue;
        }
        const s32 x = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 y = mud->mLive ? mud->mLiveY : mud->mY2;
        if (!FeecoOnLedge(x, y))
        {
            // (the lower pair, on the floor they are called down to, or on the lift by it, saved first: with them there the
            // ones called down stopped on the lift at 2037,720 and would not come on, called again and again, lo/g2s1)
            if (std::abs(y - 720) <= 15 && x >= 1880 && x <= 2051 && std::find(lower.begin(), lower.end(), mud->mId) == lower.end())
            {
                lower.push_back(mud->mId);
            }
            continue;
        }
        a.mPre.push_back({Key::LedDown(mud->mId), 1});
        if (std::find(muds.begin(), muds.end(), mud->mId) == muds.end())
        {
            muds.push_back(mud->mId);
            names += " #" + std::to_string(mud->mId);
        }
    }
    if (muds.empty())
    {
        return;
    }
    // (all of them on one trip: one at a time, each was another trip round by the far way back up to the ledge, some 6000
    // frames, lo/g1s1)
    std::vector<Goap::Fact> pre{regionFact(stage)};
    std::vector<Goap::Fact> gives;
    for (const u32 id : lower)
    {
        pre.push_back({Key::Mud(id), 1});
    }
    for (const u32 id : muds)
    {
        pre.push_back({Key::Mud(id), 0});
        pre.push_back({Key::LedDown(id), 0});
        gives.push_back({Key::LedDown(id), 1});
    }
    DomainStep step;
    step.mKind = StepKind::eBlindLedge;
    step.mEntity = muds[0];
    step.mEdge = stage;
    step.mOther = static_cast<u32>(call);
    step.mGroup = muds;
    add("Call the blind Mudokons" + names + " down off the ledge at 620 to " + std::to_string(nav.Nodes()[stage].mX) + "," + std::to_string(nav.Nodes()[stage].mY), pre, gives, 300 + 100 * static_cast<s32>(muds.size()), step);
}

void Domain::Builder::TrapGathers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // (nor once the Slig of the floor on the way back from them was pulsed at in vain: with it about, every way there was given up
    // as Abe died on it, and the plan went on to fall onto its floor over and over)
    // (AO, saving them: a self-closing trap door on its way, that shuts again before it is led over the drop: it is led onto
    // the shut door and told to wait, and the lever pulled under it. RuptureFarms' return path 12, #1003 of 555,215 past the
    // trap door of 123 at 1564,214, its ledge on to the portal of 2628 a crawl: "lead him to that same trap door. Tell him to
    // wait then go right and drop down and flip the lever to drop him down")
    const bool ao = mSaves && !nav.Input().mIsAe;
    if (!mSaves || (!ao && (!nav.Input().mIsAe || !world.mBrewery || nav.Input().mPath != 5 || !world.mZapFailed.empty())))
    {
        return;
    }
    struct Group final
    {
        std::vector<u32> mMuds;
        std::vector<Goap::Fact> mPre;
        bool mHalf = false;
        s32 mFromX = 0;
    };
    // (by switch and by the region they are in)
    std::map<std::pair<s32, s32>, Group> groups;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[a.mTag];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        const Entity* portal = mud ? world.Find(st.mOther) : nullptr;
        if (!mud || !portal || mud->mKind != EntityKind::eMudokon || mud->mBlind || mud->mGone || a.mPre.empty() || a.mPre[0].mKey != Key::kRegion)
        {
            continue;
        }
        // (its way to its portal as MudokonThing has it: by walks, falls and lifts. Not one on the doors already: dropped
        // through them first, MudokonThing)
        const s32 home = UseNode(nav, *mud, nullptr);
        const s32 led = mud->mLive && (std::abs(mud->mLiveX - mud->CentreX()) > 40 || std::abs(mud->mLiveY - mud->mY2) > 20) ? nav.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 20) : -1;
        const s32 node = led >= 0 ? led : home;
        const s32 pnode = UseNode(nav, *portal, nullptr);
        std::vector<s32> way;
        const NavGraph::EdgeCost mudCost = [](const NavEdge& e)
        {
            return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
        };
        if (node < 0 || pnode < 0 || nav.Nodes()[node].mTrapDoor >= 0 || !nav.FindPath(node, pnode, mudCost, way))
        {
            continue;
        }
        for (const NavFeature& trap : nav.Input().mFeatures)
        {
            if (trap.mKind != FeatureKind::eTrapDoor || trap.mSwitch <= 1 || trap.mHalf != mud->mHalf || (ao && trap.mB <= 0))
            {
                continue;
            }
            // (a wall of the door's switch on the way, off the other way round from the door open; AO: the door itself, shut
            // to be led onto)
            const s32 open = trap.mStartClosed ? 1 : 0;
            s32 wall = ao ? 1 - open : open;
            for (const s32 ei : way)
            {
                s32 esw = 0;
                s32 value = 0;
                if (nav.BeamOf(nav.Edges()[ei]) >= 0 && nav.Condition(nav.Edges()[ei], &esw, &value) && esw == trap.mSwitch && value != open)
                {
                    wall = value;
                }
            }
            std::vector<Goap::Fact> lead;
            if (!Domain::TrapDropSplit(a.mPre, trap.mSwitch, open, wall, lead))
            {
                continue;
            }
            Group& g = groups[{trap.mSwitch, a.mPre[0].mValue}];
            g.mMuds.push_back(mud->mId);
            g.mHalf = mud->mHalf;
            g.mFromX = mud->mLive ? mud->mLiveX : mud->CentreX();
            for (const Goap::Fact& f : lead)
            {
                if (f.mKey != Key::Mud(mud->mId) && std::find(g.mPre.begin(), g.mPre.end(), f) == g.mPre.end())
                {
                    g.mPre.push_back(f);
                }
            }
            break;
        }
    }
    for (const auto& [key, g] : groups)
    {
        const s32 sw = key.first;
        // Where they are left: a cell on a door of that switch with the drop through it, the furthest from where they come
        // from ("the right edge of the trapdoors": the ones following stop behind him, on the doors too)
        s32 stage = -1;
        s32 open = 1;
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& n = nav.Nodes()[e.mFrom];
            s32 esw = 0;
            s32 value = 0;
            if (e.mKind != EdgeKind::eFall || n.mTrapDoor < 0 || e.mFeature != n.mTrapDoor || n.mHalf != g.mHalf || !nav.Condition(e, &esw, &value) || esw != sw || d.mRegions[e.mTo] < 0 ||
                d.mRegions[e.mFrom] < 0)
            {
                continue;
            }
            if (stage < 0 || std::abs(n.mX - g.mFromX) > std::abs(nav.Nodes()[stage].mX - g.mFromX))
            {
                stage = e.mFrom;
                open = value;
            }
        }
        // (AO: he stands a cell past the door, and it stops following on the door, the cell behind him. Two past, it stopped a
        // cell short of the door: the Rupture Farms return's path 12, #1003 at 1589 with him at 1614, three times)
        if (ao && stage >= 0)
        {
            const NavNode& door = nav.Nodes()[stage];
            const s32 dir = door.mX >= g.mFromX ? 1 : -1;
            const s32 past = nav.NodeAt(door.mX + dir * NavGraph::GridStep(door.mHalf), door.mY, door.mHalf, 8);
            stage = past >= 0 && nav.Nodes()[past].mTrapDoor < 0 && d.mRegions[past] >= 0 ? past : -1;
        }
        s32 leverSwitch = 0;
        const Entity* lever = SwitchLever(world, sw, g.mHalf, &leverSwitch);
        // (AO: a lever that only sets it is enough: the door puts its switch back as it shuts)
        for (const Entity& e : ao && !lever ? world.mEntities : NoneOf<Entity>())
        {
            if (e.mKind == EntityKind::eLever && !e.mGone && e.mSwitch == sw && e.mHalf == g.mHalf && !lever)
            {
                lever = &e;
                leverSwitch = sw;
            }
        }
        const s32 leverNode = lever && leverSwitch == sw ? UseNode(nav, *lever, nullptr) : -1;
        if (stage < 0 || leverNode < 0 || d.mRegions[leverNode] < 0)
        {
            continue;
        }
        std::vector<Goap::Fact> pre = g.mPre;
        std::vector<Goap::Fact> gives{regionFact(stage)};
        std::vector<Goap::Fact> dropPre{regionFact(leverNode), {Key::Switch(sw), open ? 0 : 1}};
        // (AO: the door shuts again by itself, and the one dropped is led on from under it: saved, as far as this plan goes)
        std::vector<Goap::Fact> dropGives;
        if (!ao)
        {
            dropGives.push_back({Key::Switch(sw), open});
        }
        std::string names;
        for (const u32 id : g.mMuds)
        {
            names += " #" + std::to_string(id);
            pre.push_back({Key::Mud(id), 0});
            pre.push_back({Key::LedDown(id), 0});
            gives.push_back({Key::LedDown(id), 1});
            dropPre.push_back({Key::LedDown(id), 1});
            dropPre.push_back({Key::Mud(id), 0});
            dropGives.push_back({Key::Mud(id), 1});
        }
        const NavNode& at = nav.Nodes()[stage];
        DomainStep gather;
        gather.mKind = StepKind::eTrapGather;
        gather.mEntity = g.mMuds[0];
        gather.mEdge = stage;
        gather.mOther = static_cast<u32>(sw);
        gather.mGroup = g.mMuds;
        add("Lead the Mudokons" + names + " onto the trap doors of switch " + std::to_string(sw) + " at " + std::to_string(at.mX) + "," + std::to_string(at.mY) + " and leave them there", pre, gives, 600, gather);
        DomainStep drop;
        drop.mKind = StepKind::eUse;
        drop.mEntity = lever->mId;
        add("Drop the Mudokons" + names + " through the trap doors of switch " + std::to_string(sw) + " with Lever#" + std::to_string(lever->mId), dropPre, dropGives, 300, drop);
    }
}

// AE, saving them, the Brewery only (World::mBrewery): sick Mudokons and the ring givers of their path. A hello to a giver
// on its screen gives the healing ring (Key::kHealing); what is done with a sick one (led, saved) needs it and uses it
// up: the chant that cures takes it (Abe.cpp). Cured ones are seen well after. A giver is no Mudokon to save. (Zulag 4's
// path 19: "Say "Hi" to get a chant ring, and go back up to your sick buddies. Chant"; Zulag 11 needs three rings.)
void Domain::Builder::BreweryHealRings()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // (and the Barracks, for the trap door rule below only: Block 2's #10008/#10009 at 837,1400 on the trap door of 126
    // over the floor at 837,1500, "can't be had from here" all run. "Pull the lever ... Roll left off the edge and slap
    // some sense into the Mudokons.")
    // (and AO, for that rule too: one waiting on a self-closing trap door)
    if (!mSaves || (nav.Input().mIsAe && !(world.mBrewery || world.mBarracks)))
    {
        return;
    }
    if (world.mBrewery)
    {
        d.mStart.Set(Key::kHealing, world.mHealing ? 1 : 0);
    }
    // (no rescue of a giver)
    for (std::size_t ai = 0; ai < d.mActions.size() && world.mBrewery; ai++)
    {
        Goap::Action& a = d.mActions[ai];
        const DomainStep* st = a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) ? &d.mSteps[a.mTag] : nullptr;
        const Entity* mud = st ? world.Find(st->mEntity) : nullptr;
        if (!mud || mud->mKind != EntityKind::eMudokon)
        {
            continue;
        }
        if (mud->mRingGiver)
        {
            a.mPre.push_back({Key::kRegion, -1});
            continue;
        }
        const bool sick = mud->mSick && !(mud->mLive && mud->mMood != MudMood::eSick) && !d.mStart.Has({Key::Mud(mud->mId), 1});
        if (!sick)
        {
            continue;
        }
        a.mPre.push_back({Key::kHealing, 1});
        a.mEffects.push_back({Key::kHealing, 0});
    }
    // (one sat on a trap door a lever opens, over a floor he can get to: dropped onto it first, and saved from there.
    // Path 19's three sick ones on the trap doors of 211, Lever#3011 under them: "can't be had from here", the plan
    // went for the exit wheel instead)
    for (std::size_t ai = 0; ai < d.mActions.size(); ai++)
    {
        Goap::Action& a = d.mActions[ai];
        const DomainStep* st = a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) ? &d.mSteps[a.mTag] : nullptr;
        const Entity* mud = st && st->mKind == StepKind::eRescue ? world.Find(st->mEntity) : nullptr;
        if (!mud || mud->mKind != EntityKind::eMudokon || mud->mBlind)
        {
            continue;
        }
        const s32 home = UseNode(nav, *mud, nullptr);
        const s32 led = mud->mLive && (std::abs(mud->mLiveX - mud->CentreX()) > 40 || std::abs(mud->mLiveY - mud->mY2) > 20) ? nav.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 20) : -1;
        const s32 node = led >= 0 ? led : home;
        if (node < 0 || nav.Nodes()[node].mTrapDoor < 0)
        {
            continue;
        }
        for (const NavEdge& e : nav.Edges())
        {
            s32 sw = 0;
            s32 value = 0;
            if (e.mFrom != node || e.mKind != EdgeKind::eFall || e.mFeature != nav.Nodes()[node].mTrapDoor || !nav.Condition(e, &sw, &value) || sw <= 1 || d.mRegions[e.mTo] == d.mRegions[node])
            {
                continue;
            }
            // (the Barracks: only one in laughing gas its rescue wants off, Block 2's #10008/#10009 in the gas of 125.
            // Barracks 14's caged #4005/#4009 on the doors of 214 (in the gas of 22, which their rescue doesn't want off) are had once the lever the plan for the fliers pulls drops them: sent
            // through the doors before that, the plan pulled the lever with the patrol flier still there and was stuck.)
            // (AO, saving them: and one left waiting on a self-closing trap door, led there to be dropped (TrapGathers): from
            // the door shut it is "can't be had from here", the door open only while it falls. The Rupture Farms return's
            // path 12, #1003 on the door of 123 at 1564,214)
            bool gassed = world.mBrewery || (mSaves && !nav.Input().mIsAe && nav.Input().mFeatures[e.mFeature].mB > 0);
            for (const Entity& gas : world.mEntities)
            {
                gassed = gassed || (gas.mKind == EntityKind::eLaughingGas && gas.mSwitch > 1 && mud->CentreX() >= gas.mX1 && mud->CentreX() <= gas.mX2 && mud->mY2 >= gas.mY1 && mud->mY2 <= gas.mY2 + 10 &&
                                    std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(gas.mSwitch), 0}) != a.mPre.end());
            }
            if (!gassed)
            {
                continue;
            }
            for (Goap::Fact& p : a.mPre)
            {
                if (p == regionFact(node))
                {
                    p = regionFact(e.mTo);
                }
            }
            if (std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(sw), value}) == a.mPre.end())
            {
                a.mPre.push_back({Key::Switch(sw), value});
            }
            a.mName += ", dropped through its trap door first";
            break;
        }
    }
    // (the Barracks: the laughing gas a lever turns off, with UXBs on the floor of its Mudokons: those off first. Out of the
    // gas they walk, and one walked onto the UXB of 950..974,1500 by them and it went off, him at the lever and it: Block 2's
    // Lever#10005 of 125, pulled with UXB#10016 still on, killed 2 over and over. "Walk to the UXBs and turn them off
    // [red-red-green] ... pull the lever".)
    for (const Entity& gas : world.mEntities) // (protects Mudokons)
    {
        if (gas.mKind != EntityKind::eLaughingGas || gas.mSwitch <= 1)
        {
            continue;
        }
        std::vector<Goap::Fact> offFirst;
        for (const Entity& uxb : world.mEntities)
        {
            const Goap::Fact off{Key::Switch(uxb.mSwitch), 1};
            if (uxb.mKind != EntityKind::eUxb || uxb.mGone || uxb.mSwitch <= 1 || uxb.CentreX() < gas.mX1 - 120 || uxb.CentreX() > gas.mX2 + 120 || uxb.mY2 < gas.mY1 || uxb.mY2 > gas.mY2 + 10 ||
                d.mStart.Has(off))
            {
                continue;
            }
            bool can = false;
            for (const Goap::Action& a : d.mActions)
            {
                can = can || std::find(a.mEffects.begin(), a.mEffects.end(), off) != a.mEffects.end();
            }
            if (can)
            {
                offFirst.push_back(off);
            }
        }
        const Goap::Fact gasOff{Key::Switch(gas.mSwitch), 0};
        for (std::size_t ai = 0; ai < d.mActions.size() && !offFirst.empty(); ai++)
        {
            Goap::Action& a = d.mActions[ai];
            if (a.mName.rfind("Use Lever#", 0) != 0 || std::find(a.mEffects.begin(), a.mEffects.end(), gasOff) == a.mEffects.end())
            {
                continue;
            }
            for (const Goap::Fact& f : offFirst)
            {
                if (std::find(a.mPre.begin(), a.mPre.end(), f) == a.mPre.end())
                {
                    a.mPre.push_back(f);
                }
            }
            a.mName += ", the UXBs of its Mudokons' floor off first";
        }
    }
    // (and on a path where a flying Slig is had to pull a lever: the ring once that is done. Its spawner's lever lets it
    // out, and it shoots him on his way to the giver: Zulag 11's Lever#1004 pulled, then "Get the healing ring from
    // Mudokon#2001" died 8 times at 1112..1237,460 and was given up, nec/sv_full. "Possess the flying Slig ... pull the
    // lever ... When done with your flying Slig, roll Abe through the tunnel to the right. Say "Hi" to the free Mudokon".)
    std::vector<Goap::Fact> flierPulls;
    for (std::size_t ai = 0; ai < d.mActions.size() && world.mBrewery; ai++)
    {
        const Goap::Action& a = d.mActions[ai];
        const DomainStep* st = a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) ? &d.mSteps[a.mTag] : nullptr;
        // (and the Sligs it bombs: the walk down with the cured ones goes by their floor, and a sick one's rescue waits
        // for them too. Zulag 11: the bombing lost its flying Slig with #7000/#7001 alive, the plan went on without
        // them, and Slig#7000 at 1762,1500 shot him at 1562 on every lead. "Use grenades to dispatch the patrolling
        // Sligs below you".)
        if (st && st->mKind == StepKind::eFlierBomb && a.mName.rfind("Bomb Sligs", 0) == 0)
        {
            // (the Sligs named, not the flying Slig's own facts)
            const std::string named = a.mName.substr(0, a.mName.find(" with the flying Slig")) + " ";
            for (const Goap::Fact& f : a.mEffects)
            {
                if (f.mKey != Key::kRegion && f.mValue == 1 && f.mKey > Key::Switch(World::HazardSwitch(0)) &&
                    named.find(" #" + std::to_string(f.mKey - Key::Switch(World::HazardSwitch(0))) + " ") != std::string::npos &&
                    !d.mStart.Has(f) && std::find(flierPulls.begin(), flierPulls.end(), f) == flierPulls.end())
                {
                    flierPulls.push_back(f);
                }
            }
            continue;
        }
        if (!st || st->mKind != StepKind::eFlierPull || a.mName.rfind("Have the flying Slig", 0) != 0)
        {
            continue;
        }
        const Entity* lever = world.Find(st->mOther);
        const Goap::Fact on{Key::Switch(lever ? lever->mSwitch : 0), 1};
        if (lever && lever->mSwitch > 1 && !d.mStart.Has(on) && std::find(a.mEffects.begin(), a.mEffects.end(), on) != a.mEffects.end() &&
            std::find(flierPulls.begin(), flierPulls.end(), on) == flierPulls.end())
        {
            flierPulls.push_back(on);
        }
    }
    // (AE, saving them, the Brewery's path 15, Secret 27: the Slig of the floor of 460 that walks onto the screen of the
    // lock's floor of 340 (1462..1770), taken over from that floor once the lock has been answered (the Glukkon gone, the
    // chant takes the Slig), shoots the others of 460 and bursts: "Get a Slig and have him shoot all the others". Left alive,
    // they shot him on his way back from 2037 to the ring giver of 1337, or never let him go, s27 builds 7 and 8.)
    u32 secret27Slig = 0;
    if (world.mBrewery && nav.Input().mPath == 15)
    {
        // (the one the map starts furthest right, gone or not: once it is gone none is wanted, the others either shot or
        // waited out by the way along the floor)
        s32 bestX = 0;
        bool bestGone = false;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlig && e.mSwitch <= 1 && !e.mHalf && std::abs(e.mY2 - 460) <= 20 && e.CentreX() > bestX)
            {
                bestX = e.CentreX();
                bestGone = e.mGone;
                secret27Slig = e.mId;
            }
        }
        if (secret27Slig != 0 && (bestGone || d.mStart.Has({Key::Mud(secret27Slig), 2})))
        {
            secret27Slig = 0;
        }
        std::set<s32> from;
        for (s32 n = 0; secret27Slig != 0 && n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (c.mHalf || c.mRide || c.mHazard || c.mLow || std::abs(c.mY - 340) > 5 || c.mX < 1587 || c.mX > 1837 || nav.AtScreenEdge(n) || d.mRegions[n] < 0 ||
                !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eBurstSlig;
            step.mEntity = secret27Slig;
            step.mEdge = n;
            add("Take over Slig#" + std::to_string(secret27Slig) + " and burst it from " + std::to_string(c.mX) + "," + std::to_string(c.mY) + ", the others of its floor shot first",
                {regionFact(n), {Key::Mud(secret27Slig), 0}, {Key::Switch(113), 1}}, {{Key::Mud(secret27Slig), 2}}, 600, step);
        }
    }
    for (const Entity& giver : world.mEntities)
    {
        if (!world.mBrewery || giver.mKind != EntityKind::eMudokon || !giver.mRingGiver || giver.mGone)
        {
            continue;
        }
        // (from anywhere on its screen: the nearest cell of each region, of either scale)
        std::map<s32, s32> nearest;
        const s32 cam = nav.CameraOf(giver.CentreX(), giver.mY2 - 5);
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (c.mRide || c.mHazard || nav.CameraOf(c.mX, c.mY - 5) != cam || nav.AtScreenEdge(n))
            {
                continue;
            }
            const auto found = nearest.find(d.mRegions[n]);
            if (found == nearest.end() || std::abs(c.mX - giver.CentreX()) + std::abs(c.mY - giver.mY2) < std::abs(nav.Nodes()[found->second].mX - giver.CentreX()) + std::abs(nav.Nodes()[found->second].mY - giver.mY2))
            {
                nearest[d.mRegions[n]] = n;
            }
        }
        for (const auto& near : nearest)
        {
            DomainStep step;
            step.mKind = StepKind::eHealRing;
            step.mEntity = giver.mId;
            step.mEdge = near.second;
            const NavNode& at = nav.Nodes()[near.second];
            std::vector<Goap::Fact> pre{regionFact(near.second), {Key::kHealing, 0}};
            pre.insert(pre.end(), flierPulls.begin(), flierPulls.end());
            // (AE, saving them, the Brewery's path 15, Secret 27: once the Glukkon has said "Do it" to the lock of switch 113 that drops
            // the sick ones. Gone for first, its cell at 1337,460 is in the open between the shadows, in the sight of the Sligs of
            // 1312..1412 and 1462..1770, and he was shot there; "Return to the tear extractor machine and talk to the Glukkon Voice
            // Lock ... Get Abe to run back to the Mudokons, picking up the yellow chant ring from the Mudokon in the background")
            if (nav.Input().mIsAe && nav.Input().mSaves && nav.Input().mPath == 15 && giver.mId == 3006)
            {
                pre.push_back({Key::Switch(113), 1});
                // (and the Sligs of 460 shot, above)
                if (secret27Slig != 0)
                {
                    pre.push_back({Key::Mud(secret27Slig), 2});
                }
            }
            add("Get the healing ring from Mudokon#" + std::to_string(giver.mId) + " from " + std::to_string(at.mX) + "," + std::to_string(at.mY), pre, {{Key::kHealing, 1}}, 200, step);
        }
    }
}

void Domain::Builder::GreetOffs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe || !nav.Input().mSaves)
    {
        return;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mBeatMax <= slig.mBeatMin || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 g = NavGraph::GridStep(slig.mHalf);
        const s32 scale = slig.mHalf ? 2 : 1;
        for (const s32 dir : {-1, 1})
        {
            const s32 end = dir > 0 ? (slig.mBeatTurnMax > slig.mBeatMin ? slig.mBeatTurnMax : slig.mBeatMax) : slig.mBeatMin;
            s32 last = nav.NodeAt(end, slig.mY2, slig.mHalf, 12);
            if (last < 0)
            {
                continue;
            }
            // (the last cell of its floor within two cells on from the end of its beat, with nothing to walk on past it)
            for (s32 k = 0; k < 2; k++)
            {
                const s32 next = nav.NodeAt(nav.Nodes()[last].mX + dir * g, nav.Nodes()[last].mY, slig.mHalf, 12);
                if (next < 0 || next == last || nav.Nodes()[next].mLine != nav.Nodes()[last].mLine)
                {
                    break;
                }
                last = next;
            }
            const NavNode& edge = nav.Nodes()[last];
            if ((edge.mX - end) * dir > 2 * g)
            {
                continue;
            }
            bool drop = nav.NodeAt(edge.mX + dir * g, edge.mY, slig.mHalf, 12) < 0;
            for (s32 k = 0; drop && k < edge.mEdgeCount; k++)
            {
                const NavEdge& out = nav.Edges()[edge.mFirstEdge + k];
                drop = !(out.mKind == EdgeKind::eWalk && (nav.Nodes()[out.mTo].mX - edge.mX) * dir > 0);
            }
            // (and a fall that kills: no floor within 110 under the cell past it, where it lands unhurt)
            for (s32 below = 12; drop && below <= 110; below += 14)
            {
                drop = nav.NodeAt(edge.mX + dir * g, edge.mY + below, slig.mHalf, 8) < 0 && nav.NodeAt(edge.mX + dir * 2 * g, edge.mY + below, slig.mHalf, 8) < 0;
            }
            if (!drop)
            {
                continue;
            }
            // (the cells of other floors on that end's screen, past it: the one by a hoist down per region, else the nearest)
            const s32 cam = nav.CameraOf(end, slig.mY2 - 5);
            std::map<s32, s32> best;
            const auto score = [&](s32 n)
            {
                const NavNode& c = nav.Nodes()[n];
                s32 value = std::abs(c.mX - end);
                bool hoist = false;
                for (s32 k = 0; k < c.mEdgeCount; k++)
                {
                    hoist = hoist || nav.Edges()[c.mFirstEdge + k].mKind == EdgeKind::eHoistDown;
                }
                return value + (hoist ? 0 : 100000);
            };
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mHazard || c.mRide || c.mLow || c.mHalf != slig.mHalf || !GreetFromAHang(nav, n) || (c.mX - end) * dir <= 0 || std::abs(c.mY - slig.mY2) * scale <= 45 || nav.CameraOf(c.mX, c.mY - 5) != cam || nav.AtScreenEdge(n) || d.mRegions[n] < 0)
                {
                    continue;
                }
                const auto found = best.find(d.mRegions[n]);
                if (found == best.end() || score(n) < score(found->second))
                {
                    best[d.mRegions[n]] = n;
                }
            }
            for (const auto& cell : best)
            {
                const NavNode& c = nav.Nodes()[cell.second];
                // (the hang under the cell: the hoist up that ends in it gives the fact, and standing at the cell already is having it)
                for (std::size_t e = 0; e < nav.Edges().size(); e++)
                {
                    const NavEdge& up = nav.Edges()[e];
                    if (up.mKind != EdgeKind::eHoistUp || up.mTo != cell.second)
                    {
                        continue;
                    }
                    for (Goap::Action& crossing : d.mActions)
                    {
                        const DomainStep& cs = d.mSteps[crossing.mTag];
                        if (cs.mKind == StepKind::eCross && cs.mOther == 0 && cs.mEdge == static_cast<s32>(e) &&
                            std::find(crossing.mEffects.begin(), crossing.mEffects.end(), Goap::Fact{Key::Errand(cell.second), 1}) == crossing.mEffects.end())
                        {
                            crossing.mEffects.push_back({Key::Errand(cell.second), 1});
                        }
                    }
                }
                if (mAbeNode == cell.second)
                {
                    d.mStart.Set(Key::Errand(cell.second), 1);
                }
                DomainStep step;
                step.mKind = StepKind::eGreetOff;
                step.mEntity = slig.mId;
                step.mEdge = cell.second;
                step.mOther = dir > 0 ? 1 : 0;
                add("Greet Slig#" + std::to_string(slig.mId) + " off its floor's end from " + std::to_string(c.mX) + "," + std::to_string(c.mY), {regionFact(cell.second), {Key::Errand(cell.second), 1}, {Key::Mud(slig.mId), 0}},
                    {{Key::Mud(slig.mId), 2}, {Key::Switch(World::HazardSwitch(slig.mId)), 1}}, 650, step);
            }
        }
    }
}

// AO, saving them: a Mudokon's chant alone (it runs in by itself when the portal opens) costs more where another Mudokon that has to be
// led waits at the same portal: the one led first, whose chant lets the other run in too (Mudokon::FindBirdPortal). The Rupture Farms'
// path 18: #1007 chanted for alone before #10022 (a Slig to burst, a lead) took the portal's one opening and left #10022 for good.
void Domain::Builder::AloneChantsAfterLed()
{
    for (const auto& chant : mAloneChants)
    {
        const u32 mud = mD.mSteps[static_cast<std::size_t>(mD.mActions[chant.first].mTag)].mEntity;
        for (const auto& led : mLedRescues)
        {
            if (led.second == chant.second && led.first != mud && !mD.mStart.Has({Key::Mud(led.first), 2}))
            {
                mD.mActions[chant.first].mCost += kAloneBeforeLed;
                break;
            }
        }
    }
}

void Domain::Builder::SligsDeadBeforeRescues()
{
    if (!mSaves || mNav.Input().mIsAe)
    {
        return;
    }
    AloneChantsAfterLed();
    Domain& d = mD;
    const std::size_t count = d.mActions.size();
    for (std::size_t i = 0; i < count; i++)
    {
        const DomainStep step = d.mSteps[d.mActions[i].mTag];
        // (and the lead out of a blast's way, eMudAside, which goes to the Mudokon as the rescue does: the Rupture Farms return's
        // path 16, Slig#6005 walking the floor of #6002, "Possess the Slig and explode him. Have the Mudokon follow you to the
        // left and tell him to wait", killed by it three times out of three with the plain lead)
        const auto met = step.mKind == StepKind::eRescue || step.mKind == StepKind::eMudAside ? mWaySligs.find(step.mEntity) : mWaySligs.end();
        if (met == mWaySligs.end() || d.mActions[i].mName.find(" dead first") != std::string::npos)
        {
            continue;
        }
        std::vector<Goap::Fact> pre = d.mActions[i].mPre;
        for (u32 id : met->second)
        {
            const Goap::Fact dead{Key::Mud(id), 2};
            bool killable = false;
            for (std::size_t k = 0; k < count && !killable; k++)
            {
                killable = k != i && std::find(d.mActions[k].mEffects.begin(), d.mActions[k].mEffects.end(), dead) != d.mActions[k].mEffects.end();
            }
            if (killable && std::find(pre.begin(), pre.end(), dead) == pre.end())
            {
                pre.push_back(dead);
            }
        }
        const std::size_t before = d.mActions[i].mPre.size();
        const auto dropChasers = [&]()
        {
            // (a chaser that drops onto its floor, with nothing here to kill it: the plain rescue is not to be begun at all, it is the one
            // that fails 55 frames on, with the chasers on his floor. Wanted dead, with nothing to do it, it has no plan.)
            const auto chasers = mDropChasers.find(step.mEntity);
            for (u32 id : chasers != mDropChasers.end() ? chasers->second : std::vector<u32>{})
            {
                const Goap::Fact dead{Key::Mud(id), 2};
                if (!d.mStart.Has(dead) && std::find(d.mActions[i].mPre.begin(), d.mActions[i].mPre.end(), dead) == d.mActions[i].mPre.end())
                {
                    d.mActions[i].mPre.push_back(dead);
                }
            }
        };
        if (pre.size() == before)
        {
            dropChasers();
            continue;
        }
        const Goap::Action plain = d.mActions[i]; // (a copy: add() may move mActions)
        add(plain.mName + ", the Sligs of its way dead first", pre, plain.mEffects, plain.mCost, step);
        d.mActions[i].mCost += kPlainRescueSurcharge;
        dropChasers();
    }
}

// With the Shrykull's power: a chant from a screen zaps what is on it (Shrykull::CanKill: in the current camera).
// From each region with a cell on a screen where there are UXBs or mines still on, or Sligs, fliers or orbs: its
// cell nearest them. The final Zulag: "Roll left 2 screens, stand and chant to destroy all that stands in your way.
// Climb up and turn the wheel marked 'Final Exit'": the hoist at 662,980 comes up on the UXB at 662,920.
void Domain::Builder::ShrykullZaps(bool planned)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (!world.mShrykull && !planned)
    {
        return;
    }
    std::map<s32, std::vector<const Entity*>> byCamera;
    // (AE, saving them, the Brewery: Slogs too, Shrykull::CanKill. Zulag 7: "go all the way down, then chant to kill the
    // Slogs. Roll through the tunnel on the bottom right and chant to save the other 5 Mudokons".)
    // (AO, saving them: Slogs too, and a screen of Sligs alone is zapped as well (AO Shrykull::CanKill: Sligs, Slogs, mines,
    // UXBs, orbs in the camera). The Rupture Farms return's path 16: "three Sligs come running in from nowhere, so quickly
    // chant to kill them all".)
    const bool aoSaves = !nav.Input().mIsAe && mSaves;
    const bool slogs = (nav.Input().mIsAe && nav.Input().mSaves) || aoSaves;
    const std::vector<std::pair<s32, std::vector<u32>>> onto = slogs && !aoSaves ? SlogsFollowOnto(nav, world) : std::vector<std::pair<s32, std::vector<u32>>>{};
    for (const Entity& e : world.mEntities)
    {
        // (AO: a moving bomb too, a TimedMine to the game, MovingBomb's SetType: Shrykull::CanKill. The Rupture Farms return's
        // path 2, #5005 by the four mines on the way to 6001 and 6002: "go right and unleash your chant")
        const bool bomb = (e.mKind == EntityKind::eUxb || e.mKind == EntityKind::eMine || (aoSaves && e.mKind == EntityKind::eMovingBomb)) && !e.mGone;
        // (AO: not a spawner's Slig not let out yet: it isn't there to be zapped. The Rupture Farms return's path 2, Slig#5006 of
        // the alarm zone of 200: "A single Slig will arrive just after the blast", planned as zapped with the mines)
        const bool unborn = aoSaves && e.mKind == EntityKind::eSlig && ShrykullSpawnerNotOut(world, e);
        const bool foe = ((e.mKind == EntityKind::eSlig || e.mKind == EntityKind::eFlier || e.mKind == EntityKind::eSecurityOrb) || (slogs && e.mKind == EntityKind::eSlog)) && !e.mGone && !unborn;
        if (bomb || foe)
        {
            const s32 x = e.mLive ? e.mLiveX : e.CentreX();
            const s32 y = e.mLive ? e.mLiveY : e.mY2;
            byCamera[nav.CameraOf(x, y - 5)].push_back(&e);
        }
    }
    for (const auto& screen : byCamera)
    {
        bool bombs = false;
        bool foes = false;
        s32 sumX = 0;
        s32 sumY = 0;
        std::vector<Goap::Fact> gives{{Key::kShrykull, 0}};
        std::set<u32> zapped;
        for (const Entity* e : screen.second)
        {
            const bool bomb = e->mKind == EntityKind::eUxb || e->mKind == EntityKind::eMine || e->mKind == EntityKind::eMovingBomb;
            bombs = bombs || bomb;
            sumX += e->mLive ? e->mLiveX : e->CentreX();
            sumY += e->mLive ? e->mLiveY : e->mY2;
            gives.push_back({Key::Switch(bomb ? e->mSwitch : World::HazardSwitch(e->mId)), 1});
            zapped.insert(e->mKind == EntityKind::eSlog ? e->mId : 0);
            // (AO: a Slig zapped is dead, as the rescues that want the Sligs of their way dead first have it)
            if (aoSaves && e->mKind == EntityKind::eSlig)
            {
                gives.push_back({Key::Mud(e->mId), 2});
                foes = true;
            }
        }
        // (and the stretches those Slogs would come onto after him, SlogsFollowOnto: all of theirs zapped)
        bool slogStretch = false;
        for (const auto& stretch : onto)
        {
            bool all = true;
            for (const u32 id : stretch.second)
            {
                all = all && zapped.count(id) != 0;
            }
            if (all)
            {
                gives.push_back({Key::Switch(stretch.first), 1});
                slogStretch = true;
            }
        }
        // (only where there is a bomb to be rid of: a Slig or a flier alone has its own ways, and the power is had once)
        // (or, the Brewery, Slogs that follow him onto the next screen, which no bone holds)
        if (screen.first < 0 || !(bombs || slogStretch || foes))
        {
            continue;
        }
        const s32 n = static_cast<s32>(screen.second.size());
        const s32 cx = sumX / n;
        const s32 cy = sumY / n;
        std::map<s32, s32> best;
        for (s32 node = 0; node < static_cast<s32>(nav.Nodes().size()); node++)
        {
            const NavNode& at = nav.Nodes()[node];
            if (at.mHazard || at.mLow || at.mLiftStop >= 0 || nav.CameraOf(at.mX, at.mY - 5) != screen.first)
            {
                continue;
            }
            const s32 region = mD.mRegions[node];
            const auto found = best.find(region);
            const auto far = [&](s32 m)
            {
                return std::abs(nav.Nodes()[m].mX - cx) + std::abs(nav.Nodes()[m].mY - cy);
            };
            if (found == best.end() || far(node) < far(found->second))
            {
                best[region] = node;
            }
        }
        for (const auto& from : best)
        {
            DomainStep step;
            step.mKind = StepKind::eShrykull;
            step.mEdge = from.second;
            add("Zap the screen of " + std::to_string(cx) + "," + std::to_string(cy) + " as the Shrykull from " + std::to_string(nav.Nodes()[from.second].mX) + "," + std::to_string(nav.Nodes()[from.second].mY), {regionFact(from.second), {Key::kShrykull, 1}}, gives, 300, step);
        }
    }
}

// AO, saving them: a Shrykull portal (its mud_count_for_shrykull N over 1) gives the Shrykull's power once N Mudokons go into
// it at one opening (BirdPortal::VGiveShrykull: the count is read from the TLV each time the portal is made, and goes down by one
// for each saved through it, Mudokon's MudSaved). A chant opens it for every Mudokon on its floor within the display's width,
// at its work, following or told to wait (Mudokon::FindBirdPortal, Domain::AoRunsToPortalAlone). So each but the last is led
// there and told to wait (Key::LedDown, RescueTask::LeadDownOnly), then the last is led in with them: all saved, and the power
// had (Key::kShrykull), for a zap of the screen of the Sligs or bombs in the way (ShrykullZaps). Alone, each uses up an opening:
// its single rescue is dearer. The Rupture Farms return's path 2: "take 79-81 through the bird portal at one chant, then chant
// as the Shrykull past the mines"; path 16: "lead 6002 down to 8005 so both go through at once ... three Sligs come running in
// from nowhere, so quickly chant to kill them all".
void Domain::Builder::ShrykullGroups()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || nav.Input().mIsAe)
    {
        return;
    }
    bool planned = false;
    std::set<u32> grouped;
    const std::size_t before = d.mActions.size();
    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind != EntityKind::eBirdPortal || portal.mGone || portal.mShrykullCount <= 1)
        {
            continue;
        }
        const s32 pnode = UseNode(nav, portal, nullptr);
        if (pnode < 0 || d.mRegions[pnode] < 0)
        {
            continue;
        }
        ShrykullGroup group = ShrykullGroupOf(nav, world, d, portal, pnode, before);
        std::map<u32, std::size_t>& rescueOf = group.mRescueOf;
        const std::vector<u32>& members = group.mMembers;
        const std::set<u32>& there = group.mThere;
        if (static_cast<s32>(members.size()) < portal.mShrykullCount || rescueOf.empty())
        {
            continue;
        }
        for (const u32 id : there)
        {
            d.mStart.Set(Key::LedDown(id), 1);
        }
        planned = true;
        const std::string via = " via BirdPortal#" + std::to_string(portal.mId);
        for (const u32 id : members)
        {
            grouped.insert(id);
            if (there.count(id) != 0)
            {
                continue;
            }
            const Goap::Action rescue = d.mActions[rescueOf[id]]; // (a copy: add() may move mActions)
            std::vector<Goap::Fact> pre = rescue.mPre;
            pre.push_back({Key::LedDown(id), 0});
            DomainStep lead;
            lead.mKind = StepKind::eLeadOff;
            lead.mEntity = id;
            lead.mOther = portal.mId;
            // (mEdge 0: to the portal's floor only, and told to wait there)
            lead.mEdge = 0;
            // (cheap: its cost is the group rescue's, so that the plan leads the ones that can be had first, as the guide does: "have
            // the Mudokon above you follow ... Tell the Mudokon to wait", then the Slig)
            add("Lead Mudokon#" + std::to_string(id) + " to wait by BirdPortal#" + std::to_string(portal.mId) + " for the Shrykull", pre, {{Key::LedDown(id), 1}, regionFact(pnode)}, kShrykullGatherCost, lead);
        }
        for (const u32 last : members)
        {
            if (rescueOf.count(last) == 0)
            {
                continue;
            }
            const Goap::Action rescue = d.mActions[rescueOf[last]];
            const DomainStep step = d.mSteps[rescue.mTag];
            std::vector<Goap::Fact> pre = rescue.mPre;
            std::vector<Goap::Fact> gives = rescue.mEffects;
            s32 cost = rescue.mCost + 100;
            for (const u32 id : members)
            {
                if (id == last)
                {
                    continue;
                }
                cost += rescueOf.count(id) != 0 ? std::max(0, d.mActions[rescueOf[id]].mCost - kShrykullGatherCost) : 0;
                pre.push_back({Key::LedDown(id), 1});
                gives.push_back({Key::Mud(id), 1});
                const Entity* mud = world.Find(id);
                if (mud && mud->mSwitch > 1)
                {
                    gives.push_back({Key::Switch(mud->mSwitch), 1});
                }
            }
            gives.push_back({Key::kShrykull, 1});
            gives.push_back(regionFact(pnode));
            add("Rescue Mudokon#" + std::to_string(last) + via + " with the " + std::to_string(members.size() - 1) + " waiting there, for the Shrykull", pre, gives, cost, step);
        }
    }
    if (!planned)
    {
        if (world.mShrykull)
        {
            ShrykullChantsWait();
        }
        return;
    }
    // (one of them alone through any portal: dearer, as the power is lost with it)
    for (std::size_t i = 0; i < before; i++)
    {
        Goap::Action& a = d.mActions[i];
        const DomainStep* step = a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) ? &d.mSteps[a.mTag] : nullptr;
        if (step && step->mKind == StepKind::eRescue && grouped.count(step->mEntity) != 0)
        {
            a.mCost += kShrykullSingleDearer;
        }
    }
    if (!world.mShrykull)
    {
        ShrykullZaps(true);
    }
    ShrykullChantsWait();
}

// (AO) With the Shrykull's power a chant from where he stands turns him into it (Abe::Motion_0_Idle: mRingPulseTimer and
// mHaveShrykull), not a chant for a portal or a take-over, and the power goes only once it has zapped something
// (Shrykull: mResetRingTimer is set by a zap). So with it planned, or had and a zap for it, the rescues and the take-overs
// wait for the zap (kShrykull 0).
void Domain::Builder::ShrykullChantsWait()
{
    Domain& d = mD;
    bool zap = false;
    for (const Goap::Action& a : d.mActions)
    {
        zap = zap || (a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) && d.mSteps[a.mTag].mKind == StepKind::eShrykull);
    }
    if (!zap)
    {
        return;
    }
    for (Goap::Action& a : d.mActions)
    {
        const StepKind kind = a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) ? d.mSteps[a.mTag].mKind : StepKind::eCross;
        if (ShrykullChantWaits(kind, a.mName))
        {
            bool has = false;
            for (const Goap::Fact& f : a.mPre)
            {
                has = has || f.mKey == Key::kShrykull;
            }
            if (!has)
            {
                a.mPre.push_back({Key::kShrykull, 0});
            }
        }
    }
}

// Mudokons that follow under him, a floor down, press the plates of their floor for him (FollowBelow): a plate of
// theirs is worked from over it, by watching. (Zulag 13: the slam door at 1600,1120 is opened by them going over the
// plate at 1550 under it.)
void Domain::Builder::FollowersBelow()
{
    const FollowBelow::Result below = FollowBelow::Find(mNav, mWorld, mAbeNode);
    for (const FollowBelow::Plate& plate : below.mPlates)
    {
        s32 from = plate.mFrom.front();
        for (const s32 cell : plate.mFrom)
        {
            from = std::abs(mNav.Nodes()[cell].mX - plate.mX) < std::abs(mNav.Nodes()[from].mX - plate.mX) ? cell : from;
        }
        for (s32 value = 0; value <= 1; value++)
        {
            if ((plate.mOp == 0 && value == 0) || (plate.mOp == 1 && value == 1))
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(from), {Key::Switch(plate.mSwitch), 1 - value}};
            for (const auto& open : plate.mOpen)
            {
                pre.push_back({Key::Switch(open.first), open.second});
            }
            DomainStep step;
            step.mKind = StepKind::eLeadBelow;
            step.mEntity = plate.mId;
            step.mOther = static_cast<u32>(value);
            add("Get the Mudokons under him over FootSwitch#" + std::to_string(plate.mId) + " sw" + std::to_string(plate.mSwitch) + (value ? " on" : " off"), pre, {{Key::Switch(plate.mSwitch), value}}, 300, step);
        }
    }
}

// Scrabs got out of the way without a Scrab's death
// AE, with Mudokons to save: wheels that only count turned together, whose team is blind Mudokons that walk to them from
// the floor of their portal: each led down there first and left there (Key::LedDown, RescueTask::LeadDownOnly), not chanted
// through, then the work together, and their rescues after. The Mines' path 4, Secret 7: the four wheels of 174..177 at
// 3137..3287 (a multi switch that wants them all on within 60 frames, MultiSwitchController) that bring the lift of 179
// down to the four Mudokons over them, and Secret 6's three blind ones on the trap doors at 580, their portal at 3437,980:
// "Get them on the bottom level, but DO NOT CHANT TO FREE THEM yet ... Walk the three blind Mudokons from the previous
// secret left past the bird portal ... Go to the top wheel and all "Work" together to bring the lift down".
void Domain::Builder::BlindWheelCrews()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe)
    {
        return;
    }
    // (the cell of the portal's floor each blind one's rescue leads it to, and that rescue)
    std::map<u32, s32> ledDown;
    std::map<u32, std::size_t> rescueOf;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        const DomainStep& st = d.mSteps[d.mActions[i].mTag];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        const Entity* portal = mud ? world.Find(st.mOther) : nullptr;
        const s32 node = portal ? UseNode(nav, *portal, nullptr) : -1;
        if (!mud || !mud->mBlind || mud->mGone || node < 0 || ledDown.count(mud->mId) != 0)
        {
            continue;
        }
        ledDown[mud->mId] = node;
        rescueOf[mud->mId] = i;
        // (one there already, on the portal's floor where RescueTask's lead ends (LeadBlind, its way there empty): led
        // down. Without it, its "Lead ... down" was planned again each time it was done, on the same frame for ever.)
        std::vector<s32> way;
        const s32 mudNode = UseNode(nav, *mud, nullptr);
        if (mudNode >= 0 && BlindWay(nav, world, mudNode, *portal, true, way) && way.empty())
        {
            d.mStart.Set(Key::LedDown(mud->mId), 1);
        }
    }
    std::set<u32> leads;
    for (const Entity& logic : ledDown.empty() ? NoneOf<Entity>() : world.mEntities)
    {
        if (logic.mKind != EntityKind::eSwitchLogic || logic.mHoldOnly || world.Switch(logic.mSwitch) == (logic.mOp == 1 ? 0 : 1))
        {
            continue;
        }
        bool planned = false;
        for (const Goap::Action& a : d.mActions)
        {
            planned = planned || (d.mSteps[a.mTag].mKind == StepKind::eTogether && d.mSteps[a.mTag].mEntity == logic.mId);
        }
        Team team;
        std::vector<Goap::Fact> pre;
        if (planned || !Domain::PlanTogether(nav, world, logic, team, pre, &ledDown))
        {
            continue;
        }
        std::vector<u32> led;
        for (const Goap::Fact& f : pre)
        {
            if (f.mKey > Key::LedDown(0) && f.mKey < Key::LedDown(0) + 1000000 && f.mValue == 1)
            {
                led.push_back(f.mKey - Key::LedDown(0));
            }
        }
        const Entity* wheel = world.Find(team.mAbeWheel);
        const s32 wheelNode = wheel ? UseNode(nav, *wheel, nullptr) : -1;
        if (led.empty() || wheelNode < 0 || d.mRegions[wheelNode] < 0)
        {
            continue;
        }
        pre.insert(pre.begin(), regionFact(wheelNode));
        DomainStep step;
        step.mKind = StepKind::eTogether;
        step.mEntity = logic.mId;
        const std::string name = std::string(EntityKindName(logic.mKind)) + "#" + std::to_string(logic.mId);
        add("Work together " + name + " sw" + std::to_string(logic.mSwitch) + ", " + std::to_string(led.size()) + " of them led down to it", pre,
            {{Key::Switch(logic.mSwitch), logic.mOp == 1 ? 0 : 1}}, 600 + 200 * static_cast<s32>(led.size()), step);
        for (const u32 id : led)
        {
            if (!leads.insert(id).second)
            {
                continue;
            }
            const Goap::Action rescue = d.mActions[rescueOf[id]];
            const DomainStep rescueStep = d.mSteps[rescue.mTag];
            std::vector<Goap::Fact> leadPre = rescue.mPre;
            leadPre.push_back({Key::LedDown(id), 0});
            DomainStep down;
            down.mKind = StepKind::eLeadOff;
            down.mEntity = id;
            down.mOther = rescueStep.mOther;
            // (no drill: down to the portal's floor)
            down.mEdge = 0;
            add("Lead Mudokon#" + std::to_string(id) + " down to the floor of BirdPortal#" + std::to_string(rescueStep.mOther), leadPre, {{Key::LedDown(id), 1}}, rescue.mCost, down);
        }
    }
}

void Domain::Builder::DrillsOverMudokons()
{
    // A lever that starts a drill over a blind Mudokon: with Mudokons to save, it is led out from under it first
    // (the Mines' path 4: Lever#11000 at 637,1500 starts the drill over the ledge of the two blind ones at 512 and
    // 637,1400. The walkthrough: "have the 2 blind Mudokons 'Follow me' right until they drop down to your level.
    // Be sure to have them 'Wait' once they're both down. ... Go left again and pull the lever".)
    if (!mSaves)
    {
        return;
    }
    const World& world = mWorld;
    Domain& d = mD;
    std::set<u32> led;
    const std::size_t count = d.mActions.size();
    for (std::size_t i = 0; i < count; i++)
    {
        const DomainStep step = d.mSteps[d.mActions[i].mTag];
        const Entity* lever = step.mKind == StepKind::eUse ? world.Find(step.mEntity) : nullptr;
        if (!lever || lever->mSwitch <= 1)
        {
            continue;
        }
        for (const Entity& drill : world.mEntities)
        {
            if (drill.mKind != EntityKind::eDrill || drill.mSwitch != lever->mSwitch || world.SweepRuns(drill))
            {
                continue;
            }
            for (const Entity& mud : world.mEntities)
            {
                const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
                const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
                if (mud.mKind != EntityKind::eMudokon || mud.mGone || !mud.mBlind || !Domain::UnderDrill(drill, mud, x, y))
                {
                    continue;
                }
                // (by the way to the portal its rescue would take)
                u32 portal = 0;
                for (const Goap::Action& a : d.mActions)
                {
                    const DomainStep& rescue = d.mSteps[a.mTag];
                    portal = portal ? portal : (rescue.mKind == StepKind::eRescue && rescue.mEntity == mud.mId ? rescue.mOther : 0);
                }
                const s32 node = UseNode(mNav, mud, nullptr);
                if (!portal || node < 0)
                {
                    continue;
                }
                d.mActions[i].mPre.push_back({Key::OffDrill(mud.mId), 1});
                if (led.insert(mud.mId).second)
                {
                    DomainStep off;
                    off.mKind = StepKind::eLeadOff;
                    off.mEntity = mud.mId;
                    off.mOther = portal;
                    off.mEdge = static_cast<s32>(drill.mId);
                    add("Lead Mudokon#" + std::to_string(mud.mId) + " from under Drill#" + std::to_string(drill.mId), {regionFact(node), {Key::Mud(mud.mId), 0}, {Key::OffDrill(mud.mId), 0}}, {{Key::OffDrill(mud.mId), 1}}, 400, off);
                }
            }
        }
    }
}

// AO, saving them: an action that sets the switch of a trap door a Mudokon not yet saved stands on wants it saved first.
// RuptureFarms' path 15: #5004 at 7658,320 on the trap door of switch 4 over a death drop, dropped by "Take over
// Slig#4009 ... and pull Lever#5002 sw4 with it", four times and lost, a5. "Do NOT pull that lever or you will turn
// Mudokon 6 into a casualty rather than an escapee."
void Domain::Builder::TrapDoorsUnderMudokons()
{
    if (!mSaves || mNav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& mud : mWorld.mEntities)
    {
        if (mud.mKind != EntityKind::eMudokon || mud.mGone || mD.mStart.Has({Key::Mud(mud.mId), 1}))
        {
            continue;
        }
        const s32 node = mNav.NodeAt(mud.mLive ? mud.mLiveX : mud.CentreX(), mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf, 30);
        const s32 door = node >= 0 ? mNav.Nodes()[node].mTrapDoor : -1;
        const s32 sw = door >= 0 ? mNav.Input().mFeatures[door].mSwitch : 0;
        // (nor one the door drops onto a floor it lives to land on: dropped is the way it is saved. The Rupture Farms return's
        // path 12, #1003 led onto the trap door of 123 at 1564,214, 102 over the floor of the lever that opens it: "flip the
        // lever to drop him down")
        if (sw <= 1 || Domain::AoMudLivesDrop(Domain::AoTrapDropDepth(mNav, door), mNav.Input().mFeatures[door].mHalf))
        {
            continue;
        }
        const Goap::Fact saved{Key::Mud(mud.mId), 1};
        for (Goap::Action& a : mD.mActions)
        {
            const DomainStep& step = mD.mSteps[a.mTag];
            bool sets = false;
            for (const Goap::Fact& f : a.mEffects)
            {
                sets = sets || f.mKey == Key::Switch(sw);
            }
            // (not its own rescue, nor a way: only what sets the switch)
            if (sets && step.mKind != StepKind::eRescue && step.mKind != StepKind::eCross && std::find(a.mPre.begin(), a.mPre.end(), saved) == a.mPre.end())
            {
                a.mPre.push_back(saved);
            }
        }
    }
}

} // namespace BotAe
