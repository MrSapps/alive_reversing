#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Rescuing.hpp"

namespace BotAe {

// Looks up the world, the Mudokon, its portal and Abe (fills world, mud, portal, abe).
std::optional<TaskStep> RescueTask::FindTheMudokonAndItsPortal(Rescuing& r)
{
    Bot& bot = r.mBot;

    r.mWorld = &bot.GetWorld();
    const World& world = *r.mWorld;
    r.mMud = world.Find(mMud);
    r.mPortal = world.Find(mPortal);
    r.mAbe = &bot.Abe();
    return std::nullopt;
}

// No such Mudokon or portal: the task fails.
std::optional<TaskStep> RescueTask::FailWhenTheMudokonOrItsPortalIsGone(Rescuing& r)
{
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    if (!mud || !portal)
    {
        return TaskStep::Failed("no such entity");
    }
    return std::nullopt;
}

// The Mudokon is gone (saved or dead): the task is done.
std::optional<TaskStep> RescueTask::FinishWhenTheMudokonIsGone(Rescuing& r)
{
    const Entity*& mud = r.mMud;

    if (mud->mGone)
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

} // namespace BotAe
