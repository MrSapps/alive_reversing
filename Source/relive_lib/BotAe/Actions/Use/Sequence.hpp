#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

class SequenceTask final : public Task
{
public:
    SequenceTask(std::string name, std::unique_ptr<Task> first, std::unique_ptr<Task> second)
        : mName(std::move(name))
        , mFirst(std::move(first))
        , mSecond(std::move(second))
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        if (mFirst)
        {
            const TaskStep step = mFirst->Next(bot, lastFailed);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            mFirst.reset();
        }
        return mSecond->Next(bot, lastFailed);
    }
    // The first of the two while it is still at it, or null
    const Task* First() const
    {
        return mFirst.get();
    }

private:
    std::string mName;
    std::unique_ptr<Task> mFirst;
    std::unique_ptr<Task> mSecond;
};

} // namespace BotAe
