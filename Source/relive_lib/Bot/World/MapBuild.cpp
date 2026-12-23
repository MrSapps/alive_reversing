#include "../NavGraph.hpp"
#include "../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "NavGraphHelpers.hpp"

namespace Bot {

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

} // namespace Bot
