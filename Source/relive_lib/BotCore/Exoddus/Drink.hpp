#pragma once

#include "../Action.hpp"

// A brew from a machine: his fart is one he can steer then. Nothing is offered yet.
namespace BotCore {

class Drink final
{
public:
    static void Find(const View& view, Offers& offers);
};

} // namespace BotCore
