#include "Host.hpp"

// One bot for both games: Exoddus' driver is the same Host. What differs between the games is behind the reader (Bot/World/GameSide.hpp).
// Built when Exodus' frozen old bot is not (RELIVE_BOT_EXODUS=OFF), which has its own driver.
std::unique_ptr<IBotDriver> IBotDriver::MakeAe()
{
    return std::make_unique<BotCore::Host>();
}
