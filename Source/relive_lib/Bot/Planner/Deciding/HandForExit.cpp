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
#include "../../../data_conversion/relive_tlvs.hpp"


namespace Bot {
// Whether a Mudokon is kept as it is for a switch that a way out of the path needs
bool Bot::HandForExit(const Domain& domain, const Goap::Fact& goal)
{
// (AE, saving them, the Brewery: a hand of the wheels whose switch a way out of the path needs, while that switch is
// still off, is kept as it is whatever else seems to give that switch: by all of the path's actions, kept out of the
// plan or not. Zulag 10: the only way out is door 2037,1180, which needs sw205, the wheels of SwitchLogic#15009,
// worked with #16003 and #16004, or with #16005 and #11000 with sw62 off, whose Lever#4000 is under its own drill
// ("the drill leaves no time to get through"). #16003 and #16004 were saved first, the wheels could no longer be
// worked, STUCK at 512,880, nec/smg33. The walkthrough: "take them right to the wheels first and Work them all at
// once, then bring them back down the lift and right to the bird portal".)
    const Goap::Fact asItIs{goal.mKey, 0};
    return false;
}

} // namespace Bot
