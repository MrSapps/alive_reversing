#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// The cells Abe can stand in along every floor, and what each is under: a mine, a drill, a shadow, a cover, a lift
// stop, a trap door.
void NavGraph::MakeTheCellsOfEveryFloor(Making& making)
{
    std::size_t& realLines = making.mRealLines;
    std::vector<s32>& stopOfLine = making.mStopOfLine;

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

}

} // namespace BotAe
