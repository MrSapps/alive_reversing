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

// A lever with a trap door for the cell on its other side: from there too, where that is another part of the path.
void Domain::Builder::OfferToUseALeverAndShutItsFleechesInBehindAGate(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& pre = offering.mPre;
    std::vector<Goap::Fact>& gives = offering.mGives;

    // A lever with a trap door for the cell on its other side: from there too, where that is another
    // part of the path (he comes down on it, and what the lever does is open it under him. The
    // Mudomo hub at 3187,1140: "immediately pull the lever beside you or you're lunch".)
    if (entity.mKind == EntityKind::eLever && node >= 0)
    {
        s32 penGate = -1;
        s32 penOpen = -1;
        s32 penShut = -1;
        std::vector<u32> penGroup;
        if (FleechPen(nav, world, entity, &penGate, &penOpen, &penShut, &penGroup))
        {
            std::vector<Goap::Fact> penPre;
            std::vector<Goap::Fact> penGives = gives;
            for (const Goap::Fact& f : pre)
            {
                bool ofGroup = false;
                for (u32 id : penGroup)
                {
                    ofGroup = ofGroup || (f.mKey == Key::Mud(id) && f.mValue == 2);
                }
                if (!ofGroup)
                {
                    penPre.push_back(f);
                }
            }
            for (u32 id : penGroup)
            {
                penGives.push_back({Key::Mud(id), 2});
            }
            penGives.push_back(regionFact(penShut));
            DomainStep pen;
            pen.mKind = StepKind::eFleechPen;
            pen.mEntity = entity.mId;
            pen.mOther = static_cast<u32>(penGate);
            const NavFeature& pg = nav.Input().mFeatures[penGate];
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on and shut its Fleeches in behind the gate at " + std::to_string((pg.mX1 + pg.mX2) / 2) + "," + std::to_string(pg.mY2), penPre, penGives, 700, pen);
        }
    }
}

// A lever pulled from its other side or from the trap door, where that is another region.
void Domain::Builder::OfferToUseALeverFromItsOtherSide(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    DomainStep& step = offering.mStep;
    const NavGraph& nav = mNav;
    Domain& d = mD;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& pre = offering.mPre;
    std::vector<Goap::Fact>& gives = offering.mGives;
    s32& useCost = offering.mUseCost;

    if (entity.mKind == EntityKind::eLever && node >= 0)
    {
        const s32 alt = UseNode(nav, entity, nullptr, 1);
        if (alt >= 0 && alt != node && nav.Nodes()[alt].mTrapDoor >= 0 && d.mRegions[alt] != d.mRegions[node])
        {
            std::vector<Goap::Fact> altPre = pre;
            altPre[0] = regionFact(alt);
            DomainStep other = step;
            other.mOther = 1;
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on from the trap door", altPre, gives, 100, other);
        }
        // (or from its other side, where that is another region: dearer than the side it is pulled from as a
        // rule. Zulag 9's first executive office: the lever of 198 that turned the electric wall on, from the
        // gate's side of the wall, to turn it off again.)
        else if (alt >= 0 && alt != node && d.mRegions[alt] != d.mRegions[node])
        {
            std::vector<Goap::Fact> altPre = pre;
            altPre[0] = regionFact(alt);
            DomainStep other = step;
            other.mOther = 1;
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on from its other side", altPre, gives, useCost + 100, other);
        }
    }
}

// What its gate keeps in is led to a Scrab and killed with it.
void Domain::Builder::OfferToLetTheFleechesOutAndLeadThemToAScrab(Offering& offering)
{
    const std::string& name = offering.mName;
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    const u32& key = offering.mKey;

    // Or what its gate keeps in is led to a Scrab and killed with it
    if (entity.mKind == EntityKind::eLever)
    {
        const FleechLead led = LeadFleeches(nav, world, node, entity.mSwitch);
        if (led.mFound)
        {
            DomainStep lead;
            lead.mKind = StepKind::eFleechLead;
            lead.mEntity = entity.mId;
            // (not with the power to go unseen in hand: the chant for the Scrab would spend it)
            std::vector<Goap::Fact> leadPre{regionFact(node), {key, 0}, {Key::kInvisNow, 0}};
            for (s32 first : PulledFirst(nav, world, entity))
            {
                leadPre.push_back({Key::Switch(first), 1});
            }
            std::vector<Goap::Fact> leadGives{{key, 1}};
            for (u32 f : led.mGroup)
            {
                leadGives.push_back({Key::Mud(f), 2});
            }
            add("Let the Fleeches out with " + name + " and lead them to Scrab#" + std::to_string(led.mScrab), leadPre, leadGives, 1500, lead);
        }
    }
}

// A lever that makes a Slig level with him on a floor of its own: pulled, then at a run to the hoist, hung unseen
// until the Slig has walked off, then taken over from above.
void Domain::Builder::OfferToCallASligWithTheLeverFromUnderItsFloor(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::vector<Goap::Fact>& pre = offering.mPre;
    std::vector<Goap::Fact>& gives = offering.mGives;
    u32& called = offering.mCalled;

    const Entity* made = world.Find(called);
    const s32 lands = SligNode(nav, *made);
    DomainStep call;
    call.mKind = StepKind::eSligCall;
    call.mEntity = entity.mId;
    call.mOther = called;
    call.mEdge = 0;
    std::vector<Goap::Fact> callGives = gives;
    callGives.push_back({Key::Mud(called), 2});
    add("Call Slig#" + std::to_string(called) + " with " + name + " sw" + std::to_string(entity.mSwitch) + " hung under its floor until it walks off, take it over and burst it", pre, callGives, 700, call);
    for (const Entity& other : world.mEntities)
    {
        if (other.mKind != EntityKind::eLever || other.mId == entity.mId || other.mSwitch <= 1 || other.mHalf != entity.mHalf || world.Switch(other.mSwitch) != 0 || std::abs(other.mY2 - entity.mY2) <= 45)
        {
            continue;
        }
        const s32 by = UseNode(nav, other, nullptr);
        if (by < 0)
        {
            continue;
        }
        const s32 line = nav.Nodes()[by].mLine;
        std::vector<Goap::Fact> gates;
        const std::vector<s32> way = SligWay(nav, lands, [&](s32 n)
                                             { return nav.Nodes()[n].mLine == line && std::abs(nav.Nodes()[n].mX - other.CentreX()) <= 3 * NavGraph::GridStep(other.mHalf); }, &gates, nullptr);
        if (way.empty() || !gates.empty())
        {
            continue;
        }
        DomainStep both = call;
        both.mEdge = static_cast<s32>(other.mId);
        std::vector<Goap::Fact> bothGives = callGives;
        bothGives.push_back({Key::Switch(other.mSwitch), 1});
        add("Call Slig#" + std::to_string(called) + " with " + name + " sw" + std::to_string(entity.mSwitch) + " hung under its floor until it walks off, take it over, have it pull Lever#" + std::to_string(other.mId) + " sw" + std::to_string(other.mSwitch) + " and burst it", pre, bothGives, 750, both);
    }
}

} // namespace Bot
