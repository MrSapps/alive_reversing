#include "NavGraph.hpp"
#include "BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>

namespace Bot {

// eLineTypes
// What going into the stretch of a flying Slig that is left alive costs over the edge's own
static const s32 kDangerCost = 1500;
// A hoist climbed where bats fly (AO): hung under the ledge he is set upon (NavGraph::Build, the bat boxes)
static const s32 kBatHoistCost = 2000;
static const s32 kFloor = 0;
static const s32 kWallLeft = 1;
static const s32 kWallRight = 2;
static const s32 kCeiling = 3;
static const s32 kBgFloor = 4;
static const s32 kBgCeiling = 7;
// AO's bats fly along these (Collisions.hpp eTrackLine_8)
static const s32 kTrackLine = 8;
static const s32 kBgWallLeft = 5;
static const s32 kBgWallRight = 6;

// Rough frames
static const s32 kSweepReach = 20;
static const s32 kWalkCost = 6;
static const s32 kRollCost = 5;
static const s32 kHopCost = 26;
static const s32 kRunJumpCost = 60;
// A running jump: cells of run-up, cells in the air to a floor, and to a ledge it grabs
static const s32 kRunUpCells = 3;
static const s32 kRunJumpCells = 4;
static const s32 kRunJumpLedgeCells = 5;
// A ledge this far over his floor is caught by a hop that starts with floor still under him
static const s32 kHighLedge = 60;
static const s32 kHoistCost = 55;
static const s32 kDoorCost = 80;
static const s32 kWellCost = 100;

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

static s32 Mod(s32 a, s32 m)
{
    const s32 r = a % m;
    return r < 0 ? r + m : r;
}

// A hop off the end of a floor: how far out (x) and down (y) he is each frame from when he starts to drop (NavGraph::Build)
static const s32 kHopDrop[][2] = {{72, 0}, {80, 6}, {82, 17}, {83, 33}, {88, 51}, {92, 70}, {96, 90}, {100, 110}, {101, 130}, {102, 150}, {103, 170}, {103, 1000}};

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

static s32 YOnLine(const NavLine& line, s32 x)
{
    if (line.mX1 == line.mX2)
    {
        return line.mY1;
    }
    x = std::max(std::min(line.mX1, line.mX2), std::min(std::max(line.mX1, line.mX2), x));
    return line.mY1 + (line.mY2 - line.mY1) * (x - line.mX1) / (line.mX2 - line.mX1);
}

// A floor counts for a few pixels past its ends: the grid and the lines don't always meet (AO puts Abe on the first
// cell of a camera and then looks for the line near him)
static const s32 kLineEndSlack = 3;

static bool Covers(const NavLine& line, s32 x)
{
    return x >= std::min(line.mX1, line.mX2) - kLineEndSlack && x <= std::max(line.mX1, line.mX2) + kLineEndSlack;
}

// AO's cameras are 1024x480 apart in the world but only show 368x240 of it: the rest is a gap that is skipped
static const s32 kAoCamW = 1024;
static const s32 kAoCamH = 480;
static const s32 kAoFirstCellX = 240;
static const s32 kAoLastCellX = 615;
static const s32 kAoFirstCellXHalf = 245;
static const s32 kAoLastCellXHalf = 622;
static const s32 kAoTopY = 120;
static const s32 kAoBottomY = 360;

static s32 FloorDiv(s32 a, s32 m)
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

// How near an electric wall's beam (to either side, and under where the map puts it) a cell is one it kills him in
static const s32 kBeamReach = 16;
static const s32 kBeamUnder = 30;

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

s32 NavGraph::Thrown(s32 x, s32 y, s32 fromX, bool half, s32 depth, s32 knownSwitch, s32 knownValue, s32 fromY) const
{
    // (not past a wall on the way that is taller than he flies: he flies into it and comes down on this side. The
    // Scrabanian Temple's path 6: the background well at 6506 throws him at the lever's ledge past the wall at 7772,
    // the edge of the screen, and he is on the ledge at 7758, not the cell beyond the wall at 7783. A low one he is
    // thrown over: the Mudanchee vaults' path 6, whose well at 912 puts him at 1012 past a wall 60 high at 1000. Only
    // back the way he came, to no nearer than where he was thrown from: the Brewery's path 17, whose well at 412 puts
    // him down at 410 under a ledge's wall at 425, stays at 412.)
    // (AE, saving them all: the x of the top of his flight, as Abe::Calc_Well_Velocity aims him from a well's floor at
    // fromY: up at a speed that tops out 80 over the point, and across so as to be over it 8.9 frames past the top; at a
    // point below the well, up at 16.1 and over it after (drop - 41) / 20 + 20.01 frames. -1: not known.)
    s32 apexX = -1;
    if (mInput.mIsAe && mInput.mSaves && fromY >= 0 && !(x == 0 && y == 0))
    {
        const double scale = half ? 0.5 : 1.0;
        const double gravity = 1.8 * scale;
        double up = 0.0;
        double all = 0.0;
        if (y > fromY)
        {
            up = 16.1 * scale / gravity;
            all = std::max(0.0, (y - fromY) - 41.0 * scale) / (20.0 * scale) + 20.01;
        }
        else
        {
            const double vy = (std::sqrt(8.0 * gravity * ((fromY - y) + 80.0 * scale) + gravity * gravity) - gravity) * 0.5;
            up = vy / gravity;
            all = up + 8.9;
        }
        apexX = fromX + static_cast<s32>((x - fromX) * up / all);
    }
    const auto nodeOnLine = [&](s32 line, s32 at) -> s32
    {
        s32 node = NodeOnLine(line, at);
        const s32 back = at < fromX ? 1 : -1;
        for (s32 k = 0; node >= 0 && k < 4; k++)
        {
            const s32 prev = NodeOnLine(line, mNodes[node].mX + back * GridStep(half));
            if (prev < 0 || prev == node || std::abs(mNodes[prev].mX - fromX) >= std::abs(mNodes[node].mX - fromX) || !WallBetween(mNodes[node].mX, mNodes[prev].mX, mNodes[node].mY, half, half ? 50 : 100))
            {
                break;
            }
            node = prev;
        }
        // (AE, in a run that saves Mudokons: a tall wall two or more cells back, flown into on the way: he comes down this
        // side of it. Necrum's path 2, the hidden well of Secret 11: well #8000 at 1211,1780 throws him left to some 1112,
        // past the wall at 1150 that reaches up to 1540; measured, he lands at 1162,1660 on this side of it. Only a wall
        // he comes to on the way down: on the way up he goes through them all (Abe's Motion_80_WellShotOut), so only those
        // between the top of his flight and where he lands. Necrum's path 1: well #3000 at 662,1140 throws him at 550,400,
        // up past the wall at 600 that reaches to 220 and over the top of his flight at some 576; he lands at 512,460 by
        // the slap lock, not on the cell past the wall at 612.)
        // (a wall that stands over where he is thrown from, fromY: one whose top is under him there he flies up over.
        // The Mudomo vault's path 11, well #1001 at 1812,360 aimed at 1712,390: the side of its own ledge at 1775 is
        // no wall he flies into, and moved on to 1787,480 under that ledge the way in from the well had no plan.)
        const s32 flownFrom = apexX >= 0 ? apexX : fromX;
        for (s32 k = 0; mInput.mIsAe && mInput.mSaves && node >= 0 && k < 4; k++)
        {
            if (!WallBetween(mNodes[node].mX, flownFrom, mNodes[node].mY, half, half ? 50 : 100) || (fromY >= 0 && !WallBetween(mNodes[node].mX, fromX, fromY, half, half ? 10 : 20)))
            {
                break;
            }
            const s32 prev = NodeOnLine(line, mNodes[node].mX + back * GridStep(half));
            if (prev < 0 || prev == node || std::abs(mNodes[prev].mX - fromX) >= std::abs(mNodes[node].mX - fromX))
            {
                break;
            }
            node = prev;
        }
        return node;
    };
    // Which way a well further along goes: by the switch the chain was started with if it is the same one
    const auto whenOf = [&](const NavFeature& f)
    {
        return f.mSwitch == 1 ? 1 : (f.mSwitch > 1 && f.mSwitch == knownSwitch ? knownValue : 0);
    };
    // Into another well: the game puts him in the one whose box he is in as he falls
    for (std::size_t i = 0; depth < 8 && i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& f = mInput.mFeatures[i];
        if ((f.mKind == FeatureKind::eWellLocal || f.mKind == FeatureKind::eWellExpress) && f.mHalf == half && x >= f.mX1 && x <= f.mX2 && y >= f.mY1 - 4 && y <= f.mY2 + 4 && (fromX < f.mX1 || fromX > f.mX2))
        {
            return WellOut(static_cast<s32>(i), whenOf(f), depth + 1, knownSwitch, knownValue);
        }
    }
    const s32 step = GridStep(half);
    if (x == 0 && y == 0)
    {
        return -1;
    }
    // Thrown to a point in the box of an edge that faces the way he flies, he catches it and ends hung from its
    // ledge. Measured in the Barracks' war room: the well at 1262,981, switched on, throws him to 1294,848, and
    // he hangs from the ledge at 1312,841.
    for (const NavFeature& e : mInput.mFeatures)
    {
        if (e.mKind == FeatureKind::eEdge && e.mA && (e.mAnyScale || e.mHalf == half) && (e.mDir == 2 || (e.mDir == 0) == (x < fromX)) && x >= e.mX1 && x <= e.mX2 && y >= e.mY1 - 4 && y <= e.mY2 + 4)
        {
            s32 ey = 0;
            const s32 line = FloorNear((e.mX1 + e.mX2) / 2, e.mY1, half, 12, &ey);
            if (line >= 0)
            {
                return NodeOnLine(line, (e.mX1 + e.mX2) / 2);
            }
        }
    }
    s32 fy = 0;
    const s32 under = FloorBelow(x, y - 40, half, &fy);
    // (thrown to a point in the air over a well, he comes down into it: the Mudanchee vault's path 3, from the
    // well at 512,720 to the one at 589,460)
    if (depth < 8)
    {
        // (he flies on a little the way he was thrown as he comes down: a well just past the point is fallen into
        // as well. Measured in the second Mudomo vault's background, thrown to 869,334 and down into the well at
        // 851..863, 360.)
        s32 below = -1;
        for (s32 k = 0; k <= 2 && below < 0; k++)
        {
            below = WellInFall(x + (x < fromX ? -k : k) * step / 2, y - 60, under >= 0 ? fy + 30 : y + 400, half);
        }
        if (below >= 0 && (fromX < mInput.mFeatures[below].mX1 || fromX > mInput.mFeatures[below].mX2))
        {
            return WellOut(below, whenOf(mInput.mFeatures[below]), depth + 1, knownSwitch, knownValue);
        }
    }
    if (under >= 0 && fy - y < 200)
    {
        // (a point well over the floor: he flies on the way he was thrown as he comes down, a cell and a half.
        // Measured in the Mudomo trial: thrown to 4150,880 from the right he came down at 4112,980, past the gate
        // that stands at 4150.)
        if ((fy - y) * (half ? 2 : 1) >= 60)
        {
            const s32 nx = x + (x < fromX ? -1 : 1) * 3 * step / 2;
            s32 ny = 0;
            const s32 on = FloorBelow(nx, y - 40, half, &ny);
            if (on >= 0 && std::abs(ny - fy) <= 12)
            {
                return nodeOnLine(on, nx);
            }
        }
        return nodeOnLine(under, x);
    }
    // Nothing under it: he flies on the way he was thrown and drops onto, or catches the edge of, what is next
    const s32 dir = x < fromX ? -1 : 1;
    for (s32 k = 1; k <= 4; k++)
    {
        const s32 nx = x + dir * k * step;
        const s32 line = FloorBelow(nx, y - 40, half, &fy);
        // (as far as the fall gives him time to drift: some 3 a frame. Measured in the Mudomo trial: thrown to
        // 2821,600 with no floor under it, he came down at 2787,880, not on the ledge three cells on at 620.)
        s32 frames = 0;
        for (s32 fallen = 0; fallen < std::max(0, fy - y) * (half ? 2 : 1); frames++)
        {
            fallen += std::min(20, 2 * (frames + 1));
        }
        if (line >= 0 && k * step * (half ? 2 : 1) <= 2 * frames + 25)
        {
            return nodeOnLine(line, nx);
        }
    }
    return under >= 0 ? nodeOnLine(under, x) : -1;
}

void NavGraph::ShotOut(const NavFeature& well, s32 vx100, s32 vy100, s32& x, s32& y) const
{
    const s32 scale = well.mHalf ? 1 : 2;
    // (in 256ths, frame by frame: from the well's middle at its floor, up and over until he comes down onto a floor)
    s32 px = (well.mX1 + well.mX2) / 2 * 256;
    s32 py = well.mY2 * 256;
    // (from the floor he stands on in it, where its box reaches down past that floor: Paramonia's path 1, the well of
    // 2551..2575 and 784..864 on the floor at 798, with switch 120 on, throws him up onto the ledge of the pull ring
    // at 2488,319; taken from 864, he came down at 2438,705)
    s32 standY = 0;
    if (!mInput.mIsAe && FloorBelow((well.mX1 + well.mX2) / 2, well.mY1, well.mHalf, &standY) >= 0 && standY < well.mY2)
    {
        py = standY * 256;
    }
    const s32 vx = vx100 * 256 / 100 * scale / 2;
    s32 vy = vy100 * 256 / 100 * scale / 2;
    const s32 g = 18 * 256 / 10 * scale / 2;
    for (s32 t = 0; t < 200; t++)
    {
        const s32 nx = px + vx;
        const s32 ny = py + vy;
        vy = std::min(vy + g, 20 * 256);
        if (ny > py)
        {
            s32 fy = 0;
            if (FloorBelow(nx / 256, py / 256, well.mHalf, &fy) >= 0 && fy <= ny / 256)
            {
                x = nx / 256;
                y = fy - 1;
                return;
            }
        }
        px = nx;
        py = ny;
        // (AO: past a screen's last cell he is on the next screen's first, as a walk takes him (the hop's sim, above). Proved
        // by hand in the Scrabanian Temple's path 4: the well of 3501..3525 at 215, switch 52 on, throws him at -11 a frame
        // from 3512 over the screen's edge at 3312, and he comes down at 2413 on the floor of 2288..2588, the torch's.)
        if (!mInput.mIsAe && vx != 0)
        {
            const s32 first = well.mHalf ? kAoFirstCellXHalf : kAoFirstCellX;
            const s32 last = well.mHalf ? kAoLastCellXHalf : kAoLastCellX;
            const s32 span = last + GridStep(well.mHalf) - first;
            const s32 inCam = Mod(px / 256, kAoCamW);
            if (vx > 0 && inCam >= last + GridStep(well.mHalf))
            {
                px += (kAoCamW - span) * 256;
            }
            else if (vx < 0 && inCam < first)
            {
                px -= (kAoCamW - span) * 256;
            }
        }
        // (AO: up past the top of a screen's band he is put low on the screen above, as high off its bottom as he is
        // tall: BaseAliveGameObject::VSetYSpawn, camera top + 356 + his frame's height, 66 at full size. Measured in
        // Scrabania's path 1, the well at 3600,785: from 579 to 422, and out onto the floor of the bell at 317.)
        if (!mInput.mIsAe && vy < 0 && Mod(py / 256, kAoCamH) < kAoTopY && py / 256 >= kAoCamH)
        {
            py = ((py / 256) / kAoCamH * kAoCamH - kAoCamH + 356 + 66 * scale / 2) * 256;
        }
    }
    x = px / 256;
    y = py / 256;
}

s32 NavGraph::WellOut(s32 featureIdx, s32 when, s32 depth, s32 knownSwitch, s32 knownValue) const
{
    const NavFeature& f = mInput.mFeatures[featureIdx];
    if (depth == 0 && f.mSwitch > 1)
    {
        knownSwitch = f.mSwitch;
        knownValue = when;
    }
    const s32 centre = (f.mX1 + f.mX2) / 2;
    // Shot out of a well that names no place he pops up two cells to its right, and a hoist that reaches down into
    // that rise catches him: he ends hung from the floor at its top (the Mudomo vault's path 12: the well at
    // 437,1500 is the only way up to the lock's ledge at 487,1380, whose hoist ends 40 over the floor below)
    const auto caught = [&](const NavFeature& well, s32 from) -> s32
    {
        const s32 px = from + 2 * GridStep(well.mHalf);
        const s32 scale = well.mHalf ? 2 : 1;
        for (const NavFeature& h : mInput.mFeatures)
        {
            if (h.mKind == FeatureKind::eHoist && h.mHalf == well.mHalf && px >= h.mX1 && px <= h.mX2 && h.mY1 < well.mY1 && h.mY2 >= well.mY1 - 100 / scale && h.mY2 < well.mY2 - 10 / scale)
            {
                s32 hy = 0;
                const s32 line = FloorNear(px, h.mY1, well.mHalf, 12, &hy);
                if (line >= 0)
                {
                    return NodeOnLine(line, px);
                }
            }
        }
        return -1;
    };
    if (f.mKind == FeatureKind::eWellLocal)
    {
        s32 x = when == 1 ? f.mOnC : f.mC;
        s32 y = when == 1 ? f.mOnD : f.mD;
        if (f.mThrowSpeed && (x != 0 || y != 0))
        {
            ShotOut(f, x, y, x, y);
        }
        if (x == 0 && y == 0)
        {
            const s32 hung = caught(f, centre);
            if (hung >= 0)
            {
                return hung;
            }
            // Nowhere to throw him: he pops out and comes down two cells to its right (Necrum's path 3, the
            // well at 937,980)
            s32 fy = 0;
            const s32 line = FloorBelow(centre + 2 * GridStep(f.mHalf), f.mY1 - 20, f.mHalf, &fy);
            return line >= 0 ? NodeOnLine(line, centre + 2 * GridStep(f.mHalf)) : -1;
        }
        // (thrown up to a point a little under a trap door's floor, he goes on up through it, open, and comes down on
        // that floor. Measured in Zulag 12: the well at 450,640 throws him to 479,533, and he lands on the floor at
        // 480 by the open trap door, not back down on the ledge at 660 the well is on. Under a floor with no door
        // there he is stopped by it: the Mudanchee vaults' wells, taken up onto the floors over them, had him
        // stuck.)
        if (y < f.mY1 - 40)
        {
            s32 fy = 0;
            const s32 line = FloorBelow(x, y - 80, f.mHalf, &fy);
            bool door = false;
            for (const NavFeature& t : mInput.mFeatures)
            {
                door = door || (t.mKind == FeatureKind::eTrapDoor && t.mHalf == f.mHalf && x >= t.mX1 - GridStep(f.mHalf) && x <= t.mX2 + GridStep(f.mHalf) && std::abs(t.mY1 - fy) <= 30);
            }
            if (line >= 0 && door && fy < y && y - fy <= 80)
            {
                const s32 on = NodeOnLine(line, x);
                if (on >= 0)
                {
                    return on;
                }
            }
        }
        return Thrown(x, y, centre, f.mHalf, depth, knownSwitch, knownValue, f.mY2);
    }
    // An express well: he is put in the well it names in the camera it names, and shot out of that one
    if ((when == 1 ? f.mOnDestPath : f.mDestPath) >= 0)
    {
        return -1;
    }
    const s32 id = when == 1 ? f.mOnA : f.mA;
    const s32 camera = when == 1 ? f.mOnDestCamera : f.mDestCamera;
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& other = mInput.mFeatures[i];
        if ((other.mKind != FeatureKind::eWellExpress && other.mKind != FeatureKind::eWellLocal) || other.mB != id || other.mCamera != camera)
        {
            continue;
        }
        const s32 from = (other.mX1 + other.mX2) / 2;
        // (shot out at speeds: of an express well its own, of a local one those for coming into it from an express well)
        if (other.mThrowSpeed)
        {
            const s32 vx = other.mKind == FeatureKind::eWellLocal ? other.mExitC : other.mC;
            const s32 vy = other.mKind == FeatureKind::eWellLocal ? other.mExitD : other.mD;
            if (vx == 0 && vy == 0)
            {
                return -1;
            }
            s32 x = 0;
            s32 y = 0;
            ShotOut(other, vx, vy, x, y);
            return Thrown(x, y, from, other.mHalf, depth, knownSwitch, knownValue, other.mY2);
        }
        if (other.mKind == FeatureKind::eWellLocal)
        {
            if (static_cast<s32>(i) == featureIdx || depth >= 8)
            {
                return -1;
            }
            return WellOut(static_cast<s32>(i), other.mSwitch == 1 ? 1 : (other.mSwitch > 1 && other.mSwitch == knownSwitch ? knownValue : 0), depth + 1, knownSwitch, knownValue);
        }
        if (other.mC == 0 && other.mD == 0)
        {
            const s32 hung = caught(other, from);
            if (hung >= 0)
            {
                return hung;
            }
            s32 fy = 0;
            const s32 line = FloorBelow(from, other.mY1 - 60, other.mHalf, &fy);
            // (AE, saving them: an express well with no point to throw him at shoots him up and two cells to its right
            // (Abe::Calc_Well_Velocity_45C530: 2.796 across a frame, as high as 80), as a local one does: where that is
            // on another floor, there, over whatever is between. The Mudomo vault's path 14: out of #10006 at 629,600
            // he comes down at 654 in the pit by it, over its wall at 635, on the trap doors at 638; out of #9013 at
            // 495,449 at 524,449, not on the trap doors at 388 over it.)
            if (mInput.mIsAe && mInput.mSaves)
            {
                s32 ry = 0;
                const s32 right = FloorBelow(from + 2 * GridStep(other.mHalf), other.mY1 - 20, other.mHalf, &ry);
                // (only from a well in a floor, or one with a floor over it: not from one high over the floor under it. The
                // Mudomo vault's path 11: out of the well at 1636,400, the floor at 480 some 140 under the well it comes out
                // of was the one planned with.)
                if (right >= 0 && right != line && (line < 0 || fy < other.mY1 + 60))
                {
                    return NodeOnLine(right, from + 2 * GridStep(other.mHalf));
                }
            }
            return line >= 0 ? NodeOnLine(line, from) : -1;
        }
        // (thrown at a point below its own floor: he comes down on the first floor under him on the way, its own
        // or one between. Hub 2's background well at 499,368, aimed at 525,565: he lands by it on the floor at 379.)
        if (other.mD > other.mY2)
        {
            s32 fy = 0;
            const s32 line = FloorBelow(other.mC, other.mY1 - 20, other.mHalf, &fy);
            // (its own floor, not one over it: the Mudomo vault's path 11, the well at 1636,400)
            if (line >= 0 && fy <= other.mD && fy >= other.mY1)
            {
                return NodeOnLine(line, other.mC);
            }
        }
        return Thrown(other.mC, other.mD, from, other.mHalf, depth, knownSwitch, knownValue, other.mY2);
    }
    return -1;
}

void NavGraph::AddWellEdges(std::vector<NavEdge>& edges, s32 from, s32 wellIdx, EdgeKind kind, s32 cost, s32 feature, bool left) const
{
    const NavFeature& well = mInput.mFeatures[wellIdx];
    const bool express = well.mKind == FeatureKind::eWellExpress;
    const s32 off = well.mSwitch == 1 ? -1 : WellOut(wellIdx, 0);
    const s32 on = well.mSwitch <= 0 ? -1 : WellOut(wellIdx, 1);
    const bool offOut = WellLeadsOut(well, false);
    const bool onOut = WellLeadsOut(well, true);
    const auto add = [&](s32 to, s32 when)
    {
        if (to >= 0 && to != from)
        {
            AddEdge(edges, from, to, kind, cost, feature, left);
            edges.back().mWell = wellIdx;
            edges.back().mWhen = when;
        }
    };
    // (a well whose switch is set by standing where it is jumped into from: it leads where that sets it to. The
    // second Mudomo vault's background wells, each in a box that turns it.)
    s32 zone = -1;
    for (const NavFeature& z : mInput.mFeatures)
    {
        const NavNode& at = mNodes[from];
        if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == well.mSwitch && well.mSwitch > 1 && z.mA <= 1 && (z.mAnyScale || z.mHalf == at.mHalf) && at.mX >= z.mX1 && at.mX <= z.mX2 && at.mY - 10 >= z.mY1 && at.mY - 10 <= z.mY2)
        {
            zone = z.mA == 0 ? 1 : 0;
        }
    }
    if (zone >= 0 && kind == EdgeKind::eWell)
    {
        add(zone == 1 ? on : off, -1);
    }
    else if (well.mSwitch <= 1 || (off == on && !offOut && !onOut))
    {
        add(well.mSwitch == 1 ? on : off, -1);
    }
    else
    {
        add(off, 0);
        add(on, 1);
    }
}

s32 NavGraph::WellInFall(s32 x, s32 fromY, s32 toY, bool half) const
{
    // (the game asks whether the point he is at is in the well's box on each frame of the fall)
    s32 best = -1;
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& f = mInput.mFeatures[i];
        // (one on the floor he lands on is the other rule's: there he may drift into it)
        if ((f.mKind == FeatureKind::eWellLocal || f.mKind == FeatureKind::eWellExpress) && f.mHalf == half && x >= f.mX1 && x <= f.mX2 && f.mY1 > fromY + 30 && f.mY2 < toY - 10 && (best < 0 || f.mY1 < mInput.mFeatures[best].mY1))
        {
            best = static_cast<s32>(i);
        }
    }
    return best;
}

s32 NavGraph::WellLanding(const NavFeature& well) const
{
    // (where it throws him, by the same rule as a well he jumps into: Thrown)
    return Thrown(well.mC, well.mD, (well.mX1 + well.mX2) / 2, well.mHalf, 0, -1, 0, well.mY2);
}

void NavGraph::AddEdge(std::vector<NavEdge>& edges, s32 from, s32 to, EdgeKind kind, s32 cost, s32 feature, bool left) const
{
    if (to < 0 || to == from)
    {
        return;
    }
    NavEdge e;
    e.mFrom = from;
    e.mTo = to;
    e.mKind = kind;
    e.mCost = cost;
    e.mFeature = feature;
    e.mLeft = left;
    edges.push_back(e);
}

// AO: run into an open trap door, he goes on at his run's pace as he falls (Abe::Motion_94_RunOffEdge, then Motion_3_Fall: no
// slowing of it), 5.5 a frame along, 2 a frame down at first and 1.8 more each frame up to 20, and comes down on the first floor
// he meets. Measured (r15/auto/td3), the Rupture Farms return's path 15, the door of 7619..7643,316 that ring #6000 opens: run at
// from 1 to 8 cells off he was off it at 7620 and came down at 7708 on the ledge of 695 by the boom machine, every time; walked
// at, he stops at its edge, and stood on it as it opens he drops straight down to 793, on the floor of the two Sligs there.
// ("Pull the rope and dive into the trap door before it shuts. Load up on grenades if necessary then chant to possess a Slig".)
s32 NavGraph::RunIntoTrap(const NavNode& over, s32 trap, s32 dir) const
{
    if (mInput.mIsAe || over.mHalf || trap < 0)
    {
        return -1;
    }
    const NavFeature& door = mInput.mFeatures[trap];
    const s32 offX = dir > 0 ? door.mX1 : door.mX2;
    const s32 step = GridStep(over.mHalf);
    // (down past the bottom of a screen into the one under it, he is 170 further down a frame later: measured there, 414 to
    // 604 as the camera changed)
    s32 y = over.mY;
    s32 vy = 1;
    s32 lastX = offX;
    for (s32 t = 1; t <= 90; t++)
    {
        const s32 x = offX + dir * (t * 11) / 2;
        const s32 camTop = FloorDiv(y, kAoCamH) * kAoCamH;
        s32 fromY = y;
        y += vy;
        if (y > camTop + 420)
        {
            y += 170;
            fromY += 170;
        }
        vy = std::min(20, vy + 2 - (t % 5 == 0 ? 1 : 0));
        if (WallBetween(lastX, x, y, over.mHalf))
        {
            return -1;
        }
        lastX = x;
        // (the first floor under him he goes down past in this frame: not the door's own floor beside it)
        s32 best = -1;
        s32 bestY = 0;
        for (std::size_t i = 0; i < mInput.mLines.size(); i++)
        {
            const NavLine& line = mInput.mLines[i];
            // (or a half cell past its end: measured, run in to the left he came down on the end of the floor of 7314..7519,793
            // at 7508, the drift a little more than this has it)
            const s32 lineX = std::clamp(x, std::min(line.mX1, line.mX2), std::max(line.mX1, line.mX2));
            if (!IsFloor(line, over.mHalf) || std::abs(lineX - x) > step / 2)
            {
                continue;
            }
            const s32 ly = YOnLine(line, lineX);
            if (ly > std::max(fromY, over.mY + 10) && ly <= y && (best < 0 || ly < bestY))
            {
                best = static_cast<s32>(i);
                bestY = ly;
            }
        }
        if (best < 0)
        {
            continue;
        }
        for (const NavFeature& f : mInput.mFeatures)
        {
            if ((f.mKind == FeatureKind::eDeathDrop && x >= f.mX1 - step && x <= f.mX2 + step && f.mY1 <= bestY && f.mY2 >= over.mY) ||
                (f.mKind == FeatureKind::eTrapDoor && x >= f.mX1 && x <= f.mX2 && std::abs(f.mY1 - bestY) <= 12))
            {
                return -1;
            }
        }
        const NavLine& on = mInput.mLines[best];
        const s32 node = NodeOnLine(best, std::clamp(x, std::min(on.mX1, on.mX2), std::max(on.mX1, on.mX2)));
        return node >= 0 && std::abs(mNodes[node].mX - x) <= step && !mNodes[node].mHazard ? node : -1;
    }
    return -1;
}

// AE: off the very end of a floor with nothing under the flight for five cells, down into a well far below: he flies some five
// and a half cells and then comes straight down. From a stand two or three cells short of the end (as far back as the floor
// lets him: a wall behind leaves two). The Mines' path 2, "run and jump off the very end of the ledge you were hanging on.
// You'll land in a hidden well": measured, from 3712,1960 (the wall of 3725 behind) off 3662 to the left he came down at
// 3524 into the well of 3500..3524,2260, which threw him up behind the rocks at 3387,2020 (Secret 4). Only in the graph of a
// run that saves Mudokons, which is what it is there for.
void NavGraph::AddWellRunJump(std::vector<NavEdge>& edges, s32 from, s32 dir) const
{
    const NavNode& n = mNodes[from];
    if (!mInput.mIsAe || !mInput.mSaves || n.mLow || n.mHazard || n.mLiftStop >= 0)
    {
        return;
    }
    const s32 step = GridStep(n.mHalf);
    const auto plain = [&](s32 at)
    {
        const s32 node = NodeOnLine(n.mLine, at);
        return node >= 0 && std::abs(mNodes[node].mX - at) <= step / 2 && !mNodes[node].mHazard && !mNodes[node].mLow && mNodes[node].mLiftStop < 0;
    };
    s32 x = n.mX;
    s32 cells = 0;
    while (cells < 3 && plain(x + dir * step) && !WallBetween(x, x + dir * step, n.mY, n.mHalf))
    {
        x += dir * step;
        cells++;
    }
    // (x: the take-off, the floor's end; and from the cell furthest back that the floor gives, three at most)
    if (cells < 2 || plain(x + dir * step) || (cells == 2 && plain(n.mX - dir * step) && !WallBetween(n.mX, n.mX - dir * step, n.mY, n.mHalf)))
    {
        return;
    }
    const s32 y = n.mY;
    for (s32 k = 1; k <= kRunJumpLedgeCells; k++)
    {
        const s32 at = x + dir * k * step;
        if (WallBetween(at - dir * step, at, y, n.mHalf) || CeilingOver(at, y, n.mHalf))
        {
            return;
        }
        s32 fy = 0;
        const s32 line = FloorNear(at, y, n.mHalf, 12, &fy);
        const s32 node = line >= 0 ? NodeOnLine(line, at) : -1;
        if (node >= 0 && std::abs(mNodes[node].mX - at) <= step / 2 && !mNodes[node].mHazard)
        {
            return;
        }
    }
    const s32 downX = x + dir * (11 * step / 2);
    s32 belowY = 0;
    const bool under = FloorBelow(downX, y + 1, n.mHalf, &belowY) >= 0;
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& w = mInput.mFeatures[i];
        // (far below, with no floor over it on the way down: the well's box stands on the floor it comes down to, or hangs
        // in the air)
        if ((w.mKind == FeatureKind::eWellLocal || w.mKind == FeatureKind::eWellExpress) && w.mHalf == n.mHalf && downX >= w.mX1 - step / 2 && downX <= w.mX2 + step / 2 &&
            w.mY1 > y + 150 && (!under || belowY >= w.mY1 - 5))
        {
            const std::size_t had = edges.size();
            AddWellEdges(edges, from, static_cast<s32>(i), EdgeKind::eRunJump, kRunJumpCost + kWellCost, -1, dir < 0);
            for (std::size_t e = had; e < edges.size(); e++)
            {
                edges[e].mX = x;
            }
            return;
        }
    }
}

// AE, saving them, Zulag 2: the running jumps over its last two rows of mines (from, take-off, down at), Build
static const s32 kZulag2Jumps[2][3] = {{2237, 2162, 2062}, {2062, 2037, 1937}};

s32 NavGraph::Zulag2NextTakeoff(s32 takeoff)
{
    return takeoff == kZulag2Jumps[0][1] ? kZulag2Jumps[1][1] : 0;
}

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

void NavGraph::AddLedgeCatches(std::vector<NavEdge>& edges, s32 from, s32 dir) const
{
    // Measured in the Mudanchee trial's last room: from a stand at 37,100 on a ledge that ends at 62, turned, one
    // cell run and off at 62, he caught the hoist at 187,100 five cells on (the run jump goes as far whatever the
    // run before it was). The two ledges there are the walkthrough's way to keep clear of the Fleeches: "jump
    // across to the far ledge, pull up".
    const NavNode& n = mNodes[from];
    const s32 step = GridStep(n.mHalf);
    const s32 takeoff = StepX(n.mX, dir, n.mHalf);
    const s32 off = NodeOnLine(n.mLine, takeoff);
    if (off < 0 || std::abs(mNodes[off].mX - takeoff) > step / 2 || mNodes[off].mHazard || mNodes[off].mLow || n.mLow || WallBetween(n.mX, takeoff, n.mY, n.mHalf))
    {
        return;
    }
    const s32 y = mNodes[off].mY;
    // (AO: no jump up to a hoist or an edge with a hazard cell, a mine, on his floor between his cell and it: the run is on it, or the flight
    // begins over it too late. The plain running jumps keep clear of one (mineAhead); AddRunJumps' hoist jumps do the same, mineBetween.
    // The Stock Yards' path 3, up the hoist of 1539 from a stand at 1464: one cell run and he is on Mine#8011.)
    const auto mineTo = [&](s32 toX, std::vector<s32>* more)
    {
        s32 found = -1;
        for (s32 mx = n.mX; !mInput.mIsAe && (dir > 0 ? mx <= toX : mx >= toX); mx += dir * step)
        {
            const s32 cell = NodeOnLine(n.mLine, mx);
            if (cell >= 0 && std::abs(mNodes[cell].mX - mx) <= step / 2 && mNodes[cell].mHazard)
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
    // Up to a ledge: off the last cell of a floor, the jump catches an edge (or a hoist) that faces him two and
    // a half to three and a half cells on and up to 100 higher (measured in the Mudomo trial: off 2462,720 to
    // hang from 2537,620, the walkthrough's "immediately jump to the ledge above")
    {
        s32 ny = 0;
        const s32 beyond = FloorNear(takeoff + dir * step, y, n.mHalf, 12, &ny);
        for (std::size_t fi = 0; fi < mInput.mFeatures.size(); fi++)
        {
            const NavFeature& f = mInput.mFeatures[fi];
            if (!CatchesUp(f, takeoff, y, n.mHalf, dir))
            {
                continue;
            }
            // (AO: a hoist high over a floor that goes on under it is caught all the same, the jump going up past it. The
            // Paramonian Temple's nest, off the lift at 2538,2239 left to hang from 2413,2138 a hundred up, wherever on
            // 2538..2476 the jump was asked for: "Ride the elevator up and run and jump to the left ledge immediately")
            if (beyond >= 0 && !(!mInput.mIsAe && f.mKind == FeatureKind::eHoist && (y - f.mY1) * (n.mHalf ? 2 : 1) >= kHighLedge))
            {
                continue;
            }
            // (AO: but not from the far end of that reach where the floor goes on under the flight, off no lift: a hoist is caught
            // while he rises and flies level (Abe::Motion_33_RunJumpMid, the point a frame behind him inside the hoist's box),
            // some 86 on from the take-off cell with a cell of run before it, and three and a half cells is 88. The Rupture
            // Farms return's path 15: off 4486,795 at the hoist of 4574..4598 he was two pixels short of its box as the fall
            // began, went through it falling and caught the rim of the floor beyond; off 4511 and 4536 he hangs from it.)
            if (!mInput.mIsAe && beyond >= 0 && n.mLiftStop < 0 && f.mKind == FeatureKind::eHoist && (dir > 0 ? f.mX1 - takeoff : takeoff - f.mX2) * (n.mHalf ? 2 : 1) > 3 * GridStep(false) + 4)
            {
                continue;
            }
            s32 ly = 0;
            const s32 lx = (f.mX1 + f.mX2) / 2;
            const s32 line = FloorNear(lx, f.mY1, n.mHalf, 12, &ly);
            const s32 ledge = line >= 0 ? NodeOnLine(line, lx) : -1;
            std::vector<s32> more;
            const s32 mine = f.mKind == FeatureKind::eHoist ? mineTo(takeoff, &more) : -1;
            if (ledge >= 0 && std::abs(mNodes[ledge].mX - lx) <= step && !mNodes[ledge].mHazard && mine != -2)
            {
                // (the one over a floor dear but off a lift's platform, where the way along the floor is what waits for him: it
                // is the way off the nest's lift before its Paramites are down)
                // (and off a lift's platform cheaper than stepping off it at all: it is the quick way off a lift that arrives
                // among what waits for him, and the walk to the hoist and the turns killed him there 50 times in a run. The
                // planner weighs the crossing off the lift's cells, not the hoist after it, so it is cheaper than a walk.)
                const bool overFloor = beyond >= 0 && n.mLiftStop < 0;
                const bool offLift = beyond >= 0 && n.mLiftStop >= 0;
                AddEdge(edges, from, ledge, EdgeKind::eRunJump, offLift ? kWalkCost - 1 : kRunJumpCost + (overFloor ? 150 : 10), static_cast<s32>(fi), dir < 0);
                edges.back().mX = takeoff;
                edges.back().mRunUpClear = mine;
                edges.back().mMoreClear = more;
            }
        }
    }
    // AO: the same over a floor that goes on under the ledge, from nearer still: a cell and a half on (CatchesUp's are two
    // and more). Measured in the Paramonian Temple's escape, cam 6: landed at 3512 from the jump over the gap with
    // Paramites after him, on at a run and off at 3487, he hung from the ledge of 1179 at 3437 (its hoist 3426..3450);
    // stopped under the hoist to climb, they had him. (dear, as the hang is)
    for (std::size_t fi = 0; !mInput.mIsAe && !n.mHalf && fi < mInput.mFeatures.size(); fi++)
    {
        const NavFeature& f = mInput.mFeatures[fi];
        const s32 rise = y - f.mY1;
        const s32 near = dir > 0 ? f.mX1 - takeoff : takeoff - f.mX2;
        if (f.mKind != FeatureKind::eHoist || f.mHalf || !(f.mDir == 2 || (f.mDir == 0) == (dir < 0)) || rise < kHighLedge || rise > 110 || near < step + step / 2 - 2 || near >= 2 * step ||
            FloorNear(takeoff + dir * step, y, n.mHalf, 12, nullptr) < 0 || WallBetween(takeoff, dir > 0 ? f.mX1 : f.mX2, y, n.mHalf))
        {
            continue;
        }
        s32 ly = 0;
        const s32 lx = (f.mX1 + f.mX2) / 2;
        const s32 line = FloorNear(lx, f.mY1, n.mHalf, 12, &ly);
        const s32 ledge = line >= 0 ? NodeOnLine(line, lx) : -1;
        std::vector<s32> more;
        const s32 mine = mineTo(takeoff, &more);
        if (ledge >= 0 && std::abs(mNodes[ledge].mX - lx) <= step && !mNodes[ledge].mHazard && mine != -2)
        {
            AddEdge(edges, from, ledge, EdgeKind::eRunJump, kRunJumpCost + 150, static_cast<s32>(fi), dir < 0);
            edges.back().mX = takeoff;
            edges.back().mRunUpClear = mine;
            edges.back().mMoreClear = more;
        }
    }
    s32 x = takeoff;
    for (s32 k = 1; k <= kRunJumpLedgeCells; k++)
    {
        const s32 nx = StepX(x, dir, n.mHalf);
        if (WallBetween(x, x + dir * step, y, n.mHalf) || CeilingOver(nx, y, n.mHalf))
        {
            return;
        }
        x = nx;
        s32 fy = 0;
        s32 line = FloorNear(x, y, n.mHalf, 12, &fy);
        // AO: a hoist's ledge up to 26 higher than the floor he jumps from is caught too. Measured in the Paramonian
        // Temple escape's path 9 (cam 12): off 4486,1659 he caught the hoist at 4611,1638 (its ledge 1639), the
        // walkthrough's "jump to the left ledge then jump back to the right ledge and climb up".
        const bool aoUp = k == kRunJumpLedgeCells && !mInput.mIsAe && !n.mHalf;
        if (line < 0 && aoUp)
        {
            line = FloorNear(x, y - 19, n.mHalf, 7, &fy);
        }
        const s32 node = line >= 0 ? NodeOnLine(line, x) : -1;
        const bool floor = node >= 0 && std::abs(mNodes[node].mX - x) <= step / 2;
        if (k < kRunJumpLedgeCells)
        {
            // (nothing under the flight)
            if (floor)
            {
                return;
            }
            continue;
        }
        s32 hoistIdx = -1;
        const NavFeature* hoist = FeatureAt(FeatureKind::eHoist, x, y + 16, n.mHalf, &hoistIdx);
        if (floor && !mNodes[node].mHazard && hoist && (hoist->mDir == 2 || (hoist->mDir == 0) == (dir < 0)) &&
            (std::abs(hoist->mY1 - y) <= 12 || (aoUp && hoist->mY1 < y && hoist->mY1 >= y - 26)))
        {
            // (dear: he ends hung from the ledge and has to pull himself up, some 60 frames more than a jump that
            // lands, and it is the way only where there is no other. The Mines' path 6: chosen over stepping off
            // and dropping, it cost the 40 frames the timed escape does not have.)
            AddEdge(edges, from, node, EdgeKind::eRunJump, kRunJumpCost + 150, hoistIdx, dir < 0);
            edges.back().mX = takeoff;
        }
        // The edge of a ledge that faces him does the same (the Barracks' path 7: off the ledge at 1012,720, three
        // cells long, to the edge of the one at 887, which is the walkthrough's way up the middle there)
        for (std::size_t i = 0; floor && !mNodes[node].mHazard && !hoist && i < mInput.mFeatures.size(); i++)
        {
            const NavFeature& f = mInput.mFeatures[i];
            if (f.mKind == FeatureKind::eEdge && f.mA && (f.mAnyScale || f.mHalf == n.mHalf) && (f.mDir == 2 || (f.mDir == 0) == (dir < 0)) && x >= f.mX1 - 2 && x <= f.mX2 + 2 && std::abs(f.mY1 - y) <= 12)
            {
                bool there = false;
                for (const NavEdge& e : edges)
                {
                    there = there || (e.mFrom == from && e.mTo == node && e.mKind == EdgeKind::eRunJump);
                }
                // (nor beyond a ledge the same jump catches higher up on its way)
                for (const NavFeature& up : mInput.mFeatures)
                {
                    there = there || (&up != &f && CatchesUp(up, takeoff, y, n.mHalf, dir));
                }
                if (!there)
                {
                    AddEdge(edges, from, node, EdgeKind::eRunJump, kRunJumpCost + 150, static_cast<s32>(i), dir < 0);
                    edges.back().mX = takeoff;
                }
                break;
            }
        }
    }
}

// A teleporter's cell: the way to the one it sends to
void NavGraph::AddTeleportEdges(std::vector<NavEdge>& edges, s32 from) const
{
    const NavNode& n = mNodes[from];
    s32 featureIdx = -1;
    const NavFeature* tele = FeatureAt(FeatureKind::eTeleporter, n.mX, n.mY, n.mHalf, &featureIdx);
    // (one that a plate in it sets off: from the cells of the plate)
    for (const NavFeature& plate : mInput.mFeatures)
    {
        if (tele && plate.mKind == FeatureKind::ePlate && plate.mSwitch == tele->mSwitch && plate.mHalf == tele->mHalf && (plate.mX1 + plate.mX2) / 2 >= tele->mX1 && (plate.mX1 + plate.mX2) / 2 <= tele->mX2 &&
            std::abs(plate.mY2 - n.mY) <= 30 && (n.mX < plate.mX1 - 2 || n.mX > plate.mX2 + 2))
        {
            tele = nullptr;
        }
    }
    if (tele)
    {
        for (const NavFeature& other : mInput.mFeatures)
        {
            if (other.mKind == FeatureKind::eTeleporter && &other != tele && other.mA == tele->mB && other.mCamera == tele->mDestCamera)
            {
                s32 fy = 0;
                const s32 cx = (other.mX1 + other.mX2) / 2;
                // (the floor in its box, not one that its top touches: the Mudanchee trial has one right
                // under the floor of another)
                s32 line = FloorBelow(cx, other.mY1 + 5, other.mHalf, &fy);
                if (line < 0 || fy > other.mY2 + 12)
                {
                    line = FloorBelow(cx, other.mY1 - 20, other.mHalf, &fy);
                }
                AddEdge(edges, from, NodeOnLine(line, cx), EdgeKind::eTeleport, kWellCost, featureIdx, false);
                break;
            }
        }
    }
}

// Elum (Elum.cpp), at full size: how it goes, in hundredths of a pixel a frame. A walk is 25/9 a frame and a run
// 25/4; a hop is put 56 on at once and goes off at 9.85 and 2.7 up, with 0.9 of fall a frame (Motion_30_HopBegin,
// RunJumpMidAndHopMid); a running jump goes off at 11.43 and 4 up with 0.8 (Motion_33_RunJumpBegin). Once below
// where it went off it falls with 1.8 and loses 2.15 (a hop) or 1.1 (a jump) of its way along each frame
// (Motion_24_JumpToFall). Nothing it falls kills it but a death drop, and it grabs no ledge.
static const s32 kRideWalk = 278;
static const s32 kRideRun = 625;
static const s32 kRideHopJump = 56;
static const s32 kRideWallHeight = 40;
// Frames a cell: walking, and the rest
static const s32 kRideWalkCost = 9;
static const s32 kRideHopCost = 20;
static const s32 kRideJumpCost = 30;
static const s32 kRideFallCost = 20;
// Getting on (Abe's Motion_139 and 136, ~87 frames) and off (137 and 138, ~72)
static const s32 kMountCost = 90;
static const s32 kDismountCost = 75;
// After a running jump comes down it runs on (Motion_35_RunJumpLand, 18.75 on) until the run looks at the pad again
// and, let go, slides to a stop (Motion_37_RunSlideStop, some 40 on)
static const s32 kRideJumpRunOut = 60;
// RideFlight: it comes down nowhere it lives
static const s32 kNoLanding = -1000000;

s32 NavGraph::RideFlight(s32 x, s32 y, s32 dir, s32 vx100, s32 vy100, s32 gravity100, s32 fallGravity100, s32 decay100, s32* landY) const
{
    s32 px = x * 100;
    s32 py = y * 100;
    s32 vx = vx100;
    s32 vy = vy100;
    bool falling = false;
    // (over to the next screen: only onto a floor of its row, the skip between rows is not worked out here)
    bool crossed = false;
    for (s32 tick = 0; tick < 240; tick++)
    {
        s32 nx = px + dir * vx;
        const s32 ny = py + vy;
        if (WallBetween(px / 100, nx / 100, ny / 100, false, kRideWallHeight))
        {
            return kNoLanding;
        }
        // (AO: past a screen's last cell he is on the next screen's first, as a walk takes him: Scrabania's path 3, the
        // hop off the island of 2502..2578 comes down past 2663, on the floor of the next screen at 3312)
        if (!mInput.mIsAe)
        {
            const s32 span = kAoLastCellX + GridStep(false) - kAoFirstCellX;
            const s32 inCam = Mod(nx / 100, kAoCamW);
            if (dir > 0 && inCam >= kAoLastCellX + GridStep(false))
            {
                nx += (kAoCamW - span) * 100;
                crossed = true;
            }
            else if (dir < 0 && inCam < kAoFirstCellX)
            {
                nx -= (kAoCamW - span) * 100;
                crossed = true;
            }
        }
        if (vy >= 0)
        {
            for (const NavLine& line : mInput.mLines)
            {
                if (line.mType != kFloor || !IsFloor(line, false) || !Covers(line, nx / 100))
                {
                    continue;
                }
                const s32 ly = YOnLine(line, nx / 100);
                if (ly * 100 >= py - 100 && ly * 100 <= ny + 100)
                {
                    // (AO: where the way down goes through the floor's height, as the game's InAirCollision has it, not where
                    // the tick ends: past the floor's end there it goes down by it. Paramonia's path 8, the jump off 490 west
                    // over 357..478: through 1282 at 361, past the end at 357, where the tick's end at 352 was on it; it fell
                    // into the pit at 299,1409, 46 deaths. Off 465 it comes down at 340.)
                    if (!mInput.mIsAe && ny > py && std::abs(nx - px) <= vx + 1)
                    {
                        const s32 cx = px + dir * (vx * std::max(0, ly * 100 - py) / (ny - py));
                        if (!Covers(line, cx / 100))
                        {
                            continue;
                        }
                    }
                    if (FeatureAt(FeatureKind::eDeathDrop, nx / 100, ly - 5, false))
                    {
                        return kNoLanding;
                    }
                    if (crossed && FloorDiv(ly, kAoCamH) != FloorDiv(y, kAoCamH))
                    {
                        return kNoLanding;
                    }
                    *landY = ly;
                    return nx / 100;
                }
            }
        }
        px = nx;
        py = ny;
        if (FeatureAt(FeatureKind::eDeathDrop, px / 100, py / 100, false) || py > (y + 1500) * 100)
        {
            return kNoLanding;
        }
        falling = falling || py > (y + 2) * 100;
        vy += falling ? fallGravity100 : gravity100;
        vy = std::min(vy, 2000);
        if (falling)
        {
            vx = std::max(0, vx - decay100);
        }
    }
    return kNoLanding;
}

void NavGraph::AddRideLayer(std::vector<NavEdge>& edges)
{
    // A twin for each cell on a full size floor it can stand on: not on a mine (it sets them off), a lift or a trap door
    // (one that a switch clears is, as it is on foot, with the same condition: Scrabania's path 2, the floor past the
    // gap at its bottom, in the way of the two moving bombs until they are blown up)
    const std::size_t footCount = mNodes.size();
    const std::size_t footEdges = edges.size();
    // (the part of each that its mine keeps coming round: the round of one whose lines lead into one, none of one that
    // waits for a switch and goes along it once (Scrabania's path 7: the floor from 2430 to 3432 under the way into
    // the round by the gap at 3412..3462, ridden along as it chases), all of the rest)
    std::vector<BombCycle::Track> mineTracks = BombCycle::Tracks(mInput);
    for (BombCycle::Track& track : mineTracks)
    {
        if (track.mLoopFrom > 0)
        {
            track.mXs.erase(track.mXs.begin(), track.mXs.begin() + track.mLoopFrom);
            track.mYs.erase(track.mYs.begin(), track.mYs.begin() + track.mLoopFrom);
            track.mLoopFrom = 0;
        }
        else if (track.mLoopFrom < 0 && track.mWakeSwitch > 1)
        {
            track.mXs.clear();
            track.mYs.clear();
        }
    }
    for (std::size_t i = 0; i < footCount; i++)
    {
        const NavNode& n = mNodes[i];
        // (a lift's platform too: it carries the beast as it does him, and he works it on foot, NavGraph's ridden lift)
        if (n.mHalf || (n.mHazard && n.mClear < 0) || n.mTrapDoor >= 0)
        {
            continue;
        }
        NavNode r;
        r.mX = n.mX;
        r.mY = n.mY;
        r.mLine = n.mLine;
        r.mRide = true;
        r.mTwin = static_cast<s32>(i);
        // (on a lift's platform: walked onto only while the lift is there, as on foot)
        r.mLiftStop = n.mLiftStop;
        r.mHazard = n.mHazard;
        r.mClear = n.mClear;
        r.mHidden = n.mHidden;
        r.mHiddenStill = n.mHiddenStill;
        r.mZCover = n.mZCover;
        mNodes[i].mTwin = static_cast<s32>(mNodes.size());
        mNodes.push_back(r);
    }
    const s32 step = GridStep(false);
    // The riding cell on a floor nearest x, or -1
    // (AO: come down between a screen's last cell and its edge, he is on that cell as far as the cells go: Scrabania's
    // path 3, the hop off the island of 2502..2578 lands at 2687, past the last cell 2663)
    const auto rideAt = [&](s32 line, s32 x) -> s32
    {
        const s32 foot = NodeOnLine(line, x);
        const bool margin = !mInput.mIsAe && foot >= 0 && ((Mod(x, kAoCamW) > kAoLastCellX && Mod(x, kAoCamW) < kAoLastCellX + step && Mod(mNodes[foot].mX, kAoCamW) == kAoLastCellX) ||
                                                           (Mod(x, kAoCamW) < kAoFirstCellX && Mod(x, kAoCamW) >= kAoFirstCellX - step && Mod(mNodes[foot].mX, kAoCamW) == kAoFirstCellX));
        return foot >= 0 && (std::abs(mNodes[foot].mX - x) <= step / 2 || margin) ? mNodes[foot].mTwin : -1;
    };
    const auto floorLine = [&](s32 x, s32 y) -> s32
    {
        s32 fy = 0;
        return FloorNear(x, y, false, 4, &fy);
    };
    // Ridden running jumps that come down on a floor too short to run out on (taken only on into another, below)
    struct ShortJump final
    {
        s32 mFrom = 0;
        s32 mTakeoff = 0;
        s32 mLine = 0;
        s32 mLandX = 0;
        bool mLeft = false;
    };
    std::vector<ShortJump> shortJumps;
    // The walks on foot from each cell, left and right, and the lifts
    std::vector<s32> footWalk(footCount * 2, -1);
    std::vector<NavEdge> footLifts;
    for (const NavEdge& w : edges)
    {
        if (w.mKind == EdgeKind::eWalk && static_cast<std::size_t>(w.mFrom) < footCount)
        {
            footWalk[static_cast<std::size_t>(w.mFrom) * 2 + (w.mLeft ? 0 : 1)] = w.mTo;
        }
        if (w.mKind == EdgeKind::eLift && static_cast<std::size_t>(w.mFrom) < footCount)
        {
            footLifts.push_back(w);
        }
    }
    // A lift ridden with the beast on it: he gets off on the platform, works the lift on foot, and gets on again where it
    // stops (the beast stands on the platform the while, Elum's BaseAliveGameObject_PlatformId). Scrabania's path 2:
    // "Go down the elevator and obtain the Spirit Rings ... Have the Elum wait".
    for (const NavEdge& lift : footLifts)
    {
        const s32 a = mNodes[lift.mFrom].mTwin;
        const s32 b = mNodes[lift.mTo].mTwin;
        if (a >= 0 && b >= 0)
        {
            AddEdge(edges, a, b, EdgeKind::eLift, lift.mCost + kMountCost + kDismountCost, lift.mFeature, lift.mLeft);
        }
    }
    for (std::size_t i = footCount; i < mNodes.size(); i++)
    {
        const s32 from = static_cast<s32>(i);
        const NavNode n = mNodes[i];
        // (not on a way out of the path: stopped there he goes out, and the beast is left behind it. Scrabania's path 2,
        // off at 240,317 as he came in, and back there for it he was in path 1)
        bool exit = false;
        for (const NavExit& x : mExits)
        {
            exit = exit || x.mNode == n.mTwin;
        }
        // (nor where a flying mine's track comes by: getting on or off is some 80 frames stood still. Scrabania's path 3,
        // off on the island of 2502..2578 under the three that go round over it)
        for (const BombCycle::Track& track : mineTracks)
        {
            for (std::size_t k = 0; !exit && k < track.mXs.size(); k++)
            {
                const s32 tx1 = std::min(track.mXs[k], track.mXs[(k + 1) % track.mXs.size()]) - 15;
                const s32 tx2 = std::max(track.mXs[k], track.mXs[(k + 1) % track.mXs.size()]) + 15;
                const s32 ty1 = std::min(track.mYs[k], track.mYs[(k + 1) % track.mYs.size()]) - 25;
                const s32 ty2 = std::max(track.mYs[k], track.mYs[(k + 1) % track.mYs.size()]) + 5;
                exit = tx2 >= n.mX - 50 && tx1 <= n.mX + 50 && ty2 >= n.mY - 69 && ty1 <= n.mY;
            }
        }
        if (!exit)
        {
            AddEdge(edges, n.mTwin, from, EdgeKind::eMount, kMountCost, -1, false);
            AddEdge(edges, from, n.mTwin, EdgeKind::eDismount, kDismountCost, -1, false);
        }
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const bool left = dir < 0;
            const s32 nx = n.mX + dir * step;
            // A walk to the next cell along: where he walks on foot (over a screen's edge too, from its last cell to the
            // next screen's first), and nothing stops it at its height
            const s32 walkTo = footWalk[static_cast<std::size_t>(n.mTwin) * 2 + (left ? 0 : 1)];
            if (walkTo >= 0 && mNodes[walkTo].mTwin >= 0 && !WallBetween(n.mX, mNodes[walkTo].mX, n.mY, false, kRideWallHeight))
            {
                AddEdge(edges, from, mNodes[walkTo].mTwin, EdgeKind::eWalk, kRideWalkCost, -1, left);
                continue;
            }
            // The floor ends here (or a mine is next): a walk off it, a hop and a running jump over
            if (WallBetween(n.mX, nx, n.mY, false, kRideWallHeight))
            {
                continue;
            }
            const bool floorOn = floorLine(nx, n.mY) == n.mLine;
            s32 landY = 0;
            if (!floorOn)
            {
                const s32 lx = RideFlight(n.mX + dir * (step / 2), n.mY, dir, kRideWalk, 0, 180, 180, 0, &landY);
                const s32 line = lx == kNoLanding ? -1 : floorLine(lx, landY);
                const s32 to = line >= 0 ? rideAt(line, lx) : -1;
                if (to >= 0 && to != from)
                {
                    AddEdge(edges, from, to, EdgeKind::eFall, kRideFallCost, -1, left);
                }
            }
            // A hop: put 56 on, then off
            if (!WallBetween(n.mX, n.mX + dir * kRideHopJump, n.mY, false, kRideWallHeight))
            {
                const s32 lx = RideFlight(n.mX + dir * kRideHopJump, n.mY, dir, 985, -270, 90, 180, 215, &landY);
                const s32 line = lx == kNoLanding ? -1 : floorLine(lx, landY);
                const s32 to = line >= 0 ? rideAt(line, lx) : -1;
                if (to >= 0 && to != from)
                {
                    AddEdge(edges, from, to, EdgeKind::eHop, kRideHopCost, -1, left);
                }
            }
            // A running jump off this cell, run at from the one before it
            const s32 back = rideAt(n.mLine, n.mX - dir * step);
            if (back >= 0 && back != from)
            {
                const s32 lx = RideFlight(n.mX, n.mY, dir, 1143, -400, 80, 180, 110, &landY);
                s32 line = lx == kNoLanding ? -1 : floorLine(lx, landY);
                // (not onto the last pixels of a floor's end: a pixel or two out it goes down past it. Paramonia's path 5, off
                // 6684 west over the gap of 6547..6674: worked out to come down at 6547, in the game it went past that end and
                // fell, three deaths; off the cell past the edge, 6659, it is over, as at 3487 the other way)
                s32 inY = 0;
                if (line >= 0 && !mInput.mIsAe && FloorNear(lx - dir * 8, landY, false, 4, &inY) != line)
                {
                    line = -1;
                }
                const s32 stop = lx + dir * kRideJumpRunOut;
                const s32 to = line >= 0 ? rideAt(line, stop) : -1;
                // (it has to have the floor to run out on, with nothing on it)
                bool clear = to >= 0 && to != from && !WallBetween(lx, stop, landY, false, kRideWallHeight);
                for (s32 x = lx; clear && (x - stop) * dir <= 0; x += dir * step)
                {
                    clear = rideAt(line, x) >= 0;
                }
                if (clear)
                {
                    AddEdge(edges, back, to, EdgeKind::eRunJump, kRideJumpCost, -1, left);
                    edges.back().mX = n.mX;
                }
                // (one that comes down on a floor too short to run out on: only taken on into the next jump, below)
                else if (line >= 0 && rideAt(line, lx) >= 0 && rideAt(line, lx) != from)
                {
                    shortJumps.push_back({back, n.mX, line, lx, left});
                }
                // (and off the cell past the floor's end: the beast holds its line by where it was a cell back
                // (Elum::MoveOnLine's look behind), so its run reaches that cell and the jump is asked for there.
                // Paramonia's path 1, the gap of 3475..3600: off the last cell at 3462 it comes down a pixel short
                // of 3600 (measured), off 3487 it is over. "When the Elum reaches the very edge of the gap jump".)
                if (!floorOn && !clear)
                {
                    const s32 lx2 = RideFlight(nx, n.mY, dir, 1143, -400, 80, 180, 110, &landY);
                    s32 line2 = lx2 == kNoLanding ? -1 : floorLine(lx2, landY);
                    s32 in2Y = 0;
                    if (line2 >= 0 && FloorNear(lx2 - dir * 8, landY, false, 4, &in2Y) != line2)
                    {
                        line2 = -1;
                    }
                    const s32 stop2 = lx2 + dir * kRideJumpRunOut;
                    const s32 to2 = line2 >= 0 ? rideAt(line2, stop2) : -1;
                    bool clear2 = to2 >= 0 && to2 != from && !WallBetween(lx2, stop2, landY, false, kRideWallHeight);
                    for (s32 x = lx2; clear2 && (x - stop2) * dir <= 0; x += dir * step)
                    {
                        clear2 = rideAt(line2, x) >= 0;
                    }
                    if (clear2)
                    {
                        AddEdge(edges, back, to2, EdgeKind::eRunJump, kRideJumpCost, -1, left);
                        edges.back().mX = nx;
                    }
                }
            }
        }
    }
    // Ridden running jumps that come down on a floor too short to run out on, each taken on into the next running jump
    // whose run-up begins on it, at a run all the way (Prim::RunJump's mX2). Scrabania's path 7: over the gap of
    // 3425..3476 onto the floor of 3476..3576 and on over the gap of 3576..3626, "keep running and jump the gap and jump
    // again over the second gap with the mines".
    for (const ShortJump& a : shortJumps)
    {
        const s32 dir = a.mLeft ? -1 : 1;
        const std::size_t have = edges.size();
        for (std::size_t k = footEdges; k < have; k++)
        {
            const NavEdge& b = edges[k];
            // (or a hop off it: come at a run, the jump there is a running one, Elum's Motion_33_RunJumpBegin)
            const bool on = (b.mKind == EdgeKind::eRunJump && b.mX2 == 0) || b.mKind == EdgeKind::eHop;
            if (on && mNodes[b.mFrom].mRide && b.mLeft == a.mLeft && mNodes[b.mFrom].mLine == a.mLine && (mNodes[b.mFrom].mX - a.mLandX) * dir >= 0 && b.mTo != a.mFrom)
            {
                AddEdge(edges, a.mFrom, b.mTo, EdgeKind::eRunJump, kRideJumpCost + b.mCost - 20, -1, a.mLeft);
                edges.back().mX = a.mTakeoff;
                edges.back().mX2 = b.mKind == EdgeKind::eRunJump ? b.mX : mNodes[b.mFrom].mX;
            }
        }
    }
    // Ridden running jumps where the first comes down short of where the next one's run-up begins, on its floor: taken
    // together, as on foot (Build's running jumps), he never stops between them. Scrabania's path 3, "jump over the gap
    // on the third screen and when you land jump again": the island of 2502..2578 is in the way of the mines that go
    // round over it, and stood on it, one stops behind the beast.
    {
        const std::size_t have = edges.size();
        for (std::size_t i = footEdges; i < have; i++)
        {
            const NavEdge a = edges[i];
            if (a.mKind != EdgeKind::eRunJump || !mNodes[a.mFrom].mRide || a.mX2 != 0)
            {
                continue;
            }
            const s32 dir = a.mLeft ? -1 : 1;
            const s32 land = mNodes[a.mTo].mX - dir * kRideJumpRunOut;
            for (std::size_t k = footEdges; k < have; k++)
            {
                const NavEdge& b = edges[k];
                if (k != i && b.mKind == EdgeKind::eRunJump && mNodes[b.mFrom].mRide && b.mLeft == a.mLeft && b.mX2 == 0 && mNodes[b.mFrom].mLine == mNodes[a.mTo].mLine &&
                    (mNodes[b.mFrom].mX - land) * dir >= 0 && b.mTo != a.mFrom)
                {
                    NavEdge both = a;
                    both.mTo = b.mTo;
                    both.mCost = a.mCost + b.mCost - 20;
                    both.mX2 = b.mX;
                    edges.push_back(both);
                }
            }
        }
    }
    // No ridden hop or jump starts from or comes down on a floor that lies wholly where a flying mine's track comes by: it
    // is only gone across, in one of the jumps above (stopped there for a run-up, a mine that stops on its track stops by
    // the beast; and come down on it, the run on after the landing takes it off the far end)
    {
        const auto underMines = [&](const NavNode& n)
        {
            if (n.mLine < 0 || n.mLine >= static_cast<s32>(mInput.mLines.size()))
            {
                return false;
            }
            const NavLine& line = mInput.mLines[static_cast<std::size_t>(n.mLine)];
            for (const BombCycle::Track& track : mineTracks)
            {
                // (AO: not a moving bomb that waits for a switch: it is blown up before he goes by, and the jump is had
                // on that, by the hazard its box clears, below. Scrabania's path 2, "When both mines are together on the
                // right furthest from you chant to blow them up ... Mount the Elum and jump the gap to the right": the
                // round of the two by the bottom lift lies over the lift's floor, and the jump off it was never had.)
                if (track.mXs.size() < 2 || (!mInput.mIsAe && track.mWakeSwitch > 1))
                {
                    continue;
                }
                const s32 tx1 = *std::min_element(track.mXs.begin(), track.mXs.end()) - 15;
                const s32 tx2 = *std::max_element(track.mXs.begin(), track.mXs.end()) + 15;
                const s32 ty1 = *std::min_element(track.mYs.begin(), track.mYs.end()) - 25;
                const s32 ty2 = *std::max_element(track.mYs.begin(), track.mYs.end()) + 5;
                if (tx1 <= std::min(line.mX1, line.mX2) && tx2 >= std::max(line.mX1, line.mX2) && ty2 >= n.mY - 69 && ty1 <= n.mY)
                {
                    return true;
                }
            }
            return false;
        };
        edges.erase(std::remove_if(edges.begin() + static_cast<std::ptrdiff_t>(footEdges), edges.end(), [&](const NavEdge& e)
                                   { return (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && mNodes[e.mFrom].mRide && (underMines(mNodes[e.mFrom]) || underMines(mNodes[e.mTo])); }),
                    edges.end());
    }
    // Into a cell a switch clears, or out of one: not until it is cleared, as on foot (Build's mines). And a hop or a
    // jump through such a hazard on the way (some 60 over the floor it goes from, the beast's height): the same.
    // Scrabania's path 2, the jump over the gap at its bottom went through the still moving bomb at 2525,1594.
    for (std::size_t i = footEdges; i < edges.size(); i++)
    {
        NavEdge& e = edges[i];
        e.mClear = mNodes[e.mTo].mClear >= 0 ? mNodes[e.mTo].mClear : mNodes[e.mFrom].mClear;
        if (e.mClear >= 0 || (e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump))
        {
            continue;
        }
        const NavNode& a = mNodes[e.mFrom];
        const NavNode& b = mNodes[e.mTo];
        const s32 x1 = std::min(a.mX, b.mX);
        const s32 x2 = std::max(a.mX, b.mX);
        const s32 y1 = std::min(a.mY, b.mY) - 60;
        const s32 y2 = std::max(a.mY, b.mY);
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mKind == FeatureKind::eHazard && f.mSwitch > 0 && f.mX2 >= x1 && f.mX1 <= x2 && f.mY2 >= y1 && f.mY1 <= y2)
            {
                e.mClear = static_cast<s32>(&f - mInput.mFeatures.data());
                break;
            }
        }
    }
    // AO: on a screen where Sligs in the background shoot into the foreground (one with cover from them), a ridden way
    // under the round of a flying mine is not had until the mine has gone off (its switch, GameView). On the beast he can
    // neither duck nor stand and wait there for the mine to come round: stopped to time it he was shot, and ridden on the
    // mine met the beast. Scrabania's path 6, the mine of 3474..3628,1715..1752 over the floor of 3312..3687 under the
    // two Sligs at 1690, 8 deaths at 3412..3437 riding and the run stuck: "Chant to blow up the circling mine and the
    // Anti-Chant Droid ... hop in the well and join up with your Elum. Jump the gap and keep going right".
    if (!mInput.mIsAe)
    {
        for (const BombCycle::Track& track : mineTracks)
        {
            s32 mine = -1;
            for (std::size_t fi = 0; fi < mInput.mFeatures.size(); fi++)
            {
                const NavFeature& f = mInput.mFeatures[fi];
                mine = f.mKind == FeatureKind::eFlyingMine && f.mId == track.mId && f.mSwitch > 0 ? static_cast<s32>(fi) : mine;
            }
            if (mine < 0 || track.mHalf || track.mXs.size() < 2)
            {
                continue;
            }
            // (the beast's box is some 70 wide about him and 69 tall, the mine's some 20 about its place)
            const s32 tx1 = *std::min_element(track.mXs.begin(), track.mXs.end()) - 50;
            const s32 tx2 = *std::max_element(track.mXs.begin(), track.mXs.end()) + 50;
            const s32 ty1 = *std::min_element(track.mYs.begin(), track.mYs.end()) - 25;
            const s32 ty2 = *std::max_element(track.mYs.begin(), track.mYs.end()) + 5;
            const auto under = [&](const NavNode& n)
            {
                if (!n.mRide || n.mX < tx1 || n.mX > tx2 || ty2 < n.mY - 69 || ty1 > n.mY)
                {
                    return false;
                }
                const s32 cam = CameraOf(n.mX, n.mY - 5);
                for (const NavFeature& cover : mInput.mFeatures)
                {
                    if (cover.mKind == FeatureKind::eZCover && CameraOf((cover.mX1 + cover.mX2) / 2, (cover.mY1 + cover.mY2) / 2) == cam)
                    {
                        return true;
                    }
                }
                return false;
            };
            for (std::size_t i = footEdges; i < edges.size(); i++)
            {
                NavEdge& e = edges[i];
                if (e.mClear < 0 && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eFall) &&
                    (under(mNodes[e.mFrom]) || under(mNodes[e.mTo])))
                {
                    e.mClear = mine;
                }
            }
        }
    }
    // The ways out of the path that are walked into are ridden into as well
    const std::size_t exits = mExits.size();
    for (std::size_t i = 0; i < exits; i++)
    {
        const NavExit x = mExits[i];
        if (x.mNode >= 0 && mNodes[x.mNode].mTwin >= 0 && mInput.mFeatures[x.mFeature].mKind == FeatureKind::ePathExit)
        {
            mExits.push_back({mNodes[x.mNode].mTwin, x.mFeature});
        }
    }
    // (AO: on a background floor, at half size, the beast is only got off: a way into a path can put him there riding, and
    // nothing ridden goes on from there. Paramonia's path 9, "You appear on the next screen hidden in the shadows ... Tell
    // your Elum to wait then hop in the well": come in at 258,265 on the ledge of 245..323, off the nav graph, stuck.)
    if (!mInput.mIsAe)
    {
        for (std::size_t i = 0; i < footCount; i++)
        {
            const NavNode& n = mNodes[i];
            if (!n.mHalf || n.mTwin >= 0 || (n.mHazard && n.mClear < 0) || n.mTrapDoor >= 0 || n.mLiftStop >= 0)
            {
                continue;
            }
            NavNode r;
            r.mX = n.mX;
            r.mY = n.mY;
            r.mLine = n.mLine;
            r.mHalf = true;
            r.mRide = true;
            r.mTwin = static_cast<s32>(i);
            r.mHazard = n.mHazard;
            r.mClear = n.mClear;
            r.mHidden = n.mHidden;
            r.mHiddenStill = n.mHiddenStill;
            r.mZCover = n.mZCover;
            mNodes[i].mTwin = static_cast<s32>(mNodes.size());
            mNodes.push_back(r);
            AddEdge(edges, mNodes[i].mTwin, static_cast<s32>(i), EdgeKind::eDismount, kDismountCost, -1, false);
        }
    }
}

void NavGraph::Build(const NavInput& input)
{
    mInput = input;
    for (const std::array<s32, 2>& stop : mInput.mIsAe && mInput.mSaves ? mInput.mMoverStops : std::vector<std::array<s32, 2>>{})
    {
        mInput.mFeatures[static_cast<std::size_t>(stop[1])].mSwitch = mInput.mFeatures[static_cast<std::size_t>(stop[0])].mSwitch;
        mInput.mFeatures[static_cast<std::size_t>(stop[0])].mSwitch = 0;
    }
    mThrows.reset();
    mLearnt.clear();
    mBuiltTo.clear();
    mNodes.clear();
    mNodesByXFor = static_cast<std::size_t>(-1);
    mEdges.clear();
    mExits.clear();
    // A lift's platform is a floor wherever it stops
    const std::size_t realLines = mInput.mLines.size();
    std::vector<s32> stopOfLine;
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& f = mInput.mFeatures[i];
        if (f.mKind == FeatureKind::eLiftStop)
        {
            NavLine line;
            line.mX1 = f.mX1 + 4;
            line.mX2 = f.mX2 - 4;
            line.mY1 = f.mY1;
            line.mY2 = f.mY1;
            line.mType = f.mHalf ? kBgFloor : kFloor;
            mInput.mLines.push_back(line);
            stopOfLine.push_back(static_cast<s32>(i));
        }
        else if (f.mKind == FeatureKind::eTrapDoor)
        {
            NavLine line;
            line.mX1 = f.mX1;
            line.mX2 = f.mX2;
            line.mY1 = f.mY1;
            line.mY2 = f.mY1;
            line.mType = f.mHalf ? kBgFloor : kFloor;
            mInput.mLines.push_back(line);
            stopOfLine.push_back(static_cast<s32>(i));
        }
    }
    mLineFirst.assign(mInput.mLines.size(), 0);
    mLineCount.assign(mInput.mLines.size(), 0);

    // The cells of every floor
    for (std::size_t i = 0; i < mInput.mLines.size(); i++)
    {
        const NavLine& line = mInput.mLines[i];
        const bool half = line.mType == kBgFloor;
        mLineFirst[i] = static_cast<s32>(mNodes.size());
        if (!IsFloor(line, half))
        {
            continue;
        }
        const s32 lo = std::min(line.mX1, line.mX2) - kLineEndSlack;
        const s32 hi = std::max(line.mX1, line.mX2) + kLineEndSlack;
        for (s32 x = SnapUp(lo, half); x <= hi; x = SnapUp(x + 1, half))
        {
            if (!mInput.mIsAe && (Mod(x, kAoCamW) < (half ? kAoFirstCellXHalf : kAoFirstCellX) || Mod(x, kAoCamW) > (half ? kAoLastCellXHalf : kAoLastCellX)))
            {
                continue;
            }
            NavNode n;
            n.mX = x;
            n.mY = YOnLine(line, x);
            n.mLine = static_cast<s32>(i);
            n.mHalf = half;
            for (const NavFeature& f : mInput.mFeatures)
            {
                if (f.mKind == FeatureKind::eHazard && f.mHalf == half && x >= f.mX1 - 6 && x <= f.mX2 + 6 && n.mY >= f.mY1 - 10 && n.mY <= f.mY2 + 10)
                {
                    n.mHazard = true;
                    if (f.mSwitch > 0)
                    {
                        n.mClear = static_cast<s32>(&f - mInput.mFeatures.data());
                    }
                }
            }
            n.mLow = CeilingOver(x, n.mY, half);
            for (const NavFeature& f : mInput.mFeatures)
            {
                // (it kills what its rectangle touches with its middle no more than 3 from it: its width is not
                // in the path's data, half a cell either side covers what was measured)
                const s32 tall = half ? 30 : 60;
                // (one that comes down kills only who is within 3 of it)
                const s32 reach = f.mX2 - f.mX1 > f.mY2 - f.mY1 ? kSweepReach : 11;
                // (AE, saving them, the Brewery: one that goes along over his head with its bottom over the top of his box
                // stood, 53 up, doesn't touch him there at all. Measured, Zulag 7's Drill#11004 of 938..1050,639..663
                // over the floor of 720: stood at 1037,720, his box from 667, 320 frames unhurt, p6/m/stand2. Taken as
                // low, the lift's stop of 987,720 under it had no ride up, and #11000 was "can't be had from here".)
                if (f.mKind == FeatureKind::eSweep && mInput.mIsAe && mInput.mSaves && mInput.mZulag7 && f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mY2 < n.mY - (half ? 26 : 53))
                {
                    continue;
                }
                if (f.mKind == FeatureKind::eSweep && f.mHalf == half && x >= f.mX1 - reach && x <= f.mX2 + reach && n.mY - tall <= f.mY2 && n.mY >= f.mY1)
                {
                    // (measured: its box ends 6 above its rectangle's bottom, and Abe crouched is 34 high)
                    if (f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mY2 <= n.mY - tall / 2)
                    {
                        n.mSweepHigh = static_cast<s32>(&f - mInput.mFeatures.data());
                        n.mLow = true;
                    }
                    else
                    {
                        n.mSweep = static_cast<s32>(&f - mInput.mFeatures.data());
                    }
                }
            }
            for (const NavFeature& f : mInput.mFeatures)
            {
                // All of him has to be in it, and he is wider than he looks: with 12 either side he was shot in
                // the edge cells of the Mines' shadows
                if (f.mKind == FeatureKind::eInvisibleZone && x - (half ? 13 : 25) >= f.mX1 && x + (half ? 13 : 25) <= f.mX2 && n.mY >= f.mY1 + ZoneTall(mInput, true) && n.mY <= f.mY2 + 4)
                {
                    n.mHidden = true;
                }
                // (AO, saving them: a zone that begins 34..54 over the floor takes him crouched or rolling, 34 high.
                // The Stock Yards' path 1, the rock's zone of 3360..3440 is 48: stood in it he was shot from 50 px)
                else if (f.mKind == FeatureKind::eInvisibleZone && ZoneTall(mInput, true) > 40 && x - (half ? 13 : 25) >= f.mX1 && x + (half ? 13 : 25) <= f.mX2 && n.mY >= f.mY1 + 34 && n.mY <= f.mY2 + 4)
                {
                    n.mHiddenLow = true;
                }
                // (stood still he is narrower: measured in FeeCo's Executive Offices at 1612,1500, two pixels short
                // of the shadow of 1589..1662 by the rule above, not seen in 400 frames by the Slig that comes to
                // 1662 to face him each round)
                if (f.mKind == FeatureKind::eInvisibleZone && x - (half ? 7 : 13) >= f.mX1 && x + (half ? 7 : 13) <= f.mX2 && n.mY >= f.mY1 + ZoneTall(mInput, false) && n.mY <= f.mY2 + 4)
                {
                    n.mHiddenStill = true;
                }
            }
            // (standing still his box is 52 high: the rifle range's cutout at 1262,420 is a cover that begins
            // just 52 over its floor)
            // (AE, saving Mudokons: standing still his box is 14 to the side he faces away from and 13 to the other
            // (-14..13 facing left): a cell is only cover that has him in it either way. The Barracks' Block 1, path 10:
            // at 2187,460 in the cover of 2174..2259 he stood facing left with his box from 2173 and was shot down to a
            // third of his health over and over, waiting there to heal.)
            const s32 side = mInput.mIsAe && mInput.mSaves ? 14 : 13;
            n.mZCover = !half && ZCovered(x, n.mY, -side, side, 52);
            n.mZLow = !half && ZCovered(x, n.mY, -side, side, 34);
            const s32 madeBy = i >= realLines ? stopOfLine[i - realLines] : -1;
            const bool trap = madeBy >= 0 && mInput.mFeatures[madeBy].mKind == FeatureKind::eTrapDoor;
            n.mLiftStop = trap ? -1 : madeBy;
            n.mTrapDoor = trap ? madeBy : -1;
            // (one of trap doors that take turns for good: timed as a drill's cells are, TrapCycle)
            if (trap && mInput.mFeatures[madeBy].mCycles && n.mSweep < 0)
            {
                n.mSweep = madeBy;
            }
            mNodes.push_back(n);
        }
        mLineCount[i] = static_cast<s32>(mNodes.size()) - mLineFirst[i];
    }

    std::vector<NavEdge> edges;
    for (std::size_t i = 0; i < mNodes.size(); i++)
    {
        const NavNode& n = mNodes[i];
        const s32 from = static_cast<s32>(i);
        const s32 step = GridStep(n.mHalf);
        // (a cell with a mine in it is floor like any other once the mine is blown up: its edges are made, and
        // marked below as waiting for that)
        if (n.mHazard && n.mClear < 0)
        {
            continue;
        }

        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const bool left = dir < 0;
            const s32 nx = StepX(n.mX, dir, n.mHalf);
            // (AE, in a run that saves Mudokons: from under a low ceiling, a roll out from under it that comes up into a run
            // and a running jump at once, caught by the ledge of a floor 60 over him a cell on: "Roll while holding run and
            // jump and pull up to the next ledge at the right side", Necrum's path 2, Secret 11. Measured: crouched at
            // 1687,1780, the roll right with run held is up running at 1774, off at 1793 and on the ledge of 1800..1824,
            // stood at 1812,1720 some 35 frames on. GoToTask begins it as a roll, Prim::mRunUp.)
            if (mInput.mIsAe && mInput.mSaves && !n.mHalf && n.mLow && !n.mHazard)
            {
                s32 out = -1;
                s32 at = from;
                for (s32 k = 0; k < 4; k++)
                {
                    const s32 next = NodeAt(mNodes[at].mX + dir * step, n.mY, false, 4);
                    if (next < 0 || next == at || mNodes[next].mLine != n.mLine || mNodes[next].mHazard || WallBetween(mNodes[at].mX, mNodes[next].mX, n.mY, false, 20))
                    {
                        break;
                    }
                    at = next;
                    if (!mNodes[next].mLow)
                    {
                        out = next;
                        break;
                    }
                }
                for (const NavFeature& f : out >= 0 ? mInput.mFeatures : std::vector<NavFeature>())
                {
                    const s32 ledgeX = (f.mX1 + f.mX2) / 2;
                    const s32 off = (ledgeX - mNodes[out].mX) * dir;
                    if (f.mKind != FeatureKind::eHoist || f.mHalf || f.mDir != (left ? 0 : 1) || off < step / 2 || off > 2 * step || std::abs(f.mY2 - n.mY) > 10 || n.mY - f.mY1 < 50 || n.mY - f.mY1 > 70)
                    {
                        continue;
                    }
                    const s32 land = NodeAt(ledgeX, f.mY1, false, 6);
                    if (land >= 0 && !mNodes[land].mHazard && !mNodes[land].mLow && !WallBetween(mNodes[out].mX, ledgeX, n.mY, false, 20))
                    {
                        AddEdge(edges, from, land, EdgeKind::eRunJump, kRunJumpCost + 10, -1, left);
                        edges.back().mX = mNodes[out].mX;
                    }
                }
            }
            // A wall that stops short of the floor lets a roll through
            if (WallBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf, n.mHalf ? 10 : 20))
            {
                continue;
            }
            const bool standingWall = WallBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf, n.mHalf ? 25 : 50);

            s32 fy = 0;
            s32 nearLine = FloorNear(nx, n.mY, n.mHalf, step / 2 + 2, &fy);
            // (over a screen's edge where the floor goes on far off, as AO's cameras have: the game puts him on the first
            // floor down from 40 over him to 40 under, MapFollowMeAO's VCheckCollisionLineStillValid(40). Monsaic Lines'
            // path 1: off 5735,678 onto 6384,657, where the floor below at 757 was taken for where he would come down.)
            if (std::abs(nx - n.mX) > 3 * step)
            {
                nearLine = FloorBelow(nx, n.mY - 40, n.mHalf, &fy);
                if (nearLine >= 0 && fy > n.mY + 40)
                {
                    nearLine = -1;
                }
                // (AO: none there, the first floor in the height of the start controller of the camera he comes into,
                // VSetXSpawn's fallback. The Rupture Farms return's path 4: off 3687,774 he comes out on the floor of
                // 4336,733, 41 over him, on the way to path 8.)
                if (nearLine < 0 && !mInput.mIsAe)
                {
                    const s32 camLeft = FloorDiv(nx, kAoCamW) * kAoCamW;
                    const s32 camTop = FloorDiv(n.mY, kAoCamH) * kAoCamH;
                    for (const NavFeature& f : mInput.mFeatures)
                    {
                        if (f.mKind == FeatureKind::eStartController && f.mX1 >= camLeft && f.mX1 < camLeft + kAoCamW && f.mY1 >= camTop && f.mY1 < camTop + kAoCamH)
                        {
                            nearLine = FloorBelow(nx, f.mY1, n.mHalf, &fy);
                            if (nearLine >= 0 && fy > f.mY2)
                            {
                                nearLine = -1;
                            }
                            break;
                        }
                    }
                }
            }
            if (nearLine >= 0)
            {
                const s32 to = NodeOnLine(nearLine, nx);
                if (to >= 0 && std::abs(mNodes[to].mX - nx) <= step / 2 && (!mNodes[to].mHazard || mNodes[to].mClear >= 0))
                {
                    const bool roll = standingWall || n.mLow || mNodes[to].mLow;
                    AddEdge(edges, from, to, roll ? EdgeKind::eRoll : EdgeKind::eWalk, roll ? kRollCost : kWalkCost, BarrierBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf), left);
                    // Onto a lift's stop with the lift away at a stop below: walked off into the shaft he comes down
                    // on its platform, where that is no fall to die of. (Terminal 5: the lift at 1975..2051 waits
                    // at 720, and its top stop at 619 is how the walkthrough gets to "the lower pair of blind
                    // Mudokons": off the floor at 620.)
                    // (or off another lift's platform: the final Zulag's lift of 2075..2151, from which the walkthrough
                    // goes on down "the last lift on the right", waiting at 1240 under its stop at 1120)
                    if (mNodes[to].mLiftStop >= 0 && n.mLiftStop != mNodes[to].mLiftStop && (n.mLiftStop < 0 || std::abs(mInput.mFeatures[n.mLiftStop].mX1 - mInput.mFeatures[mNodes[to].mLiftStop].mX1) > 2) && !roll)
                    {
                        s32 under = -1;
                        for (std::size_t k = 0; k < mNodes.size(); k++)
                        {
                            const NavNode& other = mNodes[k];
                            if (other.mLiftStop >= 0 && other.mLiftStop != mNodes[to].mLiftStop && other.mX == mNodes[to].mX && other.mHalf == n.mHalf && other.mY > mNodes[to].mY &&
                                SameShaft(mInput.mFeatures[other.mLiftStop], mInput.mFeatures[mNodes[to].mLiftStop]) && (under < 0 || other.mY < mNodes[under].mY))
                            {
                                under = static_cast<s32>(k);
                            }
                        }
                        if (under >= 0 && (mNodes[under].mY - n.mY) * (n.mHalf ? 2 : 1) < kDeadlyFall)
                        {
                            AddEdge(edges, from, under, EdgeKind::eFall, 20 + (mNodes[under].mY - n.mY) / 4, -1, left);
                            edges.back().mShaft = mNodes[to].mLiftStop;
                        }
                        // (or it is the lift's lowest stop, with a floor under the shaft: down to that, the lift
                        // away up. Terminal 5: "pull the lever twice to make the lift go back up", then "fall to
                        // the bottom level", the floor at 1240 under the lift that waits at 1160.)
                        s32 by = 0;
                        s32 drop = 0;
                        const s32 belowLine = under < 0 ? FloorBelow(nx, mNodes[to].mY + 13, n.mHalf, &by, &drop) : -1;
                        const s32 down = belowLine >= 0 ? NodeOnLine(belowLine, nx) : -1;
                        if (down >= 0 && std::abs(mNodes[down].mX - nx) <= step / 2 && (by - n.mY) * (n.mHalf ? 2 : 1) < kDeadlyFall && !mNodes[down].mHazard)
                        {
                            AddEdge(edges, from, down, EdgeKind::eFall, 20 + (by - n.mY) / 4, -1, left);
                            edges.back().mShaft = mNodes[to].mLiftStop;
                        }
                    }
                }
            }
            else if (!(standingWall && !n.mLow && HoistTopAt(n)))
            {
                // (under a block that leaves room to roll, from a cell he can stand in: crouched there first. Not
                // from the top of a hoist: down there is the way down the hoist.)
                const bool crouched = standingWall && !n.mLow;
                // (from under a low ceiling it is rolled off)
                // Off the end of the floor
                s32 height = 0;
                const s32 belowLine = FloorBelow(nx, n.mY + 1, n.mHalf, &fy, &height);
                bool deadly = belowLine < 0;
                // Rolled off with a ledge to catch out and below, facing the way he goes: he ends hung from it (the
                // walkthrough of the Mudomo vault's path 3: "roll under the rocks at the edge of the screen, then
                // let yourself fall out the other side to land hanging beside the exit", off 1912,980 to the
                // ledge at 2000,1200). A hoist that faces the way he goes catches him the same (the Mudomo trial,
                // off 1687,460 into the hoist at 1765..1800 by the ledge at 620).
                if (n.mLow || crouched)
                {
                    const s32 scale = n.mHalf ? 2 : 1;
                    for (const NavFeature& f : mInput.mFeatures)
                    {
                        if ((f.mKind != FeatureKind::eEdge && f.mKind != FeatureKind::eHoist) || f.mHalf != n.mHalf || !(f.mDir == 2 || (f.mDir == 0) == (dir < 0)))
                        {
                            continue;
                        }
                        const s32 drop = f.mY1 - n.mY;
                        // (a long fall, 300..420: the roll's speed (6.2 px a frame) carries him on in the air for the whole fall, 1.3 px
                        // a frame of gravity: the hoist he is to catch is where that puts him, not anywhere in the first cells. The
                        // Scrabanian Temple's path 6, off the stub at 583,319 to the hoist at 429..453,693: 374 down in 24 frames, 143
                        // out, caught hung at 440 with up held and pulled up; walked off, and rolled off, both measured)
                        const s32 heightSeen = drop * scale;
                        const bool longFall = heightSeen > 300 && heightSeen <= 420;
                        const s32 drift = longFall ? static_cast<s32>(6.2 * std::floor(std::sqrt(2.0 * heightSeen / 1.3))) / scale : 0;
                        const s32 lo = longFall ? std::min(nx + dir * (drift - 2 * step), nx + dir * (drift + step)) : std::min(nx + dir * step, nx + dir * 4 * step) - step / 2;
                        const s32 hi = longFall ? std::max(nx + dir * (drift - 2 * step), nx + dir * (drift + step)) : std::max(nx + dir * step, nx + dir * 4 * step) + step / 2;
                        // (or at his own height a cell or two out, over a gap, from a low place where a roll is all there
                        // is: Zulag 1's tunnel at 1900..1975, off its end at 1950 to the ledge at 2000, "roll and hang
                        // from the lower ledges to avoid the patrolling Slig")
                        const s32 nearX = dir > 0 ? f.mX1 : f.mX2;
                        const bool level = n.mLow && f.mKind == FeatureKind::eEdge && std::abs(drop) <= 12 && (nearX - n.mX) * dir >= step / 2 && (nearX - n.mX) * dir <= 3 * step;
                        if (!level && (drop * scale < 60 || drop * scale > 420 || f.mX2 < lo || f.mX1 > hi || (belowLine >= 0 && fy <= f.mY1 + 10)))
                        {
                            continue;
                        }
                        s32 ly = 0;
                        const s32 lx = (f.mX1 + f.mX2) / 2 + dir * step / 2;
                        const s32 ledgeLine = FloorNear(lx, f.mY1, n.mHalf, 12, &ly);
                        const s32 ledge = ledgeLine >= 0 ? NodeOnLine(ledgeLine, lx) : -1;
                        if (ledge >= 0 && std::abs(mNodes[ledge].mX - lx) <= step && !mNodes[ledge].mHazard)
                        {
                            AddEdge(edges, from, ledge, EdgeKind::eFall, 50 + drop / 4, -1, left);
                            edges.back().mCrouched = crouched;
                            edges.back().mHung = true;
                        }
                    }
                }
                // (rolled off over a gap he clears it, where a floor two cells further out is under him: measured
                // in the Mudanchee trial, off 587,360 to the right over the pit and down onto 662,460; and in the
                // Mudomo vaults' path 10, off 2037,600 to the left and 40 down onto 1962,640)
                if (belowLine < 0 && (n.mLow || crouched))
                {
                    s32 farY = 0;
                    s32 farHeight = 0;
                    const s32 farX = nx + dir * 2 * step;
                    const s32 farLine = FloorBelow(farX, n.mY + 1, n.mHalf, &farY, &farHeight);
                    const s32 out = farLine >= 0 ? NodeOnLine(farLine, farX) : -1;
                    if (out >= 0 && farHeight * (n.mHalf ? 2 : 1) >= 30 && farHeight * (n.mHalf ? 2 : 1) < 200 && std::abs(mNodes[out].mX - farX) <= step / 2 && !mNodes[out].mHazard &&
                        // (a wall that comes down to 20 over the floor is rolled under: measured there too)
                        !WallBetween(n.mX, farX, n.mY, n.mHalf, n.mHalf ? 9 : 19))
                    {
                        AddEdge(edges, from, out, EdgeKind::eFall, 20 + farHeight / 4 + (crouched ? 10 : 0), -1, left);
                        edges.back().mCrouched = crouched;
                    }
                }
                // (AE, saving them all: rolled off from crouched, a floor a little lower a cell out over a narrow gap, which a
                // walk off misses. Measured in the Mudomo vault's path 12, the way back from its Secret 17: walked off 637,1220
                // to the left he fell past the end of the floor at 1240 to his death at 1500; rolled off, he came down on it
                // at 587. The walkthrough: "Roll back out at the lower left".)
                if (mInput.mIsAe && mInput.mSaves && !n.mLow && !crouched)
                {
                    s32 nearY = 0;
                    s32 nearHeight = 0;
                    const s32 nearX = nx + dir * step;
                    const s32 nearLine = FloorBelow(nearX, n.mY + 1, n.mHalf, &nearY, &nearHeight);
                    const s32 out = nearLine >= 0 && nearLine != belowLine ? NodeOnLine(nearLine, nearX) : -1;
                    const s32 scale = n.mHalf ? 2 : 1;
                    if (out >= 0 && nearHeight * scale >= 5 && nearHeight * scale <= 60 && std::abs(mNodes[out].mX - nearX) <= step / 2 && !mNodes[out].mHazard &&
                        (belowLine < 0 || (fy - n.mY) * scale >= kDeadlyFall) && !WallBetween(n.mX, nearX, n.mY, n.mHalf, n.mHalf ? 9 : 19))
                    {
                        AddEdge(edges, from, out, EdgeKind::eFall, 30 + nearHeight / 4, -1, left);
                        edges.back().mCrouched = true;
                    }
                }
                // A well on the floor he comes down on swallows him as he lands in it, however far he fell
                // (rolled off he drifts a few cells on the way down)
                bool intoWell = false;
                // And one he falls through in the air does, floor or no floor
                const s32 airWell = WellInFall(nx, n.mY, belowLine >= 0 ? fy : n.mY + 2000, n.mHalf);
                if (airWell >= 0)
                {
                    AddWellEdges(edges, from, airWell, EdgeKind::eFall, 60 + kWellCost, -1, left);
                    intoWell = true;
                }
                for (const NavFeature& f : mInput.mFeatures)
                {
                    if (deadly || intoWell || f.mKind != FeatureKind::eWellLocal || f.mHalf != n.mHalf || f.mY2 < n.mY + 40 || std::abs(f.mY2 - fy) > 10)
                    {
                        continue;
                    }
                    // (walked off a short drop he comes straight down: measured on the Mines' path 4, off 1712,460 to
                    // the left, 260 down, where he landed three cells short of the well and died of the fall. Down
                    // the 780 of path 6's shaft he did drift into the well.)
                    const s32 wx = (f.mX1 + f.mX2) / 2;
                    const s32 drift = n.mLow || height * (n.mHalf ? 2 : 1) >= 500 ? 3 * step : 0;
                    const s32 lo = std::min(nx, nx + dir * drift) - step / 2;
                    const s32 hi = std::max(nx, nx + dir * drift) + step / 2;
                    if (wx >= lo && wx <= hi)
                    {
                        AddEdge(edges, from, WellLanding(f), EdgeKind::eFall, 20 + height / 4 + kWellCost, -1, left);
                        intoWell = true;
                    }
                }
                if (intoWell)
                {
                    deadly = true;
                }
                if (!deadly)
                {
                    for (const NavFeature& f : mInput.mFeatures)
                    {
                        if (f.mKind == FeatureKind::eDeathDrop && nx >= f.mX1 - step && nx <= f.mX2 + step && f.mY1 <= fy && f.mY2 >= n.mY)
                        {
                            deadly = true;
                        }
                    }
                    // (at half scale a fall of exactly 90 kills: measured in Bonewerkz' path 3, off 1649,59 to the floor
                    // at 149. The height above is from a pixel under his floor and let it through as 89. At full
                    // scale one of exactly 180 is lived through, measured too: Necrum's path 3, off 1187,980 to
                    // 1160, which the way through that path has always taken. So only the half-scale one is put
                    // right here.)
                    // (less the game's own allowance for a long one: Monsaic Lines' path 5, "jump off the ledge to the
                    // right", 417 down)
                    // (the game counts what he falls in the world, the skip between screens and all, and forgives 240
                    // of it once: the Scrabanian Temple's path 7, off 4436,213 to the floor at 795 a screen down, 342
                    // seen, 582 in the world, dead)
                    s32 counted = n.mHalf || !mInput.mIsAe ? fy - n.mY : height;
                    if (mInput.mFallForgive > 0 && counted > mInput.mFallForgive)
                    {
                        counted -= mInput.mFallForgive;
                    }
                    if ((n.mHalf ? counted >= kDeadlyFall / 2 : counted >= kDeadlyFall) && !FeatureAt(FeatureKind::eSoftLanding, nx, fy - 5, n.mHalf) && !FeatureAt(FeatureKind::eSoftLanding, nx, fy, n.mHalf))
                    {
                        deadly = true;
                    }
                    if (!deadly)
                    {
                        s32 to = NodeOnLine(belowLine, nx);
                        // (rolled off he keeps the roll's speed and comes down further out: measured in the
                        // Mudanchee trial, off 862,360 to the right and 100 down, landing at 937 and not 887)
                        if ((n.mLow || crouched) && height * (n.mHalf ? 2 : 1) >= 80 && height * (n.mHalf ? 2 : 1) < 200)
                        {
                            const s32 out = NodeOnLine(belowLine, nx + dir * 2 * step);
                            if (out >= 0 && std::abs(mNodes[out].mX - (nx + dir * 2 * step)) <= step / 2 && !WallBetween(nx, nx + dir * 2 * step, fy, n.mHalf, n.mHalf ? 10 : 20))
                            {
                                to = out;
                            }
                        }
                        // AO: walked off he keeps the walk's 2.77 a frame all the way down, so a long fall lands
                        // him well out: 20 down a frame after the first five's 45, and some five frames more for
                        // each screen change. Measured
                        // in Rupture Farms' path 20: off 340,314 to the right he was at 409 by the floor at 715,
                        // which ends at 379, and went on down the lift's shaft. No floor there, no way down.
                        // (and any that goes down a screen, short as its height is with the skip left out: Scrabania's
                        // path 1, off 3487,317 to the right past the end of the floor at 697 that ends at 3525, and
                        // on down onto the mine at 3551,796)
                        // (and short ones too: he drifts on as he falls whatever the height. Scrabania's path 1, off the end of
                        // the floor at 697 at 3525, 99 down onto the mine at 3551,796.)
                        const s32 rows = FloorDiv(fy, kAoCamH) - FloorDiv(n.mY, kAoCamH);
                        if (!mInput.mIsAe)
                        {
                            // (the height is what he falls: what is skipped between screens is not in it)
                            const s32 frames = 5 + std::max(0, height - 45) / 20 + 5 * rows;
                            const s32 outX = nx + dir * (frames * 277 / 100);
                            // (on whatever floor is there at that height, and none past its end: Scrabania's path 2, off
                            // 2388,700 to the right, 98 down to the lift at 798 whose platform ends at 2425, he came down
                            // at 2430 and on down the shaft)
                            s32 landY = 0;
                            const s32 landLine = FloorNear(outX, fy, n.mHalf, 4, &landY);
                            to = landLine >= 0 ? NodeOnLine(landLine, outX) : -1;
                            if (to >= 0 && std::abs(mNodes[to].mX - outX) > step)
                            {
                                to = -1;
                            }
                            // (and a floor that starts just past the end of his, at about his height, he comes down on
                            // as he drifts out over it, before he is down to the floor under: Scrabania's path 9, off
                            // the end of the floor at 2445 to the right onto the ledge from 2457 at the same 257, and
                            // not the floor at 305 under it. The first five frames take him 45 down.)
                            for (s32 t = 1; t <= 5; t++)
                            {
                                const s32 tx = nx + dir * (t * 277 / 100);
                                s32 ty = 0;
                                const s32 line = FloorBelow(tx, n.mY - 2, n.mHalf, &ty);
                                if (line >= 0 && line != belowLine && ty < fy && ty <= n.mY + 45 * t * t / 25 / (n.mHalf ? 2 : 1))
                                {
                                    to = NodeOnLine(line, tx);
                                    if (to >= 0 && std::abs(mNodes[to].mX - tx) > step)
                                    {
                                        to = -1;
                                    }
                                    break;
                                }
                            }
                        }
                        if (to >= 0 && (!mNodes[to].mHazard || mNodes[to].mClear >= 0))
                        {
                            AddEdge(edges, from, to, EdgeKind::eFall, 20 + height / 4 + (crouched ? 10 : 0), -1, left);
                            edges.back().mCrouched = crouched;
                        }
                    }
                }
            }

            if (n.mLow)
            {
                continue;
            }
            const std::size_t runJumpsFrom = edges.size();
            AddRunJumps(edges, from, dir);
            AddRunJumps(edges, from, dir, true);
            // (AE, saving them, Zulag 2: the run left from the lever over the mines of 2100..2149 and 1975..2024 at a run, no
            // stand on that row: a running jump off at 2162, the cell past the mine of 2125, down at 2062 between the two rows,
            // and from the run he lands in the next off at 2037 and down at 1937 (a running jump is begun at the cell he is on
            // when the run takes the hop, and is in the air four cells, NavGraph::AddRunJumps). The only way over was the hop
            // from a stand at 2162, and the flying Sligs' grenades set the mine of 2125 off by him every time.)
            if (mInput.mIsAe && mInput.mSaves && mInput.mZulag2 && dir < 0 && !n.mHalf && std::abs(n.mY - 1240) <= 5)
            {
                for (const auto& j : kZulag2Jumps)
                {
                    const s32 to = NodeOnLine(n.mLine, j[2]);
                    if (std::abs(n.mX - j[0]) <= 2 && to >= 0 && std::abs(mNodes[to].mX - j[2]) <= 2 && !mNodes[to].mHazard && !n.mHazard)
                    {
                        AddEdge(edges, from, to, EdgeKind::eRunJump, kRunJumpCost, -1, true);
                        edges.back().mX = j[1];
                    }
                }
            }
            // (AE, in a run that saves Mudokons: the same running jumps from a cell on into the run-up, where that cell is in
            // a cover from the Sligs in the background: he waits there, hidden, and runs from there. Measured in Necrum's path
            // 2, Secret 11, "run one step and jump across the gap": from a stand at 1262,1780 in the tall pipe's cover, run
            // held four frames then hop, he is off at 1312 and down at 1412, as from 1237, which is in the open.)
            if (mInput.mIsAe && mInput.mSaves && !n.mHalf)
            {
                const s32 nearX = n.mX + dir * GridStep(n.mHalf);
                const s32 near = NodeOnLine(n.mLine, nearX);
                const std::size_t added = edges.size();
                for (std::size_t k = runJumpsFrom; near >= 0 && std::abs(mNodes[near].mX - nearX) <= GridStep(n.mHalf) / 2 && mNodes[near].mZCover && !mNodes[near].mHazard && k < added; k++)
                {
                    const NavEdge e = edges[k];
                    if (e.mKind == EdgeKind::eRunJump && e.mFrom == from && e.mFeature < 0 && e.mWell < 0 && e.mCost < 400 && e.mTo != near && (e.mX - nearX) * dir >= GridStep(n.mHalf))
                    {
                        edges.push_back(e);
                        edges.back().mFrom = near;
                        edges.back().mCost = e.mCost + 1;
                    }
                }
            }
            AddWellRunJump(edges, from, dir);
            AddLedgeCatches(edges, from, dir);

            // A hop over a gap to a ledge on its far side, two to four cells off: he catches it as he passes or
            // drops. The game looks for a ledge from his feet to 75 over them, so one that much higher is caught
            // too (Necrum's path 2, from 487,960 up to 437,880).
            bool caught = false;
            {
                s32 x = n.mX;
                // (from a lift's platform too: he is only ever on it where the lift is. The Barracks' path 5, off the
                // lift at 1362,960 to the ledge at 1437,900: the walkthrough's "hop right and hoist up".)
                bool gap = true;
                // (a lift's shaft is one while the lift is away)
                s32 shaft = -1;
                // (no floor under him so far. A ledge well over his own floor is caught with floor under him
                // too, two or three cells off: Feeco's path 3, from 787,1500 by the wall up to 837,1420, where
                // from the end of the floor, one cell off, he goes by under it.)
                bool bare = true;
                // (AE, saving them, the Barracks: a ledge a step up, 30..60 over his floor, just past its end, two cells off:
                // caught. The Barracks' path 5, the guide's "hop from the middle inactive UXB to get to the top": from
                // 3512,1420 to the ledge of 3550..3574,1380, 40 up where his floor ends at 3550, he hangs from it (tried
                // in the game; from 3537, one cell off, he goes by under it). Without it the top was only the running jump
                // from 3362, which fell short onto the middle floor, and #8000 was not saved.)
                const bool lowStep = mInput.mIsAe && mInput.mSaves && FloorNear(n.mX + dir * 2 * step, n.mY, n.mHalf, 12, nullptr) < 0 &&
                                     FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, nullptr) >= 0;
                for (s32 k = 1; k <= 4 && gap && !caught; k++)
                {
                    gap = !WallBetween(x, x + dir * step, n.mY, n.mHalf);
                    x = StepX(x, dir, n.mHalf);
                    for (std::size_t i = 0; gap && k >= 2 && !caught && i < mInput.mFeatures.size(); i++)
                    {
                        const NavFeature& f = mInput.mFeatures[i];
                        const s32 rise = (n.mY - f.mY1) * (n.mHalf ? 2 : 1);
                        if (f.mKind == FeatureKind::eEdge && f.mA && (f.mAnyScale || f.mHalf == n.mHalf) && (f.mDir == 2 || (f.mDir == 0) == left) && x >= f.mX1 - 2 && x <= f.mX2 + 2 && rise <= 85 && rise >= -40 && (bare || (rise >= kHighLedge && k <= 3) || (lowStep && k == 2 && rise >= 30)))
                        {
                            // (by where he has begun to drop, the ledge is out of reach by as much as he has
                            // dropped: three cells out he is still level, by 88 he is 51 down. The Barracks'
                            // path 5: from 3637,1500 at the ledge that ends at 3549, 80 up, he fell past it.)
                            const s32 out = (dir > 0 ? f.mX1 - n.mX : n.mX - f.mX2) * (n.mHalf ? 2 : 1);
                            const s32 dropped = out <= 76 ? 0 : (out <= 80 ? 6 : (out <= 82 ? 17 : (out <= 83 ? 33 : (out <= 88 ? 51 : 70))));
                            if (rise + dropped > 85)
                            {
                                continue;
                            }
                            // (nor is one caught that he has dropped below by the time he is at it, where its
                            // floor has a wall for a face: he comes up against the wall under it and goes on down.
                            // Bonewerkz' path 3, from 1972,379 at the ledge of the floor at 380 that ends at 1927,
                            // across the left lift's shaft: 16 down by 1931, and down the shaft.)
                            const s32 feet = n.mY + dropped / (n.mHalf ? 2 : 1);
                            const s32 face = dir > 0 ? f.mX1 : f.mX2;
                            if (dropped > 0 && feet > f.mY1 + 4 && WallBetween(face - dir * step / 2, face + dir * step / 2, feet, n.mHalf, 1))
                            {
                                continue;
                            }
                            const s32 to = NodeAt(x, f.mY1, n.mHalf, 12);
                            if (to >= 0)
                            {
                                AddEdge(edges, from, to, EdgeKind::eHop, kHopCost + 40, static_cast<s32>(i), left);
                                edges.back().mShaft = shaft;
                            }
                            caught = true;
                        }
                    }
                    s32 gy = 0;
                    const s32 under = FloorNear(x, n.mY, n.mHalf, 12, &gy);
                    const s32 at = under >= 0 ? NodeOnLine(under, x) : -1;
                    if (k < 4 && at >= 0 && mNodes[at].mLiftStop >= 0)
                    {
                        shaft = mNodes[at].mLiftStop;
                    }
                    else
                    {
                        bare = bare && under < 0;
                    }
                }
            }

            // A hop off the end of the floor, down to a floor that is lower: he goes three cells out level, then
            // drops, drifting on about a cell. Measured in Necrum's path 2 (from 662,880 to 562,960, from 312,880
            // to 212,980 and from 212,340 to 312,460): where he is each frame from when he starts to drop.
            // (off a lift's platform only onto a soft landing, below: the game lets him live through any fall onto one
            // (AO Abe::Motion_3_Fall, a SoftLanding TLV where he lands). Rupture Farms' path 20, Secret Area F: "do a
            // standing jump off the right edge of the elevator. You should land where the Slig used to be", off the lift's
            // top at 515,212 onto the floor of 553..746 at 715, 500 down.)
            const bool offLift = n.mLiftStop >= 0;
            if (!caught)
            {
                // (the last two rows: further down, and only into a well. Measured in the Barracks' war room, off the
                // tunnel's end at 1937,840 into the well at 2037,981: 99 out at 110 down, 101 out at 130.)
                // (and a last row for a fall the game lets him live through however long, mFallForgive: the drift has
                // stopped by then)
                const auto& kDrop = kHopDrop;
                static const std::size_t kDropFloor = 9;
                const std::size_t rows = sizeof(kDrop) / sizeof(kDrop[0]) - (mInput.mFallForgive > 0 ? 0 : 1);
                const s32 scale = n.mHalf ? 2 : 1;
                bool clear = !WallBetween(n.mX, n.mX + dir * step * 4, n.mY, n.mHalf, mInput.mHopHighWallRay ? 50 / scale : 0);
                // (AE, saving them: over a scrap of floor at his own height across the gap, that ends before he starts to drop:
                // he goes over it level and on down. Measured in the Barracks' path 5, the guide's Secret 19 ("jump into the
                // well"): off 3137,2180 over the floor of 3175..3200 down at 3237,2300, by the well at 3312. Without it the
                // Mudokons' floor was "a floor he can't get to", and the way back was the hops by the flying mines, 15 deaths.)
                const bool overScrap = mInput.mIsAe && mInput.mSaves && FloorNear(n.mX + dir * step, n.mY, n.mHalf, 12, nullptr) < 0;
                bool flewOver = false;
                for (s32 k = 1; k <= 3 && clear; k++)
                {
                    s32 gy = 0;
                    const s32 line = FloorNear(n.mX + dir * k * step, n.mY, n.mHalf, 12, &gy);
                    const NavLine* scrap = line >= 0 ? &mInput.mLines[line] : nullptr;
                    clear = line < 0 || (overScrap && k >= 2 && (dir > 0 ? std::max(scrap->mX1, scrap->mX2) < n.mX + kDrop[0][0] / scale : std::min(scrap->mX1, scrap->mX2) > n.mX - kDrop[0][0] / scale));
                    flewOver = flewOver || line >= 0;
                }
                // A ledge at his own height four cells off is what he comes down on instead (Necrum's path 6, from
                // ledge to ledge at 1187 and 1287: there is a hoist at its end, no edge marker)
                if (clear)
                {
                    s32 gy = 0;
                    const s32 level = FloorNear(n.mX + dir * 4 * step, n.mY, n.mHalf, 12, &gy);
                    const s32 to = level >= 0 ? NodeOnLine(level, n.mX + dir * 4 * step) : -1;
                    if (to >= 0 && std::abs(mNodes[to].mX - (n.mX + dir * 4 * step)) <= step / 2)
                    {
                        // (he falls short of it and catches that hoist as he drops. Without one he goes on down:
                        // the Mines' path 4, from 2062,1400 at 2162,1400, was a death)
                        s32 hoistIdx = -1;
                        const NavFeature* hoist = FeatureAt(FeatureKind::eHoist, mNodes[to].mX, mNodes[to].mY + 16, n.mHalf, &hoistIdx);
                        if (!mNodes[to].mHazard && !mNodes[to].mLow && hoist && (hoist->mDir == 2 || (hoist->mDir == 0) == left))
                        {
                            AddEdge(edges, from, to, EdgeKind::eHop, kHopCost + 10, -1, left);
                        }
                        clear = false;
                    }
                }
                bool met = false;
                for (std::size_t k = 1; clear && k < rows; k++)
                {
                    s32 x = n.mX + dir * kDrop[k][0] / scale;
                    s32 gy = 0;
                    const s32 line = FloorBelow(x, n.mY + kDrop[k - 1][1] / scale + 1, n.mHalf, &gy);
                    if (line >= 0 && gy <= n.mY + kDrop[k][1] / scale)
                    {
                        met = true;
                        // (how far out he is when he gets to that floor: between the two frames it is met in. The
                        // Barracks' rifle range, from 1437,380 down to the floor that ends at 1362,420: he came
                        // down in its last cell, 1350 and not the 1349 of the frame after)
                        const s32 fell = (gy - n.mY) * scale - kDrop[k - 1][1];
                        x = n.mX + dir * (kDrop[k - 1][0] + (kDrop[k][0] - kDrop[k - 1][0]) * fell / (kDrop[k][1] - kDrop[k - 1][1])) / scale;
                        // (he ends in the middle of the cell he comes down in; or in the well that is there, which
                        // takes him: the Mudanchee vault's path 5, off the platform at 312,620 into the well at 212)
                        s32 to = NodeAt(x, gy, n.mHalf, 4);
                        const s32 well = WellInFall(x, n.mY, gy + 30 / scale, n.mHalf);
                        // (onto a floor that far down too, on the background in AE: a fall kills from 180 at
                        // full size, 90 on the background (Abe.cpp, Motion_3_Fall). The brewery's fourth Zulag,
                        // "hop over to their area": off 2102,309 to the floor at 380, the only way on.)
                        // (or one that long that the game lets him live through: Monsaic Lines' path 5, "jump off the
                        // ledge to the right", 417 down from 440,299 to the floor at 716)
                        const s32 down = gy - n.mY;
                        const bool lived = mInput.mFallForgive > 0 && down > mInput.mFallForgive && (down - mInput.mFallForgive) * scale < kDeadlyFall;
                        // (AO: nor where the drop is short of the fall that kills, 180 (Abe.cpp, the land after Motion_3_Fall):
                        // Paramonia's path 5, the hop off the top of the tower at 8757,671 left over the lift's shaft, measured:
                        // down at 8657,815 on the floor of the Slig of 816, 145 down, and on his feet. The only way down from
                        // there with the lift away, as the walkthrough's "make your way back down the tower".)
                        const bool shortAo = !mInput.mIsAe && down * scale < kDeadlyFall - 20;
                        const bool soft = FeatureAt(FeatureKind::eSoftLanding, x, gy, n.mHalf) != nullptr;
                        if ((k >= kDropFloor && well < 0 && !lived && !shortAo && !soft && !(mInput.mIsAe && n.mHalf && (gy - n.mY) * scale < 170)) || (offLift && !soft))
                        {
                            break;
                        }
                        // (one that a switch turns: where it leads either way. The Mudomo trial's last, hopped
                        // into off the lock's ledge once the lock has turned it to throw him back over the gate.)
                        if (well >= 0 && mInput.mFeatures[well].mSwitch > 1 && gy - n.mY >= 20 / scale)
                        {
                            AddWellEdges(edges, from, well, EdgeKind::eHop, kHopCost + 10, -1, left);
                            break;
                        }
                        if (well >= 0)
                        {
                            to = WellOut(well, mInput.mFeatures[well].mSwitch == 1 ? 1 : 0, 1);
                        }
                        // (nor onto the last pixels of a floor that ends there: he is a pixel or two further out
                        // than this and goes down past it. Bonewerkz' path 3, off 2503,61 at the floor at 99 that
                        // ends at 2549: at 2548 as he came to it, past its end, and 99 down to his death.)
                        s32 past = 0;
                        if (well < 0 && FloorNear(x + dir * 8 / scale, gy, n.mHalf, 4, &past) < 0)
                        {
                            break;
                        }
                        // (not through where a drill goes: the Mines' path 4, off 2537,1400, was two deaths)
                        bool drill = false;
                        for (const NavFeature& f : mInput.mFeatures)
                        {
                            // (one that goes along over the floor he hops off, and no lower, is that floor's: its
                            // cells are the drill's and are timed as such, and off its end he is clear of it. The
                            // Executive Office of Bonewerkz: off the platform at 1762,100 over the Slig under it,
                            // "jump over him and keep going", with the drill of 1549..1825 at 57..81.)
                            const bool overFloor = f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mY2 < n.mY && f.mX2 <= std::max(n.mX, x) - step;
                            // (AO: nor one whose top is under his feet all the way over it: a meat saw comes down from its motor,
                            // never up past where it rests. Rupture Farms' path 15, Secret A: "stand on the left of the platform you
                            // land on and jump left", off 1489,693 over the saw of 1453..1477 that rests at 734 under it, down at 1389,798,
                            // measured.)
                            // (and AO, not one off his way, he half a cell wide: the saw of 1353..1377 by where he comes down at 1389)
                            const bool overIt = !mInput.mIsAe && HopClearsSweep(n.mX, n.mY, dir, f, scale);
                            const bool offWay = !mInput.mIsAe && (f.mX2 <= std::min(n.mX, x) - 13 / scale || f.mX1 >= std::max(n.mX, x) + 13 / scale);
                            drill = drill || (!overFloor && !overIt && !offWay && f.mKind == FeatureKind::eSweep && f.mX2 >= std::min(n.mX, x) - step && f.mX1 <= std::max(n.mX, x) + step && f.mY2 >= n.mY - 70 / scale && f.mY1 <= gy);
                        }
                        // (onto where a mine is only once it is gone: the edge is given that below. Only where
                        // a Brew is to be had, and mines go a cluster at a time: with rocks, one mine each, such a
                        // hop sent the plan in the Mines' path 4 after mines in an order that left it stuck.)
                        if (to >= 0 && to != from && gy - n.mY >= 20 / scale && (!mNodes[to].mHazard || (mInput.mBrew && mNodes[to].mClear >= 0)) && !mNodes[to].mLow && !drill)
                        {
                            // (the far ones onto a floor are dear, kFarHop: a way taken where there is no other, and
                            // never down onto a floor a Slig walks, Bot::EdgeCostFn. They were new ways down to the
                            // Sligs in the background of FeeCo's Executive Offices, and the run from Bonewerkz got
                            // stuck there.)
                            AddEdge(edges, from, to, EdgeKind::eHop, kHopCost + 10 + (k >= kDropFloor && well < 0 ? kFarHop : 0), -1, left);
                            // (the well he falls into, if it is one)
                            edges.back().mWell = well;
                            edges.back().mOverScrap = flewOver;
                            // (and a running jump off the same end, where the floor behind is a run-up: further
                            // out, and down at a run's pace with no crouch first. Measured in Bonewerkz' Executive
                            // Office, `rd.txt`, off 1762,100 to the floor at 200: level for 102, down at 1887, 125
                            // out, 20 frames from where he left the floor; 10 more on his feet. "Jump over him
                            // and keep going": the Slig that stands at 1787. Dear, kRunDownCost: it is the way only
                            // at a run from Slogs, Bot::EdgeCostFn. At a jump's own cost it was taken wherever it
                            // was the shorter, and the Mudomo trial died of it fifteen times.)
                            if (well < 0 && mInput.mIsAe && !n.mHalf && gy - n.mY >= 60 && gy - n.mY <= 110)
                            {
                                const s32 out = gy - n.mY <= 80 ? 120 : 125;
                                const s32 land = NodeAt(n.mX + dir * out, gy, n.mHalf, 12);
                                s32 back = from;
                                bool room = true;
                                for (s32 k = 1; k <= kRunUpCells && room; k++)
                                {
                                    const s32 bx = n.mX - dir * k * step;
                                    const s32 b = NodeOnLine(n.mLine, bx);
                                    room = b >= 0 && std::abs(mNodes[b].mX - bx) <= step / 2 && !mNodes[b].mHazard && !mNodes[b].mLow && mNodes[b].mLiftStop < 0;
                                    back = b;
                                }
                                // (not onto a mine, nor into a wall on the way)
                                if (room && land >= 0 && land != to && !mNodes[land].mHazard && !mNodes[land].mLow && !WallBetween(n.mX, n.mX + dir * out, n.mY, n.mHalf) &&
                                    !WallBetween(mNodes[land].mX - dir * step, mNodes[land].mX, gy, n.mHalf))
                                {
                                    AddEdge(edges, back, land, EdgeKind::eRunJump, kRunDownCost, -1, left);
                                    edges.back().mX = n.mX;
                                }
                            }
                            // (and from a cell back, to come down a cell nearer: the hop is over the end of his own
                            // floor before it drops. Bonewerkz' path 1: "hop from directly over the lever to the
                            // middle of the lift".)
                            // (or beside an open gate across the floor it comes down on, that a switch shuts: where its
                            // lever is. FeeCo's Executive Offices: "From the left edge, hop right to land beside the
                            // lever", 1962,1420 to 2062,1500, a cell from the gate's lever at 2087.)
                            const auto byOpenGate = [&](const NavNode& at)
                            {
                                for (const NavFeature& f : mInput.mFeatures)
                                {
                                    if (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && !f.mStartClosed && f.mSwitch > 1 && f.mHalf == at.mHalf && std::abs(f.mY1 - at.mY) <= 10 && std::abs((f.mX1 + f.mX2) / 2 - at.mX) <= 150)
                                    {
                                        return true;
                                    }
                                }
                                return false;
                            };
                            const s32 back = NodeOnLine(n.mLine, n.mX - dir * step);
                            const s32 nearer = NodeOnLine(mNodes[to].mLine, mNodes[to].mX - dir * step);
                            if (well < 0 && back >= 0 && nearer >= 0 && std::abs(mNodes[back].mX - (n.mX - dir * step)) <= step / 2 && std::abs(mNodes[nearer].mX - (mNodes[to].mX - dir * step)) <= step / 2 && !mNodes[back].mHazard && !mNodes[back].mLow && !mNodes[nearer].mHazard && !mNodes[nearer].mLow && (mNodes[nearer].mLiftStop >= 0 || byOpenGate(mNodes[nearer])))
                            {
                                AddEdge(edges, back, nearer, EdgeKind::eHop, kHopCost + 10, -1, left);
                            }
                        }
                        break;
                    }
                }
                // (AE, in a run that saves Mudokons: no floor met on the way, he drifts on to the drop's last reach and
                // straight down, and a well there takes him. Necrum's path 2, Secret 11, "hop to a well hidden on the
                // screen below": off 562,960 to the right, measured, past the end of the floor at 980 (650) at 1030 and
                // into the express well of 650..674 at 1240, out at 1162,1660.)
                if (clear && !met && mInput.mIsAe && mInput.mSaves)
                {
                    const s32 x = n.mX + dir * kDrop[rows - 1][0] / scale;
                    s32 gy = 0;
                    const s32 line = FloorBelow(x, n.mY + kDrop[rows - 1][1] / scale + 1, n.mHalf, &gy);
                    const s32 well = WellInFall(x, n.mY, line >= 0 ? gy + 30 / scale : n.mY + 2000, n.mHalf);
                    if (well >= 0 && !WallBetween(n.mX, x, n.mY + kDrop[rows - 1][1] / scale, n.mHalf))
                    {
                        AddWellEdges(edges, from, well, EdgeKind::eHop, kHopCost + 10, -1, left);
                    }
                }
                // (AE, in a run that saves Mudokons: a running jump off the end with a run-up of a cell or two, down onto a
                // floor 60 to 110 under it, 125 out, past a well the hop off the end comes down in. Necrum's path 2, Secret
                // 11, "hop across to the center raised platform, then jump to the right past the well": measured, from a
                // stand at 2037,1640 run held a frame then hop, or from 2012 four frames, he is down at 2187,1700 past the well
                // of 2150..2174, where the hop off 2062 goes into it.)
                if (clear && mInput.mIsAe && mInput.mSaves && !n.mHalf)
                {
                    const s32 x = n.mX + dir * 125;
                    s32 gy = 0;
                    const s32 line = FloorBelow(x, n.mY + 1, n.mHalf, &gy);
                    const s32 land = line >= 0 && gy - n.mY >= 60 && gy - n.mY <= 110 ? NodeAt(x, gy, n.mHalf, 12) : -1;
                    bool inWell = false;
                    bool hopWell = false;
                    for (const NavFeature& w : mInput.mFeatures)
                    {
                        if ((w.mKind == FeatureKind::eWellLocal || w.mKind == FeatureKind::eWellExpress) && w.mHalf == n.mHalf && std::abs(w.mY1 - gy) <= 40)
                        {
                            inWell = inWell || (land >= 0 && mNodes[land].mX >= w.mX1 - step / 2 && mNodes[land].mX <= w.mX2 + step / 2);
                            // (one the hop off the end comes down in: between the end and where he lands. Any well on
                            // the way at all, the Mudomo vault's path 11 had running jumps off 1762 and 1787,420 for the
                            // local well at 562,480 a screen away.)
                            hopWell = hopWell || (land >= 0 && (dir > 0 ? w.mX1 > n.mX && w.mX2 < mNodes[land].mX : w.mX2 < n.mX && w.mX1 > mNodes[land].mX));
                        }
                    }
                    if (land >= 0 && hopWell && !inWell && !mNodes[land].mHazard && !mNodes[land].mLow && !WallBetween(n.mX, x, n.mY, n.mHalf) && !WallBetween(mNodes[land].mX - dir * step, mNodes[land].mX, gy, n.mHalf))
                    {
                        for (s32 k = 1; k <= 2; k++)
                        {
                            const s32 bx = n.mX - dir * k * step;
                            const s32 b = NodeAt(bx, n.mY, n.mHalf, 4);
                            if (b < 0 || mNodes[b].mLine != n.mLine || std::abs(mNodes[b].mX - bx) > step / 2 || mNodes[b].mHazard || mNodes[b].mLow)
                            {
                                break;
                            }
                            AddEdge(edges, b, land, EdgeKind::eRunJump, kRunJumpCost + 20, -1, left);
                            edges.back().mX = n.mX;
                        }
                    }
                }
            }

            // A hop, where walking can't do it: over a hazard or a gap
            const s32 hx = StepX(StepX(nx, dir, n.mHalf), dir, n.mHalf);
            const s32 hopLine = FloorNear(hx, n.mY, n.mHalf, 12, &fy);
            // (AO: not from by a rolling ball's switch: he goes slowly the first some 31 of a hop, low, and is in it then.
            // GameView's MarkBallTriggers.)
            bool offTrigger = true;
            for (const NavFeature& f : mInput.mFeatures)
            {
                const s32 lo = std::min(n.mX, n.mX + dir * (step + 6));
                const s32 hi = std::max(n.mX, n.mX + dir * (step + 6));
                offTrigger = offTrigger && !(f.mKind == FeatureKind::eHazard && f.mB == 3 && f.mHalf == n.mHalf && std::abs(f.mY2 - n.mY) <= 30 && f.mX2 >= lo && f.mX1 <= hi);
            }
            if (offTrigger && hopLine >= 0 && !mNodes[std::max(0, NodeOnLine(hopLine, hx))].mLow && !WallBetween(n.mX, n.mX + dir * step * 3, n.mY, n.mHalf))
            {
                bool needed = false;
                s32 overTrap = -1;
                bool overPlate = false;
                for (s32 k = 1; k <= 2; k++)
                {
                    const s32 mx = k == 1 ? nx : StepX(nx, dir, n.mHalf);
                    s32 my = 0;
                    const s32 midLine = FloorNear(mx, n.mY, n.mHalf, 12, &my);
                    const s32 mid = midLine >= 0 ? NodeOnLine(midLine, mx) : -1;
                    if (mid < 0 || std::abs(mNodes[mid].mX - mx) > step / 2 || mNodes[mid].mHazard)
                    {
                        needed = true;
                    }
                    else if (mNodes[mid].mTrapDoor >= 0)
                    {
                        overTrap = mNodes[mid].mTrapDoor;
                    }
                    // (or a plate there, hopped over not to be stepped on: Zulag 13's at 1175..1199,1140 turns on the
                    // electric wall at 1250 that is off)
                    else if (mInput.mIsAe && FeatureAt(FeatureKind::ePlate, mx, my - 5, n.mHalf))
                    {
                        overPlate = true;
                    }
                }
                const s32 to = NodeOnLine(hopLine, hx);
                // (a trap door is a gap while it is open, and only then: shut it is floor, and walked over. Hopped
                // from floor to floor.)
                const bool trapOnly = !needed && overTrap >= 0 && to >= 0 && n.mTrapDoor < 0 && mNodes[to].mTrapDoor < 0;
                if ((needed || trapOnly || overPlate) && to >= 0 && std::abs(mNodes[to].mX - hx) <= step / 2 && !mNodes[to].mHazard)
                {
                    const s32 barrier = BarrierBetween(n.mX, n.mX + dir * step * 3, n.mY, n.mHalf);
                    AddEdge(edges, from, to, EdgeKind::eHop, kHopCost, trapOnly && barrier < 0 ? overTrap : barrier, left);
                }
            }
            // AO: a hop that comes down short of a ledge across a gap, hung from its edge and let go of, down onto a floor
            // under it (as a hoist down: less some 40 he hangs below the ledge). The Paramonian Temple's path 6: "Jump to
            // the ledge in front of the Paramite then turn and jump back and hang. Drop down to flip the lever": off
            // 440,2618 to hang from the ledge at 540 (measured: hung at 540,2617 20 frames on) and down onto 540,2726.
            // (whatever is in the gap: there a lift's shaft, its platform up at another stop)
            // (AE too, from as far up as 180, measured: the Mines' path 4, the way into the guide's Secret 6, off 1612,460
            // to hang from the ledge at 1712 and down onto 1712,640 on his feet. Only for a run that saves Mudokons, NavInput::mSaves.)
            for (std::size_t fi = 0; (!mInput.mIsAe || mInput.mSaves) && fi < mInput.mFeatures.size(); fi++)
            {
                const NavFeature& f = mInput.mFeatures[fi];
                // (AE, saving them: the top of a hoist too, from a shadow. FeeCo's lobby, Secret 26: "from the edge of the
                // shadows ... hop to hang from the far ledge. Drop down when he isn't looking": off 1837,360 he hangs at
                // 1737,359 from the hoist of 1725..1749 every time, measured, and the Slig of the floor at 360 doesn't see him there)
                const bool hoistTop = mInput.mIsAe && mInput.mFeeco && n.mHidden && f.mKind == FeatureKind::eHoist;
                if ((f.mKind != FeatureKind::eEdge && !hoistTop) || f.mHalf != n.mHalf || !(f.mDir == 2 || (f.mDir == 0) == (dir < 0)) || std::abs(f.mY1 - n.mY) > 12)
                {
                    continue;
                }
                const s32 off = ((dir > 0 ? f.mX1 : f.mX2) - n.mX) * dir;
                if (off <= 3 * step - step / 2 || off > 4 * step || WallBetween(n.mX, n.mX + dir * off, n.mY, n.mHalf))
                {
                    continue;
                }
                const s32 hx = dir > 0 ? f.mX1 + step / 2 : f.mX2 - step / 2;
                s32 by = 0;
                const s32 belowLine = FloorBelow(hx, f.mY1 + 20, n.mHalf, &by);
                const s32 below = belowLine >= 0 ? NodeOnLine(belowLine, hx) : -1;
                // (a drop no deeper than a hoist's: the drop from hanging there is 108. Not the falls of 380 and more past
                // ledges under the edges of the Rupture Farms return's path 7, into a lever's pocket with no way out.)
                // (AE: the drop at his scale. Half scale, 140 down from the ledge is 280 of his: off the ledge at 292,320 of
                // the Mudanchee vault's path 2 he hung, let go and died on 460.)
                const s32 drop = (by - f.mY1) * (mInput.mIsAe && n.mHalf ? 2 : 1);
                if (below >= 0 && std::abs(mNodes[below].mX - hx) <= step && !mNodes[below].mHazard && by - f.mY1 >= 50 && drop <= (mInput.mIsAe ? 180 : 130))
                {
                    // (from the shadow, before the way that is seen: off the end of the floor out of it, onto the ledge and
                    // down its hoist. Costed as that one, he took it and was shot on the ledge, 11 times.)
                    AddEdge(edges, from, below, EdgeKind::eHop, hoistTop ? kHopCost / 2 : kHopCost + 80, -1, left);
                    edges.back().mHung = true;
                }
            }
            // A hop that comes down short of the far floor, over a gap, and catches its ledge: he hangs from it, and
            // pulls up (Zulag 1, by the mine at 1302 on the last cell before the gap at 1325..1375: "stand in front of
            // the mine and hop over it. Pull up")
            s32 ly0 = 0;
            if ((hopLine < 0 || FloorNear(nx, n.mY, n.mHalf, 12, &ly0) < 0) && !WallBetween(n.mX, n.mX + dir * step * 3, n.mY, n.mHalf))
            {
                for (const NavFeature& f : mInput.mFeatures)
                {
                    if (f.mKind != FeatureKind::eEdge || f.mHalf != n.mHalf || !(f.mDir == 2 || (f.mDir == 0) == (dir < 0)) || std::abs(f.mY1 - n.mY) > 12)
                    {
                        continue;
                    }
                    const s32 nearX = dir > 0 ? f.mX1 : f.mX2;
                    const s32 off = (nearX - n.mX) * dir;
                    // (a cell or so off: no hop, rolled off the end it catches him all the same. Zulag 1's second trap
                    // door, off its end at 977 to the ledge at 1000: "roll over it to end up hanging from the far
                    // ledge. Wait for the Slig to come and go again and climb up.")
                    // (only off a trap door: elsewhere such a roll-off took ways the runs had no need of, and the run
                    // from the Mines stuck in Bonewerkz)
                    // (or out of a low place, where a roll is all there is: Zulag 1's tunnel at 1900..1975, off the end at 1950
                    // to the ledge at 2000, "roll and hang from the lower ledges to avoid the patrolling Slig")
                    const bool rollOff = off >= step / 2 && off <= 2 * step && FloorNear(nx, n.mY, n.mHalf, 12, &ly0) < 0 && (n.mTrapDoor >= 0 || n.mLow);
                    // (and the hop only over a hazard on the last cell before the gap: the mine at 1302)
                    const s32 overLine = FloorNear(nx, n.mY, n.mHalf, 12, &ly0);
                    const s32 over = overLine >= 0 ? NodeOnLine(overLine, nx) : -1;
                    const bool overHazard = over >= 0 && mNodes[over].mHazard;
                    if (((off < 2 * step || off > 4 * step) || !overHazard) && !rollOff)
                    {
                        continue;
                    }
                    s32 ly = 0;
                    const s32 lx = (f.mX1 + f.mX2) / 2 + dir * step / 2;
                    const s32 ledgeLine = FloorNear(lx, f.mY1, n.mHalf, 12, &ly);
                    const s32 ledge = ledgeLine >= 0 ? NodeOnLine(ledgeLine, lx) : -1;
                    if (ledge >= 0 && std::abs(mNodes[ledge].mX - lx) <= step && !mNodes[ledge].mHazard)
                    {
                        AddEdge(edges, from, ledge, rollOff ? EdgeKind::eFall : EdgeKind::eHop, kHopCost + 60, -1, left);
                        edges.back().mHung = true;
                        edges.back().mCrouched = rollOff;
                    }
                }
            }
        }

        // (low only for a drill that goes by over his head, with no ceiling there: he can stand while it is away,
        // and a hoist up from there is taken then, GoToTask. Bonewerkz' path 4, the boilers' shaft: "cross over
        // at the bottom ... climbing up the right side of the drills", the hoist at 662,1239 by the drill of
        // 500..651.)
        const bool sweptLow = n.mLow && n.mSweepHigh >= 0 && !CeilingOver(n.mX, n.mY, n.mHalf);
        if (n.mLow && !sweptLow)
        {
            // (the way out of a path can be a crawl: Mines path 6)
            s32 exitIdx = -1;
            if (FeatureAt(FeatureKind::ePathExit, n.mX, n.mY, n.mHalf, &exitIdx) || FeatureAt(FeatureKind::ePathExit, n.mX, n.mY - 20, n.mHalf, &exitIdx))
            {
                mExits.push_back({from, exitIdx});
            }
            continue;
        }

        s32 featureIdx = -1;
        // Up: the hoist is looked for a little above the floor
        // (AE, a run that saves Mudokons: or one that ends just over his head, which he jumps up into: rising, he catches
        // one he is in, Abe's Motion_14_HoistIdle, 8 a frame up from his feet. The Mines' path 5, the way back up out of Secret 10:
        // the hoist of 2700..2724,100..182 over the ledge at 2712,200, "Go back through the door, climb up and roll back
        // to the right".)
        // (at full scale only: at half he rises half as far. FeeCo's executive offices, path 11: the hoist of 879..892,328..374
        // over the floor at 886,389 was jumped at in place under a flying Slig, never caught, until the hoist was banned
        // and the jump the guide has, "jump up to the top level across the middle", was taken)
        if (FeatureAt(FeatureKind::eHoist, n.mX, n.mY - 10, n.mHalf, &featureIdx) ||
            (mInput.mIsAe && mInput.mSaves && !n.mHalf && FeatureAt(FeatureKind::eHoist, n.mX, n.mY - 20, n.mHalf, &featureIdx)))
        {
            s32 fy = 0;
            const s32 above = FloorAbove(n.mX, n.mY, n.mHalf, 20, &fy);
            if (above >= 0)
            {
                AddEdge(edges, from, NodeOnLine(above, n.mX), EdgeKind::eHoistUp, kHoistCost, featureIdx, mInput.mFeatures[featureIdx].mDir == 0);
            }
        }
        if (sweptLow)
        {
            // (a teleporter there all the same: a drill that goes by over it is waited for as for a walk. Zulag
            // 10's at 2787,720, the way down for the Slig that turns off the last electric wall.)
            AddTeleportEdges(edges, from);
            continue;
        }
        // Down: looked for a little under it
        if (FeatureAt(FeatureKind::eHoist, n.mX, n.mY + 16, n.mHalf, &featureIdx))
        {
            s32 fy = 0;
            const s32 below = FloorBelow(n.mX, n.mY + 20, n.mHalf, &fy);
            // (let go over a well he falls into it: Necrum's path 2, down the shaft at 62,620)
            s32 airWell = WellInFall(n.mX, n.mY, below >= 0 ? fy : n.mY + 2000, n.mHalf);
            // (and straight down into one that stands on the floor under him, its box reaching well up from that
            // floor: the Mudomo vault's path 12, down the shaft at 437,460 into the well at 437,1500)
            for (std::size_t i = 0; airWell < 0 && below >= 0 && i < mInput.mFeatures.size(); i++)
            {
                const NavFeature& w = mInput.mFeatures[i];
                if ((w.mKind == FeatureKind::eWellLocal || w.mKind == FeatureKind::eWellExpress) && w.mHalf == n.mHalf && n.mX >= w.mX1 && n.mX <= w.mX2 && w.mY1 > n.mY + 30 && w.mY1 <= fy - 15 && w.mY2 >= fy - 5)
                {
                    airWell = static_cast<s32>(i);
                }
            }
            if (airWell >= 0)
            {
                AddWellEdges(edges, from, airWell, EdgeKind::eHoistDown, kHoistCost + 60 + kWellCost, featureIdx, mInput.mFeatures[featureIdx].mDir == 0);
            }
            // (AO: let go from the hang he falls from 83 under the ledge, with the game's 240 forgiven: AoHangDropDeadly.
            // The Scrabanian Temple's path 7, down from 4536,216 to the floor at 795 a screen down, dead. Its path 3, down
            // from 1589,747 to 1176, he lives through. Rupture Farms' path 15, Secret Area B: from the ledge of 5598..5872,694
            // down past the gap in the floor of 794 to 5610,1172, lived through (measured), the only way into the room of
            // its two Mudokons; the 40 this had him hang at had him dead there.)
            // (unless he comes down on a soft landing, which he lives through however far: Rupture Farms' path 20, the way back from
            // Secret Area F, "Drop down to the ledge where that Slig used to be ... Drop down and go left", let go from 565,715
            // to the floor at 1272 a screen down, onto the soft landing of 554..579)
            else if (below >= 0 && !(!mInput.mIsAe && !n.mHalf && AoHangDropDeadly(fy - n.mY, mInput.mFallForgive) && !FeatureAt(FeatureKind::eSoftLanding, n.mX, fy, n.mHalf)) && !DeepByLift(n, fy))
            {
                AddEdge(edges, from, NodeOnLine(below, n.mX), EdgeKind::eHoistDown, kHoistCost + (fy - n.mY) / 6, featureIdx, mInput.mFeatures[featureIdx].mDir == 0);
            }
        }

        // A lift is worked from the middle of its platform
        // (its stops are one over the other, give or take a pixel: Rupture Farms' path 20 has them at 454 and 455)
        if (n.mLiftStop >= 0)
        {
            const NavFeature& stop = mInput.mFeatures[n.mLiftStop];
            if (std::abs(n.mX - (stop.mX1 + stop.mX2) / 2) <= step / 2)
            {
                for (std::size_t k = 0; k < mNodes.size(); k++)
                {
                    const NavNode& other = mNodes[k];
                    if (other.mLiftStop >= 0 && other.mLiftStop != n.mLiftStop && other.mX == n.mX && other.mHalf == n.mHalf && SameShaft(mInput.mFeatures[other.mLiftStop], stop))
                    {
                        // Not on past a stop that is the end of the ride that way (the Barracks' path 5: the
                        // lift a lever brings up from 1500 to 980 is ridden down no further than 1158)
                        const bool down = other.mY > n.mY;
                        bool ends = stop.mC == (down ? 2 : 1);
                        for (const NavNode& mid : mNodes)
                        {
                            ends = ends || (mid.mLiftStop >= 0 && mid.mX == n.mX && mid.mHalf == n.mHalf && mid.mY > std::min(n.mY, other.mY) && mid.mY < std::max(n.mY, other.mY) &&
                                            SameShaft(mInput.mFeatures[mid.mLiftStop], stop) && mInput.mFeatures[mid.mLiftStop].mC == (down ? 2 : 1));
                        }
                        if (ends)
                        {
                            continue;
                        }
                        AddEdge(edges, from, static_cast<s32>(k), EdgeKind::eLift, 40 + std::abs(other.mY - n.mY) / 3, n.mLiftStop, other.mY < n.mY);
                    }
                }
            }
        }

        if (const NavFeature* door = FeatureAt(FeatureKind::eDoor, n.mX, n.mY, n.mHalf, &featureIdx))
        {
            bool inPath = false;
            // (one that names this very path of another level is one of this path's too, where it has the door it
            // names: a level that ends in another's paths. Bonewerkz' Executive Office, the door Abe comes out of:
            // gone into as a way out, it led back to the hand panel, 135 frames of the gas's 1000.)
            if (door->mDestPath < 0 || door->mDestPath == mInput.mPath)
            {
                for (const NavFeature& other : mInput.mFeatures)
                {
                    if (other.mKind == FeatureKind::eDoor && &other != door && other.mA == door->mB && other.mCamera == door->mDestCamera)
                    {
                        const s32 to = NodeAt((other.mX1 + other.mX2) / 2, other.mY2, other.mHalf, 30);
                        AddEdge(edges, from, to, EdgeKind::eDoor, kDoorCost, featureIdx, false);
                        inPath = to >= 0;
                        break;
                    }
                }
            }
            // (one that leads into this path but to no door of it is where another comes out, not a way)
            if (!inPath && door->mDestPath >= 0)
            {
                mExits.push_back({from, featureIdx});
            }
        }

        // A well: where it lets him out with its switch off and with it on (one edge if that is the same place,
        // or if it has no switch of its own)
        for (s32 kind = 0; kind < 2; kind++)
        {
            const NavFeature* well = FeatureAt(kind == 0 ? FeatureKind::eWellLocal : FeatureKind::eWellExpress, n.mX, n.mY, n.mHalf, &featureIdx);
            if (!well)
            {
                continue;
            }
            AddWellEdges(edges, from, featureIdx, EdgeKind::eWell, kWellCost, featureIdx, false);
            const bool offOut = kind == 1 && WellLeadsOut(*well, false);
            // Out of the path (as it goes with its switch off: which is how the level's paths are counted)
            // (or only with its switch on: Necrum's last well, which the five wheels turn to Feeco)
            const bool onOut = kind == 1 && well->mSwitch > 1 && well->mDestPath < 0 && well->mOnDestPath >= 0;
            // (or one whose switch is the one that is always on: where it leads with it on is where it leads.
            // Bonewerkz' Executive Office, the well out of it.)
            const bool alwaysOut = kind == 1 && well->mSwitch == 1 && well->mOnDestPath >= 0;
            if (offOut || onOut || alwaysOut)
            {
                mExits.push_back({from, featureIdx});
            }
        }

        AddTeleportEdges(edges, from);

        // A bird portal of Abe's own: hopped into from two cells before it on the side it is entered from (the
        // game takes a hop within two cells of it, facing it, on its floor), out at its exit
        for (std::size_t k = 0; k < mInput.mFeatures.size(); k++)
        {
            const NavFeature& portal = mInput.mFeatures[k];
            if (portal.mKind != FeatureKind::ePortal || portal.mHalf != n.mHalf || std::abs(portal.mY2 - n.mY) > 30)
            {
                continue;
            }
            const s32 px = (portal.mX1 + portal.mX2) / 2;
            const s32 before = portal.mDir == 0 ? px - n.mX : n.mX - px;
            // (one that leads out of the path is a way out of it, from the cell it is hopped into from: ExitTask. So
            // is one into a screen of the path with nowhere there to come out: the game's end, its movie plays. The
            // final Zulag's at 687,1160, to camera 15: "chant and jump through the bird portal ... the bad ending")
            // (AE, a run that saves Mudokons: an exit of the other scale too. The Mudanchee vault's path 2, Secret 15: the
            // half scale portal of 52,708 lets him out at full scale on the ledge of 262..362,900 of camera 6, and was taken
            // for a way out of the path.)
            const bool anyScale = mInput.mSaves;
            const auto exitOf = [&](const NavFeature& out)
            {
                return out.mKind == FeatureKind::ePortalExit && out.mCamera == portal.mDestCamera && (out.mHalf == portal.mHalf || anyScale);
            };
            bool comesOut = false;
            for (const NavFeature& out : mInput.mFeatures)
            {
                comesOut = comesOut || exitOf(out);
            }
            if (portal.mDestPath >= 0 || !comesOut)
            {
                if (before >= 0 && (before + step / 2) / step == 2)
                {
                    mExits.push_back({from, static_cast<s32>(k)});
                }
                // (AO: and at a running jump from a cell further off: the game takes a running jump within three cells of it
                // (Abe::CheckForPortalAndRunJump), and the cell it is hopped into from may be one he can't stand in. The Stock
                // Yards' way back, path 3: the bird portal of 4660 with mines on the cells before it, "throw a rock to take out
                // ... the bombs by the portal. Drop down and jump the remaining bombs and enter the portal". ExitTask.)
                // (not with a mine on the next cell on: from a stand the run takes off 18 on and is on that cell as the jump
                // begins (AO Abe::Motion_35_RunLoop looks for the jump on its frames 0 and 8 only). The Stock Yards' way back,
                // path 3: from 4586 onto Mine#2004 at 4612 every time. The way in is then the hop from that cell, once the
                // mine is gone, and the planner sees the rock it takes.)
                else if (!mInput.mIsAe && before >= 0 && (before + step / 2) / step == 3)
                {
                    const s32 dir = portal.mDir == 0 ? 1 : -1;
                    const s32 next = NodeAt(n.mX + dir * step, n.mY, n.mHalf, 12);
                    if (next < 0 || mNodes[next].mLine != n.mLine || !mNodes[next].mHazard)
                    {
                        mExits.push_back({from, static_cast<s32>(k)});
                    }
                }
                continue;
            }
            // (from up to five cells before it: until it is open nobody may come within three cells of it, or its
            // doves fly off and it is gone, so it is chanted open from back there and then walked up to)
            // (in cells: a portal's middle is not always a cell's)
            const s32 cellsBefore = before >= 0 ? (before + step / 2) / step : -1;
            // (AO: and from the cells nearer it, where the floor has no cell two off (a hole): he hops over the hole from three
            // off onto them, and from there into it once it is open. The Rupture Farms return's path 15, the portal of 7471 at the
            // end of the floor of 7408..7508, the hole of 7533: the hop over it was taken for the hop into the portal that went
            // wrong, and he hopped back over it, to and fro for good.)
            const s32 twoOff = NodeAt(portal.mDir == 0 ? px - 2 * step : px + 2 * step, n.mY, n.mHalf, 12);
            const bool holeTwoOff = !mInput.mIsAe && cellsBefore >= 0 && cellsBefore < 2 && (twoOff < 0 || mNodes[twoOff].mLine != n.mLine);
            if ((cellsBefore < 2 && !holeTwoOff) || cellsBefore > 5)
            {
                continue;
            }
            // (one of its own scale first)
            const NavFeature* exit = nullptr;
            for (const NavFeature& out : mInput.mFeatures)
            {
                exit = exitOf(out) && (!exit || (out.mHalf == portal.mHalf && exit->mHalf != portal.mHalf)) ? &out : exit;
            }
            for (const NavFeature& out : mInput.mFeatures)
            {
                if (&out == exit)
                {
                    s32 fy = 0;
                    const s32 cx = (out.mX1 + out.mX2) / 2;
                    const s32 line = FloorBelow(cx, out.mY1 - 20, out.mHalf, &fy);
                    if (line >= 0)
                    {
                        AddEdge(edges, from, NodeOnLine(line, cx), EdgeKind::ePortal, 3 * kWellCost, static_cast<s32>(k), portal.mDir != 0);
                    }
                    break;
                }
            }
        }

        if (FeatureAt(FeatureKind::ePathExit, n.mX, n.mY, n.mHalf, &featureIdx) || FeatureAt(FeatureKind::ePathExit, n.mX, n.mY - 20, n.mHalf, &featureIdx))
        {
            mExits.push_back({from, featureIdx});
        }
        else
        {
            // Or one he drops into off the end of a floor (the Mudanchee trial: "drop off the edge")
            const s32 step = GridStep(n.mHalf);
            for (s32 dir = -1; dir <= 1; dir += 2)
            {
                const s32 next = NodeOnLine(n.mLine, n.mX + dir * step);
                s32 fy = 0;
                // (with no floor under it, or one only below where the exit begins: AO's Stock Yards' path 4, down off
                // the left end of the floor at 490,315 into the way out to Monsaic Lines, 360..492, over a floor further
                // down)
                if ((next < 0 || std::abs(mNodes[next].mX - (n.mX + dir * step)) > step / 2) && !WallBetween(n.mX, n.mX + dir * step, n.mY, n.mHalf) &&
                    (FeatureAt(FeatureKind::ePathExit, n.mX + dir * step, n.mY + 80, n.mHalf, &featureIdx) || FeatureAt(FeatureKind::ePathExit, n.mX + dir * step, n.mY + 140, n.mHalf, &featureIdx)) &&
                    (FloorBelow(n.mX + dir * step, n.mY + 20, n.mHalf, &fy) < 0 || fy > mInput.mFeatures[featureIdx].mY1))
                {
                    mExits.push_back({from, featureIdx});
                    break;
                }
                // (or one that begins a cell or two past the last cell of his floor, at his height: walked on
                // into. AO's Rupture Farms, path 16: the floor at 214 goes on past the screen's last cell at 6759
                // into the box at 6768 that leads to path 18.)
                if ((next < 0 || std::abs(mNodes[next].mX - (n.mX + dir * step)) > step / 2) && !WallBetween(n.mX, n.mX + dir * 2 * step, n.mY, n.mHalf) &&
                    (FeatureAt(FeatureKind::ePathExit, n.mX + dir * step, n.mY - 20, n.mHalf, &featureIdx) || FeatureAt(FeatureKind::ePathExit, n.mX + dir * 2 * step, n.mY - 20, n.mHalf, &featureIdx)))
                {
                    mExits.push_back({from, featureIdx});
                    break;
                }
            }
        }
    }

    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        if (mInput.mFeatures[i].mKind == FeatureKind::eLevelLoader)
        {
            mExits.push_back({-1, static_cast<s32>(i)});
        }
    }

    // Onto a trap door only while it is shut. Open, what is on it falls, and so does who steps off the floor
    // beside it.
    // (and with a well under it he falls into that: the Mudomo vault's path 12, where the lock that opens the trap
    // door at 687,660 also turns the well under it to the door's ledge)
    const auto trapFall = [&](s32 from, const NavNode& over, s32 trap, bool left)
    {
        s32 fy = 0;
        const s32 below = FloorBelow(over.mX, over.mY + 20, over.mHalf, &fy);
        const s32 well = WellInFall(over.mX, over.mY - 20, below >= 0 ? fy : over.mY + 2000, over.mHalf);
        if (well >= 0)
        {
            const NavFeature& w = mInput.mFeatures[well];
            if (w.mSwitch > 1 && w.mSwitch == mInput.mFeatures[trap].mSwitch)
            {
                const s32 to = WellOut(well, 1);
                if (to >= 0 && to != from)
                {
                    AddEdge(edges, from, to, EdgeKind::eFall, kWalkCost + kWellCost, trap, left);
                    edges.back().mWell = well;
                }
            }
            else
            {
                AddWellEdges(edges, from, well, EdgeKind::eFall, kWalkCost + kWellCost, trap, left);
            }
        }
        else if (below >= 0)
        {
            // (not into a death drop. How far down it is is no matter: Rupture Farms' path 16 is left through one,
            // a screen and more down)
            const s32 step = GridStep(over.mHalf);
            bool deadly = false;
            for (const NavFeature& f : mInput.mFeatures)
            {
                deadly = deadly || (f.mKind == FeatureKind::eDeathDrop && over.mX >= f.mX1 - step && over.mX <= f.mX2 + step && f.mY1 <= fy && f.mY2 >= over.mY);
            }
            // (AO: nor down further than the game forgives, its 240 and 180 more, onto no soft landing: he lands dead.
            // Measured: Rupture Farms' path 20, through the doors of switch 15 at 712 to the floor at 1274, and path 15
            // through the door at 8646,316 to 794, both dead; its path 16 from 313 to 673 on a soft landing lived)
            const auto tooFar = [&](s32 x, s32 y)
            {
                return !mInput.mIsAe && mInput.mFallForgive > 0 && !over.mHalf && y - over.mY - mInput.mFallForgive >= kDeadlyFall && !FeatureAt(FeatureKind::eSoftLanding, x, y, over.mHalf);
            };
            deadly = deadly || tooFar(over.mX, fy);
            // AE: walked on into it open he drifts on as he falls, some 22 across for each 100 down, and comes down
            // on the first floor under him then. Measured in Zulag 12: onto the trap door at 575..600,480 from the
            // left, at 617 by 750 and down on the ledge at 662,880 ("drop through the gap with the down arrow. When
            // you land, sneak right"), not on the floor at 980 by the Slogs.
            s32 to = NodeOnLine(below, over.mX);
            if (mInput.mIsAe && from >= 0 && mNodes[from].mX != over.mX && (fy - over.mY) * (over.mHalf ? 2 : 1) >= 300)
            {
                const s32 dir = over.mX > mNodes[from].mX ? 1 : -1;
                for (s32 dx = step / 2; dx <= (fy - over.mY) * 22 / 100 + step; dx += 5)
                {
                    s32 ly = 0;
                    const s32 xs = over.mX + dir * dx;
                    const s32 line = FloorBelow(xs, over.mY + 20, over.mHalf, &ly);
                    if (line < 0 || line == below || ly >= fy)
                    {
                        continue;
                    }
                    if (std::abs((ly - over.mY) * 22 / 100 - dx) <= step / 2 && !WallBetween(over.mX, xs, ly, over.mHalf, over.mHalf ? 10 : 20))
                    {
                        const s32 on = NodeOnLine(line, xs);
                        if (on >= 0)
                        {
                            to = on;
                        }
                        break;
                    }
                }
            }
            if (!deadly)
            {
                AddEdge(edges, from, to, EdgeKind::eFall, kWalkCost + (fy - over.mY) / 6, trap, left);
            }
            // AO, saving them: run at, he comes down further on (RunIntoTrap). From the cell beside it and from up to four
            // back along that floor, as a run under way (the run is begun from a stand at any of them).
            if (!mInput.mIsAe && mInput.mSaves && from >= 0 && mNodes[from].mX != over.mX && mNodes[from].mTrapDoor < 0)
            {
                const s32 dir = over.mX > mNodes[from].mX ? 1 : -1;
                const s32 ranTo = RunIntoTrap(over, trap, dir);
                const s32 runTo = ranTo >= 0 && tooFar(mNodes[ranTo].mX, mNodes[ranTo].mY) ? -1 : ranTo;
                s32 at = from;
                for (s32 back = 0; runTo >= 0 && runTo != to && at >= 0 && back <= 4; back++)
                {
                    const NavNode& start = mNodes[at];
                    if (start.mHazard || start.mLow || start.mTrapDoor >= 0 || start.mLiftStop >= 0 || start.mHalf != over.mHalf)
                    {
                        break;
                    }
                    AddEdge(edges, at, runTo, EdgeKind::eFall, kWalkCost + (fy - over.mY) / 6 + 20 + 2 * back, trap, left);
                    edges.back().mRunIn = true;
                    const s32 px = StepX(start.mX, -dir, start.mHalf);
                    const s32 behind = NodeOnLine(start.mLine, px);
                    at = behind >= 0 && behind != at && std::abs(mNodes[behind].mX - px) <= step / 2 && !WallBetween(start.mX, px, start.mY, start.mHalf) ? behind : -1;
                }
            }
        }
    };
    const std::size_t made = edges.size();
    for (std::size_t i = 0; i < made; i++)
    {
        const s32 trap = mNodes[edges[i].mTo].mTrapDoor;
        if (trap < 0 || mNodes[edges[i].mFrom].mTrapDoor == trap || edges[i].mFeature >= 0 || (edges[i].mKind != EdgeKind::eWalk && edges[i].mKind != EdgeKind::eRoll))
        {
            continue;
        }
        edges[i].mFeature = trap;
        const NavNode over = mNodes[edges[i].mTo];
        trapFall(edges[i].mFrom, over, trap, edges[i].mLeft);
    }
    // (only onto a door whose way down through it would kill: through one that is safe to fall through, landing on
    // it open is the way down. And only a fall or a hoist down onto it: a hop or a jump onto one is how the way
    // down through it is taken, the Mudomo vault's path 12 hop onto the door at 687,660.)
    std::set<s32> safeThrough;
    for (const NavEdge& e : edges)
    {
        if (e.mKind == EdgeKind::eFall && mNodes[e.mFrom].mTrapDoor >= 0 && e.mFeature == mNodes[e.mFrom].mTrapDoor)
        {
            safeThrough.insert(e.mFrom);
        }
    }
    for (std::size_t i = 0; i < made; i++)
    {
        NavEdge& e = edges[i];
        const s32 trap = mNodes[e.mTo].mTrapDoor;
        if (trap >= 0 && mNodes[e.mFrom].mTrapDoor != trap && e.mFeature < 0 && mInput.mFeatures[trap].mSwitch > 1 && safeThrough.count(e.mTo) == 0 &&
            (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown))
        {
            e.mOnTrap = trap;
        }
    }
    for (std::size_t i = 0; i < mNodes.size(); i++)
    {
        const NavNode& n = mNodes[i];
        if (n.mTrapDoor >= 0)
        {
            trapFall(static_cast<s32>(i), n, n.mTrapDoor, false);
        }
    }

    // AO: the first cell past the gap between two cameras is come into at a walk and not stopped in (a step back
    // to it is a step back over the gap: he comes out of the gap half a cell off the cells), so nothing but the
    // walk on starts from it. Rupture Farms' path 16: the running jump up from 2288,315 was never got to; the one
    // from 2313 is.
    // (but a running jump on the way he came in is gone on into at the run: the Scrabanian Temple's path 4, back from
    // 2288 to 1639 and over the gap to 1464, where only the hop from a stand at 1564 was left, and he hung from its
    // far side with the Scrab after him)
    {
        std::map<s32, std::set<bool>> entered;
        for (const NavEdge& e : edges)
        {
            if (e.mKind == EdgeKind::eWalk && std::abs(mNodes[e.mTo].mX - mNodes[e.mFrom].mX) > 3 * GridStep(mNodes[e.mFrom].mHalf))
            {
                entered[e.mTo].insert(mNodes[e.mTo].mX < mNodes[e.mFrom].mX);
            }
        }
        edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const NavEdge& e)
                                   {
                                       const auto it = entered.find(e.mFrom);
                                       if (it == entered.end() || e.mKind == EdgeKind::eWalk)
                                       {
                                           return false;
                                       }
                                       return !(e.mKind == EdgeKind::eRunJump && e.mFeature < 0 && it->second.count(e.mLeft) != 0);
                                   }),
                    edges.end());
    }

    // Running jumps along one floor where the first comes down in the run-up of the next: taken together he
    // never stops between them (he lands running if the way and the run button stay held). Two, and three.
    {
        const std::size_t plain = edges.size();
        for (s32 pass = 0; pass < 2; pass++)
        {
            const std::size_t have = edges.size();
            for (std::size_t i = pass == 0 ? 0 : plain; i < have; i++)
            {
                const NavEdge a = edges[i];
                if (a.mKind != EdgeKind::eRunJump || a.mFeature >= 0 || a.mShaft >= 0 || mNodes[a.mFrom].mY != mNodes[a.mTo].mY || a.mX3 != 0)
                {
                    continue;
                }
                const s32 dir = a.mLeft ? -1 : 1;
                const s32 land = mNodes[a.mTo].mX;
                for (std::size_t k = 0; k < plain; k++)
                {
                    const NavEdge b = edges[k];
                    if (b.mKind != EdgeKind::eRunJump || b.mFeature >= 0 || b.mShaft >= 0 || b.mLeft != a.mLeft || mNodes[b.mFrom].mLine != mNodes[a.mTo].mLine || mNodes[b.mFrom].mY != mNodes[b.mTo].mY)
                    {
                        continue;
                    }
                    // (floor to run on from where he lands to where the next one's run-up begins)
                    bool floor = (b.mX - land) * dir >= GridStep(mNodes[a.mTo].mHalf);
                    for (s32 x = land; floor && (mNodes[b.mFrom].mX - x) * dir > 0; x += dir * GridStep(mNodes[a.mTo].mHalf))
                    {
                        const s32 on = NodeOnLine(mNodes[a.mTo].mLine, x);
                        floor = on >= 0 && std::abs(mNodes[on].mX - x) <= 2 && !mNodes[on].mHazard && !mNodes[on].mLow;
                    }
                    if (floor)
                    {
                        NavEdge both = a;
                        both.mTo = b.mTo;
                        both.mCost = a.mCost + b.mCost - 20;
                        (a.mX2 == 0 ? both.mX2 : both.mX3) = b.mX;
                        edges.push_back(both);
                    }
                }
            }
        }
    }

    // (AO: onto a trap door that starts shut, from a cell in the zone that opens it: it is open by the time he is at it,
    // whatever its switch was when the way was planned. The Paramonian Temple's nest, camera 3: the invisible switch of
    // 3375..3526 opens the trap door of 3476 under the way; run on over it, he went down it to the Paramites under it.)
    if (!mInput.mIsAe)
    {
        edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const NavEdge& e)
                                   {
                                       if ((e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll) || mNodes[e.mTo].mTrapDoor < 0)
                                       {
                                           return false;
                                       }
                                       const NavFeature& door = mInput.mFeatures[mNodes[e.mTo].mTrapDoor];
                                       const NavNode& from = mNodes[e.mFrom];
                                       if (!door.mStartClosed || door.mSwitch <= 1 || door.mB > 0)
                                       {
                                           return false;
                                       }
                                       for (const NavFeature& z : mInput.mFeatures)
                                       {
                                           if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == door.mSwitch && z.mA == 0 && (z.mAnyScale || z.mHalf == from.mHalf) &&
                                               from.mX >= z.mX1 && from.mX <= z.mX2 && from.mY - 10 >= z.mY1 && from.mY - 10 <= z.mY2)
                                           {
                                               return true;
                                           }
                                       }
                                       return false;
                                   }),
                    edges.end());
    }

    // Into a cell with a mine, or out of one: not until the mine is gone
    for (NavEdge& e : edges)
    {
        e.mClear = mNodes[e.mTo].mClear >= 0 ? mNodes[e.mTo].mClear : mNodes[e.mFrom].mClear >= 0 ? mNodes[e.mFrom].mClear : e.mRunUpClear;
        // Into a flying Slig's stretch from outside it: not until the Slig is gone
        s32 danger = -1;
        s32 rid = -1;
        for (std::size_t fi = 0; e.mClear < 0 && fi < mInput.mFeatures.size(); fi++)
        {
            const NavFeature& f = mInput.mFeatures[fi];
            const auto in = [&f](const NavNode& n)
            {
                return n.mHalf == f.mHalf && n.mX >= f.mX1 && n.mX <= f.mX2 && n.mY >= f.mY1 && n.mY <= f.mY2;
            };
            // (mA 2: along the floor only; 3: down onto it from another floor only; 4: along the floor from one side only, mDir 0
            // from the left, 1 from the right: GameView::MarkChaseSpawnEntries)
            const bool level = std::abs(mNodes[e.mFrom].mY - mNodes[e.mTo].mY) <= 10;
            const bool side = f.mA != 4 || (f.mDir == 0 ? mNodes[e.mFrom].mX < f.mX1 : mNodes[e.mFrom].mX > f.mX2);
            // (mA 5: out of it, not into it: the one that walks a beat the grenade is got in is dead before he leaves it)
            if (f.mKind == FeatureKind::eDanger && f.mA == 5)
            {
                if (in(mNodes[e.mFrom]) && !in(mNodes[e.mTo]) && rid < 0)
                {
                    rid = static_cast<s32>(fi);
                }
                continue;
            }
            if (f.mKind == FeatureKind::eDanger && in(mNodes[e.mTo]) && !in(mNodes[e.mFrom]) && ((f.mA != 2 && f.mA != 4) || level) && (f.mA != 3 || !level) && side)
            {
                // (one that is got by as it is, mA 0: its switch is on all along, and the way in is a dear one.
                // Where the way goes into both kinds at once it is the one to get rid of that the edge waits for.)
                // (of several the node is in, the one it is nearest the middle of: a locker's reaches along its
                // floor into the next one's)
                if (f.mA)
                {
                    const NavNode& at = mNodes[e.mTo];
                    const s32 off = std::abs(at.mX - (f.mX1 + f.mX2) / 2);
                    bool others = false;
                    // (only those that hold for this way in: one for down onto the floor is no matter to a way along it. The
                    // Paramonian Temple's path 6, the corner of 528..665: its drop-in stretch left the roll in at 615 with none)
                    for (const NavFeature& g : mInput.mFeatures)
                    {
                        // (AO only: AE's runs were planned with all of them)
                        if (!mInput.mIsAe && (((g.mA == 2 || g.mA == 4) && !level) || (g.mA == 3 && level)))
                        {
                            continue;
                        }
                        others = others || (g.mKind == FeatureKind::eDanger && g.mA && &g != &f && at.mHalf == g.mHalf && at.mX >= g.mX1 && at.mX <= g.mX2 && at.mY >= g.mY1 && at.mY <= g.mY2 &&
                                            std::abs(at.mX - (g.mX1 + g.mX2) / 2) < off);
                    }
                    if (!others && rid < 0)
                    {
                        rid = static_cast<s32>(fi);
                    }
                    continue;
                }
                if (danger < 0)
                {
                    danger = static_cast<s32>(fi);
                    e.mCost += kDangerCost;
                }
            }
        }
        if (rid >= 0)
        {
            e.mClear = rid;
        }
        if (e.mClear < 0)
        {
            e.mClear = danger;
        }
        // (and a hop or a jump over a gap through a hazard that hangs in it, with no floor under it to stand by it on:
        // not until it is gone. Scrabania's path 7, the mine of 52 in the gap at 5607,1740, which its lever sends off.
        // Not one on a floor, hopped over as ever.)
        if (e.mClear < 0 && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump))
        {
            const NavNode& a = mNodes[e.mFrom];
            const NavNode& b = mNodes[e.mTo];
            const s32 x1 = std::min(a.mX, b.mX);
            const s32 x2 = std::max(a.mX, b.mX);
            const s32 y1 = std::min(a.mY, b.mY) - 60;
            const s32 y2 = std::max(a.mY, b.mY);
            for (std::size_t fi = 0; e.mClear < 0 && fi < mInput.mFeatures.size(); fi++)
            {
                const NavFeature& f = mInput.mFeatures[fi];
                if (f.mKind != FeatureKind::eHazard || f.mB != 1 || f.mSwitch <= 0 || f.mHalf != a.mHalf || f.mX2 < x1 || f.mX1 > x2 || f.mY2 < y1 || f.mY1 > y2)
                {
                    continue;
                }
                s32 fy = 0;
                if (FloorNear((f.mX1 + f.mX2) / 2, a.mY, a.mHalf, 20, &fy) < 0)
                {
                    e.mClear = static_cast<s32>(fi);
                }
            }
        }
    }
    // A fall that ends hung from a ledge does so however he went off: the other falls between the same two cells
    for (NavEdge& e : edges)
    {
        for (std::size_t i = 0; e.mKind == EdgeKind::eFall && !e.mHung && i < edges.size(); i++)
        {
            e.mHung = edges[i].mHung && edges[i].mFrom == e.mFrom && edges[i].mTo == e.mTo;
        }
    }
    // Pulled up onto a ledge (a hoist, a hop or a running jump that catches one) he reaches into the cell ahead:
    // with an electric wall there, only while that is off
    for (NavEdge& e : edges)
    {
        const NavNode& a = mNodes[e.mFrom];
        const NavNode& b = mNodes[e.mTo];
        s32 dir = 0;
        if (e.mKind == EdgeKind::eHoistUp && e.mFeature >= 0 && mInput.mFeatures[e.mFeature].mDir != 2)
        {
            dir = mInput.mFeatures[e.mFeature].mDir == 0 ? -1 : 1;
        }
        else if ((e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && b.mY < a.mY - 20)
        {
            dir = e.mLeft ? -1 : 1;
        }
        if (dir != 0)
        {
            const s32 fence = BarrierBetween(b.mX, b.mX + dir * GridStep(b.mHalf), b.mY, b.mHalf);
            if (fence >= 0 && !mInput.mFeatures[fence].mSolid)
            {
                e.mFence = fence;
            }
        }
    }
    // An electric wall kills what its beam touches: four pixels to each side of where the map puts it, which is
    // its left edge, up from the floor it stands on. Put on the line between two cells it gets him in either,
    // his box being 13 to each side (the Slig Barracks' path 1: the walls at 2000 and 2075 on the floor at 380,
    // their boxes read from the game). Into such a cell only while the wall is off.
    for (NavEdge& e : edges)
    {
        const NavNode& b = mNodes[e.mTo];
        for (std::size_t i = 0; e.mFence < 0 && i < mInput.mFeatures.size(); i++)
        {
            const NavFeature& f = mInput.mFeatures[i];
            if (f.mKind == FeatureKind::eBarrier && f.mBeam && (f.mAnyScale || f.mHalf == b.mHalf) && std::abs(b.mX - f.mX1) <= kBeamReach && b.mY >= f.mY1 && b.mY <= f.mY2 + kBeamUnder)
            {
                e.mFence = static_cast<s32>(i);
            }
        }
    }
    // A transition to another screen of this same path (a passage that is not shown: he goes in at one end and is
    // put on the screen it names, as far into it as he was into the one he left): a step into its box ends on
    // that screen. And it is no way out of the path. (Bonewerkz' Executive Office: the crawl from the drills to
    // the Slogs' lever, 1887 to 2262. Measured: rolled into at 1862, he was at 2262 the frame after.)
    const auto within = [&](const NavNode& n) -> const NavFeature*
    {
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mKind == FeatureKind::ePathExit && f.mDestPath < 0 && f.mDestLevel < 0 && f.mDestCamera >= 0 && n.mX >= f.mX1 && n.mX <= f.mX2 && n.mY >= f.mY1 - 4 && n.mY <= f.mY2 + 4)
            {
                return &f;
            }
        }
        return nullptr;
    };
    for (NavEdge& e : edges)
    {
        const NavNode& b = mNodes[e.mTo];
        const NavFeature* box = within(b);
        if (!box || within(mNodes[e.mFrom]) == box || (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll))
        {
            continue;
        }
        s32 cell = -1;
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mCamera == box->mDestCamera && f.mCell >= 0 && &f != box)
            {
                cell = f.mCell;
                break;
            }
        }
        if (cell < 0)
        {
            continue;
        }
        const s32 x = (cell % 256) * mInput.mCamW + b.mX % mInput.mCamW;
        const s32 y = (cell / 256) * mInput.mCamH + b.mY % mInput.mCamH;
        const s32 to = NodeAt(x, y, b.mHalf, 12);
        if (to >= 0 && std::abs(mNodes[to].mX - x) <= GridStep(b.mHalf) / 2)
        {
            e.mTo = to;
        }
    }
    // Where bats fly (FeatureKind::eBat): the box of the track lines by each one. Nothing that leaves him hung from a
    // ledge there: the bats knock him off it (Bat.cpp: whatever their way goes through is set upon; Abe::VTakeDamage
    // has him fall from a ledge). Scrabania's path 1: the running jump at the pit of 1378..1476 catches the edge.
    std::vector<std::array<s32, 4>> batBoxes;
    for (const NavFeature& f : mInput.mFeatures)
    {
        if (f.mKind != FeatureKind::eBat)
        {
            continue;
        }
        std::array<s32, 4> box{f.mX1, f.mY1, f.mX2, f.mY2};
        for (const NavLine& line : mInput.mLines)
        {
            if (line.mType == kTrackLine && std::max(line.mX1, line.mX2) >= f.mX1 - 80 && std::min(line.mX1, line.mX2) <= f.mX2 + 80 && std::max(line.mY1, line.mY2) >= f.mY1 - 80 && std::min(line.mY1, line.mY2) <= f.mY2 + 80)
            {
                box = {std::min(box[0], std::min(line.mX1, line.mX2)), std::min(box[1], std::min(line.mY1, line.mY2)), std::max(box[2], std::max(line.mX1, line.mX2)), std::max(box[3], std::max(line.mY1, line.mY2))};
            }
        }
        batBoxes.push_back(box);
    }
    mBatBoxes = batBoxes;
    if (!batBoxes.empty())
    {
        // (not one at a hoist that is climbed from a stand all the same: that hangs him there too, and longer. The
        // Scrabanian Temple's path 5, the hoist at 2613 with the bats of camera 2 on their way to it: "run to the
        // right jumping to the ledge and exiting the screen before those bats cause a problem")
        std::set<s32> climbed;
        for (const NavEdge& e : edges)
        {
            if (e.mKind == EdgeKind::eHoistUp)
            {
                climbed.insert(e.mTo);
            }
        }
        edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const NavEdge& e)
                                   {
                                       const bool hoist = e.mFeature >= 0 && mInput.mFeatures[e.mFeature].mKind == FeatureKind::eHoist;
                                       const bool catches = (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && e.mFeature >= 0 && (mInput.mFeatures[e.mFeature].mKind == FeatureKind::eEdge || hoist) &&
                                                            !(hoist && e.mKind == EdgeKind::eRunJump && climbed.count(e.mTo) != 0);
                                       if (!catches && !e.mHung)
                                       {
                                           return false;
                                       }
                                       // (hung, he is under the floor's edge: some 60 of him)
                                       const NavNode& to = mNodes[e.mTo];
                                       for (const std::array<s32, 4>& box : batBoxes)
                                       {
                                           if (to.mX >= box[0] - 30 && to.mX <= box[2] + 30 && to.mY + 60 >= box[1] && to.mY <= box[3])
                                           {
                                               return true;
                                           }
                                       }
                                       return false;
                                   }),
                    edges.end());
        // (a hoist climbed from a stand where they fly is kept, where it is the only way, but dear: hung under the ledge
        // he is set upon. The Stock Yards' way back, path 3: up the hoists of 3587 to the way out at 3687,216, past the
        // bats of 3532..3609, he died there over and over with the bird portal past the mines as the other way.)
        for (NavEdge& e : edges)
        {
            if (e.mKind == EdgeKind::eHoistUp && BatHung(e.mTo))
            {
                e.mCost += kBatHoistCost;
            }
        }
    }
    if (mInput.mRide)
    {
        AddRideLayer(edges);
    }
    mExits.erase(std::remove_if(mExits.begin(), mExits.end(), [&](const auto& x)
                                {
                                    const NavFeature& f = mInput.mFeatures[x.mFeature];
                                    return f.mKind == FeatureKind::ePathExit && f.mDestPath < 0 && f.mDestLevel < 0 && f.mDestCamera >= 0;
                                }),
                 mExits.end());
    std::stable_sort(edges.begin(), edges.end(), [](const NavEdge& a, const NavEdge& b)
                     { return a.mFrom < b.mFrom; });
    mEdges = std::move(edges);
    for (NavNode& n : mNodes)
    {
        n.mFirstEdge = 0;
        n.mEdgeCount = 0;
    }
    for (std::size_t i = 0; i < mEdges.size(); i++)
    {
        NavNode& n = mNodes[mEdges[i].mFrom];
        if (n.mEdgeCount == 0)
        {
            n.mFirstEdge = static_cast<s32>(i);
        }
        n.mEdgeCount++;
    }
}

void NavGraph::LearnEdge(s32 edgeIdx, s32 actualTo)
{
    if (edgeIdx >= 0 && edgeIdx < static_cast<s32>(mEdges.size()) && actualTo >= 0)
    {
        mBuiltTo.insert({edgeIdx, mEdges[edgeIdx].mTo});
        mEdges[edgeIdx].mTo = actualTo;
        mLearnt[edgeIdx] = actualTo;
        // (a drop onto a trap door that went on down through it, open: it is a drop through it from now on, wanted open.
        // Zulag 9's shaft: off 612,880 onto the Glukkon's door 194 at 980, open, down to 1140; learnt with the "194 shut"
        // it was built with, #1005's only way down after #2011 was led through it wanted it shut again, and nothing at
        // hand shuts it: "can't be had from here", z9/)
        NavEdge& e = mEdges[edgeIdx];
        const s32 builtTo = mBuiltTo[edgeIdx];
        if (mThroughTraps && e.mKind == EdgeKind::eFall && e.mOnTrap >= 0 && e.mFeature < 0 && mNodes[actualTo].mHalf == mNodes[builtTo].mHalf && mNodes[actualTo].mY > mNodes[builtTo].mY)
        {
            mBuiltOnTrap[edgeIdx] = e.mOnTrap;
            e.mFeature = e.mOnTrap;
            e.mOnTrap = -1;
        }
    }
}

void NavGraph::PutLearnt(const std::map<s32, s32>& learnt)
{
    for (const auto& built : mBuiltTo)
    {
        mEdges[built.first].mTo = built.second;
    }
    for (const auto& built : mBuiltOnTrap)
    {
        mEdges[built.first].mOnTrap = built.second;
        mEdges[built.first].mFeature = -1;
    }
    mBuiltOnTrap.clear();
    mLearnt.clear();
    for (const auto& e : learnt)
    {
        LearnEdge(e.first, e.second);
    }
}

std::vector<s32> NavGraph::CostsFrom(s32 from, const EdgeCost& cost) const
{
    std::vector<s32> dist(mNodes.size(), -1);
    if (from < 0 || from >= static_cast<s32>(mNodes.size()))
    {
        return dist;
    }
    using Item = std::pair<s32, s32>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    dist[from] = 0;
    open.push({0, from});
    while (!open.empty())
    {
        const Item item = open.top();
        open.pop();
        if (item.first != dist[item.second])
        {
            continue;
        }
        const NavNode& n = mNodes[item.second];
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            const s32 c = cost ? cost(mEdges[e]) : mEdges[e].mCost;
            if (c < 0)
            {
                continue;
            }
            const s32 nd = item.first + c;
            const s32 to = mEdges[e].mTo;
            if (dist[to] < 0 || nd < dist[to])
            {
                dist[to] = nd;
                open.push({nd, to});
            }
        }
    }
    return dist;
}

bool NavGraph::FindPath(s32 from, const std::function<bool(s32)>& isGoal, const EdgeCost& cost, std::vector<s32>& path, s32* totalCost) const
{
    path.clear();
    if (from < 0 || from >= static_cast<s32>(mNodes.size()))
    {
        return false;
    }
    std::vector<s32> dist(mNodes.size(), -1);
    std::vector<s32> via(mNodes.size(), -1);
    using Item = std::pair<s32, s32>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    dist[from] = 0;
    open.push({0, from});
    while (!open.empty())
    {
        const Item item = open.top();
        open.pop();
        if (item.first != dist[item.second])
        {
            continue;
        }
        if (isGoal(item.second))
        {
            for (s32 at = item.second; via[at] >= 0; at = mEdges[via[at]].mFrom)
            {
                path.push_back(via[at]);
            }
            std::reverse(path.begin(), path.end());
            if (totalCost)
            {
                *totalCost = item.first;
            }
            return true;
        }
        const NavNode& n = mNodes[item.second];
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            const s32 c = cost ? cost(mEdges[e]) : mEdges[e].mCost;
            if (c < 0)
            {
                continue;
            }
            const s32 nd = item.first + c;
            const s32 to = mEdges[e].mTo;
            if (dist[to] < 0 || nd < dist[to])
            {
                dist[to] = nd;
                via[to] = e;
                open.push({nd, to});
            }
        }
    }
    return false;
}

bool NavGraph::FindPath(s32 from, s32 to, const EdgeCost& cost, std::vector<s32>& path, s32* totalCost) const
{
    return FindPath(from, [to](s32 node)
                    { return node == to; }, cost, path, totalCost);
}

std::string NavGraph::Text() const
{
    std::string out;
    // (the lifts' stops: where, whether the lift may be there to start with, and the switch of the mover that brings it)
    for (const NavFeature& f : mInput.mFeatures)
    {
        if (f.mKind == FeatureKind::eLiftStop)
        {
            out += "liftstop " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + " id " + std::to_string(f.mB) + (f.mA ? " start" : "") + (f.mD ? " startonly" : "") + (f.mSwitch > 1 ? " mover " + std::to_string(f.mSwitch) : "") + "\n";
        }
        // (the hoists and the edges to catch)
        if (f.mKind == FeatureKind::eHoist || f.mKind == FeatureKind::eEdge)
        {
            out += std::string(f.mKind == FeatureKind::eHoist ? "hoistf " : "edgef ") + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + " dir " + std::to_string(f.mDir) + (f.mHalf ? " half" : "") + "\n";
        }
        // (the covers from the Sligs in the background)
        if (f.mKind == FeatureKind::eZCover)
        {
            out += "zcover " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + "\n";
        }
        // (the drills and saws, the box they sweep)
        if (f.mKind == FeatureKind::eSweep)
        {
            out += "sweep " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + (f.mHalf ? " half" : "") + "\n";
        }
        // (and the hazards that go once their switch says so)
        if (f.mKind == FeatureKind::eHazard && f.mSwitch > 0)
        {
            out += "hazard " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + " switch " + std::to_string(f.mSwitch) + "\n";
        }
    }
    for (std::size_t i = 0; i < mInput.mLines.size(); i++)
    {
        if (mLineCount[i] == 0)
        {
            continue;
        }
        const NavNode& a = mNodes[mLineFirst[i]];
        const NavNode& b = mNodes[mLineFirst[i] + mLineCount[i] - 1];
        out += "floor" + std::to_string(i) + (a.mHalf ? " bg" : " fg") + " x " + std::to_string(a.mX) + ".." + std::to_string(b.mX) + " y " + std::to_string(a.mY) + (a.mY != b.mY ? ".." + std::to_string(b.mY) : "") + " cells " + std::to_string(mLineCount[i]);
        // (and the cells of it in shadow)
        std::string hidden;
        for (s32 k = 0; k < mLineCount[i]; k++)
        {
            const NavNode& n = mNodes[mLineFirst[i] + k];
            hidden += n.mHidden ? " " + std::to_string(n.mX) : "";
        }
        out += (hidden.empty() ? "" : " hidden" + hidden) + "\n";
    }
    // (all of the path's lines, as the game has them: what is thrown or flown meets the ones that are no floor)
    for (const NavLine& line : mInput.mLines)
    {
        out += "line type " + std::to_string(line.mType) + " " + std::to_string(line.mX1) + "," + std::to_string(line.mY1) + " " + std::to_string(line.mX2) + "," + std::to_string(line.mY2) + "\n";
    }
    for (const NavEdge& e : mEdges)
    {
        const NavNode& a = mNodes[e.mFrom];
        const NavNode& b = mNodes[e.mTo];
        if (e.mKind == EdgeKind::eWalk && a.mLine == b.mLine)
        {
            continue;
        }
        out += EdgeName(e) + " " + std::to_string(a.mX) + "," + std::to_string(a.mY) + " -> " + std::to_string(b.mX) + "," + std::to_string(b.mY) + (e.mFeature >= 0 ? " f" + std::to_string(e.mFeature) : "") + (e.mHung ? " hung" : "") + "\n";
    }
    for (const NavExit& x : mExits)
    {
        const NavFeature& f = mInput.mFeatures[x.mFeature];
        out += "exit " + (x.mNode < 0 ? "by switch " + std::to_string(f.mSwitch) : std::to_string(mNodes[x.mNode].mX) + "," + std::to_string(mNodes[x.mNode].mY)) + " f" + std::to_string(x.mFeature) + " -> level " + std::to_string(f.mDestLevel) + " path " + std::to_string(f.mDestPath) + " cam " + std::to_string(f.mDestCamera) + "\n";
    }
    return out;
}

} // namespace Bot
