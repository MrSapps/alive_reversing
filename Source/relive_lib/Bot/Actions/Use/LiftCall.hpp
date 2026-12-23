#pragma once
#include "../TaskBase.hpp"

namespace Bot {

// Fleeches let out with a lever and led to a Scrab that is then taken over to kill them (Domain::LeadFleeches).
// They make for where he is, not along the way he went, and go up a hoist only if they come by it with him
// above: so he is on its top, got to by another way if there is one, until the first of them starts up it, and
// then keeps a few cells ahead of them to where they drop.
// A foot switch of the floor under him, worked by the Mudokons that follow him there (FollowBelow): from the cells
// over it, a cell at a time, each time until they stop, until its switch is as it has to be
// A lift ridden off a stop its mover brings it to while a wheel's switch is on, that switch still on: the wheel
// turned till the switch goes off (it does when turned long enough, WorkWheel::VUpdate) and the lift goes back, then
// for a moment, let go as the switch is on, and the lift comes to the stop again (Domain::LiftCalls)
class LiftCallTask final : public Task
{
public:
    LiftCallTask(u32 wheel, s32 stop)
        : mWheel(wheel)
        , mStop(stop)
    {
    }
    std::string Name() const override
    {
        return (mLever ? "Call the lift back with Lever#" : "Bring the lift back with WorkWheel#") + std::to_string(mWheel);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // (a wheel, or a lever: mLever, pulled until the lift comes and stays, LeverNext)
    u32 mWheel;
    s32 mStop;
    std::unique_ptr<Task> mOff;
    s32 mPhase = 0;
    s32 mFrames = 0;
    bool mLever = false;
    s32 mPulls = 0;
    s32 mLastY = -100000;
    s32 mStill = 0;
    TaskStep LeverNext(Bot& bot, const std::string& lastFailed);
};

} // namespace Bot
