#pragma once

#include "../Ask/AskTypes.hpp"
#include <memory>

// A Slig without its trousers in his hands, from the chant to being himself again: taken over, crawled to its button, the button pressed, let go.
// May know: the body he holds (GameSide::Held), the switch.
namespace BotCore {

class NakedPilot final
{
public:
    // x: of the button; its switch, and what that is once it is pressed
    static std::shared_ptr<Bot::BodyStep> PressIt(s32 x, s32 switchId, s32 value);
};

} // namespace BotCore
