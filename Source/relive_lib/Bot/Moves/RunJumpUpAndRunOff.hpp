#pragma once
#include "../Actions/TaskBase.hpp"

namespace Bot {

// AO: run off the end of the floor he faces, the run held from a stand until he is off it, and done once he has landed:
// the quickest way off a floor a Slig is about to shoot along (a run aimed at a cell that near slows to a walk). Zulag
// 2's path 2, the Slig that rides the lift down beside the lever of 2513.
class RunOffTask final : public Task
{
public:
    explicit RunOffTask(bool left)
        : mLeft(left)
    {
    }
    std::string Name() const override
    {
        return std::string("run off the floor to the ") + (mLeft ? "left" : "right");
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    bool mLeft;
    s32 mFromY = -1;
    s32 mFrames = 0;
    bool mOff = false;
};

// AO: at a run from where he stands to the take-off of the running jump mEdge, off it and up onto its ledge, pulled up, with no
// stop (Domain's ZoneSlogRunIns): the Slog the run wakes comes after him all the way, and is no reason to turn off it
class RunJumpUpTask final : public Task
{
public:
    explicit RunJumpUpTask(s32 edge)
        : mEdge(edge)
    {
    }
    std::string Name() const override
    {
        return "Run to the ledge and up";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mEdge;
    // 0 the run and the jump, 1 up from hanging
    s32 mPhase = 0;
};

} // namespace Bot
