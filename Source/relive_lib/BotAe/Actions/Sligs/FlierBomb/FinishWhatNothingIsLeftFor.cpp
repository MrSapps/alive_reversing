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

// When nothing is left for it: the errands that go on, the plan's next step, the burst.
std::optional<TaskStep> FlierBombTask::FinishWhatNothingIsLeftFor(Flying& fly)
{
    const bool& nothingLeft = fly.mNothingLeft;

    if (nothingLeft || mPhase == 3)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // Zulag 2: Lever#2002 is pulled, on to the lever after.
            {"GoOnFromLever2002ToTheLeverAfterInZulagTwo", &FlierBombTask::GoOnFromLever2002ToTheLeverAfterInZulagTwo},
            // Zulag 2: the mines are got, on to the lever (and Lever#2002 on the way).
            {"GoOnFromTheMinesToTheLeverInZulagTwo", &FlierBombTask::GoOnFromTheMinesToTheLeverInZulagTwo},
            // A pen's lever is pulled: its Mudokon is waited for to drop before the flying Slig is burst.
            {"WaitForAPensMudokonToDropOnceItsLeverIsPulled", &FlierBombTask::WaitForAPensMudokonToDropOnceItsLeverIsPulled},
            // Zulag 2: #2005's lever pulled, on to Lever#2002 before it is burst.
            {"GoOnToLever2002BeforeItIsBurstInZulagTwo", &FlierBombTask::GoOnToLever2002BeforeItIsBurstInZulagTwo},
            // Zulag 2: Lever#2002 pulled, on to the Sligs over the portal for the pair.
            {"GoOnToTheSligsOverThePortalAfterLever2002InZulagTwo", &FlierBombTask::GoOnToTheSligsOverThePortalAfterLever2002InZulagTwo},
            // Saving them: kept only when the plan's very next step is its own; otherwise the flight is done.
            {"FinishWhenThePlansNextStepIsItsOwn", &FlierBombTask::FinishWhenThePlansNextStepIsItsOwn},
            // The Barracks: burst by a security orb on the screen of a bird portal it can get to.
            {"GoOnToASecurityOrbByABirdPortalInTheBarracks", &FlierBombTask::GoOnToASecurityOrbByABirdPortalInTheBarracks},
            // After a grenade at the orb the chant is held a while for the other flying Slig about; then the flying Slig is burst
            // by the chant.
            {"HoldTheChantForTheOtherFlyingSligThenBurstByIt", &FlierBombTask::HoldTheChantForTheOtherFlyingSligThenBurstByIt},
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

