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

// Hello, then nothing more until it listens, then follow me at once: the waits between, the Slig and drill and
// falling things to hold for, the line itself.
std::optional<TaskStep> RecruitTask::TalkToAMudokonThatDoesNotFollowYet(Talking& talking)
{
    const Entity*& mud = talking.mMud;
    const bool& plain = talking.mPlain;

    if (plain && !mud->mFollowing)
    {
        if (const std::optional<TaskStep> outcome = WaitForItToListenAfterTheHello(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForItToAnswerTheFollowMe(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = LeaveTheHelloToTheNearestMudokonInAo(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForItToBeBetweenStrokesAtItsWork(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = HoldForTheSligBeforeTheLine(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForADrillAtWorkToBeUpOnTheMudokonsWayToHim(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForQuietForAWordFromALedge(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = TimeTheFollowMeToPassAThingThatFalls(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = LeaveTheFollowMeWhereABlindListenerWouldWalkOffItsFloor(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = SayTheLine(talking))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace Bot
