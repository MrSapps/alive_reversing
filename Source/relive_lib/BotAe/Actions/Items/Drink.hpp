#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A Brew drunk at the machine, to have the fart it gives somewhere else
class DrinkTask final : public Task
{
public:
    explicit DrinkTask(u32 brew)
        : mBrew(brew)
    {
    }
    ~DrinkTask() override;
    std::string Name() const override
    {
        return "Drink at #" + std::to_string(mBrew);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mBrew;
    s32 mDrinks = 0;
    s32 mOutWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
