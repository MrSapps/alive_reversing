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
#include "Leading.hpp"

namespace BotAe {

// To the portal: the Mudokon is led to the portal's floor, by the cell it waits at, the doves' reach, the trap doors,
// a lever of a switch.
std::optional<TaskStep> RescueTask::LeadItToThePortal(Rescuing& r)
{

    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, Leading&);
    };
    static const Part kParts[] = {
        // The cell on the portal's floor he is to be at: none, and the rescue fails.
        {"FindTheCellByThePortal", &RescueTask::FindTheCellByThePortal},
        // From now on it is let to catch up.
        {"NoteThatItIsLedNow", &RescueTask::NoteThatItIsLedNow},
        // AE: one on the portal's floor, in reach of the portal, with a teleporter's plate between: chanted for from where he is.
        {"ChantFromWhereHeIsOverATeleportersPlate", &RescueTask::ChantFromWhereHeIsOverATeleportersPlate},
        // A blind one is chanted for from anywhere on the portal's screen that isn't close enough to scare its birds.
        {"ChantForABlindOneFromItsScreen", &RescueTask::ChantForABlindOneFromItsScreen},
        // AE, the Brewery: its way to the portal shut by a switch whose lever is on that way before the shut place: led to the
        // lever, and it flipped there with them in.
        {"LeadItToTheLeverOfASwitchThatShutsTheWayToTheirPortal", &RescueTask::LeadItToTheLeverOfASwitchThatShutsTheWayToTheirPortal},
        // AE: one on a floor over the portal's with trap doors along it that a zone opens by turns: led over them and chanted for
        // from there.
        {"LeadItOverTheTrapDoorsToAChantFromPastThem", &RescueTask::LeadItOverTheTrapDoorsToAChantFromPastThem},
        // AE: its doves waiting for the chant fly off with him within 75 of them: led to its floor no nearer than that, and
        // chanted for from there.
        {"ChantFromOutOfReachOfItsDoves", &RescueTask::ChantFromOutOfReachOfItsDoves},
        // Either side of the portal will do: the one that doesn't mean walking through it.
        {"FindTheCellsOnEitherSideOfThePortal", &RescueTask::FindTheCellsOnEitherSideOfThePortal},
        // AO: to a side out of reach of its doves (75 from the TLV's left edge, not its middle), or by his x where there is none.
        {"LeadItToASideOutOfReachOfItsDovesInAo", &RescueTask::LeadItToASideOutOfReachOfItsDovesInAo},
        // AE: not to a side under a drill's stroke: up to three cells on toward the portal instead, the first where neither he
        // nor the one behind him is under one.
        {"LeadItToACellNotUnderADrill", &RescueTask::LeadItToACellNotUnderADrill},
        // AE, the Brewery: the five into the Shrykull's portal at one chant, all of them following before any is led off.
        {"LeadTheFiveOfAShrykullGroupAtOnce", &RescueTask::LeadTheFiveOfAShrykullGroupAtOnce},
        // A saw over its way to the portal that never rests as its switch is: turned the way that rests first.
        {"TurnASawThatNeverRestsFirst", &RescueTask::TurnASawThatNeverRestsFirst},
        // AE: not while a flying Slig is about over the stretch it is led along: it shoots the Mudokons.
        {"WaitWhileAFlyingSligIsAbout", &RescueTask::WaitWhileAFlyingSligIsAbout},
        // Leads it to the portal's cell.
        {"LeadItToTheCell", &RescueTask::LeadItToTheCell},
    };
    Leading leading{r};
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, leading))
        {
            return *done;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

