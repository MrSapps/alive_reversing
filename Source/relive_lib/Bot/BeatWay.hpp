#pragma once

#include "Actions/TaskBase.hpp"
#include "Moves/GoTo.hpp"

#include <algorithm>
#include <vector>

namespace Bot {

struct BeatTrack;

// AO: to a cell past Sligs whose beats take them from screen to screen, the walkthroughs' way: from shadow to shadow (or
// to where none of them looks), each stretch begun only when, by where each Slig will walk on its beat, none of them has
// him in front of it on its floor before he is at its end. Sneaked, or run where no Slig on that screen would hear. The
// Rupture Farms return's hub, from the door of path 4 to the exit to path 11: "wait for the Slig to leave the screen ...
// sneak to the left and hide in the shadows on the next screen ... wait for both Sligs to leave the screen together. Now
// take a few steps out and turn and pull up to the ledge and get in the shadows." Run past the Slig of 1364 instead, he
// was turned back by the reflex off its floor every 132 frames, for good.
// then: what is done once there (the exit), or none
class BeatWayTask final : public Task
{
public:
    BeatWayTask(std::string name, s32 goal, std::unique_ptr<Task> then = nullptr);
    ~BeatWayTask() override;
    // Whether the way to the cell wants it: AO, a Slig of this path already run from (Bot::MakeFlee), and the way going in
    // sight of the floor of a Slig whose beat goes from one screen to another
    static bool Wanted(Bot& bot, s32 goal);
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    static constexpr s32 kMaxBacks = 3;

    // AO: the frames a Slig that has him in front of it within three cells, coming nearer, takes to shoot (Brain_SpottedEnemy's
    // VIsObj_GettingNear_On_X and VIsObjNearby: ToShoot, after the stop from its walk). Measured on the Stock Yards' path 2: seen
    // at 66 off running at it, the shot began 8 frames later, with him a pixel past it.
    static const s32 kShootReact = 6;
    // The frames from hung to the Slig his: up, stood, the chant and the burst
    static constexpr s32 kWindowFrames = 150;
    // (and the frames at the end of that it is to be on the screen: the chant takes the first Slig on it then)
    static constexpr s32 kTakeFrames = 60;
    static constexpr s32 kHungFrames = 60;
    // Hung so, he comes up once he is not seen on the kUpFrames of the pull up and kStoodFrames stood at the top after it; kMaxHang at most
    static constexpr s32 kUpFrames = 29;
    static constexpr s32 kStoodFrames = 40;
    static constexpr s32 kMaxHang = 1500;
    // The frames a pull up and the way on to where he is next out of a Slig's line take (the plan measured 104 and 83 of them), and a reserve
    static constexpr s32 kPullUpWindow = 130;
    // and how far from the top's floor a Slig is counted (level with him)
    static constexpr s32 kPullUpLevel = 45;

    // AO, saving them: the hang a greeting follows from (Bot::ErrandHangOf), or -1: hung at it, the crossing is done and `then` takes over
    void ErrandHang(s32 node)
    {
        mErrandHang = node;
    }
    static constexpr s32 kGreenWait = 20;


private:
    friend struct BotTestAccess;
    bool mTimedDrops = false;
    std::string mName;
    s32 mGoal = -1;
    std::function<bool(s32)> mAlso;
    std::unique_ptr<Task> mThen;
    bool mThere = false;
    s32 mErrandHang = -1;
    // The stretch under way and the cell it ends at
    std::unique_ptr<GoToTask> mGo;
    s32 mLegEnd = -1;
    bool mLegRun = false;
    // Frames held at a sneak toward a screen's edge on a sneaked stretch (GoToTask walks over one)
    s32 mEdgeHolds = 0;
    s32 mLegs = 0;
    s32 mFails = 0;
    // Frames waited in all, and since the last stretch (for the log)
    s32 mWaited = 0;
    s32 mWaitSince = 0;
    // Frames stood since the last stretch, waiting for a way (given up after a full beat cycle with none, or 1200)
    s32 mStoodFrames = 0;
    s32 mSteps = 0;
    // Resting crouched in a shadow that takes him crouched only (AO, saving them): going down, down, and getting up again
    bool mLowRest = false;
    bool mRising = false;
    s32 mCrouchTries = 0;
    // Where each stretch on began, and how many went back to one of those (GoesBack)
    std::vector<s32> mLegStarts;
    s32 mBacks = 0;
    // The top of the far ledge he hung from over a gap out of a Slig's sight (HangOffEdge), and the frames hung there
    s32 mHangTop = -1;
    s32 mHangFrames = 0;
};

} // namespace Bot
