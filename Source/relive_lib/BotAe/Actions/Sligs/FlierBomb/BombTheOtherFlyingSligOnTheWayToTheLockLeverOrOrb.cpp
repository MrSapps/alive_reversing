#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// Another flying Slig on its screen, on the way to a lock, lever or orb: that one bombs the one he flies as soon as
// it faces it.
std::optional<TaskStep> FlierBombTask::BombTheOtherFlyingSligOnTheWayToTheLockLeverOrOrb(Flying& fly)
{
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const Entity*& lock = fly.mLock;

    // Another flying Slig on its screen, on the way to a lock: that one bombs the one he flies as soon as it
    // faces it (CanChase: on the screen shown and facing what he controls; measured in the Barracks' path 7,
    // lost 58 frames after it came up into the other's shaft). So it keeps behind the other, a hundred off at its
    // height, and where there is no getting behind it stays where it is with its own height to the other's;
    // and it throws when its grenade would meet the other on its way (thrown 5 over its point at 5.7 a frame
    // One on the next screen on the way is waited for from this one: it sees and bombs only what is on the screen
    // shown, which is the one of the flying Slig he flies (CanChase). So from a place on this screen where a
    // grenade's flight (FlierFlight::GrenadeAt, followed until it meets a line) comes onto the other's track 70
    // or more away, and thrown when the other will be where the grenade is. The Barracks' path 14: the one of
    // 786 to 1071 over the lever of 214, from over the ledge at 697,1385; met on its own screen it won as
    // often as not.
    if (lock || lever || orb)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // Where the flying Slig is going, across, and the screen it is on.
            {"FindWhereItIsGoingAndWhichScreen", &FlierBombTask::FindWhereItIsGoingAndWhichScreen},
            // The Barracks' path 14 (AE, saving them): the lever 70's moving bomb parked at the end of its track: a grenade at it
            // from the corridor under the block.
            {"BombTheParkedBombsInTheBarracksPathFourteen", &FlierBombTask::BombTheParkedBombsInTheBarracksPathFourteen},
            // The Barracks' path 14 (AE, saving them): lever 70 pulled, the moving bomb let out: through the gap ahead of it, and
            // a grenade at it head on.
            {"InterceptTheMovingBombInTheBarracksPathFourteen", &FlierBombTask::InterceptTheMovingBombInTheBarracksPathFourteen},
            // Another flying Slig on another screen whose track crosses the way: the one to ambush.
            {"FindTheOtherFlyingSligThatCouldBeAmbushed", &FlierBombTask::FindTheOtherFlyingSligThatCouldBeAmbushed},
            // A prey found: the place to wait for it and the way there.
            {"StartTheAmbushOfThePrey", &FlierBombTask::StartTheAmbushOfThePrey},
            // The ambush is done: back the way it came.
            {"GoBackFromTheAmbush", &FlierBombTask::GoBackFromTheAmbush},
            // The prey is gone or moved to another track: the ambush is let go.
            {"LetTheAmbushGoWhenThePreyIsGone", &FlierBombTask::LetTheAmbushGoWhenThePreyIsGone},
            // Waiting for the prey where it will pass, and a grenade at it when it is in the way.
            {"WaitForThePreyAndThrowAtIt", &FlierBombTask::WaitForThePreyAndThrowAtIt},
        };
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

