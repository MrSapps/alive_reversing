#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

// A task whose failing is no matter: done either way (AO's pair of Sligs, the first taken over shot by the other)
class AnywayTask final : public Task
{
public:
    explicit AnywayTask(std::unique_ptr<Task> inner)
        : mInner(std::move(inner))
    {
    }
    std::string Name() const override
    {
        return mInner->Name();
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        TaskStep step = mInner->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Done();
        }
        return step;
    }

private:
    std::unique_ptr<Task> mInner;
};

} // namespace BotAe
