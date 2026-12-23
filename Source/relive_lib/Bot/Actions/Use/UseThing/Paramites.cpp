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

// A Paramite that came down its web counts as well, once it is down (saving runs only).
void Domain::Builder::FindWhetherTheParamiteCameDownItsWeb(Offering& offering, const Entity& para)
{
    const World& world = mWorld;

    // (one that came down its web counts as well, once it is down: the second Mudomo vault's #3000, let go
    // at the right end of the locks' floor, was left out, and the plan went on to the second lock with no
    // gate shut behind him. Saving runs only)
    offering.mWebDown = false;
    bool& webDown = offering.mWebDown;
    const ParamiteAt* now = world.ParamiteNow(para.mId);
    webDown = webDown || (now && !now->Hidden() && !now->mPossessed);
}
// Each Paramite of the path that is on the floor of the thing, or is let down a web onto it, with no gate or wall
// between: it is one of the pack, and the gates that keep it out are noted.
void Domain::Builder::LookAtEachParamiteOfThePath(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    s32& px = offering.mPx;
    s32& py = offering.mPy;

    for (const Entity& para : world.mEntities)
    {
        FindWhetherTheParamiteCameDownItsWeb(offering, para);
        {
            continue;
        }
    }
}

// Two or more, or one near: they are guards, and one alone is the one to be drawn off with meat.
void Domain::Builder::GuardAgainstThePackAndDrawOffOneThatIsAlone(Offering& offering)
{
    std::vector<Goap::Fact>& guards = offering.mGuards;
    std::vector<Goap::Fact>& packGuards = offering.mPackGuards;
    u32& shy = offering.mShy;
    Goap::Fact& shyFact = offering.mShyFact;
    std::vector<u32>& pack = offering.mPack;
    s32& nearest = offering.mNearest;

    if (pack.size() >= 2 || (pack.size() == 1 && nearest <= 250))
    {
        for (u32 id : pack)
        {
            guards.push_back({Key::Mud(id), 2});
            packGuards.push_back({Key::Mud(id), 2});
        }
        if (pack.size() == 1)
        {
            shy = pack[0];
            shyFact = {Key::Mud(shy), 2};
        }
    }
}

// A lock or lever with Paramites loose on its floor: the ones that would get at him are guards, the gates that keep
// them out are noted, and one alone is drawn off with meat.
void Domain::Builder::FindTheParamitesLooseOnTheFloorOfTheThing(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const s32& node = offering.mNode;
    s32& shutOutNow = offering.mShutOutNow;
    s32& paramitesNear = offering.mParamitesNear;

    // Paramites on the floor it is used from, with no wall between. Two or more hunt him along it: only
    // unseen then (the Mudomo vaults' path 10: "turn invisible and run past the Paramites ... quickly
    // go down and slap the Ghost Lock, then get back up before the invisibility wears off"). One alone
    // keeps off him until it is cornered, and near it he corners it: that one is drawn off with meat
    // ("throw some meat behind you to get rid of the Paramite, then slap the Ghost Lock").
    offering.mShy = 0;
    offering.mShyFact = Goap::Fact{0, 0};
    if ((entity.mKind == EntityKind::eSlapLock || entity.mKind == EntityKind::eLever) && node >= 0)
    {
        offering.mPack = {};
        std::vector<u32>& pack = offering.mPack;
        offering.mNearest = 100000;
        LookAtEachParamiteOfThePath(offering);
        paramitesNear = static_cast<s32>(pack.size()) + shutOutNow;
        GuardAgainstThePackAndDrawOffOneThatIsAlone(offering);
    }
}

} // namespace Bot
