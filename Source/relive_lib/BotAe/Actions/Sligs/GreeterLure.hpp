#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE: a Greeter blown up on a UXB it is kept from by nothing (Domain::GreeterUxb): hung from the ledge over the UXB till
// the Greeter's beam is on him, and up: it comes after him, onto the bomb
class GreeterLureTask final : public Task
{
public:
    GreeterLureTask(u32 greeter, s32 ledge, s32 uxbX)
        : mGreeter(greeter)
        , mLedge(ledge)
        , mUxbX(uxbX)
    {
    }
    ~GreeterLureTask() override;
    std::string Name() const override
    {
        return "Lure Greeter#" + std::to_string(mGreeter) + " onto the UXB at " + std::to_string(mUxbX);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mGreeter;
    s32 mLedge;
    s32 mUxbX;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
    s32 mHangs = 0;
    s32 mAfter = 0;
    bool mHung = false;
};

} // namespace BotAe
