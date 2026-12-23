#include <cmath>
#include "../TaskBase.hpp"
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

// AO: see ScrabWaryTask::Stint::mRunUp
s32 ScrabWaryTask::RunUpOf(const NavGraph& nav, const NavEdge& hop, const std::vector<char>& hot, s32* land)
{
    if (nav.Input().mIsAe || hop.mKind != EdgeKind::eHop || !hot[static_cast<std::size_t>(hop.mTo)] || hot[static_cast<std::size_t>(hop.mFrom)])
    {
        return -1;
    }
    const s32 way = hop.mLeft ? -1 : 1;
    // (the cell of the floor past where the hop comes down)
    const NavNode& down = nav.Nodes()[static_cast<std::size_t>(hop.mTo)];
    s32 past = -1;
    for (s32 k = down.mFirstEdge; k < down.mFirstEdge + down.mEdgeCount; k++)
    {
        const NavEdge& w = nav.Edges()[static_cast<std::size_t>(k)];
        const NavNode& to = nav.Nodes()[static_cast<std::size_t>(w.mTo)];
        if (w.mKind == EdgeKind::eWalk && hot[static_cast<std::size_t>(w.mTo)] && to.mLine == down.mLine && (to.mX - down.mX) * way > 0)
        {
            past = w.mTo;
        }
    }
    if (past < 0)
    {
        return -1;
    }
    // (a running jump that comes down in the mouth of a well is taken in by it: not a line)
    const NavNode& pastNode = nav.Nodes()[static_cast<std::size_t>(past)];
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if ((f.mKind == FeatureKind::eWellLocal || f.mKind == FeatureKind::eWellExpress) && f.mHalf == pastNode.mHalf && std::abs(f.mY2 - pastNode.mY) <= 30 && pastNode.mX >= f.mX1 - 13 && pastNode.mX <= f.mX2 + 13)
        {
            return -1;
        }
    }
    // (the ledge behind the take-off cell)
    s32 start = hop.mFrom;
    for (s32 step = 0; step < kRunUpCells; step++)
    {
        const NavNode& at = nav.Nodes()[static_cast<std::size_t>(start)];
        s32 back = -1;
        for (s32 k = at.mFirstEdge; k < at.mFirstEdge + at.mEdgeCount; k++)
        {
            const NavEdge& w = nav.Edges()[static_cast<std::size_t>(k)];
            const NavNode& to = nav.Nodes()[static_cast<std::size_t>(w.mTo)];
            if (w.mKind == EdgeKind::eWalk && !hot[static_cast<std::size_t>(w.mTo)] && to.mLine == at.mLine && (to.mX - at.mX) * way < 0)
            {
                back = w.mTo;
            }
        }
        if (back < 0)
        {
            break;
        }
        start = back;
    }
    if (start == hop.mFrom)
    {
        return -1;
    }
    if (land)
    {
        *land = past;
    }
    return start;
}

// AO: how many cells the way goes on along the floor at a run past the running jump's landing, before anything else is to be done there (a lift, a
// hoist, a lever, a stop). What of the way goes on over a gap or a well's mouth of the same floor is part of the run: he doesn't stop for it.
// (Counted by the walks alone it was 3 at the Scrabanian Temple's path 9, from 1439 to the well at 1364, with a thousand pixels of run after it: no
// run-up, and dead there as before.)
s32 ScrabWaryTask::RunOnAfter(const NavGraph& nav, const std::vector<s32>& path, s32 land, bool left)
{
    if (land < 0)
    {
        return 0;
    }
    const s32 way = left ? -1 : 1;
    const NavNode& at = nav.Nodes()[static_cast<std::size_t>(land)];
    s32 on = 0;
    for (std::size_t i = 1; i < path.size(); i++)
    {
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(path[i])];
        const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
        const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
        // (whatever the edge is, as long as it goes on that way on that floor: over the well at 1364 it is a well's edge, and he runs over its mouth)
        if ((to.mX - from.mX) * way <= 0 || std::abs(to.mY - at.mY) > 20)
        {
            break;
        }
        on = std::max(on, (to.mX - at.mX) * way);
    }
    return on / (at.mHalf ? 13 : 25);
}

s32 ScrabWaryTask::RunUpBase(const NavGraph& nav, s32 cur, const std::vector<char>& hot)
{
    if (nav.Input().mIsAe || cur < 0 || hot[static_cast<std::size_t>(cur)])
    {
        return cur;
    }
    for (s32 way = -1; way <= 1; way += 2)
    {
        s32 at = cur;
        for (s32 step = 0; step <= kRunUpCells && at >= 0; step++)
        {
            const NavNode& n = nav.Nodes()[static_cast<std::size_t>(at)];
            for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
            {
                const NavEdge& e = nav.Edges()[static_cast<std::size_t>(k)];
                s32 land = -1;
                if (e.mKind == EdgeKind::eHop && e.mLeft == (way < 0) && RunUpOf(nav, e, hot, &land) >= 0)
                {
                    // (cur is on the run-up of this hop: no further from the take-off than the run-up goes)
                    s32 start = RunUpOf(nav, e, hot, &land);
                    const s32 dist = std::abs(nav.Nodes()[static_cast<std::size_t>(start)].mX - nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX);
                    if (std::abs(n.mX - nav.Nodes()[static_cast<std::size_t>(cur)].mX) <= dist)
                    {
                        return at;
                    }
                }
            }
            // (on, along the ledge the way he is going)
            s32 on = -1;
            for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
            {
                const NavEdge& w = nav.Edges()[static_cast<std::size_t>(k)];
                const NavNode& to = nav.Nodes()[static_cast<std::size_t>(w.mTo)];
                if (w.mKind == EdgeKind::eWalk && !hot[static_cast<std::size_t>(w.mTo)] && to.mLine == n.mLine && (to.mX - n.mX) * way > 0)
                {
                    on = w.mTo;
                }
            }
            at = on;
        }
    }
    return cur;
}

// The frames an edge takes him on a Scrab's floor, counted from when it can see him, as measured in the Mudanchee
// vault's path 5 (build-bot/x52.txt): a cell walked is 9 frames and run 4, a turn 13, a hop or a drop down is seen
// for its last 6 frames and stood up from in 10, through a well and out of the next is 39 to on his feet, up a
// hoist from a stand is 20 to hanging, a running jump up one 7 after the run. dir: the way he faces (0: not known).
static s32 WaryFrames(const NavGraph& nav, const std::vector<s32>& path, std::size_t i, s32& dir)
{
    const NavEdge& e = nav.Edges()[path[i]];
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    const s32 cell = NavGraph::GridStep(from.mHalf);
    const s32 cells = std::abs(to.mX - from.mX) / std::max(1, cell);
    s32 way = to.mX > from.mX ? 1 : to.mX < from.mX ? -1 : 0;
    s32 frames = 0;
    switch (e.mKind)
    {
        case EdgeKind::eWalk:
        {
            // (a run of walk edges one way: he runs four cells or more)
            s32 run = 1;
            for (std::size_t k = i; k > 0 && nav.Edges()[path[k - 1]].mKind == EdgeKind::eWalk && nav.Edges()[path[k - 1]].mLeft == e.mLeft; k--)
            {
                run++;
            }
            for (std::size_t k = i + 1; k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == e.mLeft; k++)
            {
                run++;
            }
            frames = run >= 4 ? 4 : 9;
            // (out of a landing with the way held he is at a run at once, and rolled it is as quick: measured in
            // the Mudanchee trial, down at 937 and at 887 the other way 17 frames later, the turn in that)
            bool landed = false;
            for (std::size_t k = i; k > 0 && nav.Edges()[path[k - 1]].mKind != EdgeKind::eWell; k--)
            {
                // (or out of a teleporter)
                if (nav.Edges()[path[k - 1]].mKind == EdgeKind::eFall || nav.Edges()[path[k - 1]].mKind == EdgeKind::eTeleport)
                {
                    landed = true;
                    break;
                }
                if (nav.Edges()[path[k - 1]].mKind != EdgeKind::eWalk && nav.Edges()[path[k - 1]].mKind != EdgeKind::eRoll)
                {
                    break;
                }
            }
            if (landed)
            {
                frames = 4;
            }
            // (and getting going)
            if (i == 0 || nav.Edges()[path[i - 1]].mKind != EdgeKind::eWalk || nav.Edges()[path[i - 1]].mLeft != e.mLeft)
            {
                frames += 3;
            }
            break;
        }
        case EdgeKind::eRoll:
            // (a roll is as quick as a run; three frames to go down into it)
            frames = 4 + (i == 0 || nav.Edges()[path[i - 1]].mKind != EdgeKind::eRoll ? 3 : 0);
            break;
        case EdgeKind::eFall:
        case EdgeKind::eHoistDown:
            // (with the way on held as he lands he is off 7 frames sooner)
            frames = e.mKind == EdgeKind::eFall && i + 1 < path.size() && (nav.Edges()[path[i + 1]].mKind == EdgeKind::eWalk || nav.Edges()[path[i + 1]].mKind == EdgeKind::eRunJump) ? 9 : 16;
            // (down a hoist that is let down from one side only he turns to it first, 12 frames, and faces that way
            // after: the game turns him (Abe's IsFacingSameDirectionAsHoist). The Scrabanian Temple's path 2: walked
            // left to the hole at 340, he turned right for 12 frames before letting himself down.)
            if (e.mKind == EdgeKind::eHoistDown && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mDir != 2)
            {
                way = e.mLeft ? -1 : 1;
                frames += dir != 0 && dir != way ? 12 : 0;
            }
            break;
        case EdgeKind::eHoistUp:
            way = e.mLeft ? -1 : 1;
            // (and half the climb, for which he still hangs where its box comes by)
            frames = 30;
            break;
        case EdgeKind::eHop:
            frames = cells > 6 ? 39 : 16;
            break;
        case EdgeKind::eRunJump:
            way = e.mLeft ? -1 : 1;
            // (measured: the jump is as quick as the run, 7 frames from the take-off to hanging; and half the
            // climb when it is up to a ledge)
            frames = 3 + 4 * cells + (to.mY < from.mY - 20 ? 10 : 0);
            break;
        case EdgeKind::eWell:
        {
            // (from a run of three cells or more he is in it as he gets there: the run is let go 12 pixels short and
            // the slide takes him in. Else he stops, and the way in is 18 frames.)
            s32 run = 0;
            for (std::size_t k = i; k > 0 && nav.Edges()[path[k - 1]].mKind == EdgeKind::eWalk && (k == i || nav.Edges()[path[k - 1]].mLeft == nav.Edges()[path[i - 1]].mLeft); k--)
            {
                run++;
            }
            way = 0;
            frames = run >= 3 ? 2 : 24;
            break;
        }
        case EdgeKind::eLift:
            // (up off its floor on a lift: out of its reach once the platform has risen a little, some 24 frames from
            // the start, not the whole ride. The Scrabanian Temple's path 5, up from 4461,1279: "get on the elevator and
            // start going up as the Scrab charges". Down, the whole ride.)
            frames = to.mY < from.mY ? 24 : std::max(6, e.mCost);
            break;
        default:
            frames = std::max(6, e.mCost);
            break;
    }
    if (way != 0 && dir != 0 && way != dir && e.mKind != EdgeKind::eHoistDown && e.mKind != EdgeKind::eFall)
    {
        // (the turn out of a landing is 6 frames)
        // (and out of a teleporter 5: measured in the Mudanchee trial, there at f=755 and a cell on at a run by 767)
        frames += i > 0 && (nav.Edges()[path[i - 1]].mKind == EdgeKind::eFall || nav.Edges()[path[i - 1]].mKind == EdgeKind::eTeleport) ? 6 : 13;
    }
    if (way != 0)
    {
        dir = way;
    }
    return frames;
}

// The same without what went before, for finding a way: the turns are counted when the way is timed
static s32 WaryCost(const NavGraph& nav, const NavEdge& e)
{
    const s32 cell = NavGraph::GridStep(nav.Nodes()[e.mFrom].mHalf);
    const s32 cells = std::abs(nav.Nodes()[e.mTo].mX - nav.Nodes()[e.mFrom].mX) / std::max(1, cell);
    switch (e.mKind)
    {
        case EdgeKind::eWalk:
            // (taken to be run)
            return 5;
        case EdgeKind::eFall:
            return 12;
        case EdgeKind::eHoistDown:
            return 16;
        case EdgeKind::eHoistUp:
            return 30;
        case EdgeKind::eHop:
            // (AO: over a gap at the height he is at, the stop for it too, which a running jump over it doesn't have:
            // the Scrabs' nest, the gap at 1476..1527, hopped from a stop at 1464 as the Scrab of the ledge came down)
            return (cells > 6 ? 39 : 16) + (!nav.Input().mIsAe && cells >= 3 && std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY) <= 10 ? 25 : 0);
        case EdgeKind::eRunJump:
            return 3 + 4 * cells + 10;
        case EdgeKind::eWell:
            return 10;
        default:
            return std::max(6, e.mCost);
    }
}

// A hop or a fall that ends in a well in the floor: the cell of floor the well is in, or -1. He is in reach of what
// walks that floor for the last frames of the fall.
static s32 WellFloor(const NavGraph& nav, const NavEdge& e)
{
    if ((e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eFall) || e.mWell < 0)
    {
        return -1;
    }
    const NavFeature& well = nav.Input().mFeatures[e.mWell];
    return nav.NodeAt((well.mX1 + well.mX2) / 2, well.mY2, well.mHalf, 30);
}

ScrabWaryTask::Stint ScrabWaryTask::PlanOnce(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const std::set<s32>& banned, const NavGraph::EdgeCost* allCost)
{
    const NavGraph& nav = bot.Nav();
    Stint stint;
    const bool forUse = use;
    const NavGraph::EdgeCost all = allCost ? *allCost : bot.EdgeCostFn(true);
    const NavGraph::EdgeCost base = [&](const NavEdge& e) -> s32
    {
        // (not by a portal: a stint runs to a cell, the portal is the plan's own step after it. The Scrabanian Temple's path 8: the way back to
        // the right ledge went out by the exit portal at 1489, the way to another area, and was lost there.)
        return banned.count(static_cast<s32>(&e - nav.Edges().data())) || BansPortalEdge(bot.IsAe(), e.mKind, nav.Nodes()[static_cast<std::size_t>(e.mTo)].mX, nav.Nodes()[static_cast<std::size_t>(target)].mX) ? -1 : all(e);
    };
    // By the time it takes, and the less of the Scrab's floor the better
    const auto onto = [&](const NavEdge& e) -> s32
    {
        const s32 well = WellFloor(nav, e);
        return hot[e.mTo] ? e.mTo : (well >= 0 && hot[well] ? well : -1);
    };
    // (a target on its floor, come onto it from off it: the way stays on it to the target. A jump off it to a ledge and a drop back is cheaper by
    // the time on it, and a stint of its own again, a wait for the Scrab again. Where there is no other way, it is allowed.)
    const NavGraph::EdgeCost wary = [&](const NavEdge& e) -> s32
    {
        return base(e) < 0 ? -1 : WaryCost(nav, e) * (onto(e) >= 0 ? 10 : 1);
    };
    if (cur != target && !nav.FindPath(cur, target, wary, stint.mPath))
    {
        return stint;
    }
    // (the target on its floor, or the way ending in a portal on it: the way is to stay on it, see LeavesTheFloorOfATarget)
    const bool stays = !stint.mPath.empty() && StaysOnTheFloor(hot[cur] != 0, hot[target] != 0, nav.Edges()[stint.mPath.back()].mKind == EdgeKind::ePortal && hot[nav.Edges()[stint.mPath.back()].mFrom]);
    if (stays)
    {
        const NavGraph::EdgeCost stayOn = [&](const NavEdge& e) -> s32
        {
            return LeavesTheFloorOfATarget(true, hot[e.mFrom] != 0, hot[e.mTo] != 0, e.mKind == EdgeKind::ePortal) ? -1 : wary(e);
        };
        std::vector<s32> straight;
        if (nav.FindPath(cur, target, stayOn, straight))
        {
            stint.mPath = straight;
        }
    }
    stint.mFound = true;
    for (std::size_t i = 0; i < stint.mPath.size() && stint.mFirst < 0; i++)
    {
        if (onto(nav.Edges()[stint.mPath[i]]) >= 0)
        {
            stint.mFirst = static_cast<s32>(i);
            stint.mOnto = onto(nav.Edges()[stint.mPath[i]]);
        }
    }
    if (stint.mFirst < 0 && (drop < 0 || !hot[drop]))
    {
        return stint;
    }
    s32 dir = 0;
    s32 t = 0;
    if (stint.mFirst < 0)
    {
        // None of its floor on the way, but the thing drops him onto it (measured: he is through the trap door 10
        // frames after the slap begins, down 11 frames later and on his feet 10 after that; 4 if the way on is held)
        stint.mDrop = drop;
        stint.mOnto = drop;
        stint.mLead = 16 + (face != 0 && (bot.Abe().mFacingLeft ? -1 : 1) != face ? 13 : 0);
        // (which way he runs from there is held as he lands, so no turn is counted)
        dir = 0;
        t = 3;
        stint.mAt.push_back({nav.Nodes()[drop].mX, t});
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mFrom == target && e.mTo == drop)
            {
                stint.mEdges.insert(static_cast<s32>(&e - nav.Edges().data()));
            }
        }
        use = false;
        target = drop;
    }
    else
    {
        // Until it can see him (measured): a hop is 17 frames in the air before it is that low, a walk off the
        // end some 12, down a hoist 36, a well 30; and the turn first if he faces the other way
        const NavEdge& first = nav.Edges()[stint.mPath[stint.mFirst]];
        stint.mLead = first.mKind == EdgeKind::eHop ? 17 : first.mKind == EdgeKind::eFall ? 12 : first.mKind == EdgeKind::eHoistDown ? 36 : first.mKind == EdgeKind::eWell ? 30 : 0;
        if ((first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall) && bot.Abe().mFacingLeft != first.mLeft)
        {
            stint.mLead += 13;
        }
        // (AO: a hop off a ledge's end with ledge behind it is run up to and jumped at a run, the run held through the landing)
        if (stint.mFirst == 0 && !bot.IsAe() && first.mKind == EdgeKind::eHop && FallInsteadOfHop(nav, stint.mPath, hot) < 0)
        {
            s32 land = -1;
            const s32 start = RunUpOf(nav, first, hot, &land);
            // (only where the way goes on along that floor for longer than a run takes to stop: a run held through the landing carries him past a
            // lift or a hoist a few steps from it, on along the Scrab's floor. The Scrabanian Temple's path 5: off 4636,1180 to the lift of 4461,
            // over it to 4322 and dead, 130 times; by the hop, never)
            if (start >= 0 && RunOnAfter(nav, stint.mPath, land, first.mLeft) >= kRunOnCells)
            {
                stint.mRunUp = start;
                stint.mRunUpLand = land;
            }
        }
        // (and to the hoist, one let down from one side only: 10 frames, measured on the Scrabanian Temple's path 2)
        if (first.mKind == EdgeKind::eHoistDown && first.mFeature >= 0 && nav.Input().mFeatures[first.mFeature].mDir != 2 && bot.Abe().mFacingLeft != first.mLeft)
        {
            stint.mLead += 10;
        }
    }
    for (std::size_t i = stint.mFirst < 0 ? stint.mPath.size() : static_cast<std::size_t>(stint.mFirst); i < stint.mPath.size(); i++)
    {
        const NavEdge& e = nav.Edges()[stint.mPath[i]];
        const s32 well = WellFloor(nav, e);
        if (well >= 0 && hot[well] && !hot[e.mTo])
        {
            // (down into a well in its floor: in its reach for the last 6 frames of the fall)
            t += 6;
            stint.mAt.push_back({nav.Nodes()[well].mX, t});
        }
        else if (e.mKind == EdgeKind::eWell && !hot[e.mFrom])
        {
            // (onto its floor by a well: he comes out of the well of that floor that leads back the way he came,
            // which is where it first sees him, and is on his feet where he lands 9 frames later)
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            s32 mouth = to.mX;
            for (const NavEdge& g : nav.Edges())
            {
                const NavNode& a = nav.Nodes()[g.mFrom];
                const NavNode& b = nav.Nodes()[g.mTo];
                if (g.mKind == EdgeKind::eWell && hot[g.mFrom] && a.mLine == to.mLine && b.mHalf == from.mHalf && std::abs(b.mX - from.mX) <= 60 && std::abs(b.mY - from.mY) <= 20)
                {
                    mouth = a.mX;
                }
            }
            stint.mAt.push_back({mouth, t});
            t += 9;
            stint.mAt.push_back({to.mX, t});
            dir = to.mX > mouth ? 1 : to.mX < mouth ? -1 : 0;
        }
        else if (e.mKind == EdgeKind::eTeleport)
        {
            // (onto its floor by a teleporter: it sees him as he appears, and he can move a few frames later,
            // facing as he went in). From its floor he is taken some 10 frames after he stops on the plate
            // (measured: stopped at f=725, gone at 735).
            if (hot[e.mFrom])
            {
                t += 9;
                stint.mAt.push_back({nav.Nodes()[e.mFrom].mX, t});
            }
            stint.mAt.push_back({nav.Nodes()[e.mTo].mX, t});
            t += 1;
            stint.mAt.push_back({nav.Nodes()[e.mTo].mX, t});
        }
        else
        {
            t += WaryFrames(nav, stint.mPath, i, dir);
            // (down a hoist off its floor he is in its reach until he hangs: the let down is 24 frames, not the 16
            // that being on his feet after one onto it takes. The Scrabanian Temple's path 2, down at 415,705.)
            if (e.mKind == EdgeKind::eHoistDown && static_cast<s32>(i) != stint.mFirst)
            {
                t += 10;
            }
            // (a well takes him where it is, not where it leads)
            stint.mAt.push_back({nav.Nodes()[e.mKind == EdgeKind::eWell ? e.mFrom : e.mTo].mX, t});
        }
        stint.mEdges.insert(stint.mPath[i]);
        if (!hot[e.mTo])
        {
            stint.mExit = e.mTo;
            break;
        }
    }
    if (stint.mExit < 0)
    {
        // It ends on the Scrab's floor: the thing is used (measured: a slap is 36 frames until he can move, and he
        // has to face it), and a place out of its sight made for. Of the places there are and the ways to them
        // (with a running jump or without), the one that leaves most time.
        if (use && face != 0 && dir != face)
        {
            t += dir != 0 ? 13 : 0;
            dir = face;
        }
        t += use ? 39 : 0;
        if (!stint.mAt.empty())
        {
            stint.mAt.back().second = t;
        }
        std::set<s32> outs;
        for (const NavEdge& e : nav.Edges())
        {
            if (hot[e.mFrom] && !hot[e.mTo])
            {
                outs.insert(e.mTo);
            }
        }
        const std::vector<std::pair<s32, s32>> soFar = stint.mAt;
        const std::set<s32> edgesSoFar = stint.mEdges;
        s32 bestSpare = -100000;
        s32 bestFrames = t;
        // How much there is to a place out of its sight: the cells that can be got to from it without setting foot
        // on the Scrab's floor. A ledge with nothing but that floor round it is a corner to be caught in.
        const auto room = [&](s32 from) -> s32
        {
            std::vector<char> seen(nav.Nodes().size(), 0);
            std::vector<s32> open{from};
            seen[from] = 1;
            s32 count = 0;
            while (!open.empty() && count < 40)
            {
                const s32 node = open.back();
                open.pop_back();
                count++;
                const NavNode& n = nav.Nodes()[node];
                for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[k];
                    if (!seen[e.mTo] && !hot[e.mTo] && onto(e) < 0 && base(e) >= 0)
                    {
                        seen[e.mTo] = 1;
                        open.push_back(e.mTo);
                    }
                }
            }
            return count;
        };
        for (s32 out : outs)
        {
            for (s32 jump = 0; jump < 2; jump++)
            {
                std::vector<s32> back;
                if (!nav.FindPath(target, out, [&](const NavEdge& e) -> s32
                                  { return (!hot[e.mTo] && e.mTo != out) || base(e) < 0 || (jump == 0 && e.mKind == EdgeKind::eRunJump) ? -1 : WaryCost(nav, e); }, back))
                {
                    continue;
                }
                Stint trial;
                trial.mPath = stint.mPath;
                trial.mFirst = stint.mFirst;
                trial.mLead = stint.mLead;
                trial.mDrop = stint.mDrop;
                trial.mAt = soFar;
                trial.mEdges = edgesSoFar;
                s32 tt = t;
                s32 d = dir;
                // (off a trap door he lands facing the way he slapped: the turn into the run is 8 frames)
                if (stint.mDrop >= 0 && !back.empty() && face != 0 && (nav.Edges()[back[0]].mLeft ? -1 : 1) != face)
                {
                    tt += 8;
                }
                for (std::size_t k = 0; k < back.size(); k++)
                {
                    tt += WaryFrames(nav, back, k, d);
                    trial.mAt.push_back({nav.Nodes()[nav.Edges()[back[k]].mKind == EdgeKind::eWell ? nav.Edges()[back[k]].mFrom : nav.Edges()[back[k]].mTo].mX, tt});
                    trial.mEdges.insert(back[k]);
                }
                trial.mOnto = stint.mOnto;
                // (ranked as it would be at the best moment, so that the choice does not change with where the Scrab
                // is while he waits to use a thing and makes for that place after. A crossing that only ends on
                // its floor goes nowhere after by this plan: there the way out is the one that lies away from
                // where the Scrab is now. A place with room to go on from before a corner, if both can be done.)
                s32 spare = Spare(bot, trial, hot, forUse ? true : best);
                if (spare >= 0 && room(out) >= 20)
                {
                    spare += 10000;
                }
                if (spare > bestSpare)
                {
                    bestSpare = spare;
                    bestFrames = tt;
                    stint.mAt = trial.mAt;
                    stint.mEdges = trial.mEdges;
                    stint.mRetreat = out;
                }
            }
        }
        if (stint.mRetreat < 0)
        {
            // Nowhere to go after: no stint to plan
            stint.mFound = false;
        }
        t = bestFrames;
    }
    stint.mFrames = t;
    return stint;
}

ScrabWaryTask::Stint ScrabWaryTask::PlanFor(const Bot& bot, s32 cur, s32 goal, const Entity* entity, const std::vector<char>& hot, bool best)
{
    const NavGraph& nav = bot.Nav();
    Stint out;
    s32 outRank = -100000;
    // (every search of this planning, over the same edges, with the same world: each edge costed once)
    const NavGraph::EdgeCost memoAll = bot.MemoEdgeCost(bot.EdgeCostFn(true));
    // (AO: a lever from either side too, whichever the stint is best from: the Scrabanian Temple's path 9, the lever of 33
    // at the end of the Scrab's floor, pulled from the side he comes in on with no turn)
    bool sides = entity && entity->mKind == EntityKind::eSlapLock;
    if (entity && entity->mKind == EntityKind::eLever && !bot.IsAe())
    {
        // (one on the Scrab's floor: not one past it, whose crossing is the stint, path 2's)
        const s32 at = Domain::UseNode(nav, *entity, nullptr);
        sides = at >= 0 && hot[at];
    }
    for (s32 side = sides ? -1 : 0; side <= (sides ? 1 : 0); side += 2)
    {
        bool faceLeft = false;
        const s32 target = entity ? Domain::UseNode(nav, *entity, &faceLeft, side == 0 ? -1 : side) : goal;
        // (the cell on that side, not the other one for want of it)
        if (target < 0 || (sides && (nav.Nodes()[target].mX > entity->CentreX()) != (side > 0)))
        {
            continue;
        }
        // (a lock whose slap opens the trap door he slaps it from; AO, a lever that does, pulled from it: the Scrabanian
        // Temple's path 5, "wait for the Scrab to be his furthest away from you on the right then run and jump off the
        // right edge and pull the lever as soon as you land", which drops him onto its floor)
        s32 drop = -1;
        const bool leverDrop = entity && entity->mKind == EntityKind::eLever && !bot.IsAe() && nav.Nodes()[target].mTrapDoor >= 0 && nav.Input().mFeatures[nav.Nodes()[target].mTrapDoor].mSwitch == entity->mSwitch;
        if ((sides && entity->mKind == EntityKind::eSlapLock && entity->mInputs[1] > 1 && nav.Nodes()[target].mTrapDoor >= 0 && nav.Input().mFeatures[nav.Nodes()[target].mTrapDoor].mSwitch == entity->mInputs[1]) || leverDrop)
        {
            for (const NavEdge& e : nav.Edges())
            {
                if (e.mFrom == target && e.mKind == EdgeKind::eFall && nav.Nodes()[e.mTo].mY > nav.Nodes()[target].mY + 20 && std::abs(nav.Nodes()[e.mTo].mX - nav.Nodes()[target].mX) <= 2)
                {
                    drop = e.mTo;
                }
            }
        }
        Stint stint = Plan(bot, cur, target, entity != nullptr, sides ? (faceLeft ? -1 : 1) : 0, drop, hot, best, &memoAll);
        stint.mTarget = target;
        stint.mSide = side;
        stint.mSpare = stint.mFound ? Spare(bot, stint, hot, best) : -100000;
        // (the side by how it would be at the best moment, so that it does not change with where the Scrab is)
        const s32 rank = stint.mFound ? Spare(bot, stint, hot, true) : -100000;
        if (stint.mFound && (!out.mFound || rank > outRank))
        {
            out = stint;
            outRank = rank;
        }
    }
    return out;
}

s32 ScrabWaryTask::Spare(const Bot& bot, const Stint& stint, const std::vector<char>& hot, bool best, std::string* note, bool* beatKnown)
{
    if (beatKnown)
    {
        *beatKnown = true;
    }
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    if ((stint.mFirst < 0 && stint.mDrop < 0) || stint.mAt.empty())
    {
        return 1000;
    }
    const NavNode& onto = nav.Nodes()[stint.mOnto >= 0 ? stint.mOnto : nav.Edges()[stint.mPath[stint.mFirst]].mTo];
    s32 spare = 1000;
    // (in the background everything is half as far and half as fast)
    const s32 scale = onto.mHalf ? 2 : 1;
    for (const Domain::LooseScrab& scrab : Scrabs(world))
    {
        if (scrab.mHalf != onto.mHalf || std::abs(scrab.mY - onto.mY) * (onto.mHalf ? 2 : 1) > 30 || Domain::GateBetween(nav, world, scrab.mX, onto.mX, onto.mY, onto.mHalf) || Domain::WallBetween(nav, scrab.mX, onto.mX, onto.mY, onto.mHalf))
        {
            continue;
        }
        // The ends of its beat (of the floor it can get about on)
        s32 lo = scrab.mX;
        s32 hi = scrab.mX;
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (hot[i] && n.mHalf == onto.mHalf && std::abs(n.mY - onto.mY) <= 5)
            {
                lo = std::min(lo, n.mX);
                hi = std::max(hi, n.mX);
            }
        }
        const s32 floorLo = lo;
        const s32 floorHi = hi;
        // (as seen, once it has been seen to stop at both: its TLVs bound it to less than its floor)
        bool seen = false;
        {
            s32 seenLo = 0;
            s32 seenHi = 0;
            if (bot.ScrabBeat(scrab.mId, seenLo, seenHi))
            {
                lo = seenLo;
                hi = seenHi;
                seen = true;
            }
            else
            {
                // Not seen yet: the ends the map gives it, the nearest either side of where the map puts it
                // (it is chased out of them, but it does not walk out of them)
                const Entity* tlv = world.Find(scrab.mId);
                if (tlv)
                {
                    s32 left = -1000000;
                    s32 right = 1000000;
                    for (const std::pair<s32, s32>& b : world.mScrabBoundsLeft)
                    {
                        if (std::abs(b.second - tlv->mY2) <= 30 && b.first <= tlv->CentreX() + 30 && b.first > left)
                        {
                            left = b.first;
                        }
                    }
                    for (const std::pair<s32, s32>& b : world.mScrabBoundsRight)
                    {
                        if (std::abs(b.second - tlv->mY2) <= 30 && b.first >= tlv->CentreX() - 30 && b.first < right)
                        {
                            right = b.first;
                        }
                    }
                    if (left > -1000000 && right < 1000000 && scrab.mX >= left - 30 && scrab.mX <= right + 30)
                    {
                        lo = std::max(lo, left);
                        hi = std::min(hi, right);
                    }
                }
                if (beatKnown && world.ScrabOf(scrab.mId))
                {
                    // (one that is not about yet is where its TLV puts it)
                    *beatKnown = false;
                }
            }
        }
        // (at best: the ends of its beat, and until that has been seen the ends of its floor as well. Chased, or
        // let out, one has been met far outside the ends the map gives it: the Mudanchee vault's path 5. Once it
        // is seen, the best there is to wait for is what its beat gives.)
        std::vector<s32> places{lo, hi};
        if (!seen)
        {
            places.push_back(floorLo);
            places.push_back(floorHi);
        }
        // Seen as it turns at the end of its beat, its back to him, an AO Scrab goes round twice more before it sets
        // off (World::mScrabTurnsAgain): it sees him whichever way it faces (Scrab::CanSeeAbe), and a turn is 12
        // frames in both games. AO's Stock Yards path 6: "wait for the Scrab to be on the right, jump to the bottom of
        // the pit, and running-jump out the far side". Landed at 2463 as the pit's Scrab turned at 2588
        // (f=5767..5778), it set off at 5812; landed just after its turn (4849), at 4858. (Not AE's: counted in the
        // Mudanchee vault's path 5, it was at him at the slap lock.)
        const s32 kTurnFrames = 12;
        // (the frames until it sees him are known to some 6: a hop's 17 is AE's, and AO's down 106 pixels in the
        // Stock Yards was 22 from setting out)
        const s32 kLeadSlack = 6;
        // (the frames that gives him over one that faces him, and which end of its beat is the far one from him)
        s32 awayNow = 0;
        const s32 farEnd = std::abs(hi - stint.mAt.front().first) > std::abs(lo - stint.mAt.front().first) ? hi : lo;
        if (!world.ScrabOf(scrab.mId))
        {
            places = {scrab.mX};
        }
        else if (!best)
        {
            // Where it is, and where it may be by the time it can see him: it runs its beat at the pace it runs at
            // him. If it faces this way it comes as soon as it has stood out its time at the end of its beat (how
            // long it has stood there is known once it has been seen to stop); if it faces away it has to get to
            // the end, turn and stand first.
            places = {scrab.mX};
            const ScrabAt* live = world.ScrabOf(scrab.mId);
            const Entity* tlv = world.Find(scrab.mId);
            if (live && tlv)
            {
                const s32 towards = stint.mAt.front().first < scrab.mX ? -1 : 1;
                const s32 pause = towards < 0 ? tlv->mInputs[1] : tlv->mInputs[2];
                const bool atEnd = scrab.mX - lo < 60 / scale || hi - scrab.mX < 60 / scale;
                s32 free = 0;
                if (live->mFacesLeft != (towards < 0))
                {
                    free = 10 + pause;
                }
                else if (atEnd && bot.ScrabStillSince(scrab.mId) != 0)
                {
                    free = std::max(0, pause - static_cast<s32>(bot.Abe().mFrame - bot.ScrabStillSince(scrab.mId)));
                }
                // (no further than the end of its beat: it does not walk out of it before it has seen him)
                places[0] = std::max(std::min(lo, scrab.mX), std::min(std::max(hi, scrab.mX), places[0] + towards * 76 * std::max(0, stint.mLead - free) / (10 * scale)));
                // (on its way to the far end, by its own pace: turning there as it sees him)
                const s32 pace = bot.ScrabPace10(scrab.mId);
                const bool goingAway = live->mFacesLeft != (towards < 0) && live->mMotion != 0 && pace > 0;
                const s32 arrive = goingAway ? std::abs(farEnd - scrab.mX) * 10 / pace : 0;
                if (world.mScrabTurnsAgain > 0 && goingAway && stint.mLead >= arrive && stint.mLead + kLeadSlack < arrive + kTurnFrames)
                {
                    places[0] = farEnd;
                    awayNow = arrive + kTurnFrames - (stint.mLead + kLeadSlack) + world.mScrabTurnsAgain * kTurnFrames;
                    if (note)
                    {
                        *note += " (turning at " + std::to_string(farEnd) + " as it sees him: " + std::to_string(awayNow) + " frames more)";
                    }
                }
                if (note)
                {
                    *note += " (the Scrab at " + std::to_string(scrab.mX) + (live->mFacesLeft ? " facing left" : " facing right") + ", taken to be at " + std::to_string(places[0]) + " when it sees him)";
                }
            }
        }
        // A stint with a teleporter in it puts him somewhere else on its floor at a stroke (behind it, in the
        // Mudanchee trial): where the Scrab is by then is where it has run to after him, so that is played out. It
        // sets off when its delay is over, runs at him at 7.35 pixels a frame, and is 14 frames turning and
        // setting off again when he is suddenly on its other side (measured: he was there at f=755, it began to
        // turn at 766 and moved at 769; from 895 to 1108 in 29 frames). What is to spare is the least it would still need to get to him.
        bool jumps = stint.mFirst >= 0 && nav.Edges()[stint.mPath[stint.mFirst]].mKind == EdgeKind::eTeleport;
        for (std::size_t i = 1; i < stint.mAt.size(); i++)
        {
            jumps = jumps || (stint.mAt[i].second == stint.mAt[i - 1].second && std::abs(stint.mAt[i].first - stint.mAt[i - 1].first) * scale >= 100);
        }
        if (jumps)
        {
            s32 bestSim = -1000;
            // (at best: also wherever on its floor a chase may have left it, which is where it is when the
            // teleporter is the first of the stint)
            std::vector<s32> from = places;
            if (best)
            {
                from.push_back(floorLo);
                from.push_back(floorHi);
                from.push_back(scrab.mX);
            }
            for (s32 place : from)
            {
                s32 sx10 = place * 10;
                s32 lastDir = 0;
                s32 turnUntil = 0;
                s32 least = 1000;
                std::size_t k = 0;
                const s32 endT = stint.mAt.back().second;
                const ScrabAt* live = world.ScrabOf(scrab.mId);
                // (it sees him once he is on its floor)
                const s32 startAt = stint.mAt.front().second + scrab.mDelay + 3 + (live && !best && live->mFacesLeft != (stint.mAt.front().first < place) ? 8 : 0);
                for (s32 t = 0; t <= endT; t++)
                {
                    while (k + 1 < stint.mAt.size() && stint.mAt[k + 1].second <= t)
                    {
                        k++;
                    }
                    s32 ax = stint.mAt[k].first;
                    if (t >= stint.mAt[k].second && k + 1 < stint.mAt.size() && stint.mAt[k + 1].second > stint.mAt[k].second)
                    {
                        ax += (stint.mAt[k + 1].first - ax) * (t - stint.mAt[k].second) / (stint.mAt[k + 1].second - stint.mAt[k].second);
                    }
                    const s32 dir = ax * 10 > sx10 ? 1 : -1;
                    if (lastDir != 0 && dir != lastDir)
                    {
                        turnUntil = t + 14;
                    }
                    lastDir = dir;
                    if (t >= startAt && t >= turnUntil)
                    {
                        sx10 += dir * 74 / scale;
                    }
                    // (until it sets off it is only too near within a cell and a half, where it strikes at once)
                    const s32 gap10 = std::abs(ax * 10 - sx10) * scale;
                    least = std::min(least, t < startAt ? (gap10 <= 400 ? -1000 : 1000) : (gap10 - 450) / 74);
                }
                bestSim = std::max(bestSim, least);
            }
            spare = std::min(spare, bestSim);
            continue;
        }
        s32 bestHere = -1000;
        for (s32 place : places)
        {
            // (at best: at the far end, turning there as it sees him)
            const s32 away = best && world.ScrabOf(scrab.mId) && place == farEnd && lo != hi && world.mScrabTurnsAgain > 0 ? (1 + world.mScrabTurnsAgain) * kTurnFrames - kLeadSlack : awayNow;
            // It runs 7.6 pixels a frame once its delay is over, and kills what its box is on
            // (and one he comes within a cell and a half of strikes at once, delay or none)
            // (nor may it come by where he is on its way there: a Scrab at a run kills what its box is on, a
            // hanging Abe too)
            s32 least = 1000;
            const s32 swept1 = std::min(place, scrab.mX) - 100 / scale;
            const s32 swept2 = std::max(place, scrab.mX) + 100 / scale;
            // (and where he is between the ends of a long edge, a running jump: every cell of it)
            std::vector<std::pair<s32, s32>> every;
            for (std::size_t i = 0; i < stint.mAt.size(); i++)
            {
                if (i > 0)
                {
                    const std::pair<s32, s32>& a = stint.mAt[i - 1];
                    const std::pair<s32, s32>& b = stint.mAt[i];
                    const s32 steps = std::abs(b.first - a.first) * scale / 25;
                    for (s32 k = 1; k < steps && steps <= 40; k++)
                    {
                        every.push_back({a.first + (b.first - a.first) * k / steps, a.second + (b.second - a.second) * k / steps});
                    }
                }
                every.push_back(stint.mAt[i]);
            }
            for (const std::pair<s32, s32>& at : every)
            {
                // (a hundred pixels off is clear of it: the drop next to one that has just got to the end of its beat)
                const bool near = best ? std::abs(place - at.first) < 100 / scale : (at.first > swept1 && at.first < swept2);
                least = std::min(least, near ? -1000 : scrab.mDelay + 3 + away + std::max(0, std::abs(place - at.first) * scale - 45) * 100 / 735 - at.second);
            }
            bestHere = std::max(bestHere, least);
        }
        spare = std::min(spare, bestHere);
    }
    return spare;
}

ScrabWaryTask::Stint ScrabWaryTask::Plan(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const NavGraph::EdgeCost* all)
{
    const NavGraph& nav = bot.Nav();
    std::set<s32> banned;
    Stint stint;
    // (AO: the first way found, kept for when none leaves time even at its best: gone by anyway, see Wanted)
    Stint first;
    for (s32 tries = 0; tries < 6; tries++)
    {
        stint = PlanOnce(bot, cur, target, use, face, drop, hot, best, banned, all);
        if (tries == 0)
        {
            first = stint;
        }
        if (!stint.mFound || stint.mFirst < 0 || Spare(bot, stint, hot, true) >= kWaryLeast)
        {
            break;
        }
        // Not in time even at the best moment: another way, without this stretch
        const std::size_t before = banned.size();
        for (std::size_t i = static_cast<std::size_t>(stint.mFirst); i < stint.mPath.size(); i++)
        {
            banned.insert(stint.mPath[i]);
            if (!hot[nav.Edges()[stint.mPath[i]].mTo])
            {
                break;
            }
        }
        if (banned.size() == before)
        {
            break;
        }
    }
    // A way that will do at its best moment, but not now: if another that sets out from here will do now, that is
    // the one (the Mudanchee trial: the Fleeches at him on the ledge leave no time to wait for the first). Only
    // with something after him where he waits: else the wait costs nothing, and the other way may be a crossing
    // to another ledge that gets him no nearer (Mudanchee vault path 5: to and fro over the floor for ever).
    if (!best && !bot.GetWorld().mFleechesAwake.empty() && stint.mFound && stint.mFirst >= 0 && Spare(bot, stint, hot, false) < kWaryLeast)
    {
        // (leaving out only the step that goes on from where each came onto its floor, as below)
        std::set<s32> others;
        Stint other = stint;
        for (s32 tries = 0; tries < 6; tries++)
        {
            if (!others.insert(other.mPath[std::min(static_cast<std::size_t>(other.mFirst) + 1, other.mPath.size() - 1)]).second)
            {
                break;
            }
            other = PlanOnce(bot, cur, target, use, face, drop, hot, best, others, all);
            if (!other.mFound || other.mFirst < 0)
            {
                break;
            }
            if (other.mFirst == 0 && Spare(bot, other, hot, true) >= kWaryLeast && Spare(bot, other, hot, false) >= kWaryLeast)
            {
                return other;
            }
        }
    }
    // Nothing left that way: again, leaving out only the step that goes on from where each way that was too slow
    // came onto its floor, so that another way may come onto it and go off it by the same edges (the Mudanchee
    // trial: not along its floor to the well, but by the teleporter that puts him down behind it and then to the
    // same well)
    if (!stint.mFound && !banned.empty())
    {
        banned.clear();
        for (s32 tries = 0; tries < 6; tries++)
        {
            stint = PlanOnce(bot, cur, target, use, face, drop, hot, best, banned, all);
            if (!stint.mFound || stint.mFirst < 0 || Spare(bot, stint, hot, true) >= kWaryLeast ||
                !banned.insert(stint.mPath[std::min(static_cast<std::size_t>(stint.mFirst) + 1, stint.mPath.size() - 1)]).second)
            {
                break;
            }
        }
    }
    if (!stint.mFound && !bot.IsAe())
    {
        return first;
    }
    return stint;
}

bool ScrabWaryTask::Wanted(const Bot& bot, s32 goal, u32 entity, std::string* note, bool chased)
{
    const NavGraph& nav = bot.Nav();
    const s32 cur = bot.AbeNode();
    // (unseen there is no Scrab to wait for, the power runs out while he does: nor when the step at hand is the
    // one the plan has him go unseen for)
    if (cur < 0 || Scrabs(bot.GetWorld()).empty() || bot.GetWorld().mInvisible || (bot.InvisSaved() && bot.InvisChantNow() && bot.GetWorld().mInvisCharge))
    {
        return false;
    }
    // (no waiting for a Scrab with a Fleech after him: one awake of his size and as near as it follows him from,
    // Fleech.cpp's 750 by 260. Those of another screen he left behind are not.)
    // (nor are those that have no way to him)
    std::vector<s32> times;
    for (const RockAt& f : bot.GetWorld().mFleechesAwake)
    {
        if (!chased && f.mHalf == nav.Nodes()[cur].mHalf && std::abs(f.mX - nav.Nodes()[cur].mX) <= 750 && std::abs(f.mY - nav.Nodes()[cur].mY) <= 260)
        {
            if (times.empty())
            {
                times = Domain::FleechTimes(nav, bot.GetWorld(), {cur});
            }
            const s32 at = nav.NodeAt(f.mX, f.mY, f.mHalf, 30);
            if (at < 0 || times[at] < 100000)
            {
                if (note)
                {
                    *note = "over a Scrab's floor: not waited at with a Fleech awake and after him";
                }
                return false;
            }
        }
    }
    const Entity* e = entity ? bot.GetWorld().Find(entity) : nullptr;
    const std::vector<char> hot = Hot(bot);
    if (hot[cur])
    {
        return false;
    }
    const Stint stint = PlanFor(bot, cur, goal, e, hot, true);
    if (!stint.mFound || (stint.mFirst < 0 && stint.mDrop < 0))
    {
        if (note && (chased || !stint.mFound))
        {
            *note = std::string("over a Scrab's floor: ") + (stint.mFound ? "no stretch of it on the way" : "no way found");
        }
        return false;
    }
    // Over the floor of a Scrab that waits before it strikes: this is the way. Over one's that strikes at once:
    // only where there is no other way (the way he is kept off such floors has been enough elsewhere).
    const std::vector<char> waits = Hot(bot, true);
    bool waiting = stint.mDrop >= 0 && waits[stint.mDrop];
    for (s32 edge : stint.mEdges)
    {
        waiting = waiting || waits[nav.Edges()[edge].mTo];
    }
    if (!waiting)
    {
        std::vector<s32> plain;
        // (another way: one that keeps off every floor a Scrab gets at him on)
        const NavGraph::EdgeCost cost = bot.EdgeCostFn();
        if (stint.mDrop < 0 && nav.FindPath(cur, stint.mTarget, [&](const NavEdge& e) -> s32
                                            { return hot[e.mTo] ? -1 : cost(e); }, plain))
        {
            return false;
        }
    }
    if (note)
    {
        *note = "over a Scrab's floor: " + std::to_string(stint.mFrames) + " frames on it, " + std::to_string(stint.mSpare) + " to spare at best";
    }
    // (AO: with no time to spare even at its best, but no other way there at all: this way, gone by anyway after a
    // wait, a try that fails tried again at another moment. The Scrabanian Temple's path 6, over the floors of two
    // Scrabs to the lever on the ledge at 7708.)
    // (not where a Scrab can be sent away on its lift: that is the way then, Domain's eScrabLift. The Scrabanian
    // Temple's door 8, from the alcove behind the stone wall.)
    if (stint.mSpare < kWaryLeast && !bot.IsAe() && !stint.mEdges.empty() && !Domain::AoScrabOnLift(nav, bot.GetWorld()))
    {
        std::vector<s32> plain;
        if (!nav.FindPath(cur, stint.mTarget, bot.EdgeCostFn(), plain))
        {
            if (note)
            {
                *note += ", and no other way: this one anyway";
            }
            return true;
        }
    }
    return stint.mSpare >= kWaryLeast;
}

} // namespace BotAe
