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
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace Bot {

// AE, Brewery: at a Brew machine the plan farts from, a Brew left over goes on a Slig awake by where a drop lands (a
// drop the walk will not take): added to the plan as a step.
std::optional<bool> Bot::KillTheSligAwakeWhereAFartDropLands(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    return std::nullopt;
}

} // namespace Bot
