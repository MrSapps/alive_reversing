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

// Each edge of the way across to the portal: the switches it wants, the lifts it is walked onto, the trap doors that
// drop him, and what must not be turned on the way.
void Domain::Builder::WantWhatEachWayAcrossNeeds(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = rescuing.mNode;
    std::vector<s32>& bestAcross = rescuing.mBestAcross;
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    bool& between = rescuing.mBetween;

    for (std::size_t at = 0; at < bestAcross.size(); at++)
    {
        rescuing.mIdx = bestAcross[at];
        const s32& idx = rescuing.mIdx;
        rescuing.mCondSwitch = 0;
        s32& condSwitch = rescuing.mCondSwitch;
        rescuing.mCondValue = 0;
        s32& condValue = rescuing.mCondValue;
        // (AE, saving them, the Brewery: a switch its way wants one way and then the other, two slam doors of one lever
        // that open by turns, with that lever on its way between them: the first is what the plan wants, and it is flipped
        // on the way, RescueTask. Zulag 5: the Slog pen's gates of switch 140, at 1062 and 762, lever #4002 at 912 between;
        // led from the wheels to the portal at 412, "the goal can't be reached from here with the actions known".)
        if (mSaves && nav.Input().mIsAe && world.mBrewery && entity.mLive && nav.Condition(nav.Edges()[idx], &condSwitch, &condValue) && condSwitch > 1 &&
            std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(condSwitch), condValue ? 0 : 1}) != pre.end())
        {
            FindWhetherTheLeverBetweenTheTwoWaysIsOnTheWay(rescuing, at);
            if (between)
            {
                continue;
            }
        }
        // (AE, saving them: not trap doors a zone over the screen opens by turns while he is on it: they drop it when they
        // open. Necrum's path 5, secret 12: "get them to Follow me onto the trapdoor".)
        const NavEdge& acrossEdge = nav.Edges()[idx];
        if (nav.Condition(acrossEdge, &condSwitch, &condValue) && mSaves && Domain::ZoneCycled(nav, condSwitch, nav.Nodes()[acrossEdge.mFrom].mX, nav.Nodes()[acrossEdge.mFrom].mY))
        {
            continue;
        }
        // (AO, saving them, where a lift stays where it is ridden to: onto a lift's stop from off it, with the lift there then
        // (Key::LiftAt), whether it is there now or not; the switch of a mover that brings it there only while that is still to
        // be set. The Rupture Farms return's path 7: #5005 and #5006 led to the bottom stop of 1274 with the lift ridden up to
        // the top, "the Mudokon keeps wandering off", every try; the switch of its mover (74) was on long since.)
        const NavNode& ontoStop = nav.Nodes()[acrossEdge.mTo];
        if (mSaves && nav.Input().mLiftsStay && acrossEdge.mKind != EdgeKind::eLift && ontoStop.mLiftStop >= 0 && nav.Nodes()[acrossEdge.mFrom].mLiftStop < 0)
        {
            const bool mover = nav.Condition(acrossEdge, &condSwitch, &condValue) && condSwitch > 1 && condSwitch == nav.Input().mFeatures[static_cast<std::size_t>(ontoStop.mLiftStop)].mSwitch;
            if (!mover || (world.Switch(condSwitch) ? 1 : 0) == condValue)
            {
                const Goap::Fact there{Key::LiftAt(ontoStop.mLiftStop), 1};
                Goap::AddOnce(pre, there);
                continue;
            }
        }
        // (AO, saving them: a switch the way wants that a saw nearer the Mudokon never rests at, and rests the other way, with a lever
        // of it between the two: wanted the other way, for the saw; it is turned on the way, RescueTask::PocketStep. RuptureFarms'
        // path 15, Secret A: #15005's way through the electric wall of sw14 at 1437 behind saw 15012 of 1537, which has no rest with
        // sw14 on; Lever#15009 of 1489 between them turns sw14 through its timer.)
        if (mSaves && !nav.Input().mIsAe && nav.Condition(acrossEdge, &condSwitch, &condValue) && condSwitch > 1 &&
            TurnedOnTheWay(nav, world, nav.Nodes()[node].mX, nav.Nodes()[node].mY, entity.mHalf, nav.Nodes()[acrossEdge.mFrom].mX, condSwitch, condValue))
        {
            const Goap::Fact other{Key::Switch(condSwitch), condValue ? 0 : 1};
            Goap::AddOnce(pre, other);
            continue;
        }
        WantTheSwitchThatEdgeWaitsOn(rescuing);
        WantTheOtherAngryMudokonSavedFirst(rescuing);
    }
}

} // namespace Bot
