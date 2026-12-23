// What decides how a crossing is walked: the run on through the crossings that follow, the Scrabs on the way, the goal.

#include "../../Bot.hpp"
#include "../../Actions/ActionTask.hpp"
#include "../../../logger.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Mudokons/GreetOff.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Scrabs/ScrabWellLure.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../Run/BotHelpers.hpp"

#include <algorithm>
#include <cstdlib>

namespace Bot {

// Crossings that follow, gone through in one run when he is hunted or in a hurry: the end moves on to the last of them.
void Bot::JoinTheCrossingsThatFollowInOneRun(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32& to)
{
    // In a hurry (a bone's worth of time among Slogs, a door that shuts): the crossings that follow this one
    // in the plan are gone through in one, to the far end of the last. Stopped at each he walks: a run
    // wants a few cells to get going. (Terminal 4's cage: the gate by the lever is two crossings a cell
    // apart, then the hoist; walked, the Slogs had him under it.)
    // (at a run from Slogs the same)
    // (and so are the ones that follow a crossing that ends where there is no stopping: on a trap door an
    // angry Mudokon's lever opens again and again, or by an electric wall it turns on. Zulag 6's top floor:
    // through the wall at 900, over the doors of 925..1026 and down through them, stopped at 912 between
    // wall and doors, he was got as the wall came on.)
    const bool noStop = NoStopAt(to);
    // (and once chased in this path by what hunts him on its floor, a pack of Paramites: in one run, a stop at
    // each is where they get him. The second Mudomo vault: from the well at 1687,480 to the plate by the lock
    // at 1312, walked a cell at a time past the two Paramites there, twelve deaths.)
    const bool hunted = RecentlyChased();
    if ((TimedRunOn() || mWorld.mFleeing || noStop || hunted) && step.mOther == 0 && !mKeptPlan.empty() && mKeptPlan[0] == action.mName && (mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eWalk || mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eRoll))
    {
        std::size_t i = 1;
        for (; i < mKeptPlan.size() && mKeptPlan[i].rfind("Cross ", 0) == 0 && (TimedRunOn() || mWorld.mFleeing || hunted || NoStopAt(to)); i++)
        {
            const DomainStep* next = nullptr;
            for (const Goap::Action& other : domain.mActions)
            {
                if (other.mName == mKeptPlan[i])
                {
                    next = &domain.mSteps[other.mTag];
                    break;
                }
            }
            if (!next || next->mKind != StepKind::eCross || next->mOther != 0)
            {
                break;
            }
            to = mKnow->mNav.Edges()[next->mEdge].mTo;
        }
        // (and on to the cell a lever or ring is used from, where that is next and on along the same floor
        // the same way: one run, not two short walks. Zulag 7's first pen: from where the second bone was
        // thrown out through the gate to its ring, four cells and four, walked, and the Slog had eaten.)
        const s32 dir = mKnow->mNav.Edges()[step.mEdge].mLeft ? -1 : 1;
    ContinueOntoThePlateSteppedOnNext(domain, hunted, i, dir, to);
    ContinueOntoTheLeverUsedNext(domain, i, dir, to);
    }
}

// Hunted: on onto the plate that is stepped on next, where that is along the same floor the same way.
void Bot::ContinueOntoThePlateSteppedOnNext(const Domain& domain, bool hunted, std::size_t i, s32 dir, s32& to)
{
        // (hunted, on onto the plate that is stepped on next, where that is along the same floor the same way:
        // "stop on the first pressure plate beside the Ghost Lock to trap them outside")
        if (hunted && i < mKeptPlan.size() && mKeptPlan[i].rfind("Step on ", 0) == 0)
        {
            for (const Goap::Action& other : domain.mActions)
            {
                const DomainStep& onIt = domain.mSteps[other.mTag];
                if (other.mName != mKeptPlan[i] || onIt.mKind != StepKind::eStepOn || onIt.mEdge < 0)
                {
                    continue;
                }
                const NavNode& end = mKnow->mNav.Nodes()[to];
                const NavNode& plateAt = mKnow->mNav.Nodes()[onIt.mEdge];
                std::vector<s32> way;
                bool flat = plateAt.mHalf == end.mHalf && std::abs(plateAt.mY - end.mY) <= 10 && (plateAt.mX - end.mX) * dir > 0 && mKnow->mNav.FindPath(to, onIt.mEdge, EdgeCostFn(), way);
                for (const s32 e : way)
                {
                    flat = flat && mKnow->mNav.Edges()[e].mKind == EdgeKind::eWalk && mKnow->mNav.Edges()[e].mLeft == (dir < 0);
                }
                if (flat)
                {
                    to = onIt.mEdge;
                }
                break;
            }
        }
}

// On to the cell a lever is used from, where that is next and along the same floor the same way.
void Bot::ContinueOntoTheLeverUsedNext(const Domain& domain, std::size_t i, s32 dir, s32& to)
{
        if (BoneRunOn() && i < mKeptPlan.size() && mKeptPlan[i].rfind("Use ", 0) == 0)
        {
            for (const Goap::Action& other : domain.mActions)
            {
                const DomainStep& use = domain.mSteps[other.mTag];
                const Entity* thing = other.mName == mKeptPlan[i] && use.mKind == StepKind::eUse ? mWorld.Find(use.mEntity) : nullptr;
                const s32 at = thing ? Domain::UseNode(mKnow->mNav, *thing, nullptr) : -1;
                if (at < 0)
                {
                    continue;
                }
                const NavNode& end = mKnow->mNav.Nodes()[to];
                const NavNode& lever = mKnow->mNav.Nodes()[at];
                std::vector<s32> way;
                bool flat = lever.mHalf == end.mHalf && std::abs(lever.mY - end.mY) <= 10 && (lever.mX - end.mX) * dir > 0 && mKnow->mNav.FindPath(to, at, EdgeCostFn(), way);
                for (const s32 e : way)
                {
                    flat = flat && mKnow->mNav.Edges()[e].mKind == EdgeKind::eWalk && mKnow->mNav.Edges()[e].mLeft == (dir < 0);
                }
                if (flat)
                {
                    to = at;
                }
                break;
            }
        }
}

// A Scrab on the way: timed against it, led away by a well, or run past (AO).
std::unique_ptr<Task> Bot::TimeTheWayPastTheScrabs(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32 to)
{
    std::string note;
    bool wary = ScrabWaryTask::Wanted(*this, to, 0, &note, step.mOther != 0);
    // (with Fleeches awake a Scrab's floor is not waited at, unless there is no other way at all)
    if (!wary && step.mOther == 0 && AbeNode() >= 0)
    {
        std::vector<s32> plain;
        if (!mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(), plain))
        {
            wary = ScrabWaryTask::Wanted(*this, to, 0, &note, true);
        }
    }
    if (!note.empty())
    {
        Log(note + (wary ? "" : ": not enough, so by the old way"));
    }
    // (AO: a Scrab on a ledge over the way that comes down after him: no waiting for a moment it is far off, a
    // run without a stop to where it can't get at him. The Scrabs' nest: "Run to the right. Keep running and jump
    // the gap in this room and the gap in the middle of the next and jump to the ledge on the right and climb up.")
    // (not where a stretch of a Scrab's floor on the way is timed: path 5's, after its Scrabs are lured down)
    ScrabWellLureTask::Lure lure;
    if (!mIsAe && ScrabWellLureTask::FindDash(*this, to, lure) && (!wary || lure.mJumper))
    {
        return std::make_unique<ScrabWellLureTask>(lure);
    }
    if (wary)
    {
        return std::make_unique<ScrabWaryTask>(action.mName, to, 0, 0);
    }
    // (AO: past a Scrab that sees him on the way, with a well behind him that throws him back past it: it is led
    // away to the well first, ScrabWellLureTask)
    // (AO: no way but over a Scrab's floor and none of the above for it: over it at a run. The Scrabs' nest, up
    // from its safe zone at 3612: "jump up to the elevator and ride it to the top. Run to the right as a Scrab moves
    // in from the shadows on the left".)
    if (!mIsAe && !wary && AbeNode() >= 0)
    {
        std::vector<s32> plain;
        std::vector<s32> past;
        if (!mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(), plain) && mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(true), past) && !ScrabWellLureTask::Find(*this, to, lure))
        {
            Log("no way but over a Scrab's floor: at a run");
            auto go = std::make_unique<GoToTask>(action.mName, GoToTask::CellGoal(mKnow->mNav, to, &domain.mRegions));
            go->SetHurry(true);
            go->SetPastScrabs(true);
            return go;
        }
    }
    if (!mIsAe && ScrabWellLureTask::Find(*this, to, lure))
    {
        Log("a Scrab on the way at " + std::to_string(mKnow->mNav.Nodes()[lure.mEntry].mX) + ", a well behind at " + std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[lure.mWell].mFrom].mX) + " that throws him back past it: it is led away to that first");
        return std::make_unique<ScrabWellLureTask>(lure);
    }
    return nullptr;
}

// AO: a cell by a screen's edge, gone to over that edge from the screen before.
std::unique_ptr<Task> Bot::GoOverAScreensEdge(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32 to)
{
    // (AO: a cell by a screen's edge gone to over that edge from the screen before: only a cell of its region on its own
    // screen will do. CellGoal takes the cell across the edge as good, which is the one he stands in then, so the
    // crossing was made at once, over and over, 8 times a frame. The Paramonian Temple's path 1, 1639 -> 2288.)
    if (!mIsAe && step.mOther == 0 && AbeNode() >= 0 && to >= 0 && to < static_cast<s32>(domain.mRegions.size()) && mKnow->mNav.AtScreenEdge(to))
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 at = AbeNode();
        const s32 toCam = nav.CameraOf(nav.Nodes()[to].mX, nav.Nodes()[to].mY - 5);
        bool over = false;
        for (s32 k = nav.Nodes()[at].mFirstEdge; k < nav.Nodes()[at].mFirstEdge + nav.Nodes()[at].mEdgeCount; k++)
        {
            over = over || (nav.Edges()[k].mKind == EdgeKind::eWalk && nav.Edges()[k].mTo == to);
        }
        if (over && nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5) != toCam)
        {
            std::vector<bool> goal(nav.Nodes().size(), false);
            for (std::size_t n = 0; n < nav.Nodes().size() && n < domain.mRegions.size(); n++)
            {
                goal[n] = domain.mRegions[n] == domain.mRegions[to] && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == toCam;
            }
            return std::make_unique<GoToTask>(action.mName, [goal](s32 n)
                                              { return n >= 0 && n < static_cast<s32>(goal.size()) && goal[n]; });
        }
    }
    return nullptr;
}

// The cells the crossing counts as done on.
std::function<bool(s32)> Bot::GoalOfTheCrossing(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32 to)
{
    // (AO: past Sligs whose beats go from screen to screen, once one of them has been run from: from shadow to shadow,
    // timed by their beats. The Rupture Farms return's hub, the walk 1264,316 -> 615,319 past the Slig of 1364.)
    // (AO: not where the cell he stands in already meets the goal though it is of another region than where the
    // crossing ends: done at once, and planned again, over and over in the same frame for good. The Stock Yards'
    // path 4, camera 6: "Cross hop 1314,215->615,218", stood at 1314 by the screen's edge, 33,000 frames. Any cell of
    // that region then.)
    std::function<bool(s32)> goal = GoToTask::CellGoal(mKnow->mNav, to, &domain.mRegions, AbeNode());
    const s32 here = AbeNode();
    if (!mIsAe && step.mOther == 0 && here >= 0 && to >= 0 && goal(here) && here < static_cast<s32>(domain.mRegions.size()) && to < static_cast<s32>(domain.mRegions.size()) &&
        domain.mRegions[here] != domain.mRegions[to])
    {
        Log("the cell he stands in is taken for the end of " + action.mName + ", but is of another region: to that region's cells");
        const std::vector<s32> regions = domain.mRegions;
        const s32 region = regions[to];
        goal = [regions, region](s32 n)
        {
            return n >= 0 && n < static_cast<s32>(regions.size()) && regions[n] == region;
        };
    }
    // (AO: through a bird portal, any cell within two of where it is built to let him out on that floor: it lets him out 25 off the cell
    // the graph has, and the walk on to that cell was a walk toward whatever he came in beside. The Stock Yards' path 4, in at 340,1276
    // by the portal of 315 with the Slog of 279 about to wake: sneaked back to 315, bitten as he ran from there.)
    // (only with a danger at the landing, an awake or waking Slog on its floor within reach (DangerAtLanding): that is what the walk back
    // to the graph cell was bitten in. Otherwise the walk is made, and the next step starts from the cell the graph has: a doves round trip
    // planned from a cell 76 off a bird portal killed him on the Scrabanian Temple's path 1.)
    if (!mIsAe && step.mOther == 0 && step.mEdge >= 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal && to >= 0 && DangerAtLanding(mKnow->mNav, mWorld.mSlogs, to))
    {
        const NavGraph* graph = &mKnow->mNav;
        const s32 destNode = to;
        const std::function<bool(s32)> inner = goal;
        goal = [inner, destNode, graph](s32 n) { return inner(n) || Bot::NearPortalLanding(*graph, destNode, n); };
    }
    return goal;
}

// AO, saving them: through a bird portal, done where it lets him out. True when the goal was changed so.
bool Bot::EndWhereTheBirdPortalLetsHimOut(const Domain& domain, const Goap::Action& action, const DomainStep& step, std::function<bool(s32)>& goal)
{
    bool landing = false;
    // (AO, saving them: through a bird portal, done where it lets him out where that is where the next crossing of the plan
    // starts, or with an awake Slig on the landing's screen: PortalLandingGoal)
    if (!mIsAe && SavesMudokons() && step.mOther == 0 && step.mEdge >= 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal && !mKeptPlan.empty() &&
        mKeptPlan[0] == action.mName)
    {
        s32 nextEdge = -1;
        for (const Goap::Action& other : domain.mActions)
        {
            const DomainStep& st = domain.mSteps[other.mTag];
            if (mKeptPlan.size() >= 2 && other.mName == mKeptPlan[1] && st.mKind == StepKind::eCross && st.mOther == 0 && st.mEdge >= 0)
            {
                nextEdge = st.mEdge;
                break;
            }
            // (or a take-over from a rim he is hung under, waited for there: the hop that hangs him there starts the crossing)
            if (mKeptPlan.size() >= 2 && other.mName == mKeptPlan[1] && st.mKind == StepKind::eBurstSlig && st.mWindow && st.mEdge >= 0)
            {
                const NavGraph& nav = mKnow->mNav;
                for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()) && nextEdge < 0; i++)
                {
                    const NavEdge& e = nav.Edges()[i];
                    nextEdge = e.mTo == st.mEdge && e.mKind == EdgeKind::eHop && GoToTask::CatchesLedge(nav, e) ? i : -1;
                }
                break;
            }
        }
        const NavGraph& pnav = mKnow->mNav;
        const NavNode& land = pnav.Nodes()[pnav.Edges()[step.mEdge].mTo];
        const s32 landCam = pnav.CameraOf(land.mX, land.mY - 5);
        bool watched = false;
        // (a Slig on his screen that looks at the landing: on the landing's own floor, or one of the background that shoots into the foreground,
        // which looks at any floor. One on a floor far under the ledge does not: the Scrabanian Temple's path 1, Slig#7000 on 318 under the
        // portal's landing on 213, the walk on from 1539 to the cell of 1589 was cut short by it, and with it the doves' round trip)
        for (const SligAt& s : mWorld.mSligs)
        {
            watched = watched || (!s.mAsleep && !s.mPossessed && pnav.CameraOf(s.mX, s.mY - 5) == landCam && GoToTask::SligWatchesLanding(s.mZShoot, s.mY, land.mY, land.mHalf));
        }
        // (and one of the map's not seen yet, its screen not loaded: asleep or not by its TLV; not a spawner's, none there yet)
        for (const Entity& ent : mWorld.mEntities)
        {
            watched = watched || (ent.mKind == EntityKind::eSlig && !ent.mGone && ent.mSwitch <= 1 && ent.mState != 1 && pnav.CameraOf(ent.CentreX(), ent.mY2 - 5) == landCam &&
                                  GoToTask::SligWatchesLanding(ent.mHalf && ent.mInputs[7] == 1, ent.mY2, land.mY, land.mHalf));
        }
        goal = GoToTask::PortalLandingGoal(pnav, step.mEdge, nextEdge, goal, watched);
        landing = true;
    }
    return landing;
}

// AO, saving them: a hoist up that a greeting from its end follows: the greeting, once he hangs at its start.
std::unique_ptr<Task> Bot::HoistUpThatAGreetingFollows(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32& errandHang)
{
    // (the way past the Sligs' beats ends where the crossing does: where the portal lets him out and the next crossing starts as well,
    // not back at the cell the portal is drawn to. The Stock Yards' path 1: out at 4436 and walked back to 4386, in line of Slig#8007,
    // shot six times, then left for the path's end.)
    // (AO, saving them: a hoist up that a greeting from its end follows: made as any crossing, and once he hangs at its start the greeting
    // takes over from there, GreetOffTask: it times the climb and the way down by the Sligs' beats, which no crossing's hold does)
    std::unique_ptr<Task> greeting;
    mErrandHangNode = -1;
    mErrandAction.clear();
    mErrandHandedOver = false;
    if (!mIsAe && SavesMudokons() && step.mOther == 0 && step.mEdge >= 0 && mKeptPlan.size() >= 2 && mKeptPlan[0] == action.mName)
    {
        for (const Goap::Action& other : domain.mActions)
        {
            if (other.mName == mKeptPlan[1])
            {
                const DomainStep& next = domain.mSteps[other.mTag];
                errandHang = ErrandHangOf(mKnow->mNav, step.mEdge, &next);
                if (errandHang >= 0)
                {
                    greeting = std::make_unique<GreetOffTask>(next.mEntity, next.mEdge, next.mOther != 0 ? 1 : -1);
                    mErrandHangNode = errandHang;
                    mErrandAction = other.mName;
                }
                break;
            }
        }
    }
    return greeting;
}

} // namespace Bot
