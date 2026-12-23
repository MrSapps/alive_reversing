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
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    const s32& idx = rescuing.mIdx;
    s32& condSwitch = rescuing.mCondSwitch;
    const NavEdge& acrossEdge = nav.Edges()[idx];

    // (AE, saving them, the Brewery: an electric wall on the way that another angry Mudokon's lever turns on and off:
    // that one saved first, so that the wall stays as it is left. Zulag 6: #3014 and #3013 led left through the wall
    // of switch 33 at 1300,980 while #3003 still worked lever #3002: Abe went through as it went off, and it came on
    // again on the one behind him, "a Mudokon given up on died (killed 1)".)
    if (mSaves && nav.Input().mIsAe && world.mBrewery && condSwitch > 1 && nav.BeamOf(acrossEdge) >= 0)
    {
        const auto worker = mCycledBy.find(condSwitch);
        const Goap::Fact saved{Key::Mud(worker != mCycledBy.end() ? worker->second : 0), 1};
        if (worker != mCycledBy.end() && worker->second != entity.mId)
        {
            Goap::AddOnce(pre, saved);
        }
    }
}

// AE, saving them, the Brewery: a switch its way wants one way and then the other, with that lever on its way between
// them: the first is what the plan wants.
void Domain::Builder::FindWhetherTheLeverBetweenTheTwoWaysIsOnTheWay(Rescuing& rescuing, std::size_t at)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::vector<s32>& bestAcross = rescuing.mBestAcross;
    s32& condSwitch = rescuing.mCondSwitch;

    s32 leverSwitch = 0;
    const Entity* lever = SwitchLever(world, condSwitch, entity.mHalf, &leverSwitch);
    const s32 leverNode = lever && leverSwitch == condSwitch ? UseNode(nav, *lever, nullptr) : -1;
    bool past = false;
    rescuing.mBetween = false;
    bool& between = rescuing.mBetween;
    for (std::size_t k = 0; leverNode >= 0 && k < at; k++)
    {
        s32 sw = 0;
        s32 value = 0;
        const NavEdge& e = nav.Edges()[bestAcross[k]];
        past = past || (nav.Condition(e, &sw, &value) && sw == condSwitch);
        between = between || (past && (e.mTo == leverNode || e.mFrom == leverNode));
    }
}

} // namespace Bot
