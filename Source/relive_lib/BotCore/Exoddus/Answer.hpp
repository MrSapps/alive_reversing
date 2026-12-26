#pragma once

#include "../Action.hpp"

// A Glukkon answers a voice lock. Nothing is offered yet.
namespace BotCore {

class Answer final
{
public:
    static void Find(const View& view, Offers& offers);
};

} // namespace BotCore
