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
#include "../../Actions/Sligs/Hide.hpp"
#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../BotHelpers.hpp"
#include "../../World/NavGraphHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "UpdateNotes.hpp"

namespace Bot {

// AE, saving Mudokons: a Mudokon given up on that dies (by Fleeches, or off his screen in a fight of Mudokons) is no
// failure to go back from.
void Bot::FindWhetherAMudokonGivenUpOnDied(UpdateNotes& notes)
{
    // (AE, saving them: a Mudokon given up on that dies (by Fleeches let out in a secret left to them) is no failure:
    // going back for it led to the same each time, for good. The Mudanchee hub's Secret 13.)
    bool givenUpDied = false;
    notes.mGivenUpDied = givenUpDied;
}

} // namespace Bot
