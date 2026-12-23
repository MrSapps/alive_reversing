#pragma once

#include "../FlierBomb.hpp"
#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"
#include "Helpers.hpp"

namespace BotAe {

// What the pieces of one step of the flying Slig hand on to each other: the world, what the flight is for, where the flying Slig is, the target and the shot.
struct FlierBombTask::Flying final
{
    Bot* mBot;   // the bot
    const std::string* mLastFailed;   // what failed last

    const World* mWorld{};   // the world (made by FindTheSpawner)
    const NavGraph* mNav{};   // the map (made by FindTheSpawner)
    const Entity* mSpawner{};   // the spawner of the flying Slig (made by FindTheSpawner)
    std::vector<Domain::FlierTarget> mTargets{};   // the Sligs and mines that can be got at (made by WorkOutTheWaysToThrowFromAndKeepTheTargetsThatCanBeGotAt)
    const FlownAt* mFlown{};   // the flying Slig as the world shows it (made by GiveUpAfter15000Frames)
    const Entity* mLever{};   // the lever it is for, or none (made by FindTheLeverOrTheOrbItIsFor)
    const Entity* mOrb{};   // the security orb it is for, or none (made by FindTheLeverOrTheOrbItIsFor)
    std::map<u32, std::vector<s32>>::const_iterator mCode{};   // the code of the Slig lock (made by FindTheLockAndWhetherNothingIsLeft)
    const Entity* mLock{};   // the Slig lock it is for, while it is shut (made by FindTheLockAndWhetherNothingIsLeft)
    bool mNothingLeft{};   // there is nothing left for it to do (made by FindTheLockAndWhetherNothingIsLeft)
    s32 mBx{};   // where the flying Slig is, across (made by NoteWhereTheFlyingSligIs)
    s32 mBy{};   // where the flying Slig is, down (made by NoteWhereTheFlyingSligIs)
    bool mStill{};   // it is not moving (made by NoteWhereTheFlyingSligIs)
    const Domain::FlierTarget* mTarget{};   // the Slig or mine it flies to throw at, or none (made by ChooseWhatToFlyTo)
    FlierFlight::Shot mPull{};   // where a lock, lever or orb is flown to (made by ChooseWhatToFlyTo)
    const SligAt* mLive{};   // the Slig itself, as seen (made by FindTheSligItselfAndGiveItUpAfterThreeRounds)
    const FlierFlight::Shot* mShot{};   // the shot flown to (made by TakeTheShot)
    s32 mFuse{};   // its fuse (made by TakeTheShot)
    u32 mPending{};   // what was held a frame ago (made by TakeTheShot)
    bool mOverMines{};   // never down onto the rows of mines (Zulag 2) (made by TakeTheShot)
    s32 mNowFrame{};   // the frame it is (made by the other flying Slig's pieces)
    s32 mMyCam{};   // the screen the flying Slig is on (the same)
    const FlierAt* mFoe{};   // the other flying Slig on the screen, or none (the same)
    s32 mGoalX{};   // where the flying Slig is going, across (made by the bomb pieces)
    const FlierAt* mPrey{};   // the other flying Slig to ambush, or none (the same)
    std::array<s32, 4> mPreyKey{};   // its track (the same)
    std::vector<NavLine> mPreyTrack{};   // its track's lines (the same)
    bool mLast{};   // flying the last leg, to where it waits (made by the pieces of the flight)
    s32 mTx{};   // the corner it flies to, across (the same)
    s32 mTy{};   // the corner it flies to, down (the same)
    bool mRunIn{};   // on the leg before the last (the same)
    bool mZCovered{};   // covered from the Sligs of the background (the same)
    bool mZWatched{};   // watched by them (the same)
    std::vector<s32> mCrateCams{};   // the screens of the Sligs of the background (the same)
    bool mNearZ{};   // a Slig of the background is near (the same)
    s32 mGoalY{};   // (the same)
    bool mHereStop{};   // (the same)
    bool mHereCovered{};   // (the same)
    bool mZNearHere{};   // a Slig of the background is on a screen near (made by the pieces of the round)
    std::vector<NavLine> mAllLines{};   // the lines (the same)
    std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>> mBounds{};   // the bounds of the Sligs (the same)
    std::vector<std::pair<s32, s32>> mMuds{};   // the Mudokons (the same)
    s32 mCamWRound{};   // the width of a screen (the same)
    s32 mCamHRound{};   // the height of a screen (the same)
    const FlierAt* mRound{};   // the other flying Slig on its round (the same)
    const Entity* mUnmade{};   // one not made yet (the same)
    std::vector<NavLine> mGatesRound{};   // the gates (the same)
    std::function<s32(s32, s32)> mCamOf{};   // the screen of a point (the same)
    std::function<bool(s32, s32)> mReachableRound{};   // whether a place is reached by a way (the same)
    std::function<TaskStep(s32, s32)> mFlyTo{};   // flies a corner at a time to a place (the same)
    const RockAt* mFast{};   // the fastest moving bomb (made by the pieces of the intercept)
    s32 mFastVX{};   // (the same)
    s32 mFastVY{};   // (the same)
    s32 mHy{};   // (the same)
    s32 mFromX{};   // where it throws from, across (made by the pieces of the rise and throw)
    bool mCagePatrolFoe{};   // the other is Zulag 2's cage patrol (made by the pieces of the other flying Slig)
    bool mBehind{};   // it is behind the other (the same)
    u32 mTowards{};   // the button toward it (the same)
};

} // namespace BotAe
