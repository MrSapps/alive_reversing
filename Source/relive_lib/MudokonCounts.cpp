#include "MudokonCounts.hpp"
#include "GameType.hpp"
#include "GameObjects/BaseAliveGameObject.hpp"
#include "../AliveLibAE/DDCheat.hpp"
#include "../AliveLibAO/DDCheat.hpp"

namespace Bot {

MudokonCounts MudokonCounts::Read()
{
    MudokonCounts counts;
    const bool ae = GetGameType() == GameType::eAe;
    counts.mKilled = ae ? ::gKilledMudokons : AO::gKilledMudokons;
    counts.mRescued = ae ? ::gRescuedMudokons : AO::gRescuedMudokons;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->Type() != ReliveTypes::eMudokon)
        {
            continue;
        }
        // (the game counts a killed one when its body goes, a while after it was hit)
        const bool alive = pObj->mHealth > FP_FromInteger(0);
        counts.mKilled += alive ? 0 : 1;
        counts.mLive += alive && !pObj->GetDead() ? 1 : 0;
    }
    return counts;
}

} // namespace Bot
