#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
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

#include "Rescuing.hpp"
#include "OffTheScreen.hpp"

namespace BotAe {

// AE: out of reach of the doves with it: it is told to wait, and he goes off the screen alone.
std::optional<TaskStep> RescueTask::GoOffTheScreenOutOfReachOfTheDoves(Rescuing& r)
{

    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, OffTheScreen&);
    };
    static const Part kParts[] = {
        // The chant played out first: said in the middle of it, the wait was never said.
        {"LetHimSettleBeforeItIsToldToWait", &RescueTask::LetHimSettleBeforeItIsToldToWait},
        // Tells it to wait.
        {"TellItToWaitHere", &RescueTask::TellItToWaitHere},
        // Heard: it stops following; told again if not.
        {"WaitForItToStopFollowing", &RescueTask::WaitForItToStopFollowing},
        // Off the screen to where the way back to a cell out of reach of the doves keeps out of reach: where the portal is, and
        // where he is.
        {"NoteWhereThePortalAndItsDovesAre", &RescueTask::NoteWhereThePortalAndItsDovesAre},
        // AE, saving them: the ways onto the portal's screen from off it that land in a drill's reach are kept off from the
        // start, there and back.
        {"KeepOffTheWaysIntoADrillsReach", &RescueTask::KeepOffTheWaysIntoADrillsReach},
        // The cells off the portal's screen that have a way back to a cell out of reach of its doves; in the Barracks, with none
        // level with it, back to another floor of its screen.
        {"FindTheCellsOffTheScreenToComeBackFrom", &RescueTask::FindTheCellsOffTheScreenToComeBackFrom},
        // He goes off the portal's screen alone.
        {"GoOffTheScreenAlone", &RescueTask::GoOffTheScreenAlone},
    };
    OffTheScreen away{r};
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, away))
        {
            return *done;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

