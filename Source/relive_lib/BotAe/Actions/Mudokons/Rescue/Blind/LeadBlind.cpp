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

// One step of the lead of a blind Mudokon: false with the step in `step`, or true when it is led to the end of its
// way. The phase it is in picks the piece; what each piece is for: Blind/<Piece>.cpp or <Group>.cpp, over it.
bool RescueTask::LeadBlind(Bot& bot, const Entity& mud, const Entity& portal, const std::string& lastFailed, TaskStep& step)
{
    LeadingBlind leadingBlind{bot, mud, portal, lastFailed, step};
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    leadingBlind.mCell = NavGraph::GridStep(mud.mHalf);
    if (const std::optional<bool> outcome = FinishOpeningTheTrapDoorUnderIt(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = FinishTheHelloAndTheFollowMe(leadingBlind))
    {
        return *outcome;
    }
    leadingBlind.mMudNode = Domain::UseNode(nav, mud, nullptr);
    leadingBlind.mMudX = mud.mLive ? mud.mLiveX : mud.CentreX();

    switch (mBlindPhase)
    {
        case eBlindWhereToNext: // where to next
        {
            return WorkOutWhereToLeadItNext(leadingBlind);
        }
        case eBlindAGroupFacingTheirWay: // (AE, saving them, the Brewery's Zulag 7) a group to ride a lift together: all listening and facing their way first
        {
            return WaitForAGroupToListenAndFaceTheirWay(leadingBlind);
        }
        case eBlindASwitchWasFlipped: // a switch on its way flipped
        {
            return WaitForTheSwitchOnItsWayToTakeEffect(leadingBlind);
        }
        case eBlindBringingALift: // bringing a lift on its way to its stop
        case eBlindToWhereItIsToldFrom: // to where it is told to follow from
        {
            return GoToWhereItIsToldFrom(leadingBlind);
        }
        case eBlindWalkingWithIt: // walking: wait is said a cell before where it is to stop
        {
            return WalkAheadOfItAndSayWaitBeforeItsStop(leadingBlind);
        }
        case eBlindWaitingUntilItStands: // until it stands
        case eBlindWaitingUntilItHasFallen: // until it has fallen through and stands
        {
            return WaitUntilItStandsStill(leadingBlind);
        }
        case eBlindOnTheLiftWithIt: // on the lift with it
        {
            return RideTheLiftWithIt(leadingBlind);
        }
        case eBlindOnTheTrapDoor: // on the trap door: open it
        {
            return OpenTheTrapDoorUnderIt(leadingBlind);
        }
        default:
            step = TaskStep::Failed("lost track of the blind Mudokon");
            return false;
    }
}

} // namespace BotAe
