#include "ActionTask.hpp"

namespace BotAe {

ActionTask::ActionTask(std::unique_ptr<Action> action)
    : mAction(std::move(action))
{
}

std::string ActionTask::Name() const
{
    return mAction->Name();
}

bool ActionTask::IsUsingUpAPower(s32 abeCell) const
{
    return mAction->IsUsingUpAPower(abeCell);
}

bool ActionTask::CutsIn(Bot& bot)
{
    return mAction->WantsTheMoveInProgressStopped(WorldView(bot));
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

} // namespace BotAe
