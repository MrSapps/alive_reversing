#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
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

// One step of the errand of the Slig he is in: the first piece that has a step gives it. The order is the behaviour;
// what each piece is for: ClearLever/<Piece>.cpp or <Group>.cpp, over it.
TaskStep ClearSligTask::LeverStep(Bot& bot, const SligAt& me)
{
    Stepping stepping{bot, me};
    const bool& left = stepping.mLeft;
    bool& runOff = stepping.mRunOff;

    // The Slig he is in walked to the lever by its floors, lifts and drops (Domain::SligWays), what is on its floor in
    // front of it shot on the way (Scrabania's path 7: "kill the sleeping Slig"), the lever pulled where it stands by it
    // (the action button, Slig::Motion's lever pull, AO), and then as an ambush: what else is on its floor shot, burst.
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    stepping.mLever = mLever != 0 ? world.Find(mLever - 1) : nullptr;
    stepping.mTarget = mLever == 0 && mShootSlig != 0 ? world.Find(mShootSlig - 1) : nullptr;
    if (const std::optional<TaskStep> outcome = CountTheFrameAndFindTheSligToShoot(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GoOnToTheSecondLever(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FailWhenTheLeverCannotBeGotTo(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = EndTheErrandAtTheLever(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = EndTheLiftRideBack(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = ShootTheNextSligOfTheFloor(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GoOnToTheSecondSligToShoot(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = RideTheLiftBackToWhereAbeIs(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = EndTheErrandWhenTheOtherSligIsShot(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GiveUpOnASlogThatIsNotAboutToSetOnTheOther(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = SetASlogOnTheOtherSlig(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = ShootAFullSizeSligFromBehindFromAHalfScaleFloor(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = ShootTheSligsOnItsFloor(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = ShootTheSlogsThatComeAtIt(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = KeepTheWayHeldWhileALiftRides(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhichCellToWalkTo(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkToTheSideOfTheLeverItCanGetTo(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkToTheEndOfTheLeverAwayFromItsKennel(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkToWhereTheErrandIsDone(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkToTheFloorOfAnotherSligToShootItOnTheWay(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitWhenThereIsNoCellToWalkTo(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = PullTheLeverFromWhereItAlreadyStands(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TurnAndPullAtTheEndOfTheWay(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FindTheWayOn(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FindTheFirstStepOfTheWayThatIsNotDone(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = NowAndThenSayWhereTheSligIs(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = StepOntoALiftAndHoldTheWay(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FindHowFarThisWalkGoes(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhichWayItGoes(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = StopWhenTheWalkIsDone(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutHowTheLastStepsAreTaken(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitForAMeatSawToBeUp(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = HoldFacingAKennelAheadWhileItLetsSlogsOut(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TakeASingleStep(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TakeAStepOntoALiftOrToTheLastCell(stepping))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = RunOffALedgesEndWhereAMineWouldCatchAWalk(stepping))
    {
        return *outcome;
    }
    return TaskStep::Do(Prim::Wait(2, static_cast<u32>(left ? Btn::eLeft : Btn::eRight) | (runOff ? static_cast<u32>(Btn::eRun) : 0u)));
}

} // namespace BotAe
