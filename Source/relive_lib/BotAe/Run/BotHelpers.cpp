#include "../Bot.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO: a sack of rocks in the path (any kind, hopped into or not)
bool RockSackHere(const World& world)
{
    for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        if (static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eRockSack)
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
