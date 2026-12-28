#include "GameSide.hpp"
#include "../../GameType.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include <algorithm>
#include <cstdlib>

namespace Bot {

const GameSide& AoGameSide(); // Ao/AoSide.cpp
const GameSide& AeGameSide(); // Ae/AeSide.cpp

// The one place the bot asks which game runs
const GameSide& GameSide::Now()
{
    return GetGameType() == GameType::eAe ? AeGameSide() : AoGameSide();
}

// A Slog that has no TLV of its own goes by its own id: it is a kennel's
Guid GameSide::MakerOf(ReliveTypes type, const Guid& id, const Guid& tlvId) const
{
    const BaseAliveGameObject* slog = nullptr;
    for (s32 i = 0; type == ReliveTypes::eSlog && tlvId == id && i < gBaseAliveGameObjects->Size(); i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        slog = pObj && pObj->mBaseGameObjectId == id ? pObj : slog;
    }
    const std::vector<KennelNow> about = slog ? KennelsAbout() : std::vector<KennelNow>();
    const auto away = [slog](const KennelNow& kennel) { return std::abs(kennel.mX - FP_GetExponent(slog->mXPos)); };
    const auto made = std::min_element(about.begin(), about.end(), [&away](const KennelNow& a, const KennelNow& b) { return away(a) < away(b); });
    return made == about.end() ? tlvId : made->mTlv;
}

} // namespace Bot
