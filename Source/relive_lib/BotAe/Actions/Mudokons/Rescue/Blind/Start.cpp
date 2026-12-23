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

namespace BotAe {

// The lever or ring used to open the trap door under it: its steps are given until it is done; then it waits for the
// Mudokon to fall through.
std::optional<bool> RescueTask::FinishOpeningTheTrapDoorUnderIt(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const std::string& lastFailed = leadingBlind.mLastFailed;

    if (mUse)
    {
        step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return false;
        }
        mUse.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            step = TaskStep::Failed("couldn't open the trap door under the Mudokon: " + step.mWhy, step);
            return false;
        }
        mBlindPhase = eBlindWaitingUntilItHasFallen;
        mBlindWaits = 0;
    }
    return std::nullopt;
}

// The hello and the follow me being said to it (every blind one of its screen is led with it): its steps are given
// until they are said; then on to walking with it, or to a group to wait for, or to where it is told from.
std::optional<bool> RescueTask::FinishTheHelloAndTheFollowMe(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const std::string& lastFailed = leadingBlind.mLastFailed;

    if (mRecruit)
    {
        // (every blind one of its screen led with it: BlindEscortTask)
        if (mAllHear)
        {
            mRecruit->SetAll(true);
        }
        step = mRecruit->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return false;
        }
        mRecruit.reset();
        mBlindPhase = eBlindWalkingWithIt;
        mBlindWaits = 0;
        // (the all o' ya said to a group before its follow me: on to wait for them all to face their way, ZulagSevenGroupRide)
        if (mBlindFaceHelloing)
        {
            mBlindFaceHelloing = false;
            mBlindPhase = eBlindAGroupFacingTheirWay;
        }
        // (it listens to the hello said from elsewhere: the follow me from where it was to be told from)
        if (mBlindHelloing)
        {
            mBlindHelloing = false;
            mBlindHello = -1;
            mGo = GoToNode(mBlindTalk);
            mBlindPhase = eBlindToWhereItIsToldFrom;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
