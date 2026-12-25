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


    // AO, saving them: the hang a greeting follows from (Bot::ErrandHangOf), or -1: hung at it, the crossing is done and `then` takes over
    void ErrandHang(s32 node)
    {
    }


private:
    friend struct BotTestAccess;
    std::string mName;
    s32 mGoal = -1;
    std::function<bool(s32)> mAlso;
    std::unique_ptr<Task> mThen;
    // The stretch under way and the cell it ends at
    std::unique_ptr<GoToTask> mGo;
    s32 mSteps = 0;
};

} // namespace Bot
