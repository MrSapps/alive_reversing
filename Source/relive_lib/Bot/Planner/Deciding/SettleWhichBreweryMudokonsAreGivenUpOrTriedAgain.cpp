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

// AE, Brewery: the first path's two angry workers are left once their rescue is spent (out by the way a run to the
// ending takes); where none is left to go for but some could be with the rules eased, a few more tries (every 5,000
// frames at most) before the way out.
std::optional<bool> Bot::SettleWhichBreweryMudokonsAreGivenUpOrTriedAgain(Replanning& re)
{
    BaseMap& map = re.mMap;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;

    // (AE, saving them, the Brewery: Zulag 1's two angry workers, once their rescue is spent (GiveUpZulagOne), are left, and
    // the path is got out of as a run to the ending does it, by the Glukkon to the exit. Their rescue needs the guide's three
    // Glukkons, the lift and a Slig at the lever of 157; planned for with no bound, they had him die hundreds of times and end
    // STUCK in the path.)
    return std::nullopt;
}

} // namespace Bot
