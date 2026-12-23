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
#include "DomainHelpers.hpp"

namespace BotAe {

bool Domain::TurnedOnTheWay(const NavGraph& nav, const World& world, s32 mudX, s32 floorY, bool half, s32 edgeX, s32 sw, s32 value)
{
    static_cast<void>(nav);
    const s32 tall = half ? 30 : 60;
    const s32 now = world.Switch(sw) ? 1 : 0;
    for (const SweepAt& saw : world.mSweeps)
    {
        if (saw.mFlipSwitch != sw || saw.mHalf != half || !saw.mVertical || saw.mY1 > floorY || saw.mY2 + saw.mOffset / 256 < floorY - tall || saw.mX2 < std::min(mudX, edgeX) || saw.mX1 > std::max(mudX, edgeX))
        {
            continue;
        }
        // (its rest with the switch as the way wants it, and the other way)
        const s32 restNow = saw.mNextRest >= 0 ? saw.mNextRest : saw.mRest;
        const s32 restWanted = now == value ? restNow : saw.mFlipRest;
        const s32 restOther = now == value ? saw.mFlipRest : restNow;
        if (restWanted > 0 || restOther < 30)
        {
            continue;
        }
        // (a lever of that switch, or of a timer that turns it, on the floor between the saw and the edge)
        const s32 sawX = (saw.mX1 + saw.mX2) / 2;
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mHalf != half || lever.mSwitch <= 1 || lever.mOp != 2 || std::abs(lever.mY2 - floorY) > 30)
            {
                continue;
            }
            bool turns = lever.mSwitch == sw;
            for (const Entity& logic : world.mEntities)
            {
                turns = turns || (logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mInputs[0] == lever.mSwitch && logic.mSwitch == sw);
            }
            const s32 lx = lever.CentreX();
            if (turns && lx > std::min(sawX, edgeX) && lx < std::max(sawX, edgeX))
            {
                return true;
            }
        }
    }
    return false;
}

const Entity* Domain::SwitchLever(const World& world, s32 sw, bool half, s32* leverSwitch)
{
    if (sw <= 1)
    {
        return nullptr;
    }
    s32 via = sw;
    for (const Entity& logic : world.mEntities)
    {
        via = logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mSwitch == sw && logic.mInputs[0] > 1 ? logic.mInputs[0] : via;
    }
    for (s32 pass = 0; pass < 2; pass++)
    {
        const s32 want = pass == 0 ? sw : via;
        for (const Entity& e : pass == 1 && via == sw ? NoneOf<Entity>() : world.mEntities)
        {
            if ((e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing) && e.mSwitch == want && e.mOp == 2 && e.mHalf == half)
            {
                *leverSwitch = want;
                return &e;
            }
        }
    }
    return nullptr;
}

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
                        const bool drillRoll = e.mKind == EdgeKind::eRoll && nav.Input().mIsAe && nav.Input().mSaves &&
                            !nav.CeilingOver(n.mX, n.mY, n.mHalf) && !nav.CeilingOver(nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY, n.mHalf);
                        if ((e.mKind == EdgeKind::eWalk || drillRoll) && nav.Nodes()[e.mTo].mLine == n.mLine && (nav.Nodes()[e.mTo].mX - n.mX) * side > 0 && !nav.Condition(e, &sw, &value))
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
            if (node >= 0 && !nav.Input().mIsAe && (fy - entity.mY2) * (entity.mHalf ? 2 : 1) > 76 && SackJump(nav, entity, &jumpFrom, &takeoffX, &jumpLeft))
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

std::vector<s32> Domain::PulledFirst(const NavGraph& nav, const World& world, const Entity& lever)
{
    // Levers that open a door between them, where pulling them wakes Fleeches (each its own, or the door's
    // switch all of them): the one the door is quickest to get to from is pulled last, so that he is through it
    // before a Fleech has crawled to him. The switches the others set come first.
    std::vector<s32> first;
    const auto wakes = [&](s32 sw)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eFleech && !e.mGone && sw > 1 && e.mSwitch == sw)
            {
                return true;
            }
        }
        return false;
    };
    for (const Entity& logic : world.mEntities)
    {
        if (logic.mKind != EntityKind::eSwitchLogic || std::find(std::begin(logic.mInputs), std::end(logic.mInputs), lever.mSwitch) == std::end(logic.mInputs))
        {
            continue;
        }
        bool fleeches = wakes(logic.mSwitch);
        for (s32 input : logic.mInputs)
        {
            fleeches = fleeches || wakes(input);
        }
        s32 door = -1;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eDoor && f.mSwitch == logic.mSwitch && door < 0)
            {
                door = nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30);
            }
        }
        if (!fleeches || door < 0)
        {
            continue;
        }
        const NavGraph::EdgeCost any = [](const NavEdge& e)
        {
            return e.mCost;
        };
        // (the last is one of those that wake a Fleech, if any does: the others are done before those)
        bool anyWakes = false;
        for (s32 input : logic.mInputs)
        {
            anyWakes = anyWakes || wakes(input);
        }
        s32 best = 0;
        s32 bestCost = -1;
        // (how far each is from the door, for the order of the rest: the furthest first, a sweep towards the door)
        std::vector<std::pair<s32, s32>> costs;
        for (const Entity& other : world.mEntities)
        {
            if ((other.mKind != EntityKind::eLever && other.mKind != EntityKind::ePullRing) || std::find(std::begin(logic.mInputs), std::end(logic.mInputs), other.mSwitch) == std::end(logic.mInputs) || other.mSwitch <= 1 || (anyWakes && !wakes(other.mSwitch)))
            {
                continue;
            }
            const s32 at = UseNode(nav, other, nullptr);
            std::vector<s32> way;
            s32 cost = 0;
            bool found = at >= 0 && nav.FindPath(at, door, any, way, &cost);
            // (in frames as he really takes them with a Fleech after him: a drop off a ledge is quicker than
            // three cells of floor, which the planner's costs have the other way round)
            cost = 0;
            for (s32 edge : way)
            {
                const NavEdge& e = nav.Edges()[edge];
                const s32 drop = std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY);
                cost += e.mKind == EdgeKind::eWalk ? 9 : (e.mKind == EdgeKind::eFall ? 12 + drop / 10 : (e.mKind == EdgeKind::eHop ? 23 : e.mCost));
            }
            if (found)
            {
                costs.push_back({other.mSwitch, cost});
            }
            if (found && (bestCost < 0 || cost < bestCost))
            {
                bestCost = cost;
                best = other.mSwitch;
            }
        }
        // And what wakes none (the walkthrough: "pull the rings first, because the levers wake up the Fleeches")
        // before what wakes one
        if (wakes(lever.mSwitch))
        {
            for (s32 input : logic.mInputs)
            {
                if (input > 1 && input != lever.mSwitch && !wakes(input) && std::find(first.begin(), first.end(), input) == first.end())
                {
                    first.push_back(input);
                }
            }
        }
        s32 own = -1;
        for (const std::pair<s32, s32>& c : costs)
        {
            own = c.first == lever.mSwitch ? c.second : own;
        }
        for (const std::pair<s32, s32>& c : costs)
        {
            if (own >= 0 && c.first != lever.mSwitch && c.second > own && std::find(first.begin(), first.end(), c.first) == first.end())
            {
                first.push_back(c.first);
            }
        }
        if (best == lever.mSwitch)
        {
            for (s32 input : logic.mInputs)
            {
                if (input > 1 && input != lever.mSwitch && std::find(first.begin(), first.end(), input) == first.end())
                {
                    first.push_back(input);
                }
            }
        }
    }
    return first;
}

bool Domain::LeverWalkOfSlig(const NavGraph& nav, const World& world, const DomainStep& st, s32 from, std::vector<s32>& cells)
{
    cells.clear();
    s32 at = from;
    s32 opened = 0;
    for (const u32 plusOne : {st.mOther, st.mLever2})
    {
        const Entity* lever = plusOne != 0 ? world.Find(plusOne - 1) : nullptr;
        if (plusOne == 0 || at < 0)
        {
            break;
        }
        const s32 use = lever && lever->mKind == EntityKind::eLever ? SligUseNode(nav, world, *lever, at, opened, false, nullptr) : -1;
        std::vector<s32> way;
        if (use < 0 || (use != at && !nav.FindPath(at, [use](s32 n)
                                                   { return n == use; },
                                                   SligWaysPastWalls(nav, world, false, opened), way)))
        {
            cells.clear();
            return false;
        }
        cells.push_back(at);
        for (const s32 e : way)
        {
            cells.push_back(nav.Edges()[static_cast<std::size_t>(e)].mTo);
        }
        at = use;
        opened = lever->mSwitch;
    }
    return !cells.empty();
}

s32 Domain::RingMudLever(const World& world, const Entity& mud)
{
    // (the one a cell in front of it, Mudokon::Brain_6_LeverUse)
    const s32 dir = mud.mOp == 1 ? -1 : 1;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch > 1 && lever.mHalf == mud.mHalf && std::abs(lever.mY2 - mud.mY2) <= 30 &&
            (lever.CentreX() - mud.CentreX()) * dir > 0 && std::abs(lever.CentreX() - mud.CentreX()) <= 2 * NavGraph::GridStep(mud.mHalf))
        {
            return lever.mSwitch;
        }
    }
    return 0;
}

bool Domain::CrawlerFor(const NavInput& in, const World& world, const Entity& button, s32* x)
{
    // (the ones about; and the ones of the map whose screen is not: they are where the map has them)
    for (const RockAt& crawler : world.mCrawlers)
    {
        if (crawler.mHalf == button.mHalf && std::abs(crawler.mY - button.mY2) <= 20 && FloorOpen(in, world, crawler.mX, button.CentreX(), crawler.mY, crawler.mHalf))
        {
            if (x)
            {
                *x = crawler.mX;
            }
            return true;
        }
    }
    if (world.mCrawlers.empty() && !world.mCrawlerMine)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eCrawler && !e.mGone && e.mHalf == button.mHalf && std::abs(e.mY2 - button.mY2) <= 20 && FloorOpen(in, world, e.CentreX(), button.CentreX(), button.mY2, e.mHalf))
            {
                if (x)
                {
                    *x = e.CentreX();
                }
                return true;
            }
        }
    }
    return false;
}

} // namespace BotAe
