#include "ActionTask.hpp"

namespace Bot {

ActionTask::ActionTask(std::unique_ptr<Action> action)
    : mAction(std::move(action))
{
}

std::string ActionTask::Name() const
{
    return mAction->Name();
}

TaskStep ActionTask::Next(Bot& bot, const std::string& lastFailed)
{
    ActionContext context(bot, lastFailed);
    const Step step = mAction->Next(context);
    switch (step.mKind)
    {
        case Step::Kind::ePlay:
            return TaskStep::Do(step.mMove);
        case Step::Kind::eFailed:
            return TaskStep::Failed(step.mText, step.mWhy, step.mFlags);
        case Step::Kind::eDone:
            break;
    }
    return TaskStep::Done();
}

} // namespace Bot
