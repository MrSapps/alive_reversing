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

// Its box as it is seen; the cover and the faces of the Sligs; how to cross a screen with a Slig of the background.
std::optional<TaskStep> FlierBombTask::CrossAScreenWithASligOfTheBackground(Flying& fly)
{

    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // Its box as it is now, moved to there; the most of each way it has been seen to reach.
            {"NoteTheBoxSeen", &FlierBombTask::NoteTheBoxSeen},
            // The screens of the Sligs of the background: those the map has of the other size from the flying Slig, and those
            // seen there.
            {"FindTheScreensOfTheSligsOfTheBackground", &FlierBombTask::FindTheScreensOfTheSligsOfTheBackground},
            // Where it flies next; whether it is covered there, and which Sligs of the background face it.
            {"NoteWhetherItIsCoveredAndWhichSligsFaceIt", &FlierBombTask::NoteWhetherItIsCoveredAndWhichSligsFaceIt},
            // A Slig of the background within a screen.
            {"FindWhetherASligOfTheBackgroundIsNear", &FlierBombTask::FindWhetherASligOfTheBackgroundIsNear},
            // How to cross a screen with a Slig of the background does not depend on what is wanted.
            {"CrossTheScreenOfASligOfTheBackground", &FlierBombTask::CrossTheScreenOfASligOfTheBackground},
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

