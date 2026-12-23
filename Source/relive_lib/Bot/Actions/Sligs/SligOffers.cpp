#include "../../Domain.hpp"
#include "../TaskBase.hpp"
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
#include "../../Planner/DomainHelpers.hpp"

namespace Bot {

void Domain::Builder::PairShootsOn(const Entity& slig, u32 pair, const NavNode& node, const std::vector<Goap::Fact>& pre, const DomainStep& step)
{
    // (the Rupture Farms return's path 16: "Chant to possess one of the Sligs and watch as his buddy shoots him. Possess the
    // second Slig and go left killing all Sligs you encounter. Explode your host when you are done with him. Now you can go
    // left and free Mudokons 60-61". The second was burst where it stood, and he walked past Slig#1005 of the next screen
    // himself: some 20 deaths a seed, and #1003 and #4005 beyond it given up. As the take-over that shoots another
    // (ClearSligTask::LeverStep), it walks by its floors, lifts and drops to a cell level with the one it is sent at, and shoots
    // on its way whatever is level with it on its screen; not past one that fires at a Slig taken over.)
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Domain& d = mD;
    const auto SpawnedFloorY = [&nav](const Entity& e)
    {
        s32 y = e.mLive ? e.mLiveY : e.mY2;
        if (e.mSwitch > 1 && e.mInputs[0] == 1)
        {
            y = std::max(y, SpawnerFloorY(nav.Input(), e));
        }
        return y;
    };
    const Entity* mate = !nav.Input().mIsAe && mSaves && nav.Input().mSligsPullLevers ? world.Find(pair) : nullptr;
    if (!mate)
    {
        return;
    }
    const s32 mateFrom = nav.NodeAt(mate->mLive ? mate->mLiveX : mate->CentreX(), mate->mLive ? mate->mLiveY : mate->mY2, mate->mHalf, 30);
    if (mateFrom < 0)
    {
        return;
    }
    const s32 mateCam = nav.CameraOf(nav.Nodes()[mateFrom].mX, nav.Nodes()[mateFrom].mY - 5);
    const auto alive = [&](const Entity& e)
    {
        // (a Slig a spawner let out that is after him is one of the screen as well)
        return e.mKind == EntityKind::eSlig && e.mId != slig.mId && e.mId != pair && !e.mGone && (e.mSwitch <= 1 || (e.mLive && e.mInputs[0] == 1)) && e.mHalf == mate->mHalf &&
               !d.mStart.Has({Key::Mud(e.mId), 2});
    };
    for (const Entity& other : world.mEntities)
    {
        if (!alive(other))
        {
            continue;
        }
        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
        const s32 tcam = nav.CameraOf(tx, ty - 5);
        // (one of its own screen is the pair's own business)
        if (tcam == mateCam)
        {
            continue;
        }
        std::vector<s32> way;
        if (!nav.FindPath(mateFrom, [&nav, tx, ty, tcam](s32 x)
                          { const NavNode& c = nav.Nodes()[x];
                            return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                   !WallBetween(nav, c.mX, tx, c.mY, c.mHalf); },
                          SligWays(nav, world, false), way))
        {
            continue;
        }
        // (the cells it goes over: the path is of edges)
        std::vector<s32> cells{mateFrom};
        for (const s32 e : way)
        {
            cells.push_back(nav.Edges()[static_cast<std::size_t>(e)].mTo);
        }
        std::vector<Goap::Fact> gives{{Key::Mud(slig.mId), 2}, {Key::Mud(pair), 2}, {Key::Mud(other.mId), 2}};
        std::string names;
        bool barred = false;
        std::vector<const Entity*> below;
        for (const Entity& more : world.mEntities)
        {
            if (!alive(more) || more.mId == other.mId)
            {
                continue;
            }
            const s32 mx = more.mLive ? more.mLiveX : more.CentreX();
            const s32 my = more.mLive ? more.mLiveY : more.mY2;
            const s32 mcam = nav.CameraOf(mx, my - 5);
            bool onWay = mcam != mateCam && mcam == tcam;
            for (const s32 n : onWay || mcam == mateCam ? std::vector<s32>{} : cells)
            {
                const NavNode& c = nav.Nodes()[n];
                onWay = onWay || (std::abs(my - c.mY) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == mcam);
            }
            if (!onWay)
            {
                continue;
            }
            barred = barred || more.mInputs[kSligShootsPossessed] != 0;
            gives.push_back({Key::Mud(more.mId), 2});
            names += " and Slig#" + std::to_string(more.mId);
            // (one a spawner made that is after him is not kept to the floor it is seen on: it comes down off the top floor after him,
            // so it is shot where the host finds it, after the others)
            if (mcam == tcam && (std::abs(SpawnedFloorY(more) - ty) > 30 || (more.mSwitch > 1 && more.mInputs[0] == 1)))
            {
                below.push_back(&more);
            }
        }
        if (barred)
        {
            continue;
        }
        // (the Sligs of other floors of that screen, after the first one and the ones level with it: one at a time, the nearest
        // by the way it is walked first. The Stock Yards' path 3, Secret D: "Head left with it, kill the Slig up there, 'look
        // out', shoot the two below", the Sligs of 464 and 564 on the floor under the one of 515: no Slig of the floor shoots at a
        // Slig taken over but the first, which fires 30 frames after it sees him, and he is shot as he comes onto its floor.)
        std::vector<u32> after;
        s32 at = way.empty() ? mateFrom : nav.Edges()[static_cast<std::size_t>(way.back())].mTo;
        while (!below.empty())
        {
            std::size_t best = below.size();
            s32 bestCost = 0;
            s32 bestAt = -1;
            for (std::size_t i = 0; i < below.size(); i++)
            {
                const s32 bx = below[i]->mLive ? below[i]->mLiveX : below[i]->CentreX();
                const s32 by = SpawnedFloorY(*below[i]);
                std::vector<s32> leg;
                s32 cost = 0;
                if (nav.FindPath(at, [&nav, bx, by, tcam](s32 x)
                                 { const NavNode& c = nav.Nodes()[x];
                                   return std::abs(c.mY - by) <= 30 && std::abs(c.mX - bx) <= 200 && std::abs(c.mX - bx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                          !WallBetween(nav, c.mX, bx, c.mY, c.mHalf); },
                                 SligWays(nav, world, false), leg, &cost) &&
                    (best == below.size() || cost < bestCost))
                {
                    best = i;
                    bestCost = cost;
                    bestAt = leg.empty() ? at : nav.Edges()[static_cast<std::size_t>(leg.back())].mTo;
                }
            }
            if (best == below.size())
            {
                break;
            }
            after.push_back(below[best]->mId + 1);
            at = bestAt;
            below.erase(below.begin() + static_cast<std::ptrdiff_t>(best));
        }
        DomainStep shoot = step;
        shoot.mTarget = other.mId + 1;
        shoot.mTargetsAfter = after;
        shoot.mAllOfFloor = !names.empty();
        add("Take over Slig#" + std::to_string(slig.mId) + " for Slig#" + std::to_string(pair) + " to shoot, then that one, from " + std::to_string(node.mX) + "," + std::to_string(node.mY) +
                ", and shoot Slig#" + std::to_string(other.mId) + names + " with it",
            pre, gives, 901, shoot);
    }
}

void Domain::Builder::RunPasts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe)
    {
        return;
    }
    const std::set<s32> alarmCams = AlarmCams(nav, world);
    const std::vector<NavEdge>& edges = nav.Edges();
    const std::vector<NavNode>& nodes = nav.Nodes();
    // (the next cell along the line of node n the way dir, by a walk, or -1)
    const auto along = [&](s32 n, s32 dir, bool overEdge) -> s32
    {
        for (const NavEdge& w : edges)
        {
            if (w.mFrom == n && w.mKind == EdgeKind::eWalk && (nodes[w.mTo].mX - nodes[n].mX) * dir > 0 &&
                (overEdge ? std::abs(nodes[w.mTo].mX - nodes[n].mX) > 3 * NavGraph::GridStep(nodes[n].mHalf) : nodes[w.mTo].mLine == nodes[n].mLine))
            {
                return w.mTo;
            }
        }
        return -1;
    };
    for (const NavEdge& e : edges)
    {
        const NavNode& from = nodes[e.mFrom];
        const NavNode& to = nodes[e.mTo];
        const s32 cell = NavGraph::GridStep(to.mHalf);
        std::vector<u32> facing;
        if (e.mKind != EdgeKind::eWalk || std::abs(to.mX - from.mX) <= 3 * cell || d.mRegions[e.mFrom] < 0 || !LandsBySlig(nav, world, e, &facing, true) || LandsBySlig(nav, world, e) || facing.size() != 1)
        {
            continue;
        }
        const Entity* slig = world.Find(facing[0]);
        if (!slig || d.mStart.Has({Key::Mud(slig->mId), 2}))
        {
            continue;
        }
        const s32 dir = to.mX > from.mX ? 1 : -1;
        // (or, just in, a door off its level: at a run to it, a stop there and in, before its wait to shoot is out, RunPastDoor)
        const s32 doorEdge = RunPastDoor(nav, world, e, *slig);
        bool doorOthers = false;
        for (const Entity& o : world.mEntities)
        {
            const s32 ox = o.mLive ? o.mLiveX : o.CentreX();
            const s32 oy = o.mLive ? o.mLiveY : o.mY2;
            doorOthers = doorOthers || (doorEdge >= 0 && o.mKind == EntityKind::eSlig && o.mId != slig->mId && !o.mGone && o.mSwitch <= 1 && !d.mStart.Has({Key::Mud(o.mId), 2}) &&
                                           std::abs(oy - to.mY) <= 45 && o.mHalf == to.mHalf && nav.CameraOf(ox, oy - 5) == nav.CameraOf(to.mX, to.mY - 5));
        }
        if (doorEdge >= 0 && !doorOthers && d.mRegions[edges[doorEdge].mTo] >= 0)
        {
            const NavNode& door = nodes[edges[doorEdge].mFrom];
            const NavNode& out = nodes[edges[doorEdge].mTo];
            DomainStep step;
            step.mKind = StepKind::eRunPast;
            step.mEntity = slig->mId;
            step.mEdge = e.mFrom;
            step.mOther = static_cast<u32>(edges[doorEdge].mTo);
            step.mTarget = doorEdge + 1;
            add("Run past Slig#" + std::to_string(slig->mId) + " from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " into the door at " + std::to_string(door.mX) + "," +
                    std::to_string(door.mY) + " to " + std::to_string(out.mX) + "," + std::to_string(out.mY),
                {regionFact(e.mFrom)}, {regionFact(edges[doorEdge].mTo)}, 400, step);
            continue;
        }
        // (along to the end of that floor and the drop off it)
        s32 at = e.mTo;
        for (s32 k = 0; k < 40; k++)
        {
            const s32 next = along(at, dir, false);
            if (next < 0)
            {
                break;
            }
            at = next;
        }
        s32 land = -1;
        for (const NavEdge& w : edges)
        {
            if (w.mFrom == at && w.mKind == EdgeKind::eFall && w.mLeft == (dir < 0) && nodes[w.mTo].mY > nodes[at].mY + 45)
            {
                land = w.mTo;
            }
        }
        // (its own wait to shoot, as it was seen or as the map has it; out of its level where he lands; not on his floor)
        s32 delay = slig->mInputs[3];
        for (const SligAt& s : world.mSligs)
        {
            delay = s.mId == slig->mId && s.mSightDelay > 0 ? s.mSightDelay : delay;
        }
        const s32 sx = slig->mLive ? slig->mLiveX : slig->CentreX();
        const s32 sy = slig->mLive ? slig->mLiveY : slig->mY2;
        const s32 sligNode = nav.NodeAt(sx, sy, slig->mHalf, 30);
        if (land < 0 || std::abs(nodes[land].mY - sy) <= 45 || (sligNode >= 0 && nodes[sligNode].mLine == to.mLine) ||
            std::abs(nodes[at].mX - to.mX) * 100 / 624 > delay)
        {
            continue;
        }
        // (only as measured: a drop he goes off, not the end of a line that another one at its height goes on from, which
        // a run goes straight over; and the Slig the only one on its screen at that height. Zulag 3's path 12: the floor of
        // 214 is three lines, 1264..1539, 1564 and 1589..1639, a fall said to be at 1589; he ran on at 214 into the Slig of
        // 1514 and the two by it and was shot, five times over.)
        if (nav.NodeAt(nodes[at].mX + dir * cell, nodes[at].mY, to.mHalf, 12) >= 0)
        {
            continue;
        }
        bool others = false;
        for (const Entity& o : world.mEntities)
        {
            const s32 ox = o.mLive ? o.mLiveX : o.CentreX();
            const s32 oy = o.mLive ? o.mLiveY : o.mY2;
            // (of the map: not one a spawner lets out, which is not there yet. The Rupture Farms return's path 4, camera 4: the alarm's
            // spawner that drops its Slig on the floor of 4004 took the run past away, and the bot walked in over the edge in front of 4004.)
            others = others || (o.mKind == EntityKind::eSlig && o.mId != slig->mId && !o.mGone && o.mSwitch <= 1 && !d.mStart.Has({Key::Mud(o.mId), 2}) &&
                                   std::abs(oy - sy) <= 45 && nav.CameraOf(ox, oy - 5) == nav.CameraOf(sx, sy - 5));
        }
        if (others)
        {
            continue;
        }
        // (on off that screen, where an alarm there lets Sligs out: along the floor he lands on and over the next edge)
        s32 target = land;
        if (alarmCams.count(nav.CameraOf(sx, sy - 5)) != 0)
        {
            target = -1;
            for (s32 k = 0, n = land; k < 40 && n >= 0 && target < 0; k++)
            {
                target = along(n, dir, true);
                n = along(n, dir, false);
            }
        }
        if (target < 0 || d.mRegions[target] < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eRunPast;
        step.mEntity = slig->mId;
        step.mEdge = e.mFrom;
        step.mOther = static_cast<u32>(target);
        add("Run past Slig#" + std::to_string(slig->mId) + " from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " off the end at " + std::to_string(nodes[at].mX) + "," +
                std::to_string(nodes[at].mY) + " and on to " + std::to_string(nodes[target].mX) + "," + std::to_string(nodes[target].mY),
            {regionFact(e.mFrom)}, {regionFact(target)}, 400, step);
    }
}

void Domain::Builder::SligRollPasts()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!nav.Input().mIsAe || !mSaves)
    {
        return;
    }
    const std::vector<NavEdge>& edges = nav.Edges();
    const std::vector<NavNode>& nodes = nav.Nodes();
    // (the next cell the way dir along the floor at height y, by a walk or a roll, or -1)
    const auto along = [&](s32 n, s32 dir, s32 y) -> s32
    {
        const NavNode& at = nodes[n];
        for (s32 k = 0; k < at.mEdgeCount; k++)
        {
            const NavEdge& w = edges[at.mFirstEdge + k];
            const NavNode& to = nodes[w.mTo];
            if ((w.mKind == EdgeKind::eWalk || w.mKind == EdgeKind::eRoll) && (to.mX - at.mX) * dir > 0 && std::abs(to.mX - at.mX) <= NavGraph::GridStep(at.mHalf) && std::abs(to.mY - y) <= 10)
            {
                return w.mTo;
            }
        }
        return -1;
    };
    const s32 cell = NavGraph::GridStep(false);
    std::vector<std::pair<s32, u32>> guarded;
    for (const Entity& slig : world.mEntities)
    {
        // (of the map, awake, full scale (as measured), not made yet; the only one of its screen at that height)
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mLive || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 sx = slig.CentreX();
        const s32 sy = slig.mY2;
        const bool facesLeft = slig.mOp == 1;
        const s32 cam = nav.CameraOf(sx, sy - 5);
        bool others = false;
        for (const Entity& o : world.mEntities)
        {
            others = others || (o.mKind == EntityKind::eSlig && o.mId != slig.mId && !o.mGone && !d.mStart.Has({Key::Mud(o.mId), 2}) && std::abs(o.mY2 - sy) <= 45 && nav.CameraOf(o.CentreX(), o.mY2 - 5) == cam);
        }
        if (others)
        {
            continue;
        }
        // (from a cell of its floor, the way dir, past it and a cell on from the first cell off its screen, or that one where
        // the floor stops there: -1 if it stops first)
        const auto pastTo = [&](s32 n, s32 dir) -> s32
        {
            for (s32 k = 0; k < 10 && n >= 0; k++)
            {
                if ((nodes[n].mX - sx) * dir > 0 && nav.CameraOf(nodes[n].mX, nodes[n].mY - 5) != cam)
                {
                    const s32 on = along(n, dir, sy);
                    return on >= 0 ? on : n;
                }
                n = along(n, dir, sy);
            }
            return -1;
        };
        // In: a walk off a ledge on another screen onto its floor, at most two cells in front of it
        for (std::size_t i = 0; i < edges.size(); i++)
        {
            const NavEdge& e = edges[i];
            const NavNode& from = nodes[e.mFrom];
            const NavNode& land = nodes[e.mTo];
            if (e.mKind != EdgeKind::eFall || e.mHung || e.mWell >= 0 || land.mHalf || std::abs(land.mY - sy) > 10 || d.mRegions[e.mFrom] < 0 || nav.CameraOf(from.mX, from.mY - 5) == cam ||
                nav.CameraOf(land.mX, land.mY - 5) != cam || (land.mX < sx) != facesLeft || land.mX == sx || std::abs(land.mX - sx) > 2 * cell)
            {
                continue;
            }
            const s32 to = pastTo(e.mTo, land.mX < sx ? 1 : -1);
            if (to < 0 || d.mRegions[to] < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eDropPast;
            step.mEntity = slig.mId;
            step.mEdge = static_cast<s32>(i);
            step.mOther = static_cast<u32>(to);
            add("Drop past Slig#" + std::to_string(slig.mId) + " from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " and roll on to " + std::to_string(nodes[to].mX) + "," +
                    std::to_string(nodes[to].mY),
                {regionFact(e.mFrom), {Key::Mud(slig.mId), 0}}, {regionFact(to)}, 800, step);
        }
        // Out: from the last cell of its floor off its screen behind its back, past it to a hoist up at most two cells in
        // front of it
        const s32 dir = facesLeft ? -1 : 1;
        for (std::size_t n = 0; n < nodes.size(); n++)
        {
            const NavNode& q = nodes[n];
            if (q.mHalf || std::abs(q.mY - sy) > 10 || (q.mX - sx) * dir >= 0 || nav.CameraOf(q.mX, q.mY - 5) == cam || d.mRegions[n] < 0)
            {
                continue;
            }
            const s32 first = along(static_cast<s32>(n), dir, sy);
            if (first < 0 || nav.CameraOf(nodes[first].mX, nodes[first].mY - 5) != cam || (nodes[first].mX - sx) * dir >= 0)
            {
                continue;
            }
            s32 r = first;
            while (r >= 0 && (nodes[r].mX - sx) * dir <= 0)
            {
                r = along(r, dir, sy);
            }
            for (s32 k = 0; k < 2 && r >= 0; k++, r = along(r, dir, sy))
            {
                const NavNode& at = nodes[r];
                for (s32 j = 0; j < at.mEdgeCount; j++)
                {
                    const s32 up = at.mFirstEdge + j;
                    const NavEdge& e = edges[up];
                    if (e.mKind != EdgeKind::eHoistUp || nodes[e.mTo].mY > sy - 45 || d.mRegions[e.mTo] < 0)
                    {
                        continue;
                    }
                    DomainStep step;
                    step.mKind = StepKind::eRollPast;
                    step.mEntity = slig.mId;
                    step.mEdge = up;
                    step.mOther = static_cast<u32>(n);
                    step.mTarget = static_cast<u32>(first) + 1;
                    add("Roll past Slig#" + std::to_string(slig.mId) + " from " + std::to_string(q.mX) + "," + std::to_string(q.mY) + " to " + std::to_string(at.mX) + "," + std::to_string(at.mY) + " and up to " +
                            std::to_string(nodes[e.mTo].mX) + "," + std::to_string(nodes[e.mTo].mY),
                        {regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}}, {regionFact(e.mTo)}, 300, step);
                    guarded.push_back({up, slig.mId});
                }
            }
        }
    }
    // (the plain crossing up such a hoist with the Slig dead: GoToTask stopped in its cell on the way and was shot)
    for (Goap::Action& action : d.mActions)
    {
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(action.mTag)];
        for (const std::pair<s32, u32>& g : guarded)
        {
            std::vector<Goap::Fact>& pre = action.mPre;
            const Goap::Fact dead{Key::Mud(g.second), 2};
            if (st.mKind == StepKind::eCross && st.mEdge == g.first && std::find(pre.begin(), pre.end(), dead) == pre.end())
            {
                pre.push_back(dead);
            }
        }
    }
}

void Domain::Builder::SligSmashes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& drop : world.mEntities)
    {
        if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch <= 1 || world.Switch(drop.mSwitch) != 0)
        {
            continue;
        }
        // (where it lands: the first floor under it)
        s32 floorY = 0;
        s32 landLine = -1;
        for (const NavNode& n : nav.Nodes())
        {
            if (!n.mRide && n.mHalf == drop.mHalf && std::abs(n.mX - drop.CentreX()) <= NavGraph::GridStep(drop.mHalf) && n.mY > drop.mY1 && (landLine < 0 || n.mY < floorY))
            {
                landLine = n.mLine;
                floorY = n.mY;
            }
        }
        for (const Entity& slig : landLine >= 0 ? world.mEntities : NoneOf<Entity>())
        {
            const s32 at = slig.mKind == EntityKind::eSlig ? SligNode(nav, slig) : -1;
            if (at < 0 || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != drop.mHalf || d.mStart.Has({Key::Mud(slig.mId), 2}) || nav.Nodes()[at].mLine != landLine ||
                slig.mBeatMax <= slig.mBeatMin || drop.CentreX() < slig.mBeatMin || drop.CentreX() > slig.mBeatMax)
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                const s32 use = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == drop.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                // (not from its floor: it would see him at the lever)
                if (use < 0 || nav.Nodes()[use].mLine == landLine)
                {
                    continue;
                }
                DomainStep step;
                step.mKind = StepKind::eSmashSlig;
                step.mEntity = lever.mId;
                step.mOther = slig.mId;
                step.mEdge = use;
                add("Drop Dropper#" + std::to_string(drop.mId) + " on Slig#" + std::to_string(slig.mId) + " with Lever#" + std::to_string(lever.mId), {regionFact(use), {Key::Mud(slig.mId), 0}},
                    {{Key::Mud(slig.mId), 2}}, 400, step);
            }
        }
    }
}

// AE, saving them: a Slig awake that stands under a drill a lever of its own floor drops (by way of a timer or not), that
// lever reached by a hop onto its floor from a ledge that is climbed up to from below. Hung from the ledge until it turns
// its back, up, and the hop over to hang from the end of its floor; up again as it next turns its back, and the lever
// pulled: the drill comes down on it before it has turned round (HangDrillSligTask). TrapSligTask::Find wants the lever
// off the Slig's floor. Bonewerkz' path 3, Secret 24, the Slig of 562,860 under the drill of 550..575 and the lever of
// 587: "Jump and hang from the right ledge, hoist up, turn around and hop after the Slig turns away, to hang from the
// middle platform. When he turns again, immediately hoist up and pull the lever to kill him." The Mudokons level with it
// on its screen are rescued once it is dead: the plan with it alive went onto the lift of its floor and he was shot.
void Domain::Builder::HangDrillSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!nav.Input().mIsAe || !nav.Input().mSaves)
    {
        return;
    }
    for (const Entity& slig : world.mEntities)
    {
        const s32 at = slig.mKind == EntityKind::eSlig ? SligNode(nav, slig) : -1;
        if (at < 0 || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = nav.Nodes()[at].mY;
        bool found = false;
        for (const Entity& drill : world.mEntities)
        {
            // (one that comes down once when its switch goes on, onto the Slig where it stands, and a beat no wider than
            // the drill and two cells each side: it turns on the spot under it, Slig::WaitOrWalk stopping it two cells
            // short of an end. The bounds of Secret 24's Slig are 525..624, the drill 550..575.)
            if (drill.mKind != EntityKind::eDrill || drill.mGone || drill.mInputs[0] != 2 || drill.mHalf != slig.mHalf || drill.mSwitch <= 1 || world.Switch(drill.mSwitch) != 0 ||
                drill.mX2 - drill.mX1 > drill.mY2 - drill.mY1 || std::abs(drill.mY2 - sy) > 15 || sx < drill.mX1 || sx > drill.mX2 ||
                (slig.mBeatMax > slig.mBeatMin && (slig.mBeatMin < drill.mX1 - 2 * NavGraph::GridStep(slig.mHalf) || slig.mBeatMax > drill.mX2 + 2 * NavGraph::GridStep(slig.mHalf))))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || lever.mHalf != slig.mHalf || world.Switch(lever.mSwitch) != 0)
                {
                    continue;
                }
                bool drops = lever.mSwitch == drill.mSwitch;
                for (const Entity& timer : world.mEntities)
                {
                    drops = drops || (timer.mKind == EntityKind::eSwitchLogic && timer.mHoldOnly && timer.mInputs[0] == lever.mSwitch && timer.mSwitch == drill.mSwitch && timer.mInputs[5] <= 5);
                }
                if (!drops)
                {
                    continue;
                }
                const s32 lx = lever.CentreX();
                for (std::size_t i = 0; i < nav.Edges().size(); i++)
                {
                    // (the hop lands on the Slig's floor a cell from the lever, the lever between there and the Slig, from
                    // a ledge on the far side of it)
                    const NavEdge& hop = nav.Edges()[i];
                    if (hop.mKind != EdgeKind::eHop)
                    {
                        continue;
                    }
                    const NavNode& land = nav.Nodes()[hop.mTo];
                    const NavNode& from = nav.Nodes()[hop.mFrom];
                    if (land.mLine != nav.Nodes()[at].mLine || from.mLine == land.mLine || std::abs(lx - land.mX) > 30 || (lx - land.mX) * (sx - land.mX) <= 0 || std::abs(sx - land.mX) <= std::abs(lx - land.mX) ||
                        (from.mX - land.mX) * (sx - land.mX) >= 0 || std::abs(from.mY - land.mY) > 45)
                    {
                        continue;
                    }
                    s32 hoist = -1;
                    for (std::size_t k = 0; k < nav.Edges().size() && hoist < 0; k++)
                    {
                        const NavEdge& up = nav.Edges()[k];
                        if (up.mKind == EdgeKind::eHoistUp && up.mTo == hop.mFrom && nav.Nodes()[up.mFrom].mY > from.mY + 40)
                        {
                            hoist = static_cast<s32>(k);
                        }
                    }
                    if (hoist < 0)
                    {
                        continue;
                    }
                    DomainStep step;
                    step.mKind = StepKind::eHangDrillSlig;
                    step.mEntity = lever.mId;
                    step.mOther = slig.mId;
                    step.mEdge = static_cast<s32>(i);
                    step.mTarget = static_cast<u32>(hoist);
                    add("Drop Drill#" + std::to_string(drill.mId) + " on Slig#" + std::to_string(slig.mId) + " with Lever#" + std::to_string(lever.mId) + ", hung from its floor's end at " + std::to_string(land.mX) + "," +
                            std::to_string(land.mY),
                        {regionFact(nav.Edges()[static_cast<std::size_t>(hoist)].mFrom), {Key::Mud(slig.mId), 0}, {Key::Switch(lever.mSwitch), 0}},
                        {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, regionFact(hop.mTo)}, 400, step);
                    found = true;
                }
            }
        }
        if (!found)
        {
            continue;
        }
        // (the rescues of the Mudokons level with it on its screen: with it dead)
        const s32 cam = nav.CameraOf(sx, sy - 5);
        for (Goap::Action& a : d.mActions)
        {
            const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
            const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
            if (!mud || mud->mGone || mud->mHalf != slig.mHalf)
            {
                continue;
            }
            // (where it is, or where the map put it: one on a lift the zone by it has sent down is back up on it after)
            const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
            const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
            const bool level = (std::abs(my - sy) <= 30 && nav.CameraOf(mx, my - 5) == cam) || (std::abs(mud->mY2 - sy) <= 30 && nav.CameraOf(mud->CentreX(), mud->mY2 - 5) == cam);
            if (level && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(slig.mId), 2}) == a.mPre.end())
            {
                a.mPre.push_back({Key::Mud(slig.mId), 2});
            }
        }
    }
    // A Mudokon the map puts on a lift's stop that a lift mover brings the lift to, carried off it now (a zone has sent the
    // lift down): brought back up by that mover's switch before it is rescued. Secret 24: #20022 on lift 21, sent down
    // into the drills of 28 by the zone of switch 20, "You should pull that Mudokon out of the fire in the nick of time"
    // with the lever of 29. Led off the lift at the bottom instead, it was drilled.
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        if (!mud || mud->mGone || !mud->mLive)
        {
            continue;
        }
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eLiftStop && f.mSwitch > 1 && world.Switch(f.mSwitch) == 0 && mud->CentreX() >= f.mX1 && mud->CentreX() <= f.mX2 && std::abs(mud->mY2 - f.mY1) <= 10 &&
                std::abs(mud->mLiveY - f.mY1) > 30 && mud->mLiveX >= f.mX1 && mud->mLiveX <= f.mX2 && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(f.mSwitch), 1}) == a.mPre.end())
            {
                a.mPre.push_back({Key::Switch(f.mSwitch), 1});
            }
        }
    }
}

void Domain::Builder::AlarmSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    for (const auto& alarm : AlarmSpawners(nav, world))
    {
        std::set<s32> regions;
        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& top = nav.Nodes()[e.mFrom];
            if (e.mKind != EdgeKind::eHoistDown || InBeamArea(top, *alarm.second) || !InBeamArea(nav.Nodes()[e.mTo], *alarm.second) || top.mRide || !regions.insert(mD.mRegions[e.mFrom]).second)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eAlarmHang;
            step.mEdge = e.mFrom;
            step.mEntity = alarm.first->mId;
            step.mOther = static_cast<u32>(alarm.second->mAlarm);
            add("Set off the alarm for Slig#" + std::to_string(alarm.first->mId) + " hung from " + std::to_string(top.mX) + "," + std::to_string(top.mY), {regionFact(e.mFrom)},
                {{Key::Switch(World::HazardSwitch(alarm.first->mId)), 1}}, 400, step);
        }
    }
}

// AO: the beast he rides eating honey is only got off it by bees: a nest's swarm let out after him, and led past it (Elum's
// VTakeDamage from the BeeSwarm, then Brain_1_HoneyAddiction gives the honey up). From three cells past it on the side
// away from the nest. Scrabania's path 4: "Pull the lever and jump back down. Run to the left right past the Elum. The
// bees will swarm him until he loses his appetite."
// AO: Paramites up webs over a floor (they come down once he is past them, Paramite::Brain_1_SurpriseWeb), with a foot switch
// on the way back whose rocks come down behind it, on the side they come from: run in past them to set them coming down, back
// at a run to the rocks' far side, to the switch through what is between at a roll as they follow, off the switch a cell and
// on again as they set upon him: the rocks come down on them (PlateAmbushTask). Measured, paramonia_temple path 5 (build-bot/
// t2/p5m.txt): run from 3612 to 4561 past the webs of 4436 and 4536, back at a run to 3612, 40 frames there, walked to 3562
// and rolled to the switch of 9 at 3412: its rock had one of them at 3662; off to 3387, and on again 50 frames after the roll
// ended, as the other two ran at him: the rocks had both. The walkthrough: "Drop and roll in mid-run to slip beneath the
// barrier and roll across the plate just in time to crush the pursuing Paramites." What it gives: the corners of the
// Paramites that patrol that floor (World::ParamiteCornerSwitch), gone with them.
void Domain::Builder::PlateAmbushes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe)
    {
        return;
    }
    // (the webs that are dead: their floors open, GameView's MarkPlateWebs)
    for (const Entity& web : world.mEntities)
    {
        if (web.mKind == EntityKind::eParamite && web.mInputs[0] != 0 && world.Switch(World::HazardSwitch(web.mId)) != 0)
        {
            mD.mStart.Set(Key::Switch(World::HazardSwitch(web.mId)), 1);
        }
    }
    for (const Entity& plate : world.mAoPlates)
    {
        if (plate.mGone || plate.mInputs[0] != 1 || plate.mSwitch <= 1)
        {
            continue;
        }
        const s32 px = plate.CentreX();
        const s32 cell = NavGraph::GridStep(plate.mHalf);
        // (its rocks, all on one side of it within 220)
        s32 dir = 0;
        s32 far = 0;
        for (const Entity& drop : world.mEntities)
        {
            if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch != plate.mSwitch || drop.mHalf != plate.mHalf || drop.mY2 >= plate.mY2)
            {
                continue;
            }
            const s32 off = drop.CentreX() - px;
            if (std::abs(off) < 50 || std::abs(off) > 220 || (dir != 0 && (off > 0 ? 1 : -1) != dir))
            {
                dir = 99;
                break;
            }
            dir = off > 0 ? 1 : -1;
            far = dir > 0 ? std::max(far, drop.CentreX()) : (far == 0 ? drop.CentreX() : std::min(far, drop.CentreX()));
        }
        if (dir != 1 && dir != -1)
        {
            continue;
        }
        // (the webs beyond them, and the floor under: that of a Paramite of the map that patrols, by its height)
        s32 webFar = 0;
        for (const Entity& web : world.mEntities)
        {
            const s32 wx = web.CentreX();
            if (web.mKind == EntityKind::eParamite && !web.mGone && web.mInputs[0] != 0 && web.mHalf == plate.mHalf && (wx - far) * dir > 300 && (wx - far) * dir < 1500)
            {
                webFar = webFar == 0 ? wx : (dir > 0 ? std::max(webFar, wx) : std::min(webFar, wx));
            }
        }
        if (webFar == 0)
        {
            continue;
        }
        std::vector<Goap::Fact> gives;
        // (the webs' own: their floor is shut till they are dead, GameView's MarkPlateWebs)
        for (const Entity& web : world.mEntities)
        {
            const s32 wx = web.CentreX();
            if (web.mKind == EntityKind::eParamite && web.mInputs[0] != 0 && web.mHalf == plate.mHalf && (wx - far) * dir > 300 && (wx - far) * dir < 1500)
            {
                if (web.mGone)
                {
                    mD.mStart.Set(Key::Switch(World::HazardSwitch(web.mId)), 1);
                }
                else
                {
                    gives.push_back({Key::Switch(World::HazardSwitch(web.mId)), 1});
                }
            }
        }
        s32 floorY = 0;
        for (const Entity& para : world.mEntities)
        {
            if (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mInputs[5] != 0 && para.mHalf == plate.mHalf && para.mInputs[6] <= webFar + 30 && para.mInputs[7] >= webFar - 30)
            {
                floorY = para.mInputs[5];
                for (s32 side = 0; side <= 1; side++)
                {
                    if (world.Switch(World::ParamiteCornerSwitch(para.mId, side)) == 0)
                    {
                        gives.push_back({Key::Switch(World::ParamiteCornerSwitch(para.mId, side)), 1});
                    }
                }
            }
        }
        if (gives.empty())
        {
            continue;
        }
        // (the cells: past the last web, the rocks' far side, two cells back from there toward the switch, the switch, and
        // the cell off it on the near side)
        const s32 past = nav.NodeAt(webFar + dir * cell, floorY, plate.mHalf, 12);
        // (a foot switch's TLV reaches down below the floor it is set in: its bottom is some 22 under it)
        const s32 back = nav.NodeAt(far, plate.mY2, plate.mHalf, 30);
        const s32 on = nav.NodeAt(px, plate.mY2, plate.mHalf, 30);
        const s32 off = on >= 0 ? nav.NodeAt(nav.Nodes()[on].mX - dir * cell, nav.Nodes()[on].mY, plate.mHalf, 12) : -1;
        if (past < 0 || back < 0 || on < 0 || off < 0 || mD.mRegions[back] < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::ePlateAmbush;
        step.mEntity = static_cast<u32>(on);
        step.mEdge = back;
        step.mOther = static_cast<u32>(past) | (static_cast<u32>(off) << 16);
        add("Set the web Paramites by " + std::to_string(webFar) + " coming down and drop the rocks of foot switch " + std::to_string(plate.mSwitch) + " at " + std::to_string(px) +
                " on them",
            {regionFact(back)}, gives, 900, step);
    }
}

// AO: a Paramite that patrols its floor, led over a foot switch that drops a rock behind him, onto it. One on its own
// follows him some 200 behind as he walks away from it, and stops when he does (measured: paramonia_temple path 5, from
// 560 by the Paramite of 465, walked right without a stop over the switch of 8 at 2577..2601 and on to 2676, it came on
// behind him from screen to screen, and the rock of 2503 had it at 2477, about 30 frames after he was on the switch;
// stopped at 2638, it stopped at 2438 and the rock missed). Away from its floor it is no longer to be feared at its
// corners (World::ParamiteCornerSwitch), dead or not. The walkthrough: "you will capture the attention of a Paramite who
// will follow you to the previous screen ... Keep on running to the right crossing a pressure plate and crushing the
// pursuing Paramite."
void Domain::Builder::PlateLures()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mInputs[0] != 0 || para.mInputs[5] == 0)
        {
            continue;
        }
        const s32 sw0 = World::ParamiteCornerSwitch(para.mId, 0);
        const s32 sw1 = World::ParamiteCornerSwitch(para.mId, 1);
        // (its corners as they are now, meat or no meat: ParamiteCorners sets them only when he carries some, and with none
        // a Paramite crushed by the rock of a foot switch was still feared at its corner. paramonia_temple path 5.)
        for (const s32 sw : {sw0, sw1})
        {
            if (world.Switch(sw) != 0)
            {
                mD.mStart.Set(Key::Switch(sw), 1);
            }
        }
        if (para.mGone || (world.Switch(sw0) != 0 && world.Switch(sw1) != 0))
        {
            continue;
        }
        const s32 floorY = para.mInputs[5];
        s32 px = para.mX1;
        bool away = false;
        for (const ParamiteAt& p : world.mParamites)
        {
            if (p.mId == para.mId)
            {
                px = p.mX;
                away = std::abs(p.mY - floorY) > 30;
            }
        }
        const s32 cell = NavGraph::GridStep(para.mHalf);
        bool added = away;
        for (const Entity& plate : world.mAoPlates)
        {
            if (added || plate.mGone || plate.mInputs[0] != 1 || plate.mSwitch <= 1 || plate.mHalf != para.mHalf || std::abs(plate.mY2 - floorY) > 30)
            {
                continue;
            }
            const s32 fx = plate.CentreX();
            const s32 dir = fx > px ? 1 : -1;
            // (a rock it drops behind him, between it and the switch)
            bool rock = false;
            for (const Entity& drop : world.mEntities)
            {
                const s32 behind = (fx - drop.CentreX()) * dir;
                rock = rock || (drop.mKind == EntityKind::eDropper && !drop.mGone && drop.mSwitch == plate.mSwitch && drop.mHalf == para.mHalf && drop.mY2 < floorY &&
                                (drop.CentreX() - px) * dir > 0 && behind >= 50 && behind <= 220);
            }
            if (!rock)
            {
                continue;
            }
            // (from three to five cells from it on that side, and on to two to five cells past the switch: along floors of
            // its height and walks alone, screen to screen. Past 2589 the floor goes on to 2663, at the screen's edge.)
            s32 from = -1;
            s32 to = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mHalf != para.mHalf || c.mRide || c.mHazard || std::abs(c.mY - floorY) > 10 || mD.mRegions[n] < 0)
                {
                    continue;
                }
                const s32 off = (c.mX - px) * dir;
                if (off >= 3 * cell && off <= 5 * cell && nav.CameraOf(c.mX, c.mY - 5) == nav.CameraOf(px, floorY - 5) && (from < 0 || off < (nav.Nodes()[from].mX - px) * dir))
                {
                    from = static_cast<s32>(n);
                }
                const s32 past = (c.mX - fx) * dir;
                if (past >= 2 * cell && past <= 5 * cell && (to < 0 || past < (nav.Nodes()[to].mX - fx) * dir))
                {
                    to = static_cast<s32>(n);
                }
            }
            if (from < 0 || to < 0)
            {
                continue;
            }
            std::vector<s32> way;
            const NavGraph::EdgeCost walks = [&nav, floorY](const NavEdge& e) -> s32
            {
                return e.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[e.mTo].mY - floorY) <= 10 ? 1 : -1;
            };
            if (!nav.FindPath(from, to, walks, way))
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::ePlateLure;
            step.mEntity = para.mId;
            step.mEdge = from;
            step.mOther = static_cast<u32>(to);
            add("Lead Paramite#" + std::to_string(para.mId) + " from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY) + " over the foot switch of " +
                    std::to_string(plate.mSwitch) + " at " + std::to_string(fx) + " to " + std::to_string(nav.Nodes()[to].mX),
                {regionFact(from)}, {{Key::Switch(sw0), 1}, {Key::Switch(sw1), 1}}, 600, step);
            added = true;
        }
    }
}

// AE, with Mudokons to save: the car is stopped short of blind Mudokons on its floor, and he gets out there (RideCarTask).
// A Slig that walks among them, and that a Slig taken over behind can shoot (SligBursts), is dead before the car is driven
// to that floor. (The Mines' path 10: the car comes down the wall at 1412 onto the screen of the four blind Mudokons, by
// the Slig of 1287, and it shot him the moment he was out, 160 times over.)
void Domain::Builder::CarStopSligs()
{
    if (!mSaves || !mNav.Input().mIsAe || mShotFromBehind.empty())
    {
        return;
    }
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (Goap::Action& action : d.mActions)
    {
        const DomainStep& step = d.mSteps[action.mTag];
        // (and the Slig that is to shoot it, asleep: taken over before a lever on its floor and screen is pulled. The
        // lever's pull and the walk by it wake it, and woken next to him it is run from, off where it can be taken over
        // from. The Mines' path 10: Lever#19001 at 860,600 by the Slig asleep at 938, fled up the well at 1261.)
        const Entity* lever = step.mKind == StepKind::eUse ? world.Find(step.mEntity) : nullptr;
        for (const u32 id : lever ? mShootsFromBehind : std::set<u32>{})
        {
            const Entity* slig = world.Find(id);
            const Goap::Fact gone{Key::Mud(id), 2};
            if (slig && slig->mState == 1 && slig->mHalf == lever->mHalf && std::abs(slig->mY2 - lever->mY2) <= 30 &&
                nav.CameraOf(slig->CentreX(), slig->mY2 - 5) == nav.CameraOf(lever->CentreX(), lever->mY2 - 5) && !d.mStart.Has(gone) &&
                std::find(action.mPre.begin(), action.mPre.end(), gone) == action.mPre.end())
            {
                action.mPre.push_back(gone);
            }
        }
        if (step.mKind != StepKind::eRide || step.mEdge < 0)
        {
            continue;
        }
        const NavNode& dest = nav.Nodes()[step.mEdge];
        for (const NavLine& line : nav.Input().mLines)
        {
            const s32 lx1 = std::min(line.mX1, line.mX2);
            const s32 lx2 = std::max(line.mX1, line.mX2);
            const s32 floorY = line.mY1 + (dest.mHalf ? 10 : 20);
            if (line.mType != kMineCarFloor || dest.mX < lx1 || dest.mX > lx2 || std::abs(dest.mY - floorY) > 12)
            {
                continue;
            }
            for (const u32 id : mShotFromBehind)
            {
                const Entity* slig = world.Find(id);
                const Goap::Fact dead{Key::Mud(id), 2};
                if (!slig || slig->mHalf != dest.mHalf || d.mStart.Has(dead) || std::find(action.mPre.begin(), action.mPre.end(), dead) != action.mPre.end())
                {
                    continue;
                }
                const s32 tx = slig->mLive ? slig->mLiveX : slig->CentreX();
                const s32 ty = slig->mLive ? slig->mLiveY : slig->mY2;
                const s32 tcam = nav.CameraOf(tx, ty - 5);
                if (tx < lx1 || tx > lx2 || std::abs(ty - floorY) > 30)
                {
                    continue;
                }
                bool blind = false;
                for (const Entity& mud : world.mEntities)
                {
                    blind = blind || (mud.mKind == EntityKind::eMudokon && mud.mBlind && !mud.mGone && mud.mHalf == dest.mHalf && std::abs(mud.mY2 - floorY) <= 30 &&
                                      nav.CameraOf(mud.CentreX(), mud.mY2 - 5) == tcam && !d.mStart.Has({Key::Mud(mud.mId), 1}) && !d.mStart.Has({Key::Mud(mud.mId), 2}));
                }
                if (blind)
                {
                    action.mPre.push_back(dead);
                }
            }
        }
    }
}

} // namespace Bot
