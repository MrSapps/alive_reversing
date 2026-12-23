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

// Up (or down) to where it throws from, and thrown the moment it is there.
std::optional<TaskStep> FlierBombTask::RiseAndThrow(Flying& fly)
{

    if (mState == FlierStage::eRiseAndThrow)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // Where it throws from, across.
            {"FindWhereItThrowsFrom", &FlierBombTask::FindWhereItThrowsFrom},
            // In the lock's box and at rest: it says Hi, and then the code back to it.
            {"SayHiAndTheCodeAtTheLock", &FlierBombTask::SayHiAndTheCodeAtTheLock},
            // AE, saving them: the orb is blown up by the flying Slig's grenade, from beside it and over it, never from under it.
            {"BlowUpTheOrbWithAGrenadeInAE", &FlierBombTask::BlowUpTheOrbWithAGrenadeInAE},
            // Under the orb, within its blast: burst; with another flying Slig about, the chant is held until it is in the blast.
            {"BurstUnderTheOrb", &FlierBombTask::BurstUnderTheOrb},
            // At rest at the lever: the action button, turned the right way.
            {"PullTheLever", &FlierBombTask::PullTheLever},
            // At the height and the place, facing the right way: thrown, once the Slig is where it will be when it comes down.
            {"ThrowTheGrenadeWhenItIsThere", &FlierBombTask::ThrowTheGrenadeWhenItIsThere},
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

