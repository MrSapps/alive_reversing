#include <cmath>
#include "../TaskBase.hpp"
#include "ScrabWellLure.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

ScrabWellLureTask::~ScrabWellLureTask()
{
    if (mKept)
    {
        mKept->KeepTo({});
    }
    if (mLetGoBot)
    {
        mLetGoBot->LetGoOnScreenChange(false);
    }
}

bool ScrabWellLureTask::Find(const Bot& bot, s32 to, Lure& lure)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cur = bot.AbeNode();
    if (bot.IsAe() || cur < 0 || to < 0 || cur == to)
    {
        return false;
    }
    const NavGraph::EdgeCost cost = bot.EdgeCostFn(true);
    std::vector<s32> path;
    if (!nav.FindPath(cur, to, cost, path))
    {
        return false;
    }
    s32 bestLength = 0;
    bool found = false;
    // (those that wait before they strike as well)
    std::vector<Domain::LooseScrab> scrabs = Domain::LooseScrabs(world);
    for (const Domain::LooseScrab& waits : Domain::LooseScrabs(world, true))
    {
        scrabs.push_back(waits);
    }
    for (const Domain::LooseScrab& scrab : scrabs)
    {
        const s32 scale = scrab.mHalf ? 2 : 1;
        const s32 cam = nav.CameraOf(scrab.mX, scrab.mY - 5);
        // Where the way comes onto its floor on its screen, with it ahead
        std::size_t k = 0;
        s32 entry = -1;
        for (std::size_t i = 0; i < path.size() && entry < 0; i++)
        {
            const s32 n = nav.Edges()[path[i]].mTo;
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf == scrab.mHalf && std::abs(node.mY - scrab.mY) * scale <= 30 && nav.CameraOf(node.mX, node.mY - 5) == cam)
            {
                entry = n;
                k = i;
            }
        }
        if (entry < 0 || std::abs(nav.Nodes()[entry].mX - scrab.mX) * scale < 100)
        {
            continue;
        }
        const s32 dir = scrab.mX > nav.Nodes()[entry].mX ? 1 : -1;
        // The first place past it on the way that it can't get at
        s32 refuge = -1;
        bool past = false;
        for (std::size_t i = k; i < path.size() && refuge < 0; i++)
        {
            const NavNode& node = nav.Nodes()[nav.Edges()[path[i]].mTo];
            past = past || (node.mX - scrab.mX) * dir > 40 / scale || nav.CameraOf(node.mX, node.mY - 5) != cam;
            if (past && !Domain::ScrabReaches(nav, world, node.mX, node.mY, node.mHalf))
            {
                refuge = nav.Edges()[path[i]].mTo;
            }
        }
        if (refuge < 0)
        {
            continue;
        }
        // A well back the way he came, off its screen, that throws him back towards it some way
        for (std::size_t e = 0; e < nav.Edges().size(); e++)
        {
            const NavEdge& w = nav.Edges()[e];
            if (w.mKind != EdgeKind::eWell)
            {
                continue;
            }
            const NavNode& a = nav.Nodes()[w.mFrom];
            const NavNode& b = nav.Nodes()[w.mTo];
            if (a.mHalf != scrab.mHalf || nav.CameraOf(a.mX, a.mY - 5) == cam || (a.mX - nav.Nodes()[entry].mX) * dir >= 0 || (b.mX - a.mX) * dir * scale < 100)
            {
                continue;
            }
            std::vector<s32> back;
            std::vector<s32> on;
            if (!nav.FindPath(entry, w.mFrom, cost, back) || !nav.FindPath(w.mTo, refuge, cost, on))
            {
                continue;
            }
            // (not back by way of the well, nor up any way it can't follow on the way to it: it is to come after him)
            bool fair = true;
            for (const s32 x : on)
            {
                fair = fair && x != static_cast<s32>(e);
            }
            for (const s32 x : back)
            {
                const NavEdge& g = nav.Edges()[x];
                fair = fair && (g.mKind == EdgeKind::eWalk || g.mKind == EdgeKind::eHop || g.mKind == EdgeKind::eRunJump) && std::abs(nav.Nodes()[g.mTo].mY - scrab.mY) * scale <= 30;
            }
            const s32 length = static_cast<s32>(back.size() + on.size());
            if (!fair || (found && length >= bestLength))
            {
                continue;
            }
            found = true;
            bestLength = length;
            lure = Lure{};
            lure.mScrab = scrab.mId;
            lure.mEntry = entry;
            lure.mWell = static_cast<s32>(e);
            lure.mRefuge = refuge;
            lure.mTo = to;
            lure.mBack.insert(back.begin(), back.end());
            lure.mOn.insert(on.begin(), on.end());
        }
    }
    return found;
}

bool ScrabWellLureTask::CutsIn(Bot& bot)
{
    if (mPhase != 0)
    {
        return false;
    }
    const NavGraph& nav = bot.Nav();
    const NavNode& entry = nav.Nodes()[mLure.mEntry];
    return bot.Abe().mOnGround && std::abs(bot.Abe().mY - entry.mY) <= 10 && nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == nav.CameraOf(entry.mX, entry.mY - 5);
}

bool ScrabWellLureTask::FindDash(const Bot& bot, s32 to, Lure& lure)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cur = bot.AbeNode();
    if (bot.IsAe() || cur < 0 || to < 0 || cur == to)
    {
        return false;
    }
    // (by running jumps, not hops from a stand: the stop for one is where it has him)
    const NavGraph::EdgeCost all = bot.EdgeCostFn(true);
    const NavGraph* graph = &nav;
    const s32 wayDir = nav.Nodes()[to].mX > nav.Nodes()[cur].mX ? 1 : -1;
    const NavGraph::EdgeCost cost = [graph, all, wayDir](const NavEdge& e) -> s32
    {
        const s32 c = all(e);
        const NavNode& a = graph->Nodes()[e.mFrom];
        const NavNode& b = graph->Nodes()[e.mTo];
        // (and up a hoist with a running jump, not a stop under it: "jump again to grab another ledge and climb up to a
        // safe zone", the Scrabs' nest at 3612. One the way he goes: a jump back the way he came wants a stop, a turn and
        // a run-up with the Scrab behind him. The nest's camera 11, the jump from 7533 back up to the lever's ledge at
        // 7483: stopped at 7533 for it, the Scrab had him every time.)
        if (c >= 0 && e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && graph->Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist && e.mCost <= 402)
        {
            // (made cheap with a Scrab about by the edge costs too, Bot::EdgeCostFn: dear here all the same)
            return (b.mX - a.mX) * wayDir >= 0 ? 20 : c + 500;
        }
        return c >= 0 && e.mKind == EdgeKind::eHop && std::abs(b.mY - a.mY) <= 10 && std::abs(b.mX - a.mX) * (a.mHalf ? 2 : 1) >= 50 ? c + 300 : c;
    };
    std::vector<s32> path;
    if (!nav.FindPath(cur, to, cost, path))
    {
        return false;
    }
    std::vector<Domain::LooseScrab> scrabs = Domain::LooseScrabs(world);
    for (const Domain::LooseScrab& waits : Domain::LooseScrabs(world, true))
    {
        scrabs.push_back(waits);
    }
    for (const Domain::LooseScrab& scrab : scrabs)
    {
        const s32 scale = scrab.mHalf ? 2 : 1;
        // On a ledge over the way: some cell of it under the Scrab's floor, 60 to 150 below, near. Or one seen to jump
        // gaps after him, on the way's floor anywhere near: the nest's, down from its ledge and on after him.
        const bool jumper = bot.ScrabJumps(scrab.mId);
        std::size_t k = path.size();
        // (or on the floor of one that strikes at once already, near it, on its screen: the nest's camera 10 again, come
        // down onto it for the next thing to do)
        {
            const NavNode& here = nav.Nodes()[cur];
            if (scrab.mDelay < 30 && here.mHalf == scrab.mHalf && std::abs(here.mY - scrab.mY) * scale <= 30 && std::abs(here.mX - scrab.mX) * scale <= 600 &&
                nav.CameraOf(here.mX, here.mY - 5) == nav.CameraOf(scrab.mX, scrab.mY - 5) && !path.empty())
            {
                k = 0;
            }
        }
        for (std::size_t i = 0; i < path.size() && k == path.size(); i++)
        {
            const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
            const s32 below = (n.mY - scrab.mY) * scale;
            if (n.mHalf == scrab.mHalf && below >= 60 && below <= 150 && std::abs(n.mX - scrab.mX) * scale <= 200 && nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(scrab.mX, scrab.mY - 5))
            {
                k = i;
            }
            if (jumper && n.mHalf == scrab.mHalf && std::abs(below) <= 30 && std::abs(n.mX - scrab.mX) * scale <= 1500)
            {
                k = i;
            }
            // (or one that strikes at once, on the floor of its screen that a drop just ahead of him comes down onto: the
            // nest's camera 10, down off the ledge at 6559 at a run, he stopped at 6707 for the next thing to do and it had
            // him. "Keep running to the next room and jump to the ledge on the right side.")
            const NavEdge& down = nav.Edges()[path[i]];
            const NavNode& top = nav.Nodes()[down.mFrom];
            if (scrab.mDelay < 30 && (down.mKind == EdgeKind::eFall || down.mKind == EdgeKind::eHop || down.mKind == EdgeKind::eHoistDown) && n.mY > top.mY + 20 && n.mHalf == scrab.mHalf &&
                std::abs(below) <= 30 && std::abs(n.mX - scrab.mX) * scale <= 600 && std::abs(top.mX - nav.Nodes()[cur].mX) * scale <= 300 &&
                nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(scrab.mX, scrab.mY - 5) && nav.CameraOf(top.mX, top.mY - 5) == nav.CameraOf(nav.Nodes()[cur].mX, nav.Nodes()[cur].mY - 5))
            {
                k = i;
            }
        }
        if (k == path.size())
        {
            continue;
        }
        // The nearest place past it, up off the floor it comes down to, that no Scrab gets at and the way to goes on from
        // (the Scrabs' nest: the ledge of camera 3 up the hoist at 2577, "jump to the ledge on the right and climb up",
        // not on along the floor below, where it jumped each gap after him)
        const s32 floorY = nav.Nodes()[nav.Edges()[path[k]].mTo].mY;
        const s32 dir = nav.Nodes()[to].mX > scrab.mX ? 1 : -1;
        std::vector<s32> way;
        const s32 scrabX = scrab.mX;
        const s32 goal = to;
        // (out of its reach from the floor it comes down to: there it goes along floors, down off them and over gaps at
        // its height, never up. ScrabReaches takes the Scrab at its height up on its ledge, and every floor of that
        // height as got at, the nest's ledge of camera 3 too.)
        std::set<s32> its;
        {
            std::vector<s32> open{nav.Edges()[path[k]].mTo};
            its.insert(open.back());
            while (!open.empty())
            {
                const s32 n = open.back();
                open.pop_back();
                const NavNode& a = nav.Nodes()[n];
                for (s32 q = a.mFirstEdge; q < a.mFirstEdge + a.mEdgeCount; q++)
                {
                    const NavEdge& e = nav.Edges()[q];
                    const NavNode& b = nav.Nodes()[e.mTo];
                    const bool goes = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || ((e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && std::abs(b.mY - a.mY) <= 10);
                    if (goes && !b.mLow && its.insert(e.mTo).second)
                    {
                        open.push_back(e.mTo);
                    }
                }
            }
        }
        const std::set<s32>* reach = &its;
        // (and the way on from it no longer than from where he is: on the way, not off it. Chosen off it, the nest's
        // ledge at 3551,1136, the way on from there was back through the wells to the start.)
        s32 whole = 0;
        for (const s32 x : path)
        {
            whole += std::max(0, cost(nav.Edges()[x]));
        }
        const auto length = [graph, &cost](const std::vector<s32>& edges)
        {
            s32 sum = 0;
            for (const s32 x : edges)
            {
                sum += std::max(0, cost(graph->Edges()[x]));
            }
            return sum;
        };
        // (ahead of him too: not back up onto the ledge it came down from, behind him; nor that ledge at all: up there over
        // it he is in a stand-off with it, it waits at the edge for him and he under it, the nest's at 1364)
        const s32 abeX = nav.Nodes()[cur].mX;
        const s32 abeLine = nav.Nodes()[cur].mLine;
        const s32 scrabCell = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        const s32 scrabLine = scrabCell >= 0 ? nav.Nodes()[scrabCell].mLine : -1;
        // (not on along the ledge he is on: one past where the way goes down off it)
        if (!nav.FindPath(cur, [graph, reach, floorY, scale, dir, scrabX, abeX, abeLine, scrabLine, goal, &cost, whole, &length](s32 n)
                          {
                              const NavNode& c = graph->Nodes()[n];
                              std::vector<s32> rest;
                              return (floorY - c.mY) * scale >= 60 && (c.mX - scrabX) * dir > 0 && (c.mX - abeX) * dir > 0 && c.mLine != scrabLine && c.mLine != abeLine && reach->count(n) == 0 &&
                                     (n == goal || (graph->FindPath(n, goal, cost, rest) && length(rest) <= whole));
                          },
                          cost, way) ||
            way.empty())
        {
            continue;
        }
        const s32 refuge = nav.Edges()[way.back()].mTo;
        path = way;
        lure = Lure{};
        lure.mScrab = scrab.mId;
        lure.mJumper = jumper;
        lure.mFast = scrab.mDelay < 30;
        lure.mWell = -1;
        lure.mRefuge = refuge;
        lure.mTo = to;
        // (up a hoist on the next screen that he turns for, a few cells over its edge: let go as the camera changes, onto
        // that screen standing. Run on through the change, he stopped under the hoist with the Scrab a few frames too near:
        // the nest's camera 11, the hoist at 7483 to the lever's ledge, the Scrab coming from 6509 on camera 10.)
        {
            const NavEdge& up = nav.Edges()[way.back()];
            const NavNode& under = nav.Nodes()[up.mFrom];
            if (up.mKind == EdgeKind::eHoistUp && up.mFeature >= 0 && nav.CameraOf(under.mX, under.mY - 5) != nav.CameraOf(scrab.mX, scrab.mY - 5))
            {
                const NavFeature& hoist = nav.Input().mFeatures[up.mFeature];
                const bool turns = (dir > 0 && hoist.mDir == 0) || (dir < 0 && hoist.mDir == 1);
                // (the edge onto that screen, and how far past it the hoist is)
                s32 over = -1;
                for (std::size_t i = 0; i + 1 < way.size(); i++)
                {
                    const NavNode& a = nav.Nodes()[nav.Edges()[way[i]].mFrom];
                    const NavNode& b = nav.Nodes()[nav.Edges()[way[i]].mTo];
                    if (nav.CameraOf(a.mX, a.mY - 5) != nav.CameraOf(b.mX, b.mY - 5))
                    {
                        over = static_cast<s32>(i);
                    }
                }
                if (turns && over >= 0)
                {
                    const NavNode& in = nav.Nodes()[nav.Edges()[way[over]].mTo];
                    lure.mLetGo = nav.CameraOf(in.mX, in.mY - 5) == nav.CameraOf(under.mX, under.mY - 5) && std::abs(under.mX - in.mX) * scale <= 125;
                }
            }
        }
        // (the whole way to it, from where he is)
        for (std::size_t i = 0; i < path.size(); i++)
        {
            lure.mOn.insert(path[i]);
            if (nav.Edges()[path[i]].mTo == refuge)
            {
                break;
            }
        }
        return true;
    }
    return false;
}

TaskStep ScrabWellLureTask::Next(Bot& bot, const std::string& lastFailed)
{
    if (mLure.mWell < 0 && mPhase < 4)
    {
        bot.Log("a Scrab over the way that comes down after him: on without a stop to " + std::to_string(bot.Nav().Nodes()[mLure.mRefuge].mX) + "," + std::to_string(bot.Nav().Nodes()[mLure.mRefuge].mY));
        mPhase = 4;
    }
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cur = bot.AbeNode();
    const NavEdge& well = nav.Edges()[std::max(0, mLure.mWell)];
    const auto go = [&](s32 node, const std::set<s32>& keep, bool hurry) -> TaskStep
    {
        if (!mGo)
        {
            mGo = GoToNode(node);
            mGo->SetHurry(hurry);
            bot.KeepTo(keep);
            mKept = &bot;
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::eDone)
        {
            mGo.reset();
            bot.KeepTo({});
            mKept = nullptr;
        }
        return step;
    };
    if (++mWaits > 3000)
    {
        return TaskStep::Failed("the lure went on too long");
    }
    switch (mPhase)
    {
        case 0:
        {
            // Out to where it sees him: anywhere on its screen and floor (the cell at the edge of the screen is walked
            // past and back off it again)
            const NavNode& entry = nav.Nodes()[mLure.mEntry];
            const bool on = bot.Abe().mOnGround && std::abs(bot.Abe().mY - entry.mY) <= 10 && nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == nav.CameraOf(entry.mX, entry.mY - 5);
            if (!on)
            {
                const TaskStep step = go(mLure.mEntry, {}, false);
                if (step.mKind != TaskStep::Kind::eDone)
                {
                    return step;
                }
            }
            mGo.reset();
            bot.KeepTo({});
            mKept = nullptr;
            bot.Log("where the Scrab sees him: waiting for it to come, then back to the well at " + std::to_string(nav.Nodes()[well.mFrom].mX) + "," + std::to_string(nav.Nodes()[well.mFrom].mY));
            mPhase = 1;
            mWaits = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 1:
        {
            // Until it has turned to him: it is after him then, off its screen too (Scrab::Brain_ChasingEnemy). Waited for
            // until it ran, it was 175 off and had him on the way back.
            bool comes = false;
            for (const ScrabAt& scrab : world.mScrabs)
            {
                comes = comes || (!scrab.mPossessed && scrab.mHalf == bot.Abe().mHalfScale && std::abs(scrab.mY - bot.Abe().mY) <= 30 && scrab.mFacesLeft == (scrab.mX > bot.Abe().mX) && scrab.mMotion != 104);
            }
            if (!comes && mWaits < 150)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log(comes ? "the Scrab comes: back to the well at a run" : "the Scrab doesn't come: back to the well all the same");
            mPhase = 2;
            return Next(bot, lastFailed);
        }
        case 2:
        {
            // (by whatever way is quickest from where he is: the way worked out from where it sees him isn't where he
            // stopped)
            const TaskStep step = go(well.mFrom, {}, true);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            mPhase = 3;
            return Next(bot, lastFailed);
        }
        case 3:
        {
            const TaskStep step = go(well.mTo, {mLure.mWell}, true);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            bot.Log("out of the well past the Scrab: on at a run to " + std::to_string(nav.Nodes()[mLure.mRefuge].mX) + "," + std::to_string(nav.Nodes()[mLure.mRefuge].mY));
            mPhase = 4;
            return Next(bot, lastFailed);
        }
        case 4:
        {
            if (mLure.mLetGo && !mLetGoBot)
            {
                bot.Log("onto the screen of the hoist at " + std::to_string(nav.Nodes()[mLure.mRefuge].mX) + " standing: let go as the camera changes");
                bot.LetGoOnScreenChange(true);
                mLetGoBot = &bot;
            }
            const TaskStep step = go(mLure.mRefuge, mLure.mOn, true);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            if (mLetGoBot)
            {
                mLetGoBot->LetGoOnScreenChange(false);
                mLetGoBot = nullptr;
            }
            mPhase = 5;
            return Next(bot, lastFailed);
        }
        default:
        {
            // (a dash ends where it can't get at him: the way on from there is thought again, with the Scrab where it is
            // now. Gone on to the way's end as if it weren't there, the Scrabs' nest's ledge at 2588 was let down off
            // back onto its floor.)
            // (a dash's refuge waited at a while first: a checkpoint is made there, Bot::MaybeCheckpoint, and what goes
            // wrong after it is gone back to there. The nest's safe zone at 3612,2139, left at once: each death after it
            // went back to the start.)
            if (mLure.mWell < 0 && mRested < 100)
            {
                mRested += 2;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (cur == mLure.mTo || mLure.mWell < 0)
            {
                return TaskStep::Done();
            }
            return go(mLure.mTo, {}, false);
        }
    }
}

} // namespace BotAe
