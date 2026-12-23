#pragma once

#include "../../GoTo.hpp"
#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"
#include "Helpers.hpp"

namespace Bot {

// What the pieces of one walk step hand on to each other: the way as Next found it, how far the walk goes, the gait, and what makes him sneak, run or hold.
struct GoToTask::Walking final
{
    Bot* mBot;   // the bot
    const std::string* mLastFailed;   // what failed last
    const Way* mWay;   // what Next has found

    std::size_t mRun{};   // the run of the walk (made by FindHowFarTheWalkGoesTheSameWay)
    std::size_t mWall{};   // the wall of the walk (made by FindHowFarTheWalkGoesTheSameWay)
    std::size_t mLast{};   // the last of the walk (made by GoThroughAnElectricWallInOneGo)
    bool mRunOnInto{};   // the runOnInto of the walk (made by StopShortOfAnEdgeThatLeavesNoRoomToStop)
    bool mSneak{};   // the sneak of the walk (made by StartTheGaitFlags)
    bool mSlurgRun{};   // the slurgRun of the walk (made by StartTheGaitFlags)
    bool mSlogSneak{};   // the slogSneak of the walk (made by StartTheGaitFlags)
    s32 mSlurgStop{};   // the slurgStop of the walk (made by StartTheGaitFlags)
    bool mOverhead{};   // the overhead of the walk (made by StartTheGaitFlags)
    bool mZRun{};   // the zRun of the walk (made by StartTheGaitFlags)
    bool mZHold{};   // the zHold of the walk (made by StartTheGaitFlags)
    s32 mTrailX{};   // the trailX of the walk (made by StartTheGaitFlags)
    bool mOutrun{};   // the outrun of the walk (made by StartTheGaitFlags)
    const NavNode* mHere{};   // the here of the walk (made by StartTheGaitFlags)
    s32 mCell{};   // the cell of the walk (made by StartTheGaitFlags)
    bool mDash{};   // the dash of the walk (made by StartTheGaitFlags)
    bool mPastItAny{};   // the pastItAny of the walk (made by StartTheGaitFlags)
    bool mNearsItAny{};   // the nearsItAny of the walk (made by StartTheGaitFlags)
    bool mBeamWalk{};   // the beamWalk of the walk (made by WalkAStepAtATimeInAMotionDetectorsSweep)
    const NavNode* mTo{};   // the to of the walk (made by TakeTheGaitOfTheStep)
    Gait mGait{};   // the gait of the walk (made by TakeTheGaitOfTheStep)
    bool mFlier{};   // the flier of the walk (made by RunPastAFlyingSligWithNoShadowToStandIn)
    bool mFleech{};   // the fleech of the walk (made by RunFromAFleechAwakeOnHisScreen)
    bool mChased{};   // the chased of the walk (made by RunFromAScrabLooseOnHisFloor)
    bool mUnseenChase{};   // the unseenChase of the walk (made by RunFromAScrabLooseOnHisFloor)
    bool mPack{};   // the pack of the walk (made by RunFromParamitesAfterHim)
    s32 mMoveX{};   // the moveX of the walk (made by WalkPastASleepingSlogAFewCellsAtATime)
    s32 mHeading{};   // (made by the pieces of a part of the walk)
    bool mChantFirst{};   // (made by the pieces of a part of the walk)
    bool mRunIntoWall{};   // (made by the pieces of a part of the walk)
    bool mOnTheSameWay{};   // (made by the pieces of a part of the walk)
    std::size_t mLowEnd{};   // (made by the pieces of a part of the walk)
    s32 mGateSwitch{};   // (made by the pieces of a part of the walk)
    s32 mGateOpen{};   // (made by the pieces of a part of the walk)
    bool mGated{};   // (made by the pieces of a part of the walk)
    s32 mLiftHere{};   // (made by the pieces of a part of the walk)
    std::size_t mLastStop{};   // (made by the pieces of a part of the walk)
    bool mAny{};   // (made by the pieces of a part of the walk)
    bool mMoved{};   // (made by the pieces of a part of the walk)
    bool mAllHere{};   // (made by the pieces of a part of the walk)
    bool mMovered{};   // (made by the pieces of a part of the walk)
    bool mWatched{};   // (made by the pieces of a part of the walk)
    std::size_t mFirstStop{};   // (made by the pieces of a part of the walk)
    std::vector<std::pair<s32, s32>> mStops{};   // (made by the pieces of a part of the walk)
};

} // namespace Bot
