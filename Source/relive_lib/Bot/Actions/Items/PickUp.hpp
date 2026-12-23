#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// Say a sentry's password back to it (Domain::Sentries): at the cell mAt out of its reach, wait for it to listen,
// say it word by word, and wait for it to be gone
// To the cell `at`, on a rock lying there, and down: he has it (Domain: ePickUp)
class PickUpTask final : public Task
{
public:
    explicit PickUpTask(s32 at)
        : mAt(at)
    {
    }
    ~PickUpTask() override;
    std::string Name() const override
    {
        return "Pick up the rock at cell " + std::to_string(mAt);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    s32 mRocksBefore = -1;
    s32 mTries = 0;
    // AO: the cell beside a rock under a low ceiling it is picked up from (-2: not looked for yet)
    s32 mBeside = -2;
};

} // namespace Bot
