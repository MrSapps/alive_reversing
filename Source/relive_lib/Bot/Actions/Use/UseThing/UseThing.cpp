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

// Makes the offers for using one lever, lock, wheel or ring: first what stands in the way is worked out, then each
// way of using it is offered. What each piece is for: Actions/Use/UseThing/TABLE.txt
void Domain::Builder::UseThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    Offering offering{entity, name, step};
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    std::map<u32, FleechLure>& lures = mLures;
    std::set<s32>& letOut = mLetOut;
    std::set<u32>& huntable = mHuntable;
    std::set<s32>& huntGates = mHuntGates;
    // (a lock that has been slapped is done: its switch is as good as on)
    if (entity.mKind == EntityKind::eSlapLock && world.mLocksSlapped.count(entity.mId) != 0)
    {
        if (entity.mSwitch > 1)
        {
            d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        }
        return;
    }
    offering.mNode = UseNode(nav, entity, nullptr);
    const s32& node = offering.mNode;
    FindTheFleechesThatHangOverALock(offering);
    FindTheParamitesLooseOnTheFloorOfTheThing(offering);
    GetReadyTheMeatAndTheFleechLure(offering);
    OfferToGetInvisibilityFromALock(offering);
    OfferToGetInvisibilityAgainFromALockAlreadySlapped(offering);
    OfferToCallAGlukkonWithAWheel(offering);
    if (node < 0 || entity.mHoldOnly || entity.mSwitch <= 1)
    {
        return;
    }
    offering.mKey = Key::Switch(entity.mSwitch);
    OfferToSendABlindMudokonToAWheel(offering);
    step.mKind = StepKind::eUse;
    FindWhetherAGateItWorksFreesAScrab(offering);
    // A Slig awake on its floor and screen whose beat never leaves that screen, with a security orb there so that it is
    // no Slig to take over (no chanting under an orb): sooner dead first, which only another can do. ClearSligTask finds it
    // so as it goes there and may give up, unless it raids from elsewhere: the plain use stays, dearer. (The Scrabanian
    // Temple's path 3, the hand stone of 3019 under the orb at 1603 with the Slig that walks 1308..1490: "Now go right and
    // kill the lone Slig then end your own miserable life".)
    offering.mSligGuards = {};
    offering.mWakes = false;
    FindTheSligsThatMustBeDeadBeforeItIsUsed(offering);
    OfferToUseItOn(offering);
    OfferToUseItOff(offering);
}

} // namespace Bot
