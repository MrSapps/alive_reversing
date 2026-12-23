#pragma once

#include "../SligLock.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include <functional>
#include <map>
#include <vector>

namespace Bot {

// What the pieces of SligLockTask::Next hand on to each other: made in the order of the pieces, read only by the pieces behind the one that makes it.
struct SligLockTask::Going final
{
    Bot& mBot;
    const std::string& mLastFailed;
    const Entity* mLock = nullptr;   // made by NoteTheLockTheSligAndTheLever
    const Entity* mSlig = nullptr;   // made by NoteTheLockTheSligAndTheLever
    const Entity* mLever = nullptr;   // made by NoteTheLockTheSligAndTheLever
    std::map<u32, std::vector<s32>>::const_iterator mCode;   // made by NoteTheLockTheSligAndTheLever
    bool mPulls = false;   // made by NoteTheLockTheSligAndTheLever
    bool mPullLeft = false;   // made by FindWhereTheLeverIsPulledFrom
    s32 mPullAt = -1;   // made by FindWhereTheLeverIsPulledFrom
    const SligAt* mMe = nullptr;   // made by FindTheSligHeTookOver
    bool mOpen = false;   // made by NoteIfTheLockIsOpen
    bool mAbout = false;   // made by FindIfASligIsOnHisScreen
    s32 mNode = -1;   // made by FindTheCellItStandsOn
    std::function<std::function<bool(s32)>(const Entity&)> mGoalOf;   // made by MakeTheGoalOfAWayToALockOrALever
    const Entity* mHunt = nullptr;   // made by ChooseTheSligToKillFirst
    s32 mHuntLine = -1;   // made by ChooseTheSligToKillFirst
    s32 mHuntCam = -1;   // made by ChooseTheSligToKillFirst
    std::function<bool(s32)> mHuntGoal;   // made by FindTheWayToWhatItIsGoingTo
    std::vector<s32> mWay;   // made by FindTheWayToWhatItIsGoingTo
    const NavEdge* mEdge = nullptr;   // made by TakeTheFirstEdgeOfTheWay
    const NavNode* mFrom = nullptr;   // made by TakeTheFirstEdgeOfTheWay
    const NavNode* mTo = nullptr;   // made by TakeTheFirstEdgeOfTheWay
    bool mLeft = false;   // made by WorkOutHowFarItWalksOnTheSameWay
    s32 mStopX = 0;   // made by WorkOutHowFarItWalksOnTheSameWay
    bool mMustStop = false;   // made by WorkOutHowFarItWalksOnTheSameWay
    std::size_t mI = 1;   // made by WorkOutHowFarItWalksOnTheSameWay
};

} // namespace Bot
