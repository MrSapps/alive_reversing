#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// Rolled off, with a ledge or hoist to catch out and below, facing the way he goes: he ends hung from it.
void NavGraph::AddRollsOffTheEndThatCatchALedge(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    s32& fy = making.mFy;
    bool& crouched = making.mCrouched;
    s32& belowLine = making.mBelowLine;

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
}

// Rolled off over a gap he clears it, where a floor two cells further out is under him.
void NavGraph::AddRollsOffTheEndAcrossAGap(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    bool& crouched = making.mCrouched;
    s32& belowLine = making.mBelowLine;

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
}

// AE, a run that saves Mudokons: rolled off from crouched onto a floor a little lower, a cell out over a narrow gap,
// which a walk off misses.
void NavGraph::AddRollsOffTheEndOntoAFloorALittleLower(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    s32& fy = making.mFy;
    bool& crouched = making.mCrouched;
    s32& belowLine = making.mBelowLine;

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
}

// A well on the floor he comes down on, or in the air on the way, swallows him however far he fell.
void NavGraph::AddFallsIntoWells(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
    s32& nx = making.mNx;
    s32& fy = making.mFy;
    s32& height = making.mHeight;
    s32& belowLine = making.mBelowLine;
    bool& deadly = making.mDeadly;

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
}

// A death drop under him, or a fall longer than the game lets him live through, with no soft landing: he dies.
void NavGraph::MakeTheFallDeadlyWhereItKills(Making& making)
{
    const NavNode& n = *making.mCell;
    s32& step = making.mStep;
    s32& nx = making.mNx;
    s32& fy = making.mFy;
    s32& height = making.mHeight;
    bool& deadly = making.mDeadly;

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
}

// Unless the fall kills him: the fall onto the floor below, where walking or rolling off lands him.
void NavGraph::AddTheFallOntoTheFloorBelow(Making& making)
{
    bool& deadly = making.mDeadly;

    if (!deadly)
    {
        MakeTheFallDeadlyWhereItKills(making);
        AddTheFallThatHeLivesThrough(making);
    }
}

// No floor in the next cell: rolled or walked off the end, he falls to the floor below, catches a ledge, or goes into
// a well.
void NavGraph::AddWaysOffTheEndOfTheFloor(Making& making)
{
    const NavNode& n = *making.mCell;
    s32& nx = making.mNx;
    bool& standingWall = making.mStandingWall;
    s32& fy = making.mFy;

    // (under a block that leaves room to roll, from a cell he can stand in: crouched there first. Not
    // from the top of a hoist: down there is the way down the hoist.)
    making.mCrouched = standingWall && !n.mLow;
    // (from under a low ceiling it is rolled off)
    // Off the end of the floor
    making.mHeight = 0;
    s32& height = making.mHeight;
    making.mBelowLine = FloorBelow(nx, n.mY + 1, n.mHalf, &fy, &height);
    s32& belowLine = making.mBelowLine;
    making.mDeadly = belowLine < 0;
    AddRollsOffTheEndThatCatchALedge(making);
    AddRollsOffTheEndAcrossAGap(making);
    AddRollsOffTheEndOntoAFloorALittleLower(making);
    AddFallsIntoWells(making);
    AddTheFallOntoTheFloorBelow(making);
}

} // namespace BotAe
