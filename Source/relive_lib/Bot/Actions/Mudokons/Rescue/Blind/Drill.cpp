#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace Bot {
// The Brewery: a drill that runs on its way: hello until it listens, then the follow me timed so that it passes the
// drill as it rises.
std::optional<bool> RescueTask::WaitForTheDrillBeforeTheFollowMe(LeadingBlind& leadingBlind)
{
    const Entity& mud = leadingBlind.mMud;
    Bot& bot = leadingBlind.mBot;
    const World& world = bot.GetWorld();
    return std::nullopt;
}

} // namespace Bot
