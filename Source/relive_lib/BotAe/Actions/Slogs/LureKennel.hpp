#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A blind Mudokon is called from the wheel's side of it, walks until the wheel stops it, and is told to work
// One task and then another: the first to its end, then the second (a failure of either is the whole's)
// Buttons held a while once, then done (a word said: AO's hello that wakes a Slig asleep on the screen)
// AO: into a Slog kennel's trigger zone as far as the cell mTrigger, and back up at once by the running jump from there to the
// ledge cell mLedge, pulled up (Domain's KennelLure): the Slog it lets out is under the ledge when he is up
class LureKennelTask final : public Task
{
public:
    LureKennelTask(s32 trigger, s32 ledge)
        : mTrigger(trigger)
        , mLedge(ledge)
    {
    }
    std::string Name() const override
    {
        return "Set off the kennel and back up";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mTrigger;
    s32 mLedge;
    // 0 to the trigger cell, 1 the jump, 2 up onto the ledge
    s32 mPhase = 0;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
