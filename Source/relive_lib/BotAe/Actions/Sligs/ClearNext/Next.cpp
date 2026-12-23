#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../SligLock.hpp"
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

// One step of the task: the first piece that has a step gives it. The order is the behaviour; what each piece is for:
// ClearNext/<Piece>.cpp or <Group>.cpp, over it.
TaskStep ClearSligTask::Next(Bot& bot, const std::string& lastFailed)
{
    Clearing clearing{bot, lastFailed};
    const SligAt*& me = clearing.mMe;

    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    clearing.mEntity = mAmbush ? nullptr : world.Find(mEntity);
    const Entity*& entity = clearing.mEntity;
    if (mAmbush)
    {
        if (const std::optional<TaskStep> outcome = FinishWhenTheSligToTakeOverIsDoneWith(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = GoToWhereToChantFromFirst(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = BeginTheChantOfAnAmbush(clearing))
        {
            return *outcome;
        }
    }
    else if (!entity || mGaveUp || mCleared >= 2)
    {
        return mInner->Next(bot, lastFailed);
    }
    if (const std::optional<TaskStep> outcome = LeaveALeverToItsOwnTaskWhenItsGateWouldShutOnTheSligs(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = NoteWhereTheThingIsAndWhichSligIsAbe(clearing))
    {
        return *outcome;
    }
    if (me)
    {
        if (const std::optional<TaskStep> outcome = LetGoOfTheChantWhenInTheSlig(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = FollowTheRaidWhenTheSligIsSentRound(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = ShootTheSlogsOnTheSligsLevelFirst(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = SayTheLockCodeFirstForTheSlogBehindIt(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = RunTheTaskThatSaysTheLockCode(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = GoOnToTheLeverOrTheSligToShoot(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = GoToAShutSligLockNearTheSligThatWokeFirst(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = LetGoOfTheLockOnceItIsOpen(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = RunTheTaskThatSaysTheLockCodeOfTheSligThatWoke(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForTheSligTheOpenLockLetsOut(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WalkOntoAMineOnAFloorItCanGetTo(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WalkIntoTheFlyingMine(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = CallDownTheSlogsOnTheirPlatforms(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = ShootWhatItCanGetAtOnItsFloor(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = KeepAtTheLeverThatDropsSligs(clearing))
        {
            return *outcome;
        }
        mFrames += 20;
        if (mFrames > 600)
        {
            return TaskStep::Failed("the Slig wouldn't burst");
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    if (const std::optional<TaskStep> outcome = BeBackInAbeWhenTheSligIsGone(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GoOnWithTheSortieToTheThing(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FindTheSligThatWatchesTheThing(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = CountOnTheSligNotSeeingHimWhenItsBackIsTurnedLongEnough(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = IgnoreTheSligWhileHeIsUnseen(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = KeepThePowerToGoUnseenForTheLastCellBeforeTheSligsBeat(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TakeASligOverFromWhereItCannotSeeHim(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkToTheSpotToChantFrom(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = StandUpFromACrouch(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GiveUpWhenTheChantTookAGlukkon(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitForTheSligToComeBackOntoTheScreen(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = CountTheChantAndGiveUpWhenItTakesTooLong(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = LookForASligOnHisScreenToTakeOver(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FinishWhenNoSligIsOnHisScreen(clearing))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitForTheBackOfASligOfHisFloorToBeTurned(clearing))
    {
        return *outcome;
    }
    return BeginTheChantAtOnceAfterTheWait(clearing);
}

} // namespace BotAe
