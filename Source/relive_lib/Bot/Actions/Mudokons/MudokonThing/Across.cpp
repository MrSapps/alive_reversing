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

// The switch the edge waits on is wanted, at the value it needs.
void Domain::Builder::WantTheSwitchThatEdgeWaitsOn(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    const s32& idx = rescuing.mIdx;
    s32& condSwitch = rescuing.mCondSwitch;
    s32& condValue = rescuing.mCondValue;

    if (nav.Condition(nav.Edges()[idx], &condSwitch, &condValue))
    {
        Goap::AddOnce(pre, {Key::Switch(condSwitch), condValue});
    }
}

// AE, saving them, the Brewery: an electric wall on the way that another angry Mudokon's lever turns on: that one
// saved first.
void Domain::Builder::WantTheOtherAngryMudokonSavedFirst(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    const s32& idx = rescuing.mIdx;

    // (AE, saving them, the Brewery: an electric wall on the way that another angry Mudokon's lever turns on and off:
    // that one saved first, so that the wall stays as it is left. Zulag 6: #3014 and #3013 led left through the wall
    // of switch 33 at 1300,980 while #3003 still worked lever #3002: Abe went through as it went off, and it came on
    // again on the one behind him, "a Mudokon given up on died (killed 1)".)
    
}

} // namespace Bot
