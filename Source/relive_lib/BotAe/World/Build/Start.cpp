#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// AE, a run that saves Mudokons: the switch that works a mover goes to its second stop and its first has none.
void NavGraph::GiveAMoversSwitchToItsSecondStop(Making& making)
{
    for (const std::array<s32, 2>& stop : mInput.mIsAe && mInput.mSaves ? mInput.mMoverStops : std::vector<std::array<s32, 2>>{})
    {
        mInput.mFeatures[static_cast<std::size_t>(stop[1])].mSwitch = mInput.mFeatures[static_cast<std::size_t>(stop[0])].mSwitch;
        mInput.mFeatures[static_cast<std::size_t>(stop[0])].mSwitch = 0;
    }
}

// Clears the cells, ways and exits of the last build.
void NavGraph::ForgetWhatWasBuiltBefore(Making& making)
{
    mThrows.reset();
    mLearnt.clear();
    mBuiltTo.clear();
    mNodes.clear();
    mNodesByXFor = static_cast<std::size_t>(-1);
    mEdges.clear();
    mExits.clear();
}

// A lift's platform is a floor wherever it stops, and so is a trap door: each is made a floor line of its own.
void NavGraph::MakeFloorsOfTheLiftStopsAndTrapDoors(Making& making)
{
    // A lift's platform is a floor wherever it stops
    making.mRealLines = mInput.mLines.size();
    std::vector<s32>& stopOfLine = making.mStopOfLine;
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
}

} // namespace BotAe
