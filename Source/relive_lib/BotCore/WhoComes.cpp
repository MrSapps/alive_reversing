#include "WhoComes.hpp"
#include "../GameObjects/BaseAliveGameObject.hpp"
#include "../Bot/NavGraph.hpp"
#include <cstdlib>

namespace BotCore {

static bool RunsAfterPeople(ReliveTypes type)
{
    return type == ReliveTypes::eScrab || type == ReliveTypes::eSlog || type == ReliveTypes::eParamite;
}

bool WhoComes::Within(s32 x, s32 y, bool half, bool fromTheLeft, s32 cells)
{
    const s32 grid = Bot::NavGraph::GridStep(half);
    const s32 objects = gBaseAliveGameObjects ? gBaseAliveGameObjects->Size() : 0; // (a table world has no game)
    for (s32 i = 0; i < objects; i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || !RunsAfterPeople(pObj->Type()) || pObj->mHealth <= FP_FromInteger(0) || (pObj->GetSpriteScale() != FP_FromInteger(1)) != half)
        {
            continue;
        }
        const s32 ahead = (FP_GetExponent(pObj->mXPos) - x) * (fromTheLeft ? -1 : 1);
        const bool towards = fromTheLeft ? pObj->mVelX > FP_FromInteger(0) : pObj->mVelX < FP_FromInteger(0);
        if (towards && ahead > 0 && ahead <= cells * grid && std::abs(FP_GetExponent(pObj->mYPos) - y) < grid)
        {
            return true;
        }
    }
    return false;
}

} // namespace BotCore
