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

// How to cross a screen with a Slig of the background does not depend on what is wanted.
std::optional<TaskStep> FlierBombTask::CrossTheScreenOfASligOfTheBackground(Flying& fly)
{
    bool& nearZ = fly.mNearZ;

    if (nearZ) // (how to cross a screen with a Slig of the background does not depend on what is wanted)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // Where it is going; whether it is covered where it is.
            {"FindWhereItIsGoingAndWhetherItIsCovered", &FlierBombTask::FindWhereItIsGoingAndWhetherItIsCovered},
            // A look over the edge of the next screen: until its Slig is in the world, then back to the stop.
            {"LookOverTheEdgeOfTheNextScreen", &FlierBombTask::LookOverTheEdgeOfTheNextScreen},
            // On a leg of the way through the air: steered along it, held where the Sligs would see it.
            {"FlyTheLegOfTheWayThroughTheAir", &FlierBombTask::FlyTheLegOfTheWayThroughTheAir},
            // The ways over the screen, what each costs in the open and in frames; the cheapest.
            {"WorkOutTheWayThroughTheAir", &FlierBombTask::WorkOutTheWayThroughTheAir},
            // The first point of the way is reached: the next.
            {"TakeTheFirstPointOfTheWayWhenItIsReached", &FlierBombTask::TakeTheFirstPointOfTheWayWhenItIsReached},
            // A way found: its first leg is begun, when it is time for it.
            {"BeginTheLegOfTheWayThroughTheAir", &FlierBombTask::BeginTheLegOfTheWayThroughTheAir},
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

