#include "../NavGraph.hpp"
#include "../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "NavGraphHelpers.hpp"

namespace BotAe {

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

s32 NavGraph::Zulag2NextTakeoff(s32 takeoff)
{
    return takeoff == kZulag2Jumps[0][1] ? kZulag2Jumps[1][1] : 0;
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

} // namespace BotAe
