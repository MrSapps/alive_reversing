#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// One step of getting the Mudokon to follow: the first piece that has a step gives it. The order is the behaviour;
// what each piece is for: RecruitNext/<Piece>.cpp or <Group>.cpp, over it.
TaskStep RecruitTask::Next(Bot& bot, const std::string& lastFailed)
{
    Talking talking{bot, lastFailed};
    s32& altLine = talking.mAltLine;

    talking.mMud = bot.GetWorld().Find(mMud);
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    if (const std::optional<TaskStep> outcome = FailWhenThereIsNoSuchMudokon(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GoOnWithTurningTheUxbOff(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FailWhenTheMudokonIsGone(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FailAfterTwentyPressesThatCameToNothing(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FinishWhenItFollowsHimAlready(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkBackFromASleepingSligBeforeTheSlap(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FinishWhenTheHelloIsListenedToAlready(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FinishWhenNoOneIsAngry(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = StandUpWhenHeIsCrouchedByTheMudokonForNoReason(talking))
    {
        return *outcome;
    }
    talking.mStep = {};
    if (const std::optional<TaskStep> outcome = HoldForTheSligBeforeTheFirstWord(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = HoldInCoverForTheLineToBeSaid(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkTheWayAlreadyBegunToTheMudokon(talking))
    {
        return *outcome;
    }
    const NavGraph& nav = bot.Nav();
    talking.mCell = NavGraph::GridStep(mud->mHalf);
    talking.mMudNode = Domain::UseNode(nav, *mud, nullptr);
    const s32& mudNode = talking.mMudNode;
    if (const std::optional<TaskStep> outcome = WaitWhenTheMudokonIsOnNoFloor(talking))
    {
        return *outcome;
    }
    talking.mDx = std::abs((mud->mLive ? mud->mLiveX : mud->CentreX()) - abe.mX);
    talking.mAbeNode = bot.AbeNode();
    const s32& abeNode = talking.mAbeNode;
    if (const std::optional<TaskStep> outcome = LookForTheFloorLevelWithItAcrossATrapDoor(talking))
    {
        return *outcome;
    }
    talking.mSameFloor = abeNode >= 0 && (nav.Nodes()[abeNode].mLine == nav.Nodes()[mudNode].mLine || (altLine >= 0 && nav.Nodes()[abeNode].mLine == altLine));

    if (const std::optional<TaskStep> outcome = WorkOutHowNearToTheMudokonHeTalksFrom(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TellASadOneFromTheNextCellAcrossTheTrapDoors(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = TalkFromFurtherOffWhereNoCellNearIsToBeGotTo(talking))
    {
        return *outcome;
    }
    // (AO: the side and distance AoHelloBlocker found it the nearest from, below)
    talking.mSide = mSide != 0 ? mSide : mAoSide;
    if (const std::optional<TaskStep> outcome = TalkFromTheCellTheHelloBlockerWasClearedFrom(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhetherHeIsOnTheWrongSideOrOnAnotherScreen(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhichCellsHeCanGetToAndHowFarOffADrillAllowsHimToTalk(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhetherAThingThatFallsIsByTheMudokon(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhetherAThingThatFallsOrADrillIsOverHim(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhetherTheDovesOfABirdPortalAreNear(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhetherHeIsCrouchedInATunnel(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhetherHeIsOutOfCoverFromTheBackgroundSligs(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WorkOutWhetherHeIsAtTheCellTheHelloBlockerWasClearedFrom(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GoNearTheMudokonWhereHeCanTalkToIt(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitForTheMudokonToComeIntoView(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitUntilHeIsStillInAMotionOfHisOwn(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = GetOutFromUnderAThingThatFallsOverAndOver(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FaceTheMudokonForTheHello(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = ChantToCureASickMudokon(talking))
    {
        return *outcome;
    }
    // Brain_4_ListeningToAbe: it has stood up and waits to be told what to do
    talking.mListening = mud->mState / 100 == 4;
    talking.mPlain = mud->mMood == MudMood::eNormal || (mud->mMood == MudMood::eWired && !mCalm);
    if (const std::optional<TaskStep> outcome = TalkToAMudokonThatDoesNotFollowYet(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = HoldForTheSligBeforeALineToAFollowerOrAnUpsetOne(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = FailWhenItWillNotFollow(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitForTheAnswerOfTheLineJustSaid(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WaitForTheTrapDoorsOfAnAngryWorkersLeverToBeShut(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = SayHelloToAMudokonThatIsNotAngry(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = WalkUpToASadOneForTheSorry(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = SaySorryToASadOne(talking))
    {
        return *outcome;
    }
    if (const std::optional<TaskStep> outcome = SlapAWiredOne(talking))
    {
        return *outcome;
    }
    mSaidHello = false;
    return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
}

} // namespace Bot
