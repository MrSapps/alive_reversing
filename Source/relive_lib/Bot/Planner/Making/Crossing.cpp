// A crossing: the ways of getting over an edge that are not the plain walk.

#include "../../Bot.hpp"
#include "../../Actions/ActionTask.hpp"
#include "../../BeatWay.hpp"
#include "../../../logger.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabFight.hpp"
#include "../../Actions/Scrabs/ScrabLure.hpp"
#include "../../Actions/Scrabs/ScrabPortal.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Use/Sequence.hpp"
#include "../../Run/BotHelpers.hpp"

#include <algorithm>
#include <cstdlib>

namespace Bot {

// A crossing: the cheapest of the ways below that fit the edge, else a walk to the cell it ends at.
std::unique_ptr<Task> Bot::CrossTheEdge(const Domain& domain, const Goap::Action& action, const DomainStep& step)
{
    // (or the cell past the Scrab's reach that a crossing onto its floor makes for)
    s32 to = step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : mKnow->mNav.Edges()[step.mEdge].mTo;
    if (std::unique_ptr<Task> drop = GoDownByTheHoistWhereASligWalksUnder(action, step, to))
    {
        return drop;
    }
    if (std::unique_ptr<Task> portal = GoIntoABirdPortalOnAScrabsFloor(action, step))
    {
        return portal;
    }
    // AO: up into the zone that drops web Paramites onto the ledge: hung from it until they have run off past him
    if (step.mOther == 0 && Domain::ParamiteWebHoist(mKnow->mNav, mWorld, mKnow->mNav.Edges()[step.mEdge]))
    {
        return std::make_unique<SequenceTask>(action.mName, std::make_unique<ScrabLureTask>(to, true), std::make_unique<GoToTask>(action.mName, [to](s32 node)
                                                                                                                                 { return node == to; }));
    }
    if (std::unique_ptr<Task> jumps = RunTheJumpsOneAfterAnother(domain, action, step))
    {
        return jumps;
    }
    if (std::unique_ptr<Task> hops = HopAfterHopAlongTheFloor(domain, action, step))
    {
        return hops;
    }
    JoinTheCrossingsThatFollowInOneRun(domain, action, step, to);
    // (AO: past a cell in the gap at a screen's edge, PastScreenGap. Not through ScrabWaryTask and the rest, which go
    // for the cell itself.)
    if (step.mOther == 0)
    {
        to = PastScreenGap(to, true);
    }
    // (AE, saving them: one that ends under a drill at work: on past the drills, PastRunningDrills)
    if (step.mOther == 0 && to >= 0)
    {
        to = PastRunningDrills(to, mKnow->mNav.Nodes()[mKnow->mNav.Edges()[step.mEdge].mFrom].mX);
    }
    if (std::unique_ptr<Task> fight = FightTheScrabsOfTheFloorFirst(to))
    {
        return fight;
    }
    if (std::unique_ptr<Task> timed = TimeTheWayPastTheScrabs(domain, action, step, to))
    {
        return timed;
    }
    if (std::unique_ptr<Task> over = GoOverAScreensEdge(domain, action, step, to))
    {
        return over;
    }
    std::function<bool(s32)> goal = GoalOfTheCrossing(domain, action, step, to);
    const bool landing = EndWhereTheBirdPortalLetsHimOut(domain, action, step, goal);
    s32 errandHang = -1;
    std::unique_ptr<Task> greeting = HoistUpThatAGreetingFollows(domain, action, step, errandHang);
    if (!mIsAe && step.mOther == 0 && BeatWayTask::Wanted(*this, to))
    {
        auto way = std::make_unique<BeatWayTask>(action.mName, to, std::move(greeting));
        if (landing)
        {
            way->AlsoDoneWhere(goal);
        }
        way->ErrandHang(errandHang);
        return way;
    }
    auto go = std::make_unique<GoToTask>(action.mName, goal);
    if (errandHang >= 0)
    {
        go->ErrandHang(errandHang);
        return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(greeting));
    }
    return go;
}

// A fall onto a floor an awake Slig walks: gone by the hoist down instead (AE, saving them, in the Brewery).
std::unique_ptr<Task> Bot::GoDownByTheHoistWhereASligWalksUnder(const Goap::Action& action, const DomainStep& step, s32 to)
{
    // AE, saving them, in the Brewery: a fall down onto a floor an awake Slig walks on that screen, from where there is
    // a hoist down onto that floor too, is gone by the hoist: hung, the drop is timed to its back and he steps into the
    // shadow beside (GoToTask::HoistDownStep). Zulag 9's sixth level, "lower yourself over the edge when the Slig is
    // facing right, drop and immediately sneak one step forward to the shadow": walked off at 512,1660 to 487 by the
    // fall, the walk's first step was heard (Abe's Motion_6_WalkBegin) and it turned and shot him as he landed,
    // s22/brew/z9u.
    if (step.mOther == 0 && mIsAe && SavesMudokons() && mWorld.mBrewery && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eFall)
    {
        const NavGraph& nav = mKnow->mNav;
        const NavNode& from = nav.Nodes()[nav.Edges()[step.mEdge].mFrom];
        const NavNode& onto = nav.Nodes()[to];
        bool walked = false;
        for (const SligAt& s : mWorld.mSligs)
        {
            walked = walked || (!s.mAsleep && !s.mPossessed && s.mHalf == onto.mHalf && std::abs(s.mY - onto.mY) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(onto.mX, onto.mY - 5));
        }
        for (s32 k = 0; walked && k < from.mEdgeCount; k++)
        {
            const NavEdge& h = nav.Edges()[from.mFirstEdge + k];
            if (h.mKind == EdgeKind::eHoistDown && nav.Nodes()[h.mTo].mLine == onto.mLine && std::abs(nav.Nodes()[h.mTo].mX - onto.mX) <= 2 * NavGraph::GridStep(onto.mHalf))
            {
                Log("a Slig walks the floor under " + std::to_string(from.mX) + "," + std::to_string(from.mY) + ": down by the hoist to " + std::to_string(nav.Nodes()[h.mTo].mX) + ", not the fall");
                // (and done there, or in the shadow beside it that he steps into: not back out of it to where the fall
                // lands)
                std::vector<bool> goal(nav.Nodes().size(), false);
                const NavNode& land = nav.Nodes()[h.mTo];
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& c = nav.Nodes()[n];
                    goal[n] = static_cast<s32>(n) == h.mTo || ((c.mHidden || c.mHiddenStill) && c.mLine == land.mLine && std::abs(c.mX - land.mX) <= 2 * NavGraph::GridStep(land.mHalf));
                }
                // (timed by HoistDownStep, to its back at the near end of its beat: not also held up until it no longer
                // faces the landing, which is that same moment gone by. Waited for so, he went down 4,000 frames on at
                // whatever moment the waits ran out, z9_54.)
                auto go = std::make_unique<GoToTask>(action.mName, [goal](s32 n)
                                                     { return n >= 0 && n < static_cast<s32>(goal.size()) && goal[n]; });
                go->SetDropTimed();
                return go;
            }
        }
    }
    return nullptr;
}

// A bird portal on the floors of a Scrab (AE, saving them): by the wells, or a dash in from a ledge.
std::unique_ptr<Task> Bot::GoIntoABirdPortalOnAScrabsFloor(const Goap::Action& action, const DomainStep& step)
{
    // AE, a run that saves Mudokons: into a bird portal on the floors of a Scrab that strikes at once, by the wells
    // that loop there (ScrabPortalTask, the Mudanchee vault's path 2, Secret 15), or on a loose Scrab's floor, from a
    // ledge over it: down behind the Scrab as it walks off and a running jump in (ScrabPortalDashTask, the Mudanchee
    // hub's Secret 13). Either way a secret: no saves in it, given up after a few deaths (mSecretPortal).
    if (step.mOther == 0 && mIsAe && SavesMudokons() && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal)
    {
        ScrabPortalTask::Dash wells;
        std::string why;
        if (!ScrabPortalTask::Find(*this, step.mEdge, wells, why))
        {
            Log("not by the wells into the bird portal: " + why);
        }
        else
        {
            Log("the bird portal at " + std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[step.mEdge].mFrom].mX) + " is on the floors of Scrab #" + std::to_string(wells.mScrab) + ": by the wells");
            // (the Mudokons only had through it: the ones on its far screen's column, from its screen down, but
            // not on his: the Mudanchee vault's path 2, cameras 6 and 7. By the nav they were got to neither
            // way: their gates are shut.)
            if (mSecretPortal < 0 && IntoSecret(step.mEdge, true))
            {
                mSecretByWells = true;
                mSecretDoorSave = mCheckpoints.empty() || mCheckpoints.back().mPathKey != mSecretPath;
                mSecretDoorX = mAbe.mX;
                mSecretDoorY = mAbe.mY;
                mSecretDoorFrame = mAbe.mFrame;
            }
            return std::make_unique<ScrabPortalTask>(wells);
        }
        ScrabPortalDashTask::Dash dash;
        if (ScrabPortalDashTask::Find(*this, step.mEdge, dash))
        {
            if (mSecretPortal < 0)
            {
                IntoSecret(step.mEdge, true);
            }
            return std::make_unique<ScrabPortalDashTask>(action.mName, dash);
        }
    }
    return nullptr;
}

// Running jumps one after another with a mine about to come after him: all in one go.
std::unique_ptr<Task> Bot::RunTheJumpsOneAfterAnother(const Domain& domain, const Goap::Action& action, const DomainStep& step)
{
    // (running jumps the same way one after another, with a mine the way sets going after him: in one go, at a run
    // through all of them with no stop, GoToTask::ChainJumps. Scrabania's path 7 on the beast: "keep running and
    // jump the gap and jump again over the second gap with the mines".)
    if (step.mOther == 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eRunJump && (!mBombCycle.Sleepers().empty() || mBombCycle.Chasing()) && !mKeptPlan.empty() && mKeptPlan[0] == action.mName)
    {
        const NavGraph& nav = mKnow->mNav;
        const NavEdge& jump = nav.Edges()[step.mEdge];
        s32 last = jump.mTo;
        for (std::size_t i = 1; i < mKeptPlan.size(); i++)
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
            if (!next || next->mKind != StepKind::eCross || next->mOther != 0 || next->mEdge < 0 || nav.Edges()[next->mEdge].mKind != EdgeKind::eRunJump ||
                nav.Edges()[next->mEdge].mLeft != jump.mLeft)
            {
                break;
            }
            last = nav.Edges()[next->mEdge].mTo;
        }
        if (last != jump.mTo)
        {
            Log("running jumps one after another with a mine about to come after him: in one go, to " + std::to_string(nav.Nodes()[last].mX) + "," + std::to_string(nav.Nodes()[last].mY));
            // (AO: or come down further on that way, at its height, within a screen: the run held over the last landing takes
            // him on, and back to the end cell was back into the mine after him. Scrabania's path 7 on the beast: on past
            // 3687 over the screen's edge to 4436, he turned back for 3687 and the mine of 98 had him at 4430.)
            const bool on = !mIsAe;
            const s32 lastX = nav.Nodes()[last].mX;
            const s32 lastY = nav.Nodes()[last].mY;
            const bool left = jump.mLeft;
            const NavGraph* graph = &nav;
            return std::make_unique<GoToTask>(action.mName, [last, on, lastX, lastY, left, graph](s32 node)
                                              {
                                                  const NavNode& n = graph->Nodes()[node];
                                                  return node == last || (on && n.mRide == graph->Nodes()[last].mRide && std::abs(n.mY - lastY) <= 10 &&
                                                                          (left ? lastX - n.mX : n.mX - lastX) > 0 && std::abs(n.mX - lastX) <= 1024);
                                              });
        }
    }
    return nullptr;
}

// Hops one after another along a floor: all in one go.
std::unique_ptr<Task> Bot::HopAfterHopAlongTheFloor(const Domain& domain, const Goap::Action& action, const DomainStep& step)
{
    // (hops the same way along a floor one after another: in one go, held on through them, HopStep)
    if (step.mOther == 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eHop && !mKeptPlan.empty() && mKeptPlan[0] == action.mName)
    {
        const NavGraph& nav = mKnow->mNav;
        const NavEdge& hop = nav.Edges()[step.mEdge];
        s32 last = hop.mTo;
        for (std::size_t i = 1; i < mKeptPlan.size(); i++)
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
            if (!next || next->mKind != StepKind::eCross || next->mOther != 0 || next->mEdge < 0)
            {
                break;
            }
            const NavEdge& e = nav.Edges()[next->mEdge];
            if (e.mKind != EdgeKind::eHop || e.mLeft != hop.mLeft || e.mFrom != last || nav.Nodes()[e.mTo].mLine != nav.Nodes()[hop.mFrom].mLine)
            {
                break;
            }
            last = e.mTo;
        }
        if (last != hop.mTo)
        {
            Log("hop after hop along the floor: in one go, to " + std::to_string(nav.Nodes()[last].mX) + "," + std::to_string(nav.Nodes()[last].mY));
            return std::make_unique<GoToTask>(action.mName, [last](s32 node)
                                              { return node == last; });
        }
    }
    return nullptr;
}

// AO: more than one Scrab on the floor the way leads over: the one on his screen is set on the next first.
std::unique_ptr<Task> Bot::FightTheScrabsOfTheFloorFirst(s32 to)
{
    if (!mIsAe)
    {
        ScrabFightTask::Fight fight;
        s32& fights = mScrabFights[{mAbe.mLevel, mAbe.mPath}];
        if (fights < kScrabFights && ScrabFightTask::Find(*this, to, fight))
        {
            fights++;
            return std::make_unique<ScrabFightTask>(fight);
        }
    }
    return nullptr;
}

} // namespace Bot
