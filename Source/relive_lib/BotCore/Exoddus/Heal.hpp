#pragma once

#include "../Action.hpp"

// The healing chant on the screen of the sick. Nothing is offered yet.
namespace BotCore {

class Heal final
{
public:
    static void Find(const View& view, Offers& offers);
};

} // namespace BotCore
