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

// Unless nothing sets its switch back: a lever that only sets it on started it for good, and the lead is under it as
// it runs.
void Domain::Builder::FindWhetherALeverOrARingOnlyStartsIt(Rescuing& rescuing)
{
    const World& world = mWorld;
    const Entity*& drill = rescuing.mDrill;

    // (unless nothing sets its switch back: a lever that only sets it on started it for good, and
    // the lead is under it as it runs (GoToTask's drills). FeeCo's lobby, Secret 26: Lever#22014 of
    // 81 opens the slam doors to the three and starts the drill of 1762; "carefully roll past the new
    // fast-moving drill ... lead them RUNNING past the drill". The rescue needed 81 off: none planned.)
    rescuing.mSetBack = false;
    bool& setBack = rescuing.mSetBack;
    rescuing.mSetOn = false;
    bool& setOn = rescuing.mSetOn;
    for (const Entity& by : world.mEntities)
    {
        if (by.mSwitch != drill->mSwitch || by.mGone || by.mKind == EntityKind::eDrill || by.mKind == EntityKind::eMudokon || by.mKind == EntityKind::eSlig)
        {
            continue;
        }
        const bool plain = by.mKind == EntityKind::eLever || by.mKind == EntityKind::ePullRing || by.mKind == EntityKind::eFootSwitch;
        setOn = setOn || (plain && by.mOp == 0);
        setBack = setBack || !plain || by.mOp != 0;
    }
}
// The drills of the edge, high and low, at work and stopped by a switch: unless nothing sets it back, or it is in the
// Brewery under its own drill or only timed.
void Domain::Builder::WantTheDrillsOfThatEdgeStoppedByASwitch(Rescuing& rescuing, const s32 idx)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    bool& setBack = rescuing.mSetBack;
    bool& setOn = rescuing.mSetOn;
    bool& any = rescuing.mAny;
    bool& open = rescuing.mOpen;
    bool& timed = rescuing.mTimed;
    bool& other = rescuing.mOther;

    for (s32 high = 0; high < 2; high++)
    {
        rescuing.mDrill = DrillAt(nav, world, nav.Edges()[idx].mTo, high != 0);
        const Entity*& drill = rescuing.mDrill;
        if (!drill || drill->mHalf != entity.mHalf || !world.SweepRuns(*drill) || drill->mInputs[0] != 1 || drill->mInputs[2] != 0 || drill->mSwitch <= 1)
        {
            continue;
        }
        const Goap::Fact stopped{Key::Switch(drill->mSwitch), drill->mInputs[1] ? 1 : 0};
        // (AO: only where a lever or pull ring here sets its switch: else it is timed, as Abe is)
        {
            bool settable = false;
            for (const Entity& by : world.mEntities)
            {
                settable = settable || (by.mSwitch == drill->mSwitch && !by.mGone && (by.mKind == EntityKind::eLever || by.mKind == EntityKind::ePullRing));
            }
            if (!settable)
            {
                continue;
            }
        }
        FindWhetherALeverOrARingOnlyStartsIt(rescuing);
        Goap::AddOnce(pre, stopped);
    }
}

// One that is led: the drills at work on the way it walks to the portal, where a switch stops them (and AO's meat
// saws).
void Domain::Builder::WantTheDrillsOnTheWayItIsLedStoppedByASwitch(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;

    // (AE, saving them: one that is led, the same for the drills at work on the way it walks to the portal, where
    // a switch stops them. The Mudanchee hub's Secret 13: the four drills of 875..975,1240 that Lever#9018 starts
    // (with the slam door the Mudokons come through) and Lever#9005 stops: "stand to pull the lever ... chant to save
    // your friends". Led through them while they ran, the Mudokon kept wandering off and the rescue was given up.)
    // (AO too, its automatic meat saws that a switch stops: the Rupture Farms' path 18, #1007 of 1590 led left to the portal
    // of 1315 under saw 1001 of sw37: "flip lever 1003, and lead both to the portal". Without it the walk there waited by the
    // saw at 1464 for 2000 frames and the rescue was given up.)
    if (!entity.mBlind && mSaves)
    {
        const s32 pnode = UseNode(nav, *best, nullptr);
        const NavGraph::EdgeCost mudWalk = [](const NavEdge& e)
        {
            return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
        };
        std::vector<s32> way;
        if (pnode >= 0 && nav.FindPath(node, pnode, mudWalk, way))
        {
            for (const s32 idx : way)
            {
                WantTheDrillsOfThatEdgeStoppedByASwitch(rescuing, idx);
            }
        }
    }
}

} // namespace Bot
