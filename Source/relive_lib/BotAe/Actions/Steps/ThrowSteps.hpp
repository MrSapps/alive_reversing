#pragma once

#include "../Action.hpp"

// What every throw out of his hand starts with: facing the way of the throw, standing up from his knees where the throw is made standing
// (thrown crouched it goes a cell or two), and being still. Then the thing is taken in hand (Throw::TakeInHand) and let go (Throw::LetGo).
namespace BotAe {

class ThrowSteps final
{
public:
    static bool IsReady(const WorldView& world, bool facesLeft, bool standsUpFirst);
    // The first of: turn, stand up, wait for stillness
    static Step GetReady(const WorldView& world, bool facesLeft, bool standsUpFirst);
};

} // namespace BotAe
