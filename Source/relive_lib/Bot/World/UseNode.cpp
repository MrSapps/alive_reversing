#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../Planner/DomainHelpers.hpp"

namespace Bot {

s32 Domain::UseNode(const NavGraph& nav, const Entity& entity, bool* faceLeft, s32 firstSide)
{
    const s32 step = NavGraph::GridStep(entity.mHalf);
    const s32 cx = entity.CentreX();
    bool left = false;
    s32 node = -1;
    switch (entity.mKind)
    {
        case EntityKind::eLever:
        {
            // In its TLV, the lever one cell ahead
            const s32 leverX = nav.SnapUp(cx - step / 2, entity.mHalf);
            for (s32 i = 0; i < 2 && node < 0; i++)
            {
                const s32 side = i == 0 ? firstSide : -firstSide;
                const s32 x = leverX + side * step;
                if (x >= entity.mX1 && x <= entity.mX2)
                {
                    node = nav.NodeAt(x, entity.mY2, entity.mHalf, 30);
                    left = side > 0;
                    // (a cell nothing leads into is no place to stand, walled off as it is: the other side then)
                    bool into = false;
                    for (const NavEdge& e : nav.Edges())
                    {
                        into = into || e.mTo == node;
                    }
                    // (nor is one with a wall between it and the lever: Necrum's path 6, the lever at 412,360)
                    const s32 leverNode = nav.NodeAt(leverX, entity.mY2, entity.mHalf, 30);
                    bool reaches = leverNode < 0 || node < 0;
                    for (const NavEdge& e : nav.Edges())
                    {
                        reaches = reaches || (e.mFrom == node && e.mTo == leverNode) || (e.mFrom == leverNode && e.mTo == node);
                    }
                    // (nor one under a ceiling too low to stand up under: a lever is pulled standing. The Scrabanian
                    // Temple's path 2, the lever at 1565,795 with the overhang at 1529..1553 over its left side: rolled
                    // to 1539, he stayed crouched there until the Scrab came. Not one low only for a drill that goes by
                    // overhead: he stands up there when it is away, the Mines' path 4.)
                    if (node >= 0 && i == 0 && (!into || !reaches || (nav.Nodes()[node].mLow && nav.Nodes()[node].mSweepHigh < 0)))
                    {
                        node = -1;
                    }
                    // (AO: nor, with the other side in its box, the first cell past the gap between two cameras: a step back to
                    // it is a step back over the gap (NavGraph's cells past a gap). The Rupture Farms return's path 12, Lever#2003
                    // in 1256..1332 with the gap at 1264: from 1314 to 1264 he went on to 615 and back, "turned back 6 times".)
                    const s32 otherX = leverX - side * step;
                    if (node >= 0 && i == 0 && AoGapCell(nav, node) && otherX >= entity.mX1 && otherX <= entity.mX2 && nav.NodeAt(otherX, entity.mY2, entity.mHalf, 30) >= 0)
                    {
                        node = -1;
                    }
                    // (nor, with another side to it, the cell a door stands in: every way into it waits on a
                    // switch. The Barracks' first path: Lever#7005 at 2187,1500 with the slam door it opens in
                    // the cell at 2162, pulled from 2212.)
                    if (node >= 0 && i == 0)
                    {
                        // (a door, shut, whose box that cell's middle is in: not an electric wall beside it, which
                        // the lever by it is there to turn off. The Mines' path 3, the Slogs' trap at 2337,1500.)
                        bool barred = false;
                        for (const NavFeature& f : nav.Input().mFeatures)
                        {
                            barred = barred || (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mStartClosed && f.mHalf == entity.mHalf && x >= f.mX1 && x <= f.mX2 && entity.mY2 >= f.mY1 - 10 && entity.mY2 <= f.mY2 + 10);
                        }
                        // (and no way into it that does not wait on a switch: a gate he can walk up to from one
                        // side is where its lever is pulled from as ever)
                        for (const NavEdge& e : nav.Edges())
                        {
                            s32 sw = 0;
                            s32 value = 0;
                            barred = barred && (e.mTo != node || nav.Condition(e, &sw, &value));
                        }
                        const s32 other = nav.NodeAt(leverX - side * step, entity.mY2, entity.mHalf, 30);
                        if (barred && other >= 0 && leverX - side * step >= entity.mX1 && leverX - side * step <= entity.mX2)
                        {
                            node = -1;
                        }
                    }
                }
            }
            break;
        }
        case EntityKind::ePullRing:
        {
            // Under the ring, on the floor he can jump up to it from: he reaches 75 and jumps 22
            s32 fy = 0;
            const s32 ringY = entity.mY1 + entity.mInputs[0];
            if (nav.FloorBelow(cx, ringY, entity.mHalf, &fy) >= 0 && fy - ringY <= (entity.mHalf ? 48 : 96))
            {
                node = nav.NodeAt(cx, fy, entity.mHalf, 8);
            }
            if (node < 0)
            {
                node = nav.NodeAt(cx, entity.mY2, entity.mHalf, 40);
            }
            break;
        }
        case EntityKind::eWorkWheel:
        case EntityKind::eHandStone:
        case EntityKind::eBrew:
            node = nav.NodeAt(cx, entity.mY2, entity.mHalf, 40);
            break;
        case EntityKind::eSlapLock:
        {
            // From the cell beside it, facing it (the slap reaches a cell ahead)
            for (s32 i = 0; i < 2 && node < 0; i++)
            {
                const s32 side = i == 0 ? firstSide : -firstSide;
                node = nav.NodeAt(cx + side * step, entity.mY2, entity.mHalf, 30);
                left = side > 0;
            }
            break;
        }
        case EntityKind::eBirdPortal:
        {
            // A few cells off, either side, with nothing between it and the portal
            const s32 at = nav.NodeAt(cx, entity.mY2, entity.mHalf, 30);
            s32 bestCells = 0;
            for (s32 side = -1; side <= 1 && at >= 0; side += 2)
            {
                s32 cur = at;
                for (s32 cells = 1; cells <= 3; cells++)
                {
                    s32 next = -1;
                    const NavNode& n = nav.Nodes()[cur];
                    for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount && next < 0; i++)
                    {
                        const NavEdge& e = nav.Edges()[i];
                        // (nor a door: a walk that waits on a switch. The final Zulag's Shrykull portal at 1287,980, with
                        // the slam door of 200, which its own rescue opens, two cells to the left of it.)
                        s32 sw = 0;
                        s32 value = 0;
                        // (AE, saving them all: or a roll that is one only for a drill going over it, with no ceiling: the Mudomo
                        // vault's path 15, the portal at 1262,719 under the drills that sorry to its angry worker stops. Chanted
                        // for from the portal's own cell, its doves were scared off, every time.)
                        if ((e.mKind == EdgeKind::eWalk) && nav.Nodes()[e.mTo].mLine == n.mLine && (nav.Nodes()[e.mTo].mX - n.mX) * side > 0 && !nav.Condition(e, &sw, &value))
                        {
                            next = e.mTo;
                        }
                    }
                    if (next < 0)
                    {
                        break;
                    }
                    cur = next;
                    if (cells > bestCells)
                    {
                        bestCells = cells;
                        node = cur;
                        left = side > 0;
                    }
                }
            }
            if (node < 0)
            {
                node = at;
            }
            break;
        }
        case EntityKind::eRockSack:
        {
            // It hangs over the floor: the cell under it
            s32 fy = 0;
            if (nav.FloorBelow(cx, entity.mY1, entity.mHalf, &fy) >= 0 && fy - entity.mY2 <= (entity.mHalf ? 50 : 100))
            {
                node = nav.NodeAt(cx, fy, entity.mHalf, 8);
            }
            // (AO's Abe does not jump up as high: one more than 75 over the floor is hit with a running jump off a
            // ledge beside it where there is one. The Scrabanian Temple's path 2: the sack at 564 hangs 84 over the
            // floor, out of reach of a jump up there, and level with the end of the ledge at 527: "jump off the
            // ledge to the right and get the rock that you knocked loose". 76 is an assumed bound: AO sacks at 76
            // or less have only ever been seen hit from under them.)
            s32 jumpFrom = -1;
            s32 takeoffX = 0;
            bool jumpLeft = false;
            if (node >= 0 && (fy - entity.mY2) * (entity.mHalf ? 2 : 1) > 76 && SackJump(nav, entity, &jumpFrom, &takeoffX, &jumpLeft))
            {
                node = jumpFrom;
                left = jumpLeft;
            }
            else if (AoSackOverGap(nav, entity, &jumpFrom, &takeoffX, &jumpLeft))
            {
                node = jumpFrom;
                left = jumpLeft;
            }
            if (node < 0)
            {
                s32 takeoffX = 0;
                SackJump(nav, entity, &node, &takeoffX, &left);
            }
            break;
        }
        case EntityKind::eMine:
            node = nav.NodeAt(cx, entity.mY2, entity.mHalf, 30);
            break;
        case EntityKind::eMudokon:
            // Its own cell: where Abe stands to talk to it is up to the task
            node = nav.NodeAt(entity.mLive ? entity.mLiveX : cx, entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, 30);
            break;
        default:
            break;
    }
    if (faceLeft)
    {
        *faceLeft = left;
    }
    return node;
}

} // namespace Bot
