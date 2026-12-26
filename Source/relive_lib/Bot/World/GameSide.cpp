#include "GameSide.hpp"
#include "../../GameType.hpp"

namespace Bot {

const GameSide& AoGameSide(); // Ao/AoSide.cpp
const GameSide& AeGameSide(); // Ae/AeSide.cpp

// The one place the bot asks which game runs
const GameSide& GameSide::Now()
{
    return GetGameType() == GameType::eAe ? AeGameSide() : AoGameSide();
}

} // namespace Bot
