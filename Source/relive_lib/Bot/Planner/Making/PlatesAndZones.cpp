// Making the tasks for plates, zones, feeding and leading.

#include "../../Bot.hpp"
#include "../../Actions/Moves/Table.hpp"
#include "../../Actions/ActionTask.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../../Actions/Slogs/FeedAway.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Paramites/ParamiteAside.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Use/Sequence.hpp"
#include "../../Actions/Use/StepOn.hpp"
#include "../../Run/BotHelpers.hpp"

#include <algorithm>
#include <cstdlib>

namespace Bot {

// Lead a blind Mudokon out from under a drill, down to the portal's floor, or to a cell.
std::unique_ptr<Task> Bot::LeadABlindMudokonOutFromUnderADrill(const DomainStep& step)
{
    auto lead = std::make_unique<RescueTask>(step.mEntity, step.mOther);
    // (mEdge 0: no drill, down to the portal's floor only, Domain's BlindWheelCrews)
    // (mEdge below 0: to the cell -(mEdge + 1) only, Domain's BlindSlogEscorts)
    if (step.mEdge == 0)
    {
        lead->LeadDownOnly();
    }
    else if (step.mEdge < 0)
    {
        lead->LeadTo(-(step.mEdge + 1));
    }
    else
    {
        lead->LeadOffDrill(static_cast<u32>(step.mEdge));
    }
    return lead;
}

// Throw bones onto the Slogs' floor, away from their stretch, so that the Slogs after him go for them.
std::unique_ptr<Task> Bot::ThrowBonesToDrawTheSlogsOffTheirStretch(const DomainStep& step)
{
    // (anywhere on the floor of his screen: where it comes down was worked out when the throw was chosen)
    const Entity* slog = mWorld.Find(step.mEntity);
    const NavNode& at = mKnow->mNav.Nodes()[step.mEdge];
    const s32 camW = mKnow->mNav.Input().mCamW;
    const s32 left = camW > 0 ? (at.mX / camW) * camW : at.mX - 300;
    const s32 waitAt = static_cast<s32>(step.mOther >> 8);
    // (the Slogs' floor: the one he waits on, or the nearest one of theirs under where he waits)
    const auto FloorUnder = [&](s32 node)
    {
        const NavNode& n = mKnow->mNav.Nodes()[node];
        s32 y = n.mY;
        for (const World::SlogFloor& floor : mWorld.mSlogFloors)
        {
            if (floor.mHalf == n.mHalf && n.mX >= floor.mX1 && n.mX <= floor.mX2 && floor.mFloorY >= n.mY - 10 && floor.mFloorY <= n.mY + 200)
            {
                y = floor.mFloorY;
            }
        }
        return y;
    };
    return std::make_unique<FeedAwayTask>(left, left + (camW > 0 ? camW - 1 : 600), slog ? slog->mInputs[4] : FloorUnder(waitAt), step.mEdge, step.mOther & 255, waitAt);
}

// Step on a plate, with the Paramites waiting at the gates it opens set aside first.
std::unique_ptr<Task> Bot::StepOnAPlate(const Domain& domain, const Goap::Action& action, const DomainStep& step)
{
    auto stepOn = std::make_unique<StepOnTask>(step.mEntity, step.mEdge, step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : -1);
    // Out over a plate that opens gates with Paramites waiting outside them, two or more, one on the way
    // on: that one taken off to the far end of its floor first (ParamiteAsideTask), from in here where they
    // can't get at him, with the chant free for it
    const Entity* plate = mWorld.Find(step.mEntity);
    s32 dir = 0;
    for (std::size_t i = 1; plate && dir == 0 && i < mKeptPlan.size(); i++)
    {
        for (const Goap::Action& other : domain.mActions)
        {
            const DomainStep& st = domain.mSteps[other.mTag];
            if (other.mName == mKeptPlan[i] && st.mKind == StepKind::eCross && st.mEdge >= 0)
            {
                dir = mKnow->mNav.Edges()[st.mEdge].mLeft ? -1 : 1;
                break;
            }
        }
    }
    if (plate && dir != 0 && mIsAe && !mWorld.mInvisCharge && !mWorld.mInvisible && !mWorld.mShrykull && step.mEdge >= 0)
    {
        if (std::unique_ptr<Task> aside = ParamitesAtTheGatesAreSetAside(action, step, plate, dir, stepOn))
        {
            return aside;
        }
    }
    return stepOn;
}

// Paramites wait at the gates the plate opens, one on the way on: that one is taken off to the end of its floor first.
std::unique_ptr<Task> Bot::ParamitesAtTheGatesAreSetAside(const Goap::Action& action, const DomainStep& step, const Entity* plate, s32 dir, std::unique_ptr<StepOnTask>& stepOn)
{
    const NavGraph& nav = mKnow->mNav;
    const NavNode& on = nav.Nodes()[step.mEdge];
    s32 out = 0;
    bool ahead = false;
    // (only a step that opens them: the one in, that shuts them, is no matter)
    bool opens = false;
    for (const ParamiteAt& p : mWorld.mParamites)
    {
        const s32 at = p.mPossessed || p.Hidden() || p.mHalf != on.mHalf ? -1 : nav.NodeAt(p.mX, p.mY, p.mHalf, 30);
        if (at < 0 || nav.Nodes()[at].mLine != on.mLine || std::abs(p.mX - on.mX) > 10 * NavGraph::GridStep(on.mHalf))
        {
            continue;
        }
        bool gated = false;
        for (const NavFeature& g : nav.Input().mFeatures)
        {
            const s32 gx = (g.mX1 + g.mX2) / 2;
            gated = gated || (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == plate->mSwitch && gx > std::min(p.mX, on.mX) && gx < std::max(p.mX, on.mX));
        }
        if (gated)
        {
            out++;
            ahead = ahead || (p.mX - on.mX) * dir > 0;
        }
    }
    for (const NavFeature& g : nav.Input().mFeatures)
    {
        opens = opens || (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == plate->mSwitch && step.mOther != 0 && static_cast<s32>(step.mOther) - 1 == (g.mStartClosed ? 1 : 0));
    }
    if (out >= 2 && ahead && opens)
    {
        Log("Paramites wait at the gates the plate opens, one on the way on: that one off to the end of its floor first");
        return std::make_unique<SequenceTask>(action.mName, std::make_unique<ParamiteAsideTask>(dir), std::move(stepOn));
    }
    return nullptr;
}

// Into a zone that sets a switch, after a run up to its ledge where the plan has one.
std::unique_ptr<Task> Bot::WalkIntoATriggerZone(const Goap::Action& action, const DomainStep& step)
{
    // (AO: first at a run through a Slog's zone to the ledge of this one and up, Domain's ZoneSlogRunIns)
    // (a refuge run, with no take-over after it: Domain's ZoneSlogRunIns, mEntity 0 and no mTarget)
    if (step.mRunIn > 0 && step.mTarget == 0)
    {
        mRunInTaken = {mAbe.mLevel * 1000 + mAbe.mPath, step.mRunIn};
        const s32 from = step.mRunFrom - 1;
        // (any cell of that floor from there on to the take-off will do to set off from: in by a portal onto the zone he is on it already,
        // and a walk back to where it begins is a walk toward the Slog. The Stock Yards' path 4, in at 340,1276 by portal 2006: sneaked
        // back to 315 and bitten as he ran.)
        const NavGraph* graph = &mKnow->mNav;
        const s32 jump = step.mRunIn - 1;
        auto go = std::make_unique<GoToTask>(action.mName, [from, jump, graph](s32 n) { return Bot::ZoneRunStartCell(*graph, from, jump, n); });
        return std::make_unique<SequenceTask>(action.mName, std::move(go), MakeRunJumpUpTask(step.mRunIn - 1));
    }
    if (step.mRunIn > 0)
    {
        mRunInTaken = {mAbe.mLevel * 1000 + mAbe.mPath, step.mRunIn};
        DomainStep inner = step;
        inner.mRunIn = 0;
        const s32 from = step.mRunFrom - 1;
        auto go = std::make_unique<GoToTask>(action.mName, [from](s32 n) { return n == from; });
        auto run = std::make_unique<SequenceTask>(action.mName, MakeRunJumpUpTask(step.mRunIn - 1), ZoneTask(action, inner));
        return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(run));
    }
    return ZoneTask(action, step);
}

} // namespace Bot
