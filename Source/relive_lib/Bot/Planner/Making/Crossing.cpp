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
    if (step.mOther == 0 && BeatWayTask::Wanted(*this, to))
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
    return nullptr;
}

// A bird portal on the floors of a Scrab (AE, saving them): by the wells, or a dash in from a ledge.
std::unique_ptr<Task> Bot::GoIntoABirdPortalOnAScrabsFloor(const Goap::Action& action, const DomainStep& step)
{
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
            const bool on = true;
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
    ScrabFightTask::Fight fight;
        s32& fights = mScrabFights[{mAbe.mLevel, mAbe.mPath}];
        if (fights < kScrabFights && ScrabFightTask::Find(*this, to, fight))
        {
            fights++;
            return std::make_unique<ScrabFightTask>(fight);
        }
    return nullptr;
}

} // namespace Bot
