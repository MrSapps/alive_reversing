#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// AO: onto the plate that lets a rolling ball go, from the cell before it, and at a run ahead of the ball to the hoist up of
// the edge up, let go to slide to a stop at its foot and up it (Domain: eRollBall)
class RollBallTask final : public Task
{
public:
    RollBallTask(u32 ball, s32 up, s32 before)
        : mBall(ball)
        , mUp(up)
        , mBefore(before)
    {
    }
    ~RollBallTask() override;
    std::string Name() const override
    {
        return "Set off RollingBall#" + std::to_string(mBall);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mBall;
    s32 mUp;
    s32 mBefore;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell before the plate, 1 onto the plate, 2 away, 3 up
    s32 mPhase = 0;
    s32 mWaits = 0;
};

} // namespace Bot
