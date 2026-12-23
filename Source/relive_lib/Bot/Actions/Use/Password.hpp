#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

class PasswordTask final : public Task
{
public:
    PasswordTask(u32 sentry, s32 at)
        : mSentry(sentry)
        , mAt(at)
    {
    }
    ~PasswordTask() override;
    std::string Name() const override
    {
        return "Say the password to Sentry #" + std::to_string(mSentry);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSentry;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    // The words still to say, and whether it has stopped listening since they were said (then it gives the password
    // again, and it is said again)
    std::vector<u32> mSay;
    bool mSaid = false;
    bool mHeard = false;
    s32 mWaits = 0;
    s32 mTries = 0;
};

} // namespace Bot
