#include "../NavGraph.hpp"
#include "../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "NavGraphHelpers.hpp"

namespace Bot {

const char* EdgeKindName(EdgeKind kind)
{
    switch (kind)
    {
        case EdgeKind::eWalk: return "walk";
        case EdgeKind::eFall: return "fall";
        case EdgeKind::eHop: return "hop";
        case EdgeKind::eRunJump: return "runjump";
        case EdgeKind::eRoll: return "roll";
        case EdgeKind::eLift: return "lift";
        case EdgeKind::eHoistUp: return "hoist_up";
        case EdgeKind::eHoistDown: return "hoist_down";
        case EdgeKind::eDoor: return "door";
        case EdgeKind::eWell: return "well";
        case EdgeKind::eTeleport: return "teleport";
        case EdgeKind::ePortal: return "portal";
        case EdgeKind::eMount: return "mount";
        case EdgeKind::eDismount: return "dismount";
    }
    return "?";
}

s32 Mod(s32 a, s32 m)
{
    const s32 r = a % m;
    return r < 0 ? r + m : r;
}

s32 NavGraph::HopDropAt(s32 out, s32 scale)
{
    if (out * scale <= kHopDrop[0][0])
    {
        return 0;
    }
    for (std::size_t k = 1; k < sizeof(kHopDrop) / sizeof(kHopDrop[0]); k++)
    {
        if (out * scale <= kHopDrop[k][0])
        {
            const s32 x0 = kHopDrop[k - 1][0];
            const s32 x1 = kHopDrop[k][0];
            return (kHopDrop[k - 1][1] + (kHopDrop[k][1] - kHopDrop[k - 1][1]) * (out * scale - x0) / std::max(1, x1 - x0)) / scale;
        }
    }
    return 1000 / scale;
}

bool NavGraph::HopClearsSweep(s32 x, s32 y, s32 dir, const NavFeature& sweep, s32 scale)
{
    // (his feet where he leaves the sweep's box behind: the lowest they are over it; he is half a cell wide either side)
    const s32 half = 13 / scale;
    const s32 farOut = dir > 0 ? sweep.mX2 + half - x : x - sweep.mX1 + half;
    return farOut > 0 && y + HopDropAt(farOut, scale) < sweep.mY1;
}

s32 NavGraph::SnapUp(s32 x, bool half) const
{
    if (!half)
    {
        if (mInput.mIsAe)
        {
            const s32 r = Mod(x - 12, 25);
            return r == 0 ? x : x + 25 - r;
        }
        // AO's grid is counted from each camera's own left edge, and a camera isn't a whole number of cells wide
        const s32 local = Mod(x, 1024);
        const s32 r = Mod(local - 15, 25);
        return r == 0 ? x : x + 25 - r;
    }
    for (s32 i = 0; i < 14; i++)
    {
        const s32 r = mInput.mIsAe ? Mod(Mod(x + i, 375) - 6, 13) : Mod(Mod(x + i, 1024) - 11, 13);
        if (r == 0)
        {
            return x + i;
        }
    }
    return x;
}

bool NavGraph::IsFloor(const NavLine& line, bool half) const
{
    return line.mType == (half ? kBgFloor : kFloor) && line.mX1 != line.mX2;
}

s32 YOnLine(const NavLine& line, s32 x)
{
    if (line.mX1 == line.mX2)
    {
        return line.mY1;
    }
    x = std::max(std::min(line.mX1, line.mX2), std::min(std::max(line.mX1, line.mX2), x));
    return line.mY1 + (line.mY2 - line.mY1) * (x - line.mX1) / (line.mX2 - line.mX1);
}

bool Covers(const NavLine& line, s32 x)
{
    return x >= std::min(line.mX1, line.mX2) - kLineEndSlack && x <= std::max(line.mX1, line.mX2) + kLineEndSlack;
}

s32 FloorDiv(s32 a, s32 m)
{
    return (a - Mod(a, m)) / m;
}

s32 NavGraph::StepX(s32 x, s32 dir, bool half) const
{
    if (half && mInput.mIsAe)
    {
        if (dir > 0)
        {
            return SnapUp(x + 1, true);
        }
        s32 nx = x - 13;
        while (SnapUp(nx, true) >= x)
        {
            nx--;
        }
        return SnapUp(nx, true);
    }
    const s32 step = half ? 13 : 25;
    const s32 nx = x + dir * step;
    if (mInput.mIsAe)
    {
        return nx;
    }
    const s32 first = half ? kAoFirstCellXHalf : kAoFirstCellX;
    const s32 last = half ? kAoLastCellXHalf : kAoLastCellX;
    const s32 camLeft = FloorDiv(x, kAoCamW) * kAoCamW;
    if (nx - camLeft > last)
    {
        return camLeft + kAoCamW + first;
    }
    if (nx - camLeft < first)
    {
        return camLeft - kAoCamW + last;
    }
    return nx;
}

s32 NavGraph::FloorBelow(s32 x, s32 y, bool half, s32* floorY, s32* fallDistance) const
{
    // The first floor at or under y, no lower than maxY
    const auto search = [&](s32 fromY, s32 maxY, s32& outY)
    {
        s32 best = -1;
        for (std::size_t i = 0; i < mInput.mLines.size(); i++)
        {
            const NavLine& line = mInput.mLines[i];
            if (!IsFloor(line, half) || !Covers(line, x))
            {
                continue;
            }
            const s32 ly = YOnLine(line, x);
            if (ly >= fromY && ly <= maxY && (best < 0 || ly < outY))
            {
                best = static_cast<s32>(i);
                outY = ly;
            }
        }
        return best;
    };

    s32 foundY = 0;
    s32 found = -1;
    s32 distance = 0;
    if (mInput.mIsAe)
    {
        found = search(y, 1 << 30, foundY);
        distance = foundY - y;
    }
    else
    {
        const s32 camTop = FloorDiv(y, kAoCamH) * kAoCamH;
        found = search(y, camTop + kAoBottomY + 20, foundY);
        distance = foundY - y;
        for (s32 k = 1; found < 0 && k <= 3; k++)
        {
            const s32 top = camTop + kAoCamH * k;
            found = search(top + kAoTopY - 20, top + kAoBottomY + 20, foundY);
            distance = (camTop + kAoBottomY - y) + (kAoBottomY - kAoTopY) * (k - 1) + (foundY - (top + kAoTopY));
        }
    }
    if (floorY)
    {
        *floorY = foundY;
    }
    if (fallDistance)
    {
        *fallDistance = distance;
    }
    return found;
}

s32 NavGraph::FloorAbove(s32 x, s32 y, bool half, s32 minRise, s32* floorY) const
{
    // The lowest floor above y - minRise, no higher than minY
    const auto search = [&](s32 belowY, s32 minY, s32& outY)
    {
        s32 best = -1;
        for (std::size_t i = 0; i < mInput.mLines.size(); i++)
        {
            const NavLine& line = mInput.mLines[i];
            if (!IsFloor(line, half) || !Covers(line, x))
            {
                continue;
            }
            const s32 ly = YOnLine(line, x);
            if (ly < belowY && ly >= minY && (best < 0 || ly > outY))
            {
                best = static_cast<s32>(i);
                outY = ly;
            }
        }
        return best;
    };

    s32 foundY = 0;
    s32 found = -1;
    if (mInput.mIsAe)
    {
        found = search(y - minRise, y - 400, foundY);
    }
    else
    {
        const s32 camTop = FloorDiv(y, kAoCamH) * kAoCamH;
        found = search(y - minRise, camTop + kAoTopY - 20, foundY);
        if (found < 0)
        {
            const s32 top = camTop - kAoCamH;
            found = search(top + kAoBottomY + 20, top + kAoTopY - 20, foundY);
        }
    }
    if (floorY)
    {
        *floorY = foundY;
    }
    return found;
}

s32 NavGraph::FloorNear(s32 x, s32 y, bool half, s32 tolerance, s32* floorY) const
{
    s32 best = -1;
    s32 bestY = 0;
    for (std::size_t i = 0; i < mInput.mLines.size(); i++)
    {
        const NavLine& line = mInput.mLines[i];
        if (!IsFloor(line, half) || !Covers(line, x))
        {
            continue;
        }
        const s32 ly = YOnLine(line, x);
        if (std::abs(ly - y) <= tolerance && (best < 0 || std::abs(ly - y) < std::abs(bestY - y)))
        {
            best = static_cast<s32>(i);
            bestY = ly;
        }
    }
    if (floorY)
    {
        *floorY = bestY;
    }
    return best;
}

bool NavGraph::CeilingOver(s32 x, s32 y, bool half) const
{
    // What the games look for before letting Abe stand up: a ceiling from 5 to mStandRoom above his feet
    const s32 top = y - (half ? (mInput.mStandRoom + 1) / 2 : mInput.mStandRoom);
    for (const NavLine& line : mInput.mLines)
    {
        if (line.mType != (half ? kBgCeiling : kCeiling) || line.mX1 == line.mX2 || x < std::min(line.mX1, line.mX2) || x > std::max(line.mX1, line.mX2))
        {
            continue;
        }
        const s32 ly = line.mY1 + (line.mY2 - line.mY1) * (x - line.mX1) / (line.mX2 - line.mX1);
        if (ly >= top && ly <= y - 5)
        {
            return true;
        }
    }
    return false;
}

bool NavGraph::HoistTopAt(const NavNode& n) const
{
    for (const NavFeature& f : mInput.mFeatures)
    {
        if (f.mKind == FeatureKind::eHoist && (f.mAnyScale || f.mHalf == n.mHalf) && n.mX >= f.mX1 - 2 && n.mX <= f.mX2 + 2 && std::abs(f.mY1 - n.mY) <= 12)
        {
            return true;
        }
    }
    return false;
}

bool NavGraph::WallBetween(s32 xa, s32 xb, s32 y, bool half, s32 height) const
{
    const s32 lo = std::min(xa, xb);
    const s32 hi = std::max(xa, xb);
    const s32 heights[2] = {height ? height : (half ? 10 : 20), height ? height : (half ? 25 : 50)};
    for (const NavLine& line : mInput.mLines)
    {
        const bool wall = half ? (line.mType == kBgWallLeft || line.mType == kBgWallRight) : (line.mType == kWallLeft || line.mType == kWallRight);
        if (!wall)
        {
            continue;
        }
        const s32 top = std::min(line.mY1, line.mY2);
        const s32 bottom = std::max(line.mY1, line.mY2);
        for (s32 h : heights)
        {
            const s32 rayY = y - h;
            if (rayY < top || rayY > bottom)
            {
                continue;
            }
            // Where the wall is at that height
            s32 wx = line.mX1;
            if (line.mY1 != line.mY2)
            {
                wx = line.mX1 + (line.mX2 - line.mX1) * (rayY - line.mY1) / (line.mY2 - line.mY1);
            }
            if (wx >= lo && wx <= hi)
            {
                return true;
            }
        }
    }
    return false;
}

s32 NavGraph::BarrierBetween(s32 xa, s32 xb, s32 y, bool half) const
{
    const s32 lo = std::min(xa, xb);
    const s32 hi = std::max(xa, xb);
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& f = mInput.mFeatures[i];
        if (f.mKind != FeatureKind::eBarrier || (!f.mAnyScale && f.mHalf != half))
        {
            continue;
        }
        // It stands on the floor it blocks, somewhere in its cell
        const s32 fx = (f.mX1 + f.mX2) / 2;
        if (fx >= lo && fx <= hi && y >= f.mY1 - 30 && y <= f.mY2 + 30)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

s32 NavGraph::BeamOf(const NavEdge& edge) const
{
    s32 sw = 0;
    if (!Condition(edge, &sw, nullptr))
    {
        return -1;
    }
    for (const s32 f : {edge.mFence, edge.mFeature, edge.mClear})
    {
        if (f >= 0 && mInput.mFeatures[f].mKind == FeatureKind::eBarrier && mInput.mFeatures[f].mBeam && mInput.mFeatures[f].mSwitch == sw)
        {
            return f;
        }
    }
    return -1;
}

bool NavGraph::Condition(const NavEdge& edge, s32* switchId, s32* openValue) const
{
    if (edge.mWhen >= 0 && edge.mWell >= 0)
    {
        // A well that goes here only while its switch is one way
        if (switchId)
        {
            *switchId = mInput.mFeatures[edge.mWell].mSwitch;
        }
        if (openValue)
        {
            *openValue = edge.mWhen;
        }
        return true;
    }
    if (edge.mOnTrap >= 0 && edge.mFeature < 0)
    {
        const NavFeature& trap = mInput.mFeatures[edge.mOnTrap];
        if (switchId)
        {
            *switchId = trap.mSwitch;
        }
        if (openValue)
        {
            *openValue = trap.mStartClosed ? 0 : 1;
        }
        return true;
    }
    if (edge.mFence >= 0)
    {
        const NavFeature& fence = mInput.mFeatures[edge.mFence];
        if (switchId)
        {
            *switchId = fence.mSwitch;
        }
        if (openValue)
        {
            *openValue = fence.mStartClosed ? 1 : 0;
        }
        return true;
    }
    if (edge.mClear >= 0)
    {
        // Into a cell with a mine: open once it is gone, which the world gives as a switch of its own
        if (switchId)
        {
            *switchId = mInput.mFeatures[edge.mClear].mSwitch;
        }
        if (openValue)
        {
            *openValue = 1;
        }
        return true;
    }
    // Onto a lift's platform at a stop the lift doesn't start at and a lift mover brings it to: once that
    // mover's switch is on
    const s32 stop = mNodes[edge.mTo].mLiftStop;
    if (stop >= 0 && mNodes[edge.mFrom].mLiftStop < 0 && mInput.mFeatures[stop].mSwitch > 1 && !mInput.mFeatures[stop].mA && (edge.mFeature < 0 || mInput.mFeatures[edge.mFeature].mKind != FeatureKind::eBarrier))
    {
        if (switchId)
        {
            *switchId = mInput.mFeatures[stop].mSwitch;
        }
        if (openValue)
        {
            *openValue = 1;
        }
        return true;
    }
    if (edge.mFeature < 0)
    {
        return false;
    }
    const NavFeature& f = mInput.mFeatures[edge.mFeature];
    s32 value = 0;
    if (f.mKind == FeatureKind::eBarrier)
    {
        // Shut to start with: open once its switch is on. Else open until it is.
        value = f.mStartClosed ? 1 : 0;
        // A plate on the floor just before it, on the side he comes from, that opens it as he steps on it: no
        // condition from that side (the Mudanchee trial: "as you run over the pressure plates, you'll open then
        // close the gate behind you")
        const NavNode& from = mNodes[edge.mFrom];
        const NavNode& to = mNodes[edge.mTo];
        const s32 gx = (f.mX1 + f.mX2) / 2;
        const s32 cell = GridStep(from.mHalf);
        if (f.mSolid && from.mHalf == to.mHalf && edge.mKind == EdgeKind::eWalk)
        {
            for (const NavFeature& plate : mInput.mFeatures)
            {
                const s32 px = (plate.mX1 + plate.mX2) / 2;
                if (plate.mKind == FeatureKind::ePlate && plate.mSwitch == f.mSwitch && plate.mHalf == from.mHalf && plate.mA == (value == 1 ? 0 : 1) && std::abs(plate.mY2 - from.mY) <= 30 &&
                    (px < from.mX) == (to.mX > from.mX) && px != from.mX && std::abs(px - gx) <= 5 * cell && std::abs(px - gx) >= cell)
                {
                    return false;
                }
            }
        }
    }
    else if (f.mKind == FeatureKind::eDoor && edge.mKind == EdgeKind::eDoor && f.mSwitch > 1)
    {
        // (one that starts open is shut by its switch: the doors of Bonewerkz' boilers, each shut by the wheel
        // turned behind it)
        value = f.mStartClosed ? 1 : 0;
    }
    else if (f.mKind == FeatureKind::ePortal && edge.mKind == EdgeKind::ePortal && f.mSwitch > 1)
    {
        // Not there until its switch is on (a hand stone's, say)
        value = 1;
    }
    else if (f.mKind == FeatureKind::eTrapDoor && f.mCycles && edge.mKind != EdgeKind::eFall)
    {
        // (one of trap doors that take turns for good is shut some of the time whatever is done: walked on, rolled and hopped
        // over as timed, GoToTask::SweepsClear)
        return false;
    }
    else if (f.mKind == FeatureKind::eTrapDoor)
    {
        // Fallen through and hopped over open, walked on shut
        const s32 open = f.mStartClosed ? 1 : 0;
        value = edge.mKind == EdgeKind::eFall || edge.mKind == EdgeKind::eHop ? open : 1 - open;
    }
    else
    {
        return false;
    }
    if (switchId)
    {
        *switchId = f.mSwitch;
    }
    if (openValue)
    {
        *openValue = value;
    }
    return true;
}

std::vector<s32> NavGraph::Regions(s32* count, const std::function<bool(s32 edge)>& cut, const std::function<bool(s32 sw)>& forGood) const
{
    // Union the ends of every edge that has no barrier and has a way back
    std::vector<s32> parent(mNodes.size());
    for (std::size_t i = 0; i < parent.size(); i++)
    {
        parent[i] = static_cast<s32>(i);
    }
    const auto find = [&](s32 a)
    {
        while (parent[a] != a)
        {
            parent[a] = parent[parent[a]];
            a = parent[a];
        }
        return a;
    };
    const auto isBarrier = [&](const NavEdge& e)
    {
        s32 sw = 0;
        s32 value = 0;
        const bool shut = Condition(e, &sw, &value) && !(forGood && value == 1 && forGood(sw));
        return shut || (cut && cut(static_cast<s32>(&e - mEdges.data())));
    };
    for (const NavEdge& e : mEdges)
    {
        if (isBarrier(e))
        {
            continue;
        }
        const NavNode& to = mNodes[e.mTo];
        for (s32 b = to.mFirstEdge; b < to.mFirstEdge + to.mEdgeCount; b++)
        {
            if (mEdges[b].mTo == e.mFrom && !isBarrier(mEdges[b]))
            {
                parent[find(e.mFrom)] = find(e.mTo);
                break;
            }
        }
    }
    std::vector<s32> region(mNodes.size(), -1);
    std::vector<s32> number(mNodes.size(), -1);
    s32 next = 0;
    for (std::size_t i = 0; i < mNodes.size(); i++)
    {
        const s32 root = find(static_cast<s32>(i));
        if (number[root] < 0)
        {
            number[root] = next++;
        }
        region[i] = number[root];
    }
    if (count)
    {
        *count = next;
    }
    return region;
}

// AO, let go from a hang (Abe::Motion_66_LedgeHang, eDown): he is put 80 + 3 under the ledge, his last floor's y set there,
// and on landing (Motion_3_Fall) a fall of more than 240 has 240 of it forgiven, once; 180 or more after that kills him.
// (So a drop of 180..240 from where he lets go kills him, and one of 240..420 does not.)
bool NavGraph::AoHangDropDeadly(s32 drop, s32 forgive)
{
    s32 fall = drop - 83;
    if (forgive > 0 && fall > forgive)
    {
        fall -= forgive;
    }
    return fall >= kDeadlyFall;
}

bool NavGraph::DeepByLift(const NavNode& n, s32 fy) const
{
    // (Bonewerkz' path 3, Annex 7: let go from 2141,380 by the shaft of lift 230 to 2141,589, beside its stop of 2148..2186,
    // he died as he landed, six times, and #9001 and #9002 were given up; ridden down, the lift takes him there.)
    if (!mInput.mIsAe || !mInput.mSaves || (fy - n.mY) * (n.mHalf ? 2 : 1) < kDeadlyFall)
    {
        return false;
    }
    for (const NavFeature& f : mInput.mFeatures)
    {
        if (f.mKind == FeatureKind::eLiftStop && std::abs(f.mY1 - fy) <= 15 && n.mX >= f.mX1 - 30 && n.mX <= f.mX2 + 30)
        {
            return true;
        }
    }
    return false;
}

const NavFeature* NavGraph::FeatureAt(FeatureKind kind, s32 x, s32 y, bool half, s32* index) const
{
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& f = mInput.mFeatures[i];
        if (f.mKind == kind && (f.mAnyScale || f.mHalf == half) && f.Contains(x, y))
        {
            if (index)
            {
                *index = static_cast<s32>(i);
            }
            return &f;
        }
    }
    return nullptr;
}

bool NavGraph::SameShaft(const NavFeature& a, const NavFeature& b)
{
    // (a few pixels apart: the map's lift points of one lift are not always set in line. Scrabania's path 6, the right
    // lift's stops at 4576 and its bottom one at 4572)
    return std::abs(a.mX1 - b.mX1) <= 6 && std::abs(a.mX2 - b.mX2) <= 6;
}

bool NavGraph::BatHung(s32 node) const
{
    const NavNode& to = mNodes[node];
    for (const std::array<s32, 4>& box : mBatBoxes)
    {
        if (to.mX >= box[0] - 30 && to.mX <= box[2] + 30 && to.mY + 60 >= box[1] && to.mY <= box[3])
        {
            return true;
        }
    }
    return false;
}

s32 NavGraph::AlongX(s32 x, bool half) const
{
    if (mInput.mIsAe)
    {
        return x;
    }
    const s32 first = half ? kAoFirstCellXHalf : kAoFirstCellX;
    const s32 span = (half ? kAoLastCellXHalf : kAoLastCellX) + GridStep(half) - first;
    // (off the cells, in the gap a screen shows past them, as at its first or last: a Slig walked over is put at 1242 by
    // the first cell of 1264)
    return FloorDiv(x, kAoCamW) * span + std::clamp(Mod(x, kAoCamW) - first, 0, span);
}

bool NavGraph::AtScreenEdge(s32 node) const
{
    const NavNode& n = mNodes[node];
    for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
    {
        const NavEdge& w = mEdges[k];
        if (w.mKind == EdgeKind::eWalk && std::abs(mNodes[w.mTo].mX - n.mX) > 3 * GridStep(n.mHalf))
        {
            return true;
        }
    }
    return false;
}

std::string NavGraph::EdgeName(const NavEdge& edge) const
{
    const bool ride = mNodes[edge.mFrom].mRide && edge.mKind != EdgeKind::eDismount;
    return std::string(ride ? "ride " : "") + EdgeKindName(edge.mKind);
}

s32 NavGraph::NodeOnLine(s32 line, s32 x) const
{
    if (line < 0 || mLineCount[line] == 0)
    {
        return -1;
    }
    s32 best = mLineFirst[line];
    for (s32 i = mLineFirst[line]; i < mLineFirst[line] + mLineCount[line]; i++)
    {
        if (std::abs(mNodes[i].mX - x) < std::abs(mNodes[best].mX - x))
        {
            best = i;
        }
    }
    return best;
}

s32 NavGraph::NodeAt(s32 x, s32 y, bool half, s32 yTolerance) const
{
    // (by the index of the cells by x: only those within reach of x are looked at. The nearest, the first of the path's cells
    // on a tie, as a look through them all in order finds)
    if (mNodesByXFor != mNodes.size())
    {
        mNodesByX.clear();
        for (std::size_t i = 0; i < mNodes.size(); i++)
        {
            mNodesByX.push_back({mNodes[i].mX, static_cast<s32>(i)});
        }
        std::sort(mNodesByX.begin(), mNodesByX.end());
        mNodesByXFor = mNodes.size();
    }
    s32 best = -1;
    s32 bestScore = 0;
    const s32 reach = GridStep(half) / 2 + 1;
    for (auto it = std::lower_bound(mNodesByX.begin(), mNodesByX.end(), std::pair<s32, s32>{x - reach, -1}); it != mNodesByX.end() && it->first <= x + reach; ++it)
    {
        const NavNode& n = mNodes[static_cast<std::size_t>(it->second)];
        if (n.mRide || n.mHalf != half || std::abs(n.mY - y) > yTolerance)
        {
            continue;
        }
        const s32 score = std::abs(n.mY - y) * 100 + std::abs(n.mX - x);
        if (best < 0 || score < bestScore || (score == bestScore && it->second < best))
        {
            best = it->second;
            bestScore = score;
        }
    }
    return best;
}

s32 NavGraph::FloorEndsBy(const NavGraph& nav, s32 node)
{
    if (node < 0 || static_cast<std::size_t>(node) >= nav.mNodes.size())
    {
        return 0;
    }
    const NavNode& n = nav.mNodes[static_cast<std::size_t>(node)];
    for (const s32 dir : {-1, 1})
    {
        const s32 next = nav.NodeAt(n.mX + dir * GridStep(n.mHalf), n.mY, n.mHalf, 5);
        if (next < 0 || nav.mNodes[static_cast<std::size_t>(next)].mLine != n.mLine)
        {
            return dir;
        }
    }
    return 0;
}

bool NavGraph::GateOnFloorOf(const NavNode& at) const
{
    bool gated = false;
    for (const NavFeature& f : Input().mFeatures)
    {
        const s32 by = f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf ? NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30) : -1;
        gated = gated || (by >= 0 && Nodes()[by].mLine == at.mLine);
    }
    return gated;
}

s32 NavGraph::CameraOf(s32 x, s32 y) const
{
    return (x / mInput.mCamW) + (y / mInput.mCamH) * 256;
}

bool NavGraph::ZCovered(s32 x, s32 y, s32 lo, s32 hi, s32 tall) const
{
    lo = lo * mInput.mZBodyScale / 100;
    hi = hi * mInput.mZBodyScale / 100;
    // (AE, in a run that saves Mudokons: the game goes by the first cover it finds at the top of him, his x (Bullet's
    // InZBulletCover), and he has to be wholly in that one: where two overlap, the other is no help. Necrum's path 2,
    // Secret 11: crouched at 1287,1780 he is inside the cover of 1249..1311, but the first at that point is the tall pipe's
    // of 1225..1290, and he was shot there, twice to his death.)
    if (mInput.mIsAe && mInput.mSaves)
    {
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mKind == FeatureKind::eZCover && x >= f.mX1 && x <= f.mX2 && y - tall >= f.mY1 && y - tall <= f.mY2 && (f.mCell < 0 || f.mCell == CameraOf(x, y - tall)))
            {
                return x + lo >= f.mX1 && x + hi <= f.mX2 && y - 1 <= f.mY2;
            }
        }
        return false;
    }
    for (const NavFeature& f : mInput.mFeatures)
    {
        // (the game looks for the cover among what belongs to the screen the top of him is on: one of the next
        // screen that reaches over is none)
        if (f.mKind == FeatureKind::eZCover && x + lo >= f.mX1 && x + hi <= f.mX2 && y - tall >= f.mY1 && y - 1 <= f.mY2 && (f.mCell < 0 || f.mCell == CameraOf(x, y - tall)))
        {
            return true;
        }
    }
    return false;
}

bool NavGraph::InBats(s32 x, s32 y) const
{
    for (const std::array<s32, 4>& box : mBatBoxes)
    {
        if (x >= box[0] - 30 && x <= box[2] + 30 && y + 60 >= box[1] && y <= box[3])
        {
            return true;
        }
    }
    return false;
}

bool NavGraph::CatchesUp(const NavFeature& f, s32 takeoff, s32 y, bool half, s32 dir) const
{
    if ((f.mKind != FeatureKind::eEdge && f.mKind != FeatureKind::eHoist) || f.mHalf != half || !(f.mDir == 2 || (f.mDir == 0) == (dir < 0)))
    {
        return false;
    }
    const s32 step = GridStep(half);
    const s32 scale = half ? 2 : 1;
    const s32 rise = y - f.mY1;
    const s32 near = dir > 0 ? f.mX1 - takeoff : takeoff - f.mX2;
    // (three and a half cells and a little: in the Barracks' path 5, off 3637,1500 he caught the edge that ends at
    // 3549, 80 up, and was hung from it 12 frames after)
    return rise * scale >= 30 && rise * scale <= 110 && near >= 2 * step && near <= 3 * step + step / 2 + 4 / scale && !WallBetween(takeoff, dir > 0 ? f.mX1 : f.mX2, y - rise, half);
}

} // namespace Bot
