#include "../NavGraph.hpp"
#include "../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "NavGraphHelpers.hpp"

namespace BotAe {

void NavGraph::AddRunJumps(std::vector<NavEdge>& edges, s32 from, s32 dir, bool overLift) const
{
    const NavNode& n = mNodes[from];
    const s32 step = GridStep(n.mHalf);
    // (AO: a hazard cell, a mine, on his floor between his stand and the cell he takes off from: a running jump up a hoist is not made over one,
    // he runs on it. Only the cells he runs on count, not the flight after the take-off: he is high over a floor's mines by then (the Rupture
    // Farms return's path 15 runs up the hoists of 5435, 5510, 5585 and 5685 off the row of seven mines of 5447..5698, from before them). The plain
    // running jumps look for one (mineAhead, the run-up); these were made without. The Stock Yards' path 3: from a stand at 1464,315 up the
    // hoist of 1539 he runs one cell and is on Mine#8011 at 1489.)
    // (what is on the way is told by the feature of the mine that has to be gone first: -1 none, -2 one that can't be got rid of, or two
    // that need different switches. The edge is kept and marked with it (NavEdge::mRunUpClear, as for a mine in the run-up), so that
    // Bot::EdgeCostFn and the Domain refuse it only while that mine is there: the Stock Yards' path 2 goes up that hoist over a mine
    // that is gone by then.)
    const auto mineBetween = [&](s32 x0, s32 x1, std::vector<s32>* more)
    {
        s32 found = -1;
        for (s32 x = std::min(x0, x1); !mInput.mIsAe && x <= std::max(x0, x1); x += step)
        {
            const s32 cell = NodeOnLine(n.mLine, x);
            if (cell >= 0 && std::abs(mNodes[cell].mX - x) <= step / 2 && mNodes[cell].mHazard)
            {
                if (mNodes[cell].mClear < 0)
                {
                    return -2;
                }
                // (a run over several mines with different switches is kept: the first is the edge's condition, the others are NavEdge::mMoreClear)
                if (found >= 0 && found != mNodes[cell].mClear)
                {
                    if (more && std::find(more->begin(), more->end(), mNodes[cell].mClear) == more->end())
                    {
                        more->push_back(mNodes[cell].mClear);
                    }
                    continue;
                }
                found = mNodes[cell].mClear;
            }
        }
        return found;
    };
    // Up a hoist three cells on from a stand: with run held he runs at once, and the jump within the first six
    // frames catches the ledge. From here whether or not there are cells behind him to run up in (the jumps below
    // want those, and under a low ceiling or by a wall there are none). Measured in Bonewerkz' path 1: from
    // 1187,980 on the platform at 1262,900 twenty frames on. (The walkthrough: "sneak to the floor then run and
    // jump to the middle platform".)
    // (only where the floor goes on behind him and is no run-up: under a low ceiling, past a wall. At a floor's
    // end it is as true, and is left out for now: the Fleech rooms' lures are worked out on graphs without it.)
    bool backed = false;
    for (s32 k = 1; k <= 2 && !backed; k++)
    {
        const s32 bx = n.mX - dir * k * step;
        const s32 behind = NodeOnLine(n.mLine, bx);
        backed = behind >= 0 && std::abs(mNodes[behind].mX - bx) <= step / 2 && (mNodes[behind].mLow || mNodes[behind].mHazard || WallBetween(bx, bx + dir * step, n.mY, n.mHalf));
    }
    if (!overLift && backed)
    {
        const s32 hx = n.mX + dir * 3 * step;
        s32 hoistIdx = -1;
        const NavFeature* hoist = FeatureAt(FeatureKind::eHoist, hx, n.mY - 10, n.mHalf, &hoistIdx);
        if (hoist && (hoist->mDir == 2 || (hoist->mDir == 0) == (dir < 0)) && !WallBetween(n.mX, hx, n.mY, n.mHalf) && BarrierBetween(n.mX, hx, n.mY, n.mHalf) < 0)
        {
            const s32 top = NodeAt(hx, hoist->mY1, n.mHalf, 12);
            std::vector<s32> more;
            const s32 mine = mineBetween(n.mX, n.mX + dir * step, &more);
            if (top >= 0 && (n.mY - mNodes[top].mY) * (n.mHalf ? 2 : 1) <= 130 && mine != -2)
            {
                AddEdge(edges, from, top, EdgeKind::eRunJump, NavGraph::kStandJumpCost, hoistIdx, dir < 0);
                edges.back().mX = n.mX + dir * step;
                edges.back().mRunUpClear = mine;
                edges.back().mMoreClear = more;
            }
        }
    }
    // Up a hoist with two cells of run-up, where the floor ends there and there is no third: from a stand with run
    // held he runs at once and is in the air two cells on (measured in the Barracks' war room, below). Bonewerkz'
    // boilers 3 and 4: off the ledge at 1712,960, three cells long with a crate that falls on the two nearer its
    // end, at the hoist at 1587: "then run and jump past the falling crates to reach the door".
    if (!overLift)
    {
        const s32 one = NodeOnLine(n.mLine, n.mX + dir * step);
        const s32 two = NodeOnLine(n.mLine, n.mX + dir * 2 * step);
        const s32 three = NodeOnLine(n.mLine, n.mX + dir * 3 * step);
        const auto plain = [&](s32 node, s32 at)
        {
            return node >= 0 && std::abs(mNodes[node].mX - at) <= step / 2 && !mNodes[node].mHazard && !mNodes[node].mLow && mNodes[node].mLiftStop < 0;
        };
        if (!n.mLow && plain(one, n.mX + dir * step) && plain(two, n.mX + dir * 2 * step) && !(three >= 0 && std::abs(mNodes[three].mX - (n.mX + dir * 3 * step)) <= step / 2) &&
            !WallBetween(n.mX, n.mX + dir * 2 * step, n.mY, n.mHalf))
        {
            const s32 off = mNodes[two].mX;
            const s32 oy = mNodes[two].mY;
            for (s32 k = 3; k >= 2; k--)
            {
                const s32 hx = off + dir * k * step;
                s32 hoistIdx = -1;
                const NavFeature* hoist = FeatureAt(FeatureKind::eHoist, hx, oy - 10, n.mHalf, &hoistIdx);
                if (!hoist)
                {
                    hoist = FeatureAt(FeatureKind::eHoist, hx, oy - (n.mHalf ? 13 : 25), n.mHalf, &hoistIdx);
                }
                if (!hoist || (hoist->mDir != 2 && (hoist->mDir == 0) != (dir < 0)) || WallBetween(off, hx, oy, n.mHalf) || BarrierBetween(n.mX, hx, oy, n.mHalf) >= 0)
                {
                    continue;
                }
                const s32 top = NodeAt(hx, hoist->mY1, n.mHalf, 12);
                std::vector<s32> more;
                const s32 mine = mineBetween(n.mX, off, &more);
                if (top >= 0 && (oy - mNodes[top].mY) * (n.mHalf ? 2 : 1) <= 130 && mine != -2)
                {
                    AddEdge(edges, from, top, EdgeKind::eRunJump, 400, hoistIdx, dir < 0);
                    edges.back().mX = off;
                    edges.back().mRunUpClear = mine;
                    edges.back().mMoreClear = more;
                    break;
                }
            }
        }
    }
    // Room to get up to speed: the cells to the take-off are plain floor
    // (or one of them a hazard that can be got rid of, the jump only once it is: the Scrabanian Temple's path 1, "disarm
    // the bomb ... run to the right jumping from the location of the now-disarmed bomb to clear the remaining ones")
    s32 runUpClear = -1;
    const std::size_t runUpFirst = edges.size();
    struct RunUpMark final
    {
        std::vector<NavEdge>& mEdges;
        std::size_t mFirst;
        const s32& mClear;
        ~RunUpMark()
        {
            for (std::size_t i = mFirst; mClear >= 0 && i < mEdges.size(); i++)
            {
                mEdges[i].mRunUpClear = mClear;
            }
        }
    };
    const RunUpMark mark{edges, runUpFirst, runUpClear};
    s32 x = n.mX;
    s32 runLine = n.mLine;
    for (s32 k = 0; k < kRunUpCells; k++)
    {
        const s32 nx = StepX(x, dir, n.mHalf);
        s32 node = NodeOnLine(n.mLine, nx);
        // (on over the end of his line onto one that goes on from it at its height: a trap door that is shut and
        // the floor past it are one floor to run on. Bonewerkz' path 3: "pull the middle lever to close the
        // trapdoor, then jump over to the left", from 2011,380 on the trap door off the floor's end at 1972,379.
        // Measured: down at 1921,380 across the left lift's shaft, three cells wide.)
        if (overLift && (node < 0 || std::abs(mNodes[node].mX - nx) > step / 2))
        {
            s32 gy = 0;
            const s32 other = FloorNear(nx, n.mY, n.mHalf, 3, &gy);
            node = other >= 0 ? NodeOnLine(other, nx) : -1;
            runLine = node >= 0 && std::abs(mNodes[node].mX - nx) <= step / 2 ? other : runLine;
        }
        const bool clearable = node >= 0 && mNodes[node].mHazard && mNodes[node].mClear >= 0 && runUpClear < 0 && !overLift;
        // (AO: a run-up of a cell or two to the end of his floor will do: with run held from a stand he is off the floor's
        // end the cell after. Measured on Zulag 3's Door #2, path 5's middle platform: from 440,693 running at 336 and in
        // the air at 465 at 339, down at 566 on the far floor at 354, as far as from a full run-up. The guide: "climb to
        // the middle platform ... then jump the gap and stand against the right edge of the screen".)
        const bool floorEnds = node < 0 || std::abs(mNodes[node].mX - nx) > step / 2;
        if (!mInput.mIsAe && !overLift && k >= 1 && floorEnds && !WallBetween(x, x + dir * step, n.mY, n.mHalf))
        {
            break;
        }
        // (AE, a run that saves Mudokons: two cells of run-up to the floor's end, where there is no third behind him (a low
        // ceiling, a wall: `backed`). Measured in the Mines' path 4: from a stand at 2012,1400 facing right, run held five to
        // seven frames then hop, he is off at 2062 and down at 2161 on the floor of 2150..2425 over the gap of the drill at
        // 2087..2110, which a jump from 2037 falls short of. The walkthrough, Secret 9: "Take a couple steps forward, then
        // turn, run and jump to the right over the vertical drill, then climb up".)
        if (mInput.mIsAe && mInput.mSaves && backed && !overLift && k == 2 && floorEnds && !WallBetween(x, x + dir * step, n.mY, n.mHalf))
        {
            break;
        }
        // (and short of a mine on it the same way, a cell of run-up being enough: run on over the mine to take off past
        // it, he was on it before he was off the ground. The Stock Yards' way back, path 2: the jump to the ledge of 515,218
        // taken off at 465 over the mine of 453..477 killed him every time; from 415, off at 440, it catches the ledge.)
        if (!mInput.mIsAe && !overLift && k >= 1 && !floorEnds && mNodes[node].mHazard)
        {
            break;
        }
        if (node < 0 || std::abs(mNodes[node].mX - nx) > step / 2 || (mNodes[node].mHazard && !clearable) || mNodes[node].mLow || mNodes[node].mLiftStop >= 0 || WallBetween(x, x + dir * step, n.mY, n.mHalf))
        {
            return;
        }
        if (clearable)
        {
            runUpClear = mNodes[node].mClear;
        }
        x = nx;
    }
    const s32 takeoff = x;
    const s32 y = mNodes[NodeOnLine(runLine, takeoff)].mY;

    // Up a hoist without stopping: a running jump that passes through a hoist he faces catches the ledge over
    // it (Abe's run jump looks for a hoist where he is). Dear, so that it is only taken when the bot makes it
    // cheap: with something after him (see Bot::EdgeCostFn).
    for (s32 k = 3; k >= 2 && !overLift; k--)
    {
        const s32 hx = takeoff + dir * k * step;
        s32 hoistIdx = -1;
        const NavFeature* hoist = FeatureAt(FeatureKind::eHoist, hx, y - 10, n.mHalf, &hoistIdx);
        // (one whose marker ends short of the floor is caught by the jump all the same, which is where he is in
        // the air, and by nothing else: from a stand under it there is no hoist. Bonewerkz' first boiler, the
        // ledge at 2212,1660 over the floor at 1760, marked from 1663 to 1743: "jump up to the ledge at the right
        // of the next screen".)
        if (!hoist)
        {
            hoist = FeatureAt(FeatureKind::eHoist, hx, y - (n.mHalf ? 13 : 25), n.mHalf, &hoistIdx);
        }
        if (!hoist || (hoist->mDir != 2 && (hoist->mDir == 0) != (dir < 0)) || WallBetween(takeoff, hx, y, n.mHalf) || BarrierBetween(n.mX, hx, y, n.mHalf) >= 0)
        {
            continue;
        }
        const s32 top = NodeAt(hx, hoist->mY1, n.mHalf, 12);
        if (top >= 0 && (y - mNodes[top].mY) * (n.mHalf ? 2 : 1) <= 130)
        {
            // (the cells from the start of the run to the hoist: the edges from nearer and from further back begin in that run too)
            std::vector<s32> more;
            const s32 mine = mineBetween(n.mX, takeoff, &more);
            if (mine == -2 || (mine >= 0 && runUpClear >= 0 && mine != runUpClear))
            {
                continue;
            }
            const std::size_t firstOfThese = edges.size();
            AddEdge(edges, from, top, EdgeKind::eRunJump, 400, hoistIdx, dir < 0);
            edges.back().mX = takeoff;
            // (and from nearer, down to a cell before the take-off: from a stand with run held he runs at once.
            // Measured in the Barracks' war room: from 937,1240 he is in the air at 887 ten frames on and hangs
            // from the ledge over the hoist at 862 four frames after that.)
            for (s32 near = 1; near < kRunUpCells; near++)
            {
                const s32 nearNode = NodeOnLine(n.mLine, n.mX + dir * near * step);
                if (nearNode >= 0 && std::abs(mNodes[nearNode].mX - (n.mX + dir * near * step)) <= step / 2)
                {
                    AddEdge(edges, nearNode, top, EdgeKind::eRunJump, 400, hoistIdx, dir < 0);
                    edges.back().mX = takeoff;
                }
            }
            // (and from further back along the floor, so that a run that is under way need not stop for it)
            s32 bx = n.mX;
            for (s32 back = 1; back <= 14; back++)
            {
                const s32 px = StepX(bx, -dir, n.mHalf);
                const s32 behind = NodeOnLine(n.mLine, px);
                // (not from the far side of a gate)
                if (behind < 0 || std::abs(mNodes[behind].mX - px) > step / 2 || mNodes[behind].mHazard || mNodes[behind].mLow || WallBetween(bx, px, n.mY, n.mHalf) || BarrierBetween(bx, px, n.mY, n.mHalf) >= 0)
                {
                    break;
                }
                AddEdge(edges, behind, top, EdgeKind::eRunJump, 400 + back, hoistIdx, dir < 0);
                edges.back().mX = takeoff;
                bx = px;
            }
            for (std::size_t ei = firstOfThese; mine >= 0 && ei < edges.size(); ei++)
            {
                edges[ei].mRunUpClear = mine;
                edges[ei].mMoreClear = more;
            }
            break;
        }
    }

    // What is under the flight: a floor to walk on means no jump is needed that far
    bool gap = false;
    s32 shaft = -1;
    for (s32 k = 1; k <= kRunJumpLedgeCells; k++)
    {
        const s32 nx = StepX(x, dir, n.mHalf);
        if (WallBetween(x, x + dir * step, y, n.mHalf) || CeilingOver(nx, y, n.mHalf))
        {
            return;
        }
        x = nx;
        s32 fy = 0;
        const s32 line = FloorNear(x, y, n.mHalf, 12, &fy);
        s32 node = line >= 0 ? NodeOnLine(line, x) : -1;
        bool floor = node >= 0 && std::abs(mNodes[node].mX - x) <= step / 2;
        if (overLift && floor && mNodes[node].mLiftStop >= 0)
        {
            shaft = mNodes[node].mLiftStop;
            floor = false;
        }
        // (AO: a trap door under the flight is flown over as a gap, and the end of a floor a little short of where he comes
        // down is come down on, to run on off it (the run-off below). The Paramonian Temple's nest, camera 3: the zone of
        // 3375..3526 opens the trap door of 3476 ahead of him as he runs; off at 3443..3462 he came down at 3550 on the end of
        // the ledge past it, or flew over it, and ran on off it onto the floor at 2219 at 3612, ahead of its Paramites:
        // "jump the trap door as it opens and jump to the ground".)
        if (!mInput.mIsAe && !overLift && floor && mNodes[node].mTrapDoor >= 0)
        {
            floor = false;
            gap = true;
        }
        else if (!mInput.mIsAe && !overLift && !floor && gap && k == kRunJumpCells)
        {
            // (the floor's line can end short of x: its last cell then is the one a cell back)
            const s32 last = node >= 0 && std::abs(mNodes[node].mX - x) <= step ? node : NodeAt(x - dir * step, y, n.mHalf, 12);
            if (last >= 0 && std::abs(mNodes[last].mX - x) <= step && std::abs(mNodes[last].mY - y) <= 12 && !mNodes[last].mHazard && mNodes[last].mTrapDoor < 0)
            {
                const s32 next = NodeOnLine(mNodes[last].mLine, StepX(mNodes[last].mX, dir, n.mHalf));
                floor = next < 0 || next == last || std::abs(mNodes[next].mX - mNodes[last].mX) > step / 2;
                node = floor ? last : node;
            }
        }
        if (k >= kRunJumpCells - 1 && gap && !overLift)
        {
            // A ledge to catch
            for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
            {
                const NavFeature& f = mInput.mFeatures[i];
                if (f.mKind != FeatureKind::eEdge || !f.mA || (!f.mAnyScale && f.mHalf != n.mHalf) || (f.mDir != 2 && (f.mDir == 0) != (dir < 0)))
                {
                    continue;
                }
                if (x >= f.mX1 - 2 && x <= f.mX2 + 2 && f.mY1 >= y - 25 && f.mY1 <= y + 40)
                {
                    const s32 to = NodeAt(x, f.mY1, n.mHalf, 12);
                    // (not one beyond a ledge the same jump catches higher up on its way: that is where he ends)
                    bool sooner = false;
                    for (const NavFeature& up : mInput.mFeatures)
                    {
                        sooner = sooner || (&up != &f && CatchesUp(up, takeoff, y, n.mHalf, dir));
                    }
                    if (to >= 0 && k == kRunJumpLedgeCells && !sooner)
                    {
                        AddEdge(edges, from, to, EdgeKind::eRunJump, kRunJumpCost, static_cast<s32>(i), dir < 0);
                        edges.back().mX = takeoff;
                        return;
                    }
                }
            }
        }
        // (AO: onto a hazard that can be got rid of too, as a walk onto it is: the edge then waits for it as that does,
        // NavGraph's mClear. Path 5's far floor of 565..615 is the zone of the mine of 604 till the lever of 329 sets it
        // going; with none, the guide's jump over the gap from the middle platform was no way at all.)
        const auto bars = [this](s32 at)
        {
            return mNodes[at].mHazard && (mInput.mIsAe || mNodes[at].mClear < 0);
        };
        if (k == kRunJumpCells && gap && floor && !bars(node))
        {
            // A rim with a grab edge facing him where the jump comes down. Measured (the Stock Yards' far pit, off a floor's
            // cells before a rim): from five cells before the rim he hangs from it, from four he flies over and comes down two
            // cells past it, from six or more he falls short. So the jump that lands here is one that ends two cells on, and
            // the one that catches it takes off a cell sooner than the floor's end.
            s32 rimFeature = -1;
            for (std::size_t i = 0; !overLift && i < mInput.mFeatures.size() && rimFeature < 0; i++)
            {
                const NavFeature& f = mInput.mFeatures[i];
                if (f.mKind == FeatureKind::eEdge && f.mA && (f.mAnyScale || f.mHalf == n.mHalf) && (f.mDir == 2 || (f.mDir == 0) == (dir < 0)) && x >= f.mX1 - 2 && x <= f.mX2 + 2 && std::abs(f.mY1 - y) <= 12)
                {
                    rimFeature = static_cast<s32>(i);
                }
            }
            // (only where the floor he lands on begins: the cell before it, toward him, is none of its line)
            const s32 before = rimFeature >= 0 ? NodeOnLine(mNodes[node].mLine, StepX(x, -dir, n.mHalf)) : -1;
            if (rimFeature >= 0 && (before < 0 || before == node || std::abs(mNodes[before].mX - mNodes[node].mX) > step + step / 2))
            {
                const s32 rimNode = node;
                const s32 first = NodeOnLine(mNodes[node].mLine, StepX(x, dir, n.mHalf));
                const s32 second = first >= 0 ? NodeOnLine(mNodes[node].mLine, StepX(mNodes[first].mX, dir, n.mHalf)) : -1;
                (void) first;
                (void) second;
                // (the catching jump: off the cell before the floor's end, from the same run-up and from further back)
                const s32 takeoff2 = takeoff - dir * step;
                const s32 off2 = NodeOnLine(runLine, takeoff2);
                if (off2 >= 0 && std::abs(mNodes[off2].mX - takeoff2) <= step / 2 && !mNodes[off2].mHazard && !mNodes[off2].mLow && (takeoff2 - n.mX) * dir >= step)
                {
                    AddEdge(edges, from, rimNode, EdgeKind::eRunJump, kRunJumpCost + 150, rimFeature, dir < 0);
                    edges.back().mX = takeoff2;
                    s32 bx2 = n.mX;
                    for (s32 back = 1; !mInput.mIsAe && back <= 14; back++)
                    {
                        const s32 px = StepX(bx2, -dir, n.mHalf);
                        const s32 behind = NodeOnLine(n.mLine, px);
                        if (behind < 0 || std::abs(mNodes[behind].mX - px) > step / 2 || mNodes[behind].mHazard || mNodes[behind].mLow || WallBetween(bx2, px, n.mY, n.mHalf) || BarrierBetween(bx2, px, n.mY, n.mHalf) >= 0)
                        {
                            break;
                        }
                        AddEdge(edges, behind, rimNode, EdgeKind::eRunJump, kRunBackCost + back + 150, rimFeature, dir < 0);
                        edges.back().mX = takeoff2;
                        bx2 = px;
                    }
                }
            }
            // Lands and needs a cell or two to stop in
            const s32 after = NodeOnLine(mNodes[node].mLine, StepX(x, dir, n.mHalf));
            // (measured: he slides 50 on from where he comes down)
            const s32 second = after >= 0 ? NodeOnLine(mNodes[node].mLine, StepX(mNodes[after].mX, dir, n.mHalf)) : -1;
            const bool mined = second >= 0 && second != after && bars(second);
            if (after >= 0 && after != node && !bars(after) && !mined && (!overLift || shaft >= 0))
            {
                AddEdge(edges, from, node, EdgeKind::eRunJump, kRunJumpCost, -1, dir < 0);
                edges.back().mShaft = overLift ? shaft : -1;
                edges.back().mX = takeoff;
                // AO: and from further back along the floor, so that a run under way need not stop for its run-up,
                // nor go back for it (dear: taken in a hurry, GoToTask). The Scrabs' nest's camera 9: come into at a run
                // past the run-up's start at 5360, he went back to it and slid off the floor's end at 5448.
                s32 bx = n.mX;
                for (s32 back = 1; !mInput.mIsAe && !overLift && back <= 14; back++)
                {
                    const s32 px = StepX(bx, -dir, n.mHalf);
                    const s32 behind = NodeOnLine(n.mLine, px);
                    if (behind < 0 || std::abs(mNodes[behind].mX - px) > step / 2 || mNodes[behind].mHazard || mNodes[behind].mLow || WallBetween(bx, px, n.mY, n.mHalf) || BarrierBetween(bx, px, n.mY, n.mHalf) >= 0)
                    {
                        break;
                    }
                    AddEdge(edges, behind, node, EdgeKind::eRunJump, kRunBackCost + back, -1, dir < 0);
                    edges.back().mX = takeoff;
                    bx = px;
                }
                // (and from nearer, a cell or two short of the run-up's start: on from a run already under way there)
                for (s32 near = 1; !mInput.mIsAe && !overLift && near < kRunUpCells; near++)
                {
                    const s32 nx = n.mX + dir * near * step;
                    const s32 nearNode = NodeOnLine(n.mLine, nx);
                    // (not from one with a mine in the cell ahead: from a stand he is off the ground a cell on, not where he
                    // starts. Measured (rf/exp/br_h2.txt): stood at 1414,1654 he was in the air at 1439. The Boardroom's
                    // camera 4: from 1489,1294, the take-off of the run-up from the mine cell at 1464, he ran onto the mine of
                    // 1503..1527 and was in the air on it, forty times.)
                    const s32 aheadNode = NodeOnLine(n.mLine, nx + dir * step);
                    const bool mineAhead = !mInput.mIsAe && aheadNode >= 0 && aheadNode != nearNode && std::abs(mNodes[aheadNode].mX - (nx + dir * step)) <= step / 2 && mNodes[aheadNode].mHazard;
                    if (mineAhead)
                    {
                        continue;
                    }
                    if (nearNode >= 0 && std::abs(mNodes[nearNode].mX - nx) <= step / 2 && !mNodes[nearNode].mHazard && !mNodes[nearNode].mLow)
                    {
                        AddEdge(edges, nearNode, node, EdgeKind::eRunJump, kRunBackCost, -1, dir < 0);
                        edges.back().mX = takeoff;
                    }
                }
            }
            // AO: down on the last cell of a floor, he runs on off its end and down onto the floor under it, two cells on
            // from where he came down. The Boardroom's camera 7, "jump over the bombs ... Drop down": measured
            // (rf/exp/br_h2.txt), from 1414,1654 run and off at 1439 over the mines of 1453..1527, he came down at 1538,
            // ran off the floor's end at 1552 and landed unhurt at 1589 on the floor at 1755.
            else if (!mInput.mIsAe && !overLift && !n.mHalf && (after < 0 || after == node) && !WallBetween(x, x + dir * step, y, n.mHalf))
            {
                const s32 outX = x + dir * 2 * step;
                s32 ly = 0;
                const s32 lowLine = FloorBelow(outX, mNodes[node].mY + 2, n.mHalf, &ly);
                const s32 low = lowLine >= 0 ? NodeOnLine(lowLine, outX) : -1;
                bool deadly = low < 0 || ly - mNodes[node].mY >= kDeadlyFall || ly - mNodes[node].mY < 20;
                for (const NavFeature& f : mInput.mFeatures)
                {
                    deadly = deadly || (f.mKind == FeatureKind::eDeathDrop && outX >= f.mX1 - step && outX <= f.mX2 + step && f.mY1 <= ly && f.mY2 >= mNodes[node].mY);
                }
                if (!deadly && std::abs(mNodes[low].mX - outX) <= step / 2 && !bars(low))
                {
                    AddEdge(edges, from, low, EdgeKind::eRunJump, kRunJumpCost + 100, -1, dir < 0);
                    edges.back().mX = takeoff;
                }
            }
            return;
        }
        // AO: past the gap and down, off the floor's very end. Zulag 3's path 7, "making a running jump to the right
        // then back to the left and hang": measured (rf/exp/rj.txt), off 2450,697 he came down on the floor at 736
        // at 2563; and off 736's end at 2550, back over the gap, he fell into the hoist under the end of the floor at
        // 797 (2402..2426, 800..906) and hung from it. Taken off sooner, both went down past it to his death.
        if (!mInput.mIsAe && !overLift && gap && !floor && !n.mHalf && k == kRunJumpLedgeCells)
        {
            s32 ly = 0;
            const s32 lowLine = FloorNear(x, y + 37, n.mHalf, 22, &ly);
            const s32 low = lowLine >= 0 ? NodeOnLine(lowLine, x) : -1;
            const s32 after = low >= 0 ? NodeOnLine(lowLine, StepX(x, dir, n.mHalf)) : -1;
            if (low >= 0 && ly > y + 12 && std::abs(mNodes[low].mX - x) <= step / 2 && !mNodes[low].mHazard && after >= 0 && after != low && !mNodes[after].mHazard)
            {
                AddEdge(edges, from, low, EdgeKind::eRunJump, kRunJumpCost + 100, -1, dir < 0);
                edges.back().mX = takeoff;
                return;
            }
            for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
            {
                const NavFeature& f = mInput.mFeatures[i];
                if (f.mKind != FeatureKind::eHoist || f.mHalf != n.mHalf || (f.mDir != 2 && (f.mDir == 0) != (dir < 0)) || x < f.mX1 - step || x > f.mX2 + step || f.mY1 - y < 40 || f.mY1 - y > 100)
                {
                    continue;
                }
                s32 hy = 0;
                const s32 lx = (f.mX1 + f.mX2) / 2;
                const s32 ledgeLine = FloorNear(lx, f.mY1, n.mHalf, 12, &hy);
                const s32 ledge = ledgeLine >= 0 ? NodeOnLine(ledgeLine, lx) : -1;
                if (ledge >= 0 && std::abs(mNodes[ledge].mX - lx) <= step && !mNodes[ledge].mHazard)
                {
                    AddEdge(edges, from, ledge, EdgeKind::eRunJump, kRunJumpCost + 150, static_cast<s32>(i), dir < 0);
                    edges.back().mX = takeoff;
                    return;
                }
            }
        }
        if (!floor || mNodes[node].mHazard)
        {
            gap = true;
        }
        else if (!gap && k >= 1)
        {
            // Floor right after the take-off: walk it
            return;
        }
    }
}

} // namespace BotAe
