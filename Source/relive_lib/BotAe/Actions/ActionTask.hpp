#pragma once

#include "../Task.hpp"
#include "Action.hpp"

namespace BotAe {

// Lets an Action run where today's Tasks are run (until the planner makes Actions itself)
class ActionTask final : public Task
{
public:
    explicit ActionTask(std::unique_ptr<Action> action);
    std::string Name() const override;
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The task is an ActionTask running an action of this class
    template <class ActionClass>
    static bool Runs(const Task* task)
    {
        const ActionTask* wrapped = dynamic_cast<const ActionTask*>(task);
        return wrapped && dynamic_cast<const ActionClass*>(wrapped->mAction.get()) != nullptr;
    }
    bool IsUsingUpAPower(s32 abeCell) const override;
    bool CutsIn(Bot& bot) override;

private:
    std::unique_ptr<Action> mAction;
};

} // namespace BotAe
