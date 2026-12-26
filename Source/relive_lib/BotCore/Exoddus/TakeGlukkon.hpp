#pragma once

#include "../Action.hpp"

// A Glukkon taken over. Nothing is offered yet.
namespace BotCore {

class TakeGlukkon final
{
public:
    static void Find(const View& view, Offers& offers);
};

} // namespace BotCore
