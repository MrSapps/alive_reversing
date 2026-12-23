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

// Abe before it is his or after it is gone: note it lost, wait, walk to the spot, chant at one that is about, or wait
// for another to come.
std::optional<TaskStep> FlierBombTask::StayAbeUntilAFlyingSligIsAboutAndTakeItOver(Flying& fly)
{
    const FlownAt& flown = *fly.mFlown;

    if (!flown.mLive)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // It was Abe's a moment ago and is gone: how it was lost and who got it, the hop it was lost on, the look for
            // another.
            {"NoteTheFlyingSligLostAndWhoGotIt", &FlierBombTask::NoteTheFlyingSligLostAndWhoGotIt},
            // Wait 45 frames after it is gone; done when nothing is left; fail after nine lost.
            {"WaitAfterItIsGoneAndFinishOrFail", &FlierBombTask::WaitAfterItIsGoneAndFinishOrFail},
            // Not at the spot yet: on to it by the way the plan gave, in a hurry when its own flying Slig is by.
            {"WalkToTheSpotTheFlyingSligIsTakenOverFrom", &FlierBombTask::WalkToTheSpotTheFlyingSligIsTakenOverFrom},
            // Hanging from the hoist or crouched: up first; then settled before the chant.
            {"GetUpFromAHangOrACrouchAndSettle", &FlierBombTask::GetUpFromAHangOrACrouchAndSettle},
            // One on his screen to chant at: chant at it; none: wait for one, and give up when the spawner is off or none comes.
            {"ChantAtAFlyingSligThatIsAboutOrWaitForOne", &FlierBombTask::ChantAtAFlyingSligThatIsAboutOrWaitForOne},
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

