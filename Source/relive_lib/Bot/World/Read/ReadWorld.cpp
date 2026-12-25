#include "../GameViewHelpers.hpp"
#include "../GameSide.hpp"

namespace Bot {

// One read of the game, once a frame, into the bot's World, by the pieces of the game that runs (GameSide::ReadWorld: Ao/AoSide.cpp, Ae/AeSide.cpp).
void GameView::ReadWorld(BaseMap& map, World& world)
{
    BinaryPath* pPath = map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath));
    if (!pPath)
    {
        return;
    }
    Reading reading{map, world, pPath};
    GameSide::Now().ReadWorld(reading);
}

} // namespace Bot
