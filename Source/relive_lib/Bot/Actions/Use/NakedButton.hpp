#pragma once

#include "../Action.hpp"

// A Slig without its trousers at its button. Nothing is offered yet.
namespace BotCore {

class NakedButton final
{
public:
    static void Find(const WorldView& view, PossibleActions& offers);
};

} // namespace BotCore
