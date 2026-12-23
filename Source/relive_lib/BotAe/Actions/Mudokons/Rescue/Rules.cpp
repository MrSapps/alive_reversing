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

// The rules of RescueTask::Next, in the order they run.  The order is the behaviour: a rule that has a step ends the call, one that has none
// lets the next look.  What each is for: Rescue/<Rule>.cpp or <Phase>.cpp, over the rule.
const RescueTask::Rule RescueTask::kRules[] = {
    // MeatForTheParamites: AO: the meat that the Paramites are fed first, played out before anything else.
    // AO, saving them: the rescue the pack was fed for is done: noted, they are at their meat for a while.
    {"NoteThatThePackHasBeenFed", &RescueTask::NoteThatThePackHasBeenFed},
    // AO: the meat for the Paramites of the level he chants from, once begun, is played out first.
    {"FinishFeedingThePackMeat", &RescueTask::FinishFeedingThePackMeat},
    // AO: the same for the meat taken from a sack.
    {"FinishFeedingThePackFromTheSack", &RescueTask::FinishFeedingThePackFromTheSack},

    // KnowWhoIsToBeRescued: Finds the Mudokon and its portal; ends the task when there is nothing to do.
    // Looks up the world, the Mudokon, its portal and Abe (fills world, mud, portal, abe).
    {"FindTheMudokonAndItsPortal", &RescueTask::FindTheMudokonAndItsPortal},
    // No such Mudokon or portal: the task fails.
    {"FailWhenTheMudokonOrItsPortalIsGone", &RescueTask::FailWhenTheMudokonOrItsPortalIsGone},
    // The Mudokon is gone (saved or dead): the task is done.
    {"FinishWhenTheMudokonIsGone", &RescueTask::FinishWhenTheMudokonIsGone},

    // SpecialWaysFirst: Ways of leading it that go before the plain one: by a hoist, a drill, a saw, a chant from where he is.
    // AO: off the portal's screen and back by a hoist up over the screens' edge, played out first.
    {"FinishTheTripOverTheScreensEdgeByAHoist", &RescueTask::FinishTheTripOverTheScreensEdgeByAHoist},
    // AE, killing them: one whose rescue sets a switch goes through the portal, and the log says so.
    {"SayWhyAKilledMudokonIsLedToThePortal", &RescueTask::SayWhyAKilledMudokonIsLedToThePortal},
    // AE, killing them: once it follows him on his floor near him, it is slapped dead there.
    {"SlapTheMudokonDeadWhereItFollowsHim", &RescueTask::SlapTheMudokonDeadWhereItFollowsHim},
    // AE: a ride on a drill, when the way to the portal is by one.
    {"RideTheDrillWithTheMudokon", &RescueTask::RideTheDrillWithTheMudokon},
    // On a floor he cannot get to, on the portal's screen: chanted for from the cell given, and it makes for the portal by
    // itself.
    {"ChantForAMudokonOnAFloorHeCannotGetTo", &RescueTask::ChantForAMudokonOnAFloorHeCannotGetTo},
    // Led only out from under a drill: done once it stands clear of it.
    {"LeadTheMudokonOutFromUnderADrill", &RescueTask::LeadTheMudokonOutFromUnderADrill},
    // A saw between a blind Mudokon and its portal is being stopped: the Mudokon is told to wait.
    {"WaitWhileASawIsTurned", &RescueTask::WaitWhileASawIsTurned},
    // Plays out the task that turns the saw.
    {"TurnTheSawThatNeverRests", &RescueTask::TurnTheSawThatNeverRests},
    // AO: a saw that never rests over its way: led past the near one onto the cells between the two, told to wait, then the
    // switch is turned.
    {"LeadPastASawThatNeverRestsByTheCellsBetween", &RescueTask::LeadPastASawThatNeverRestsByTheCellsBetween},
    // Plays out the task that stops a drill in the way.
    {"StopTheDrillBeforeLeadingOn", &RescueTask::StopTheDrillBeforeLeadingOn},
    // A blind Mudokon: the drills between it and its portal are stopped first.
    {"StopTheDrillsBetweenABlindMudokonAndItsPortal", &RescueTask::StopTheDrillsBetweenABlindMudokonAndItsPortal},

    // LeadingItOn: While it follows him, or is led: standing up, waiting for it, going on past what falls.
    // Crouched on his way where there is no room to stand: the way there knows when he can get up; otherwise he stands up.
    {"StandUpWhenCrouchedWithNoReasonTo", &RescueTask::StandUpWhenCrouchedWithNoReasonTo},
    // A blind Mudokon is led to where it is to wait.
    {"LeadABlindMudokonToItsPlace", &RescueTask::LeadABlindMudokonToItsPlace},
    // AO: notes that it follows him.
    {"NoteThatTheMudokonFollowsHim", &RescueTask::NoteThatTheMudokonFollowsHim},
    // AO: one that was following and is off his screen now comes after him through the gap between the screens: waited for.
    {"WaitForAMudokonThatFollowedHimOffTheScreen", &RescueTask::WaitForAMudokonThatFollowedHimOffTheScreen},
    // AE: not while he is on his way past a thing that falls over and over, or at a fast drill that splits them up.
    {"LeadOnPastAThingThatFallsOrADrillThatSplitsThem", &RescueTask::LeadOnPastAThingThatFallsOrADrillThatSplitsThem},
    // Notes whether a lift is bringing them (fills bringing); once it is brought, they are talked round afresh.
    {"NoteWhetherALiftIsBringingThem", &RescueTask::NoteWhetherALiftIsBringingThem},
    // Notes whether the Mudokon is brought along its own floor by his x (fills byXThere).
    {"NoteWhetherTheyAreBroughtAlongTheirOwnFloorByHisX", &RescueTask::NoteWhetherTheyAreBroughtAlongTheirOwnFloorByHisX},
    // AO: one already on its portal's floor in the reach it runs to an open portal from is not talked to: the chant, from a cell
    // of the floor.
    {"LeaveAMudokonThatRunsToTheOpenPortalByItself", &RescueTask::LeaveAMudokonThatRunsToTheOpenPortalByItself},

    // CallingItAndTellingItToStepOff: Talking it round when it does not follow, and the ways that make it step off a floor.
    // Not with him (yet, or any more): talked round: told from a far cell, led under it, or the talk (recruit) itself (second
    // table: 4 parts).
    {"TalkTheMudokonRound", &RescueTask::TalkTheMudokonRound},
    // The talk is over: its task goes.
    {"LetGoOfTheTalkWhenItIsDone", &RescueTask::LetGoOfTheTalkWhenItIsDone},
    // AO: its way down off the end of its floor lands on another screen: it steps off only when told so there, while it is on his
    // screen (second table).
    {"TellItToStepOffTheEndOfItsFloorWhereItLandsOnAnotherScreen", &RescueTask::TellItToStepOffTheEndOfItsFloorWhereItLandsOnAnotherScreen},
    // AE: it is on a floor above his and won't walk off a drop: farted at from beside it, so that it steps away from him (second
    // table).
    {"FartAtAMudokonThatStaysByItsWheelToMakeItStepOff", &RescueTask::FartAtAMudokonThatStaysByItsWheelToMakeItStepOff},

    // TheStepOfTheWay: Takes the step of the way to the portal and sees to what makes it fail.
    // The step of the way, or of the wary task that goes before it (fills step).
    {"TakeTheNextStepOfTheWay", &RescueTask::TakeTheNextStepOfTheWay},
    // AO: a lead held up by a saw that never rests as its switch is: turned the way that rests by its lever first.
    {"TurnTheSawThatHoldsUpTheLead", &RescueTask::TurnTheSawThatHoldsUpTheLead},
    // AE: off the portal's screen alone and back, a way that went otherwise than planned is tried again.
    {"TryTheWayBackOutOfReachOfTheDovesAgain", &RescueTask::TryTheWayBackOutOfReachOfTheDovesAgain},
    // A step that failed is the answer.
    {"GiveBackAFailedStep", &RescueTask::GiveBackAFailedStep},

    // ThePhase: What is done in each phase of the rescue (mPhase): the switch, one rule for each case.
    // The size of a cell of the floor the Mudokon stands on (fills cell).
    {"NoteTheSizeOfACell", &RescueTask::NoteTheSizeOfACell},
    // Looks at the phase and does what it says: one rule for each phase (second table).
    {"RunThePhaseOfTheRescue", &RescueTask::RunThePhaseOfTheRescue},
};

// One step of the rescue: the first rule that has a step gives it.
TaskStep RescueTask::Next(Bot& bot, const std::string& lastFailed)
{
    Rescuing r{bot, lastFailed};
    for (const Rule& rule : kRules)
    {
        if (const std::optional<TaskStep> step = (this->*rule.mAsk)(r))
        {
            return *step;
        }
    }
    return TaskStep::Failed("the rescue has no step");
}

} // namespace BotAe
