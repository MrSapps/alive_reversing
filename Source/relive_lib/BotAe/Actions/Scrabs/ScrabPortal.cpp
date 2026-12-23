#include <cmath>
#include "../TaskBase.hpp"
#include "ScrabPortal.hpp"
#include "ScrabWary.hpp"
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

ScrabPortalDashTask::~ScrabPortalDashTask() = default;

bool ScrabPortalDashTask::Find(const Bot& bot, s32 edge, Dash& dash)
{
    const NavGraph& nav = bot.Nav();
    if (!bot.IsAe() || !bot.SavesMudokons() || edge < 0 || edge >= static_cast<s32>(nav.Edges().size()))
    {
        return false;
    }
    const NavEdge& e = nav.Edges()[edge];
    if (e.mKind != EdgeKind::ePortal || e.mFeature < 0 || e.mFeature >= static_cast<s32>(nav.Input().mFeatures.size()))
    {
        return false;
    }
    const std::vector<char> hot = ScrabWaryTask::Hot(bot);
    const s32 cur = bot.AbeNode();
    if (cur < 0 || !hot[e.mFrom] || hot[cur])
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavFeature& portal = nav.Input().mFeatures[e.mFeature];
    const s32 px = (portal.mX1 + portal.mX2) / 2;
    const s32 cell = NavGraph::GridStep(from.mHalf);
    // (it is gone into from the side GoToTask::PortalStep comes at it from: he runs the other way)
    const s32 dir = portal.mDir == 0 ? 1 : -1;
    const s32 takeoff = px - dir * 2 * cell;
    std::size_t bestLen = 0;
    bool found = false;
    for (std::size_t k = 0; k < nav.Edges().size(); k++)
    {
        const NavEdge& h = nav.Edges()[k];
        if (h.mKind != EdgeKind::eHop || hot[h.mFrom] || !hot[h.mTo] || h.mLeft != (dir < 0))
        {
            continue;
        }
        // (onto the portal's floor, a cell or more short of the take-off: a run to it)
        const NavNode& land = nav.Nodes()[h.mTo];
        if (land.mLine != from.mLine || (takeoff - land.mX) * dir < cell)
        {
            continue;
        }
        std::vector<s32> way;
        if (cur != h.mFrom && !nav.FindPath(cur, h.mFrom, bot.EdgeCostFn(), way))
        {
            continue;
        }
        if (!found || way.size() < bestLen)
        {
            found = true;
            bestLen = way.size();
            dash.mEdge = edge;
            dash.mPerch = h.mFrom;
            dash.mHop = static_cast<s32>(k);
            dash.mLand = h.mTo;
            dash.mTakeoff = takeoff;
            dash.mLeft = dir < 0;
            dash.mPortalX = px;
            dash.mPortalY = portal.mY2;
        }
    }
    return found;
}

TaskStep ScrabPortalDashTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const NavNode& land = nav.Nodes()[mDash.mLand];
    const s32 at = bot.AbeNode();
    const s32 dir = mDash.mLeft ? -1 : 1;
    const s32 scale = land.mHalf ? 2 : 1;
    if (mPhase >= 2)
    {
        if (!abe.Settled() && abe.mMove != Move::eRun)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // (out of the portal: off the Scrab's floor)
        if (at >= 0 && (nav.Nodes()[at].mLine != land.mLine || std::abs(abe.mY - land.mY) > 30))
        {
            return TaskStep::Done();
        }
        if (mPhase == 3 || at < 0)
        {
            return TaskStep::Failed("missed the bird portal at " + std::to_string(mDash.mPortalX));
        }
        // Down behind the Scrab: at a run, and the jump at the take-off goes into the portal
        mPhase = 3;
        return TaskStep::Do(Prim::RunJump(mDash.mTakeoff, mDash.mLeft));
    }
    if (mPhase == 0)
    {
        if (at != mDash.mPerch)
        {
            if (!mGo)
            {
                mGo = GoToNode(mDash.mPerch);
            }
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            if (bot.AbeNode() != mDash.mPerch)
            {
                return TaskStep::Failed("not on the ledge over the Scrab's floor");
            }
        }
        mPhase = 1;
        bot.Log("on the ledge at " + std::to_string(nav.Nodes()[mDash.mPerch].mX) + "," + std::to_string(nav.Nodes()[mDash.mPerch].mY) + " over the Scrab's floor: the portal at " +
                std::to_string(mDash.mPortalX) + " chanted open, then down behind the Scrab as it walks off and a running jump in from " + std::to_string(mDash.mTakeoff));
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    if (abe.mFacingLeft != mDash.mLeft)
    {
        return TaskStep::Do(Prim::Face(mDash.mLeft));
    }
    bool open = false;
    for (const RockAt& p : world.mPortalsOpen)
    {
        open = open || (std::abs(p.mX - mDash.mPortalX) <= 40 && std::abs(p.mY - mDash.mPortalY) <= 120);
    }
    if (!open)
    {
        if (++mChants > 40)
        {
            return TaskStep::Failed("the bird portal did not open", FailWhy::ePortalShut);
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    if (++mWaits > 4000)
    {
        return TaskStep::Failed("no moment the Scrab walks off under the ledge");
    }
    // The moment: the Scrab of that floor walks off the other way and is a little past the cell he lands in (it walks
    // some 2 pixels a frame: by the time he is down it is two cells on, and at the end of its beat and turned as he
    // jumps)
    // (AE, saving them: only just past it. Further on it is at the end of its beat sooner, turns and has him before the
    // jump: the Mudanchee hub's Secret 13, down at once behind the Scrab at 553 got in each time (x24), at 530 or 562
    // never (x38), and the full run's tries after a death came ready with it at 530 and spent all three there.)
    const s32 mostBehind = bot.IsAe() && bot.SavesMudokons() ? 20 : 50;
    for (const ScrabAt& s : world.mScrabs)
    {
        if (s.mPossessed || s.mHalf != land.mHalf || std::abs(s.mY - land.mY) * scale > 30)
        {
            continue;
        }
        const s32 behind = (land.mX - s.mX) * dir * scale;
        // (walking: one stood at the end of its beat under where he lands is still there as he comes down. Gone at
        // 562 just as it turned there, it had him at 520.)
        if (s.mFacesLeft == (dir > 0) && !s.mChasing && s.mMotion == 1 && behind >= 8 && behind <= mostBehind)
        {
            bot.Log("the Scrab at " + std::to_string(s.mX) + " walks off under the ledge: down behind it");
            mPhase = 2;
            return TaskStep::Do(Prim::Press(Btn::eHop));
        }
    }
    return TaskStep::Do(Prim::Wait(1));
}

ScrabPortalTask::~ScrabPortalTask() = default;

bool ScrabPortalTask::Find(const Bot& bot, s32 portalEdge, Dash& dash, std::string& why)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cur = bot.AbeNode();
    if (!bot.IsAe() || !bot.SavesMudokons() || cur < 0 || portalEdge < 0 || portalEdge >= static_cast<s32>(nav.Edges().size()))
    {
        why = "not this run";
        return false;
    }
    const NavEdge& portal = nav.Edges()[portalEdge];
    const NavNode& at = nav.Nodes()[portal.mFrom];
    const NavNode& here = nav.Nodes()[cur];
    // (whether the Scrab can get at him by the portal is a matter of the way there: ScrabReaches is about its own floor
    // only, and it drops from floor to floor after him)
    if (portal.mKind != EdgeKind::ePortal || Domain::ScrabReaches(nav, world, here.mX, here.mY, here.mHalf))
    {
        why = "not a portal, or he is on a Scrab's floor";
        return false;
    }
    // The Scrab: the nearest loose one of the portal's size
    const Domain::LooseScrab* scrab = nullptr;
    const std::vector<Domain::LooseScrab> loose = Domain::LooseScrabs(world);
    for (const Domain::LooseScrab& s : loose)
    {
        if (s.mHalf == at.mHalf && (!scrab || std::abs(s.mX - at.mX) + std::abs(s.mY - at.mY) < std::abs(scrab->mX - at.mX) + std::abs(scrab->mY - at.mY)))
        {
            scrab = &s;
        }
    }
    if (!scrab)
    {
        why = "no loose Scrab of its size";
        return false;
    }
    const NavGraph::EdgeCost past = bot.EdgeCostFn(true);
    const s32 line = at.mLine;
    for (std::size_t o = 0; o < nav.Edges().size(); o++)
    {
        const NavEdge& out = nav.Edges()[o];
        if (out.mKind != EdgeKind::eWell || nav.Nodes()[out.mFrom].mLine != line || nav.Nodes()[out.mTo].mLine == line || nav.Nodes()[out.mTo].mHalf != at.mHalf)
        {
            continue;
        }
        for (std::size_t b = 0; b < nav.Edges().size(); b++)
        {
            const NavEdge& back = nav.Edges()[b];
            if (back.mKind != EdgeKind::eWell || nav.Nodes()[back.mTo].mLine != line || nav.Nodes()[back.mFrom].mLine == line || nav.Nodes()[back.mFrom].mHalf != at.mHalf)
            {
                continue;
            }
            // (the landing of the one back is between the other well and the portal: the Scrab is waited for on its
            // far side)
            std::vector<s32> over;
            std::vector<s32> down;
            // (the way down drops from floor to floor: no well on the floors over the portal's that the Scrab drops
            // down after him, which throws him back up. ScrabReaches only has the floor it is on.)
            const NavNode& top = nav.Nodes()[out.mTo];
            const NavGraph::EdgeCost drops = [&past, &nav, &top, &at](const NavEdge& e) -> s32
            {
                const NavNode& f = nav.Nodes()[e.mFrom];
                return e.mKind == EdgeKind::eWell && f.mHalf == at.mHalf && f.mY >= top.mY && f.mY <= at.mY ? -1 : past(e);
            };
            if (!nav.FindPath(out.mTo, back.mFrom, past, over) || !nav.FindPath(cur, out.mFrom, drops, down) || down.empty())
            {
                why += "wells " + std::to_string(o) + "/" + std::to_string(b) + ": no way; ";
                continue;
            }
            // Down onto its floors by a hoist, from a cell it can't get at
            Dash d;
            d.mScrab = scrab->mId;
            d.mPortal = portalEdge;
            bool onto = false;
            bool ok = true;
            for (std::size_t i = 0; i < down.size() && ok; i++)
            {
                const NavEdge& e = nav.Edges()[down[i]];
                const NavNode& f = nav.Nodes()[e.mFrom];
                const NavNode& t = nav.Nodes()[e.mTo];
                if (!onto)
                {
                    if (Domain::ScrabReaches(nav, world, t.mX, t.mY, t.mHalf))
                    {
                        ok = e.mKind == EdgeKind::eHoistDown;
                        onto = true;
                        d.mTop = e.mFrom;
                        d.mDown = down[i];
                    }
                    continue;
                }
                if (f.mLine != t.mLine)
                {
                    if (e.mKind == EdgeKind::eWell || t.mY <= f.mY || f.mHalf != t.mHalf)
                    {
                        ok = false;
                        break;
                    }
                    d.mDirs[f.mLine] = t.mX > f.mX ? 1 : t.mX < f.mX ? -1 : (e.mLeft ? -1 : 1);
                }
            }
            if (!ok || !onto)
            {
                why += "wells " + std::to_string(o) + "/" + std::to_string(b) + (onto ? ": not down by a hoist and drops:" : ": never onto its floors:");
                for (s32 de : down)
                {
                    why += " " + nav.EdgeName(nav.Edges()[de]) + "->" + std::to_string(nav.Nodes()[nav.Edges()[de].mTo].mX) + "," + std::to_string(nav.Nodes()[nav.Edges()[de].mTo].mY);
                }
                why += "; ";
                continue;
            }
            d.mOut = static_cast<s32>(o);
            d.mBack = static_cast<s32>(b);
            dash = d;
            return true;
        }
    }
    why += "(the end of the wells)";
    return false;
}

TaskStep ScrabPortalTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (++mFrames > 9000)
    {
        return TaskStep::Failed("too long");
    }
    const NavEdge& portal = nav.Edges()[mDash.mPortal];
    const NavEdge& out = nav.Edges()[mDash.mOut];
    const NavEdge& back = nav.Edges()[mDash.mBack];
    const NavNode& hop = nav.Nodes()[portal.mFrom];
    const NavFeature& pf = nav.Input().mFeatures[portal.mFeature];
    const s32 px = (pf.mX1 + pf.mX2) / 2;
    const s32 cell = NavGraph::GridStep(hop.mHalf);
    const s32 scale = hop.mHalf ? 2 : 1;
    // Through the portal: out at its exit
    if (mPhase >= 2 && abe.mHalfScale != hop.mHalf && abe.mOnGround && abe.Settled())
    {
        bot.Log("through the bird portal past the Scrab");
        return TaskStep::Done();
    }
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            if ((mPhase == 6 || mPhase == 0) && ++mGoes < 30)
            {
                return TaskStep::Do(Prim::Wait(20));
            }
            return step;
        }
    }
    const s32 cur = bot.AbeNode();
    switch (mPhase)
    {
        case 0:
            if (cur != mDash.mTop)
            {
                if (++mGoes > 30)
                {
                    return TaskStep::Failed("never got to the top of the way down");
                }
                mGo = GoToNode(mDash.mTop);
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("down onto the Scrab's floors at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", for the bird portal at " + std::to_string(px));
            mPhase = 1;
            mGoes = 0;
            [[fallthrough]];
        case 1:
        {
            // Let down and dropped; on at a run from the landing
            const NavNode& land = nav.Nodes()[nav.Edges()[mDash.mDown].mTo];
            if (!(abe.mOnGround && std::abs(abe.mY - land.mY) <= 6 && abe.mMove != Move::eHang && abe.mMove != Move::eAir))
            {
                return TaskStep::Do(Prim::Wait(1, Btn::eDown));
            }
            mPhase = 2;
            [[fallthrough]];
        }
        case 2:
        {
            if (cur >= 0 && abe.mOnGround)
            {
                const s32 line = nav.Nodes()[cur].mLine;
                if (line == nav.Nodes()[out.mFrom].mLine)
                {
                    const NavFeature& well = nav.Input().mFeatures[out.mWell >= 0 ? out.mWell : out.mFeature];
                    const s32 way = nav.Nodes()[out.mFrom].mX < abe.mX ? -1 : 1;
                    mPhase = 3;
                    bot.Log("on the portal's floor: into the well at " + std::to_string(nav.Nodes()[out.mFrom].mX) + " at a run");
                    return TaskStep::Do(Prim::RunWell(way > 0 ? well.mX1 : well.mX2, way < 0));
                }
                const auto dir = mDash.mDirs.find(line);
                if (dir == mDash.mDirs.end())
                {
                    return TaskStep::Failed("off the way down");
                }
                mHeld = (dir->second < 0 ? Btn::eLeft : Btn::eRight) | Btn::eRun;
            }
            if (++mWaits > 600)
            {
                return TaskStep::Failed("too long on the way down");
            }
            return TaskStep::Do(Prim::Wait(1, mHeld));
        }
        case 3:
        case 4:
        {
            // Out of the well where it throws him
            const NavNode& refuge = nav.Nodes()[out.mTo];
            if (!(abe.mOnGround && abe.Settled() && std::abs(abe.mY - refuge.mY) <= 6))
            {
                if (++mWaits > 1200)
                {
                    return TaskStep::Failed("not out of the well");
                }
                mPhase = 4;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (Domain::ScrabReaches(nav, world, abe.mX, abe.mY, abe.mHalfScale))
            {
                return TaskStep::Failed("the Scrab can get at him where the well put him");
            }
            mPhase = 5;
            mWaits = 0;
            bot.Log("out of the well at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": the bird portal chanted open");
            [[fallthrough]];
        }
        case 5:
        {
            bool open = false;
            for (const RockAt& o : world.mPortalsOpen)
            {
                open = open || (std::abs(o.mX - px) <= 40 && std::abs(o.mY - pf.mY2) <= 120);
            }
            bool inScrab = false;
            for (const ScrabAt& s : world.mScrabs)
            {
                inScrab = inScrab || s.mPossessed;
            }
            // (a chant long enough takes the Scrab over: out of it again)
            if (inScrab)
            {
                return TaskStep::Do(Prim::Wait(10, Btn::eChant));
            }
            if (!open)
            {
                if (++mWaits > 40)
                {
                    return TaskStep::Failed("the bird portal did not open", FailWhy::ePortalShut);
                }
                return TaskStep::Do(Prim::Wait(10, Btn::eChant));
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mPhase = 6;
            mWaits = 0;
            mGoes = 0;
            mGo = GoToNode(back.mFrom);
            return TaskStep::Do(Prim::Wait(1));
        }
        case 6:
            if (cur != back.mFrom)
            {
                if (++mGoes > 30)
                {
                    return TaskStep::Failed("never got to the other well");
                }
                mGo = GoToNode(back.mFrom);
                return TaskStep::Do(Prim::Wait(1));
            }
            mPhase = 7;
            mWaits = 0;
            [[fallthrough]];
        case 7:
        {
            // The Scrab far off on the side of where the well lets him out away from the portal
            const NavNode& land = nav.Nodes()[back.mTo];
            const s32 away = land.mX >= px ? 1 : -1;
            const ScrabAt* s = world.ScrabOf(mDash.mScrab);
            const s32 under = s ? nav.NodeAt(s->mX, s->mY, s->mHalf, 30) : -1;
            const s32 off = s ? (s->mX - land.mX) * away * scale : 0;
            const bool going = s && s->mFacesLeft == (away < 0);
            const bool onFloor = under >= 0 && nav.Nodes()[under].mLine == land.mLine;
            mWaits++;
            if (!s || !onFloor || !(off >= 200 || (going && off >= 140) || (mWaits > 3000 && off >= 100)))
            {
                if (mWaits > 5000)
                {
                    return TaskStep::Failed("the Scrab never was far off");
                }
                if (!abe.Settled())
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            bot.Log("the Scrab at " + std::to_string(s->mX) + " (" + std::to_string(off) + " off" + (going ? ", going away" : "") + "): through the well and on into the bird portal");
            mPhase = 8;
            Prim press = Prim::Press(Btn::eUp);
            press.mAfter = (away > 0 ? Btn::eLeft : Btn::eRight) | Btn::eRun;
            return TaskStep::Do(press);
        }
        case 8:
        {
            // At a run to it, and a running jump within two cells of it (Abe::DoRunJump goes in within three)
            const s32 dir = hop.mX < px ? 1 : -1;
            const u32 run = (dir > 0 ? Btn::eRight : Btn::eLeft) | Btn::eRun;
            if (++mWaits > 4000)
            {
                return TaskStep::Failed("not into the portal");
            }
            if (!abe.mOnGround || abe.mHalfScale != hop.mHalf)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (std::abs(abe.mX - px) <= 2 * cell + cell / 2)
            {
                return TaskStep::Do(Prim::Wait(1, abe.mMove == Move::eRun ? run | Btn::eHop : (abe.mFacingLeft == (dir < 0) ? Btn::eHop : run)));
            }
            return TaskStep::Do(Prim::Wait(1, run));
        }
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe
