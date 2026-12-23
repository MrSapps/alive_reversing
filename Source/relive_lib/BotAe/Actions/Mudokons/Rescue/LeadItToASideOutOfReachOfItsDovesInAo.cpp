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

#include "Leading.hpp"
#include "Beside.hpp"

namespace BotAe {

// AO: to a side out of reach of its doves (75 from the TLV's left edge, not its middle), or by his x where there is
// none.
std::optional<TaskStep> RescueTask::LeadItToASideOutOfReachOfItsDovesInAo(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    const s32& node = leading.mNode;

    // (AO, saving them: to a side out of reach of its doves, AO BirdPortal::IsScaredAway: 75 from the TLV's left edge,
    // not its middle. RuptureFarms' path 16, the portal of 2527..2551,314: led to 2463, 64 off its left edge, its doves
    // flew off as he came, and every chant there opened nothing, the Mudokon of 1389 never saved.)
    leading.mLeadNode = node;
    if (!bot.IsAe() && bot.SavesMudokons())
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, Beside&);
        };
        static const Part kParts[] = {
            // The cells on either side that are clear of the doves, along four cells, and that he has a way to.
            {"FindTheCellsClearOfWhatHeCannotStandOn", &RescueTask::FindTheCellsClearOfWhatHeCannotStandOn},
            // Says where the cells are, the first few times.
            {"LogWhereTheSidesAreTheFirstFewTimes", &RescueTask::LogWhereTheSidesAreTheFirstFewTimes},
            // Whether neither side is clear.
            {"NoteWhetherNoCellOfItsFloorIsClear", &RescueTask::NoteWhetherNoCellOfItsFloorIsClear},
            // With neither side clear along four cells: the nearest cell of the portal's floor on either side that is, with one
            // behind it for the one that follows.
            {"LookForTheNearestClearCellOnEitherSide", &RescueTask::LookForTheNearestClearCellOnEitherSide},
            // S6b2. With no cell of the portal's floor clear of its doves: he goes to a cell of its screen on another floor, and
            // the Mudokon follows his x onto the floor by itself.
            {"LeadItByHisXOntoItsFloorWhenNoCellIsClear", &RescueTask::LeadItByHisXOntoItsFloorWhenNoCellIsClear},
            // A clear cell on either side: led to it.
            {"LeadItToTheClearCellOnEitherSide", &RescueTask::LeadItToTheClearCellOnEitherSide},
        };
        Beside beside{r, &leading};
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, beside))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

