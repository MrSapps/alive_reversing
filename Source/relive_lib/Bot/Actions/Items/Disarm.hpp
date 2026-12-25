#pragma once
#include "../TaskBase.hpp"

namespace Bot {

class GoToTask;

// Turn a UXB off: crouch a cell from it, facing it, and slap it as its light turns green
class DisarmTask final : public Task
{
public:
    // stand: the cell to do it from (-1: either side of it)
    DisarmTask(s32 x, s32 y, bool half, s32 stand = -1)
        : mX(x)
        , mY(y)
        , mHalf(half)
        , mStand(stand)
    {
    }
    ~DisarmTask() override;
    std::string Name() const override
    {
        return std::string(mArm ? "Arm" : "Disarm") + " the UXB at " + std::to_string(mX);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mX;
    s32 mY;
    bool mHalf;
    s32 mStand;
    bool mArm = false;
    std::unique_ptr<GoToTask> mGo;
    s32 mFrames = 0;
    // The shadow cell he waits in, and whether he is out of it for the job
    s32 mWait = -1;
};

} // namespace Bot
