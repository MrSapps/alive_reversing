#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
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

namespace BotAe {

// One step of getting over the Scrab's floor: the first piece that has a step gives it. The order is the behaviour;
// what each piece is for: WaryNext/<Piece>.cpp or <Group>.cpp, over it.
TaskStep ScrabWaryTask::Next(Bot& bot, const std::string& lastFailed)
{
    Waiting waiting{bot, lastFailed};
    Stint& planned = waiting.mPlanned;

    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (const std::optional<TaskStep> outcome = FinishWithTheThingHeUsedToGetThere(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = RunTheLureOfAScrabThatIsNotOnHisScreen(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = KeepWalkingTheWayAlreadyBegun(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TeaseTheScrabOverFromTheLedge(waiting))
    {
        return *outcome;
    }
    waiting.mCur = bot.AbeNode();
    if (const std::optional<TaskStep> outcome = WaitWhenHeIsNotAtAnyPlace(waiting))
    {
        return *outcome;
    }
    waiting.mHot = Hot(bot);
    if (const std::optional<TaskStep> outcome = ChantHisBirdPortalOpenFirst(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = NoteThatHeIsOffTheScrabsFloor(waiting))
    {
        return *outcome;
    }
    waiting.mEntity = mEntity ? world.Find(mEntity) : nullptr;
    if (const std::optional<TaskStep> outcome = FailWhenTheThingHeGoesForIsGone(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FinishWhenHeHasGotThereAndIsOutOfItsSight(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = LookForATeleporterAwayFromFleechesAtHisHeels(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = HoldAtTheLedgesEndWhileTheScrabIsAtTheLanding(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkOntoTheTeleporterAfterTheDrop(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = RunOnOutOfTheTeleporter(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = PlanTheWayOverTheScrabsFloor(waiting))
    {
        return *outcome;
    }
    const Stint& stint = planned;
    if (const std::optional<TaskStep> outcome = WhenNoWayOverItsFloorIsFound(waiting))
    {
        return *outcome;
    }
    mFoundAt = static_cast<s32>(bot.Abe().mFrame);
    waiting.mTarget = stint.mTarget;
    if (const std::optional<TaskStep> outcome = WalkToWhereTheRunUpOfAHopBegins(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TurnTheWayOfTheJumpBeforeTheWait(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = SetOffAtOnceWhenNoneOfItsFloorIsOnTheWay(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkToTheTrapDoorItIsUsedFrom(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = RunAndJumpAsOneOverItsFloorWithTheScrabNear(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkToWhereTheWayOverItsFloorStarts(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitForTheScrabToBeFarEnoughOffAndSetOut(waiting))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GoOnToWhereTheWayLeavesItsFloor(waiting))
    {
        return *outcome;
    }
    return SetOffAlongTheWay(waiting);
}

} // namespace BotAe
