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

// AE, saving them: one taken down on a lift that he works goes with him from where it gets on, so that is where he
// starts from.
void Domain::Builder::StartFromWhereALiftItIsTakenDownOnIsGotOnto(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    std::vector<s32>& blindWay = rescuing.mBlindWay;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AE, saving them: one taken down on a lift that he works goes with him from where it gets on, so that is where
    // he starts from. FeeCo's path 4: #13000 led onto the lift of 182 at 720, down to 920, over to that of 176 and down
    // to the portal at 1140: planned from the portal's floor, he went down there over the Slogs' floor first, and
    // back up over it to lead it, and the Slogs had him.)
    for (std::size_t k = 0; mSaves && nav.Input().mIsAe && k < blindWay.size(); k++)
    {
        if (nav.Edges()[blindWay[k]].mKind == EdgeKind::eLift)
        {
            pre[0] = regionFact(nav.Edges()[blindWay[k]].mFrom);
            break;
        }
    }
}

// A fact is wanted true before the rescue, once.
void Domain::Builder::WantItTrue(Rescuing& rescuing, const Goap::Fact& fact)
{
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    bool have = false;
    for (const Goap::Fact& p : pre)
    {
        have = have || p == fact;
    }
    if (!have)
    {
        pre.push_back(fact);
    }
}

// AE, saving them: the middle stop a mover takes its lift to, anywhere on its way, with the mover's switch on.
void Domain::Builder::WantTheMiddleStopOfAMoversLift(Rescuing& rescuing, const NavNode& onto)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    for (const std::array<s32, 2>& m : mSaves && nav.Input().mIsAe && onto.mLiftStop >= 0 ? nav.Input().mMoverStops : std::vector<std::array<s32, 2>>{})
    {
        const NavFeature& stop = nav.Input().mFeatures[static_cast<std::size_t>(m[1])];
        if (m[1] == onto.mLiftStop && stop.mSwitch > 1 && !world.Switch(stop.mSwitch) && !world.LiftAtStop(stop.mX1, stop.mX2, onto.mY, stop.mA != 0))
        {
            WantItTrue(rescuing, {Key::Switch(stop.mSwitch), 1});
        }
    }
}

// A lift that is not at the stop it is walked onto: the switch that brings it, or the mover of it that Abe rides
// there.
void Domain::Builder::WantTheSwitchThatBringsTheLiftItIsWalkedOnto(Rescuing& rescuing, const NavEdge& e, const NavNode& onto)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    // (a lift that isn't at the stop it is walked onto: the switch that brings it)
    if (onto.mLiftStop >= 0 && nav.Nodes()[e.mFrom].mLiftStop < 0)
    {
        const NavFeature& stop = nav.Input().mFeatures[onto.mLiftStop];
        if (!world.LiftAtStop(stop.mX1, stop.mX2, onto.mY, stop.mA != 0) && stop.mSwitch > 1)
        {
            WantItTrue(rescuing, {Key::Switch(stop.mSwitch), 1});
        }
        // (AE, saving them: one Abe brings by riding it there, from where its mover brings it, with that mover on: he
        // gets onto it there only then. The Mines' path 4, the lift of 412..462 brought down to 2020 for the blind
        // Mudokon of 562: got onto at 462,1500, which the lever of 637 (sw160) shuts once it is pulled back off.
        // The rescue failed on "no route" three times and was given up.)
        else if (!world.LiftAtStop(stop.mX1, stop.mX2, onto.mY, stop.mA != 0) && mSaves && nav.Input().mIsAe)
        {
            s32 mover = 0;
            for (const NavFeature& other : nav.Input().mFeatures)
            {
                mover = other.mKind == FeatureKind::eLiftStop && other.mB == stop.mB && other.mSwitch > 1 ? other.mSwitch : mover;
            }
            if (mover > 1)
            {
                WantItTrue(rescuing, {Key::Switch(mover), 1});
            }
        }
    }
}

// The drills on the edge, high and low: their switch is wanted, except in the Brewery where no switch stops them.
void Domain::Builder::WantTheDrillsOnThatEdgeStopped(Rescuing& rescuing, const NavEdge& e)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    for (s32 high = 0; high < 2; high++)
    {
        // (the Brewery: one no switch stops is walked under as it rises, RescueTask::LeadBlind: nothing to want of
        // the plan. Zulag 7's top drills, no switch: "switch 0 on" wanted, #1000 "can't be had from here", s22/brew/z7b1)
        const Entity* drill = DrillAt(nav, world, e.mTo, high != 0);
        if (drill && !(mSaves && nav.Input().mIsAe && world.mBrewery && drill->mSwitch <= 1))
        {
            WantItTrue(rescuing, {Key::Switch(drill->mSwitch), drill->mInputs[1] ? 1 : 0});
        }
    }
}

// Each edge of its way: its switch, the middle stop of a mover's lift, the switch that brings the lift it is walked
// onto, and the drills on it.
void Domain::Builder::WantWhatEachEdgeOfItsWayNeeds(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    std::vector<s32>& blindWay = rescuing.mBlindWay;

    for (s32 idx : blindWay)
    {
        const NavEdge& e = nav.Edges()[idx];
        s32 condSwitch = 0;
        s32 condValue = 0;
        const bool drop = e.mKind == EdgeKind::eFall && nav.Nodes()[e.mFrom].mTrapDoor >= 0 && e.mFeature == nav.Nodes()[e.mFrom].mTrapDoor;
        if (!drop && nav.Condition(e, &condSwitch, &condValue))
        {
            WantItTrue(rescuing, {Key::Switch(condSwitch), condValue});
        }
        // (AE, saving them: the middle stop a mover takes its lift to, anywhere on its way, with the mover's switch off:
        // that switch. FeeCo's path 4: #13000 and #13006 led over from the lift of 182 at 920 onto that of 176, which the
        // lever of 175 brings down there from 680; planned without it, the rescues failed on "no route" at 537,920.)
        const NavNode& onto = nav.Nodes()[e.mTo];
        WantTheMiddleStopOfAMoversLift(rescuing, onto);
        WantTheSwitchThatBringsTheLiftItIsWalkedOnto(rescuing, e, onto);
        WantTheDrillsOnThatEdgeStopped(rescuing, e);
    }
}

// A blind one is walked a stretch at a time: what its way needs (switches, lifts, drills) is wanted.
void Domain::Builder::WantTheWayOfABlindOneOpen(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    std::vector<s32>& blindWay = rescuing.mBlindWay;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    if (entity.mBlind && !blindWay.empty())
    {
        // From where it ends up, with its way open and the drills on it stopped
        pre[0] = regionFact(nav.Edges()[blindWay.back()].mTo);
        StartFromWhereALiftItIsTakenDownOnIsGotOnto(rescuing);
        WantWhatEachEdgeOfItsWayNeeds(rescuing);
    }
}

// AE, saving them: a switch its way wants both ways, two trap doors that are open by turns, is flipped between the
// stretches: neither is wanted of the plan.
void Domain::Builder::KeepASwitchItsWayWantsBothWaysOutOfThePlan(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AE, saving them: a switch its way wants both ways, two trap doors of one switch that are open by turns: it is
    // flipped between the stretches it is led, RescueTask::LeadBlind, so neither is wanted of the plan, nor anything else
    // the lever that flips it sets. The Mines' path 4, secret 6: Lever#17002 opens trap door 17000 and shuts 17001 and
    // 17007 through a timer: "Wait before he falls in the next gap. Pull the lever to switch the trapdoors".)
    if (entity.mBlind && mSaves && nav.Input().mIsAe)
    {
        std::set<s32> flipped;
        for (const Goap::Fact& a : pre)
        {
            for (const Goap::Fact& b : pre)
            {
                s32 leverSwitch = 0;
                if (a.mKey == b.mKey && a.mValue != b.mValue && a.mKey >= Key::Switch(0) && a.mKey < Key::Switch(256) && SwitchLever(world, static_cast<s32>(a.mKey - Key::Switch(0)), entity.mHalf, &leverSwitch))
                {
                    flipped.insert(leverSwitch);
                }
            }
        }
        for (std::size_t i = pre.size(); !flipped.empty() && i-- > 1;)
        {
            s32 leverSwitch = 0;
            const bool isSwitch = pre[i].mKey >= Key::Switch(0) && pre[i].mKey < Key::Switch(256);
            if (isSwitch && SwitchLever(world, static_cast<s32>(pre[i].mKey - Key::Switch(0)), entity.mHalf, &leverSwitch) && flipped.count(leverSwitch))
            {
                pre.erase(pre.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
    }
}

// AE, saving them: the drills at work on the portal's floor between where its way ends and the portal are stopped.
void Domain::Builder::WantTheDrillsOnThePortalsFloorOfABlindOneStopped(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;
    std::vector<s32>& blindWay = rescuing.mBlindWay;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AE, saving them: and the drills at work on the portal's floor between where its way ends and the portal, which
    // it walks on into once the portal is open. The Mines' path 4: the blind Mudokon of 1612,1500 among the drills at
    // 1587, 1662 and 1737, its portal at 1812, their levers on the ledge over them: "pull all three levers to deactivate
    // the drills ... then chant". With none of those in the plan, the rescue failed on them and was given up for good.)
    if (entity.mBlind && mSaves && nav.Input().mIsAe)
    {
        const s32 end = blindWay.empty() ? node : nav.Edges()[blindWay.back()].mTo;
        const s32 ex = nav.Nodes()[end].mX;
        const s32 px = best->CentreX();
        for (const Entity& drill : world.mEntities)
        {
            if (!world.DrillRunsAt(drill, entity.mHalf, std::min(ex, px), std::max(ex, px), best->mY2))
            {
                continue;
            }
            // (one no switch stops is left to RescueTask, as before)
            if (drill.mInputs[0] != 1 || drill.mInputs[2] != 0 || drill.mSwitch <= 1)
            {
                continue;
            }
            const Goap::Fact stopped{Key::Switch(drill.mSwitch), drill.mInputs[1] ? 1 : 0};
            Goap::AddOnce(pre, stopped);
        }
    }
}

} // namespace Bot
