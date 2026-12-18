#pragma once

#include "Task.hpp"

#include <algorithm>
#include <vector>

namespace Bot {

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
    // What its name starts with (Bot::MakeReflex leaves it be)
    static const char* Prefix()
    {
        return "Past the Sligs' beats";
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // A stretch on toward the goal that ends where an earlier one began goes back the way he came: the way the path to the
    // goal takes changes with where the Sligs are, and the stretches went to and fro for good. Allowed kMaxBacks times.
    static bool GoesBack(const std::vector<s32>& legStarts, s32 end)
    {
        return std::find(legStarts.begin(), legStarts.end(), end) != legStarts.end();
    }
    static constexpr s32 kMaxBacks = 3;

private:
    friend struct BotTestAccess;
    std::string mName;
    s32 mGoal = -1;
    std::unique_ptr<Task> mThen;
    bool mThere = false;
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
};

} // namespace Bot
