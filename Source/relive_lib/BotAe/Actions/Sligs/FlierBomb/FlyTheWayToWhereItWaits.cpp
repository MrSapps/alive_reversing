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

// Flying the way to where it waits, a corner at a time.
std::optional<TaskStep> FlierBombTask::FlyTheWayToWhereItWaits(Flying& fly)
{

    if (mState == FlierStage::eFlyThere)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // The corner it flies to (the last is where it waits); reached, the next.
            {"FindTheNextCornerAndGoOnWhenItIsReached", &FlierBombTask::FindTheNextCornerAndGoOnWhenItIsReached},
            // On the last leg the frames of the leg are counted from the start.
            {"TimeTheRunInToTheWait", &FlierBombTask::TimeTheRunInToTheWait},
            // Zulag 2 (AE, saving them): an electric wall on its leg that the zone turns on and off: held short of it until it
            // has just gone off.
            {"HoldShortOfZulagTwosElectricWall", &FlierBombTask::HoldShortOfZulagTwosElectricWall},
            // The run in has gone on for 90 frames: it has arrived.
            {"GiveUpTheRunInAfter90Frames", &FlierBombTask::GiveUpTheRunInAfter90Frames},
            // At rest where it waits: arrived.
            {"ArriveWhereItWaits", &FlierBombTask::ArriveWhereItWaits},
            // The frames the Sligs of the background have been seen for, and what each is seen to shoot at.
            {"KeepTheClockOfTheSligsOfTheBackground", &FlierBombTask::KeepTheClockOfTheSligsOfTheBackground},
            // Covered from the Sligs of the background, and watched by them: not yet known.
            {"NoteWhetherItIsCoveredAndWatched", &FlierBombTask::NoteWhetherItIsCoveredAndWatched},
            // Its box as it is seen; the cover and the faces of the Sligs; how to cross a screen with a Slig of the background.
            {"CrossAScreenWithASligOfTheBackground", &FlierBombTask::CrossAScreenWithASligOfTheBackground},
            // Off every Slig's level now, the next leg is not begun while it leads onto the level of one that faces this way.
            {"WaitForASligsBackBeforeTheNextLeg", &FlierBombTask::WaitForASligsBackBeforeTheNextLeg},
            // Held at the same place a third time: off another way for a bit.
            {"TurnBackOnceHeldAtTheSamePlaceAThirdTime", &FlierBombTask::TurnBackOnceHeldAtTheSamePlaceAThirdTime},
            // Not moving: counted, and told when it is stuck.
            {"NoteWhetherItIsStuck", &FlierBombTask::NoteWhetherItIsStuck},
            // Stuck: a nudge; otherwise steered to the corner.
            {"UnstickAndSteerToTheCorner", &FlierBombTask::UnstickAndSteerToTheCorner},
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

