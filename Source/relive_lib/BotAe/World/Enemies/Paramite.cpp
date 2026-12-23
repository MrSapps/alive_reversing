#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include <array>
#include "../../GameView.hpp"
#include "../../BombCycle.hpp"
#include "../../TrapCycle.hpp"
#include "../../../GameObjects/TrapDoor.hpp"
#include "../../../GameObjects/IBirdPortal.hpp"
#include "../../../BaseMap.hpp"
#include "../../../BinaryPath.hpp"
#include "../../../Collisions.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../Engine.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/EnumSerialization.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/BrewMachine.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include "../../../../AliveLibAO/Abe.hpp"
#include "../../../../AliveLibAO/Bat.hpp"
#include "../../../../AliveLibAO/ZBall.hpp"
#include "../../../../AliveLibAO/FallingItem.hpp"
#include "../../../../AliveLibAO/MovingBomb.hpp"
#include "../../../../AliveLibAO/Rock.hpp"
#include "../../../../AliveLibAE/FallingItem.hpp"
#include "../../../../AliveLibAO/Slig.hpp"
#include "../../../../AliveLibAO/Slog.hpp"
#include "../../../../AliveLibAE/Mudokon.hpp"
#include "../../../../AliveLibAE/Greeter.hpp"
#include "../../../../AliveLibAE/UXB.hpp"
#include "../../../../AliveLibAO/UXB.hpp"
#include "../../../../AliveLibAE/Drill.hpp"
#include "../../../GameObjects/GasCountDown.hpp"
#include "../../../../AliveLibAE/MovingBomb.hpp"
#include "../../../../AliveLibAE/MotionDetector.hpp"
#include "../../../../AliveLibAE/Slig.hpp"
#include "../../../../AliveLibAE/Glukkon.hpp"
#include "../../../../AliveLibAE/EvilFart.hpp"
#include "../../../../AliveLibAE/FlyingSlig.hpp"
#include "../../../../AliveLibAE/Slog.hpp"
#include "../../../GameObjects/BaseThrowable.hpp"
#include "../../../GameObjects/ThrowableArray.hpp"
#include "../../../../AliveLibAE/Fleech.hpp"
#include "../../../../AliveLibAE/Paramite.hpp"
#include "../../../../AliveLibAE/SlapLock.hpp"
#include "../../../../AliveLibAE/SecurityDoor.hpp"
#include "../../../../AliveLibAE/GameSpeak.hpp"
#include "../../../../AliveLibAO/GameSpeak.hpp"
#include "../../../../AliveLibAE/DDCheat.hpp"
#include "../../../../AliveLibAO/Mudokon.hpp"
#include "../../../../AliveLibAO/DDCheat.hpp"
#include "../../../../AliveLibAO/MotionDetector.hpp"
#include "../../../../AliveLibAO/Scrab.hpp"
#include "../../../../AliveLibAO/Paramite.hpp"
#include "../../../../AliveLibAO/SlingMudokon.hpp"
#include "../../../../AliveLibAO/ChimeLock.hpp"
#include "../../../../AliveLibAO/Elum.hpp"
#include "../../../../AliveLibAO/BeeSwarm.hpp"
#include "../../../../AliveLibAO/MeatSaw.hpp"
#include "../../../../AliveLibAO/SecurityDoor.hpp"
#include "../../../../AliveLibAO/SecurityClaw.hpp"
#include "../../../SwitchStates.hpp"
#include "../../../GameObjects/PlatformBase.hpp"
#include "../../Planner/DomainHelpers.hpp"
#include "../GameViewHelpers.hpp"
extern s16 gNumCamSwappers; // Engine.cpp

namespace BotAe {

bool Domain::SackJump(const NavGraph& nav, const Entity& sack, s32* from, s32* takeoffX, bool* left)
{
    // (the run-up a running jump takes, see NavGraph::AddRunJumps)
    const s32 kRunUp = 3;
    const s32 step = NavGraph::GridStep(sack.mHalf);
    const s32 scale = sack.mHalf ? 2 : 1;
    const s32 cx = sack.CentreX();
    s32 bestDist = 0;
    bool found = false;
    // (and with none, one it hangs level with the floor of: he goes through it as he takes off. The Scrabanian
    // Temple's path 2, the sack at 209..233 beside the end of the ledge at 219.)
    for (s32 level = 0; level < 2 && !found; level++)
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // A ledge the sack hangs at head height beside, one to four cells off
        const s32 dist = std::abs(n.mX - cx);
        const bool height = level == 0 ? (n.mY - sack.mY2) * scale >= 15 && (n.mY - sack.mY2) * scale <= 75 : (n.mY - sack.mY1) * scale >= 5 && (n.mY - sack.mY2) * scale < 15;
        if (n.mHalf != sack.mHalf || n.mHazard || !height || dist * scale < 25 || dist * scale > 100)
        {
            continue;
        }
        const s32 dir = cx > n.mX ? 1 : -1;
        // No floor on from it towards the sack, and a floor not far below to come down on
        s32 fy = 0;
        if (nav.FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, &fy) >= 0)
        {
            continue;
        }
        s32 drop = 0;
        if (nav.FloorBelow(cx, n.mY + 5, n.mHalf, &fy, &drop) < 0 || drop * scale > 150 || nav.NodeAt(cx, fy, n.mHalf, 8) < 0)
        {
            continue;
        }
        // Room to get up to speed
        s32 start = static_cast<s32>(i);
        for (s32 k = 0; k < kRunUp && start >= 0; k++)
        {
            const s32 back = nav.NodeAt(nav.Nodes()[start].mX - dir * step, n.mY, n.mHalf, 8);
            start = back >= 0 && nav.Nodes()[back].mLine == n.mLine && !nav.Nodes()[back].mHazard && !nav.Nodes()[back].mLow ? back : -1;
        }
        if (start >= 0 && (!found || dist < bestDist))
        {
            found = true;
            bestDist = dist;
            *from = start;
            *takeoffX = n.mX;
            *left = dir < 0;
        }
    }
    return found;
}

bool Domain::AoSackOverGap(const NavGraph& nav, const Entity& sack, s32* from, s32* takeoffX, bool* left)
{
    if (nav.Input().mIsAe)
    {
        return false;
    }
    // (the run-up a running jump takes, see NavGraph::AddRunJumps)
    const s32 kRunUp = 3;
    const s32 step = NavGraph::GridStep(sack.mHalf);
    const s32 scale = sack.mHalf ? 2 : 1;
    const s32 sx = sack.mX1;
    bool found = false;
    s32 bestDist = 0;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // The end of a floor the sack hangs at head height beside, within two cells, with no floor under the sack
        // on that level
        const s32 dist = std::abs(n.mX - sx);
        if (n.mHalf != sack.mHalf || n.mHazard || dist == 0 || dist * scale > 50 || (n.mY - sack.mY2) * scale < 5 || (n.mY - sack.mY2) * scale > 75)
        {
            continue;
        }
        const s32 dir = sx > n.mX ? 1 : -1;
        s32 fy = 0;
        if (nav.FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, &fy) >= 0 || nav.FloorNear(sx, n.mY, n.mHalf, 12, &fy) >= 0)
        {
            continue;
        }
        // A running jump off it that way over the gap, to a floor past the sack
        bool across = false;
        for (const NavEdge& e : nav.Edges())
        {
            across = across || (e.mFrom == static_cast<s32>(i) && e.mKind == EdgeKind::eRunJump && (nav.Nodes()[e.mTo].mX - sx) * dir > 0 && std::abs(nav.Nodes()[e.mTo].mY - n.mY) <= 20);
        }
        if (!across)
        {
            continue;
        }
        // Room to get up to speed
        s32 start = static_cast<s32>(i);
        for (s32 k = 0; k < kRunUp && start >= 0; k++)
        {
            const s32 back = nav.NodeAt(nav.Nodes()[start].mX - dir * step, n.mY, n.mHalf, 8);
            start = back >= 0 && nav.Nodes()[back].mLine == n.mLine && !nav.Nodes()[back].mHazard && !nav.Nodes()[back].mLow ? back : -1;
        }
        if (start >= 0 && (!found || dist < bestDist))
        {
            found = true;
            bestDist = dist;
            *from = start;
            *takeoffX = n.mX;
            *left = dir < 0;
        }
    }
    return found;
}

// Down onto a floor into the beat of a Slig awake there that is so short that he lands in it wherever it is: it is
// never far enough off to be got by, and nor is there time to get off its floor. The Slig, or 0. (Zulag 14: down at
// 1650,980 by the Slig at 1625 bounded by 1575..1699, six times shot.)
// AE, saving them all: an edge onto another floor where a Paramite has too little of that floor behind it to back off from
// him (Domain::ParamiteCornered's rule), from where it is or, while it is not about, where the map puts it (one that
// patrols; not one up its web). A way of its own (Regions), and taken unseen (Crossings). The Mudomo vault's path 12 on
// the way back from path 11: up the hoist onto the floor of 1100 by the Paramite of 637, and the hop onto the narrow
// ledge of 612,940 with the Paramite of 612 on it: "Chant, then climb past the Paramite, and hop across the three narrow
// ledges".
bool OntoCorneredParamite(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& at = nav.Nodes()[e.mTo];
    if (!nav.Input().mSaves || !nav.Input().mIsAe || at.mLine < 0 || at.mLine == nav.Nodes()[e.mFrom].mLine)
    {
        return false;
    }
    const NavLine& line = nav.Input().mLines[at.mLine];
    const s32 lo = std::min(line.mX1, line.mX2);
    const s32 hi = std::max(line.mX1, line.mX2);
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != at.mHalf)
        {
            continue;
        }
        s32 px = para.CentreX();
        s32 py = para.mY2;
        bool live = false;
        bool taken = para.mInputs[0] != 0;
        for (const ParamiteAt& p : world.mParamites)
        {
            if (p.mId == para.mId)
            {
                px = p.mX;
                py = p.mY;
                live = true;
                taken = p.mPossessed || p.Hidden();
            }
        }
        (void)live;
        const s32 on = nav.NodeAt(px, py, at.mHalf, 30);
        if (taken || on < 0 || nav.Nodes()[on].mLine != at.mLine || Domain::WallBetween(nav, px, at.mX, at.mY, at.mHalf) || Domain::GateBetween(nav, world, px, at.mX, at.mY, at.mHalf))
        {
            continue;
        }
        const s32 room = px >= at.mX ? hi - at.mX : at.mX - lo;
        if (room < 8 * NavGraph::GridStep(at.mHalf))
        {
            return true;
        }
    }
    return false;
}

bool Domain::ParamitePack(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
{
    if (world.mParamites.empty())
    {
        return false;
    }
    const s32 at = nav.NodeAt(x, y, half, 12);
    if (at < 0)
    {
        return false;
    }
    s32 count = 0;
    for (const ParamiteAt& p : world.mParamites)
    {
        if (p.mPossessed || p.Hidden() || p.mHalf != half)
        {
            continue;
        }
        const s32 on = nav.NodeAt(p.mX, p.mY, p.mHalf, 30);
        count += on >= 0 && nav.Nodes()[on].mLine == nav.Nodes()[at].mLine && !WallBetween(nav, p.mX, x, y, half) && !GateBetween(nav, world, p.mX, x, y, half) ? 1 : 0;
    }
    return count >= 2;
}

bool Domain::ParamiteCornered(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
{
    // Paramite.cpp, Brain_Patrol_State_1_IdleForAbe: one on its own backs off from him while he is within six
    // cells of it, and turns on him ("HittingAbe") once the end of its floor is within two cells behind it. So a
    // place on its floor with less than those eight cells between it and the end on the Paramite's side is one
    // where it has nowhere left to go (measured: the Mudomo vault's path 12, up the hoist at 587,1100 with the
    // Paramite at 637 and the floor ending at 750: dead 36 frames later).
    const s32 at = nav.NodeAt(x, y, half, 12);
    if (at < 0 || nav.Nodes()[at].mLine < 0)
    {
        return false;
    }
    const NavLine& line = nav.Input().mLines[nav.Nodes()[at].mLine];
    const s32 lo = std::min(line.mX1, line.mX2);
    const s32 hi = std::max(line.mX1, line.mX2);
    const s32 cell = NavGraph::GridStep(half);
    for (const ParamiteAt& p : world.mParamites)
    {
        if (p.mPossessed || p.Hidden() || p.mHalf != half)
        {
            continue;
        }
        const s32 on = nav.NodeAt(p.mX, p.mY, p.mHalf, 30);
        if (on < 0 || nav.Nodes()[on].mLine != nav.Nodes()[at].mLine || WallBetween(nav, p.mX, x, y, half) || GateBetween(nav, world, p.mX, x, y, half))
        {
            continue;
        }
        const s32 room = p.mX >= x ? hi - x : x - lo;
        if (room < 8 * cell)
        {
            return true;
        }
    }
    return false;
}

bool Domain::ParamiteWall(const NavGraph& nav, s32 x1, s32 x2, s32 y, bool half)
{
    const s32 at = y - (half ? 10 : 20);
    for (const NavLine& line : nav.Input().mLines)
    {
        const bool is = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
        if (is && line.mX1 == line.mX2 && line.mX1 > std::min(x1, x2) && line.mX1 < std::max(x1, x2) && std::min(line.mY1, line.mY2) <= at && std::max(line.mY1, line.mY2) >= at)
        {
            return true;
        }
    }
    return false;
}

s32 Domain::ParamiteFloor(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 tolerance)
{
    const s32 n = nav.NodeAt(x, y, half, tolerance);
    const s32 cell = NavGraph::GridStep(half);
    if (n < 0 || std::abs(nav.Nodes()[n].mX - x) > cell / 2 + 1 || GateBetween(nav, world, nav.Nodes()[n].mX - cell / 2, nav.Nodes()[n].mX + cell / 2, nav.Nodes()[n].mY, half))
    {
        return -1;
    }
    if (nav.Nodes()[n].mLiftStop < 0)
    {
        return n;
    }
    for (const LiftAt& lift : world.mLifts)
    {
        if (nav.Nodes()[n].mX >= lift.mX1 && nav.Nodes()[n].mX <= lift.mX2 && std::abs(lift.mY - nav.Nodes()[n].mY) <= 6)
        {
            return n;
        }
    }
    return -1;
}

bool Domain::ParamiteRoute(const NavGraph& nav, const World& world, s32 from, s32 to, std::vector<ParaLeg>* legs, s32* cost, bool webHops)
{
    if (from < 0 || to < 0)
    {
        return false;
    }
    const bool half = nav.Nodes()[from].mHalf;
    const s32 cell = NavGraph::GridStep(half);
    const s32 scale = half ? 2 : 1;
    struct Way final
    {
        s32 mTo;
        s32 mCost;
        ParaLeg::Kind mKind;
        s32 mX;
    };
    // (Paramite.cpp looks for walls 20 over its feet, 10 at half its size: lower than a Scrab, so it goes under
    // blocks that stop one. The Mudomo vault's path 5, under the block at 1268 that hangs to 19 over the floor.)
    const auto wall = [&](s32 x1, s32 x2, s32 y)
    {
        const s32 at = y - 20 / scale;
        for (const NavLine& line : nav.Input().mLines)
        {
            const bool is = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
            if (is && line.mX1 == line.mX2 && line.mX1 > std::min(x1, x2) && line.mX1 < std::max(x1, x2) && std::min(line.mY1, line.mY2) <= at && std::max(line.mY1, line.mY2) >= at)
            {
                return true;
            }
        }
        return false;
    };
    const auto standable = [&](s32 n)
    {
        if (n < 0 || nav.Nodes()[n].mHalf != half)
        {
            return false;
        }
        // (not in a gate that is shut)
        if (GateBetween(nav, world, nav.Nodes()[n].mX - cell / 2, nav.Nodes()[n].mX + cell / 2, nav.Nodes()[n].mY, half))
        {
            return false;
        }
        if (nav.Nodes()[n].mLiftStop < 0)
        {
            return true;
        }
        for (const LiftAt& lift : world.mLifts)
        {
            if (nav.Nodes()[n].mX >= lift.mX1 && nav.Nodes()[n].mX <= lift.mX2 && std::abs(lift.mY - nav.Nodes()[n].mY) <= 6)
            {
                return true;
            }
        }
        return false;
    };
    const auto rocky = [&](s32 n)
    {
        for (const RockAt& r : world.mFallers)
        {
            if (r.mHalf == half && std::abs(r.mX - nav.Nodes()[n].mX) <= 40 / scale)
            {
                return true;
            }
        }
        return false;
    };
    const auto ways = [&](s32 n, std::vector<Way>& out)
    {
        const NavNode& a = nav.Nodes()[n];
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const s32 nx = a.mX + dir * cell;
            if (wall(a.mX, nx, a.mY) || GateBetween(nav, world, a.mX, nx, a.mY, half))
            {
                continue;
            }
            const s32 next = nav.NodeAt(nx, a.mY, half, 6);
            const bool on = standable(next) && std::abs(nav.Nodes()[next].mX - nx) <= cell / 2;
            if (on)
            {
                // (not to stand by where rocks fall, if it can be helped: one beside the gap they fall into is
                // under them. The sixth Mudomo vault: dead at 1378 by the rocks at 1393.)
                out.push_back({next, rocky(next) ? 40 : 1, ParaLeg::eWalk, 0});
            }
            // A gap within three cells: a hop to the fourth cell
            bool gap = !on;
            for (s32 k = 2; k <= 3 && !gap; k++)
            {
                const s32 gx = a.mX + dir * k * cell;
                const s32 g = nav.NodeAt(gx, a.mY, half, 6);
                gap = !(standable(g) && std::abs(nav.Nodes()[g].mX - gx) <= cell / 2);
            }
            const s32 hx = a.mX + dir * 4 * cell;
            const s32 over = nav.NodeAt(hx, a.mY, half, 8);
            if (gap && standable(over) && std::abs(nav.Nodes()[over].mX - hx) <= cell / 2 && !wall(a.mX, hx, a.mY) && !GateBetween(nav, world, a.mX, hx, a.mY, half))
            {
                out.push_back({over, rocky(over) ? 45 : 6, ParaLeg::eHop, 0});
            }
            if (on)
            {
                continue;
            }
            // No floor on: off the end to what is under it
            s32 fy = 0;
            s32 height = 0;
            if (nav.FloorBelow(nx, a.mY + 1, half, &fy, &height) >= 0 && height * scale < 170)
            {
                const s32 under = nav.NodeAt(nx, fy, half, 6);
                if (standable(under))
                {
                    out.push_back({under, 4 + height * scale / 25, ParaLeg::eFall, 0});
                }
            }
        }
        for (const NavLine& l : nav.Input().mLines)
        {
            if (l.mType != 8)
            {
                continue;
            }
            const s32 x = (l.mX1 + l.mX2) / 2;
            const s32 top = std::min(l.mY1, l.mY2);
            const s32 bottom = std::max(l.mY1, l.mY2);
            // (AE, saving them: hopped into from a floor beside it, up to four cells off and facing it: a hop that meets a
            // web has hold of it (Paramite::Motion_5_Hop, WebCollision), some 22 over the floor it went from. Then up it
            // or down it. The Mudomo vault's path 14, from the ledge at 662,700 to the web at 625, from 612,640 to the one
            // at 539, and from 537,720 to the one at 475: "jump left and hold up on the D-pad to grab the web. Climb up and
            // jump left again, slide down, jump left again and climb up again". Dear, so as to be the way only where it
            // is the only one.)
            if (webHops && nav.Input().mIsAe && nav.Input().mSaves && std::abs(x - a.mX) > cell / 2 && std::abs(x - a.mX) <= 4 * cell && top <= a.mY - 20 / scale && bottom >= a.mY - 25 / scale &&
                standable(n) && !wall(a.mX, x, a.mY))
            {
                s32 hopOver = nav.NodeAt(x - cell / 2, top, half, 20);
                hopOver = standable(hopOver) && std::abs(nav.Nodes()[hopOver].mX - x) <= cell ? hopOver : nav.NodeAt(x + cell / 2, top, half, 20);
                s32 hopFy = 1000000;
                for (s32 off : {0, -cell / 2, cell / 2})
                {
                    s32 y = 0;
                    if (nav.FloorBelow(x + off, bottom - 25, half, &y) >= 0 && y < hopFy)
                    {
                        hopFy = y;
                    }
                }
                const s32 hopUnder = hopFy - bottom <= 50 / scale ? nav.NodeAt(x, hopFy, half, 13) : -1;
                const bool overOk = standable(hopOver) && std::abs(nav.Nodes()[hopOver].mX - x) <= cell;
                const bool underOk = standable(hopUnder) && (!overOk || nav.Nodes()[hopOver].mY < nav.Nodes()[hopUnder].mY);
                const s32 hopCost = 30 + (bottom - top) * scale / 25;
                if (overOk && hopOver != n && nav.Nodes()[hopOver].mLine != a.mLine)
                {
                    out.push_back({hopOver, hopCost, ParaLeg::eHop, x});
                }
                if (underOk && hopUnder != n && nav.Nodes()[hopUnder].mLine != a.mLine)
                {
                    out.push_back({hopUnder, hopCost, ParaLeg::eHop, x});
                }
            }
            if (std::abs(x - a.mX) > cell)
            {
                continue;
            }
            // (at its top it steps off half a cell to a side, onto a floor within 20 of the top; at its foot onto
            // the floor within 50 under it)
            s32 over = nav.NodeAt(x - cell / 2, top, half, 20);
            over = standable(over) && std::abs(nav.Nodes()[over].mX - x) <= cell ? over : nav.NodeAt(x + cell / 2, top, half, 20);
            // (a web at the very end of the floor under it: looked for half a cell to either side as well)
            s32 fy = 1000000;
            for (s32 off : {0, -cell / 2, cell / 2})
            {
                s32 y = 0;
                if (nav.FloorBelow(x + off, bottom - 25, half, &y) >= 0 && y < fy)
                {
                    fy = y;
                }
            }
            s32 under = fy - bottom <= 50 / scale ? nav.NodeAt(x, fy, half, 13) : -1;
            if (!standable(over) || !standable(under) || std::abs(nav.Nodes()[over].mX - x) > cell || nav.Nodes()[over].mY >= nav.Nodes()[under].mY)
            {
                continue;
            }
            const s32 climb = 8 + (bottom - top) * scale / 25;
            if (n == under)
            {
                out.push_back({over, climb, ParaLeg::eWebUp, x});
            }
            if (n == over)
            {
                out.push_back({under, climb, ParaLeg::eWebDown, x});
            }
        }
    };
    const std::size_t count = nav.Nodes().size();
    std::vector<s32> best(count, 1000000);
    std::vector<s32> prev(count, -1);
    std::vector<Way> by(count, Way{-1, 0, ParaLeg::eWalk, 0});
    std::vector<char> done(count, 0);
    best[from] = 0;
    for (;;)
    {
        s32 at = -1;
        for (std::size_t i = 0; i < count; i++)
        {
            if (!done[i] && best[i] < 1000000 && (at < 0 || best[i] < best[at]))
            {
                at = static_cast<s32>(i);
            }
        }
        if (at < 0 || at == to)
        {
            break;
        }
        done[at] = 1;
        std::vector<Way> out;
        ways(at, out);
        for (const Way& w : out)
        {
            if (best[at] + w.mCost < best[w.mTo])
            {
                best[w.mTo] = best[at] + w.mCost;
                prev[w.mTo] = at;
                by[w.mTo] = w;
            }
        }
    }
    if (best[to] >= 1000000)
    {
        return false;
    }
    if (cost)
    {
        *cost = best[to];
    }
    if (legs)
    {
        std::vector<ParaLeg> back;
        for (s32 n = to; n != from; n = prev[n])
        {
            ParaLeg leg;
            leg.mKind = by[n].mKind;
            leg.mTo = n;
            leg.mX = by[n].mX;
            // (a walk that goes on is one walk)
            if (leg.mKind == ParaLeg::eWalk && !back.empty() && back.back().mKind == ParaLeg::eWalk)
            {
                continue;
            }
            back.push_back(leg);
        }
        legs->assign(back.rbegin(), back.rend());
    }
    return true;
}

std::vector<u32> Domain::ParamiteTour(const NavGraph& nav, const World& world, s32 from)
{
    std::vector<u32> tour;
    s32 at = from;
    for (;;)
    {
        const Entity* next = nullptr;
        s32 nextNode = -1;
        s32 nextCost = 0;
        for (const Entity& ring : world.mEntities)
        {
            if (ring.mKind != EntityKind::ePullRing || ring.mGone || ring.mSwitch <= 1 || world.Switch(ring.mSwitch) != 0 || std::find(tour.begin(), tour.end(), ring.mId) != tour.end())
            {
                continue;
            }
            const s32 under = UseNode(nav, ring, nullptr);
            s32 cost = 0;
            if (under >= 0 && at >= 0 && nav.Nodes()[under].mHalf == nav.Nodes()[at].mHalf && ParamiteRoute(nav, world, at, under, nullptr, &cost) && (!next || cost < nextCost))
            {
                next = &ring;
                nextNode = under;
                nextCost = cost;
            }
        }
        if (!next)
        {
            break;
        }
        tour.push_back(next->mId);
        at = nextNode;
    }
    return tour;
}

bool Domain::ParamiteOrdersFrom(const NavGraph& nav, const World& world, u32 paramite, s32 from, ParamiteOrders& out)
{
    out = ParamiteOrders{};
    if (from < 0 || !nav.Input().mIsAe)
    {
        return false;
    }
    const bool half = nav.Nodes()[from].mHalf;
    const s32 cell = NavGraph::GridStep(half);
    struct Other final
    {
        u32 mId;
        s32 mX;
        s32 mY;
        s32 mNode;
        s32 mCam;
    };
    std::vector<Other> others;
    for (const Entity& p : world.mEntities)
    {
        if (p.mKind != EntityKind::eParamite || p.mGone || p.mId == paramite || p.mHalf != half)
        {
            continue;
        }
        s32 px = p.CentreX();
        s32 py = p.mY2;
        bool down = p.mInputs[0] == 0;
        for (const ParamiteAt& live : world.mParamites)
        {
            if (live.mId == p.mId)
            {
                px = live.mX;
                py = live.mY;
                down = !live.Hidden() && !live.mPossessed;
            }
        }
        const s32 at = down ? nav.NodeAt(px, py, half, 20) : -1;
        if (at >= 0)
        {
            others.push_back({p.mId, px, py, at, nav.CameraOf(px, py - 5)});
        }
    }
    // (a ring straight over where one stands, of its size, still to pull)
    const auto ringOver = [&](s32 line, s32 x, const std::vector<u32>& not_)
    {
        for (const Entity& r : world.mEntities)
        {
            if (r.mKind != EntityKind::ePullRing || r.mGone || r.mHalf != half || r.mSwitch <= 1 || world.Switch(r.mSwitch) != 0 || std::find(not_.begin(), not_.end(), r.mId) != not_.end())
            {
                continue;
            }
            const s32 u = UseNode(nav, r, nullptr);
            if (u >= 0 && nav.Nodes()[u].mLine == line && std::abs(r.CentreX() - x) <= cell / 2)
            {
                return r.mId;
            }
        }
        return 0u;
    };
    std::set<s32> cams;
    for (const Other& o : others)
    {
        cams.insert(o.mCam);
    }
    for (const s32 cam : cams)
    {
        ParamiteOrders orders;
        std::set<s32> lines;
        for (const Other& o : others)
        {
            if (o.mCam != cam)
            {
                continue;
            }
            lines.insert(nav.Nodes()[o.mNode].mLine);
            const u32 work = ringOver(nav.Nodes()[o.mNode].mLine, o.mX, orders.mWork);
            if (work)
            {
                orders.mWork.push_back(work);
            }
        }
        if (orders.mWork.empty())
        {
            continue;
        }
        // Where it speaks from: a cell of that screen off their floors it can be walked to, the nearest of a few
        std::vector<s32> spots;
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (n.mHalf == half && !n.mRide && lines.count(n.mLine) == 0 && nav.CameraOf(n.mX, n.mY - 5) == cam && ParamiteFloor(nav, world, n.mX, n.mY, half) >= 0)
            {
                spots.push_back(static_cast<s32>(i));
            }
        }
        const NavNode& at = nav.Nodes()[from];
        std::sort(spots.begin(), spots.end(), [&](s32 a, s32 b)
                  { return std::abs(nav.Nodes()[a].mX - at.mX) + std::abs(nav.Nodes()[a].mY - at.mY) < std::abs(nav.Nodes()[b].mX - at.mX) + std::abs(nav.Nodes()[b].mY - at.mY); });
        std::set<s32> tried;
        for (const s32 spot : spots)
        {
            if (tried.size() >= 6 || !tried.insert(nav.Nodes()[spot].mLine).second)
            {
                continue;
            }
            if (spot == from || ParamiteRoute(nav, world, from, spot, nullptr))
            {
                orders.mTalk = spot;
                break;
            }
        }
        if (orders.mTalk < 0)
        {
            continue;
        }
        // Then each, followed toward it: its floor's end two cells on stops it, or a wall, or a gate the first rings do
        // not open (Paramite::Brain_8, Check_IsOnEndOfLine(dir, 2), WallHit a cell on)
        const s32 tx = nav.Nodes()[orders.mTalk].mX;
        for (const Other& o : others)
        {
            if (o.mCam != cam)
            {
                continue;
            }
            orders.mHeard.push_back(o.mId);
            const s32 dir = tx < o.mX ? -1 : 1;
            s32 x = nav.Nodes()[o.mNode].mX;
            for (s32 k = 0; k < 30; k++)
            {
                const s32 next = x + dir * cell;
                if (ParamiteFloor(nav, world, x + 2 * dir * cell, o.mY, half) < 0 || ParamiteWall(nav, x, next, o.mY, half))
                {
                    break;
                }
                // (a gate in the cell it goes into, or between: one standing on a cell's mark is in that cell)
                bool shut = false;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 gx = (f.mX1 + f.mX2) / 2;
                    if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == half && std::abs(f.mY2 - o.mY) * (half ? 2 : 1) <= 30 &&
                        (dir < 0 ? gx >= next - cell / 2 && gx < x : gx > x && gx <= next + cell / 2) && world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0))
                    {
                        bool opened = false;
                        for (const u32 id : orders.mWork)
                        {
                            const Entity* r = world.Find(id);
                            opened = opened || (r && r->mSwitch == f.mSwitch && f.mStartClosed);
                        }
                        shut = shut || !opened;
                    }
                }
                if (shut)
                {
                    break;
                }
                x = next;
            }
            std::vector<u32> taken = orders.mWork;
            taken.insert(taken.end(), orders.mFollow.begin(), orders.mFollow.end());
            const u32 follow = x != nav.Nodes()[o.mNode].mX ? ringOver(nav.Nodes()[o.mNode].mLine, x, taken) : 0u;
            if (follow)
            {
                orders.mFollow.push_back(follow);
            }
        }
        if (orders.mWork.size() + orders.mFollow.size() > out.mWork.size() + out.mFollow.size())
        {
            out = orders;
        }
    }
    return out.mTalk >= 0;
}

bool Domain::ParamiteWebElsewhere(const NavGraph& nav, const World& world, s32 topNode)
{
    const NavNode& top = nav.Nodes()[topNode];
    const s32 cam = nav.CameraOf(top.mX, top.mY - 5);
    // (the first floor under a web Paramite, where it comes down)
    const auto under = [&](const Entity& q)
    {
        s32 found = -1;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (!c.mRide && c.mHalf == top.mHalf && std::abs(c.mX - q.CentreX()) <= NavGraph::GridStep(top.mHalf) / 2 + 1 && c.mY > q.mY2 && (found < 0 || c.mY < nav.Nodes()[found].mY))
            {
                found = static_cast<s32>(n);
            }
        }
        return found;
    };
    const auto web = [&](const Entity& q)
    {
        return q.mKind == EntityKind::eParamite && !q.mGone && q.mInputs[0] != 0 && q.mInputs[1] > 1 && q.mHalf == top.mHalf && nav.CameraOf(q.CentreX(), q.mY2 - 5) == cam;
    };
    for (const Entity& p : world.mEntities)
    {
        if (!web(p) || std::abs(p.CentreX() - top.mX) > 250 || p.mY2 > top.mY)
        {
            continue;
        }
        const s32 over = under(p);
        if (over < 0 || nav.Nodes()[over].mLine != top.mLine)
        {
            continue;
        }
        for (const Entity& q : world.mEntities)
        {
            const s32 other = web(q) && q.mInputs[1] == p.mInputs[1] ? under(q) : -1;
            if (other >= 0 && nav.Nodes()[other].mLine != top.mLine)
            {
                return true;
            }
        }
    }
    return false;
}

bool Domain::ParamiteWebHoist(const NavGraph& nav, const World& world, const NavEdge& e)
{
    // (or the running jump that catches its hoist, NavGraph::AddLedgeCatches)
    const bool catches = e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist;
    if (nav.Input().mIsAe || (e.mKind != EdgeKind::eHoistUp && !catches))
    {
        return false;
    }
    const NavNode& top = nav.Nodes()[e.mTo];
    const s32 cam = nav.CameraOf(top.mX, top.mY - 5);
    for (const Entity& p : world.mEntities)
    {
        // (a web one of the map, within a few cells of the top, its switch set by a zone the top is in)
        if (p.mKind != EntityKind::eParamite || p.mGone || p.mInputs[0] == 0 || p.mInputs[1] <= 1 || p.mHalf != top.mHalf || std::abs(p.CentreX() - top.mX) > 250 || p.mY2 > top.mY ||
            nav.CameraOf(p.CentreX(), p.mY2 - 5) != cam)
        {
            continue;
        }
        // (and over the top's own floor: one that comes down onto another is no matter to the hang. The escape's cam 2:
        // of sw3's two, the one of 2553 comes down on the ledge of 2488..2663, his way on.)
        const s32 under = nav.NodeAt(p.CentreX(), top.mY, top.mHalf, 12);
        if (under < 0 || nav.Nodes()[under].mLine != top.mLine)
        {
            continue;
        }
        bool zone = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            zone = zone || (f.mKind == FeatureKind::eSwitchZone && f.mSwitch == p.mInputs[1] && (f.mAnyScale || f.mHalf == top.mHalf) && top.mX >= f.mX1 && top.mX <= f.mX2 && top.mY - 5 >= f.mY1 && top.mY - 5 <= f.mY2);
        }
        if (!zone)
        {
            continue;
        }
        if (world.Switch(p.mInputs[1]) == 0)
        {
            return true;
        }
        // (down already: while it is on the ledge's floor)
        for (const ParamiteAt& live : world.mParamites)
        {
            const s32 at = live.mId != p.mId || live.mPossessed || live.Hidden() ? -1 : nav.NodeAt(live.mX, live.mY, live.mHalf, 30);
            if (at >= 0 && nav.Nodes()[at].mLine == top.mLine)
            {
                return true;
            }
        }
    }
    return false;
}

bool Domain::PackLevel(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    s32 count = 0;
    s32 level = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eParamite || e.mGone || e.mHalf != n.mHalf || nav.CameraOf(e.CentreX(), e.mY2 - 5) != cam)
        {
            continue;
        }
        count++;
        level += std::abs(e.mY2 - n.mY) * (n.mHalf ? 2 : 1) <= 30 ? 1 : 0;
    }
    return count >= 2 && level >= 1;
}

bool Domain::PackAwakeLevel(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(node)];
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    s32 count = 0;
    s32 level = 0;
    for (const ParamiteAt& p : world.mParamites)
    {
        if (p.mPossessed || p.Hidden() || p.mHalf != n.mHalf || nav.CameraOf(p.mX, p.mY - 5) != cam)
        {
            continue;
        }
        count++;
        level += std::abs(p.mY - n.mY) * (n.mHalf ? 2 : 1) <= 30 ? 1 : 0;
    }
    return count >= 2 && level >= 1;
}

const Entity* Domain::KnockSack(const NavGraph& nav, const World& world, s32* under, s32 abeNode, bool* meal, bool planning)
{
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eRockSack || e.mGone || e.mInputs[1] != 1)
        {
            continue;
        }
        const s32 at = UseNode(nav, e, nullptr);
        // (the pack up and about as seen, or, with him within two screens of the sack, as the map has it: the ones of the screen he lands on are
        // not in the list while it is off his, frozen where they were left, and they wake as he lands)
        const bool near = abeNode >= 0 && nav.Nodes()[static_cast<std::size_t>(abeNode)].mHalf == e.mHalf && std::abs(nav.Nodes()[static_cast<std::size_t>(abeNode)].mX - e.CentreX()) < 2048;
        // (not with the pack at the meat that fell from it already: they are eating at the sack, and what is left is to leave and come back)
        // (the pack's busy-ness is for the moment of the knock: a rescue that is planned starts later than the 400 frames of it, and the plan that
        // was lost to it sent him off on another errand, with the pack let come back. A planning pass does not count it, nor the pack at the meat that fell from it: that is eaten long before the trip)
        bool eating = world.mPackBusy;
        // (and one of them at a meal of its own anywhere on that floor, as after the meat thrown as he came in: what is knocked down while
        // they are at it is not seen, they go back to their beat when it is eaten; so it is knocked down once they are done, *meal says)
        bool atMeal = false;
        for (const ParamiteAt& p : world.mParamites)
        {
            eating = eating || (!p.mPossessed && p.mBrain == 5 && std::abs(p.mX - e.CentreX()) < 400 && p.mHalf == e.mHalf);
            atMeal = atMeal || (!p.mPossessed && p.mBrain == 5 && std::abs(p.mX - e.CentreX()) < 1536 && p.mHalf == e.mHalf);
        }
        if (eating && !planning)
        {
            continue;
        }
        if (meal)
        {
            *meal = atMeal || eating;
        }
        bool pack = false;
        if (near)
        {
            // (the map's Paramites within their brains' reach of the sack, two at least, one of them down below the ledge it hangs over)
            s32 count = 0;
            bool below = false;
            for (const Entity& p : world.mEntities)
            {
                if (p.mKind == EntityKind::eParamite && !p.mGone && p.mHalf == e.mHalf && std::abs(p.CentreX() - e.CentreX()) < 1536)
                {
                    count++;
                    below = below || p.mY2 > e.mY2 + 40;
                }
            }
            pack = count >= 2 && below;
        }
        if (at >= 0 && (near ? pack : SackOverPack(nav, world, at, true)))
        {
            if (under)
            {
                *under = at;
            }
            return &e;
        }
    }
    return nullptr;
}

bool Domain::PackAwakeNear(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(node)];
    s32 count = 0;
    for (const ParamiteAt& p : world.mParamites)
    {
        count += !p.mPossessed && !p.Hidden() && p.mHalf == n.mHalf && std::abs(p.mX - n.mX) < 1536 && std::abs(p.mY - n.mY) * (n.mHalf ? 2 : 1) <= 40 ? 1 : 0;
    }
    return count >= 2;
}

// AO, saving them: the switch is the corner of a Paramite of the pack that is up about the node, and the pack is of two or more
bool Domain::PackCornerLifts(const NavGraph& nav, const World& world, const NavEdge& e, s32 condSwitch)
{
    return nav.Input().mSaves && !nav.Input().mIsAe && e.mKind == EdgeKind::ePortal && PackCornerOf(nav, world, e.mTo, condSwitch);
}

bool Domain::NeedsLanding(bool pack, bool knock, bool tellAtKnock, bool packNear)
{
    return pack && knock && tellAtKnock && packNear;
}

s32 Domain::PackArrivalStart(bool packBusy)
{
    return packBusy ? 0 : 1;
}

bool Domain::PackCornerOf(const NavGraph& nav, const World& world, s32 node, s32 sw)
{
    if (!PackAwakeNear(nav, world, node))
    {
        return false;
    }
    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(node)];
    for (const ParamiteAt& p : world.mParamites)
    {
        if (!p.mPossessed && !p.Hidden() && p.mHalf == n.mHalf && std::abs(p.mX - n.mX) < 1536 && std::abs(p.mY - n.mY) * (n.mHalf ? 2 : 1) <= 40 &&
            (World::ParamiteCornerSwitch(p.mId, 0) == sw || World::ParamiteCornerSwitch(p.mId, 1) == sw || World::ParamiteCornerSwitch(p.mId, 2) == sw))
        {
            return true;
        }
    }
    return false;
}

bool Domain::WebUp(const NavGraph& nav, s32 from, s32 to, s32* webX)
{
    // Paramite.cpp: one that is played grabs a web (a track line, type 8) within a cell ahead of it as it comes
    // down from a jump, climbs it while up is held, and at its top steps off onto a floor half a cell to a side
    // that lies within 20 of the top.
    const NavNode& a = nav.Nodes()[from];
    const NavNode& b = nav.Nodes()[to];
    if (a.mHalf != b.mHalf || b.mY >= a.mY)
    {
        return false;
    }
    const s32 cell = NavGraph::GridStep(a.mHalf);
    for (const NavLine& l : nav.Input().mLines)
    {
        const s32 x = (l.mX1 + l.mX2) / 2;
        const s32 top = std::min(l.mY1, l.mY2);
        const s32 bottom = std::max(l.mY1, l.mY2);
        if (l.mType != 8 || bottom < a.mY - 20 || top > a.mY - 20 || std::abs(b.mY - top) > 20)
        {
            continue;
        }
        // (the floor at its foot, and the one it steps off onto: half a cell to either side of its top)
        const s32 under = nav.NodeAt(x, a.mY, a.mHalf, 12);
        s32 over = nav.NodeAt(x + cell / 2, b.mY, b.mHalf, 12);
        over = over >= 0 && nav.Nodes()[over].mLine == b.mLine ? over : nav.NodeAt(x - cell / 2, b.mY, b.mHalf, 12);
        // (floor all the way to its foot: another floor's line at the same height counts, and so does a lift's
        // platform between the two)
        bool floor = under >= 0;
        for (s32 fx = std::min(a.mX, x); floor && fx <= std::max(a.mX, x); fx += cell)
        {
            floor = nav.NodeAt(fx, a.mY, a.mHalf, 6) >= 0;
        }
        if (!floor || over < 0 || nav.Nodes()[over].mLine != b.mLine || WallBetween(nav, a.mX, x, a.mY, a.mHalf) || WallBetween(nav, nav.Nodes()[over].mX, b.mX, b.mY, b.mHalf))
        {
            continue;
        }
        if (webX)
        {
            *webX = x;
        }
        return true;
    }
    return false;
}

// Domain::Build's working: what it has worked out so far, shared between the parts of the path it goes through
// AE, saving them: the Mudokons not yet saved on the floor a hop over a scrap of floor lands on (NavEdge::mOverScrap), whose
// floor is then left to be chanted for from above (Bot's costs refuse the hop the same way)
std::vector<u32> OverScrapMudokons(const NavGraph& nav, const World& world, const NavEdge& e)
{
    std::vector<u32> out;
    const NavNode& to = nav.Nodes()[e.mTo];
    for (const Entity& m : e.mOverScrap ? world.mEntities : NoneOf<Entity>())
    {
        if (m.mKind == EntityKind::eMudokon && !m.mGone && m.mHalf == to.mHalf && std::abs((m.mLive ? m.mLiveY : m.mY2) - to.mY) <= 12 && std::abs((m.mLive ? m.mLiveX : m.CentreX()) - to.mX) < 300)
        {
            out.push_back(m.mId);
        }
    }
    return out;
}

// AO: the ends of each Paramite's floor (from wall to wall, or the line's end) where it can be cornered: Paramite.cpp,
// Brain_0_Patrol, one on its own backs off from him while he is within six cells of it, turns at the end of its floor
// (two cells from it) and strikes once he is within three. Where it stands, or two cells in from an end, and three cells
// and a half on from there, is a stretch nothing is gone into while it is to be feared there (FeatureKind::eDanger,
// World::ParamiteCornerSwitch): meat thrown away from that end draws it off. Paramonian Temple's path 2, the hoist down
// at 1514,1280 with the Paramite at 1537: "Toss the meat back to your right to distract the Paramite and continue left and
// lower yourself down". In mInputs[3] and [4] the inner ends of the two stretches (0: none), [5] the floor's height,
// [6] and [7] its ends. Only those that patrol from the start: one up a web comes down where Abe is.
void MarkParamiteCorners(NavInput* in, World& world)
{
    const NavInput& lines = *in;
    if (lines.mIsAe)
    {
        return;
    }
    for (Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eParamite || e.mInputs[0] != 0)
        {
            continue;
        }
        const s32 x = e.mX1;
        const NavLine* floor = nullptr;
        for (const NavLine& line : lines.mLines)
        {
            if ((line.mType == 0 || line.mType == 4) && std::min(line.mX1, line.mX2) <= x && std::max(line.mX1, line.mX2) >= x && std::abs((line.mY1 + line.mY2) / 2 - e.mY2) <= 25 &&
                (!floor || line.mType == (e.mHalf ? 4 : 0)))
            {
                floor = &line;
            }
        }
        if (!floor)
        {
            continue;
        }
        const bool half = floor->mType == 4;
        const s32 y = (floor->mY1 + floor->mY2) / 2;
        s32 x1 = std::min(floor->mX1, floor->mX2);
        s32 x2 = std::max(floor->mX1, floor->mX2);
        // (a line that ends in a screen's void, past what is shown, goes on as the floor at its height on the next screen:
        // it backs off along it over the gap, as he walks. The Paramonian Temple's path 4, camera 9: the one of 4327 ran on
        // ahead of him onto camera 8's floor, to 3387.)
        const auto shown = [](s32 at)
        {
            const s32 local = at - (at >= 0 ? at / 1024 : (at - 1023) / 1024) * 1024;
            return local >= 240 && local <= 615;
        };
        for (s32 guard = 0; guard < 4; guard++)
        {
            bool on = false;
            for (const NavLine& line : lines.mLines)
            {
                const s32 lx1 = std::min(line.mX1, line.mX2);
                const s32 lx2 = std::max(line.mX1, line.mX2);
                if (line.mType != floor->mType || std::abs((line.mY1 + line.mY2) / 2 - y) > 10)
                {
                    continue;
                }
                // (and a gap it hops, three cells or less: the Paramonian Temple's path 4, the one of 2577 on 2451..2884 was
                // over the gap at 2405..2451 on 2155..2405 later, and struck him there as he came onto that screen)
                const s32 hop = 3 * NavGraph::GridStep(floor->mType == 4);
                if (lx2 < x1 && lx2 >= x1 - (shown(x1) ? hop : 700))
                {
                    x1 = lx1;
                    on = true;
                }
                if (lx1 > x2 && lx1 <= x2 + (shown(x2) ? hop : 700))
                {
                    x2 = lx2;
                    on = true;
                }
            }
            if (!on)
            {
                break;
            }
        }
        for (const NavLine& line : lines.mLines)
        {
            const bool wall = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
            if (!wall || std::min(line.mY1, line.mY2) > y - 10 || std::max(line.mY1, line.mY2) < y - 10)
            {
                continue;
            }
            const s32 wx = (line.mX1 + line.mX2) / 2;
            if (wx < x && wx >= x1)
            {
                x1 = wx;
            }
            else if (wx > x && wx <= x2)
            {
                x2 = wx;
            }
        }
        // (one with another on its screen and floor is no lone one: Paramite.cpp's AnotherParamiteNear sets them both after
        // him, and they follow him off the screen. The Paramonian Temple's escape, camera 3: the two of 3462 and 3537 ran on
        // after him into camera 4, and a corner at the line's end at 3804 cut the only way on.)
        bool pack = false;
        for (const Entity& o : world.mEntities)
        {
            pack = pack || (&o != &e && o.mKind == EntityKind::eParamite && !o.mGone && o.mHalf == e.mHalf && std::abs(o.mY2 - e.mY2) <= 30 && std::abs(o.mX1 - e.mX1) <= 400);
        }
        // (it is put at its TLV's left edge: the Paramonian Temple's path 2, at 1525 for the TLV of 1525..1549. Stopped at
        // 1614 he was not struck.)
        const s32 cell = NavGraph::GridStep(half);
        const s32 reach = 3 * cell + cell / 2;
        e.mInputs[3] = !pack ? std::min(x2, std::min(e.mX1, x1 + 2 * cell) + reach) : 0;
        e.mInputs[4] = !pack ? std::max(x1, std::max(e.mX1, x2 - 2 * cell) - reach) : 0;
        e.mInputs[5] = y;
        e.mInputs[6] = x1;
        e.mInputs[7] = x2;
        if (e.mGone)
        {
            continue;
        }
        for (s32 side = 0; side <= 1; side++)
        {
            if (e.mInputs[3 + side] == 0)
            {
                continue;
            }
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = side == 0 ? x1 : e.mInputs[4];
            f.mX2 = side == 0 ? e.mInputs[3] : x2;
            f.mY1 = y - 60;
            f.mY2 = y + 6;
            f.mHalf = half;
            f.mA = 2;
            f.mId = e.mId;
            f.mSwitch = World::ParamiteCornerSwitch(e.mId, side);
            in->mFeatures.push_back(f);
            // (come down onto the floor's own end, the corner is behind him and it backs off from him along the floor, the
            // other way: only along the floor is that end gone into with it there. The Paramonian Temple's path 6, the lever
            // floor of 528..770: hung and dropped onto 540 with the Paramite of camera 1 at 590, it ran off right into camera
            // 1 (d23/hd1.txt). Not an end cell that is all of the stretch.)
            if (side == 0)
            {
                f.mX1 = x1 + cell + 1;
            }
            else
            {
                f.mX2 = x2 - cell - 1;
            }
            if (f.mX1 <= f.mX2)
            {
                f.mA = 3;
                in->mFeatures.push_back(f);
            }
        }
    }
}

} // namespace BotAe
