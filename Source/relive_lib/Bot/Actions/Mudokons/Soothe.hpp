#pragma once

#include "../Action.hpp"

// Sorry said to a Mudokon until it is itself again. Nothing is offered yet.
namespace BotCore {

class Soothe final
{
public:
    static void Find(const WorldView& view, PossibleActions& offers);
};

} // namespace BotCore
