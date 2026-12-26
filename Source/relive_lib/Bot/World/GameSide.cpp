#include "GameSide.hpp"
#include "../../GameType.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include <algorithm>

namespace Bot {

const GameSide& AoGameSide(); // Ao/AoSide.cpp
const GameSide& AeGameSide(); // Ae/AeSide.cpp

// The one place the bot asks which game runs
const GameSide& GameSide::Now()
{
    return GetGameType() == GameType::eAe ? AeGameSide() : AoGameSide();
}

std::vector<Guid> GameSide::LooseAfterHim() const
{
    std::vector<Guid> loose;
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj != sControlledCharacter && IsLooseAfterHim(*pObj))
        {
            loose.push_back(pObj->mBaseGameObjectId);
        }
    }
    std::sort(loose.begin(), loose.end());
    return loose;
}

} // namespace Bot
