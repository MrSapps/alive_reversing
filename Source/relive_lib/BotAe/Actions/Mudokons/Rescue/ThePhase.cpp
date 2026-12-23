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

namespace BotAe {

// The size of a cell of the floor the Mudokon stands on (fills cell).
std::optional<TaskStep> RescueTask::NoteTheSizeOfACell(Rescuing& r)
{
    const Entity*& mud = r.mMud;

    r.mCell = NavGraph::GridStep(mud->mHalf);
    return std::nullopt;
}

} // namespace BotAe
