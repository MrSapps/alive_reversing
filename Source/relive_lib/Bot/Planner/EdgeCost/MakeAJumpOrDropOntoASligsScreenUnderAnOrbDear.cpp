#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Moves/GoTo.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "EdgeRules.hpp"

namespace Bot {

// AE: a jump or a drop onto a screen where a Slig is awake under a security orb is dear (+4000) where a quiet way
// down is near.
std::optional<s32> EdgeRules::MakeAJumpOrDropOntoASligsScreenUnderAnOrbDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    return std::nullopt;
}

} // namespace Bot
