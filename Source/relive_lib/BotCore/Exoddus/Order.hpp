#pragma once

#include "../Action.hpp"

// A Glukkon has a Slig pull a lever or work a lift. Nothing is offered yet.
namespace BotCore {

class Order final
{
public:
    static void Find(const View& view, Offers& offers);
};

} // namespace BotCore
