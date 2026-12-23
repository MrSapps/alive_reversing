#pragma once

#include "../Task.hpp"
#include "Facts.hpp"
#include <memory>
#include <string>

namespace Bot {

// How often the new actions took a case and how often the old task did (the bot's report ends with it)
class ActionUse final
{
public:
    enum class Kind : u8
    {
        ePullLever,
        eReadStone,
        ePickUp,
        eCount,
    };
    void Count(Kind kind, bool newAction);
    std::string Line() const;

private:
    s32 mNew[static_cast<std::size_t>(Kind::eCount)] = {};
    s32 mOld[static_cast<std::size_t>(Kind::eCount)] = {};
};

// Everything that is there only because the old tasks still live beside the new actions: which cases they take, the old wording of
// the log. No action file mentions it. The whole of it goes when the old tasks do.
namespace Bridge {

// Use thing `entity` until its switch is `want`; fixedSide: 1 to use it from its right. Null: the old task takes the case.
std::unique_ptr<Task> ForUse(Bot& bot, u32 entity, s32 want, s32 fixedSide);
// Pick up the rock lying on cell `cell`. Null: the old task takes the case.
std::unique_ptr<Task> ForPickUp(Bot& bot, Cell cell);

// What the old tasks' log said
std::string TaskName(const std::string& action, u32 subject);
std::string NoEffect(const Facts& changes);
std::string NoWay(const Facts& changes);

} // namespace Bridge
} // namespace Bot
