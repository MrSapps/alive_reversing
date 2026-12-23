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
