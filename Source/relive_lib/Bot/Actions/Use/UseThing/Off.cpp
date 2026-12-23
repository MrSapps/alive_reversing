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

// Offers to use the thing to turn its switch off, from where it is and from its other side.
void Domain::Builder::OfferToUseItOff(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    DomainStep& step = offering.mStep;
    const NavGraph& nav = mNav;
    Domain& d = mD;
    const s32& node = offering.mNode;
    const u32& key = offering.mKey;
    bool& freesOff = offering.mFreesOff;

    if (entity.mOp == 1 || entity.mOp == 2)
    {
        std::vector<Goap::Fact> offPre{regionFact(node), {key, 1}};
        if (freesOff)
        {
            offPre.push_back({Key::kInvisNow, 1});
        }
        add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " off", offPre, {{key, 0}}, 150, step);
        const s32 alt = entity.mKind == EntityKind::eLever && node >= 0 ? UseNode(nav, entity, nullptr, 1) : -1;
        if (alt >= 0 && alt != node && d.mRegions[alt] != d.mRegions[node])
        {
            offPre[0] = regionFact(alt);
            DomainStep other = step;
            other.mOther = 1;
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " off from its other side", offPre, {{key, 0}}, 250, other);
        }
    }
}

} // namespace Bot
