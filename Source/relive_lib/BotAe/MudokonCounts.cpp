#include "MudokonCounts.hpp"
#include "GameType.hpp"
#include "GameObjects/BaseAliveGameObject.hpp"
#include "../AliveLibAE/DDCheat.hpp"
#include "../AliveLibAO/DDCheat.hpp"

namespace BotAe {

MudokonCounts MudokonCounts::Read()
{
    MudokonCounts counts;
    const bool ae = GetGameType() == GameType::eAe;
    counts.mKilled = ae ? ::gKilledMudokons : AO::gKilledMudokons;
    counts.mRescued = ae ? ::gRescuedMudokons : AO::gRescuedMudokons;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eMudokon && !pObj->GetDead())
        {
            counts.mLive++;
        }
    }
    return counts;
}

} // namespace BotAe
